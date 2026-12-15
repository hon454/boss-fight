#include "UI/BFFlaskIconSettings.h"

#include "AbilitySystem/BFFlaskRules.h"
#include "Engine/Texture2D.h"

UTexture2D* UBFFlaskIconSettings::GetIcon(EBFFlaskFill Fill) const
{
	switch (Fill)
	{
	case EBFFlaskFill::Full:
		return FullIcon;
	case EBFFlaskFill::Half:
		return HalfIcon;
	case EBFFlaskFill::Quarter:
		return QuarterIcon;
	default:
		return EmptyIcon;
	}
}
