#include "BFCheatSubsystem.h"
#include "BFTuningCatalog.h"
#include "BFTuningSubsystem.h"
#include "Boss/BFBossAttackDefinition.h"
#include "BossFightTuning.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace
{
	using FCheat = bool (*)(UBFCheatSubsystem& Cheats, const TArray<FString>& Args);

	struct FCheatCommand
	{
		FCheatCommand(const TCHAR* Name, const TCHAR* Usage, FCheat Cheat)
			: Command(Name, Usage, FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([Name, Usage, Cheat](const TArray<FString>& Args, UWorld* World)
			{
				UWorld* GameWorld = UBFTuningSubsystem::FindGameWorld(World);
				UBFCheatSubsystem* Cheats = GameWorld ? GameWorld->GetSubsystem<UBFCheatSubsystem>() : nullptr;
				const bool bDone = Cheats && Cheat(*Cheats, Args);
				UE_CLOG(bDone, LogBFTuning, Log, TEXT("BFCheat %s %s world=%s"), Name, *FString::Join(Args, TEXT(" ")), *GameWorld->GetName());
				UE_CLOG(!bDone, LogBFTuning, Warning, TEXT("BFCheat %s did nothing. It needs a running game world with a living target. %s"), Name, Usage);
			}))
		{
		}

		FAutoConsoleCommandWithWorldAndArgs Command;
	};

	TOptional<float> ReadNumber(const TArray<FString>& Args)
	{
		return Args.Num() == 1 && Args[0].IsNumeric() ? FCString::Atof(*Args[0]) : TOptional<float>();
	}

	TOptional<bool> ReadSwitch(const TArray<FString>& Args)
	{
		if (Args.Num() != 1 || (Args[0] != TEXT("on") && Args[0] != TEXT("off")))
		{
			return {};
		}
		return Args[0] == TEXT("on");
	}

	template <typename T, typename Function>
	bool Run(const TOptional<T>& Value, Function&& Cheat)
	{
		return Value.IsSet() && Cheat(Value.GetValue());
	}

	const FCheatCommand Commands[] = {
		{ TEXT("bf.Cheat.PlayerHP"), TEXT("bf.Cheat.PlayerHP <hp>. Not below 1."), [](UBFCheatSubsystem& Cheats, const TArray<FString>& Args) { return Run(ReadNumber(Args), [&](float HP) { return Cheats.SetPlayerHP(HP); }); } },
		{ TEXT("bf.Cheat.PlayerStamina"), TEXT("bf.Cheat.PlayerStamina <stamina>."), [](UBFCheatSubsystem& Cheats, const TArray<FString>& Args) { return Run(ReadNumber(Args), [&](float Stamina) { return Cheats.SetPlayerStamina(Stamina); }); } },
		{ TEXT("bf.Cheat.Invulnerable"), TEXT("bf.Cheat.Invulnerable off|nodamage|nohit. nodamage: hits land and take no HP. nohit: attacks pass through."), [](UBFCheatSubsystem& Cheats, const TArray<FString>& Args)
			{
				static const TMap<FString, EBFInvulnerability> Modes = { { TEXT("off"), EBFInvulnerability::Off }, { TEXT("nodamage"), EBFInvulnerability::NoDamage }, { TEXT("nohit"), EBFInvulnerability::NoHit } };
				const EBFInvulnerability* Mode = Args.Num() == 1 ? Modes.Find(Args[0]) : nullptr;
				if (Mode)
				{
					Cheats.SetInvulnerability(*Mode);
				}
				return Mode != nullptr;
			} },
		{ TEXT("bf.Cheat.UnlimitedFlask"), TEXT("bf.Cheat.UnlimitedFlask on|off. A drink spends no charge."), [](UBFCheatSubsystem& Cheats, const TArray<FString>& Args) { return Run(ReadSwitch(Args), [&](bool bOn) { Cheats.SetFlaskUnlimited(bOn); return true; }); } },
		{ TEXT("bf.Cheat.FillPlayer"), TEXT("bf.Cheat.FillPlayer. Fills HP, Stamina and Flask charges."), [](UBFCheatSubsystem& Cheats, const TArray<FString>&) { return Cheats.FillPlayer(); } },
		{ TEXT("bf.Cheat.KillPlayer"), TEXT("bf.Cheat.KillPlayer. The player dies as from a killing blow, without an attack and with no hit sound."), [](UBFCheatSubsystem& Cheats, const TArray<FString>&) { return Cheats.KillPlayer(); } },
		{ TEXT("bf.Cheat.BossHP"), TEXT("bf.Cheat.BossHP <hp>. Not below 1."), [](UBFCheatSubsystem& Cheats, const TArray<FString>& Args) { return Run(ReadNumber(Args), [&](float HP) { return Cheats.SetBossHP(HP); }); } },
		{ TEXT("bf.Cheat.BossUndying"), TEXT("bf.Cheat.BossUndying on|off. The boss's HP stops at 1."), [](UBFCheatSubsystem& Cheats, const TArray<FString>& Args) { return Run(ReadSwitch(Args), [&](bool bOn) { Cheats.SetBossUndying(bOn); return true; }); } },
		{ TEXT("bf.Cheat.BossAI"), TEXT("bf.Cheat.BossAI on|off. Starts or stops the boss StateTree."), [](UBFCheatSubsystem& Cheats, const TArray<FString>& Args) { return Run(ReadSwitch(Args), [&](bool bOn) { return Cheats.SetBossHeldStill(!bOn); }); } },
		{ TEXT("bf.Cheat.FillBoss"), TEXT("bf.Cheat.FillBoss. Fills the boss's HP."), [](UBFCheatSubsystem& Cheats, const TArray<FString>&) { return Cheats.FillBoss(); } },
		{ TEXT("bf.Cheat.KillBoss"), TEXT("bf.Cheat.KillBoss. The boss dies as from a killing blow and the victory screen starts."), [](UBFCheatSubsystem& Cheats, const TArray<FString>&) { return Cheats.KillBoss(); } },
		{ TEXT("bf.Cheat.GameSpeed"), TEXT("bf.Cheat.GameSpeed <speed>. 1 is the normal speed."), [](UBFCheatSubsystem& Cheats, const TArray<FString>& Args) { return Run(ReadNumber(Args), [&](float Speed) { Cheats.SetGameSpeed(Speed); return true; }); } },
		{ TEXT("bf.Cheat.SkipIntro"), TEXT("bf.Cheat.SkipIntro. Ends the boss intro of this map for good, before or while it plays. The boss then wakes as after a retry."), [](UBFCheatSubsystem& Cheats, const TArray<FString>&) { return Cheats.SkipIntro(); } },
		{ TEXT("bf.Cheat.BackToStart"), TEXT("bf.Cheat.BackToStart. Starts the fight again from the start places, as a retry does."), [](UBFCheatSubsystem& Cheats, const TArray<FString>&) { return Cheats.BackToStart(); } },
		{ TEXT("bf.Cheat.RepeatAttack"), TEXT("bf.Cheat.RepeatAttack <pattern name>|off. The boss does only this attack, DA_Dragon_Attack_<pattern name>."), [](UBFCheatSubsystem& Cheats, const TArray<FString>& Args)
			{
				if (Args.Num() != 1)
				{
					return false;
				}
				const UBFBossAttackDefinition* Attack = nullptr;
				for (const UObject* Asset : BFTuningCatalog::FindAssets(*Cheats.GetWorld()))
				{
					Attack = Asset->GetName() == TEXT("DA_Dragon_Attack_") + Args[0] ? Cast<UBFBossAttackDefinition>(Asset) : Attack;
				}
				if (!Attack && Args[0] != TEXT("off"))
				{
					return false;
				}
				Cheats.RepeatAttack(Attack);
				return true;
			} },
	};
}
