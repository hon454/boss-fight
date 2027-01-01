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
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(InputTag_Guard, "InputTag.Guard", "Guard button. Held, it keeps the shield raised; not buffered.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(InputTag_Flask, "InputTag.Flask", "Flask button. Drinks a Flask charge; buffered.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(InputTag_Pause, "InputTag.Pause", "Pause button. Opens the pause menu in the fight; the game HUD takes it.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UIAction_Pause, "UI.Action.Pause", "CommonUI action of the pause screens: the pause keys, released, close the pause menu. Its keys in DefaultInput.ini are the keys IMC_Player gives IA_Pause.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UIAction_Back, "UI.Action.Back", "CommonUI action of the pause screens: the gamepad B button, released, steps back one screen.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability, "Ability", "Root of ability identity and blocking tags. Ability.<Owner>.<Kind>.<Name>.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Player_Dodge_DodgeRoll, "Ability.Player.Dodge.DodgeRoll", "Player Dodge Roll ability.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Player_Dodge_Backstep, "Ability.Player.Dodge.Backstep", "Player Backstep ability.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Player_Movement_Sprint, "Ability.Player.Movement.Sprint", "Player Sprint ability.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Player_Attack, "Ability.Player.Attack", "Player attack abilities. A Dodge Roll or Backstep cancels them.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Player_Attack_Light, "Ability.Player.Attack.Light", "Player Light Attack ability.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Player_Guard, "Ability.Player.Guard", "Player guard abilities. An attack, Dodge Roll, Backstep, hit reaction or Guard Break cancels them.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Player_Guard_Shield, "Ability.Player.Guard.Shield", "Player shield guard ability. Runs while the guard button is held.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Player_Reaction_HitReact, "Ability.Player.Reaction.HitReact", "Player hit reaction ability. A Dodge Roll, Backstep, guard, attack or movement in its Cancel Windows cancels it.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Player_Reaction_Death, "Ability.Player.Reaction.Death", "Player death ability. Runs until the player respawns.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Player_Reaction_GuardHit, "Ability.Player.Reaction.GuardHit", "Player guard hit ability. Plays the blocked hit montage while the guard stays up.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Player_Reaction_GuardBreak, "Ability.Player.Reaction.GuardBreak", "Player Guard Break ability. A blocked hit emptied Stamina; the guard drops and the player is open.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Player_Recover, "Ability.Player.Recover", "Player recovery abilities. A Dodge Roll, Backstep, hit reaction, death, attack, guard or movement in their Cancel Windows cancels them.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Player_Recover_Flask, "Ability.Player.Recover.Flask", "Player Flask ability. Drinks one charge and restores HP at the montage's heal notify.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State, "State", "Root of state tags attached to actors.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Sprint, "State.Sprint", "The actor is sprinting.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_LockOn, "State.LockOn", "The actor is locked on to a target.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dodge, "State.Dodge", "The actor is in a Dodge Roll or Backstep.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_IFrames, "State.IFrames", "The actor takes no damage.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_StaminaRegenDelay, "State.StaminaRegenDelay", "Stamina regeneration waits. Granted while an attack, Dodge Roll or Backstep is in progress and for the regen delay after spending Stamina or after that action ends.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Attack, "State.Attack", "The actor is in an attack. Buffered attack, Dodge Roll and Backstep inputs wait until a Cancel Window opens or the attack ends.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_CancelWindow, "State.CancelWindow", "Root of Cancel Window tags. A montage notify grants one per kind of action that may cut in.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_CancelWindow_Attack, "State.CancelWindow.Attack", "The next attack may cut in.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_CancelWindow_Dodge, "State.CancelWindow.Dodge", "A Dodge Roll or Backstep may cut in.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_CancelWindow_Move, "State.CancelWindow.Move", "Movement input may end the action.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_CancelWindow_Guard, "State.CancelWindow.Guard", "A held guard may cut in.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_InputWindow, "State.InputWindow", "Root of input window tags. A montage notify grants one per kind of action whose buffered input waits for its Cancel Window.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_InputWindow_Dodge, "State.InputWindow.Dodge", "Dodge input window of an attack. A Dodge Roll or Backstep pressed inside it does not expire and runs when the dodge Cancel Window opens.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_InputWindow_Flask, "State.InputWindow.Flask", "Flask input window of the Flask montage. A Flask pressed inside it does not expire: held at the chain open notify it chains the drink, pressed later it runs when State.CancelWindow.Flask opens.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_HitWindow, "State.HitWindow", "Hit Window. The weapon sweep is on.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_TurnWindow, "State.TurnWindow", "Turn Window of an attack. The body turns toward the input direction or the Lock-On target at the attack turn rate.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_HitReact, "State.HitReact", "The actor is in a hit reaction. Attacks, Dodge Rolls, Backsteps and Sprint wait for their Cancel Window of the hit reaction montage.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dead, "State.Dead", "The actor is dead. No ability starts and hits cause no reaction.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Guard, "State.Guard", "The actor holds its guard up. Hits from the front guard arc are blocked.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_GuardHit, "State.GuardHit", "The actor plays a blocked hit. Stamina does not regenerate.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_GuardBreak, "State.GuardBreak", "Guard Break. The guard is down; Dodge Rolls and Backsteps wait for their Cancel Window and other actions wait for the end. Stamina regenerates once the regen delay from the breaking hit is over.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Recovering, "State.Recovering", "The actor drinks a Flask. Attacks, guard and Sprint wait for their Cancel Window of the Flask montage; Dodge Roll and Backstep cut in at any time.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_CancelWindow_Flask, "State.CancelWindow.Flask", "A Flask may cut in. Inside the Flask montage it opens when the bottle is put away and a held press draws it again; the chain drink runs at the chain open notify instead.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_WeaponHidden, "State.WeaponHidden", "The weapon mesh is hidden. Its sockets and the hit sweep stay as they are.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_FlaskVisible, "State.FlaskVisible", "The Flask bottle mesh shows in the right hand.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_IntroPending, "State.IntroPending", "The boss waits for its intro: distance and damage do not wake it, Event.Awaken does.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dormant, "State.Dormant", "The boss sleeps: its tree is in its dormant state.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Awaken, "State.Awaken", "The boss awakens: its tree is in the state that plays the awakening.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage, "Damage", "Root of damage type tags and of tags that mark a damage effect spec.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Guarded, "Damage.Guarded", "Dynamic tag of a damage effect spec whose hit the target blocked. The damage execution applies the guarded damage negation and the target sends no Event.Damaged.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Fire, "Damage.Fire", "Dynamic tag of a damage effect spec whose attack deals fire damage. The damage execution uses the fire damage negations.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Hit, "Hit", "Root of tags that tell the kind of blow behind an Event.Hit.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Hit_Shockwave, "Hit.Shockwave", "Instigator tag of an Event.Hit whose blow is the attack's shockwave, not its body.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Hitzone, "Hitzone", "Root of hitzone tags.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event, "Event", "Root of gameplay event tags.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Hit, "Event.Hit", "Sent to the attacker once per actor a Hit Window sweep hits.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Damaged, "Event.Damaged", "Sent to an actor whose HP a gameplay effect lowered and left above 0. The event instigator is the effect causer.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Death, "Event.Death", "Sent to an actor whose HP a gameplay effect lowered to 0. The event instigator is the effect causer.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Awaken, "Event.Awaken", "Sent to the boss to wake it from its dormant state, at the moment its intro shows it.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_GuardHit, "Event.GuardHit", "Sent to an actor that blocked a hit and kept Stamina above 0. The event instigator is the attacker and the optional object the attack definition.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_GuardBreak, "Event.GuardBreak", "Sent to an actor whose Stamina a blocked hit emptied. The event instigator is the attacker and the optional object the attack definition.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SetByCaller, "SetByCaller", "Root of SetByCaller magnitude names.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SetByCaller_AttackMultiplier, "SetByCaller.AttackMultiplier", "Attack multiplier of the attack that hit. The damage execution multiplies Attack Power by it.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SetByCaller_StaminaCost, "SetByCaller.StaminaCost", "Stamina an attack spends when it starts, or a blocked hit takes from the guard, as a negative change. Read from the attack definition.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SetByCaller_Duration, "SetByCaller.Duration", "Seconds a gameplay effect lasts, given by whoever applies it.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown, "Cooldown", "Root of cooldown tags. Cooldown.<Owner>.<Name>.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Dragon_RightClawSwipe, "Cooldown.Dragon.RightClawSwipe", "The dragon's RightClawSwipe pattern cannot be chosen.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Dragon_LeftClawSwipe, "Cooldown.Dragon.LeftClawSwipe", "The dragon's LeftClawSwipe pattern cannot be chosen.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Dragon_TurnLeftClawSwipe, "Cooldown.Dragon.TurnLeftClawSwipe", "The dragon's TurnLeftClawSwipe pattern cannot be chosen.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Dragon_TurnRightClawSwipe, "Cooldown.Dragon.TurnRightClawSwipe", "The dragon's TurnRightClawSwipe pattern cannot be chosen.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Dragon_TailSwipeDouble, "Cooldown.Dragon.TailSwipeDouble", "The dragon's TailSwipeDouble pattern cannot be chosen.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Dragon_RightClawAndBiteCombo, "Cooldown.Dragon.RightClawAndBiteCombo", "The dragon's RightClawAndBiteCombo pattern cannot be chosen.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Dragon_RightClawSlam, "Cooldown.Dragon.RightClawSlam", "The dragon's RightClawSlam pattern cannot be chosen.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Dragon_LeftClawSlam, "Cooldown.Dragon.LeftClawSlam", "The dragon's LeftClawSlam pattern cannot be chosen.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Dragon_Roar, "Cooldown.Dragon.Roar", "The dragon's Roar pattern cannot be chosen.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Dragon_RearingFireballs, "Cooldown.Dragon.RearingFireballs", "The dragon's RearingFireballs pattern cannot be chosen.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Dragon_LineBreath, "Cooldown.Dragon.LineBreath", "The dragon's LineBreath pattern cannot be chosen.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Dragon_FlameSweep, "Cooldown.Dragon.FlameSweep", "The dragon's FlameSweep pattern cannot be chosen.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Dragon_BackJump, "Cooldown.Dragon.BackJump", "The dragon's patterns that start with the jump back cannot be chosen. They share this one cooldown.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Dragon_BackJumpBreath, "Cooldown.Dragon.BackJumpBreath", "The dragon's last jump back was BackJumpBreath, so the next one is DiveSlam when it has the room. DiveSlam takes the tag off.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Dragon_Relocate, "Cooldown.Dragon.Relocate", "The dragon does not move to another place yet, however long it has stayed: it has just woken.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Dragon_RushCombo, "Cooldown.Dragon.RushCombo", "The dragon's RushCombo pattern cannot be chosen.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Dragon_NoAttack, "Cooldown.Dragon.NoAttack", "The time without an attack after which the dragon roars at a close player is not over.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Effect, "Effect", "Root of asset tags that classify a gameplay effect.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Effect_ContinuousDrain, "Effect.ContinuousDrain", "Asset tag of a gameplay effect that drains a gauge a little each period, such as Sprint. The gauge's delayed fill ignores its drops.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_HitStop, "GameplayCue.HitStop", "Hit stop of an attack that hit. Slows the cue target for the attack weight and shakes the mesh of a target that was hit.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Hit_Slash, "GameplayCue.Hit.Slash", "An unguarded attack that cuts lowered the HP of the cue target, executed once for each hit, at the place it struck. The sword and the dragon's claws share it. Holds the slash SFX.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Hit_Fire, "GameplayCue.Hit.Fire", "An unguarded fire attack lowered the HP of the cue target, executed once for each hit, the killing blow too. Holds the flames that burst from the body and the SFX of being hit by fire.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_Death_Dissolve, "GameplayCue.Player.Death.Dissolve", "Death dissolve of the player. While it is active the body fades to ash, burns away and sheds ash particles; removing it restores the materials.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_Footstep, "GameplayCue.Player.Footstep", "Footstep of the player. Plays one foot and one armor sound for the surface and strength and writes dust to the footstep data channel.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_Swing_Light1, "GameplayCue.Player.Swing.Light1", "Swing of the player's light attack 1, executed once when the blade starts its fastest run. Holds the swing SFX.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_Swing_Light2, "GameplayCue.Player.Swing.Light2", "Swing of the player's light attack 2, executed once when the blade starts its fastest run. Holds the swing SFX.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_Swing_Light3, "GameplayCue.Player.Swing.Light3", "Swing of the player's light attack 3, executed once when the blade starts its fastest run. Holds the swing SFX.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_DodgeRoll, "GameplayCue.Player.DodgeRoll", "Dodge roll of the player, executed once when a roll montage starts. Holds the armor rattle and body roll SFX.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_Backstep, "GameplayCue.Player.Backstep", "Backstep of the player, executed once when the backstep montage starts. Holds the armor rattle SFX.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_Hit_Stagger, "GameplayCue.Player.Hit.Stagger", "Unguarded physical hit of grade Stagger on the player, executed once when the hit lowers HP. The killing blow plays the death cry instead. Holds the armor impact and pain voice SFX, and only the pain voice for an attack that cuts.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_Hit_SmallBlow, "GameplayCue.Player.Hit.SmallBlow", "Unguarded physical hit of grade SmallBlow on the player, executed once when the hit lowers HP. The killing blow plays the death cry instead. Holds the armor impact and pain voice SFX.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_Hit_LargeBlow, "GameplayCue.Player.Hit.LargeBlow", "Unguarded physical hit of grade LargeBlow on the player, executed once when the hit lowers HP. The killing blow plays the death cry instead. Holds the armor impact and pain voice SFX.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_Hit_Faceplant, "GameplayCue.Player.Hit.Faceplant", "Unguarded physical hit of grade Faceplant on the player, executed once when the hit lowers HP. The killing blow plays the death cry instead. Holds the armor impact and pain voice SFX.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_Hit_Fire_Stagger, "GameplayCue.Player.Hit.Fire.Stagger", "Unguarded fire hit of grade Stagger on the player, executed once when the hit lowers HP. The killing blow plays the death cry instead. Holds only the pain voice SFX; GameplayCue.Hit.Fire carries the burst of flame and its sound.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_Hit_Fire_SmallBlow, "GameplayCue.Player.Hit.Fire.SmallBlow", "Unguarded fire hit of grade SmallBlow on the player, executed once when the hit lowers HP. The killing blow plays the death cry instead. Holds only the pain voice SFX; GameplayCue.Hit.Fire carries the burst of flame and its sound.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_Hit_Fire_LargeBlow, "GameplayCue.Player.Hit.Fire.LargeBlow", "Unguarded fire hit of grade LargeBlow on the player, executed once when the hit lowers HP. The killing blow plays the death cry instead. Holds only the pain voice SFX; GameplayCue.Hit.Fire carries the burst of flame and its sound.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_Hit_Fire_Faceplant, "GameplayCue.Player.Hit.Fire.Faceplant", "Unguarded fire hit of grade Faceplant on the player, executed once when the hit lowers HP. The killing blow plays the death cry instead. Holds only the pain voice SFX; GameplayCue.Hit.Fire carries the burst of flame and its sound.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_Death, "GameplayCue.Player.Death", "Death of the player, executed once when the death ability starts. Holds the death cry; the knees and the body hitting the floor sound from notifies on AM_Player_Death.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_GuardHit, "GameplayCue.Player.GuardHit", "Hit the player's guard holds, physical or fire, executed once when the shield takes it. Holds the shield block SFX.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_GuardBreak, "GameplayCue.Player.GuardBreak", "Hit that breaks the player's guard, physical or fire, executed once when the shield is knocked aside. Holds the guard break SFX.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_GuardRaise, "GameplayCue.Player.GuardRaise", "The player raises the shield, executed once when the guard starts. Holds the SFX of the arm coming up.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_LockOn_Acquire, "GameplayCue.Player.LockOn.Acquire", "The player locks on, executed once. Holds the lock-on SFX.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_LockOn_Switch, "GameplayCue.Player.LockOn.Switch", "The lock-on moves to another point, executed once. Holds the lock-on SFX, softer than Acquire.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_LockOn_Release, "GameplayCue.Player.LockOn.Release", "The lock-on ends because the player lets go or the target is out of reach, executed once. The player's death and a retry end it without this cue. Holds the release SFX.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_Flask_Drink, "GameplayCue.Player.Flask.Drink", "One gulp from the Flask. Active from the time the bottle is at the mouth; it holds the drinking SFX, which fades out when the drink is cut off.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_Flask_Heal, "GameplayCue.Player.Flask.Heal", "Heal of a Flask, executed once on the frame the HP is restored. Holds the healing VFX and SFX.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Roar, "GameplayCue.Dragon.Roar", "The dragon's Roar, executed once when the shock wave goes out. Holds the Roar VFX and the camera shake. The sound is in GameplayCue.Dragon.Voice.Roar.Battle.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Breath, "GameplayCue.Dragon.Breath", "The dragon's line fire breath, active while the flame pours from the mouth.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_FlameSweep, "GameplayCue.Dragon.FlameSweep", "The flame of the dragon's FlameSweep, active while it pours from between the open jaws.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_BackJumpBreath, "GameplayCue.Dragon.BackJumpBreath", "The fan of flames of the dragon's BackJumpBreath, active while it pours from the mouth above the ground.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_DiveSlam, "GameplayCue.Dragon.DiveSlam", "The impact of the dragon's DiveSlam on the floor, active from the impact until the slide ends. Holds its dust and the camera shake.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_RushCombo, "GameplayCue.Dragon.RushCombo", "The short flame that starts the dragon's RushCombo, active while it comes from the open mouth. It deals no damage.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_ClawSlam, "GameplayCue.Dragon.ClawSlam", "The first strike of the dragon's claw slams on the floor, executed once as the forepaw lands, on the floor under the paw. Holds its dust.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_ClawSlamPress, "GameplayCue.Dragon.ClawSlamPress", "The second strike of the dragon's claw slams, executed once as the same forepaw presses the floor again, on the floor under the paw. Holds its dust.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Footfall_Heavy, "GameplayCue.Dragon.Footfall.Heavy", "A paw of the dragon that pushes off or lands hard, executed once at the contact, on the floor under the paw. Holds its dust. It marks no hit area.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Footfall_Light, "GameplayCue.Dragon.Footfall.Light", "A step of the dragon as it walks or turns in place, executed once as the paw is put down, on the floor under the paw. Holds its dust.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Footfall_Awaken, "GameplayCue.Dragon.Footfall.Awaken", "A step of the dragon as it gets up in its awakening, executed once as the paw is put down, on the floor under the paw. Holds the dust of a light step and a sound that carries to the far cameras of the intro.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Swing_ForeLeft, "GameplayCue.Dragon.Swing.ForeLeft", "A swipe of the dragon's left forepaw through the air, active while its sound plays. The sound rides the paw and is loudest as the paw is fastest.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Swing_ForeRight, "GameplayCue.Dragon.Swing.ForeRight", "A swipe of the dragon's right forepaw through the air, active while its sound plays. The sound rides the paw and is loudest as the paw is fastest.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Swing_Tail, "GameplayCue.Dragon.Swing.Tail", "The first swing of the dragon's double tail swipe, through the air, active while its sound plays. The sound rides the tail.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Swing_TailSweep, "GameplayCue.Dragon.Swing.TailSweep", "The second swing of the dragon's double tail swipe, which drags the tail over the floor, active while its sound plays. The sound rides the tail.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Bite, "GameplayCue.Dragon.Bite", "A bite of the dragon, whether it hits or not, active while its sound plays. The sound comes from the mouth and cracks as the jaws shut.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Fireball, "GameplayCue.Dragon.Fireball", "One fireball of the dragon in flight, active from launch to impact and attached to the fireball's point.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_FireballLaunch, "GameplayCue.Dragon.FireballLaunch", "The burst of fire at the dragon's mouth as a fireball leaves it, executed once for each shot. It stays at the mouth.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_FireballExplosion, "GameplayCue.Dragon.FireballExplosion", "Explosion where a dragon fireball lands, executed once at the impact point.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_RearingFireballsLanding, "GameplayCue.Dragon.RearingFireballsLanding", "The shock wave on the floor as the dragon's forepaws land after RearingFireballs. Holds its dust.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_IntroRoarWave, "GameplayCue.Dragon.IntroRoarWave", "The wavefront of the roar in the dragon's intro, active from the burst until the intro gives the view back.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_IntroRoarDust, "GameplayCue.Dragon.IntroRoarDust", "The dust on the floor under the roar in the dragon's intro, active until the intro gives the view back.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_TakeOff, "GameplayCue.Dragon.TakeOff", "The dragon kicks off the floor and flies up, active while its sound plays. The sound is heaviest as the hind paws leave the floor.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_RearUp, "GameplayCue.Dragon.RearUp", "The dragon's forepaws leave the floor as it rears up, active while its sound plays. The sound is heaviest as they leave the floor.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_AwakenRearUp, "GameplayCue.Dragon.AwakenRearUp", "The dragon's forepaws leave the floor before the roar of its awakening, active while the sound plays. The sound is heaviest as they leave the floor.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Wing_Beat, "GameplayCue.Dragon.Wing.Beat", "One downward beat of the dragon's wings, executed once as its sound starts. The sound is loudest as the wings fall fastest.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Wing_Open, "GameplayCue.Dragon.Wing.Open", "The dragon opens its wings as it rears up, executed once as its sound starts. Softer and lower than Wing.Beat.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_DeathFall, "GameplayCue.Dragon.DeathFall", "The dying dragon falls on the floor, executed once shortly before its chest lands. The sound and the dust hold the blow of the body and then that of the neck and the head.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Voice_Idle_Growl, "GameplayCue.Dragon.Voice.Idle.Growl", "A growl of the dragon between attacks, active while its sound plays. UBFBossVoiceComponent turns the idle voices on and off.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Voice_Idle_Exhale, "GameplayCue.Dragon.Voice.Idle.Exhale", "A heavy breath of the dragon between attacks, active while its sound plays.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Voice_Idle_ThroatGrowl, "GameplayCue.Dragon.Voice.Idle.ThroatGrowl", "A growl in the dragon's throat between attacks, active while its sound plays.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Voice_Idle_RollingGrowl, "GameplayCue.Dragon.Voice.Idle.RollingGrowl", "A rolling growl of the dragon between attacks, less often than the others, active while its sound plays.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Voice_Idle_ThroatRumble, "GameplayCue.Dragon.Voice.Idle.ThroatRumble", "A long rumble in the dragon's throat between attacks, the rarest of them, active while its sound plays.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Voice_Sleep_Inhale, "GameplayCue.Dragon.Voice.Sleep.Inhale", "The sleeping dragon draws in a breath as its chest rises, active while its sound plays.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Voice_Sleep_Exhale, "GameplayCue.Dragon.Voice.Sleep.Exhale", "The sleeping dragon lets out its breath as its chest sinks, active while its sound plays.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Voice_Brace, "GameplayCue.Dragon.Voice.Brace", "The low growl of the dragon as it takes its stance for the line breath, active while its sound plays.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Voice_Windup, "GameplayCue.Dragon.Voice.Windup", "The snarl of the dragon as a melee attack starts to wind up, active while its sound plays.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Voice_Strike, "GameplayCue.Dragon.Voice.Strike", "The bark of the dragon at the last strike of a claw swipe or a tail swipe, active while its sound plays.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Voice_Rush, "GameplayCue.Dragon.Voice.Rush", "The shout of the dragon as it starts to rush, active while its sound plays.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Voice_Dive, "GameplayCue.Dragon.Voice.Dive", "The shout of the dragon as it falls in the DiveSlam, active while its sound plays.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Voice_Death, "GameplayCue.Dragon.Voice.Death", "The scream of the dragon as it dies, active while its sound plays.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Voice_Roar_Battle, "GameplayCue.Dragon.Voice.Roar.Battle", "The long roar of the attack Roar, active while the jaws are open. The effects of the roar are in GameplayCue.Dragon.Roar.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Voice_Roar_Awaken, "GameplayCue.Dragon.Voice.Roar.Awaken", "The roar of the dragon as it awakens, active while the jaws are open. It goes on from the intro into the fight.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Voice_Roar_Rearing, "GameplayCue.Dragon.Voice.Roar.Rearing", "The roar of the dragon as it rears up before its fireballs, active while the jaws are open.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Voice_Roar_AfterBreath, "GameplayCue.Dragon.Voice.Roar.AfterBreath", "The roar of the dragon as it lifts its head after the line breath, active while the jaws are open.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Voice_Roar_BeforeSweep, "GameplayCue.Dragon.Voice.Roar.BeforeSweep", "The roar of the dragon as it lifts its head before the flame sweep, active while its sound plays.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Voice_Breath, "GameplayCue.Dragon.Voice.Breath", "The voice of the dragon as a flame starts to pour, active while its sound plays.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Dragon_Voice_Fireball, "GameplayCue.Dragon.Voice.Fireball", "The short voice of the dragon as it throws one fireball, active while its sound plays.");

	TConstArrayView<FGameplayTag> GetRootTags()
	{
		static const FGameplayTag Roots[] = { InputTag, Ability, State, Damage, Hit, Hitzone, Event, SetByCaller, Cooldown, Effect };
		return Roots;
	}

	TConstArrayView<FGameplayTag> GetAllTags()
	{
		static const FGameplayTag All[] = {
			InputTag, InputTag_Attack_Light, InputTag_Move, InputTag_Look_Stick, InputTag_Look_Mouse, InputTag_LockOn, InputTag_Walk,
			InputTag_Dodge, InputTag_Dodge_DodgeRoll, InputTag_Dodge_Backstep, InputTag_Dodge_Sprint, InputTag_Guard, InputTag_Flask, InputTag_Pause,
			UIAction_Pause, UIAction_Back,
			Ability, Ability_Player_Dodge_DodgeRoll, Ability_Player_Dodge_Backstep, Ability_Player_Movement_Sprint, Ability_Player_Attack, Ability_Player_Attack_Light,
			Ability_Player_Reaction_HitReact, Ability_Player_Reaction_Death, Ability_Player_Guard, Ability_Player_Guard_Shield, Ability_Player_Reaction_GuardHit, Ability_Player_Reaction_GuardBreak,
			Ability_Player_Recover, Ability_Player_Recover_Flask,
			State, State_Sprint, State_LockOn, State_Dodge, State_IFrames, State_StaminaRegenDelay,
			State_Attack, State_CancelWindow, State_CancelWindow_Attack, State_CancelWindow_Dodge, State_CancelWindow_Move, State_InputWindow, State_InputWindow_Dodge, State_InputWindow_Flask, State_HitWindow, State_TurnWindow,
			State_HitReact, State_Dead, State_CancelWindow_Guard, State_Guard, State_GuardHit, State_GuardBreak, State_Recovering, State_CancelWindow_Flask, State_WeaponHidden, State_FlaskVisible, State_IntroPending, State_Dormant, State_Awaken,
			Damage, Damage_Guarded, Damage_Fire, Hit, Hit_Shockwave, Hitzone, Event, Event_Hit, Event_Damaged, Event_Death, Event_Awaken, Event_GuardHit, Event_GuardBreak, SetByCaller, SetByCaller_AttackMultiplier, SetByCaller_StaminaCost, SetByCaller_Duration, Cooldown, Cooldown_Dragon_RightClawSwipe, Cooldown_Dragon_LeftClawSwipe, Cooldown_Dragon_TurnLeftClawSwipe, Cooldown_Dragon_TurnRightClawSwipe, Cooldown_Dragon_TailSwipeDouble, Cooldown_Dragon_RightClawAndBiteCombo, Cooldown_Dragon_RightClawSlam, Cooldown_Dragon_LeftClawSlam, Cooldown_Dragon_Roar, Cooldown_Dragon_RearingFireballs, Cooldown_Dragon_LineBreath, Cooldown_Dragon_FlameSweep, Cooldown_Dragon_BackJump, Cooldown_Dragon_BackJumpBreath, Cooldown_Dragon_Relocate, Cooldown_Dragon_RushCombo, Cooldown_Dragon_NoAttack,
			Effect, Effect_ContinuousDrain, GameplayCue_HitStop, GameplayCue_Hit_Slash, GameplayCue_Hit_Fire, GameplayCue_Player_Death_Dissolve, GameplayCue_Player_Footstep,
			GameplayCue_Player_Swing_Light1, GameplayCue_Player_Swing_Light2, GameplayCue_Player_Swing_Light3, GameplayCue_Player_DodgeRoll, GameplayCue_Player_Backstep,
			GameplayCue_Player_Hit_Stagger, GameplayCue_Player_Hit_SmallBlow, GameplayCue_Player_Hit_LargeBlow, GameplayCue_Player_Hit_Faceplant,
			GameplayCue_Player_Hit_Fire_Stagger, GameplayCue_Player_Hit_Fire_SmallBlow, GameplayCue_Player_Hit_Fire_LargeBlow, GameplayCue_Player_Hit_Fire_Faceplant, GameplayCue_Player_Death, GameplayCue_Player_GuardRaise, GameplayCue_Player_GuardHit, GameplayCue_Player_GuardBreak, GameplayCue_Player_LockOn_Acquire, GameplayCue_Player_LockOn_Switch, GameplayCue_Player_LockOn_Release, GameplayCue_Player_Flask_Drink, GameplayCue_Player_Flask_Heal,
			GameplayCue_Dragon_Roar, GameplayCue_Dragon_Breath, GameplayCue_Dragon_FlameSweep, GameplayCue_Dragon_BackJumpBreath, GameplayCue_Dragon_DiveSlam, GameplayCue_Dragon_RushCombo, GameplayCue_Dragon_ClawSlam, GameplayCue_Dragon_ClawSlamPress, GameplayCue_Dragon_Footfall_Heavy, GameplayCue_Dragon_Footfall_Light, GameplayCue_Dragon_Footfall_Awaken, GameplayCue_Dragon_Swing_ForeLeft, GameplayCue_Dragon_Swing_ForeRight, GameplayCue_Dragon_Swing_Tail, GameplayCue_Dragon_Swing_TailSweep, GameplayCue_Dragon_Bite, GameplayCue_Dragon_Fireball, GameplayCue_Dragon_FireballLaunch, GameplayCue_Dragon_FireballExplosion, GameplayCue_Dragon_RearingFireballsLanding, GameplayCue_Dragon_IntroRoarWave, GameplayCue_Dragon_IntroRoarDust,
			GameplayCue_Dragon_Voice_Idle_Growl, GameplayCue_Dragon_Voice_Idle_Exhale, GameplayCue_Dragon_Voice_Idle_ThroatGrowl, GameplayCue_Dragon_Voice_Idle_RollingGrowl, GameplayCue_Dragon_Voice_Idle_ThroatRumble, GameplayCue_Dragon_Voice_Sleep_Inhale, GameplayCue_Dragon_Voice_Sleep_Exhale, GameplayCue_Dragon_Voice_Brace, GameplayCue_Dragon_Voice_Windup, GameplayCue_Dragon_Voice_Strike, GameplayCue_Dragon_Voice_Rush, GameplayCue_Dragon_Voice_Dive, GameplayCue_Dragon_Voice_Death,
			GameplayCue_Dragon_TakeOff, GameplayCue_Dragon_RearUp, GameplayCue_Dragon_AwakenRearUp, GameplayCue_Dragon_Wing_Beat, GameplayCue_Dragon_Wing_Open, GameplayCue_Dragon_DeathFall, GameplayCue_Dragon_Voice_Roar_Battle, GameplayCue_Dragon_Voice_Roar_Awaken, GameplayCue_Dragon_Voice_Roar_Rearing, GameplayCue_Dragon_Voice_Roar_AfterBreath, GameplayCue_Dragon_Voice_Roar_BeforeSweep, GameplayCue_Dragon_Voice_Breath, GameplayCue_Dragon_Voice_Fireball };
		return All;
	}
}
