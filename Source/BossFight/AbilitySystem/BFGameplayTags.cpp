#include "AbilitySystem/BFGameplayTags.h"

namespace BFGameplayTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(InputTag, "InputTag", "Root of tags that Enhanced Input actions are translated into.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(InputTag_Attack_Light, "InputTag.Attack.Light", "Light Attack input.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(InputTag_Move, "InputTag.Move", "Movement axis input.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(InputTag_Look_Stick, "InputTag.Look.Stick", "Camera look axis input from a gamepad stick, a rate.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(InputTag_Look_Mouse, "InputTag.Look.Mouse", "Camera look axis input from a mouse, a delta.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(InputTag_LockOn, "InputTag.LockOn", "Lock-On toggle input.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(InputTag_Walk, "InputTag.Walk", "Walk button held on the keyboard. Moves at walk speed instead of run speed.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(InputTag_Dodge, "InputTag.Dodge", "Dodge button. A short release becomes Dodge Roll or Backstep, a long hold becomes Sprint.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(InputTag_Dodge_DodgeRoll, "InputTag.Dodge.DodgeRoll", "Short release of the dodge button with movement input.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(InputTag_Dodge_Backstep, "InputTag.Dodge.Backstep", "Short release of the dodge button without movement input.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(InputTag_Dodge_Sprint, "InputTag.Dodge.Sprint", "Long hold of the dodge button while moving.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability, "Ability", "Root of ability identity and blocking tags. Ability.<Owner>.<Kind>.<Name>.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Player_Dodge_DodgeRoll, "Ability.Player.Dodge.DodgeRoll", "Player Dodge Roll ability.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Player_Dodge_Backstep, "Ability.Player.Dodge.Backstep", "Player Backstep ability.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Player_Movement_Sprint, "Ability.Player.Movement.Sprint", "Player Sprint ability.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State, "State", "Root of state tags attached to actors.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Sprint, "State.Sprint", "The actor is sprinting.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_LockOn, "State.LockOn", "The actor is locked on to a target.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dodge, "State.Dodge", "The actor is in a Dodge Roll or Backstep.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_IFrames, "State.IFrames", "The actor takes no damage.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_StaminaRegenDelay, "State.StaminaRegenDelay", "Stamina regeneration waits after spending Stamina.");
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
		static const FGameplayTag All[] = {
			InputTag, InputTag_Attack_Light, InputTag_Move, InputTag_Look_Stick, InputTag_Look_Mouse, InputTag_LockOn, InputTag_Walk,
			InputTag_Dodge, InputTag_Dodge_DodgeRoll, InputTag_Dodge_Backstep, InputTag_Dodge_Sprint,
			Ability, Ability_Player_Dodge_DodgeRoll, Ability_Player_Dodge_Backstep, Ability_Player_Movement_Sprint,
			State, State_Sprint, State_LockOn, State_Dodge, State_IFrames, State_StaminaRegenDelay,
			Damage, Hitzone, Event, SetByCaller, Cooldown };
		return All;
	}
}
