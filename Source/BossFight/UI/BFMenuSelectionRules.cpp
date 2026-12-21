#include "UI/BFMenuSelectionRules.h"

#include "CommonInputTypeEnum.h"

bool BFMenuSelectionRules::IsMouseMove(const TOptional<FVector2D>& PreviousPosition, const FVector2D& Position, ECommonInputType InputType)
{
	return InputType == ECommonInputType::MouseAndKeyboard && PreviousPosition && !PreviousPosition->Equals(Position);
}

bool BFMenuSelectionRules::IsSelectionMove(const UObject* Previous, const UObject* Selected)
{
	return Previous && Selected && Previous != Selected;
}
