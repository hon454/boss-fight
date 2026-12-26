#include "BossFightTuning.h"

#include "BFSoundSwitches.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Modules/ModuleManager.h"

class FBFTuningModule : public FDefaultModuleImpl
{
public:
	virtual void StartupModule() override
	{
		// The engine's mute variable comes with the audio mixer, which the engine loads later.
		FCoreDelegates::GetOnPostEngineInit().AddStatic([] { BFSoundSwitches::ReadCommandLine(FCommandLine::Get()); });
	}
};

IMPLEMENT_MODULE(FBFTuningModule, BossFightTuning);

DEFINE_LOG_CATEGORY(LogBFTuning);
