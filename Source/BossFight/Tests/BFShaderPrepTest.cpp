#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "UI/BFShaderPrepRules.h"
#include "UI/BFTitleSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFShaderPrepRulesTest, "BossFight.UI.ShaderPrepRules", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFShaderPrepRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFShaderPrepRules;
	TestFalse(TEXT("Nothing left: the fight opens at once"), ShouldWait(0, 0.0, 8.0));
	TestTrue(TEXT("Something left: the title waits"), ShouldWait(1, 0.0, 8.0));
	TestTrue(TEXT("Still waiting right before the limit"), ShouldWait(100, 7.99, 8.0));
	TestFalse(TEXT("The limit ends the wait with work left"), ShouldWait(100, 8.0, 8.0));
	TestFalse(TEXT("A limit of zero never waits"), ShouldWait(100, 0.0, 0.0));

	TestEqual(TEXT("Nothing is done at the start"), GetDoneShare(200, 200), 0.f);
	TestEqual(TEXT("Half"), GetDoneShare(200, 100), 0.5f);
	TestEqual(TEXT("All"), GetDoneShare(200, 0), 1.f);
	TestEqual(TEXT("More work than at the start"), GetDoneShare(200, 300), 0.f);
	TestEqual(TEXT("No work at the start"), GetDoneShare(0, 0), 1.f);

	const UBFTitleSettings* Settings = LoadObject<UBFTitleSettings>(nullptr, TEXT("/Game/_BossFight/UI/Title/DA_TitleScreen.DA_TitleScreen"));
	if (!TestNotNull(TEXT("DA_TitleScreen loads"), Settings))
	{
		return false;
	}
	TestTrue(TEXT("The wait has a limit, and it is under ten seconds"), Settings->MaxShaderPrepSeconds > 0.f && Settings->MaxShaderPrepSeconds < 10.f);
	TestFalse(TEXT("The wait has a text"), Settings->ShaderPrepLabel.IsEmpty());

	// The packaged game reads the first group at its start and the cook reads the second. A renamed variable would do nothing without a word.
	struct FWantedVariable
	{
		const TCHAR* Section;
		const FString& File;
		const TCHAR* Name;
		int32 Value;
	};
	const FWantedVariable Variables[] = {
		{TEXT("SystemSettings"), GEngineIni, TEXT("r.PSOPrecaching.MinPriorityForActivePrecacheRequests"), 2},
		{TEXT("SystemSettings"), GEngineIni, TEXT("r.ShaderPipelineCache.UsePrecachingThreadPool"), 0},
		{TEXT("SystemSettings"), GEngineIni, TEXT("r.pso.evictiontime"), 0},
		{TEXT("ConsoleVariables"), GEditorIni, TEXT("r.ShaderPipelineCacheTools.IncludeComputePSODuringCook"), 0},
		{TEXT("ConsoleVariables"), GEditorIni, TEXT("r.ShaderPipelineCacheTools.IgnoreObsoleteStableCacheFiles"), 1},
	};
	for (const FWantedVariable& Wanted : Variables)
	{
		int32 Set = INDEX_NONE;
		TestTrue(FString::Printf(TEXT("%s is set"), Wanted.Name), GConfig->GetInt(Wanted.Section, Wanted.Name, Set, Wanted.File));
		TestEqual(Wanted.Name, Set, Wanted.Value);
		TestNotNull(FString::Printf(TEXT("The engine has %s"), Wanted.Name), IConsoleManager::Get().FindConsoleVariable(Wanted.Name));
	}
	return true;
}

#endif
