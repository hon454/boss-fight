#include "Footstep/BFGameplayCueNotify_Footstep.h"

#include "BossFight.h"
#include "Components/AudioComponent.h"
#include "Footstep/BFFootstepComponent.h"
#include "Footstep/BFFootstepRules.h"
#include "Footstep/BFFootstepSettings.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraDataChannel.h"
#include "NiagaraDataChannelAccessContext.h"
#include "NiagaraDataChannelAccessor.h"
#include "NiagaraDataChannelAsset.h"
#include "NiagaraDataChannelFunctionLibrary.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Sound/SoundWave.h"
#include "UObject/Package.h"

namespace BFFootstepSoundParameters
{
	const FName FootWave(TEXT("FootWave"));
	const FName ArmorWave(TEXT("ArmorWave"));
	const FName FootGain(TEXT("FootGain"));
	const FName ArmorGain(TEXT("ArmorGain"));
	const FName FootPitchShift(TEXT("FootPitchShift"));
	const FName ArmorPitchShift(TEXT("ArmorPitchShift"));
}

namespace BFFootstepDustChannel
{
	const FName Position(TEXT("Position"));
	const FName Normal(TEXT("Normal"));
	const FName Kind(TEXT("SurfaceType"));
	const FName SizeScale(TEXT("Distance"));
	const FName SpeedScale(TEXT("Facing"));
	const FName Velocity(TEXT("Velocity"));
	const FName Color(TEXT("Color"));
	const FName Strength(TEXT("FootstepType"));
	constexpr int32 DustKind = 0;
	constexpr int32 DebrisKind = 1;
}

bool UBFGameplayCueNotify_Footstep::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	UBFFootstepComponent* Footstep = MyTarget ? MyTarget->FindComponentByClass<UBFFootstepComponent>() : nullptr;
	if (!MyTarget || !Settings || !Footstep)
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFFootstepCue skipped target=%s settings=%s component=%d"), *GetNameSafe(MyTarget), *GetNameSafe(Settings), Footstep ? 1 : 0);
		return false;
	}

	const EPhysicalSurface Surface = UPhysicalMaterial::DetermineSurfaceType(Parameters.PhysicalMaterial.Get());
	const int32 StrengthValue = FMath::Clamp(FMath::RoundToInt32(Parameters.RawMagnitude), 0, static_cast<int32>(EBFFootstepStrength::Heavy));
	const EBFFootstepStrength Strength = static_cast<EBFFootstepStrength>(StrengthValue);
	const FVector Location = Parameters.Location;
	const int32 CellIndex = BFFootstepRules::FindCellIndex(Settings->Cells, Surface, Strength);
	const int32 ArmorCellIndex = BFFootstepRules::FindArmorCellIndex(Settings->ArmorCells, Strength);
	if (CellIndex == INDEX_NONE)
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFFootstepCue no cell surface=%d strength=%s"), static_cast<int32>(Surface), *UEnum::GetValueAsString(Strength));
		return false;
	}

	PlaySound(*MyTarget, *Footstep, CellIndex, ArmorCellIndex, Location);
	WriteDust(*MyTarget, Settings->Cells[CellIndex].Dust, Location, FVector(Parameters.Normal), StrengthValue);
	return true;
}

void UBFGameplayCueNotify_Footstep::PlaySound(AActor& Target, UBFFootstepComponent& Footstep, int32 CellIndex, int32 ArmorCellIndex, const FVector& Location) const
{
	const FBFFootstepCell& Cell = Settings->Cells[CellIndex];
	const TArray<TObjectPtr<USoundWave>>* ArmorSounds = ArmorCellIndex != INDEX_NONE ? &Settings->ArmorCells[ArmorCellIndex].Sounds : nullptr;
	const int32 FootVariant = Footstep.ConsumeFootVariant(CellIndex, Cell.Sounds.Num(), FMath::FRand());
	const int32 ArmorVariant = ArmorSounds ? Footstep.ConsumeArmorVariant(ArmorCellIndex, ArmorSounds->Num(), FMath::FRand()) : INDEX_NONE;
	if (!Settings->Sound || FootVariant == INDEX_NONE)
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFFootstepCue no sound cell=%d sound=%s variants=%d"), CellIndex, *GetNameSafe(Settings->Sound), Cell.Sounds.Num());
		return;
	}

	const float FootDb = BFFootstepRules::PickVolumeDb(Settings->FootVolumeDb, Settings->VolumeJitterDb, FMath::FRand());
	const float ArmorDb = BFFootstepRules::PickVolumeDb(Settings->ArmorVolumeDb, Settings->VolumeJitterDb, FMath::FRand());
	const float FootPitch = BFFootstepRules::PickPitch(Settings->PitchJitter, FMath::FRand());
	const float ArmorPitch = BFFootstepRules::PickPitch(Settings->PitchJitter, FMath::FRand());
	USoundWave* FootWave = Cell.Sounds[FootVariant];
	USoundWave* ArmorWave = ArmorVariant != INDEX_NONE ? (*ArmorSounds)[ArmorVariant].Get() : nullptr;

	UInitialActiveSoundParams* SoundParams = NewObject<UInitialActiveSoundParams>(GetTransientPackage());
	SoundParams->AudioParams.Emplace(BFFootstepSoundParameters::FootWave, FootWave);
	SoundParams->AudioParams.Emplace(BFFootstepSoundParameters::ArmorWave, ArmorWave);
	SoundParams->AudioParams.Emplace(BFFootstepSoundParameters::FootGain, BFFootstepRules::DbToGain(FootDb));
	SoundParams->AudioParams.Emplace(BFFootstepSoundParameters::ArmorGain, ArmorWave ? BFFootstepRules::DbToGain(ArmorDb) : 0.f);
	SoundParams->AudioParams.Emplace(BFFootstepSoundParameters::FootPitchShift, BFFootstepRules::PitchToSemitones(FootPitch));
	SoundParams->AudioParams.Emplace(BFFootstepSoundParameters::ArmorPitchShift, BFFootstepRules::PitchToSemitones(ArmorPitch));
	UGameplayStatics::PlaySoundAtLocation(&Target, Settings->Sound, Location, FRotator::ZeroRotator, 1.f, 1.f, 0.f, Settings->Attenuation, Settings->Concurrency, &Target, SoundParams);

	UE_LOG(LogBossFight, Log, TEXT("BFFootstepCue sound cell=%d foot=%s foot_variant=%d foot_db=%.3f foot_pitch=%.4f armor_cell=%d armor=%s armor_variant=%d armor_db=%.3f armor_pitch=%.4f"),
		CellIndex, *GetNameSafe(FootWave), FootVariant, FootDb, FootPitch, ArmorCellIndex, *GetNameSafe(ArmorWave), ArmorVariant, ArmorDb, ArmorPitch);
}

void UBFGameplayCueNotify_Footstep::WriteDust(const AActor& Target, const FBFFootstepDust& Dust, const FVector& Location, const FVector& Normal, int32 StrengthValue) const
{
	const int32 Count = Dust.DustCount + Dust.DebrisCount;
	const UNiagaraDataChannel* Channel = Settings->DustChannel ? Settings->DustChannel->Get() : nullptr;
	if (Count <= 0 || !Channel)
	{
		UE_LOG(LogBossFight, Log, TEXT("BFFootstepCue dust none count=%d channel=%s"), Count, *GetNameSafe(Settings->DustChannel));
		return;
	}

	FNDCAccessContextInst AccessContext(Channel->GetAccessContextType());
	FNDCAccessContext* Context = AccessContext.Get<FNDCAccessContext>();
	if (!Context)
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFFootstepCue dust skipped: access context %s has no location"), *GetNameSafe(AccessContext.GetScriptStruct()));
		return;
	}
	Context->Location = Location;
	Context->bOverrideLocation = true;
	UNiagaraDataChannelWriter* Writer = UNiagaraDataChannelLibrary::CreateDataChannelWriter_WithContext(&Target, Channel, AccessContext, Count, false, true, true, TEXT("BFFootstep"));
	if (!Writer)
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFFootstepCue dust writer failed channel=%s"), *GetNameSafe(Channel));
		return;
	}

	const FVector Velocity = Target.GetVelocity();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Writer->WritePosition(BFFootstepDustChannel::Position, Index, Location);
		Writer->WriteVector(BFFootstepDustChannel::Normal, Index, Normal);
		Writer->WriteInt(BFFootstepDustChannel::Kind, Index, Index < Dust.DustCount ? BFFootstepDustChannel::DustKind : BFFootstepDustChannel::DebrisKind);
		Writer->WriteFloat(BFFootstepDustChannel::SizeScale, Index, Dust.SizeScale);
		Writer->WriteVector(BFFootstepDustChannel::SpeedScale, Index, FVector(Dust.SpeedScale, 0.0, 0.0));
		Writer->WriteVector(BFFootstepDustChannel::Velocity, Index, Velocity);
		Writer->WriteLinearColor(BFFootstepDustChannel::Color, Index, Dust.Color);
		Writer->WriteInt(BFFootstepDustChannel::Strength, Index, StrengthValue);
	}

	UE_LOG(LogBossFight, Log, TEXT("BFFootstepCue dust location=%s dust=%d debris=%d size=%.3f speed=%.3f color=%s strength=%d"), *Location.ToString(), Dust.DustCount,
		Dust.DebrisCount, Dust.SizeScale, Dust.SpeedScale, *Dust.Color.ToString(), StrengthValue);
}
