#include "AbilitySystem/BFGameplayTags.h"

namespace BFGameplayTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(InputTag, "InputTag", "Root of tags that Enhanced Input actions are translated into.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(InputTag_Attack_Light, "InputTag.Attack.Light", "Light Attack input.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability, "Ability", "Root of ability identity and blocking tags. Ability.<Owner>.<Kind>.<Name>.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State, "State", "Root of state tags attached to actors.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage, "Damage", "Root of damage type tags.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Hitzone, "Hitzone", "Root of hitzone tags.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event, "Event", "Root of gameplay event tags.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SetByCaller, "SetByCaller", "Root of SetByCaller magnitude names.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown, "Cooldown", "Root of cooldown tags. Cooldown.<Owner>.<Name>.");

	TConstArrayView<FGameplayTag> GetRootTags()
	{
		static const FGameplayTag Roots[] = { InputTag, Ability, State, Damage, Hitzone, Event, SetByCaller, Cooldown };
		return Roots;
	}

	TConstArrayView<FGameplayTag> GetAllTags()
	{
		static const FGameplayTag All[] = { InputTag, InputTag_Attack_Light, Ability, State, Damage, Hitzone, Event, SetByCaller, Cooldown };
		return All;
	}
}
