#include "UI/BFResultBannerRules.h"

namespace BFResultBannerRules
{
	float GetTotalSeconds(const FBFResultBannerTiming& Timing)
	{
		return FMath::Max(Timing.DelaySeconds, 0.f) + FMath::Max(Timing.FadeInSeconds, 0.f) + FMath::Max(Timing.HoldSeconds, 0.f)
			+ FMath::Max(Timing.FadeOutSeconds, 0.f);
	}

	float GetOpacity(const FBFResultBannerTiming& Timing, float ElapsedSeconds)
	{
		const float FadeInStart = FMath::Max(Timing.DelaySeconds, 0.f);
		const float FadeIn = FMath::Max(Timing.FadeInSeconds, 0.f);
		const float FadeOutStart = FadeInStart + FadeIn + FMath::Max(Timing.HoldSeconds, 0.f);
		const float FadeOut = FMath::Max(Timing.FadeOutSeconds, 0.f);
		if (ElapsedSeconds < FadeInStart || ElapsedSeconds >= FadeOutStart + FadeOut)
		{
			return 0.f;
		}
		if (ElapsedSeconds < FadeInStart + FadeIn)
		{
			return (ElapsedSeconds - FadeInStart) / FadeIn;
		}
		if (ElapsedSeconds < FadeOutStart)
		{
			return 1.f;
		}
		return 1.f - (ElapsedSeconds - FadeOutStart) / FadeOut;
	}

	float GetTextScale(const FBFResultBannerTiming& Timing, float StartScale, float EndScale, float ElapsedSeconds)
	{
		const float Start = FMath::Max(Timing.DelaySeconds, 0.f);
		const float Shown = GetTotalSeconds(Timing) - Start;
		const float Alpha = Shown > 0.f ? FMath::Clamp((ElapsedSeconds - Start) / Shown, 0.f, 1.f) : 1.f;
		return FMath::Lerp(StartScale, EndScale, Alpha);
	}

	bool IsFinished(const FBFResultBannerTiming& Timing, float ElapsedSeconds)
	{
		return ElapsedSeconds >= GetTotalSeconds(Timing);
	}

	bool IsMenuDue(const FBFResultBannerTiming& Timing, float MenuDelaySeconds, float ElapsedSeconds)
	{
		return ElapsedSeconds >= GetTotalSeconds(Timing) + FMath::Max(MenuDelaySeconds, 0.f);
	}

	bool ShouldStartVictory(EBFResultPhase Phase, bool bPlayerDead)
	{
		return !bPlayerDead && Phase != EBFResultPhase::Death && Phase != EBFResultPhase::DeathMenu;
	}

	EBFResultPhase GetPhaseAfterPlayerDeath(EBFResultPhase Phase)
	{
		return EBFResultPhase::Death;
	}

	bool ShouldOpenMenu(EBFResultPhase Phase, const FBFResultBannerTiming& Timing, float MenuDelaySeconds, float ElapsedSeconds)
	{
		return (Phase == EBFResultPhase::Victory || Phase == EBFResultPhase::Death) && IsMenuDue(Timing, MenuDelaySeconds, ElapsedSeconds);
	}

	EBFResultPhase GetMenuPhase(EBFResultPhase BannerPhase)
	{
		return BannerPhase == EBFResultPhase::Death ? EBFResultPhase::DeathMenu : EBFResultPhase::VictoryMenu;
	}

	float GetBlackoutOpacity(const FBFResultMenuTiming& Timing, float ElapsedSeconds)
	{
		const float Blackout = FMath::Max(Timing.BlackoutSeconds, 0.f);
		return Blackout > 0.f ? FMath::Clamp(ElapsedSeconds / Blackout, 0.f, 1.f) : 1.f;
	}

	float GetPromptOpacity(const FBFResultMenuTiming& Timing, float ElapsedSeconds)
	{
		const float Start = FMath::Max(Timing.BlackoutSeconds, 0.f);
		const float FadeIn = FMath::Max(Timing.PromptFadeInSeconds, 0.f);
		if (ElapsedSeconds < Start)
		{
			return 0.f;
		}
		return FadeIn > 0.f ? FMath::Clamp((ElapsedSeconds - Start) / FadeIn, 0.f, 1.f) : 1.f;
	}

	bool HasPromptStarted(const FBFResultMenuTiming& Timing, float ElapsedSeconds)
	{
		return ElapsedSeconds >= FMath::Max(Timing.BlackoutSeconds, 0.f);
	}

	bool CanChoose(const FBFResultMenuTiming& Timing, float ElapsedSeconds)
	{
		return ElapsedSeconds >= FMath::Max(Timing.BlackoutSeconds, 0.f) + FMath::Max(Timing.PromptFadeInSeconds, 0.f);
	}
}
