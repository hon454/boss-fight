#include "Camera/BFIntroCameraPlayer.h"

#include "BossFight.h"
#include "Camera/PlayerCameraManager.h"
#include "DefaultLevelSequenceInstanceData.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "MovieScene.h"

TOptional<float> UBFIntroCameraPlayer::FindMarkSeconds(const ULevelSequence& Sequence, const FString& Mark)
{
	const UMovieScene* MovieScene = Sequence.GetMovieScene();
	const int32 Index = MovieScene ? MovieScene->FindMarkedFrameByLabel(Mark) : INDEX_NONE;
	if (Index == INDEX_NONE)
	{
		return TOptional<float>();
	}
	const FFrameNumber Start = MovieScene->GetPlaybackRange().GetLowerBoundValue();
	return static_cast<float>(MovieScene->GetTickResolution().AsSeconds(MovieScene->GetMarkedFrames()[Index].GetStartFrame() - Start));
}

float UBFIntroCameraPlayer::GetLengthSeconds(const ULevelSequence& Sequence)
{
	const UMovieScene* MovieScene = Sequence.GetMovieScene();
	return MovieScene ? static_cast<float>(MovieScene->GetTickResolution().AsSeconds(MovieScene->GetPlaybackRange().Size<FFrameNumber>())) : 0.f;
}

bool UBFIntroCameraPlayer::Play(UWorld& World, ULevelSequence& Sequence, AActor& Origin, float FromSeconds)
{
	Stop();
	FMovieSceneSequencePlaybackSettings PlaybackSettings;
	PlaybackSettings.bPauseAtEnd = true;
	PlaybackSettings.FinishCompletionStateOverride = EMovieSceneCompletionModeOverride::ForceRestoreState;
	ALevelSequenceActor* Actor = nullptr;
	ULevelSequencePlayer* Player = ULevelSequencePlayer::CreateLevelSequencePlayer(&World, &Sequence, PlaybackSettings, Actor);
	if (!Player || !Actor)
	{
		UE_LOG(LogBossFight, Error, TEXT("BFIntroCamera cannot play %s"), *Sequence.GetName());
		return false;
	}
	SequenceActor = Actor;
	Actor->bOverrideInstanceData = true;
	UDefaultLevelSequenceInstanceData* InstanceData = Cast<UDefaultLevelSequenceInstanceData>(Actor->DefaultInstanceData);
	if (!InstanceData)
	{
		InstanceData = NewObject<UDefaultLevelSequenceInstanceData>(Actor);
		Actor->DefaultInstanceData = InstanceData;
	}
	InstanceData->TransformOriginActor = &Origin;
	if (FromSeconds > 0.f)
	{
		const float StartSeconds = static_cast<float>(Player->GetStartTime().AsSeconds());
		Player->SetPlaybackPosition(FMovieSceneSequencePlaybackParams(StartSeconds + FromSeconds, EUpdatePositionMethod::Jump));
	}
	Player->Play();
	UE_LOG(LogBossFight, Log, TEXT("BFIntroCamera plays %s from=%.3f length=%.3f origin=%s frame=%llu"), *Sequence.GetName(), GetSeconds(), GetLengthSeconds(Sequence), *Origin.GetName(),
		GFrameCounter);
	return true;
}

void UBFIntroCameraPlayer::Stop()
{
	if (IsValid(SequenceActor))
	{
		if (ULevelSequencePlayer* Player = SequenceActor->GetSequencePlayer())
		{
			Player->Stop();
		}
		SequenceActor->Destroy();
		UE_LOG(LogBossFight, Log, TEXT("BFIntroCamera stopped frame=%llu"), GFrameCounter);
	}
	SequenceActor = nullptr;
}

bool UBFIntroCameraPlayer::IsActive() const
{
	return IsValid(SequenceActor);
}

float UBFIntroCameraPlayer::GetSeconds() const
{
	const ULevelSequencePlayer* Player = IsActive() ? SequenceActor->GetSequencePlayer() : nullptr;
	return Player ? static_cast<float>(Player->GetCurrentTime().AsSeconds() - Player->GetStartTime().AsSeconds()) : 0.f;
}

void UBFIntroCameraPlayer::SetDarkness(APlayerController& PlayerController, float Darkness)
{
	APlayerCameraManager* CameraManager = PlayerController.PlayerCameraManager;
	if (!CameraManager)
	{
		return;
	}
	if (Darkness > 0.f)
	{
		CameraManager->SetManualCameraFade(Darkness, FLinearColor::Black, false);
	}
	else
	{
		CameraManager->StopCameraFade();
	}
}
