# 개요

이 문서는 정해진 것만 적는다. 소스 폴더, 태그 계층, 에셋 접두사, `Content/_BossFight/` 안쪽 폴더의 규약은 아래에 있다. `Content/`를 나누는 규칙은 [ADR 0040](../developing/decisions/0040-split-content-by-origin-and-keep-unused-fab-assets-out-of-git.md)에서 정했다. `context/`와 저장소 밖 공유 폴더의 자료는 여기에 없다.

## 기술 선택

| 영역 | 쓰는 것 | 쓰지 않는 것 | 근거 |
|---|---|---|---|
| 전투 | GAS. ASC를 플레이어와 보스 캐릭터에 직접 둔다 | 리플리케이션, 클라이언트 예측 | [ADR 0001](../developing/decisions/0001-single-player-only-with-standard-gas-structure.md) |
| 보스 AI | StateTree. 무엇을 할지는 트리가 정한다 | Behavior Tree, C++의 패턴 선택 | [ADR 0026](../developing/decisions/0026-boss-statetree-owns-pattern-choice-too.md) |
| 입력 | Enhanced Input → 어빌리티 입력 태그 | 액션별 직접 바인딩 | [ADR 0009](../developing/decisions/0009-route-player-input-through-ability-input-tags.md) |
| 이동 | `CharacterMovementComponent`, 몽타주 루트모션, Motion Warping | Mover, 모션 매칭, GASP | |
| 애니메이션 | AnimBP 애님 그래프(블렌드스페이스, Orientation Warping). 판단 계산은 `UBFPlayerAnimInstance`의 C++ | 애님 그래프 안의 각도 계산 | [game-rules.md](../game-rules.md)의 "애니메이션 구현 기준" |
| 판정 | 프레임 사이 무기 소켓 스윕 | 단일 프레임 트레이스, 오버랩 이벤트 | [ADR 0010](../developing/decisions/0010-frame-to-frame-socket-sweeps-with-bone-hitzones.md) |
| 카메라 | Gameplay Cameras 플러그인, C++ 디렉터 | 전투 코드에서 플러그인 API 직접 호출 | [ADR 0006](../developing/decisions/0006-gameplay-cameras-plugin-behind-a-request-boundary.md) |
| 드래곤의 피격 반응 | 재생 중인 애니메이션 위에 더하는 계산한 포즈. 아래 "드래곤의 피격 반응"에 있다 | 살아 있는 드래곤의 물리 반응 | [ADR 0034](../developing/decisions/0034-dragon-hit-reaction-as-a-computed-pose-over-the-playing-animation.md) |
| 피격 물리(드래곤 제외) | `PhysicalAnimationComponent` | 사망 외의 전신 래그돌 | |
| UI | UMG, MVVM, CommonUI | 위젯 이벤트 그래프의 로직 | [ADR 0011](../developing/decisions/0011-ui-with-mvvm-and-commonui.md) |
| 로직 | C++ | 블루프린트 이벤트 그래프 | [ADR 0003](../developing/decisions/0003-game-logic-in-cpp-assets-hold-data-only.md) |
| 에디터 제어 | 엔진 내장 Epic MCP | 자체 툴셋(논의 후에만) | [ADR 0002](../developing/decisions/0002-engine-built-in-mcp-as-the-only-editor-bridge.md) |

## 데이터 흐름

### 플레이어의 공격 한 번

1. `IA_AttackLight`가 입력 태그 `InputTag.Attack.Light`로 바뀐다. 아래 "입력 태그 경로"에 있다.
2. ASC의 선입력 버퍼가 태그에 묶인 어빌리티의 정책을 본다. Stamina가 0이면 입력을 버린다. 막는 상태 태그가 없거나 캔슬 타이밍 태그가 열려 있으면 바로 실행한다. 막혀 있으면 마지막 태그와 시각을 보관했다가 막힘이 풀리는 프레임에 실행한다. 공격의 회피 입력 접수 구간에 누른 구르기와 백스텝은 유효 시간으로 만료하지 않는다. 아래 "선입력 버퍼"에 있다.
3. ASC가 무기 정의가 부여한 `UBFMeleeAttackAbility`를 발동한다. 어빌리티는 공격 정의의 Stamina를 빼고 몽타주를 시작 위치와 재생 속도로 재생한다. 어빌리티가 켜져 있는 동안 누름이 들어오면 연계의 다음 공격으로 넘어간다. 아래 "근접 공격"에 있다.
4. 몽타주의 AnimNotifyState가 상태 태그를 부여하고 회수한다. 공격 몽타주의 태그는 `State.TurnWindow`, `State.HitWindow`, 캔슬 타이밍 다섯(`State.CancelWindow.Attack`, `.Dodge`, `.Move`, `.Guard`, `.Flask`), 회피 입력 접수 구간(`State.InputWindow.Dodge`)이다. 구르기와 백스텝 몽타주의 태그는 `State.IFrames`, 같은 캔슬 타이밍 다섯, 회피 입력 접수 구간이다. Hyper Armor는 아직 없다.
5. `State.TurnWindow` 동안 캐릭터가 몸을 이동 입력이나 록온 대상 쪽으로 돌린다.
6. 판정 구간 동안 플레이어의 `UBFHitSweepComponent`가 프레임 사이의 검 위치를 `HitDetection` 채널로 스윕한다. 한 판정 구간에서 이미 맞은 액터는 제외한다. 아래 "판정"에 있다.
7. 스윕이 맞힌 액터마다 공격자의 ASC에 `Event.Hit`를 보낸다. 공격 어빌리티가 대상에 데미지 이펙트를 건다.
8. 데미지 이펙트의 실행 계산 `UBFDamageExecution`이 HP 피해를 계산한다. 아래 "피해"에 있다.
9. 공격 어빌리티가 히트스톱 큐 `GameplayCue.HitStop`을 실행한다. 큐가 공격자와 대상의 시간 배율을 낮추고 대상의 메시를 흔든다. 아래 "히트스톱"에 있다.
10. 캔슬 타이밍이 열리면 보관된 공격, 회피, Flask 입력이 실행된다. 이동 캔슬 타이밍에 이동 입력이 있으면 공격, 구르기, 백스텝이 끝난다. 아무 입력도 없으면 몽타주가 끝날 때 공격이 끝난다.
11. 공격이 끝나거나 취소되면 재생 태스크가 그 몽타주 인스턴스의 구간 태그를 모두 떼고 어빌리티가 판정 구간을 멈춘다. Stamina 회복 지연은 이때부터 센다.

자동 플레이와 테스트는 1번 대신 같은 태그를 ASC에 넣는다.

### 보스의 공격 한 번

무엇을 할지는 StateTree가 정하고, 몸이 어떻게 하는지는 컴포넌트와 어빌리티가 정한다([ADR 0026](../developing/decisions/0026-boss-statetree-owns-pattern-choice-too.md)).

트리 `ST_Dragon`은 보스 AI 컨트롤러(`ABFBossAIController`)의 `UStateTreeAIComponent`가 돌린다. 상태의 계층은 다음과 같다.

| 상태 | 들어가는 조건 | 하는 일 | 나가는 전이 |
|---|---|---|---|
| `Dormant` | `State.Dead`가 없다 | `Grant Tag`(`State.Dormant`). `Play Montage`(`AM_Dragon_Stand`, 반복). 똬리를 튼 채 숨 쉰다 | 보스에게 `State.IntroPending`이 없으면, 틱마다 `Distance` ≤ `Combat.AwakenDistance`일 때와 `Event.Damaged`를 받을 때 `Awaken`. `Event.Awaken`을 받으면 늘 `Awaken` |
| `Awaken` | `State.Dead`가 없다 | `Grant Tag`(`State.Awaken`). `Play Montage`(`AM_Dragon_Equip`). 끝날 때 포효의 쿨다운, 공격 없는 시간의 태그, 자리 옮기기를 막는 태그(`Cooldown.Dragon.Relocate`, `Combat.RelocateAfterAwakenSeconds` 동안)를 건다 | 끝나면 `Battle` |
| `Battle` | `State.Dead`가 없다 | 아래 자식을 순서대로 본다 | 끝나면 `Battle` |
| `Battle.Relocate` | 대상이 있고 대상에게 `State.Dead`가 없고 `StaySeconds` ≥ `Combat.RelocateAfterSeconds`이고 `Cooldown.Dragon.Relocate`가 없다 | 자식을 순서대로 보고 들어갈 수 있는 첫 자식을 고른다. `RelocateDiveSlam`, `RelocateDiveSlamBelly`, `RelocateBackJumpBreath`, `RelocateBackJumpBreathBelly`, `RelocateWalk` 순서다 | 패턴이 끝나면 `Recover`. 걷기는 아래 줄에 있다 |
| `Battle.Relocate.RelocateWalk` | 없다(받침) | `Pick Open Place`(`Combat.Relocate…`의 거리와 각도). 고른 자리와 그 각도(`SignedAngle`)를 자식들이 쓴다 | 첫 자식 `RelocateAim`에서 시작한다 |
| `RelocateWalk.RelocateAim` | 없다 | 태스크가 없다. 자식의 진입 조건은 부모가 자리를 고르기 전에 검사되므로, 돌지 걸을지를 이 상태의 전이 조건이 정한다. 부모의 태스크가 돌고 있어 저절로 끝나지 않으므로 전이는 틱마다 본다 | 틱마다 대상에게 `State.Dead`가 있으면 `Wait`. 고른 자리의 각도가 `Locomotion.TurnStartAngle` 이상이면 `RelocateTurn`, 아니면 `RelocateStep` |
| `RelocateWalk.RelocateTurn` | 없다 | `Turn To Place`. 한 번 돈다 | 끝났을 때 대상에게 `State.Dead`가 있으면 `Wait`, 아니면 `RelocateStep` |
| `RelocateWalk.RelocateStep` | 없다 | `Walk To Place`(`Combat.RelocateWalkMaxSeconds`). 끝날 때 공격 없는 시간의 태그를 건다 | 틱마다 대상에게 `State.Dead`가 있으면 `Wait`. 끝나면 `Turn`, 플레이어가 앞에 있으면 `Battle` |
| `Battle.Attack` | 대상에게 `State.Dead`가 없고 자식 하나 이상이 자격을 얻는다 | 자식은 패턴마다 하나고, 포효(`Roar`, `RoarWhenIdle`), 백점프 브레스(`BackJumpBreath`, `BackJumpBreathBelly`), 고속 낙하(`DiveSlam`, `DiveSlamBelly`)만 둘이다. 자격을 얻은 자식 가운데 하나를 `Weight`에 비례해 무작위로 고른다 | 패턴이 끝나면 `Recover` |
| `Battle.Turn` | 대상에게 `State.Dead`가 없고 `\|SignedAngle\|` ≥ `Locomotion.TurnStartAngle` | `Turn To Target`. 한 번 돈다 | 끝나면 `Battle` |
| `Battle.Approach` | 대상이 있고 대상에게 `State.Dead`가 없고 `Distance` > `Combat.ApproachStartDistance` | `Approach Target`(`Combat.ApproachStopDistance`) | 틱마다 대상에게 `State.Dead`가 있으면 `Wait`. 틱마다 `Attack`. 뽑을 패턴이 없으면 전이가 실패하고 접근이 이어진다. 틱마다 각도가 문턱 이상이면 `Turn` |
| `Battle.Wait` | 없다(받침) | 엔진 `Delay`(`Combat.ReselectSeconds`) | 끝나면 `Battle` |
| `Battle.Recover` | 패턴의 완료 전이로만 든다 | 엔진 `Delay`(`Combat.RecoverSeconds` ± `RecoverDeviationSeconds`) | 끝나면 `Battle` |
| `Dead` | `Root`가 `Event.Death`를 받는다(우선순위 High) | `Play Montage`(`AM_Dragon_Death`). 마지막 자세로 멈춘다 | 없다 |

공격 하나는 다음 순서로 지나간다.

1. 전역 태스크 `Boss Target Info`가 틱마다 값을 낸다.
   - 대상, 대상이 있는지, 거리, 부호 있는 각도
   - 설정 에셋 `DA_Dragon_Combat`(`Combat`)과 `DA_Dragon_Locomotion`(`Locomotion`)
   - 대상이 지정한 거리 안에 이어서 머무른 시간(`DwellSeconds`). 거리를 나가면 0부터 다시 센다
   - 보스가 한자리에 머무른 시간(`StaySeconds`). 세기 시작한 자리에서 `Combat.RelocateRadius`를 벗어나면 그 자리에서 0부터 다시 센다(`BFBossLocomotionRules::AdvanceStay`)
   - 대상이 없으면 거리는 float 최대값이고 각도는 0이다. 그래서 `Dormant`에서 깨지 않고 `Battle`에서는 `Wait`만 돈다
   - 대상이 죽어 있으면(`State.Dead`) `Battle`에서는 `Wait`만 돈다. 죽는 순간 하던 패턴과 회전은 끝까지 하고, 접근은 바로 멈춘다
2. `Attack`이 패턴 상태 하나를 고른다. 선택 방식은 엔진의 `Try Select Children At Random Weighted By Utility`다.
   - 패턴 상태의 진입 조건은 거리, 각도, 머무른 시간, 쿨다운 태그(`Cooldown.Dragon.<패턴>`)다.
   - 각도는 `|SignedAngle|`로 견준다. 한쪽 옆만 맡는 패턴(`TurnLeftClawSwipe`, `TurnRightClawSwipe`, `FlameSweep`)은 `SignedAngle`의 부호를 보는 조건을 하나 더 갖는다. 음수가 왼쪽이다.
   - 몸 돌리며 할퀴기 둘(`TurnLeftClawSwipe`, `TurnRightClawSwipe`)은 각도에 따라 최소 거리가 다르다. 거리와 각도의 묶음을 한 괄호 안에서 `OR`로 잇는다. 묶음마다 상태를 나누면 가중치와 쿨다운을 여러 곳에 적어야 해서 나누지 않았다.
   - 백점프 브레스는 정면(`BackJumpBreath`)과 배 밑(`BackJumpBreathBelly`)을 상태 둘로 나눈다. 두 상태의 자리는 겹치지 않는다. 공격 정의와 쿨다운 태그(`Cooldown.Dragon.BackJump`)는 같다.
   - 고속 낙하(`DiveSlam`, `DiveSlamBelly`)는 백점프 브레스와 진입 조건이 모두 같다. 쿨다운 태그도 같이 쓴다. 자리만 보고 둘을 가릴 수 없게 하려는 것이다. 다르면 테스트(`BossFight.Dragon.AI.DiveSlamHasThePlacesOfBackJumpBreath`)가 실패한다. 다른 것은 이동 검사의 거리(24.5m와 30m)다. 가중치는 0.5씩이다.
   - 백점프 브레스가 끝나면 `Cooldown.Dragon.BackJumpBreath`를 건다. 고속 낙하가 끝나면 같은 태그를 0초로 걸어서 지운다. 이 태그가 있으면 백점프 브레스는 고속 낙하의 30m가 막혔을 때만 들어간다. 조건은 자식 상태 `JumpBack`에 있어서, 막힌 불 대신 낙하가 다시 뽑힌다.
   - `Relocate`의 패턴 자식은 `Attack`의 같은 패턴과 조건, 쿨다운이 같다. 조립 스크립트의 `pattern_state`가 둘을 같은 줄에서 만든다.
   - 옮겨 갈 자리가 필요한 패턴은 자식 상태에 `Can Reach In Arena` 조건을 둔다. 조건은 보스가 보는 방향에서 잰 각도와 거리를 값으로 받고 `ABFArenaBoundary::CanReach`를 부른다. 거리는 클립의 루트 이동과 같아야 한다. 고속 낙하는 뛰는 토막(`Start`)의 이동만 본다. 내리꽂는 자리는 플레이어에 달렸고, 그쪽 경계는 미끄러짐을 줄여 지킨다. 다르면 테스트(`BossFight.Dragon.AI.BackJumpNeedsTheRoomOfItsClip`)가 실패한다.
   - 돌진 연속 공격(`RushCombo`)은 뛰기 전에 플레이어 쪽으로 돈다. 그래서 이동 검사의 각도를 `SignedAngle`에 묶는다. 거리는 클립의 루트가 가장 멀리 간 자리(25.5m)다. 끝나는 자리(22.35m)로 검사하면 가는 길에 경계를 넘을 수 있다. 다르면 테스트(`BossFight.Dragon.AI.RushComboNeedsTheRoomOfItsClip`)가 실패한다. 검사는 고를 때 한 번 하고 그 뒤 1.58초 동안 플레이어를 따라 돈다. 경계 가까이에서 플레이어가 바깥쪽으로 질주하면 뛰는 방향이 최대 22° 벗어나고, 드래곤이 자기 고리에 막혀 클립과 최대 약 6.8m 어긋난다. 벽까지는 22m 넘게 남는다(PIE에서 잼). 그대로 둔다(사용자, 2026-12-24).
   - 이 조건을 패턴 상태에 두지 않는 까닭은 로그다. 엔진은 앞 조건이 틀려도 한 상태의 조건을 모두 본다. 자식 상태에 두면 그 패턴이 뽑혔을 때만 검사하고, 자리가 없으면 엔진이 그 패턴을 빼고 다시 뽑는다. 막힐 때마다 `BFBossMove blocked` 로그가 남는다.
   - 가중치는 상태의 `Weight`다. 패턴 상태마다 상수 1인 Consideration이 있다. Consideration이 없는 상태는 점수가 0이라 뽑히지 않는다.
   - 쿨다운 태그는 엔진의 `Has Tag`가 아니라 `Has Owned Tag`로 본다. `Has Owned Tag`는 테스트할 때 액터의 ASC를 읽는다. `Actor`를 묶지 않으면 보스이고, 대상의 `State.Dead`를 보는 조건은 `Actor`를 전역 태스크의 `Target`에 묶는다. 전역 태스크의 출력은 틱 처음에 복사되므로 같은 틱에 붙은 태그를 놓친다.
3. 패턴 상태의 `Activate Attack`이 `UBFBossCombatComponent::StartAttack`을 부른다. 전투 컴포넌트가 `UBFBossAttackAbility`를 `TriggerAbilityFromGameplayEvent`로 켜고 공격 정의(`UBFBossAttackDefinition`)를 페이로드의 `OptionalObject`로 넘긴다. 태스크는 틱을 돌지 않는다. 어빌리티가 끝났다는 델리게이트로 끝난다. 어빌리티를 켜지 못하거나 취소되면 실패로 끝난다.
4. 공격 정의에 선택 연결(`OptionalLinkFrom`, `OptionalLinkTo`, `OptionalLinkChance`)이 있으면 어빌리티가 발동마다 한 번 굴린다. 걸리면 `Montage_SetNextSection`으로 그 연결을 건다. 일어서 화염구의 2발과 3발이 이것이다. 고속 낙하는 떠서 날갯짓하는 토막을 절반의 확률로 건너뛴다.
5. 어빌리티가 이동 컴포넌트에 추적을 건다(`BeginAttackTracking`). 추적 속도는 공격 정의의 `TrackingRate`다. 0이면 대상 쪽으로 돌지 않는다. `TrackingStart`가 0보다 크면 몽타주가 그 위치에 닿을 때까지 돌지 않는다. 고속 낙하가 뒤로 뛰는 동안 검사한 방향을 지키는 데 쓴다. 공격 정의에 회전 곡선(`TrackingCurve`)이 있으면 추적 속도를 곡선의 비율로 나누어, 앞발을 옮기는 동안 몰아서 돈다(`SetTurnCurve`, `FBFBossTurnCurve`). 비율은 실제로 재생하는 시간의 평균이 1이 되게 맞춘다. 그래서 곡선이 있어도, 선택 연결이 토막을 건너뛰어도 프레임 길이가 고르면 `TrackingRate` × 도는 시간보다 많이 돌지 않는다. 이번 프레임의 길이로 잰 비율을 다음 프레임에 쓰므로, 프레임이 끊기면 조금 넘을 수 있다. 다 돌아갈 즈음에는 남은 각도 ÷ `TrackingEaseSeconds`로 속도를 줄인다. 곡선은 조립 스크립트의 `turn_curve.py`가 클립에서 앞발을 옮기는 때를 읽어 만든다. 곡선이 없으면 속도가 일정하다. 클립의 루트 회전은 그대로 재생한다. 고정할 몽타주 위치(첫 판정 구간의 시작 − 공격 정의의 `FacingLockLead`)를 넘긴다(`SetFacingLockPosition`). 판정 구간은 몸의 판정 구간과 날아가는 판정의 방출 구간을 함께 센다(`FindFirstAttackStart`). 그래서 날아가는 판정만 있는 브레스도 방출 전에 고정한다. 그 뒤에 몽타주를 재생한다. 이동 컴포넌트가 틱마다 몽타주 위치를 보고 그 위치에 닿으면 방향을 고정한다(`LockFacing`). 공격 정의의 `HitTrackingRate`가 0보다 크면 고정 뒤에도 그 속도로 대상을 따라 돈다(판정 중 추적). `HitTrackingEnd`가 있으면 마지막 판정 구간이 끝난 뒤 속도를 줄여 그 위치에서 멈춘다. 할퀴고 물기가 쓴다. 월드 시간이 아니라 몽타주 위치로 판단하므로 고정 전에 히트스톱이 걸리거나 재생 속도가 1이 아니어도 고정은 판정 구간과 같은 거리를 둔다.
   - 고속 낙하는 Motion Warping으로 루트 이동을 플레이어 자리에 맞춘다. 높이는 골반의 애니메이션이라 워핑하지 않는다.
   - 몽타주에 워핑 구간이 셋 있다. 활강(`BossDiveGlide`)이 거리 변화의 80%를, 충돌까지(`BossDiveImpact`)가 나머지를, 미끄러짐(`BossDiveStop`)이 멈출 자리를 맡는다. 목표 셋은 `BFBossDiveRules::PlanPath`가 계산한다.
   - 플레이어까지의 거리를 `MaxDistance`(58m)로 자르고 몸의 앞과 옆으로 나눈다. 앞 거리만 `MinDistance`(22m)까지 늘린다. 충돌할 때의 루트는 그 앞 거리에서 `ImpactReach`(12.7m)를 뺀 자리다. 그래서 플레이어가 드래곤 밑이나 뒤에 있어도 루트는 앞으로 9.3m 이상 가고, 옆으로는 플레이어의 자리만큼만 간다.
   - 고속 낙하의 목표는 추적하는 동안 틱마다 다시 정하고 방향을 고정할 때 굳는다. 구간이 열린 틱에 목표가 없으면 엔진이 그 구간의 워핑을 끝까지 끄므로 미리 정해 둔다.
   - 충돌할 때의 충격파는 공격 정의의 `Shockwave`다. 아래 "충격파"에 있다.
   - 돌진 연속 공격은 타마다 다시 겨눈다. 공격 정의의 `Aims`에 타마다 한 줄이 있고, 몽타주에는 타 사이마다 이동과 회전을 함께 바꾸는 워핑 구간이 있다.
   - 구간은 땅을 짚은 발이 없거나 하나뿐인 때에 둔다. 클립의 남은 길을 짚은 발(`Pivot`)을 축으로 돌리고, 축에서 맞는 자리(`Reach`)로 가는 방향으로 민다. 그래서 짚은 발이 끌리는 거리는 민 거리를 넘지 않는다. 계산은 `BFBossAimRules::PlanEnd`가 한다.
   - 한 줄의 목표는 그 줄의 `LockPosition`까지 틱마다 다시 정한다. 방향 고정과 따로 간다. 변화의 한계는 구간이 열릴 때 클립이 갈 자리에서 센다.
   - 클립보다 길어지는 거리만 경계로 자른다. 짧아지는 거리와 회전은 자르지 않는다. 회전으로 경계에 닿으면 드래곤이 자기 고리에 막힌다.
   - 공격이 끝나거나 끊기거나 재도전하면 목표를 지운다. 남으면 같은 이름의 구간이 있는 다음 몽타주가 옛 자리로 끌려간다.
6. 몽타주의 판정 구간이 스윕 컴포넌트를 본 도형 모드로 돌린다(아래 "본 도형 판정"). `Event.Hit`를 받으면 피해와 히트스톱 큐를 맞은 쪽에 건다. 경로는 플레이어 공격과 같은 `BFDamageApplication::ApplyAttackDamage`다. 한 판정 구간 안에서 이미 맞힌 액터는 다시 맞히지 않는다. 판정 구간마다 맞힌 목록을 따로 둔다. 두 구간에 모두 맞은 대상은 피해를 두 번 받는다. 어빌리티는 스윕 컴포넌트의 구간 번호(`GetHitWindowSerial`)가 바뀌면 목록을 비운다. 피해에 쓰는 플레이어 공격 정의는 구간마다 고른다. 어빌리티가 시작할 때의 구간 번호를 적어 두고, 이번 발동에서 몇 번째로 열린 구간인지(0부터)로 `GetHitAttackForWindow`를 부른다. 그 구간의 `WindowHitAttacks` 칸이 있으면 그것을, 없거나 비었으면 `HitAttack`을 쓴다. 구간이 하나인 공격은 `WindowHitAttacks`를 비워 둔다. 도형도 구간마다 고를 수 있다. 공격 정의의 `WindowShapes`에 그 구간의 목록이 있으면 스윕 컴포넌트가 구간이 열릴 때 그 목록으로 바꾸고, 없거나 비었으면 `Shapes`를 쓴다(`BFBoneSweepRules::SelectWindowShapes`).
7. 몽타주의 `UBFAnimNotifyState_BossProjectile`이 보스의 `UBFBossProjectileComponent`에 날아가는 판정(아래 "날아가는 판정")을 내게 한다. 피해는 같은 `ApplyAttackDamage` 길이다. 연출은 `UBFAnimNotify_GameplayCue`(한 번 실행)와 `UBFAnimNotifyState_GameplayCue`(구간 동안 켬)가 GameplayCue로 낸다. 큐는 로컬로만 낸다(`UGameplayCueManager`의 `NonReplicated` 함수).
8. 패턴 상태가 끝나면 `Set Tag Cooldown`이 `Cooldown.Dragon.<패턴>` 태그를 정한 초만큼 붙인다. 성공과 실패를 가리지 않는다. 실패한 패턴이 바로 다시 뽑히는 것을 막는다. 쿨다운은 공격이 끝난 때부터 센다. 같은 때에 공격 없는 시간의 태그 `Cooldown.Dragon.NoAttack`도 붙인다. 그다음 `Recover`로 간다.

#### 공격이 없을 때의 포효

`RoarWhenIdle`은 쓸 공격이 없는 자리에 붙은 플레이어에게 쿨다운 중에도 포효하는 상태다. 규칙은 [game-rules.md](../game-rules.md)의 "포효"에 있다.

- 공격 정의, 거리, 가중치, 쿨다운은 `PATTERNS`의 `Roar` 줄을 그대로 쓴다.
- 진입 조건은 넷이다. 거리가 포효의 최대 거리 이하다. 그 거리 안에 머무른 시간이 `NO_ATTACK_SECONDS` 이상이다. `Cooldown.Dragon.NoAttack`이 없다. `Cooldown.Dragon.Roar`가 있다.
- 마지막 조건 때문에 `Roar`와 `RoarWhenIdle`은 함께 자격을 얻지 않는다.
- `Cooldown.Dragon.NoAttack`은 모든 패턴 상태, `RelocateStep`, `Awaken`이 끝날 때 `NO_ATTACK_SECONDS` 동안 붙는다. 머무른 시간과 이 태그가 같은 상수를 쓴다.
- 재도전하면 `ResetForRetry`가 `Cooldown` 태그를 모두 지우고 트리를 다시 켠다. 그래서 두 시간이 모두 0부터 시작한다.

#### 값의 자리

| 값 | 자리 |
|---|---|
| 패턴마다의 거리, 각도, 쿨다운, 가중치, 머무른 시간 | 트리 노드에 바로 적는다. 원본은 `build_dragon_statetree.py`의 `PATTERNS`다 |
| 패턴이 맡는 쪽(왼쪽, 오른쪽)과 각도마다 다른 최소 거리 | 트리 노드에 바로 적는다. 원본은 `build_dragon_statetree.py`의 `SIDES`와 `NEAR`다 |
| 공격이 없을 때 포효하기까지의 시간 | 트리 노드에 바로 적는다. 원본은 `build_dragon_statetree.py`의 `NO_ATTACK_SECONDS`다 |
| 깨어나는 거리, 접근 거리, 회복 시간, 다시 고르는 간격, 자리를 옮기는 시간·거리·각도, 비켜 걷는 옆 거리 | `DA_Dragon_Combat`. 원본은 `build_dragon_combat.py`다 |
| 회전 시작 각도 | `DA_Dragon_Locomotion` |
| 공격의 몽타주, 판정, 피해 | `DA_Dragon_Attack_*` |

- 접근을 멈추는 거리(1050cm)는 `RightClawSwipe`, `LeftClawSwipe`, `RightClawAndBiteCombo`가 함께 자격을 얻는 거리(950~1250cm) 안에 둔다. 접근을 시작하는 거리(1250cm)는 세 패턴의 끝과 같게 둔다. 그보다 멀면 1500cm까지는 `Roar` 말고 뽑을 정면 패턴이 없으므로 걸어서 다가간다. 가장 짧은 정면 패턴 `RightClawSlam`과 `LeftClawSlam`은 950cm에서 끝나므로 이 두 거리를 정하지 않는다.
- 트리는 `SourceArt/Authoring/Dragon/build_dragon_statetree.py`가 만든다. 에셋을 지우지 않고 비운 뒤 다시 채운다. 그래서 `BP_Dragon`의 참조가 유지된다. 만들 때마다 트리를 글로 뽑은 `ST_Dragon.dump.txt`를 같은 폴더에 쓴다.
- `AM_Dragon_Stand`, `AM_Dragon_Equip`, `AM_Dragon_Death`는 `build_dragon_encounter.py`가 만든다.

#### 깨어남과 사망

- `Dormant`와 `Awaken`에서도 드래곤은 피해를 그대로 받는다.
- 게임 코드는 두 상태를 태그(`State.Dormant`, `State.Awaken`)로 읽는다. 엔진의 `GetActiveStateNames`는 Shipping에 없다. 상태의 첫 태스크 `Grant Tag`가 들 때 태그를 붙이고 나갈 때 뗀다. 첫 태스크여야 하는 까닭은 앞 태스크가 실패하면 엔진이 뒤 태스크를 시작하지 않기 때문이다.
- 깨어나는 조건은 모두 `Dormant`의 전이에 둔다. 인트로를 기다리는 보스는 `State.IntroPending`을 갖고, 이 태그가 있으면 거리와 피해로 깨지 않는다. 인트로가 `ABFBossCharacter::RequestAwaken`으로 `Event.Awaken`을 보내 깨운다. 아래 "인트로"에 있다.
- `ABFBossCharacter`가 피해를 받으면 `Event.Damaged`를, HP가 0이 되면 `Event.Death`를 트리에 보낸다. 트리가 돌지 않으면 보내지 않는다. 멈춘 트리에 이벤트를 보내면 엔진이 경고를 낸다.
- HP가 0이 되면 `HandleOutOfHP`가 `State.Dead`를 붙이고 켜진 어빌리티를 끈 뒤 이벤트를 보낸다. 그 뒤로 전투 컴포넌트와 이동 컴포넌트는 공격, 회전, 접근, 추적 요청을 거절한다.
- `AM_Dragon_Death`는 자동 블렌드 아웃을 껐다. 몽타주가 마지막 자세에서 멈추고 풀리지 않는다.
- `AM_Dragon_Death`는 `AS_Dragon_Death` 전체(7.08초)를 원래 속도로 재생하고, 0.25초 표준 블렌드로 들어간다. 드래곤은 비틀거리다 HP가 0이 된 뒤 6.2초에 몸이 바닥에 닿는다(2026-12-22, Q-029).
- 공중에서 죽으면 `UBFBossDeathFallComponent`가 떨어뜨린다. 도약의 높이는 클립의 골반에 있고 캡슐은 바닥에 있다. 사망 클립은 바닥에서 시작하므로, 그냥 이으면 0.25초 블렌드 동안 8~23m를 내려온다.
  - 네 발이 모두 `AirborneFootHeight`보다 높을 때만 떨어진다. 사망 몽타주는 같은 때에 처음부터 재생한다. 승리 띠의 시각은 바뀌지 않는다.
  - 골반의 높이를 중력으로 내리고, 자세와의 차이만큼 메시의 상대 높이를 올린다. 도약하던 수평 속도는 줄이면서 잇는다. 캡슐이 경계에 막힌다.
  - 값은 `UBFBossLocomotionSettings`의 `Death Fall`이다. 재도전하면 메시를 제자리로 돌린다.
- 승리 띠는 몸이 바닥에 닿은 뒤에 나타난다. `DA_ResultScreen`의 승리 띠 `DelaySeconds`(6.5초)가 6.2초보다 길어야 한다. 사망 몽타주나 이 값을 바꾸면 `BossFight.Dragon.AI.DeathFallsBeforeVictoryBanner`가 둘을 견준다.
- `Dead`에는 끝나지 않는 엔진 `Delay`가 함께 있다. 도는 태스크가 없는 상태는 바로 끝나 다시 들기 때문이다.
- 트리가 꺼진 채 죽은 보스의 트리를 켜면 앞의 세 상태는 `State.Dead` 조건에 막힌다. 그래서 `Dead`로 간다.

### 플레이어가 맞을 때

1. 공격자의 스윕이 `HitDetection` 채널로 플레이어 메시의 피직스 바디(`PA_DC_Knight_UE5`)를 맞힌다. 메시는 이 채널에 Overlap으로 반응한다. 이동 캡슐은 반응하지 않는다. 공격자가 `Event.Hit`를 받아 플레이어에게 `GE_Damage`를 건다. 플레이어 공격의 6~9번과 같다.
2. `UBFCombatAttributeSet::PostGameplayEffectExecute`가 이펙트 전후의 HP를 `BFDamageRules::ClassifyHPChange`로 나눈다. HP가 줄고 0보다 크면 `OnDamaged`, 0이 되면 `OnOutOfHP`를 알린다. HP가 그대로이면(I-Frames, 이미 0) 아무것도 알리지 않는다.
3. `ABFCharacterBase`가 두 알림을 자기 ASC의 게임플레이 이벤트 `Event.Damaged`, `Event.Death`로 바꾼다. 이벤트의 Instigator는 이펙트의 Causer(공격자)이고 크기는 피해량이다.
4. `Event.Damaged`가 피격 반응 어빌리티(`UBFHitReactionAbility`)를 발동한다. 어빌리티는 선입력 버퍼를 비우고, 이벤트 컨텍스트의 소스 오브젝트(공격 정의)에서 피격 등급을 읽고, 공격자 위치로 방향을 골라(`BFHitReactionRules`) 등급과 방향에 맞는 몽타주를 재생한다. 진행 중인 공격, 구르기, 백스텝, 질주를 취소한다. 다시 맞으면 같은 어빌리티가 처음부터 다시 발동한다. 아래 "피격 반응"에 있다.
5. `Event.Death`가 사망 어빌리티(`UBFDeathAbility`)를 발동한다. `State.Dead`가 붙고 사망 몽타주가 재생된다. 몸이 멈추면 어빌리티가 디졸브의 순서를 건다. 다시 서기는 결과 메뉴의 `Restart`가 시작한다. 아래 "사망과 다시 서기"에 있다.
6. HUD의 ViewModel은 ASC의 HP와 MaxHP 변경을 듣고 막대 값을 바꾼다. 아래 "HP와 Stamina 막대"에 있다.

훈련 더미는 이 이벤트를 받는 어빌리티가 없다. 더미의 HP 다시 채우기는 그대로다.

가드 중에 맞으면 1번과 2번 사이에서 갈린다. 판단은 공격 어빌리티와 시험용 공격이 함께 쓰는 `BFDamageApplication::ApplyAttackDamage`가 한다.

1. `State.IFrames`가 먼저다. 무적이면 가드를 보지 않는다. 피해도 Stamina 소모도 없다.
2. 맞은 쪽의 `IsGuardingAgainst(공격자, 방향을 따지지 않는지)`가 가드를 판단한다. 플레이어는 `State.Guard`가 있고 공격자가 정면 좌우 `GuardHalfAngle`(`DA_DamageReaction`, 90°) 안에 있으면 막는다(`BFGuardRules::IsGuarding`). 각도는 피격 방향과 같은 `GetHitFromAngle`이다. 범위 밖이면 가드가 없는 것과 같다. 방향을 따지지 않는 적중은 `State.Guard`만 있으면 막는다. 고속 낙하의 충격파만 그렇다("충격파" 참고).
3. 막으면 데미지 스펙에 동적 태그 `Damage.Guarded`를 붙여 건다. 실행 계산이 가드 경감률을 더 적용하고(아래 "피해"), 어트리뷰트 세트는 HP가 0보다 크게 남아도 `OnDamaged`를 알리지 않는다(`ClassifyGuardedHPChange`). 그래서 피격 반응이 나지 않는다. HP가 0이 되면 `Event.Death`는 그대로 나온다.
4. 이펙트를 건 뒤 맞은 쪽의 `HandleGuardedHit`을 부른다. 플레이어는 `BFGuardRules::ResolveGuardStamina`로 Stamina를 정하고 `GuardCostEffect`(`GE_Player_GuardCost`, 즉시)에 공격 정의의 `GuardStaminaCost`를 `SetByCaller.StaminaCost`로 넣어 건다. Stamina 소모 치트가 켜져 있으면 깎지 않는다. 가드 소모만 0 아래로 내려간다. 하한은 `-GuardStaminaFloorScale`(`DA_DamageReaction`, 1.0) × MaxStamina다(`BFGuardRules::GetGuardStaminaFloor`). 이펙트를 거는 동안만 어트리뷰트 세트의 하한을 그 값으로 낮춘다(`SetActiveStaminaFloor`). 다른 소모와 회복은 `BFStaminaRules::ClampStamina`가 0과 지금 값 가운데 낮은 쪽에서 멈춘다. 그래서 공격, 구르기, 질주는 0 아래로 내리지 않고 회복은 0 아래에서부터 오른다(사용자, 2026-12-09).
5. Stamina가 0보다 크게 남으면 `Event.GuardHit`, 0 이하가 되면 `Event.GuardBreak`를 자기 ASC에 보낸다. 막기 전에 Stamina가 0 이하였으면 소모량과 상관없이 Guard Break다. 페이로드의 OptionalObject는 공격 정의다.
6. `Event.GuardHit`은 가드 피격 어빌리티(`UBFGuardHitAbility`)를 발동한다. `BFGuardRules::SelectGuardHitSize`가 크기(작음, 큼)를 고른다. 피격 등급이 경직이면 공격 정의의 `GuardHitSize`이고 넘어짐, 날려감, 쓰러짐이면 큼이다. 그 크기로 `AM_Player_GuardHit_Small`이나 `_Large`를 재생한다. 막은 적중은 넘어지지 않는다. 가드 어빌리티와 `State.Guard`는 그대로 남는다. 켜져 있는 동안 `State.GuardHit`을 붙인다.
7. `Event.GuardBreak`는 Guard Break 어빌리티(`UBFGuardBreakAbility`)를 발동한다. 가드 어빌리티를 취소하고 `State.GuardBreak`를 붙이고 `AM_Player_GuardBreak`(2.0초)를 재생한다. 몽타주의 `State.CancelWindow.Dodge`(1.5초~끝)에 구르기와 백스텝이 열린다. 나머지 행동은 `UBFGameplayAbility`가 `State.GuardBreak` 중에 막는다(피격 반응과 같은 `CanStartDuringHitReaction`). 몽타주의 블렌드 아웃 시작 시각을 0으로 두고 블렌드 아웃이 시작될 때 어빌리티를 끝낸다. 그래서 몽타주 길이와 같은 2.0초에 끝난다. Stamina 회복은 아래 "Stamina 소모와 회복"의 9번이다.
8. Guard Break 중에 맞으면 가드가 없는 것과 같다. 피격 반응 어빌리티가 Guard Break를 취소한다.
9. 히트스톱 큐는 막은 적중에도 나온다.

### 전투 흐름

StateTree의 상위 상태가 전투 흐름을 이룬다. 지금 있는 상위 상태는 다음과 같다.

- 대기(`Dormant`)
- 깨어남(`Awaken`). 맵을 연 뒤 첫 만남에서는 인트로가 이 상태를 화면에 담는다
- 전투(`Battle`)
- 사망(`Dead`)

한 판은 맵 `Maps/Arena`에서 돈다. 게임은 `Maps/Title/Title`에서 시작하고 타이틀 화면의 `Start`가 Arena를 연다. 아래 "타이틀 화면"에 있다.

#### 인트로

`UBFIntroSubsystem`(월드 서브시스템)이 맵을 연 뒤 첫 만남의 인트로를 맡는다(Q-008과 Q-028, 2026-12-22). 판단은 순수 함수 `BFIntroRules`에, 카메라는 `UBFIntroCameraPlayer`에 있다. 드래곤의 상태는 그대로 StateTree가 갖는다. 서브시스템은 태그와 이벤트로 부탁만 한다.

| 단계(`EBFIntroPhase`) | 하는 일 | 다음 단계로 가는 때 |
|---|---|---|
| `Waiting` | 보스에게 `State.IntroPending`을 붙이고 거리와 피해를 본다 | 플레이어가 `AwakenDistance` 안에 들거나 보스를 때린다 |
| `FadingOut` | 플레이어를 붙잡고 화면을 어둡게 한다 | 완전히 어둡다 |
| `Playing` | 시퀀스를 틀고 밝힌다. 표시 `EyesOpen`에서 눈을 뜨게 하고 `Wake`에서 보스를 깨운다 | 남은 길이가 페이드 시간이 되거나 건너뛴다 |
| `Ending` | 화면을 어둡게 한다 | 완전히 어둡다 |
| `Black` | 시퀀스를 멈추고 게임 카메라를 플레이어 뒤로 돌린다. 깨어남 몽타주를 `ResumeAwakenAtSeconds`로 옮겨, 싸움이 포효하는 자세에서 시작되게 한다. 보스의 몸에 겹친 플레이어를 밀어낸다 | 보스가 깨어 있고 `BlackSeconds`가 지났다. 늦어도 `MaxBlackSeconds` |
| `FadingIn` | 플레이어와 보스를 놓아 주고 밝힌다. 조작은 이 단계의 첫 프레임에 돌아온다. 보스는 남은 깨어남을 마치고 `Battle`에 든다 | 완전히 밝다 |
| `Done` | 없다 | 없다. 다음 인트로는 맵을 다시 열 때다 |

- 시작: 피해로 시작하면 시퀀스를 `EyeCut`부터 튼다. 같은 프레임에 플레이어가 죽었으면 인트로 없이 보스만 깨운다. 그래서 피해는 받은 자리가 아니라 다음 틱에 판단한다.
- 끝과 건너뛰기: 저절로 끝날 때와 건너뛸 때가 같은 `Ending`, `Black`, `FadingIn`을 지난다. 그래서 언제 건너뛰어도 끝 상태가 같다. 깨어남은 끊지 않고 끝까지 재생되므로 포효의 쿨다운은 `Awaken`이 끝날 때 걸린다.
- 건너뛰기 입력: `ABFHUD::HandlePausePressed`가 인트로 동안 일시 정지 키를 `TrySkip`으로 보낸다. 메뉴는 `Done`까지 열리지 않는다(`BFPauseRules::CanOpen`).
- 붙잡기: `ABFPlayerController::SetPawnInputHeld`가 폰의 입력을 끊고 누르고 있던 버튼, 스틱, 선입력 버퍼를 놓는다. 하던 공격과 구르기는 끝까지 간다. 돌려줄 때는 재도전처럼 쥔 버튼을 막고 스틱만 잇는다. 록온은 풀지 않고 `UBFLockOnComponent::SetYawHeld`로 시점만 멈춘다.
- HUD는 서브시스템의 단계를 매 틱 읽는다. 전투 HUD를 숨기는 이유(일시 정지, 결과, 인트로)는 `FBFHUDHideReasons`에 모으고, 이유가 모두 없어지면 보인다. 보스 체력 바는 `HoldsTheFight`가 끝나야 나타난다.
- 재도전: `UBFFightFlowSubsystem::StartRetry`가 먼저 `EndForGood`을 부른다. 인트로가 시작되기 전이나 도중이어도 `Done`으로 가고, 그 뒤 드래곤은 거리와 피해로 스스로 깬다.
- 맵을 떠날 때: `OnWorldEndPlay`가 시퀀스를 멈추고 끝낸다.
- 시퀀스(`Dragon/Intro/LS_Dragon_Intro_A`)는 카메라, 카메라 컷, 표시와 카메라에 거는 효과(흔들림, 화면 물결)만 갖는다. 드래곤과 플레이어를 움직이지 않는다. 카메라의 원점은 보스 캡슐의 중심이고 X가 앞이다. `build_dragon_intro.py`가 시퀀스와 `DA_Dragon_Intro`를 만든다.
- 표시: `EyeCut`은 눈 컷의 시작, `EyesOpen`은 눈을 뜨는 때, `Wake`는 몸이 움직이는 때, `FullSpeed`는 포효 컷의 시작이다. `Wake`부터 `FullSpeed`까지 깨어남 몽타주를 시안의 `AwakenPlayRate`로 재생한다. `EyesOpen`부터 `Wake`까지는 자는 동작의 마지막 `SleepLeftAtEyesOpen`초를 느리게 재생한다. 카메라 키가 이 속도들에 맞춰 구워져 있으므로 값을 바꾸면 시퀀스를 다시 만든다.
- 눈: `UBFBossAnimInstance`의 `EyesOpenAlpha`와 `EyeLookRotation`을 `ABP_Dragon`의 눈꺼풀과 눈알 노드가 읽는다. 인트로가 아닐 때는 둘 다 0이고 눈은 클립을 따른다. 노드는 `build_dragon_eyelids.py`가 넣는다.
- 포효의 흔들림: 포효 컷의 카메라 바인딩에 카메라 셰이크 트랙이 있다. `CS_Dragon_Intro_RoarBurst`와 `CS_Dragon_Intro_RoarTail`이 겹쳐 재생된다. 두 섹션은 행을 나눠야 둘 다 나온다. 시퀀스의 카메라만 흔들리고 플레이어 카메라는 흔들리지 않는다.
- 포효의 이펙트: 시안의 `Cues`가 GameplayCue와 시각, 자리를 적는다. 서브시스템이 그 시각에 큐를 켜고, 플레이어에게 화면을 돌려줄 때(`GiveBackView`) 모두 끈다. 그래서 건너뛰거나 재도전해도 남지 않고, 인트로 없이 깨어날 때는 나오지 않는다. `GC_Dragon_IntroRoarWave`는 입에서 퍼지는 굴절 파면, `GC_Dragon_IntroRoarDust`는 발밑의 먼지다.
- 화면 물결: 포효 컷의 카메라에 후처리 재질 `M_Dragon_RoarRipple`을 건다. 세기와 입의 자리는 시퀀스가 `MPC_Dragon_RoarRipple`에 키로 넣는다. 세기는 파면이 카메라에 닿을 때 가장 세고 파면이 사라질 때(`ExpandTime`) 0이 된다.
- `build_dragon_roar_fx.py`가 이펙트와 큐를 만든다. 고친 뒤에는 `build_dragon_intro.py`도 다시 돌린다.
- 동공: 메시의 동공은 비스듬히 누워 있다. `ABP_Dragon`이 두 눈알을 동공 축으로 늘 105도 돌려 세운다. 값은 `build_dragon_eyelids.py`의 `PUPIL_ROLLS`에 있다. 눈알의 중심은 본에서 0.5cm 벗어나 있어, 본을 축으로 돌리면 눈알이 0.8cm 옮겨진다. 왼쪽 눈알은 바깥으로 밀려 감은 눈꺼풀을 뚫었으므로, 왼쪽만 눈알의 중심(`ROLL_CENTERS`)을 축으로 돌린다. 오른쪽은 안으로 들어가므로 그대로 둔다.
- 윗가슴: 드래곤의 클립은 `UpperChest_l`을 쉬는 자세에서 97도 돌려 둔다. 그대로 두면 그쪽 가슴이 눌려 보인다. 거울로 뒤집은 클립에서는 `UpperChest_r`이 돌아간다. `ABP_Dragon`이 두 본의 회전을 늘 쉬는 자세로 바꾸고, 숨 쉬는 위치 변화는 클립의 것을 그대로 둔다. 노드는 눈 노드와 함께 `build_dragon_eyelids.py`가 넣는다. 본은 `RESTING_BONES`에 있다.
- 윗눈꺼풀: 드래곤의 클립은 `Eyelid_Up_l`도 쉬는 자세에서 80도 돌려 둔다. 그대로 두면 그 눈만 뜰 때 반쯤 감기고 감을 때 틈이 남는다. 거울로 뒤집은 클립에서는 `Eyelid_Up_r`이 돌아간다. 윗가슴과 같은 노드가 두 본의 회전을 늘 쉬는 자세로 바꾼다. 클립은 눈꺼풀을 위치로만 여닫으므로 깜빡이는 때는 그대로다. 노드는 인트로의 눈꺼풀 블렌드 뒤에 있어 인트로와 자는 동안에도 듣는다. `BossFight.Dragon.Eyes.LidsMatch`가 두 눈이 어긋나는 것과 자는 동안 눈알이 비치는 것을 잡는다.
- `bf.Cheat.SkipIntro`는 이 맵의 인트로를 끝난 것으로 바꾼다.

## 경계

### 카메라

전투 코드는 카메라에 요청만 보낸다. 요청의 예는 록온 대상 변경, 셰이크, 컷신 전환이다. 요청을 받는 쪽만 Gameplay Cameras API를 안다. 플러그인을 `PlayerCameraManager`와 스프링 암으로 바꿔도 전투 코드를 바꾸지 않는다.

카메라 모듈은 `Camera/` 폴더에 있고 다음으로 이뤄진다.

| 구성 | 하는 일 |
|---|---|
| `UBFCameraRequestComponent` | 요청을 받는 쪽. 플레이어 캐릭터에 붙는다. 자유 리그 요청, 록온 대상과 지점의 요청과 해제, 시점 입력을 받는다. 플레이어가 생기면 카메라 액터를 만들어 뷰 타깃으로 삼는다 |
| `UBFCameraDirector` | 카메라 에셋의 디렉터. 매 프레임 요청 컴포넌트를 읽어 자유 리그나 록온 리그를 고른다. 록온 리그에는 대상 지점을 리그 파라미터로 넘긴다 |
| `UBFCameraSettings` | 카메라 에셋, 피치 범위, 스틱과 마우스의 시점 감도를 담는 데이터 에셋(`DA_Camera`) |
| `UBFCameraAuthoringLibrary` | 에디터 모듈 `BossFightEditor`의 `Camera/`에 있는 제작 함수. 리그의 노드 트리와 파라미터를 만든다. 내장 MCP 툴로는 만들 수 없기 때문이다 |
| `CA_Player`, `CR_Free`, `CR_LockOn` | 카메라 에셋 1개와 리그 2개. `SourceArt/Authoring/CameraRigs/build_camera_rigs.py`가 만든다. 같은 파일의 `compare_camera_rigs`는 에셋을 바꾸지 않고 스크립트의 값과 견준다 |
| `UBFLockOnLimitCameraNode` | 록온 리그에서 구도 노드 뒤에 오는 카메라 노드("BF Lock-On Limit"). 최종 pitch를 제한하고 가까운 지점의 yaw를 잡아 둔다. 지점이 높이 올라가면 카메라를 낮춰 더 올려다본다. 값은 노드의 값이다 |
| `BFLockOnCameraRules` | 위 노드가 쓰는 순수 함수. 캡슐의 화면 안 비율, pitch 풀이, 지점이 올라간 정도, 카메라 낮추기, 화면 x, 잡아 둔 yaw의 한 걸음. 자동화 테스트(`BossFight.MovementAndCamera.LockOnVisibleFraction`, `LockOnPitchLimit`, `LockOnPitchStaysSmoothWithPlayerOffView`, `LockOnReleaseKeepsView`, `LockOnRaisedPoint`, `LockOnHeldYaw`)가 확인한다 |

리그는 시야각, 폰에 붙이기, 위치 지연, 붐 암, 충돌 밀어내기 노드로 이뤄진다. 시야각은 두 리그 모두 63도다. 록온 리그에는 대상을 화면 위치에 맞추는 구도 노드가 더 있다. 시점 입력은 컨트롤 회전을 바꾸고 붐 암이 컨트롤 회전을 따른다. 록온 중에는 `UBFLockOnComponent`가 컨트롤 yaw를 돌린다. 록온 중의 시점 입력은 카메라를 돌리지 않고 아래 "록온 지점 전환"에 쓴다.

위치 지연 노드(`DampenPosition`)는 카메라가 플레이어의 자리를 늦게 따라가게 한다. 세 축의 계수가 10이고 일정한 속도에서는 2 × 속도 / 10만큼 뒤에 남는다. 붐 암 앞에 있어서 시점을 돌려도 거리가 바뀌지 않는다. 재도전으로 플레이어를 옮긴 뒤에는 `UBFCameraRequestComponent::CutToPawn`이 카메라를 그 프레임에 함께 옮긴다. 부르지 않으면 카메라가 옛 자리에서 날아온다(Q-119).

록온 리그의 붐은 (-480, 0, 80)이고 지점은 화면 높이의 0.38에 온다. 구도 노드(재정렬 감쇠 15) 뒤의 `UBFLockOnLimitCameraNode`가 매 프레임 다음 순서로 최종 회전을 정한다.

1. pitch: 컨트롤 pitch + 0.6 × (구도 노드 뒤 pitch − 컨트롤 pitch)를 위 한계 45°로 자른다. 그 pitch에서 플레이어 캡슐 축의 두 끝을 그 프레임의 카메라 위치, FOV, 화면비로 투영한 화면 안 비율이 65% 아래면, 비율을 지키는 가장 큰 pitch로 내린다. 아래 한계는 `DA_Camera`의 `PitchMin`이다. yaw가 플레이어를 화면 옆으로 벗어나게 할 때는 플레이어가 화면 옆 끝에 있는 yaw로 비율을 잰다(`GetPlayerCheckYaw`). 등 뒤의 플레이어를 찾느라 카메라가 바닥을 보거나 pitch가 한 프레임에 튀지 않는다.
2. yaw: 지점의 화면 x가 가로 상자 안이면 지난 프레임의 yaw를 그대로 둔다. 상자 밖이면 구도 노드 뒤 yaw 쪽으로 감쇠 3으로 한 걸음 돌고 pitch를 다시 푼다. 상자 밖의 완충 띠(`DA_LockOn`의 `YawDeadZoneSoftWidth`, 화면 폭의 0.1) 안에서는 감쇠가 경계에서 0이고 띠 끝에서 3까지 선형으로 오른다(`BFLockOnTargeting::GetYawDeadZoneEngagement`). `YawDampingFactorFar`(15)가 0보다 크면 감쇠는 상자 반폭과 같은 거리 비율로 그 값까지 오른다. 컴포넌트가 넘긴 앞질러 돌기 속도(아래)만큼 상자 안에서도 매 프레임 돈다. 한 프레임 회전은 `MaxYawDegreesPerSecondClose`에서 `MaxYawDegreesPerSecond`까지 같은 거리 비율로 오르는 상한을 넘지 않는다(`BFLockOnCameraRules::GetYawRateCap`). 세로 위치는 yaw에 쓰지 않는다. 대상이나 지점이 바뀐 첫 프레임에는 구도 노드 뒤 yaw를 쓴다.
3. 상자 반폭은 `UBFLockOnComponent`가 매 틱 지점과 플레이어의 수평 거리로 구해(`BFLockOnTargeting::GetYawDeadZoneHalfWidth`) 요청 컴포넌트에 넘긴다(`SetLockOnYawDeadZone`). 노드는 요청 컴포넌트에서 읽는다.
4. 록온이 풀리면 마지막 회전을 그대로 내보낸다(`GetRotationWithoutPoint`). 자유 리그로 넘어가는 블렌드가 시점을 돌린다.
5. 노드의 yaw 각속도 상한(`MaxYawDegreesPerSecond`)은 180°/s이고 `MaxYawDegreesPerSecondClose`는 꺼져 있다. 상자를 벗어난 뒤 감쇠를 서서히 올리는 시간(`YawReengageSeconds`)도 꺼져 있다. 구도 노드의 `ReframeDampingFactor`는 15다.

지점이 높이 올라가면 같은 노드가 더 올려다본다(Q-122, 2026-12-28). 일어선 드래곤과 나는 드래곤의 때리는 부위가 맞기 전에 화면 위로 나가지 않게 하는 값이다.

- 올라간 정도는 지점이 플레이어의 발보다 얼마나 높은지로 정한다. 800cm(`RaisedPointStartHeight`)에서 0이고 950cm(`RaisedPointFullHeight`)에서 1이다. 서 있는 드래곤의 가슴은 540~570cm이고 일어선 드래곤의 가슴은 960cm다. 평소의 구도와 앞발 옆에서 벨 때의 구도는 바뀌지 않는다.
- 1이면 카메라를 플레이어의 둘레로 돌려 내린다. 플레이어의 중심에서 본 카메라의 각도가 6°(`RaisedMaxCameraElevationDegrees`)를 넘지 않는다. 거리는 그대로다. 이미 더 낮은 카메라는 옮기지 않는다. 카메라는 바닥에서 1.4m쯤에 온다.
- 1이면 위 1번의 0.6 대신 1(`RaisedFollowFraction`)을 쓴다. 캡슐의 화면 안 비율은 그대로 65%(`RaisedMinPlayerVisibleFraction`)다. 카메라가 낮으면 같은 비율로 약 15°까지 올려다본다. 낮추지 않으면 약 4°다.
- 0과 1 사이는 감쇠 2(`RaisedDampingFactor`)로 옮긴다. 록온을 풀어도 같은 감쇠로 돌아온다.
- 충돌 밀어내기 노드는 이 노드보다 앞에 있다. 낮춘 카메라는 벽을 다시 보지 않는다. 아레나에서는 카메라가 닿는 곳에 바위가 없다.

드래곤(`ABFBossCharacter`)의 캡슐과 메시는 `ECC_Camera`를 무시한다. 카메라의 충돌 밀어내기는 드래곤 몸, 전투 경계, 아레나의 바위에 걸리지 않는다. 아래 "전투 경계"에 있다.

### 전투 경계

`Maps/Arena`의 액터 `ABFArenaBoundary`가 전투가 일어나는 원을 정한다(Q-036, 2026-12-22). 원의 중심은 액터의 자리이고 `build_dragon_arena.py`가 정한다. 값은 `DA_Arena_Boundary`(`UBFArenaBoundarySettings`)에 있다. 반지름은 75m이고 경계는 보이지 않는다(Q-046, 2026-12-27).

고리 둘과 도착 검사가 같은 `Radius`를 따른다. 고리마다 컴포넌트가 하나다. 둘 다 높이가 `RingHeight`이고 보이지 않는다.

| 컴포넌트 | 자리 | 막는 것 |
|---|---|---|
| `PlayerBounds` | `Radius` | 플레이어의 캡슐 |
| `BossBounds` | `Radius - BossMargin` | 드래곤의 루트 캡슐 |

- 고리는 원에 내접하는 72각형이다. 안쪽 면이 원 밖으로 나가지 않는다. 막힌 캐릭터의 원점은 늘 자기 원 안에 있다.
- 액터가 고리를 `OnConstruction`과 `PostInitializeComponents`에서 만든다. 고리는 맵에 저장하지 않는다. 에셋의 값을 바꾸면 다음 PIE에 새 고리가 선다.
- `ABFArenaBoundary::GetBossRoom`은 출발 위치에서 그 방향으로 드래곤의 고리까지 남은 거리를 준다. 경계가 없는 맵에서는 제한이 없다. 고속 낙하가 미끄러질 거리를 정하는 데 쓴다.
- `ABFArenaBoundary::CanReach`는 출발 위치, 방향, 거리를 받는다. 도착 지점이 `Radius`에서 `BodyMargin`만큼 안쪽이면 참이다. 경계가 없는 맵에서는 늘 거짓이다. 순수 함수는 `BFArenaBoundaryRules`에 있다.
- 고리는 자기 오브젝트 채널을 쓴다(`BFCollisionChannels::PlayerBounds`, `BossBounds`). 채널의 기본 반응은 Ignore다. 플레이어와 드래곤의 캡슐이 생성자에서 자기 채널만 Block으로 바꾼다. 카메라와 화염구는 고리를 지나간다. `WorldStatic`이나 `WorldDynamic`이면 화염구가 빈 곳에서 터진다.
- 화염구는 바위와 바닥에서 터진다. 직선 화염 브레스와 검은 바위를 지나간다.
- 플레이어의 원 안에는 바위가 없다. 바위를 더할 때도 원 안에 두지 않는다. 어기면 `build_arena_scene.py`가 예외를 내고 맵을 저장하지 않는다. 바위는 캐릭터를 막지 않는다.
- 중심에서 83m 안에는 카메라 높이(바닥 위 10cm~6m)의 바위를 두지 않는다. 어기면 같은 스크립트가 예외를 내고 맵을 저장하지 않는다(`CAMERA_RADIUS`, `CAMERA_HEIGHTS`).
- 경계를 등지고 선 록온 카메라는 중심에서 79.0m에 있다. 카메라와 바위의 틈은 1.9m 이상이다(72방향, PIE에서 잼, 2026-12-28). Q-119 전의 `75back`에서는 81.8m였다(2026-12-27).
- 드래곤은 루트 캡슐만 막힌다. 바위를 등지면 꼬리와 날개가 바위를 뚫는다. 가장자리에 선 플레이어에게 근접 공격이 닿는 것이 더 중요해서 받아들인다(사용자 결정, 2026-12-27).
- 고리의 반지름이 0 이하이면 액터가 `Error` 로그를 남긴다. 그 고리는 아무것도 막지 않는다.
- 테스트 `BossFight.Arena.*`가 검사, 고리의 자리와 반응, 맵의 시작 자리를 확인한다.

### 아레나의 배경

`Maps/Arena`의 배경은 절벽에 둘러싸인 사막의 골짜기다(Q-046). 에셋은 `Content/_BossFight/Arena/`에 있다. 원본 Blender 파일은 저장소에 없다.

다시 만드는 순서는 다음과 같다. 스크립트는 `SourceArt/Authoring/Arena/`에 있다.

1. `export_arena_blend.py`가 Blender 파일에서 메시, 배치(`scene.json`), 바탕 텍스처를 내보낸다. `bake_arena_textures.py`가 텍스처를 합친다. 둘 다 `context/out/arena/export`에 쓴다.
2. `build_arena_assets.py`가 메시와 텍스처를 들여오고 머티리얼을 만든다.
3. `build_contact_shade.py`가 발밑 그늘의 데칼 머티리얼과 두 캐릭터의 설정을 만든다.
4. `build_arena_drifts.py`가 바위 밑에 쌓인 모래와 그 위에 놓을 잔돌의 자리를 계산한다. 바위를 바꾸면 다시 돌린다. 돌리지 않으면 5번이 예외를 낸다.
5. `SourceArt/Authoring/Dragon/build_dragon_arena.py`가 맵을 비우고 다시 짓는다. 배경은 `build_arena_scene.py`의 `dress()`가 놓는다. 바위를 더하는 자리는 그 파일의 `EXTRA_ROCKS`이고, 옮기는 자리는 `MOVED_ROCKS`다.

- 둘레는 모두 바위로 막힌다(Q-047). 내보낸 배치는 방위 142~194°에서 땅까지 열려 있다. `EXTRA_ROCKS`의 바위 231개가 이곳과 낮은 곳 여섯을 채운다. 그중 `Far` 96개는 중심에서 212~350m에 서서 절벽 사이의 틈을 막는다. 하늘은 맨 위에만 조금 남는다.
- `EXTRA_LIGHTS`의 스포트라이트 둘이 새 절벽을 비춘다.
- 그늘은 차갑고 양지는 따뜻하다. 스카이라이트와 안개의 색이 푸르다. 포스트 프로세스의 색 보정은 그늘만 조금 더 차갑게 한다(`SHADE_BELOW`, `SHADE_GAIN`). 양지의 모래, 불, 피의 색은 그대로다.
- 바닥의 색은 `floor.hlsl`에서 `spec Q-047` 주석이 있는 줄이 낮춘다. 바닥이 어두우면 바닥에서 튀어 오르는 빛이 줄어 드래곤이 어두워진다. `FillBelow`가 그만큼 채운다. 바닥의 색을 바꾸면 이 빛도 함께 맞춘다.
- 안개 카드는 중심에서 80m, 125m, 180m에 있다. 125m보다 먼 절벽은 안개에 옅어진다. 틈을 막는 바위는 그보다 앞에도 둔다.
- 바닥의 색과 결은 위에서 입힌다. 변위로 선 틈의 벽만 `floor.hlsl`의 `WALLS` 부분이 옆에서 입힌다(Q-052). 변위가 없는 `M_Arena_Ground`에는 이 부분이 없다. 벽을 가리는 식은 변위가 그려질 때만 맞는다. Nanite 테셀레이션을 끄거나 하드웨어 레이트레이싱의 hit lighting을 켜면 다시 본다.
- 잔돌과 풀의 노멀은 위쪽으로 조금 돌아가 있다(`STONE_UP`, `TUFT_UP`). 양지의 빛은 가파르게 내려온다. 그대로 두면 해를 마주 볼 때 보이는 면이 빛을 받지 못해 밝은 바닥에서 검게 보인다(Q-125).
- 바위 밑의 모래(`SM_Arena_Drifts`)는 메시 하나다(Q-125). 바위의 자리에서 계산하므로 되풀이되는 덩어리가 없다. 머티리얼 `M_Arena_Drift`는 `floor.hlsl`의 `DRIFT` 부분을 쓴다. 자리마다 바닥과 색이 같고, 얇은 곳에서는 판석이 비친다. 모래는 중심에서 80m 바깥에만 솟는다. 플레이어는 75m에서 막히고 카메라는 80m 안에 머문다. 모래와 잔돌에는 충돌이 없다.
- 바닥은 Nanite 변위로 솟는다(최대 20cm). 충돌은 평면이다. 캐릭터는 숨긴 `Floor`의 평면을 밟는다.
- 바위의 충돌은 `WorldStatic` 오브젝트의 쿼리 전용이고 모든 채널을 무시한다. 오브젝트 종류로 찾는 화염구의 스윕만 바위를 찾는다. 카메라와 캐릭터는 지나간다.
- 라이팅 채널은 셋을 나눠 쓴다.

| 채널 | 빛 | 받는 것 |
|---|---|---|
| 0 | 세상의 빛 | 모두 |
| 1 | 바닥의 햇빛 웅덩이(`FloorSun`), 기사의 하이라이트(`KnightEdge`) | 바닥, 바위, 플레이어 |
| 2 | 캐릭터만 비추는 보조광 넷(`FILL_LIGHTS`) | 드래곤, 플레이어 |

- 드래곤은 채널 1을 받지 않아 바닥의 햇빛에 밝아지지 않는다. 그러면 그림자도 생기지 않는다. `ABFBossCharacter`의 `FloorShadow`가 그림자만 드리운다. 보이지 않는 같은 메시가 채널 1에 있고 몸의 포즈를 따른다(leader pose).
- 바닥의 많은 부분은 이미 그늘이라 드리운 그림자가 보이지 않는다. `UBFContactShadeComponent`가 발과 몸통의 뼈 아래에 어두운 데칼을 둔다. 데칼은 뼈가 바닥에서 멀어질수록 옅어진다. 뼈, 닿는 깊이, 너비, 짙기는 `DA_Dragon_ContactShade`와 `DA_Player_ContactShade`(`UBFContactShadeSettings`)에 있다. 플레이어가 죽어 사라질 때는 `ABFGameplayCueNotify_DeathDissolve`가 데칼을 함께 지운다.
- 두 캐릭터의 메시는 데칼을 받지 않는다. 데칼이 몸에 묻지 않게 하기 위해서다.
- 기사의 머티리얼은 원본보다 1.2배 밝고 강철의 거칠기가 0.6배다(`build_player_death_dissolve.py`의 `apply_arena_look`). `KnightEdge`는 `FillLeft`와 방향과 세기가 같은 빛이고, 디퓨즈 없이 스페큘러(0.3)만 낸다. 둘이 갑옷과 검의 모서리에 빛을 만든다.
- 보조광 넷은 스페큘러가 0이다. 올리면 드래곤의 젖은 비늘이 반짝여 날개 뼈대에 흰 줄이 생긴다. `KnightEdge`는 드래곤이 받지 않는 채널 1에 있다.
- 싸움의 프레임은 1920×1080에서 95%가 11.4ms 안이고 GPU는 평균 7.1ms다. 2560×1440에서는 12.5ms와 7.9ms다(에디터 PIE, 내부 해상도 100%, 2026-12-27). 에디터에서는 61.1초마다 45ms쯤 끊긴다. 가비지 컬렉션 때문이다(`gc.TimeBetweenPurgingPendingKillObjects`). 패키지에서는 재지 않았다.
- 테스트 `BossFight.Character.ContactShade*`와 `BossFloorShadow`가 데칼과 그림자 메시를 확인한다. `BossFight.Arena.MaterialUsage`는 머티리얼에 저장된 사용 표시를 확인한다. 표시가 빠지면 패키지에서만 기본 머티리얼로 그려진다.

### 카메라 가까운 플레이어 페이드

카메라가 플레이어에 아주 가까우면 플레이어 면이 화면을 가리지 않게 머티리얼이 면을 지운다.

- `MF_CameraFade`(`Content/_BossFight/Player/Materials/CameraFade/`)가 픽셀 깊이로 페이드 값을 만든다. `MPC_PlayerCameraFade`의 `Hidden Distance`(40cm) 안은 0, `Fade Start Distance`(100cm) 밖은 1, 그 사이는 선형이다. 디더(`DitherTemporalAA`)로 Opacity Mask에 곱한다. 그림자 패스에서는 1이라 바닥의 그림자는 그대로다.
- 몸, 검, 방패는 죽음 디졸브의 MI 사본을 평소에도 입는다(`BP_PlayerCharacter`의 메시 컴포넌트 머티리얼 덮어쓰기). 검의 것은 피가 더해진 사본 `MI_Player_SwordBlood`다. 마스터 사본이 `MF_DeathDissolve` 뒤에 `MF_CameraFade`를 끼운다.
- Flask는 프로젝트 머티리얼이라 마스터에 바로 넣었다. 비늘(`M_Player_Flask_Scale`), 유리(`M_Player_Flask_Glass`), 내용물(`M_Player_Flask_Contents`)은 모두 불투명이라 Masked로 바꿔 디더 마스크를 쓴다. 내용물을 숨기는 `M_Player_Flask_ContentsHidden`은 늘 보이지 않으므로 그대로 둔다. `build_player_flask_bottle.py`가 병 머티리얼을 다시 만들면 페이드가 빠지므로 `fade_player_flask`를 이어서 돌린다.
- 만드는 스크립트는 `SourceArt/Authoring/PlayerCameraFade/build_player_camera_fade.py`다. 죽음 디졸브 스크립트가 마스터 사본을 다시 만들므로 그 뒤에 다시 돌린다. 그 뒤 `build_sword_blood.py`를 다시 돌린다. 검이 마스터의 사본을 쓰기 때문이다. `build_cape_embroidery.py`도 다시 돌린다. 페이드 스크립트가 망토의 자수(`MF_CapeEmbroidery`)를 건너뛰고 잇기 때문이다.

### 카메라 가까운 드래곤 페이드

카메라가 드래곤을 무시하고 몸 가까이나 안으로 들어가면 카메라 가까운 드래곤 면을 머티리얼이 지운다. 몸통, 다리, 날개는 플레이어 페이드처럼 픽셀 깊이로 지운다. 머리와 목은 한 덩어리로 지운다(Q-105, 2026-12-27). 머리와 목을 깊이로만 지우면 조각이 떠 있고, 뚫린 자리로 입안과 등 안쪽의 검은 면이 보인다. 몸통도 카메라가 닿으면 한 덩어리로 옅게 한다(Q-138, 2026-12-29). 카메라가 살 속에 들면 둘러싼 벽은 뒷면이라 그려지지 않고, 카메라를 향한 주름과 가시만 떠 있기 때문이다.

- `MF_DragonCameraFade`(`Content/_BossFight/Dragon/Materials/`)가 `MPC_DragonCameraFade`의 `Hidden Distance`(50cm)와 `Fade Start Distance`(150cm)로 몸통의 페이드 값을 만든다. 그 사이는 픽셀 깊이에 따라 선형이고 디더로 지운다. 머리와 목은 `Head Hidden Distance`(15cm)와 `Head Fade Start Distance`(50cm)를 쓴다. 한 덩어리로 사라지기 전에 구멍이 나지 않게 한다. 그림자 패스에서는 1이라 그림자는 늘 온전하다.
- 머리와 목을 지우는 때는 `UBFBossAnimInstance`가 정한다. 목뼈부터 입안의 `BreathMuzzle` 소켓(반지름이 주둥이 끝까지 덮는다)을 지나 혀까지의 관(`DA_Dragon_CameraFade`의 `Bones`)과 카메라의 거리가 `HideDistance`(50cm)보다 가까우면 `HideSeconds`(0.1초) 동안 사라지고, `ShowDistance`(130cm)보다 멀어지면 `ShowSeconds`(0.25초) 동안 돌아온다. 두 거리가 달라 그 근처에서 흔들리는 머리가 깜빡이지 않는다. 판단은 순수 함수 `BFBossCameraFadeRules`에 있다.
- 몸통을 옅게 하는 까닭은 둘이고 거리가 따로 있다. 카메라가 꼬리 뿌리부터 목뿌리까지의 관(`TorsoBones`)에 `TorsoHideDistance`(60cm)보다 가까이 들거나, 머리와 목의 관에 `TorsoHideDistanceToHead`(30cm)보다 가까이 들 때다. 뒤의 것은 머리와 목이 사라진 가슴의 구멍을 가린다. 머리와 목의 `HideDistance`(50cm)보다 가까워서, 턱이 30cm 밖으로 지나가면 몸통은 그대로 있다. 30cm 안으로 스치면 몸통도 잠깐 옅어진다. 앞발 할퀴기의 녹화를 60fps로 계산하면 최대 0.56까지다(1이 다 옅어진 값). 이 거리를 줄이면 덜 옅어지지만, 머리와 목은 50cm에서 이미 사라지므로 가슴의 구멍이 더 오래 보인다. `TorsoHideSeconds`(0.15초) 동안 윤곽만 남기고 옅어지고, 두 까닭이 다 풀리면 `TorsoShowSeconds`(0.3초) 동안 돌아온다.
- 카메라가 몸통의 관에 `InsideTorsoHideDistance`(20cm)보다 가까우면 살 속으로 보고 윤곽과 꼬리 앞쪽까지 지운다. 앞다리, 정강이, 날개, 꼬리 끝은 늘 남아 공격이 읽힌다.
- 컷신은 놓인 카메라(`ACameraActor`)로 보므로 그동안은 아무것도 지우지 않는다.
- 값은 메시의 Custom Primitive Data로 머티리얼의 `Head Hidden`, `Torso Hidden`, `Inside Torso`에 간다. 0이면 보이고 1이면 사라진다. 머티리얼은 기준 자세의 위치로 머리와 목, 몸통을 찾는다. 옅은 몸통에 남기는 양은 `Torso Rest`와 `Torso Rim`(윤곽)이다.
- 목이 사라지면 가슴에 구멍이 난다. `M_Dragon`은 양면이고, 목이 사라진 동안에만 몸통의 뒷면을 그려 구멍을 메운다. 몸통이 옅어지면 뒷면도 함께 사라진다. 뒷면은 빛을 받지 않고 살갗에 가까운 어두운 색을 스스로 낸다(`Inside *`). 다른 때는 뒷면을 버리므로 단면과 같다.
- `M_Dragon`은 Masked이고 Opacity Mask에 디더 마스크를 받는다. 몸과 날개의 MI(`MI_Dragon_Body`, `MI_Dragon_Wing`)가 이 머티리얼을 쓴다.
- 텍스처의 색과 이 페이드 사이에 비늘의 색이 들어간다. 아래 "드래곤의 비늘"에 있다. 두 스크립트는 어느 순서로 다시 돌려도 결과가 같다.
- 플레이어의 `MF_CameraFade`와 `MPC_PlayerCameraFade`는 쓰지 않는다. 두 거리를 따로 맞추기 위해서다.
- 만드는 스크립트는 `SourceArt/Authoring/DragonCameraFade/build_dragon_camera_fade.py`다. 작은 도우미만 플레이어 스크립트에서 빌린다. `DA_Dragon_CameraFade`를 만들어 `ABP_Dragon`의 `CameraFadeSettings`에 넣는다.

### 드래곤의 비늘

`M_Dragon`이 비늘의 굴곡, 색, 반사, 때를 정한다(Q-107, Q-108, Q-118, Q-123, Q-130, Q-139). 텍스처는 `Content/_BossFight/Dragon/Textures/`에 있고 Fab 원본의 색, 노멀, 발광에서 새로 만들었다. Fab 원본은 고치지 않는다.

- 색(`_C`)은 원본에서 비늘 그림을 흐린 것이다. 그림의 비늘이 노멀맵의 비늘과 어긋나 눈 둘레와 콧등이 뭉개져 보였기 때문이다. 비늘의 모양은 노멀맵(`_N`)과 거기서 얻은 높이가 만든다.
- 피부의 무늬는 부위마다 다르다(Q-130). 볼, 아래턱의 뒤, 목의 옆은 크기가 고르지 않은 큰 비늘이다. 콧등과 주둥이는 주름이다. 나머지는 조각된 굴곡만 남아 매끈하다. 머리의 비늘은 원본이 그린 그물의 칸을 따라 놓이고 볼의 가시에는 없다. 무늬는 `_C`, `_N`, `_Surface`에 들어 있어 같은 비늘이 되풀이되지 않는다. 세기는 `make_dragon_skin_textures.py`의 `SCALE_LOOK`이 정한다. `soft`는 약하고 `clear`는 뚜렷하다.
- 색조는 원본의 그림에서 가져와 1.2배로 벌린다. 뿔은 2.1배 밝은 뼈색으로 바꾸고, 날개 막의 얼룩을 되살린다. 드래곤 전체의 평균 밝기는 그대로 둔다. 사용자가 시안 셋에서 옅은 것을 골랐다(2026-12-27, Q-118).
- 뿔의 밝기(`Horn Brightness`)와 색의 세기(`Color Strength`)는 `MI_Dragon_Body`와 `MI_Dragon_Wing`에서 바꾼다. 1이면 텍스처의 색 그대로다. 정한 값은 `build_dragon_skin.py`에 옮긴다.
- 원본은 UV 조각마다 색을 따로 칠해, 이웃한 조각의 경계에서 색이 직선으로 끊긴다. 텍스처 스크립트가 마지막에 경계 열두 곳의 양쪽 색을 서로에게 맞추고 가까운 몇 cm의 무늬를 섞는다(Q-139). 자리는 `make_dragon_skin_textures.py`의 `SEAMS`가 기준 자세의 좌표로 정한다. `_C`, `_Surface`(뿔 마스크 제외), `_Stains`, `_Parts`(뿔 제외)만 바뀌고 메시, UV, 노멀은 그대로다.
- `_Surface`는 R이 AO, G가 거칠기, B가 스페큘러의 배율, A가 뿔과 가시다. `Horn Brightness`는 A의 자리에만 듣는다. `_Parts`의 뿔에는 이빨과 발톱이 섞여 있고 머리의 뿔은 일부만 있다. 멀어서 사라진 굴곡은 거칠기로 옮겨진다(Composite Texture). 멀리서 비늘이 반짝거리지 않게 한다.
- `_Parts`는 부위다. 뿔과 발톱, 비늘, 살, 날개 막을 나눈다. `_Stains`는 재, 젖은 자리, 녹의 때다.
- 가까이에서는 부위에 맞는 타일(`T_Dragon_Detail_Skin`, `_Leather`, `_Horn`)이 더해지고 `Detail Fade Start`(6m)와 `Detail Fade End`(32m) 사이에서 사라진다. `_Skin`은 잔금과 모공이고 비늘이 없다. 비늘을 타일로 깔면 같은 무늬가 온몸에 되풀이된다.
- 색에 때를 입힌 뒤 `Skin Brightness`(1.3)를 곱한다. 밝기가 0.2보다 어두운 색은 `Skin Dark Curve`(0.75)로 더 올린다. 스페큘러는 카메라 페이드의 값(0.5)에 `Skin Specular`(0.8)와 `_Surface`의 배율을 곱한다.
- 날개(`MI_Dragon_Wing`)만 Two Sided Foliage라 빛이 막을 지난다. 세기는 `Wing Transmission`, 색은 `Wing Tint`다. 날개가 화면을 채우면 GPU 시간이 0.76ms 는다(1080p). 사용자가 받아들였다(2026-12-27). 싸우는 거리에서는 재질 전체로 0.18ms 는다.
- 몸의 발광(`T_Dragon_Body_E`)은 원본에서 머리 둘레와 눈의 잿빛을 뺀 것이다.
- 날개의 발광(`T_Dragon_Wing_E`)은 원본의 0.75배이고 살색이다(Q-123). 원본의 발광이 날개 뿌리의 막을 뿌연 회색으로 덮고 있었다. 막의 핏줄과 주름은 `_C`와 `_N`에 있고 세기는 `WING_ROOT_LOOK`이 정한다.
- 다리의 큰 가시는 축을 따르는 세로 결이다. 세기는 `SPIKE_LOOK`이 정한다. `_Surface`의 A에 들어 있어 상처가 벌어지지 않고, `Horn Brightness`를 바꾸면 뿔과 함께 밝기가 변한다. 꼬리 옆의 깃은 뿔이 아니다.
- 눈은 `M_Dragon`이 따로 계산한다(Q-113). 두 눈이 함께 쓰는 UV의 원으로 눈알을 찾는다. 피부색 계산을 거치지 않은 색을 쓰고, 노멀을 평평하게 하고, 동공을 어둡게 한다. 홍채만 자기 색으로 은은히 빛난다. 원본의 잿빛 발광은 동공까지 덮어 눈이 탁했다.
- 눈빛의 세기(`Eye Glow`, 0.5)와 색(`Eye Glow Tint`)은 `MI_Dragon_Body`에서 바꾼다. 정한 값은 `build_dragon_skin.py`에 옮긴다. 스태틱 스위치 `Eyes`는 `MI_Dragon_Body`에서만 켠다. 날개의 셰이더는 눈을 계산하지 않는다. 눈빛은 카메라 페이드 앞에 들어가 머리와 함께 사라진다.
- 세기는 모두 `M_Dragon`의 `Skin` 묶음에 있는 파라미터다(`Detail * Strength`, `Stain Strength`, `Wing Transmission`).
- 색은 카메라 페이드가 겉과 안쪽을 나누기 전에 계산한다. 목이 사라졌을 때 보이는 안쪽도 이 색을 읽는다.
- HP가 줄면 비늘이 두 단계로 벗겨진다(Q-112). `UBFBossWoundComponent`가 HP의 변화를 받아 메시의 Custom Primitive Data `Wound Level`(0, 0.5, 1)을 바꾼다. 단계는 지금 HP로만 정하므로 HP가 차면 되돌아간다. 재질의 스태틱 스위치 `Wounds`는 `MI_Dragon_Body`에서만 켠다. `Wound Severe Tint`는 2단계의 살만 어둡게 한다. 드러나는 동안에는 재질이 `Wound Level`의 0~0.5와 0.5~1을 각각 진행률로 읽는다. 피부가 먼저 젖고 비늘이 뒤에 벗겨지며, 상처의 가운데에서 가장자리로 번지고 자리마다 시작이 조금 다르다. 그래서 `DA_Dragon_Wounds`의 단계 값은 0.5와 1만 쓴다. 다른 값이면 상처가 덜 열린 채로 멈춘다.
- 드래곤이 죽으면 같은 컴포넌트가 `Eyes Out`을 0에서 1로 올려 눈빛을 끈다. 문턱, 시간, 파라미터의 이름은 `DA_Dragon_Wounds`(`Dragon/Materials/`)에 있고 원본은 `build_dragon_skin.py`다. 재도전은 상처와 눈빛을 바로 되돌린다.
- `M_Dragon`의 Custom Primitive Data는 0번이 `Head Hidden`, 1번이 `Wound Level`, 2번이 `Eyes Out`, 3번이 `Torso Hidden`, 4번이 `Inside Torso`다. 새 파라미터는 5번부터 쓴다.
- 몸의 UV는 왼몸과 오른몸이 함께 쓴다. 그래서 상처 텍스처는 가로로 몸을 두 번 담고, 재질이 기준 자세의 x로 반쪽을 고른다. 좌우가 다른 무늬를 몸에 더할 때는 이 방법을 쓴다.
- 만드는 스크립트는 `SourceArt/Authoring/DragonSkin/`의 `build_dragon_skin.py`(에디터)와 `make_dragon_skin_textures.py`(시스템 Python)다. 돌리는 순서는 앞의 파일 머리에 있다.

### 록온

- 록온할 수 있는 액터는 `IBFTargetable`을 구현한다. 인터페이스는 록온 지점 목록을 돌려준다.
- 지점(`FBFLockOnPoint`)은 본 이름 하나다. 오프셋은 없다.
- 지점 목록은 데이터 에셋 `UBFLockOnPointSet`에 둔다. 에셋 이름은 `DA_<대상>_LockOnPoints`다. 훈련용 더미는 `DA_TrainingDummy_LockOnPoints`를 가리킨다. 드래곤(`ABFBossCharacter`)은 `DA_Dragon_LockOnPoints`를 가리킨다. 지점은 머리(`Head`)와 가슴(`Spine_03`) 둘이다.
- 지점의 위치는 그 본의 원점이다. 이름이 비었거나 메시에 그 본이 없으면 액터 위치를 쓴다. 소켓은 보지 않는다.
- 보스가 맞아 움찔하는 동안에는 움찔하기 전의 자리를 쓴다(`IBFTargetable::SteadyLockOnPoint`). 카메라와 조준점이 함께 흔들리지 않는다. 카메라는 본이 아니라 그 자리에 둔 보이지 않는 액터를 본다(`UBFCameraRequestComponent::PlaceLockOnMark`). `DA_Dragon_HitReaction`의 `bLockOnFollowsFlinch`를 켜면 움찔을 따라간다.
- 이름이 있는데 본이 없으면 `UBFLockOnComponent`가 대상과 이름마다 경고를 한 번 남긴다(`BFLockOnTargeting::ResolvePointLocation`).
- 플레이어의 `UBFLockOnComponent`가 모든 지점 가운데 하나를 고른다. 조건은 플레이어와의 거리와 시점 방향과의 각도다. 각도가 가장 작은 지점이 이긴다. 선택 규칙은 `BFLockOnTargeting`에 있고 자동화 테스트가 확인한다.
- 록온하면 컴포넌트가 `State.LockOn` 태그를 붙이고 카메라 요청 컴포넌트에 대상과 지점을 넘긴다. 매 틱 컨트롤 yaw를 지점 쪽으로 돌린다(`BFLockOnTargeting::StepControlYaw`, 지수 보간 `YawTurnSpeed` 1). 대상 방향이 없거나(아래 100cm 문턱) 지점의 화면 x가 가로 상자 안이면 돌리지 않는다. 상자 반폭은 수평 거리 300cm 안에서 0.35, 600cm 밖에서 0.02이고 그 사이는 선형이다(`DA_LockOn`의 `YawDeadZone*`). `YawTurnSpeedFar`(8)가 0보다 크면 회전 속도도 상자 반폭과 같은 거리 비율로 그 값까지 오른다(`BFLockOnTargeting::BlendTowardFar`). `YawLeadFractionFar`(0.5)가 0보다 크면 플레이어가 지점 둘레를 도는 각속도(`BFLockOnTargeting::GetOrbitYawRate`)에 같은 거리 비율로 그 값까지 오르는 몫을 곱해 컨트롤 yaw를 먼저 돌린다. 옆걸음에서 카메라가 늦게 따라와 거리가 벌어지는 것을 막는다. `YawMaxAcceleration`이 0보다 크면 컨트롤 yaw와 카메라 노드의 yaw가 빨라지는 정도를 초당 그 값(°/s²)으로 제한한다(`BFLockOnTargeting::LimitYawRate`). 느려지는 것은 제한하지 않는다. 쌓인 차이를 한꺼번에 따라잡을 때 회전이 갑자기 붙지 않게 한다. 값은 1440이다. `YawMaxDegreesPerSecond`가 0보다 크면 컨트롤 yaw(이동 기준)만 그 속도로 제한한다. 지점 가까이를 빠르게 지날 때 이동 기준이 카메라를 따라 돌며 플레이어를 대상 둘레로 휘게 하는 것을 줄인다. 값은 카메라 노드의 상한과 같은 180이다(사용자, 2026-12-29). 두 값을 켜 본 처음의 비교는 2026-12-15 측정 기록에 있다(자료는 저장소에 없다). 상자 밖 완충 띠 안에서는 회전 속도가 경계의 0에서 띠 끝의 `YawTurnSpeed`까지 오른다. 띠가 없으면 지점이 경계를 오갈 때 카메라가 프레임마다 멈췄다 돌기를 되풀이한다(2026-12-15, 10m 옆걸음에서 6초에 247번, 회전 속도 0↔16°/s). 카메라 디렉터는 지점에 둔 보이지 않는 액터를 리그의 대상 정보로 넘긴다. 본 이름은 넘기지 않는다. 카메라 리그의 구도 노드는 화면 위치만 맞춘다.
- 록온 중 대상 방향은 플레이어에서 록온한 지점의 위치로 가는 수평 방향 yaw다(`BFLockOnTargeting::GetFacingYaw`, `UBFLockOnComponent::GetFacingYaw`). 록온 이동, 공격의 방향 보정, 록온 구르기가 같은 값을 쓴다. 지점과 플레이어의 수평 거리가 `UBFLockOnSettings`의 `MinFacingHorizontalDistance`(100cm)보다 가까우면 대상 방향이 없다. 이때 공격은 록온이 없을 때처럼 이동 입력을 따르고(입력이 없으면 돌지 않는다) 이동 입력과 함께 구르면 앞구르기 클립을 입력 방향으로 돌려 재생한다. 이동은 몸의 방향을 그대로 둔다.
- 록온 이동의 몸은 컨트롤 yaw가 아니라 대상 방향을 따른다. 이동 입력이 있는 동안 `ABFPlayerCharacter::UpdateLockOnFacing`이 매 틱 `RotationRateYaw`(720°/s)로 돌린다(`BFPlayerMovementRules::StepLockOnFacingYaw`). 록온 카메라는 컨트롤 yaw를 천천히 돌리므로 몸이 컨트롤 yaw를 따르면 대상에서 벗어난다. 질주, 구르기, 공격, 피격, 루트모션 몽타주 중에는 돌리지 않는다. 이동 입력의 기준은 여전히 컨트롤 yaw(카메라)다.
- 이동 입력이 없으면 몸은 제자리 스텝으로만 돈다. 규칙은 [game-rules.md](../game-rules.md)의 "록온"에, 구현은 아래 "록온 중의 제자리 스텝"에 있다.
- 대상이 사라지거나 해제 거리를 넘으면 록온이 풀린다. 거리, 각도, 회전 속도는 `UBFLockOnSettings` 에셋의 값이다.
- 소리는 GameplayCue로 낸다. 걸 때 `GameplayCue.Player.LockOn.Acquire`, 지점을 바꿀 때 `.Switch`, 풀 때 `.Release`다. 플레이어가 풀 때와 거리나 대상 소멸로 저절로 풀릴 때는 `ReleaseLockOn`이 `.Release`를 낸다. 사망과 재도전은 소리가 없는 `ClearLockOn`을 부른다. 드래곤이 죽어도 록온은 풀리지 않아 소리가 나지 않는다.
- 컴포넌트는 표시를 그리지 않는다. `GetPointLocation`이 록온한 지점의 월드 위치를 주고 HUD가 그 값을 읽어 조준점을 그린다. 아래 "조준점"에 있다.

### 록온 중의 제자리 스텝

록온한 채 선 몸은 대상 방향에서 `TurnInPlaceAngle`(45°) 이상 벗어나면 회전 클립을 틀며 돈다(Q-180). 값과 클립은 `UBFPlayerMovementSettings`(`DA_PlayerMovement`)에, 계산은 `BFPlayerMovementRules`의 순수 함수에 있다. 자동화 테스트 `BossFight.MovementAndCamera.TurnInPlace`가 확인한다.

1. `StepTurnInPlace`가 스텝을 시작하고 몸의 yaw를 정한다. 도는 쪽은 시작할 때 정하고 끝까지 바꾸지 않는다. 도는 동안 지점이 움직이면 남은 시간 안에 지점을 마주 보도록 남은 각도를 나눈다. 회전이 끝난 뒤 스텝이 자리를 잡는 동안에는 돌지 않는다.
2. 질주 뒤의 기다림은 `AdvanceSprintStopHold`가 센다. 가드, 이동 입력, 공격, 회피, 피격, 록온 해제가 기다림을 끝낸다.
3. 이동 입력, 공격과 회피 같은 행동, 루트모션 몽타주, 질주, 록온 해제는 밟던 스텝을 끝낸다.
4. 회피가 나가는 방향은 몸의 방향에 달렸다. 캐릭터는 몸이 계속 따라 돌았을 때의 방향과 지금 몸의 차이(`LockOnFacingLag`)를 센다. `UBFDodgeAbility`가 시작할 때 `CatchUpLockOnFacing`이 몸을 그만큼 돌린다. 공격 뒤의 회피와 일어나며 하는 회피도 이 길로 같은 방향이 된다.
5. 콘솔 변수 `bf.LockOn.StepTurn`을 0으로 하면 서 있는 몸도 전처럼 지점을 계속 따라 돈다. 조정 패널의 "록온 중 45도부터 스텝으로 돌기"가 같은 변수를 바꾼다. Shipping 빌드에는 이 변수가 없고 늘 스텝으로 돈다.

클립과 포즈는 다음과 같다.

1. 클립은 90°와 180°의 좌우 넷이다(`AS_Player_TurnInPlace_*`). `HalfTurnClipAngle`(100°)부터 180° 클립을 쓴다. 원본은 1.333초 내내 루트가 같은 속도로 돈다. 복제본은 루트가 앞쪽(`TurnEndSeconds`, 1.0초와 1.1초)에서 다 돌게 다시 구웠다. 루트 아래 본은 월드의 자리를 지킨다(`duplicate_player_clips.py`의 `_bake_turn`).
2. 몸이 도는 시간에 클립의 그 앞쪽을 맞추고, 남은 시간에 나머지를 느려지며 튼다(`GetTurnInPlaceClipTime`). 그래서 디딘 발이 미끄러지지 않는다.
3. 도는 각도가 클립의 각도보다 작으면 그 비율만큼만 선 자세에 섞는다(`GetTurnInPlacePoseWeight`). 45°는 90° 클립의 절반이다. 발이 나가는 각도도 절반이 되어 캡슐의 회전과 맞는다.
4. `ABP_Player`에서는 시퀀스 이밸류에이터가 록온 분기의 끝에 섞인다. 상체 레이어보다 앞이라 방패를 든 채로 다리만 움직인다. 노드 함수 `OnTurnInPlaceUpdate`가 클립과 시각을 넣는다.
5. 메시가 캐릭터보다 먼저 틱한다(`BeginPlay`의 틱 순서). 그래서 애님 인스턴스는 이번 프레임의 시간을 더해 포즈를 정한다. 빼면 발이 한 프레임의 회전만큼 밀린다.

### 록온 지점 전환

록온 중의 시점 입력은 지점을 좌우로 바꾸는 데 쓴다. 경로는 다음과 같다.

1. `ABFPlayerCharacter`가 스틱 시점 입력의 좌우 기울기를 매번 `UBFLockOnComponent::AddSwitchStickInput`에 넘긴다. 스틱을 놓으면(`Completed`) 0을 넘긴다. 록온 중이 아니면 카메라 요청 컴포넌트에도 넘긴다.
2. 록온 중의 마우스 시점 입력은 카메라에 넘기지 않는다. 좌우 이동량에 `UBFCameraSettings`의 `MouseYawDegreesPerUnit`을 곱한 yaw 각도를 `AddSwitchMouseYaw`에 넘긴다.
3. 컴포넌트가 `BFLockOnTargeting::EvaluateStickSwitchInput`과 `EvaluateMouseSwitchInput`으로 전환 방향을 정한다.
   - 스틱은 기울기가 `SwitchStickThreshold`(0.7) 이상일 때 한 번 전환한다. 다시 전환하려면 기울기가 `SwitchStickRearmThreshold`(0.3) 아래로 돌아와야 한다.
   - 마우스는 `SwitchMouseWindowSeconds`(0.1초) 안의 yaw 합이 `SwitchMouseYawDegrees`(8°) 이상이면 전환한다.
   - 전환 뒤 `SwitchIntervalSeconds`(0.3초) 동안의 입력은 막는다. 막힌 입력은 `BFLockOn switch blocked` 로그를 남긴다.
   - 간격 안에 문턱을 넘은 스틱 입력도 무장을 쓴다. 간격이 지난 뒤 전환하려면 스틱이 0.3 아래로 다시 돌아와야 한다.
   - 스틱 값은 `IMC_Player`의 Radial 데드존(0.2~1.0)을 거친 값이다. 문턱 0.7은 물리 기울기 약 0.76, 0.3은 약 0.44다.
4. `BFLockOnTargeting::SelectSwitchPoint`가 다음 지점을 고른다. 후보는 록온 중인 대상의 다른 지점과 다른 대상의 지점이다. 최대 거리(`MaxDistance`) 밖과 시점 뒤의 지점은 뺀다.
   - 지점을 시점 공간으로 옮겨 화면 가로 좌표(오른쪽 거리 ÷ 앞쪽 거리)를 구한다.
   - 지금 지점보다 그 방향에 있는 지점 가운데 가로 좌표 차이가 가장 작은 지점이 이긴다. 차이가 같으면 플레이어에 가까운 지점이 이긴다.
   - 그 방향에 지점이 없으면 지금 지점을 그대로 둔다.
5. 전환하면 컴포넌트가 카메라 요청 컴포넌트에 새 대상과 지점을 넘기고 `BFLockOn switched` 로그를 남긴다.

문턱과 간격은 `UBFLockOnSettings`(`DA_LockOn`)의 값이다. 규칙은 자동화 테스트(`BossFight.MovementAndCamera.LockOnSwitchPoint`, `LockOnSwitchInput`)가 확인한다.

### 연출

어빌리티와 판정 코드는 GameplayCue 태그만 안다. 에셋 참조는 큐 쪽에 있다.

### UI

위젯은 ViewModel만 본다. 막대와 Flask의 ViewModel은 ASC의 어트리뷰트와 태그 변화를 받아 값으로 바꾼다. 조준점의 ViewModel은 HUD가 매 틱 넘기는 록온 지점을 값으로 바꾼다.

- `ABFHUD`가 HUD의 주인이다. 게임 모드의 HUD 클래스(`BP_HUD`)로 생긴다. 메뉴 층을 가진 `ABFMenuHUD`를 상속한다. `BeginPlay`에서 ViewModel을 만들고 위젯(`WBP_PlayerHUD`)을 만든 뒤 위젯의 MVVM 뷰에 `SetViewModelByClass`로 넣는다. 위젯의 ViewModel 생성 방식은 Manual이다. 런타임에 만든 위젯에는 ViewModel이 저절로 생기지 않기 때문이다.
- HUD는 매 틱 컨트롤러의 폰을 보고, 폰이 바뀌면 ViewModel을 새 폰의 ASC에 다시 묶는다. ViewModel의 시간 진행(지연 표시, 조준점의 수축과 옅어짐)도 HUD 틱이 부른다.
- HUD의 틱 그룹은 `TG_PostUpdateWork`다. 조준점은 그 프레임의 최종 카메라로 투영해야 한다. `AHUD`의 기본 그룹(`TG_DuringPhysics`)은 카메라 갱신보다 먼저라 조준점이 한 프레임 늦게 따라온다.
- ViewModel은 다섯이다. HP 막대(`UBFHealthBarViewModel`), Stamina 막대(`UBFStaminaBarViewModel`), Flask 표시(`UBFFlaskViewModel`), 조준점(`UBFLockOnReticleViewModel`), 보스 체력 바(`UBFBossHealthBarViewModel`)다. 두 막대는 같은 부모 `UBFGaugeViewModel`(추상)의 형제 클래스다. `SetViewModelByClass`는 `IsChildOf`로 맞는 소스를 찾으므로 한 클래스를 두 막대에 쓰면 어느 쪽에 들어갈지 정할 수 없다. 아래 "HP와 Stamina 막대", "보스 체력 바", "Flask 표시", "조준점"에 있다.
- 위젯은 바인딩만 갖는다. 그래프에 로직이 없다. 위젯 트리와 바인딩은 `SourceArt/Authoring/UI/build_player_hud.py`가 만든다.
- 상시 HUD 위젯은 일반 UMG 위젯으로 뷰포트에 더한다. 메뉴 화면은 CommonUI 메뉴 층에 올린다. 아래 "결과 화면과 메뉴 층"에 있다.

### 입력

어빌리티를 발동하는 바인딩은 입력 태그 경로 밖에 두지 않는다.

축 입력과 록온 토글은 어빌리티가 아니라서 입력 태그 경로를 거치지 않는다. 정한 경로는 다음과 같다.

1. `UBFInputConfig`는 매핑을 두 목록으로 나눈다. `AbilityInputMappings`는 어빌리티를 발동하는 입력이다. `NativeInputMappings`는 캐릭터가 직접 받는 입력이다(`InputTag.Move`, `InputTag.Look.Stick`, `InputTag.Look.Mouse`, `InputTag.LockOn`, `InputTag.Walk`).
2. `ABFPlayerCharacter`가 `FindNativeInputAction`으로 액션을 찾아 바인딩한다. 이동은 이동 입력을 저장하고 컨트롤 yaw 기준으로 이동시킨다. 시점은 카메라 요청 컴포넌트에 넘긴다. 록온 토글은 록온 컴포넌트에 넘긴다. 걷기 키는 누르고 있는지만 저장한다. `BFPlayerMovementRules::ShouldWalk`가 걷기 키나 스틱 기울기로 걷기를 정한다. 질주 중에는 질주 속도가 먼저라 걷기 키가 듣지 않는다. 게임패드에는 걷기 버튼이 없다.
3. 구르기 버튼(`InputTag.Dodge`)은 어빌리티 목록에 있지만 캐릭터가 먼저 받는다. `FBFPressDurationClassifier`가 누른 길이를 판정한다.
   - 유효 시간(`DodgeLongPressSeconds`)보다 짧게 놓으면 이동 입력이 있을 때 `InputTag.Dodge.DodgeRoll`, 없을 때 `InputTag.Dodge.Backstep`을 ASC에 넘긴다.
   - 유효 시간을 넘겨 누르고 있으면서 이동 입력이 있으면 `InputTag.Dodge.Sprint`를 누른 상태로 넘긴다. 떼거나 Stamina가 바닥나면 뗌을 넘긴다. Stamina가 바닥나면 버튼을 다시 누를 때까지 질주하지 않는다.
4. 판정 규칙(`BFPlayerMovementRules`, `FBFPressDurationClassifier`)은 순수 함수이고 자동화 테스트가 확인한다.

### 록온 구르기

록온 중 구르기는 입력 방향에 맞는 구르기 몽타주를 고른다. 록온이 없으면 `Roll_F` 몽타주 하나를 쓰고 입력 방향으로 돌아선다.

1. `UBFDodgeAbility`가 대상 방향을 0°로 둔 입력 각도를 구한다. 대상 방향은 플레이어에서 록온한 지점의 위치로 가는 수평 yaw다. 지점이 수평 100cm 안이면 대상 방향이 없어 록온이 없을 때의 구르기를 쓴다.
2. `BFPlayerMovementRules::SelectLockOnDodgeRollDirection`이 각도를 `EBFDodgeRollDirection`으로 바꾼다. 앞, 오른쪽, 왼쪽, 오른쪽 뒤, 왼쪽 뒤의 다섯 값이다. 경계 각도는 `UBFPlayerMovementSettings`의 `LockOnDodgeRollForwardLimit`, `LockOnDodgeRollSideLimit`다. 경계 값은 앞쪽 구간에 속한다. 정확히 뒤는 오른쪽 뒤다.
3. 어빌리티는 방향에 맞는 몽타주를 `LockOnDodgeRollMontages`에서 꺼낸다. 몽타주는 클립의 루트 이동을 그대로 쓴다.
4. 클립의 기준 방향(`GetDodgeRollDirectionYaw`)과 입력 방향의 차이만큼 몸을 튼다. 어빌리티는 `ABFPlayerCharacter::TurnDuringDodge`로 목표 yaw만 넘긴다. 캐릭터가 `LockOnDodgeRollTurnRateYaw`의 속도로 돈다. `State.Dodge`가 끝나면 위 "록온"의 록온 이동처럼 대상 방향으로 돈다.
5. 선택과 튼 각도의 계산은 순수 함수이고 자동화 테스트가 확인한다.

### 자유 이동 로코모션

자유 이동은 `ABP_Player`의 스테이트 머신 `Locomotion`이 맡는다. 상태는 Idle, Move, Stop이다. 애님 그래프는 머신(또는 록온 분기) → 캐시 포즈 `Locomotion` → 상체 레이어 → `DefaultSlot` → Inertialization → 출력 포즈 순서다. 상체 레이어는 아래 "상체 레이어와 가드 자세"에 있다. 머신의 전이는 표준 블렌드(크로스페이드)다(2026-12-08 에셋에서 확인). 블렌드 동안 나가는 상태도 계속 갱신된다. Inertialization 노드는 그래프 안의 관성 블렌드 요청을 받는 자리다. Lyra `ABP_Mannequin_Base`도 Inertialization 노드 하나를 `DefaultSlot` 바로 뒤에 둔다(2026-12-07 확인). Lyra는 그 뒤에 RotateRootBone, 손 자세 레이어, 발 IK Control Rig가 더 있다. 몽타주 블렌드도 받도록 슬롯 뒤에 둔다.

1. `UBFPlayerAnimInstance`가 매 프레임 전이 불리언 넷을 정한다. `BFPlayerMovementRules::SelectLocomotionTransitions`가 고른다. 전이 규칙은 이 불리언만 읽는다.
   - 입력은 이동 의도(캐릭터 무브먼트의 가속도가 0이 아님), 땅 속도, `MoveSpeedThreshold`, `StopSpeedThreshold`, 정지 허용(록온도 회피도 아님), 정지 클립이 끝났는지다.
   - `bShouldEnterMove`: 이동 의도가 있고 속도가 `MoveSpeedThreshold`를 넘는다. Idle→Move와 Stop→Move가 읽는다.
   - `bShouldEnterStop`: 이동 의도가 없고 정지가 허용되고 속도가 `StopSpeedThreshold`를 넘는다. Move→Stop이 읽는다.
   - `bShouldEnterIdle`: Move도 Stop도 아니다. Move→Idle이 읽는다.
   - `bShouldLeaveStop`: Move가 아니고 정지 클립이 끝났거나 정지가 더는 허용되지 않는다. Stop→Idle이 읽는다.
2. Idle은 `AS_Player_Idle`을 재생한다. Move는 `BS_Locomotion` 블렌드스페이스 플레이어(X는 `GroundSpeed`) → `LocalToComponent` → Stride Warping → `ComponentToLocal` 순서다. Move의 블렌드스페이스에는 정지 샘플이 없다. 질주 샘플은 `Run_01`이고 걷기·달리기와 같은 섞음 방식이다(사용자, 2026-12-07).
3. Move와 Stop은 들어갈 때마다 다시 시작한다(Always Reset On Entry).
   - Move의 Become Relevant 노드 함수 `OnMoveBecomeRelevant`가 `MoveStartPosition`을 넣는다. 적용한 값은 `AppliedMoveStartPosition`, 들어간 횟수는 `MoveEntryCount`에 남는다.
   - Initial Update는 쓰지 않는다. Always Reset On Entry를 켜도 처음 들어갈 때만 불린다. Lyra도 상태에 들어갈 때의 처리를 Become Relevant에 둔다.
   - Stop은 Sequence Evaluator다. Sequence와 Explicit Time은 Always Dynamic이다(제작 함수 `SetNodePropertyAlwaysDynamic`).
   - Stop의 Sequence Evaluator는 반복하지 않는다(`bShouldLoop` 끔). Lyra의 정지 상태도 같다. Stop은 Idle로 섞이는 동안에도 시간을 흘린다. 반복하면 클립 끝을 지나 처음의 달리는 자세로 돌아간다. 질주는 거리 매칭으로 클립을 빨리 돌려 블렌드 중간에 클립 끝에 닿는다. 그래서 멈춘 뒤 몸이 한 번 튀었다.
   - Stop의 Become Relevant `OnStopBecomeRelevant`가 정지 클립을 넣는다. 들어간 횟수는 `StopEntryCount`에 남는다. Update `OnStopUpdate`는 예측 정지 거리가 남아 있으면 거리 매칭(`UAnimDistanceMatchingLibrary::DistanceMatchToTarget`, 커브 `Distance`)을 하고, 캡슐이 멈춘 뒤에는 시간을 흘린다.
   - 클립 끝에서 `StopToIdleBlendSeconds`를 뺀 지점을 지나면 `bStopClipFinished`가 켜진다. 상태가 Stop이 아니면 꺼진다.
4. 예측 정지 거리 `StopDistanceRemaining`은 게임 스레드에서 `UAnimCharacterMovementLibrary::PredictGroundMovementStopLocation`이 캐릭터 무브먼트의 지금 제동 값으로 구한다.
5. 정지 클립과 제동은 `DA_PlayerMovement`의 `WalkStop`, `RunStop`, `SprintStop`(`FBFLocomotionStopSettings`: 클립, 감속, 마찰)에 있다.
   - `ABFPlayerCharacter`는 자유 이동에서 입력을 놓는 프레임의 땅 속도를 본다. 제동은 입력을 놓는 처리(`StopMove`)에서 바로 바꾼다. 캐릭터 무브먼트와 메시가 캐릭터의 Tick보다 먼저 돌기 때문이다. Tick에서 바꾸면 놓은 프레임에 이전 제동과 이전 걸음새의 클립을 쓴다.
   - 그 속도로 걸음새를 고른다(`SelectLocomotionGait`, 두 속도의 가운데가 경계). 애님 인스턴스는 그 걸음새의 클립을 쓴다.
   - 제동 값은 그 속도로 세 값 사이를 보간한다(`InterpolateStopBraking`).
   - 입력이 다시 들어오기 전까지 이 제동을 쓴다. 록온 중과 회피 중, 회피 뒤 입력 없이 미끄러질 때는 일반 제동(`BrakingDecelerationWalking`, `BrakingFriction`)이나 회피 제동을 쓴다.
6. 전이 블렌드 시간은 `IdleToMoveBlendSeconds`, `MoveToIdleBlendSeconds`, `MoveToStopBlendSeconds`, `StopToMoveBlendSeconds`, `StopToIdleBlendSeconds`다.
   - 엔진의 전이 블렌드 시간은 상수다. 제작 스크립트가 데이터 에셋의 값을 읽어 `ABP_Player`의 전이에 구워 넣는다. 데이터 에셋만 바꾸면 게임에 반영되지 않는다.
   - 값을 바꾸면 `SourceArt/Authoring/PlayerAnimation/build_player_locomotion.py`의 상수 다섯 개(`IDLE_TO_MOVE_BLEND_SECONDS`부터 `STOP_TO_IDLE_BLEND_SECONDS`까지)를 고친다. 그다음 `apply_player_movement`와 `build_player_anim_blueprint`를 차례로 돌린다.
   - `apply_player_movement`는 데이터 에셋의 값을 스크립트 상수로 덮어쓴다. 에디터에서 데이터 에셋만 고치고 이 함수를 돌리면 고친 값이 사라진다.
7. 걷기, 달리기, 질주 샘플은 캡슐 속도 ÷ 클립 루트 속도의 제곱근으로 재생하고 나머지 보폭은 Stride Warping이 늘린다. 클립 루트 속도는 제작 스크립트가 복제본에서 잰다.
8. 정지 클립 복제본은 루트모션 플래그와 루트 고정을 켜고 `Distance` 커브를 굽는다(`DistanceCurveModifier`, `duplicate_player_clips.py`). 커브 압축은 `CCS_UniformIndexable`이다. 거리 매칭이 커브를 값으로 찾으려면 이 압축이 필요하다. 걷기·달리기의 감속은 제작 스크립트가 클립의 정지 거리에서 계산한다(속도² ÷ 2 ÷ 거리, 마찰 0). 질주는 `SPRINT_STOP_DISTANCE`로 정한 조정 값이다.

Stride Warping 노드의 설정은 다음과 같다. 제작 스크립트의 `STRIDE_WARPING`이 같은 값을 넣는다. 자유 이동과 록온 분기에 하나씩 있다.

| 설정 | 값 |
|---|---|
| Mode | Graph. 클립의 루트모션에서 보폭 속도를 읽는다. 그래서 이동 반복 복제본은 루트모션 플래그와 루트 고정을 켠다. 캡슐은 클립의 루트모션으로 움직이지 않는다(`RootMotionFromMontagesOnly`) |
| Locomotion Speed | `GroundSpeed` |
| Pelvis Bone, IK Foot Root Bone | `pelvis`, `ik_foot_root` |
| Foot Definitions | `ik_foot_l`·`foot_l`·`thigh_l`, `ik_foot_r`·`foot_r`·`thigh_r` |
| Stride Scale Modifier | 제한 0.5~2.0, 보간 켬, 올림·내림 속도 10 |

### 록온 이동

록온 중 이동은 4방향 클립 하나를 고르고 Orientation Warping으로 하체를 이동 방향으로 돌린다. 상체는 대상을 본다.

1. `UBFPlayerAnimInstance`가 매 프레임 `Direction`(액터 정면 기준 속도 방향)에서 두 값을 구한다.
   - `LockOnClipDirection`은 고를 클립의 방향이다. 0°(F), 90°(R), -90°(L), 180°(B) 가운데 하나다. `BFPlayerMovementRules::SelectLockOnStrafeClipDirection`이 정한다.
   - `OrientationWarpAngle`은 이동 방향과 클립 방향의 차이다. `BFPlayerMovementRules::GetOrientationWarpAngle`이 정한다.
2. 클립을 바꾸는 각도는 `UBFPlayerMovementSettings`의 `LockOnStrafeSideClipAngle`(60°), `LockOnStrafeBackClipAngle`(120°)이다. `LockOnStrafeClipHysteresis`(10°)만큼 지금 클립 쪽으로 경계를 민다. 실제 전환 각도는 바깥으로 70°·130°, 안으로 50°·110°다.
3. `ABP_Player`의 록온 분기는 `BS_LockOnLocomotion` → `LocalToComponent` → Stride Warping → `ComponentToLocal` → `LocalToComponent` → `OrientationWarping` → `ComponentToLocal` 순서다. 두 워핑 사이의 변환 두 개를 빼면 안 된다. 빼면 Stride Warping이 먼저 컴포넌트 공간으로 바꾼 골반과 다리가 Orientation Warping의 루트 회전을 따라가지 않아 대각 이동에서 발이 미끄러진다(2026-12-15, 달리기 약 330cm/s). 그 뒤에 제자리 스텝의 포즈가 섞인다(위 "록온 중의 제자리 스텝"). 록온 분기와 스테이트 머신은 `IsStrafing`의 블렌드 바이 불이 고른다. 블렌드스페이스의 방향 축은 `LockOnClipDirection`을, Orientation Warping의 각도는 `OrientationWarpAngle`을 읽는다. 애님 그래프에는 각도 계산 노드가 없다.
4. 두 함수는 순수 함수이고 자동화 테스트(`BossFight.MovementAndCamera.LockOnStrafeClip`)가 확인한다.

Orientation Warping 노드의 설정은 다음과 같다. 제작 스크립트 `build_player_locomotion.py`의 `ORIENTATION_WARPING`이 같은 값을 넣는다.

| 설정 | 값 |
|---|---|
| Mode | Manual |
| Spine Bones | `spine_01`~`spine_05` |
| IK Foot Root Bone | `ik_foot_root` |
| IK Foot Bones | `ik_foot_l`, `ik_foot_r` |
| Distributed Bone Orientation Alpha | 1.0 |
| Rotation Interp Speed | 10(엔진 기본값) |

Orientation Warping은 엔진의 `AnimationWarping` 플러그인에 있다. 이 플러그인은 기본으로 꺼져 있어서 `BossFight.uproject`에서 켠다. 꺼지면 `ABP_Player`가 컴파일되지 않는다. C++ 모듈(`BossFight.Build.cs`)은 이 플러그인에 의존하지 않는다.

거리 매칭과 정지 거리 예측은 엔진의 `AnimationLocomotionLibrary` 플러그인(베타)에 있다. 이 플러그인도 기본으로 꺼져 있어 `BossFight.uproject`에서 켠다. `BossFight.Build.cs`는 런타임 모듈 `AnimationLocomotionLibraryRuntime`과 `AnimGraphRuntime`에 의존한다(`UAnimDistanceMatchingLibrary`, `UAnimCharacterMovementLibrary`, `USequenceEvaluatorLibrary`, `UBlendSpacePlayerLibrary`). `Distance` 커브를 굽는 `DistanceCurveModifier`는 같은 플러그인의 에디터 모듈에 있고 제작 스크립트만 쓴다.

### 상체 레이어와 가드 자세

가드 자세는 몽타주가 아니라 `ABP_Player`의 상태다. 가드는 누르는 동안 유지되고 길이가 정해져 있지 않다. 상태로 두면 드는 클립, 유지 클립, 내리는 클립의 순서와 중간에 놓았을 때의 전이를 그래프가 맡는다.

1. 로코모션(자유 이동 머신과 록온 분기)의 결과를 캐시 포즈 `Locomotion`에 저장한다.
2. Layered blend per bone이 기본 포즈로 `Locomotion`을 받고 `spine_01`부터 위(메시 공간 회전 블렌드)에 가드 머신의 포즈를 얹는다. 가중치는 1로 고정한다. 가중치를 슬롯 가중치에 물리면 상체가 바뀌지 않았다(구현 전 시험).
   - 이 결과를 캐시 포즈 `UpperBodyBase`에 담는다. 두 번째 Layered blend per bone(Flask 레이어)이 그 위의 `spine_01`부터 `UpperBody` 슬롯(`DefaultGroup`, `bAlwaysUpdateSourcePose`)을 얹는다. 슬롯의 입력도 `UpperBodyBase`다.
   - Flask 레이어 앞에 슬롯이 둘 있다. `UpperBody`는 마시는 클립, `UpperBodyChain`은 이어 마시는 클립이다. `bFlaskChaining`(`UBFPlayerAnimInstance`)이 Blend Poses by bool로 하나를 고른다. 전이와 이어 마시기의 되감기는 바로 뒤의 Dead Blending 노드가 섞는다(0.25초). 관성 블렌드는 목표를 지나가는 쪽의 속도를 버리므로, 손이 내려가기 시작한 뒤에 누르면 손이 한 프레임에 멈춘다. Dead Blending은 손을 가던 쪽으로 조금 더 보내며 줄인다. 이 노드는 두 슬롯의 요청만 받는다. 가드 전이의 요청은 전처럼 그래프 끝의 Inertialization 노드로만 간다(레이어의 `bUpdateBasePoseFirst`를 켜고 끝 노드의 `bForwardRequestsThroughSkippedCachedPoseNodes`를 끈다).
   - Flask 레이어는 메시 공간 회전 블렌드다. 가중치는 척추를 따라 오른다(`spine_01` 깊이 6: `spine_01`~`05` 1/6~5/6, 쇄골과 목부터 위 1). Lyra 상체 마스크의 척추 램프를 따른다.
   - 반전한 Flask 클립은 서는 자세가 로코모션과 좌우로 반대다(엉덩이 방향이 서서 50° 다르다). 램프는 그 비틂을 척추 다섯 관절에 나눈다. 머리는 클립의 방향(정면)을 지킨다.
   - `spine_05`보다 위는 가중치 1이다. 팔, 목, 머리가 클립의 서로 간 자세를 지켜야 병이 입에 닿는다. Lyra처럼 쇄골과 목을 0.75로 두면 머리 기준 손 위치가 클립과 4.3cm 달라졌다.
   - 상체 몽타주(Flask)는 이 슬롯에서 재생되어 다리는 로코모션을 그대로 쓴다. 슬롯에 몽타주가 없으면 두 입력이 같아서 가드 자세는 그대로 지나간다.
   - 전신 몽타주는 계속 레이어 뒤의 `DefaultSlot`에서 재생한다. 슬롯과 두 레이어는 `build_player_locomotion.py`가 그래프에 넣는다. `UpperBody` 슬롯은 스켈레톤에도 등록한다. `UpperBodyChain`은 등록하지 않는다(엔진이 등록되지 않은 슬롯을 `DefaultGroup`으로 다룬다).
3. 가드 머신 `Guard`의 상태는 Down, Begin, Idle, End다. Down은 캐시 포즈 `Locomotion`을 그대로 내서 레이어가 아무것도 바꾸지 않는다. 상태 이름을 `None`으로 하면 에디터가 죽는다.
4. 전이 규칙은 `UBFPlayerAnimInstance`의 `bGuardRaised`(`State.Guard`가 있다)와 `bGuardLowered`만 읽는다.
   - Down→Begin(`bGuardRaised`), Idle→End와 Begin→End(`bGuardLowered`), End→Begin(`bGuardRaised`)은 관성 블렌드다. 로코모션의 대기 자세와 `Guard_Idle`은 `Guard_Begin`의 첫 포즈와 `Guard_End`의 첫 포즈에서 최대 7cm 떨어진다. 잘라 넘기면 한 프레임에 튀고, 크로스페이드는 클립의 시간을 늦춘다. 관성 블렌드는 클립을 제 속도로 돌리면서 차이만 줄인다.
   - Begin→Idle과 End→Down은 자동 규칙이고 클립이 끝날 때 넘어간다(`automatic_rule_trigger_time` 0). End→Down도 관성 블렌드다. 자동 규칙은 남은 시간이 블렌드 시간보다 짧아지면 넘어가므로 트리거 시각을 0으로 두지 않으면 `Guard_End`의 끝이 잘린다.
   - 블렌드 시간은 `build_player_locomotion.py`의 `GUARD_RAISE_BLEND_SECONDS`(0.3초), `GUARD_LOWER_BLEND_SECONDS`(0.3초), `GUARD_END_TO_DOWN_BLEND_SECONDS`(0.2초)다.
5. 다리는 로코모션을 그대로 쓴다. 가드 중 걷기 속도는 `BFPlayerMovementRules::SelectMaxWalkSpeed`가 고른다(걷기 150cm/s). 가드 중에는 질주 입력을 버린다.
6. 가드 피격과 Guard Break 몽타주는 레이어 뒤의 `DefaultSlot`에서 전신으로 재생한다. 슬롯은 `bAlwaysUpdateSourcePose`를 켠다. 끄면 몽타주가 가중치 1인 동안 레이어 아래가 갱신되지 않고, 몽타주가 빠질 때 가드 머신이 Down에서 다시 시작해 `Guard_Begin`을 한 번 더 재생한다.
7. 가드 어빌리티(`UBFGuardAbility`)는 `InputTag.Guard`로 발동하고 `InputReleased`에서 끝난다. 선입력 버퍼에 보관하지 않는다. 공격, 구르기, 백스텝, 질주, 피격 반응을 취소한다. 경직 중에는 0.5초부터 선다. 공격과 구르기 중에는 `State.CancelWindow.Guard`가 열려 있을 때만 시작한다(`BFGuardRules::CanStartGuard`). 캐릭터는 가드 버튼을 누르고 있는 동안 매 프레임 가드를 다시 요청한다(`UpdateGuardRequest`). 그래서 캔슬 타이밍이 열리는 프레임에 가드로 넘어간다. 가드 버튼을 누르는 순간 보관된 약공격이나 Flask 입력을 버린다(`BFGuardRules::DoesGuardReplaceInput`). 버퍼가 가드보다 먼저 돌아서, 남겨 두면 그 입력이 가드를 막거나 끊기 때문이다. 보관된 구르기와 백스텝은 버리지 않는다. 캔슬 타이밍은 공격, 구르기, 백스텝 몽타주의 이동 캔슬 타이밍과 같은 시각이다. 가드가 설 때마다 `GameplayCue.Player.GuardRaise`를 한 번 낸다. 웨이브의 동시 재생이 1이라 빠르게 되풀이하면 앞 소리가 끊기고 겹치지 않는다.
8. 공격, 구르기, Flask는 `Ability.Player.Guard`를 취소한다. 그래서 가드 중에 누르면 가드가 끝나고 그 행동이 나간다.

### 무기 소켓

검과 방패는 `SK_DarkKnight`의 메시 소켓에 붙는다. 소켓 값과 근거는 [owned-fab-assets.md](../references/owned-fab-assets.md)의 "플레이어에 쓴 방법"에 있다.

- 검 소켓 `weapon_r`은 `weapon_r` 본에 붙는다. 이 본은 클립의 자루 위치를 따라간다. `Run_01`은 이 본을 손에 대해 16.4° 돌린다.
- 방패 소켓 `shield_l`은 `shield_l` 본에 붙는다. 값은 사용자가 스켈레탈 메시 에디터에서 가드 서기에 맞춘 것이다(위치 (6.30, 1.81, 0.64), 회전 roll 0.605 pitch 3.050 yaw 177.372). 가드 서기에서 왼손이 방패 손잡이를 쥔다. 값은 `set_weapon_sockets.py`에 있다.
- 방패 메시는 늘 이 소켓에 붙어 있고 가드에 따라 옮기지 않는다. 소켓이 하나라서 가드를 들고 내릴 때 방패가 소켓 사이를 섞여 가는 코드도 없다.
- 두 본은 Essential Sword & Shield Animation 마네킹의 레퍼런스 포즈로 메시 사본과 스켈레톤에 더했다(`add_player_bones.py`).

### 발 디딤

1. 클립의 발 디딤 노티파이(`UBFAnimNotify_Footstep`)가 발, 트레이스 본, 세기, 큐 태그를 담는다.
2. 노티파이는 캐릭터의 `UBFFootstepComponent`에 걸음을 받을지 묻는다(`TryAcceptStep`). 컴포넌트는 같은 발의 직전 걸음과의 간격이 최소 간격보다 짧으면 버린다.
3. 노티파이는 트레이스 본에서 아래로 트레이스 길이만큼 `ECC_Visibility` 트레이스를 쏜다. 트레이스 길이는 컴포넌트의 설정 에셋에서 읽는다. 맞지 않으면 큐를 내지 않는다.
4. 맞으면 노티파이가 캐릭터의 ASC에서 로컬 GameplayCue(`GameplayCue.Player.Footstep`)를 실행한다(`UBFAbilitySystemComponent::ExecuteGameplayCueLocal`). 이 함수는 큐 매니저에 아바타 대상의 Executed 이벤트를 바로 넘기고 리플리케이션하지 않는다. 큐 파라미터는 위치(맞은 점), 법선, 물리 머티리얼, 세기(`RawMagnitude`)다.
5. 큐(`UBFGameplayCueNotify_Footstep`)는 표면 × 세기로 칸을 찾는다. 없으면 같은 세기의 기본 표면 칸을 쓴다.
6. 큐는 소리를 낸다. 층마다 변형, 음량, 피치를 C++에서 고르고 MetaSound 하나에 파라미터로 넘긴다. 바로 앞에 고른 변형은 고르지 않는다. 직전 변형은 컴포넌트가 칸마다 기억한다.
7. 큐는 먼지를 낸다. 데이터 채널(`NDC_Footstep`)에 입자 하나당 항목 하나를 쓴다. 채널은 2500cm 격자 칸마다 `NS_Footstep_Dust` 컴포넌트를 하나 만들어 항목을 그린다.

표면은 Physical Material의 Surface Type이다. `SurfaceType1`이 `Stone`, `SurfaceType2`가 `Dirt`다(`Config/DefaultEngine.ini`). 물리 머티리얼이 없으면 기본 표면이다. 물리 머티리얼 에셋은 `Shared/Footstep/PM_Stone`, `Shared/Footstep/PM_Dirt`다.

#### 데이터 채널 항목

`NDC_Footstep`은 `_ThirdParty/NiagaraExamples`의 `NDC_Footsteps` 사본이라 필드 이름이 샘플의 것이다. 발 디딤에서는 뜻이 다르다.

| 필드 | 발 디딤에서의 뜻 |
|---|---|
| `Position` | 트레이스가 맞은 점 |
| `Normal` | 맞은 면의 법선 |
| `SurfaceType` | 입자 종류. 0은 먼지(`Smoke` 이미터), 1은 부스러기(`Debris` 이미터) |
| `Distance` | 크기 배율. 먼지의 크기와 짙기, 부스러기의 크기에 걸린다 |
| `Facing` | x가 속도 배율이다. 먼지가 퍼지는 거리와 부스러기의 속도에 걸린다. y, z는 0이다 |
| `Velocity` | 캐릭터 속도 |
| `Color` | 먼지와 부스러기의 색. 먼지는 RGB의 두 배를 모래색 스프라이트에 곱하고, 알파로 짙기를 정한다 |
| `FootstepType` | 세기(0 가벼움, 1 보통, 2 무거움) |

- 칸의 먼지 수와 부스러기 수만큼 항목을 쓴다. 앞쪽이 먼지, 뒤쪽이 부스러기다. 둘 다 0이면 쓰지 않는다.
- 먼지 이미터는 샘플의 움직임, 색, 크기 모듈을 끄고 드래곤 발 먼지의 머티리얼(`M_Dragon_RoarDust`)과 움직임을 쓴다(Q-087).
- 사본은 데칼 이미터를 뺐다. 샘플의 발별 위치 오프셋(`UsePositionOffset`)을 껐다. 항목 하나가 입자 하나를 낸다.
- 쓰기마다 Access Context의 `Location`을 걸음 위치로 준다. 칸은 이 값으로 정해진다.

#### 노티파이를 다시 만드는 순서

1. `SourceArt/Authoring/PlayerAnimation/duplicate_player_clips.py`가 클립을 복제하고 끝에서 2를 부른다.
2. `SourceArt/Authoring/Footstep/generate_player_footsteps.py`가 발 본(`ball_l`, `ball_r`)의 높이와 속도로 디딤 프레임을 찾아 노티파이를 다시 놓는다. 세기 규칙은 스크립트 위의 표다. 발 디딤 노티파이만 지우고 다시 놓는다. 다른 노티파이와 싱크 마커는 건드리지 않는다.
3. 먼지 에셋은 `build_footstep_dust.py`, MetaSound는 `build_footstep_metasound.py`, 소리 손질은 `process_footstep_audio.py`(시스템 파이썬), 데이터·큐·물리 머티리얼은 `build_player_footstep.py`가 만든다. 이 순서로 돌린다.
4. `build_footstep_sandbox_zones.py`가 `Maps/Sandbox` 왼쪽(y -3000, -4500, -6000)에 돌, 흙, 지정 없음 구역을 띄워 놓는다. 표면 구분을 PIE로 확인할 때 쓴다.

구르기와 백스텝의 착지 판정은 프레임 문턱을 쓰지 않는다. 클립에서 발마다 첫 디딤을 무거움, 이후 디딤을 보통으로 둔다.

### 보스와 플레이어

보스와 플레이어는 같은 데미지 경로를 쓴다. 데미지 계산은 공용 전투 세트만 읽는다. AttributeSet의 구성은 아래 "AttributeSet"에 있다.

## GAS 골격

### 클래스

| 클래스 | 폴더 | 하는 일 |
|---|---|---|
| `UBFAbilitySystemComponent` | `AbilitySystem/` | 입력 태그를 받아 그 태그에 묶인 어빌리티를 발동한다. 누름과 뗌을 따로 받는다. 선입력 버퍼를 갖고 매 프레임 `TG_PrePhysics`의 보조 틱에서 보관된 입력을 처리한다. 플레이어 캐릭터가 이 틱을 캐릭터 이동과 메시 틱보다 먼저 돌게 묶는다(`FlushInputBufferBefore`). 몽타주 구간 태그를 몽타주 인스턴스마다 센다(`OpenMontageWindow`, `CloseMontageWindow`, `OpenMontageWindowsAt`). 한 인스턴스가 연 구간을 전부 닫는다(`CloseMontageInstanceWindows`). 사망은 모든 구간을 닫는다(`CloseAllMontageWindows`). 로컬 GameplayCue를 실행한다(`ExecuteGameplayCueLocal`) |
| `UBFAbilityTask_PlayMontageWithWindows` | `AbilitySystem/` | 몽타주 어빌리티의 재생 태스크. 엔진 `UAbilityTask_PlayMontageAndWait`의 파생이라 인자와 콜백이 같다. 재생한 몽타주 인스턴스의 ID를 기억하고 재생을 시작한 프레임에 시작 위치를 품은 구간을 연다(`OpenMontageWindowsAt`). 태스크가 없어질 때 그 인스턴스가 연 구간을 `State.IFrames`까지 전부 닫는다. 어빌리티가 끝나거나 취소될 때와 어빌리티가 태스크를 끝낼 때가 그렇다. 근접 공격, 구르기와 백스텝, 피격 반응, Guard Break, 가드 피격, Flask가 쓴다. 사망은 엔진 태스크로 재생하고 모든 구간을 닫는다. 재생 함수는 둘이다. `PlayMontageWithWindows`는 엔진 태스크처럼 ASC를 거쳐 재생한다. `PlayMontageWithBlendSettings`는 블렌드 인 설정과 끊길 때의 블렌드 아웃을 받아 애님 인스턴스에 직접 재생한다. ASC의 재생 함수에 블렌드 설정 인자가 없어서 Flask가 이 길을 쓴다. 직접 재생에서는 어빌리티가 끝날 때 그 인스턴스가 아직 재생 중이면 태스크가 받은 블렌드 아웃으로 멈춘다 |
| `UBFGameplayAbility` | `AbilitySystem/` | 프로젝트 어빌리티의 베이스. 로컬에서만 실행하고 액터마다 인스턴스를 둔다. 비용 검사는 소모 어트리뷰트가 0보다 크면 통과한다(`BFStaminaRules::CanSpend`). 선입력 정책(`InputBufferBlockingTags`, `InputCancelWindowTag`, `InputWindowTag`)을 갖는다 |
| `UBFSprintAbility` | `AbilitySystem/` | 질주. 켜져 있는 동안 `State.Sprint`를 붙이고 Stamina 소모 이펙트를 건다. `State.Attack` 동안 발동하지 않는다 |
| `UBFDodgeAbility` | `AbilitySystem/` | 구르기와 백스텝. 비용을 먼저 치르고 몽타주를 재생한다. 몽타주가 끝날 때까지 `State.Dodge`를 붙인다. 구르기 블루프린트는 발동 때 입력 방향으로 돌아선다. 록온 중에는 위 "록온 구르기"대로 몽타주를 고른다. `State.Attack`과 `State.Dodge` 동안 입력이 보관되고 `State.CancelWindow.Dodge`에서 실행된다. `State.InputWindow.Dodge` 안에 누른 입력은 유효 시간으로 만료하지 않는다. 발동하면 공격 어빌리티(`Ability.Player.Attack`)와 다른 회피 어빌리티를 취소한다. `State.Dodge`는 발동을 막지 않는다. 대신 `BFPlayerMovementRules::CanStartDodge`가 회피 중에는 `State.CancelWindow.Dodge`가 열려 있을 때만 발동을 허용한다. 활성 중에 같은 어빌리티로 누름이 오면 자신을 끝내고 같은 핸들로 다시 발동한다. 몽타주는 `UBFAbilityTask_PlayMontageWithWindows`로 재생한다. 같은 어빌리티로 다시 발동하면 앞 어빌리티가 끝나면서 태스크가 앞 인스턴스의 구간을 I-Frames까지 닫는다 |
| `UBFMeleeAttackAbility` | `AbilitySystem/` | 근접 공격. 무기 정의가 부여하고 소스 오브젝트로 그 무기 정의를 갖는다. 발동하면 그 입력의 첫 공격을 재생하고, 켜져 있는 동안 누름이 오면 연계 규칙으로 다음 공격의 몽타주로 넘어간다. 몽타주가 끝나면 끝나고 중간에 끊기면 취소로 끝난다. `State.Attack`을 붙이고 질주, 구르기, 백스텝을 취소한다. 회피 몽타주가 블렌드 아웃에 들어간 뒤에는 공격 몽타주가 밀어내도 회피 태스크에 알림이 오지 않으므로 취소로 끝낸다. `State.Attack`과 `State.Dodge` 동안 입력이 보관되고 `State.CancelWindow.Attack`에서 실행된다. 공격을 시작할 때마다 공격 정의의 Stamina를 뺀다(`StaminaCostEffect`). `Event.Hit`를 받으면 대상에 데미지 이펙트(`DamageEffect`)를 걸고 히트스톱 큐를 실행한다. 몽타주는 `UBFAbilityTask_PlayMontageWithWindows`로 재생한다. 다음 공격으로 넘어갈 때는 앞 태스크를 끝내고 새 태스크를 만든다. 앞 태스크가 끝나며 앞 인스턴스의 구간을 닫는다. 넘어갈 때와 끝날 때 판정 구간을 멈춘다 |
| `UBFAnimNotifyState_HitWindow` | `AbilitySystem/` | `UBFAnimNotifyState_GrantTag`의 파생. `State.HitWindow`를 붙이고, 같은 구간의 시작과 끝을 소유자의 `UBFHitSweepComponent`에 알린다. 몽타주의 `HitWindow` 트랙이 쓴다 |
| `UBFDamageExecution` | `AbilitySystem/` | 데미지 이펙트의 실행 계산. 피해를 계산해 대상 HP에서 뺀다. 아래 "피해"에 있다 |
| `UBFAnimNotifyState_GrantTag` | `AbilitySystem/` | 몽타주 구간 동안 소유자 ASC에 태그를 붙인다. 공격과 회피 몽타주에 붙는 태그는 위 "플레이어의 공격 한 번" 4번에 있다. 몽타주 재생이면 노티파이의 몽타주 인스턴스 ID로 ASC의 구간 기록을 거친다. 블렌드 아웃 중인 몽타주 인스턴스의 구간은 열지 않는다. 버퍼가 애니메이션 갱신 뒤에 돌던 때 옛 구르기의 이동 캔슬이 새 구르기를 끊어서 넣었다. 버퍼 틱을 앞으로 옮긴 뒤의 PIE에서는 걸러진 것이 0번이었다. 지금도 필요한지는 확인하지 않았다. 위치가 주어지면 그 위치에서 열려 있는 구간을 몽타주 데이터에서 읽는다(`GetTagsOpenAt`) |
| `UBFAttributeSet` | `AbilitySystem/` | 세 세트의 추상 베이스. 현재값을 0과 최대값 사이로 자르는 함수와 `FillVitalsToMax`를 갖는다 |
| `UBFCombatAttributeSet`, `UBFPlayerAttributeSet`, `UBFBossAttributeSet` | `AbilitySystem/` | 아래 "AttributeSet"의 세 세트 |
| `BFGameplayTags` | `AbilitySystem/` | 네이티브 태그 선언 |
| `ABFCharacterBase` | `Character/` | ASC를 직접 갖는다. 소유자와 아바타가 자기 자신이다. 시작 이펙트와 시작 어빌리티를 적용한다. 히트스톱 때 흔들 컴포넌트(`GetHitShakeComponent`, 기본은 메시)를 알려 준다 |
| `ABFPlayerCharacter` | `Character/` | 공용 전투 세트와 플레이어 세트를 갖는다. 매핑 컨텍스트를 더하고 입력 태그 매핑과 축 입력을 바인딩한다. 구르기 버튼을 판정하고 이동 속도와 회전 방식을 상태 태그에 맞춘다. 이동 입력을 놓을 때 땅 속도로 걸음새(`EBFLocomotionGait`)와 정지 제동을 정한다. Stamina가 줄면 회복 지연 이펙트를 다시 건다. 동작이 진행되는 동안 회복을 막고 끝나면 회복 지연을 다시 센다(아래 "Stamina 소모와 회복"). 전투 설정 에셋의 선입력 유효 시간을 ASC에 넘긴다. 무기 정의(`WeaponDefinition`)의 어빌리티를 `BeginPlay`에서 부여한다. `State.TurnWindow` 동안 몸을 공격 방향으로 돌리고, `State.CancelWindow.Move`에서 이동 입력이 있으면 공격, 구르기, 백스텝 어빌리티를 취소한다. `BeginPlay`에서 `DA_Combat`의 Stamina 소모 치트 기본값을 ASC에 넘긴다. 공격과 회피 중에는 이동 입력을 캡슐에 넣지 않는다. 검과 방패 메시 컴포넌트를 `weapon_r`, `shield_l` 소켓에 붙인다. 두 컴포넌트는 충돌이 없다. `UBFHitSweepComponent`를 갖고 `BeginPlay`에서 검 메시, 무기 정의의 스윕 형상, `DA_Combat`의 나누기 값을 넘긴다 |
| `UBFPlayerMovementSettings` | `Character/` | 이동 데이터 에셋(`DA_PlayerMovement`)의 형식. 걷기, 달리기, 질주, 록온 걷기와 달리기 속도, 가속과 일반·회피 제동, 걷기 입력 경계, 회전 속도, 록온 구르기 경계 각도와 회전 속도, 록온 클립 방향 경계 각도와 이력 폭, Move 시작 위치, 이동과 정지 판정 속도 문턱, 다섯 전이의 블렌드 시간, 걸음새별 정지 설정(`FBFLocomotionStopSettings`)을 담는다 |
| `BFPlayerMovementRules` | `Character/` | 이동 입력 유무, 걷기 판정(걷기 키 포함), 이동 판정, 상태 전이 불리언 선택, 걸음새 선택, 정지 제동 사용 여부와 보간, 질주 여부, 질주 소진, 구르기와 백스텝 선택, 록온 구르기 방향 선택, 록온 클립 방향 선택, Orientation Warping 각도의 순수 규칙 |
| `UBFPlayerAnimInstance` | `Character/` | AnimBP의 C++ 부모. 속도, 방향, 록온, 질주, 회피, 스트레이프 여부와 록온 클립 방향, Orientation Warping 각도, 이동 의도, 상태 전이 불리언 넷, 예측 정지 거리, 정지 클립이 끝났는지를 매 프레임 채운다. 록온 중의 제자리 스텝의 비율과 시각도 채운다. 노드 함수 `OnMoveBecomeRelevant`, `OnStopBecomeRelevant`, `OnStopUpdate`, `OnTurnInPlaceUpdate`를 갖는다. 적용한 시작 위치, 정지 클립과 시각, 상태에 들어간 횟수를 확인용으로 남긴다. 애님 그래프는 `ABP_Player`에 있다 |
| `ABFTrainingDummy` | `Character/` | 록온과 공격 시험용 더미. `IBFTargetable`을 구현하고 지점 목록 에셋(`LockOnPoints`)을 가리킨다. 공용 전투 세트를 갖는다. 캡슐이 `HitDetection` 채널에 Overlap으로 반응한다. HP가 0이 되면 `HPRefillDelaySeconds` 뒤에 HP를 최대로 채운다. 히트스톱 때 흔들리는 것은 `Body` 메시다 |
| `IBFTargetable`, `UBFLockOnPointSet`, `UBFLockOnComponent`, `BFLockOnTargeting`, `UBFLockOnSettings` | `Combat/` | 위 "록온"과 "록온 지점 전환"의 구성 |
| `FBFPressDurationClassifier` | `Input/` | 버튼의 누름과 뗌 시각으로 "짧게 놓음"과 "길게 누르는 중"을 판정한다 |
| `FBFInputBuffer`, `BFInputBufferRules` | `Input/` | 선입력 버퍼의 한 칸 보관과 순수 규칙. 실행·보관·버림·만료 판단, 입력 접수 구간의 만료 면제, 이동 캔슬 판단 |
| `UBFAttackDefinition`, `BFAttackRules` | `Combat/` | 공격 정의 데이터 에셋의 형식과 연계·방향 보정 규칙. 다음 공격 칸이 비어 있으면 그 입력의 첫 공격으로 간다. 방향 보정의 목표는 록온한 지점 쪽이 먼저이고(지점이 수평 100cm 안이면 없는 것으로 본다), 없으면 이동 입력 방향, 둘 다 없으면 돌지 않는다 |
| `UBFWeaponDefinition` | `Combat/` | 무기 정의 데이터 에셋의 형식. 부여할 어빌리티, 입력 태그별 첫 공격, 스윕 형상(`FBFWeaponSweepShape`), 검 궤적의 값(`Trail`), 날에 묻는 피의 값(`Blood`)을 담는다 |
| `UBFSwordTrailComponent`, `BFSwordTrailRules`, `FBFTrailRibbon`, `UBFAnimNotifyState_SwordTrail` | `Combat/` | 검 궤적. 몽타주의 `SwordTrail` 구간 동안 날이 지나간 면을 컴포넌트가 메시로 그린다. 값은 무기 정의의 `Trail`이다. 판정에는 관여하지 않는다 |
| `UBFWeaponBloodComponent` | `Combat/` | 날에 묻는 피. 피해 적용이 막히지 않은 베기로 HP가 줄었다고 알리면(`ABFCharacterBase::HandleSlashLanded`) 검 메시의 Custom Primitive Data `Blood Amount`를 1로 올리고 `FadeSeconds` 동안 0으로 내린다. 값은 무기 정의의 `Blood`다. 재질은 `MI_Player_SwordBlood`이고 만드는 스크립트는 `SourceArt/Authoring/PlayerSwordBlood/`에 있다 |
| `BFFadeRules` | `Combat/` | 정한 시간 동안 한 값에서 다른 값으로 가는 순수 규칙. 날의 피, 드래곤의 상처와 눈빛이 쓴다 |
| `UBFCombatSettings`, `UBFHitFeelSettings` | `Combat/` | 전투 설정(`DA_Combat`)과 타격감 설정(`DA_HitFeel`)의 형식. 선입력 유효 시간, 방향 보정 회전 속도, 스윕을 나누는 기준, Stamina 소모 치트의 기본값(`bWaiveStaminaCost`), 무게별 히트스톱 길이, 히트스톱 시간 배율, 메시 흔들림의 진폭과 진동수를 담는다. 흔들림 오프셋 계산(`GetHitShakeOffset`)도 갖는다 |
| `UBFHitSweepComponent`, `BFHitDetectionRules` | `Combat/` | 아래 "판정"의 스윕 컴포넌트와 순수 규칙(나누는 수, 판정 구간 자르기, 스윕 단계 만들기, 새로 맞은 액터 고르기) |
| `BFDamageRules` | `Combat/` | 피해 식(가드와 속성 포함), `State.IFrames`로 피해를 막는 규칙, 이펙트 전후 HP로 변화를 나누는 규칙(`ClassifyHPChange`: 없음, 피해, HP 0) |
| `UBFHitReactionAbility`, `UBFDeathAbility` | `AbilitySystem/` | 위 "피격 반응"과 "사망과 다시 서기"의 어빌리티. 게임플레이 이벤트로 발동한다 |
| `UBFFlaskAbility`, `BFFlaskRules` | `AbilitySystem/` | 아래 "Flask"의 어빌리티와 순수 규칙(충전, 시작 조건, 이어 마시기, 회복 여부, 걷기 강제) |
| `EBFHitDirection`, `BFHitReactionRules` | `Combat/` | 공격이 온 방향(앞, 뒤, 왼쪽, 오른쪽)과 그 순수 규칙(공격자 쪽 각도, 방향 고르기, 피격 중 발동 허용, 등급 읽기, 등급과 방향에서 동작과 돌아서기 고르기, 공격자 쪽 yaw) |
| `EBFHitGrade` | `Combat/` | 피격 등급(경직, 넘어짐, 날려감, 쓰러짐). 공격 정의의 `HitGrade` 값이다. 기본값은 경직이다 |
| `UBFGameplayCueNotify_PlayerHit` | `Character/` | 플레이어 피격 큐의 형식. 벤 공격과 친 공격에 서로 다른 효과를 낸다. 에셋은 `GC_Player_Hit_Stagger`다. 아래 "베는 소리"에 있다 |
| `UBFGameplayCueNotify_Slash`, `UBFSlashEffectSettings` | `Combat/` | 베는 적중 큐와 그 설정(`DA_SlashEffects`)의 형식. 맞은 쪽에 따라 타격 이펙트와 핏줄기를 벤 방향으로 스폰한다 |
| `UBFDamageReactionSettings` | `Character/` | 피격 설정(`DA_DamageReaction`)의 형식. 방향 경계 각도, 가드가 막는 각도, 가드 소모의 하한 배율, 사망 연출의 길이를 담는다 |
| `BFDeathRules` | `Character/` | 사망 연출 순서의 순수 규칙. 몸이 멈추는 몽타주 위치와 재생 배율로 멈추는 시각을 구하고(`GetRestSeconds`), 두 길이를 더해 디졸브 시작과 끝을 만든다(`MakeDeathSequence`) |
| `ABFGameplayCueNotify_DeathDissolve` | `Character/` | `GameplayCue.Player.Death.Dissolve`의 큐 액터 형식. 에셋은 `GC_Player_DeathDissolve`다. 아래 "사망과 다시 서기"에 있다 |
| `ABFHUD` | `UI/` | HUD 액터. 위젯과 ViewModel을 만들고 폰의 ASC에 묶는다. 위 "UI"에 있다 |
| `UBFGaugeViewModel`, `UBFHealthBarViewModel`, `UBFStaminaBarViewModel`, `BFHealthBarRules`, `UBFHealthBarSettings` | `UI/` | 아래 "HP와 Stamina 막대"의 ViewModel, 순수 규칙, 설정(`DA_PlayerHealthBar`, `DA_PlayerStaminaBar`)의 형식 |
| `UBFBossHealthBarViewModel`, `BFBossHealthBarRules`, `UBFBossHealthBarSettings` | `UI/` | 아래 "보스 체력 바"의 ViewModel, 순수 규칙, 설정(`DA_BossHealthBar`)의 형식 |
| `UBFFlaskViewModel` | `UI/` | 아래 "Flask 표시"의 ViewModel |
| `UBFLockOnReticleViewModel`, `BFLockOnReticleRules`, `UBFLockOnReticleSettings` | `UI/` | 아래 "조준점"의 ViewModel, 순수 규칙, 설정(`DA_LockOnReticle`)의 형식 |
| `ABFTestHitSweepActor` | `Tests/` | 에디터 빌드에만 있는 시험용 공격 액터. 모습이 없고 ASC와 공용 전투 세트를 갖는다. `Configure`로 공격 정의, 데미지 이펙트, 공격력, 스윕 선분과 구체 반지름, 첫 발사와 간격을 받는다. `Follow`로 따라갈 액터와 방향을 받으면 매 틱 그 액터의 yaw 기준으로 그 방향 앞에 서서 그 액터의 가슴 뼈 위치에 길이 0의 구를 둔다(`GetChestPoint`). `FireSweep`이 `HitDetection` 채널을 구체로 훑고 `BFHitDetectionRules::SelectNewHits`로 고른 대상마다 자기 ASC에 `Event.Hit`를 보낸다. 이벤트를 받아 `GE_Damage`와 히트스톱 큐를 대상에게 건다. 스윕을 디버그 그리기로 보인다. 자동화 테스트와 PIE 스크립트가 월드에 놓고 레벨에는 저장하지 않는다 |
| `ABFTestLockOnTarget` | `Tests/` | 에디터 빌드에만 있는 시험용 록온 대상. 스켈레탈 메시 하나와 본 이름 지점 목록을 갖고 `IBFTargetable`을 구현한다. 메시는 충돌이 없다. `SpawnTestTarget`이 월드에 놓고 `Configure`로 메시와 본 이름을 받는다. 자동화 테스트와 PIE 스크립트가 놓고 레벨에는 저장하지 않는다 |
| `BFTestAttackRules` | `Tests/` | 에디터 빌드에만 있는 시험용 공격의 순수 규칙과 기본값. 콘솔 명령 인자 읽기(여섯 번째 인자가 피격 등급), `rotate`의 다음 방향(앞, 오른쪽, 뒤, 왼쪽), 방향별 배치를 담는다. 판정은 길이 0의 구 하나를 가슴 뼈(`spine_04`)에 둔다. 기본값(거리 200cm, 뼈가 없을 때의 가슴 높이 30cm, 반지름 40cm, 공격력 100, 간격 2초)은 자동화 테스트 고정 장치와 함께 쓴다 |
| `ABFGameplayCueNotify_Looping` | `AbilitySystem/` | 엔진 `AGameplayCueNotify_Looping`의 파생. 켜질 때 낸 Niagara 이펙트에 사용자 파라미터 값을 넣는다(`NiagaraFloatParameters`, 이름은 `User.` 뒤의 이름). `bSetRelativeTransform`이면 붙인 이펙트를 소켓 기준 `RelativeLocation`, `RelativeRotation`에 놓는다. 엔진의 배치 회전 덮어쓰기는 월드 회전이고, 붙여 낸 이펙트는 큐 파라미터의 위치를 소켓 기준 오프셋으로 쓰기 때문이다. `bParticlesEndAtOnce`이면 큐를 끌 때 남은 입자도 바로 지운다. `StartAheadParameter`를 채우면 노티파이가 시작한 때에 대상이 지금보다 몇 cm 앞에 있었는지를 그 이름의 사용자 파라미터에 넣는다. 큐는 시작 시각을 지난 첫 프레임에 켜지므로, 빨리 움직이는 대상의 폭발 이펙트가 프레임레이트에 따라 밀리지 않게 한다. 노티파이는 그 프레임의 이동보다 먼저 올 수 있어, 포즈가 확정될 때 한 번 더 셈한다. 고속 낙하의 먼지(`GC_Dragon_DiveSlam`)가 쓴다. 드래곤의 브레스 불줄기(`GC_Dragon_Breath`), 화염 훑기의 불줄기(`GC_Dragon_FlameSweep`), 백점프 브레스의 불줄기(`GC_Dragon_BackJumpBreath`), 화염구(`GC_Dragon_Fireball`), 인트로 포효의 두 큐가 쓴다 |
| `ABFGameplayCueNotify_HitStop` | `Combat/` | `GameplayCue.HitStop`의 큐 액터 형식. 에셋은 `GC_HitStop`이다. 아래 "히트스톱"에 있다 |
| `UBFDebugOverlaySubsystem` | `Debug/` | 개발자 오버레이. 아래 "개발자 오버레이"에 있다 |
| `BFCollisionChannels` | `Combat/` | 프로젝트 충돌 채널의 이름. `HitDetection`은 `ECC_GameTraceChannel1`이다 |
| `UBFAnimationAuthoringLibrary` | `BossFightEditor` 모듈의 `Authoring/` | 에디터 전용 제작 함수. 복제한 애니메이션 에셋의 스켈레톤을 바꿔 단다. AnimBP의 스테이트 머신에 상태, 진입 연결, 전이, 전이 규칙의 불리언, 노드 함수를 넣는다. 상태의 Always Reset On Entry를 켠다. 애님 노드의 값을 Always Dynamic으로 바꾼다. 스테이트 머신의 구성을 글로 읽는다. 애니메이션 모디파이어를 클립에 적용한다. 스켈레톤에 슬롯을 그룹과 함께 등록하고(`AddSlotToGroup`, `GetSlotGroupName`), 스켈레톤을 지정한 미러 데이터 테이블을 만든다(`CreateMirrorDataTable`, 팩토리가 파이썬에 스켈레톤을 열지 않는다). 몽타주의 섹션을 이름, 시작 시각, 다음 섹션으로 다시 만든다(`SetMontageSections`). 파이썬으로 세그먼트를 바꾼 몽타주는 저장된 길이가 다시 열 때까지 그대로라서 섹션을 놓기 전에 길이를 다시 잰다. 스켈레톤에 그 이름의 소켓이 없을 때만 소켓을 더한다(`AddSkeletonSocketIfMissing`, 파이썬에는 스켈레톤의 소켓 목록이 열려 있지 않다). 내장 MCP 툴로는 상태와 전이를 만들 수 없기 때문이다 |
| `ABFBossCharacter` | `Character/` | 공용 전투 세트와 보스 세트를 갖는다. `IBFTargetable`을 구현하고 지점 목록 에셋(`LockOnPoints`)을 가리킨다. 트리 에셋(`AIStateTree`)을 가리킨다. `bStartAIOnBeginPlay`가 켜져 있으면 `BeginPlay`에서 AI 컨트롤러의 트리를 시작한다. 기본값은 켜짐이다. 레벨에 놓은 인스턴스는 이 칸을 끌 수 있다. 끈 보스는 `bf.Cheat.BossAI on`이 시작한다. 피해와 사망을 트리에 이벤트로 보낸다 |
| `ABFBossAIController` | `Boss/AI/` | 보스 AI 컨트롤러. `UStateTreeAIComponent`를 갖는다. 보스에 빙의할 때 보스의 `AIStateTree`를 넣는다. 트리는 보스가 시작한다. 레벨에 놓은 보스는 공격 어빌리티를 받기 전에 빙의되기 때문이다 |
| `UBFBossLocomotionComponent`, `BFBossLocomotionRules`, `UBFBossLocomotionSettings` | `Boss/` | 보스의 걷기, 제자리 회전, 방향 제어. 걷기와 회전은 루트모션 몽타주다. 걷는 중 조향과 공격 준비의 추적은 AI 컨트롤러의 포커스와 회전 속도로 한다. `TurnToward`는 회전 속도 0으로 제자리 회전 몽타주를 한 번 재생한다. 각도가 `TurnSmallMaxAngle` 이하면 45° 몽타주(`TurnSmallLeft/RightMontage`), 넘으면 90° 몽타주를 고른다(`UseSmallTurn`). 45° 몽타주가 비어 있으면 90° 몽타주를 쓴다. 회전 몽타주는 Motion Warping(`TurnWarpTargetName`)으로 대상 방향까지 돈다. 그 방향은 몽타주가 시작될 때 한 번 정하고(`TurnWarpMaxAngle`까지) 대상이 움직여도 바꾸지 않는다. 공격 정의에 `Dive`가 있으면 고정할 때까지 틱마다 워핑 목표 셋을 다시 정하고 고정한 뒤에는 바꾸지 않는다(`BeginDive`). `MoveToward`는 받은 거리에서 멈출 때까지 걷는다. `LockFacing`이 회전 속도를 0으로 둔다. 걷기를 멈추면 블렌드가 끝날 때까지 발을 지켜본다. 아래 "걷기를 멈출 때의 발"에 있다. 걸을지 돌지는 트리가 정한다. 설정 형식은 `DA_Dragon_Locomotion`의 것이다 |
| `UBFBossDeathFallComponent` | `Boss/` | 위 "깨어남과 사망"의 컴포넌트. 공중에서 죽은 보스를 중력으로 바닥까지 내린다. 공중 판정, 한 틱의 낙하, 착지 판정은 `BFBossDeathFallRules`에 있다 |
| `UBFBossBodyPushOutComponent`, `BFBossBodyPushOutRules`, `UBFBossBodyPushOutSettings`, `UBFAnimNotifyState_BossNoPush` | `Boss/` | 위 "드래곤의 몸 충돌"의 컴포넌트, 순수 규칙(겹친 깊이, 수평으로 미는 벡터, 속도 상한, 밀지 않는 구간), 데이터 에셋 형식, 밀지 않는 구간의 노티파이. 설정 형식은 `DA_Dragon_BodyPushOut`의 것이다. |
| `UBFBossCombatComponent`, `UBFBossCombatSettings` | `Boss/` | 대상 얻기와 공격 시작. 상태나 패턴을 고르는 함수는 없다. 트리가 판단한다. 위 "보스의 공격 한 번"에 있다. 설정 형식은 `DA_Dragon_Combat`의 것이다 |
| `FBFBossTurnCurve` | `Boss/` | 공격 준비의 회전을 몽타주 시간에 나누는 순수 계산. 곡선, 추적을 시작하는 위치, 고정 위치, 건너뛸 토막을 받아 프레임마다 추적 속도에 곱할 비율을 낸다 |
| `FBFBossDive`, `BFBossDiveRules` | `Boss/` | 대상 자리로 뛰어드는 공격의 값과 순수 계산. 루트의 자리, 바라보는 방향, 대상의 자리, 클립에 남은 이동으로 활강의 끝, 충돌, 멈출 자리를 낸다. 경계까지 남은 거리는 함수로 받는다 |
| `FBFBossAim`, `BFBossAimRules` | `Boss/` | 공격의 타를 대상 자리로 다시 겨누는 값과 순수 계산. 클립이 구간 끝에 루트를 둘 자리와 대상의 자리로 루트가 갈 자리와 방향을 낸다 |
| `UBFBossAttackAbility`, `UBFBossAttackDefinition` | `AbilitySystem/`, `Boss/` | 보스 공격 어빌리티와 공격 정의 데이터 에셋의 형식. 정의는 몽타주, 재생 속도, 조준 각도, 선택 연결, 추적과 판정 중 추적 속도, 회전 곡선, 대상 자리로 뛰어드는 값(`Dive`), 타마다 다시 겨누는 값(`Aims`), 충격파(`Shockwave`), 종료 자세의 끝(`FollowThroughEnd`)과 그 뒤에 플레이어를 보는지(`bWatchAfterFollowThrough`), 본 도형(구간마다 다르면 `WindowShapes`), 나누는 값, 피해에 쓸 플레이어 공격 정의(`HitAttack`, 구간마다 다르면 `WindowHitAttacks`), 데미지 이펙트를 담는다. `FindAttackIntervals`는 몽타주에서 판정 구간과 투사체 방출 구간을 읽는다. 선딜레이와 종료 자세의 길이는 `BFBossAttackPhaseRules`가 잰다. 테스트 `BossFight.Dragon.Attack.WindupRule`이 `Content/_BossFight/Dragon/Data/`의 모든 보스 공격 정의에서 하한(340ms, 170ms)과 구간별 목록의 개수, 본과 섹션의 이름을 본다 |
| `UBFBossProjectileComponent`, `UBFBossProjectileDefinition`, `BFBossProjectileRules`, `UBFAnimNotifyState_BossProjectile` | `Boss/` | 아래 "날아가는 판정"의 컴포넌트, 데이터 에셋 형식, 순수 규칙(길 위의 위치, 커지는 반지름, 방출 수, 최소 간격), 방출 노티파이 |
| `UBFAnimNotify_GameplayCue`, `UBFAnimNotifyState_GameplayCue` | `AbilitySystem/` | 몽타주에서 GameplayCue를 로컬로 한 번 실행하거나 구간 동안 켠다. 큐는 메시에 붙는다. 한 번 실행하는 큐는 `FloorBone`을 주면 그 본 아래의 바닥에서 난다. 구간 큐의 `RawMagnitude`에는 애니메이션이 구간의 시작을 지난 초가 들어간다. `BFCue` 로그를 남긴다 |
| `FBFBoneSweepShape`, `BFBoneSweepRules` | `Combat/` | 위 "본 도형 판정"의 도형 형식과 순수 규칙(도형의 캡슐 변환, 나눈 스윕 걸음) |
| `FBFShockwave` | `Combat/` | 위 "충격파"의 값 형식 |
| `FBFStateTreeTask_BossTargetInfo`, `FBFStateTreeTask_ActivateAttack`, `FBFStateTreeTask_SetTagCooldown`, `FBFStateTreeTask_GrantTag`, `FBFStateTreeTask_PlayMontage`, `FBFStateTreeTask_ApproachTarget`, `FBFStateTreeTask_TurnToTarget`, `FBFStateTreeTask_TurnToPlace`, `FBFStateTreeTask_PickOpenPlace`, `FBFStateTreeTask_WalkToPlace`, `FBFStateTreeCondition_AbsoluteAngleCompare`, `FBFStateTreeCondition_HasOwnedTag`, `FBFStateTreeCondition_CanReachInArena`, `BFBossConditionRules` | `Boss/AI/` | 보스 StateTree의 범용 부품. 인스턴스 데이터를 Context, Parameter, Input, Output으로 나눈다. 문턱은 입력으로 받는다. `Play Montage`는 어빌리티를 거치지 않고 몽타주를 재생한다. `Set Tag Cooldown`은 지속 시간이 있는 `UBFTagCooldownEffect`(`AbilitySystem/`)로 태그를 붙이고 0초면 지운다. `Pick Open Place`는 갈 자리를 한 번 고른다. 방향은 `BFArenaBoundaryRules::FindWalkDirection`이 정한다. `Turn To Place`는 그 자리 쪽으로 한 번 돌고, `Walk To Place`는 그 자리까지 걷는다. `Grant Tag`는 상태에 있는 동안만 태그를 붙인다. 각도 비교의 순수 함수는 `BFBossConditionRules::CompareAbsoluteAngle`이다 |
| `UBFBossAnimInstance`, `BFBossLookAtRules`, `UBFBossLookAtSettings`, `UBFBossWatchSettings`, `UBFAnimNotifyState_BossLookAt` | `Boss/` | 보스 AnimBP의 C++ 부모와 머리 바라보기. 대상 쪽 yaw와 pitch를 한계 안으로 자르고 따라가는 속도로 옮긴다. 목뼈 사슬마다 가중치를 나눈다. 공격 사이에는 늘 켜져 있고, 공격 중에는 몽타주의 노티파이가 켜고 끈다. 공격의 종료 자세가 끝난 뒤에는 공격 정의에 따라 평소의 것이 다시 켜진다. 아래 "평소의 바라보기"와 "공격의 바라보기"에 있다. 설정은 평소의 `DA_Dragon_LookAt_Watch`, 화염구의 `DA_Dragon_LookAt_Fireball`, 브레스의 `DA_Dragon_LookAt_Breath`, `DA_Dragon_LookAt_BreathFire`, `DA_Dragon_LookAt_BreathFollow`다. |
| `BFBossCameraFadeRules`, `UBFBossCameraFadeSettings` | `Boss/` | 위 "카메라 가까운 드래곤 페이드"의 순수 규칙(관까지의 거리, 사라지고 돌아오는 값)과 데이터 에셋 형식(`DA_Dragon_CameraFade`) |
| `UBFBossWoundComponent`, `BFBossWoundRules`, `UBFBossWoundSettings` | `Boss/` | HP에 따른 상처와 죽을 때 꺼지는 눈빛의 컴포넌트, 순수 규칙(HP의 비율에서 상처의 값), 데이터 에셋 형식(`DA_Dragon_Wounds`). 위 "드래곤의 비늘"에 있다 |
| `FBFBossHitReaction`, `BFBossHitReactionRules`, `UBFBossHitReactionSettings`, `FBFAnimNode_BossFlinch`, `FBFAnimNode_BossHoldFeet` | `Boss/` | 위 "드래곤의 피격 반응"의 상태, 순수 규칙, 데이터 에셋 형식(`DA_Dragon_HitReaction`), 애님 노드. 애님 그래프 노드는 `BossFightUncookedOnly` 모듈의 `Animation/`에 있다 |
| `UBFBossClawTrailComponent`, `BFBossClawTrailRules`, `UBFBossClawTrailSettings` | `Boss/` | 위 "드래곤의 할퀴기 궤적"의 컴포넌트, 순수 규칙, 데이터 에셋 형식 |
| `UBFBossWindComponent`, `BFBossWindRules`, `UBFBossWindSettings`, `UBFAnimNotify_BossWind` | `Boss/` | 위 "드래곤의 바람"의 컴포넌트, 순수 규칙, 데이터 에셋 형식(`DA_Dragon_Wind`), 노티파이 |
| `UBFFloorMarkSubsystem`, `BFFloorMarkRules`, `UBFFloorMarkSettings`, `UBFGameplayCueNotify_FloorMark` | `Boss/` | 위 "드래곤의 바닥 자국"의 월드 서브시스템, 순수 규칙, 데이터 에셋 형식(`DA_Dragon_FloorMarks`), 큐의 형식 |
| `UBFFireResolutionSubsystem`, `BFFireResolutionRules` | `Boss/` | 위 "불을 뿜는 동안의 해상도"의 월드 서브시스템과 순수 규칙 |
| `UBFBossVoiceComponent`, `BFBossVoiceRules`, `UBFBossVoiceSettings`, `ABFGameplayCueNotify_BossVoice` | `Boss/`, `AbilitySystem/` | 아래 "드래곤의 목소리"의 컴포넌트, 순수 규칙, 데이터 에셋 형식(`DA_Dragon_Voice`), 목소리 큐의 부모 |
| 보스 치트(`bf.Cheat.BossMontage`, `bf.Cheat.BossLookAt`, `bf.Cheat.BossPattern`, `bf.Cheat.BossTurn`) | `Tests/` | 에디터 빌드에만 있다. 몽타주만 재생, 바라보기 켜고 끄기, 이름으로 패턴의 공격 시작, 대상 쪽으로 한 번 회전. `BossTurn`은 트리를 먼저 끄고 쓴다 |
| `ABFGameMode`, `ABFPlayerController` | `Player/` | 프로젝트의 게임 모드와 플레이어 컨트롤러. 컨트롤러는 `FBFHeldKeyInputProcessor`를 Slate에 등록하고, 일시 정지 메뉴와 결과 메뉴의 `Restart`에서 누르고 있던 버튼을 다시 누를 때까지 막는다(`KeepHeldButtonsInert`). 결과 메뉴의 `Restart`는 걷기 키를 막지 않는다. 이동을 일으키는 키나 스틱이 바뀌면 `BFMove` 로그를 한 줄 남긴다 |
| `FBFHeldKeys`, `FBFHeldKeyInputProcessor`, `BFHeldKeyRules` | `Input/` | 눌린 키 기록, 그것을 채우는 Slate 입력 전처리기, 막을 키를 고르는 순수 규칙(Boolean 액션의 디지털 키). 전처리기는 메뉴가 입력을 가져간 동안에도 실제 키의 누름과 뗌을 본다. 막은 키의 반복 입력은 뗄 때까지 버린다. 앱이 포커스를 잃으면 눌린 키 기록을 비운다. 그동안 뗀 키의 뗌이 오지 않기 때문이다. 막은 키는 그대로 막는다 |
| `FBFCursorHolder`, `BFCursorHoldRules` | `Input/` | 전투 중 마우스를 게임 창에 붙잡아 두는 Slate 입력 전처리기와 그 순수 규칙. 게임이 입력을 받고 창이 앞에 있을 때 마우스 캡처와 커서 가둠을 매 프레임 보고, 풀린 것만 다시 건다. 메뉴, 조정 패널, 콘솔이 열리면 커서를 놓는다. 에디터(PIE)에서는 등록하지 않는다. 상태가 바뀌면 `BFCursorHold` 로그를 한 줄 남긴다 |
| `UBFPauseScreenWidget`, `UBFPauseMenuWidget`, `UBFControlsGuideWidget`, `UBFControlsGuideRowWidget`, `UBFPauseMenuViewModel`, `UBFPauseMenuSettings`, `BFPauseRules`, `BFControlsGuideRules` | `UI/` | 일시 정지 메뉴와 조작 안내. 두 화면의 부모(`UBFPauseScreenWidget`)가 `UI.Action.Pause`와 `UI.Action.Back`을 CommonUI UI 액션으로 받는다. 조작 안내는 `IMC_Player`에서 줄을 만든다(`FBFControlsGuideRow`). 게임패드가 아닌 키(키보드와 마우스)는 키 캡 없이 게임패드 라벨과 같은 글자로 쓰고, 한 칸에 여럿이면 ` / `로 나눈다(`BFControlsGuideRules::IsTextOnlyKey`, `SeparatesKeys`, `WBP_KeyText`) |
| `ABFTitleGameMode` | `Player/` | Title 맵의 게임 모드. 플레이어 캐릭터를 만들지 않는다. 위 "타이틀 화면"에 있다 |
| `UBFIntroSubsystem`, `BFIntroRules`, `UBFBossIntroSettings` | `Player/`, `Boss/` | 첫 만남의 인트로와 그 순수 규칙, 데이터 에셋 형식(`DA_Dragon_Intro`). 위 "인트로"에 있다 |
| `UBFIntroCameraPlayer` | `Camera/` | 인트로의 시퀀스를 보스의 자리에 놓고 튼다. 시퀀서를 아는 곳은 여기뿐이다 |
| `UBFBlackCoverWidget`, `BFBlackCoverRules` | `UI/` | 싸움과 타이틀을 페이드로 열고 맵을 넘어갈 때 화면을 닫는 검은 막과, 닫는 어둠과 맵을 여는 때를 정하는 순수 규칙. 위 "결과 화면과 메뉴 층"에 있다 |
| `UBFIntroSkipWidget` | `UI/` | 인트로의 `Skip` 안내. 지금 장치의 일시 정지 키를 `DA_PauseMenu`의 표에서 찾아 그린다 |
| `UBFFightFlowSubsystem` | `Player/` | 전투 흐름 관리자. 게임과 PIE 월드의 월드 서브시스템이다. 위 "사망과 다시 서기"의 9번에 있다 |
| `UBFMusicComponent`, `BFMusicRules`, `UBFMusicSettings` | `Audio/` | 음악의 컴포넌트(전투는 `ABFGameMode`, 타이틀은 `ABFTitleHUD`가 갖는다), 순수 규칙, 데이터 에셋 형식(`DA_BattleMusic`, `DA_TitleMusic`). 위 "전투 음악"과 "타이틀 화면"에 있다 |
| `ABFMenuHUD` | `UI/` | 메뉴 층을 만들고 맵을 여는 HUD 기반 클래스. `ABFHUD`와 `ABFTitleHUD`가 상속한다. 위 "결과 화면과 메뉴 층"에 있다 |
| `ABFTitleHUD`, `UBFTitleScreenWidget`, `UBFTitleScreenViewModel`, `UBFTitleSettings` | `UI/` | 타이틀 HUD, 타이틀 화면과 그 ViewModel, 데이터 에셋 형식(`DA_TitleScreen`). 위 "타이틀 화면"에 있다 |
| `UBFMenuLayer`, `UBFMenuScreenWidget`, `BFMenuSelectionRules`, `UBFMenuSoundSettings`, `UBFTextButton`, `UBFResultMenuWidget`, `UBFResultMenuViewModel` | `UI/` | CommonUI 메뉴 층, 모든 메뉴의 기반 클래스(선택 하나와 메뉴 소리)와 그 순수 규칙, 메뉴 소리의 데이터 에셋 형식(`DA_MenuSounds`), 문구 하나짜리 버튼, 결과 메뉴와 그 ViewModel. 위 "결과 화면과 메뉴 층"에 있다 |
| `UBFResultBannerViewModel`, `BFResultBannerRules`, `UBFResultSettings` | `UI/` | 결과 띠의 ViewModel, 순수 규칙, 데이터 에셋 형식(`DA_ResultScreen`, 띠의 소리 포함). 위 "결과 화면과 메뉴 층"에 있다 |
| `UBFTuningSubsystem`, `FBFTuningSession`, `FBFTuningPanel`, `UBFCheatSubsystem` | `BossFightTuning` 모듈 | 조정 패널과 치트. 아래 "조정 패널"에 있다 |
| `UBFInputConfig` | `Input/` | 입력 액션과 입력 태그의 매핑을 담는 데이터 에셋 형식 |
| `BFInputBinding` | `Input/` | 매핑마다 Enhanced Input 액션의 누름과 뗌을 함수에 바인딩한다 |

### AttributeSet

AttributeSet은 셋으로 나뉜다.

| 세트 | 클래스 | 어트리뷰트 | 갖는 쪽 |
|---|---|---|---|
| 공용 전투 세트 | `UBFCombatAttributeSet` | HP, MaxHP, AttackPower, Poise, 속성별 피해 경감률과 가드 경감률(아래 "피해") | 플레이어와 보스 |
| 플레이어 세트 | `UBFPlayerAttributeSet` | Stamina, MaxStamina, FlaskCharges, MaxFlaskCharges | 플레이어 |
| 보스 세트 | `UBFBossAttributeSet` | Stance, MaxStance | 보스 |

- HP는 0과 MaxHP 사이에 머문다. Stamina와 Stance도 같은 방식으로 최대값 아래에 머문다. FlaskCharges는 0과 MaxFlaskCharges 사이에 머문다.
- 보스에는 Stamina가 없다.

### 초기화

캐릭터는 `BeginPlay`에서 시작 이펙트를 차례로 적용한다. 그다음 HP, Stamina, Flask 충전을 최대값으로 채운다. 시작 이펙트는 캐릭터 블루프린트의 값이다.

| 쪽 | 이펙트 | 하는 일 |
|---|---|---|
| 플레이어 | 초기화 이펙트(즉시) | 공용 전투 세트와 플레이어 세트의 최대값을 포함해 값을 직접 정한다. 변환 이펙트는 없다. MaxFlaskCharges(4)는 별도 이펙트 `GE_Player_InitFlask`가 `GE_Player_InitAttributes` 바로 뒤에 정한다. 여러 모디파이어를 가진 이펙트의 배열은 MCP로 다시 쓸 수 없어서 기존 이펙트에 더하지 않았다 |
| 보스 | 초기화 이펙트(즉시) | 공용 전투 세트와 보스 세트의 값을 직접 정한다. 변환 이펙트는 없다 |
| 플레이어 | 회복 이펙트(무기한, 주기) | Stamina를 주기마다 더한다. 대상에 `State.StaminaRegenDelay`가 있으면 멈춘다. 이 태그가 붙는 때는 아래 "Stamina 소모와 회복" 4번부터 6번에 있다 |

### Stamina 소모와 회복

1. 구르기와 백스텝은 어빌리티의 비용 이펙트(즉시)로 Stamina를 뺀다. 질주는 켜져 있는 동안 소모 이펙트(무기한, 주기)를 건다.
2. 약공격은 공격을 시작할 때마다 한 번 뺀다. 연계의 다음 타도 그 타를 시작할 때 뺀다. `UBFMeleeAttackAbility`가 `StaminaCostEffect`(`GE_Player_AttackCost`, 즉시)에 공격 정의의 `StaminaCost`를 `SetByCaller.StaminaCost`(음수)로 넣어 건다. 어빌리티의 비용 이펙트 칸은 비워 둔다. 발동 때 한 번만 내는 비용으로는 연계의 타마다 낼 수 없기 때문이다. 빗나가도 뺀다.
3. 발동 조건은 Stamina가 0보다 큰 것이다. 소모량보다 적어도 발동하고 Stamina는 0에서 멈춘다. 가드 소모가 0 아래로 내린 Stamina는 0보다 커질 때까지 아무 행동도 발동하지 못한다. 약공격의 검사는 `CheckCost`가 `StaminaCostEffect`의 어트리뷰트를 본다. 선입력 버퍼도 같은 검사를 쓴다. 그래서 Stamina가 0일 때 누른 공격 입력은 보관되지 않고 버려진다. 보관 중에 0이 되면 그 프레임에 버려진다.
4. `ABFPlayerCharacter`는 Stamina가 줄 때마다 지연 이펙트(지속 시간)를 새로 건다. 새 이펙트를 먼저 걸고 이전 것을 지운다. 그래서 지연 태그가 중간에 빠지지 않는다.
5. 동작이 진행되는 동안에는 회복하지 않는다. `ABFPlayerCharacter`는 `StaminaRegenHoldTags`(`State.Attack`, `State.Dodge`, `State.GuardHit`) 가운데 하나가 붙어 있는 동안 `State.StaminaRegenDelay`를 느슨한 태그로 붙여 둔다. 판단은 순수 함수 `BFStaminaRules::GetRegenHoldChange`가 한다. 태그 이벤트로 그 태그들의 붙고 빠짐을 받는다.
6. 마지막 동작 태그가 빠지면 지연 이펙트를 먼저 다시 걸고 느슨한 태그를 뗀다. 그래서 회복 지연은 동작이 끝나거나 캔슬된 때부터 센다. 공격에서 구르기로 넘어가면 태그가 이어지므로 구르기가 끝난 뒤부터 센다. 질주는 이 목록에 없다. 소모 이펙트가 주기마다 Stamina를 줄이므로 질주를 멈춘 뒤부터 센다.
7. `GE_Player_StaminaRegen`의 막힘 해제 정책은 `NeverReset`이다. 막힘(지연 태그, `State.Guard`)이 풀려도 바로 실행하지 않고 원래 주기대로 다음 실행을 기다린다. 이전 정책 `ExecuteAndResetPeriod`(풀릴 때 바로 실행하고 주기를 다시 셈)에서는 가드를 연타하면 내릴 때마다 한 번치가 더해져 그냥 둘 때보다 빨리 찼다. 지연이 끝날 때 바로 한 번 실행되던 것도 함께 없어졌다. `GE_Player_StaminaRegenGuard`는 풀린 때부터 주기를 다시 센다(`ResetPeriod`).
8. Stamina 소모 치트가 켜져 있으면 공격, 구르기, 백스텝, 질주가 Stamina를 쓰지 않는다. 비용 검사도 통과한다. 기본값은 꺼짐이다(`DA_Combat`의 `bWaiveStaminaCost` 거짓).
   - `UBFAbilitySystemComponent::IsStaminaCostWaived`가 켜짐을 정한다. 판단은 순수 함수 `BFStaminaRules::IsCostWaived`가 한다.
   - 콘솔 변수 `bf.Cheat.WaiveStaminaCost`가 -1이면 `DA_Combat`의 `bWaiveStaminaCost`를 따른다. 0은 소모하고 1은 소모하지 않는다. Shipping 빌드에는 이 변수가 없다.
   - 이 값을 보는 곳은 셋이다. `UBFGameplayAbility`의 `CheckCost`와 `ApplyCost`, `UBFMeleeAttackAbility`의 공격 비용, `UBFSprintAbility`의 소모 이펙트다.
   - 자동화 테스트는 `FBFScopedStaminaCostWaive(0)`로 치트를 끄고 돈다.
9. 가드 중에는 회복이 평소의 0.5배다. 회복 이펙트를 둘 둔다. `GE_Player_StaminaRegen`은 `State.Guard`가 있으면 멈추고, `GE_Player_StaminaRegenGuard`는 `State.Guard`가 있을 때만 돈다(주기 0.1초, 2.7). 둘 다 지연 태그가 있으면 멈춘다. 가드 피격 중에는 `StaminaRegenHoldTags`(`State.GuardHit`)가 회복을 막는다. Guard Break는 막지 않는다. 회복 지연은 Guard Break를 낸 적중의 소모로 그 순간부터 세고, 지연이 끝나면 Guard Break 중에도 회복한다. 그래서 1.5초의 회피 캔슬 타이밍과 끝난 뒤에 행동이 나간다(사용자, 2026-12-09). 막은 적중의 소모는 위 "플레이어가 맞을 때"에 있다.
10. 소모량, 주기, 지연 시간, 회복량은 이펙트 에셋과 공격 정의의 값이다. 회복을 막는 태그 목록은 플레이어 블루프린트의 값이다. 에셋과 값은 `SourceArt/Authoring/PlayerAbilities/build_player_stamina.py`가 만든다. `build_player_attacks.py` 다음에 돌린다.

### 입력 태그 경로

1. `ABFPlayerCharacter`가 `BFInputBinding`으로 `UBFInputConfig`의 매핑마다 Enhanced Input 액션을 바인딩한다.
2. 액션의 `Started`는 누름으로, `Completed`는 뗌으로 그 입력 태그를 ASC에 넘긴다.
3. ASC는 그 태그가 정확히 붙은 어빌리티 스펙을 찾는다. 태그는 어빌리티를 줄 때 스펙에 붙인다.
4. 누름은 꺼져 있는 어빌리티를 발동한다. 켜져 있는 어빌리티에는 누름을 전달한다. 뗌은 켜져 있는 어빌리티에 전달한다.
5. 4번 앞에서 선입력 버퍼가 실행 여부를 정한다. 아래 "선입력 버퍼"에 있다.

자동 플레이와 테스트는 1~2번 대신 ASC에 태그를 직접 넣는다. 그래서 같은 선입력 버퍼를 거친다.

### 선입력 버퍼

1. 어빌리티 클래스가 정책을 갖는다. 막는 상태 태그(`InputBufferBlockingTags`), 캔슬 타이밍 태그(`InputCancelWindowTag`), 입력 접수 구간 태그(`InputWindowTag`)다. 막는 태그가 없으면 버퍼를 거치지 않는다. 질주가 그렇다.
2. 누름이 오면 ASC가 묶인 어빌리티의 정책과 지금 붙은 태그로 판단한다(`BFInputBufferRules::DecideInput`). 비용을 낼 수 없으면 버린다. 막는 태그가 있고 캔슬 타이밍 태그가 없으면 보관한다. 그 밖에는 바로 실행한다.
3. 보관은 한 칸이다. 새 입력이 보관된 입력을 바꾼다. 보관 중에 같은 태그를 떼면 뗌도 함께 보관한다.
4. 보관할 때 입력 접수 구간 태그가 붙어 있으면 그때 막던 상태 태그를 입력에 적는다(`GetNoExpiryWhileTags`). 구르기와 백스텝의 접수 구간 태그는 `State.InputWindow.Dodge`이고 공격, 구르기, 백스텝, 피격 몽타주가 붙인다. 적은 상태가 이어지는 동안 그 입력은 유효 시간으로 만료하지 않는다. 구간이 닫힌 뒤에도 같다.
5. ASC의 보조 틱(`TG_PrePhysics`)이 매 프레임 보관된 입력을 다시 판단한다(`DecideStoredInput`). 이 틱은 캐릭터 이동과 메시 틱보다 먼저 돈다. 그래서 보관된 입력으로 시작한 몽타주도 그 프레임에 움직인다. 노티파이가 연 캔슬 타이밍은 다음 프레임에 본다. 막힘이 풀리거나 캔슬 타이밍이 열린 뒤 첫 버퍼 틱에 누름을 전달하고, 보관된 뗌이 있으면 이어서 전달한다.
6. 4번의 면제는 적은 상태가 끝나면 풀린다(`KeepNoExpiryWhileTags`). 그 프레임에 막는 것이 없으면 입력이 실행된다. 다른 상태가 막고 있으면 누른 시각부터 센 유효 시간을 다시 따른다.
7. 유효 시간은 월드의 실제 시간(`GetRealTimeSeconds`)으로 잰다. 히트스톱의 시간 배율에 영향받지 않는다. 값은 `DA_Combat`의 `InputBufferSeconds`다. 전투 설정이 없는 캐릭터는 0이라서 같은 프레임 안에서만 보관된다.
8. 보관, 실행, 만료, 버림, 면제가 풀린 것은 `LogBossFight`에 프레임 번호와 함께 남는다. 보관 줄의 `waits_for_cancel_window=1`은 4번의 면제를 받은 입력이다.

### 근접 공격

1. `ABFPlayerCharacter`가 `BeginPlay`에서 무기 정의의 어빌리티를 ASC에 준다(`GrantAbility`). 스펙에는 입력 태그와 소스 오브젝트(무기 정의)가 붙는다. 다시 주면 이전에 준 것을 지운다.
2. 약공격 누름이 `UBFMeleeAttackAbility`를 발동한다. 어빌리티는 무기 정의에서 그 입력의 첫 공격을 찾아 공격 정의의 몽타주를 시작 위치와 재생 속도로 재생한다.
3. 어빌리티가 켜져 있는 동안 온 누름은 선입력 버퍼를 거쳐 `State.CancelWindow.Attack`이 열린 다음 프레임에 어빌리티로 전달된다. 어빌리티는 `BFAttackRules::SelectNextAttack`으로 다음 공격을 고르고 같은 발동 안에서 몽타주를 바꾼다.
4. 몽타주에는 태그를 붙이는 구간 노티파이가 있다. 태그는 위 "플레이어의 공격 한 번" 4번에 있다. 회피 입력 접수 구간은 공격의 시작 위치부터 회피 캔슬 타이밍이 열릴 때까지다. 구간 값은 몽타주 에셋에 있고 `SourceArt/Authoring/PlayerAbilities/build_player_attacks.py`가 만든다.
5. 구간 태그는 몽타주 인스턴스마다 센다. ASC가 (인스턴스 ID, 태그) 쌍을 기록하고, 쌍이 처음 열릴 때만 태그 개수를 올린다. 앞 몽타주의 늦은 노티파이 끝은 새 몽타주의 구간을 지우지 못한다. 공격을 시작하면 재생 태스크(`UBFAbilityTask_PlayMontageWithWindows`)가 시작 위치를 품은 구간을 그 프레임에 연다. 다음 타로 넘어가면 앞 태스크가 앞 인스턴스의 구간을 닫는다. 다음 타는 애니메이션 갱신 앞의 버퍼에서 시작하고, 새 몽타주의 노티파이는 그 프레임의 애니메이션 갱신에서 온다. 시작 프레임에 바로 여는 것은 그 노티파이를 기다리지 않게 한다. 버퍼 틱을 옮긴 뒤 이것이 꼭 필요한지는 확인하지 않았다. `InputBuffer.AbilityPath.ChainStartWindow` 테스트가 시작 프레임에 구간이 열린 것을 확인한다.
6. `State.TurnWindow` 동안 캐릭터가 `BFAttackRules::SelectAttackFacingYaw`로 목표 방향을 고르고 `DA_Combat`의 `AttackTurnRateYaw`로 돈다. 그 밖의 공격 중에는 회전 방식이 꺼져 몸의 방향이 그대로다.
7. 어빌리티는 몽타주가 끝나면(블렌드 아웃 뒤) 끝난다. 구르기와 백스텝, 이동 캔슬은 어빌리티를 취소한다. 끝나면 태스크가 그 인스턴스의 구간을 닫는다.
8. 적중은 `Event.Hit` 게임플레이 이벤트로 공격자 어빌리티에 온다(`OnHitEvent`). 아래 "판정", "피해", "히트스톱"이 그 앞뒤다.

### 판정

1. 몽타주의 `HitWindow` 트랙은 `UBFAnimNotifyState_HitWindow`다. 구간이 시작되면 `State.HitWindow`를 붙이고 플레이어의 `UBFHitSweepComponent`에 몽타주와 구간의 시작·끝 위치를 넘긴다. 끝나면 태그를 떼고 구간을 닫는다. 공격 어빌리티는 다음 공격으로 넘어갈 때와 끝날 때 구간을 멈춘다(`StopHitWindow`).
2. 스윕 컴포넌트는 캐릭터 메시의 포즈 확정 콜백(`RegisterOnBoneTransformsFinalizedDelegate`)에서 매 프레임 무기와 메시의 변환, 몽타주 위치를 샘플한다. 노티파이가 불릴 때의 무기 위치는 지난 프레임의 포즈라서 쓰지 않는다.
3. 지난 샘플과 이번 샘플의 몽타주 위치 구간을 판정 구간으로 자른다(`BFHitDetectionRules::ClipToHitWindow`). 판정 구간보다 프레임 간격이 길어도 구간과 겹치면 한 번은 스윕한다.
4. 날 끝이 움직인 거리를 `DA_Combat`의 `SweepSubdivisionDistance`로 나눠 스윕 수를 정한다. 상한은 `MaxSweepSubdivisions`다(`CountSweepSubdivisions`).
5. 나눈 시각마다 무기 위치는 클립에서 구한다. 몽타주의 클립에서 무기 본 사슬의 컴포넌트 공간 변환을 샘플하고 메시 변환을 곱한다. 클립 포즈와 실제 무기 사이의 차(잔차)를 두 샘플에서 구해 보간해 곱한다. 그래서 나눈 지점이 실제 날의 호를 따른다. 두 프레임 위치의 직선 보간과 위치·회전 보간은 60fps 자료로 견줘 30fps와 15fps에서 정면 더미를 놓쳐 쓰지 않는다.
6. 스윕은 무기 정의의 스윕 형상(캡슐)으로 `HitDetection` 채널에 `SweepMultiByChannel`을 한다. 채널의 기본 반응은 Ignore다. 지형과 벽은 반응하지 않는다. 맞을 쪽이 그 채널에 반응을 켠다. 지금은 더미 캡슐, 플레이어 메시와 드래곤 메시의 피직스 바디가 Overlap으로 반응한다. 플레이어의 이동 캡슐은 반응하지 않는다.
7. 한 구간에서 이미 맞은 액터와 자기 자신은 뺀다(`SelectNewHits`). 새로 맞은 액터마다 `Event.Hit`를 공격자에게 보낸다. 이벤트의 대상은 맞은 액터이고 타깃 데이터에 `FHitResult`가 들어간다. 맞은 목록은 다음 구간이 시작될 때 빈다.
8. 마지막 구간의 스윕 목록(`LastHitWindowSweeps`: 시작점, 끝점, 회전, 반지름, 반높이, 몽타주 위치 구간, 프레임, 맞은 액터, 맞은 지점)을 남긴다. 다음 구간이 시작될 때 지운다. 판정 코드는 그리지 않는다. 개발자 오버레이가 이 목록을 읽어 그린다.
9. 구간 시작·끝·멈춤, 프레임별 스윕, 적중은 `LogBossFight`에 `BFHitSweep`으로 남는다.

### 본 도형 판정

보스의 공격은 무기 메시가 없다. 같은 `UBFHitSweepComponent`가 본 도형 모드로 돈다([ADR 0010](../developing/decisions/0010-frame-to-frame-socket-sweeps-with-bone-hitzones.md)).

1. 보스 공격 어빌리티가 발동할 때 공격 정의의 도형 목록(`FBFBoneSweepShape`: 본, 오프셋, 끝 본, 끝 오프셋, 반지름)과 나누는 값을 넘긴다(`SetBoneShapes`, `SetSubdivision`). 끝 본이 있으면 캡슐이고 없으면 구다. 스켈레톤에서 본을 못 찾은 도형은 경고를 남기고 뺀다.
2. 샘플은 무기 대신 도형마다 시작점과 끝점을 몸 메시의 포즈에서 구한다. 나눈 시각의 위치는 무기와 같이 클립 포즈에 잔차를 더해 구한다.
3. 나누는 수는 판정 구간의 처음과 끝 사이에 도형의 끝점이 움직인 직선 거리 가운데 가장 큰 값으로 정한다. 호를 따라 간 거리가 아니다. 나눈 걸음마다 도형마다 캡슐 스윕 하나를 만든다(`BFBoneSweepRules::MakeSweepSteps`).
4. 맞은 쪽 고르기, `Event.Hit`, 스윕 기록은 무기 모드와 같다. 맞은 목록은 구간마다 빈다. 구간이 열릴 때마다 구간 번호가 하나 오른다. 보스 공격 어빌리티의 피해 목록도 구간마다 빈다.
5. 드래곤 메시의 피직스 바디는 `HitDetection` 채널에 Overlap으로 반응한다. 플레이어의 검이 드래곤에 맞는 길이다.

### 충격파

보스 공격은 판정 구간 안에서 바닥을 한 번 더 넓게 칠 수 있다. 공격 정의의 `Shockwave`(`FBFShockwave`)가 여는 때, 길이, 반지름, 가드의 방향을 따지는지를 담는다. 고속 낙하만 쓴다.

1. 보스 공격 어빌리티가 `SetBoneShapes`로 본 도형과 함께 값을 넘긴다. 반지름이 0이면 충격파가 없다.
2. `UBFHitSweepComponent`가 구 하나로 검사한다. 여는 때를 품은 프레임에서는 때의 순서대로 본다. 여는 때까지의 몸, 충격파, 나머지 몸의 순서다. 그래서 충격파가 열린 뒤에 몸이 닿을 플레이어는 프레임 속도와 상관없이 충격파에 맞는다. 맞은 목록은 판정 구간의 것을 함께 쓴다. 그래서 몸과 충격파에 모두 닿아도 한 번만 맞는다.
3. 구의 중심은 몽타주가 여는 때를 지난 순간의 루트 자리다. 두 프레임 사이를 보간해서 구한다. 드래곤이 미끄러져도 중심은 움직이지 않는다.
4. 충격파의 `Event.Hit`은 Instigator 태그 `Hit.Shockwave`를 갖는다. 몸 판정의 `Event.Hit`에는 없다.
5. 보스 공격 어빌리티는 이 태그가 있고 `Shockwave.bGuardedFromAnySide`가 켜져 있으면 방향을 따지지 않는 적중으로 피해를 건다. 고속 낙하는 켜 둔다. 그래서 플레이어가 어느 쪽을 보고 막아도 충격파가 막힌다(사용자, 2026-12-24). 같은 공격의 몸 판정은 드래곤을 향해야 막힌다. 피격 반응의 방향은 늘 공격한 쪽의 위치로 정한다.

이펙트는 충격파의 반지름과 폭이 같아야 한다. 고속 낙하는 `build_dragon_dive_fx.py`가 `DIVE_WAVE_RADIUS`를 읽어 맞추고, `BossFight.Dragon.DiveSlam.DustIsAsWideAsTheHit`가 견준다.

### 바닥이 깨져 튀는 돌

드래곤이 바닥을 세게 치면 사막 판석이 깨져 튄다(Q-156). 시스템은 `build_dragon_debris_fx.py`가 만들고, 큐는 자리마다 있던 스크립트가 기존 먼지 옆에 하나를 더 낸다.

| 자리 | 큐 | 시스템 | 넘기는 값 |
|---|---|---|---|
| 앞발 내려찍기의 첫 타 | `GC_Dragon_ClawSlam` | `NS_Dragon_DebrisMedium` | 없음 |
| 고속 낙하의 착지 | `GC_Dragon_DiveSlam` | `NS_Dragon_DebrisLarge` | 앞으로 8.5m |
| 일어서 화염구 뒤의 착지 | `GC_Dragon_RearingFireballsLanding` | `NS_Dragon_DebrisMedium` | 크기 0.75배, 두 앞발의 자리에 반씩, 먼지 기둥 없음 |
| 앞발 내려찍기의 둘째 타 | `GC_Dragon_ClawSlamPress` | `NS_Dragon_DebrisSmall` | 없음 |
| 화염구의 폭발 | `GC_Dragon_FireballExplosion` | `NS_Dragon_DebrisBlast` | 없음 |
| 세게 딛는 발 | `GC_Dragon_FootfallHeavy` | `NS_Dragon_DebrisStep` | 없음 |

버스트 큐는 Niagara에 값을 넘기지 못한다. 그래서 `Blast`와 `Step`은 `Small`의 값을 바꾼 시스템이다. `Blast`는 1.4배 빠르다. `Step`은 조각이 절반이고 작으며, 절반만 남는다. 돌진 연속기가 3초에 13번 딛기 때문이다. 걷기와 돌기는 약한 디딤이라 돌이 없다.

1. 조각의 움직임은 태어날 때 푼다. 던진 포물선, 두 번 튀기, 납작한 면으로 눕기다. 매 프레임은 나이로 그 답을 읽는다. 그래서 프레임 속도와 상관없고 충돌을 계산하지 않는다. 바닥은 시스템이 놓인 높이다. 경사나 턱은 모른다. 화염구는 바닥에서 1m 위나 플레이어의 몸에서 터진다. 그래서 `Blast`만 아레나 바닥의 높이(Z 0)로 내려가 솟고, 2.5m보다 높은 폭발에서는 나지 않는다.
2. 조각은 판정도 충돌도 없다. 플레이어와 드래곤을 밀지 않는다.
3. 판석과 덩이는 9~15초 남는다. `Small`과 `Blast`는 6~9초, `Step`은 3~4.5초다. 작은 조각이 먼저, 큰 조각이 나중에 제자리에서 흐려지며 사라진다(사용자, 2026-12-30). 재질 `M_Dragon_Debris`는 마스크 재질이고 점묘(`DitherTemporalAA`)로 흐려진다. 그림자는 흐려지는 앞 절반에 먼저 사라진다.
4. 카메라에 가까운 조각은 같은 점묘로 비운다. 놓인 조각은 1.5m 안에서, 나는 조각은 4m 안에서 보이지 않는다. 나는 조각의 거리가 더 긴 까닭은 카메라와 플레이어 사이에 뜬 돌이 구르기를 가리기 때문이다.
5. 큐가 `Root`에 붙어도 조각은 태어난 자리에 남는다. 경계는 고정하지 않는다. 고정 경계는 미끄러지는 드래곤을 따라가 남은 돌을 화면에서 잘라 낸다.
6. `User.Dust`가 1이면 낮은 먼지 기둥이 함께 솟는다. `Medium`과 `Large`의 기본값은 1이다. 나머지에는 기둥이 없다.
7. 다시 도전해도 레벨을 다시 열지 않으므로 앞 싸움의 돌이 길어야 15초 남는다.
8. 돌은 소리도 낸다(Q-158). 여섯 큐가 충격음 옆에 돌의 소리를 하나 더 낸다. 화염구의 폭발은 바닥이 갈라지는 소리와 돌이 떨어지는 소리 둘을 더 낸다. 소리는 `build_dragon_debris_sounds.py`가 만든다.
   - 떨어지는 소리는 판석과 덩이의 10%가 바닥에 닿는 때에 시작한다. 큐의 소리에는 늦춤이 없어서 MetaSound가 그만큼 기다린다. 그 시간은 스크립트가 데브리의 속도, 각도, 크기에서 계산한다. 데브리의 이 값을 바꾸면 스크립트를 다시 돌린다.
   - 소리는 충격의 자리에서 난다. 드래곤을 따라가지 않는다.
   - 내려찍기의 둘째 타와 착지는 첫 타 MetaSound의 프리셋이다. 셋이 같은 노드로 변형을 고르므로 잇달아 같은 변형을 내지 않는다.
   - 기다리는 동안에도 동시 재생 수에 든다. 발의 돌은 여덟, 나머지는 합쳐서 여덟까지다(`SCON_Dragon_DebrisStep`, `SCON_Dragon_DebrisImpact`).

### 전투 포효의 음파

`AM_Dragon_Roar`가 0.96초에 `GameplayCue.Dragon.Roar`를 실행한다. 판정이 열리는 때와 같다. `GC_Dragon_Roar`(버스트 큐)가 셋을 켠다(Q-038).

| 무엇 | 에셋 | 자리 |
|---|---|---|
| 수증기 껍질, 굴절 파면, 화면 울림 | `NS_Dragon_RoarBlast` | `BreathMuzzle` 소켓에 붙인다. 입자는 터진 자리에 남는다 |
| 바닥 먼지 | `NS_Dragon_RoarBlastDust` | `Root` |
| 카메라 흔들림 | `CS_Dragon_Roar` | 드래곤에게서 15m까지 최대, 35m에서 0 |

1. 큐에 붙이는 설정이 있어야 소켓의 자리에서 터진다. 자리를 갖고 오는 큐는 붙이지 않으면 소켓을 무시한다.
2. 화면 울림은 카메라 설정이 아니라 `NS_Dragon_RoarBlast`의 입자다. 화면 전체를 덮는 판을 `M_Dragon_RoarBlastScreen`이 그린다. 그래서 이펙트가 끝나면 함께 사라지고 카메라에 남는 것이 없다.
3. 소리는 이 큐에 없다. 목소리 큐 `GameplayCue.Dragon.Voice.Roar.Battle`이 낸다.
4. 이펙트, 큐, 흔들림은 `build_dragon_roar_blast_fx.py`가 만든다. 인트로의 포효는 다른 큐와 시스템을 쓴다(`build_dragon_roar_fx.py`). 굴절 재질 `M_Dragon_RoarWave`, 구, 먼지 텍스처는 함께 쓴다. 인트로 쪽을 고치면 전투 포효도 다시 본다.

### 큰 충격의 카메라 흔들림

네 큐가 흔들림 에셋 하나 `CS_Dragon_Impact`를 함께 쓴다(Q-054). 거리는 큐가 난 자리에서 플레이어까지다. 첫 거리 안에서 가장 세고 둘째 거리에서 0이 된다.

| 큐 | 언제 | 몫 | 거리 |
|---|---|---|---|
| `GC_Dragon_ClawSlam` | 내려찍기의 첫 타 | 1 | 앞발에서 10m, 30m |
| `GC_Dragon_ClawSlamPress` | 내려찍기의 둘째 타 | 0.6 | 앞발에서 10m, 30m |
| `GC_Dragon_RearingFireballsLanding` | 일어서 화염구 뒤의 착지 | 1 | 드래곤의 `Root`에서 15m, 35m |
| `GC_Dragon_FireballExplosion` | 화염구의 폭발 | 1 | 폭발에서 4m, 15m |

1. 세기는 `build_dragon_impact_shake.py`의 `STRENGTH` 하나로 바꾼다. 고속 낙하의 흔들림(`CS_Dragon_DiveSlam`)에 대한 비율이고 1보다 작아야 한다. 에셋에서는 회전 진폭 배율(`RotationAmplitudeMultiplier`)이다.
2. 카메라는 돌기만 하고 움직이지 않는다. 길이는 0.45초다.
3. 인스턴스가 하나뿐이다(`bSingleInstance`). 흔들리는 동안 다른 충격이 오면 더해지지 않고 처음부터 다시 흔들린다. 그래서 겹쳐도 한 번의 상한을 넘지 않는다.
4. 노이즈의 시작점이 무작위라 같은 세기에서도 각도가 매번 다르다.
5. 흔들림은 컨트롤 회전을 바꾸지 않는다. 록온의 yaw는 지점의 화면 자리로 정하므로, `UBFCameraRequestComponent::CancelShake`가 모든 카메라 흔들림을 뺀 자리를 준다. `BossFight.Smoke.OneRun`이 확인한다.
6. 재도전하면 `UBFCameraRequestComponent::CutToPawn`이 남은 흔들림을 모두 끊는다. `BossFight.Flow.RetryRespawnsAtPlayerStart`가 확인한다.
7. 지금의 길은 큐의 `BurstCameraShake`이고 흔들림을 누적하지 않는다. `game-rules.md`의 "카메라 셰이크"에 적힌 트라우마 방식과 다르다.

### 드래곤의 할퀴기 궤적

할퀴는 발톱이 지나간 길을 `UBFBossClawTrailComponent`가 띠로 그린다. 판정에는 관여하지 않는다. 값은 `UBFBossClawTrailSettings`(`DA_Dragon_ClawTrail`)가 담는다.

1. 보스 공격 어빌리티가 발동할 때 공격 정의를 넘기고 끝날 때 멈춘다. 설정의 `Attacks`에 적은 공격만 그린다. 할퀴기, 돌진, 좌우 내려찍기를 적었다. 고속 낙하는 적지 않았다.
2. 컴포넌트는 몽타주의 판정 구간과 구간마다의 도형에서 할퀴는 발을 고른다. 발의 본이 없는 구간(물기)에는 그리지 않는다.
3. 메시의 포즈가 확정될 때마다 발톱 끝을 기록한다. 판정 구간과 그 앞의 `LeadSeconds` 안에서, 가장 느린 발톱이 `MinSpeed`보다 빠른 동안만 띠를 늘린다.
4. 띠는 월드에 남고 `Lifetime` 안에 사라진다. 시간은 보스의 시간을 따르므로 히트스톱에서는 멈춘다. 히트스톱 동안에는 띠를 새로 시작하지도 끝내지도 않는다. 메시의 흔들림이 느려진 시간으로 나뉘어 속도가 부풀기 때문이다. 띠의 맨 앞만 흔들리는 발톱을 따라간다. 재도전은 바로 지운다.
5. 띠는 발톱마다 하나다. 발톱 끝에서 엄지발톱 쪽으로 `ClawSheetWidth`만큼 뻗는다.
6. 띠를 만드는 코드(`FBFTrailRibbon`, `BFSwordTrailRules::BuildPoints`)는 검의 궤적과 함께 쓴다. 엔진의 `UProceduralMeshComponent`는 PSO를 미리 만들지 않으므로 두 컴포넌트가 `CollectPSOPrecacheData`로 직접 청한다. 없으면 띠가 처음 그려질 때 게임이 멈춘다.
7. 머티리얼(`M_Dragon_ClawTrail`)은 발톱이 카메라 쪽으로 곧게 온 부분을 옅게 한다. 그 부분은 화면에서 짧아져 띠가 꺾여 보인다.

### 드래곤의 바람

드래곤의 움직임이 바람을 낸다. 바닥의 모래, 마른 풀, 브레스의 불씨가 같은 바람을 읽어 같은 때에 같은 쪽으로 밀린다. 바람은 보이기만 한다. 액터를 밀지 않고 판정에 관여하지 않는다.

#### 바람의 값

- 돌풍 하나는 시작한 자리, 보스가 보던 쪽, 공기의 속도, 도달 거리, 나이를 갖는다. `UBFBossWindComponent`가 최근의 돌풍을 최대 네 개 든다.
- 시작한 자리는 바람을 낸 곳의 바로 아래 바닥이다. 바닥의 높이는 메시 원점의 높이다. 자리는 월드에 남고 드래곤을 따라가지 않는다.
- 드래곤이 높이 있을수록 공기의 속도가 줄어든다. 날갯짓은 노티파이의 `HeightBone`(골반)으로 높이를 잰다. 서서 치는 날개도 16~20m까지 올라가기 때문이다. `Height.WholeBelow`(6m)까지 온전하고 `Height.NoneAbove`(22m)부터는 돌풍을 만들지 않는다. 자리와 높이의 몫은 `BFBossWindRules::MakeGust`가 정한다.
- 돌풍의 앞은 `FrontSpeed`로 퍼진다. 그래서 먼 곳은 늦게 밀린다. 도달 거리에 가까울수록 약하게 밀린다. 한 자리의 바람은 `RiseSeconds` 동안 세지고 `FallSeconds` 동안 잦아든다.
- `ForwardShare`가 0이면 바람은 시작한 자리에서 사방으로 분다. 1이면 보스가 보던 쪽으로만 분다.
- 값은 `DA_Dragon_Wind`(`UBFBossWindSettings`)에 있다. `Strength` 하나가 바람과 평소에 흐르는 모래의 세기를 함께 바꾼다. 0이면 둘 다 없다.
- 나이는 보스의 시간을 따른다. 히트스톱에서는 바람도 느려진다. 재도전은 돌풍을 바로 지운다.

#### 바람을 내는 때

몽타주의 `Wind` 트랙에 있는 `UBFAnimNotify_BossWind`가 낸다. 종류는 날갯짓, 착지, 포효, 급강하다. 바람은 노티파이의 `Bones`에 적은 본들의 가운데에서 난다.

| 종류 | 바람이 나는 곳 |
|---|---|
| 날갯짓 | 두 날개의 가운데(`Wing_03_l`, `Wing_03_r`) |
| 착지 | 메시 원점 |
| 포효 | `Head` |
| 급강하 | `Jaw`. 바닥을 치는 것은 입이다. 그때 메시 원점은 입보다 약 13m 뒤에 있고, 그 뒤로 드래곤이 20m쯤 미끄러진다 |

날갯짓의 때는 `build_dragon_wind.py`가 두 날개 끝이 몸에 대해 가장 빨리 내려가는 순간을 재어 정한다. 클립을 바꾸면 이 스크립트의 `blows()`를 다시 돌린다.

#### 바람을 읽는 법

컴포넌트가 틱마다 돌풍을 `MPC_DragonWind`에 쓴다. 새로 읽는 것은 아래 표에서 자기 쪽을 고른다.

| 읽는 곳 | 읽는 법 |
|---|---|
| 머티리얼 | `MPC_DragonWind`의 파라미터를 Custom 노드에 잇고 `wind_field.py`의 `wind('<월드 위치>')`가 돌려주는 HLSL을 쓴다. 결과는 cm/s 단위의 `float2`(월드 X, Y)다. `build_arena_assets.py`의 `Graph.wind()`와 `tuft_material()`이 견본이다 |
| 나이아가라 | `NPC_DragonWind`(이름공간 `DragonWind`)가 같은 컬렉션을 비춘다. HLSL 표현식에 `wind('Particles.Position', 'NPC.DragonWind.')`을 쓴다. `build_dragon_wind.py`의 `embers()`가 견본이다 |
| C++ | `BFBossWindRules::GetWind(Wind->GetGusts(), Wind->Settings->Wave, <위치>)`. `Strength`가 들어 있지 않으므로 곱해서 쓴다 |

- 식은 `BFBossWindRules.cpp`와 `wind_field.py`에 있다. 하나를 바꾸면 다른 하나도 바꾼다.
- CPU 나이아가라에는 `smoothstep`이 없다. 그래서 `wind_field.py`는 그 식을 풀어 쓴다.

#### 바람에 밀리는 것

| 대상 | 하는 일 | 만드는 스크립트 |
|---|---|---|
| 모래 | `floor.hlsl`이 바닥의 색으로 줄무늬를 그린다. 평소에는 한쪽으로 옅게 흐른다. 바닥의 색이므로 기사, 예고, 바닥 불을 가리지 않는다. 줄무늬의 앞은 자리마다 최대 0.07초 늦고, 줄무늬는 자리마다 다른 거리에서 시작한다. 고른 원이 보이면 충격파로 읽힌다. 모래의 짙기는 바람이 잦아드는 만큼 바로 옅어진다 | `Arena/build_arena_assets.py` |
| 마른 풀 | `M_Arena_Tuft`가 바람 쪽으로 눕고 떤다. 그림자는 움직이지 않는다. 움직이면 엔진이 캐시한 그림자를 매 프레임 다시 그린다 | `Arena/build_arena_assets.py`, `Arena/build_arena_scene.py` |
| 불씨 | 브레스 네 가지(`NS_Dragon_{Line,Sweep,BackJump,Rush}Flame`)의 `Ember`와 `Ground_Ember`가 바람만큼 속도를 얻는다. 화염구의 불꽃은 1초 안에 사라져 밀지 않는다 | `Dragon/build_dragon_wind.py` |

기사의 망토는 이 바람을 받지 않는다. 엔진의 바람(`WindDirectionalSource`)을 같은 속도로 주어도 천이 눈에 띄게 움직이지 않았다(2026-12-29).

테스트 `BossFight.Dragon.Wind.*`가 퍼지고 잦아드는 계산, 시작한 자리와 높이의 몫, 날갯짓의 빠르기(20m 자리에서 0.4초 안에 가장 짙고 모두 1.1초 안에 끝난다), 히트스톱의 시간, 재도전 뒤의 값을 확인한다.

### 드래곤의 바닥 자국

불의 그을음, 내려찍은 자리의 금, 미끄러진 앞발의 발톱 자국이 판이 끝날 때까지 바닥에 남는다. 보이기만 하고 판정에 관여하지 않는다. 드래곤이 죽어도 남고, 재도전하면 모두 사라진다.

| 자국 | 자리를 주는 것 | 놓이는 때 |
|---|---|---|
| 금 | 큐 `ClawSlam`의 자리, `DiveSlam`의 `Jaw`, `RearingFireballsLanding`의 두 앞발 | 큐가 날 때 |
| 폭발의 그을음 | 큐 `FireballExplosion`의 자리. 바닥에서 4m보다 높으면 남기지 않는다 | 큐가 날 때 |
| 불길의 그을음 | 큐 `Breath`, `FlameSweep`, `BackJumpBreath`, `RushCombo`가 낸 불 이펙트의 자리와 방향 | 불이 바닥에 닿는 동안. 한 불길의 자국은 `Spacing`보다 가까이 놓이지 않는다 |
| 발톱 | 큐 `Footfall.Heavy`에 디딘 앞발이 그 뒤에 미끄러진 길 | 앞발이 멈추거나 들릴 때. 짧게 미끄러지면 남기지 않는다 |

- `UBFFloorMarkSubsystem`이 자국의 개수와 순서를 혼자 갖는다. 자국은 월드에 놓인 데칼이다.
- `MaxMarks`(40개)를 넘으면 가장 오래된 자국이 `FadeOutSeconds`에 걸쳐 사라진다. `UBFFightFlowSubsystem`의 `OnRetryStarted`에 모두 지운다.
- 값은 `DA_Dragon_FloorMarks`(`UBFFloorMarkSettings`)에 있다. 자국을 남기는 큐의 `FloorMarks`가 이 에셋을 가리킨다. 한 번 나는 큐의 부모는 `UBFGameplayCueNotify_FloorMark`이고, 이어지는 큐는 `ABFGameplayCueNotify_Looping`이다.
- 색은 검정이 아니라 어두운 갈색이다. 겹친 자국은 그 색에서 멈춘다. 플레이어와 드래곤의 메시는 데칼을 받지 않는다.
- 에셋은 `SourceArt/Authoring/Dragon/build_dragon_floor_marks.py`가 만든다. 그림은 `SourceArt/Authoring/FloorMarks/make_floor_marks.py`가 계산한다.
- 불에서 나온 그을음 `M_Dragon_FlameSoot`는 이것과 따로 있다. 불길이 지나간 모양대로 잠깐 짙게 남았다가 사라진다.

테스트 `BossFight.Dragon.FloorMarks.*`와 `BossFight.Boss.FloorMarkRules`가 한도와 순서, 재도전, 드래곤이 사라진 뒤, 공격마다 남는 자국을 확인한다.

### 불을 뿜는 동안의 해상도

화면을 덮는 불은 GPU 시간을 많이 쓴다. 그래서 불이 화면에 있는 동안에만 반투명을 절반 해상도로 그린다(`r.SeparateTranslucencyScreenPercentage` 50). 늘 낮추면 카메라 가까이에서 사라지는 드래곤의 그물무늬가 굵어진다(Q-174).

- `UBFFireResolutionSubsystem`이 켜져 있는 불을 센다. 불 하나는 큐가 켜질 때 시작하고, 큐가 꺼진 뒤 그 큐의 마지막 불꽃과 연기가 사라질 때 끝난다. 바닥의 그을음은 세지 않는다. 데칼은 이 해상도로 그리지 않고 5~7초 더 남기 때문이다. 불이 하나도 없으면 원래 값으로 돌아온다. 그래서 이어지는 불의 먼저 끝난 쪽이 값을 되돌리지 않는다.
- `ABFGameplayCueNotify_Looping`이 켜지고 꺼질 때 알린다. 값은 불이 처음 그려지는 프레임보다 먼저 바뀐다.
- 어느 큐의 불인지는 `Config/DefaultGame.ini`의 `[/Script/BossFight.BFFireResolutionSubsystem]`에 큐 태그로 적는다. 백점프 브레스, 직선 브레스, 화염 휩쓸기다. 돌진 연속 공격의 짧은 불은 넣지 않는다. 화면을 덮는 브레스를 더하면 이 목록에도 넣는다.
- 값은 코드의 우선순위(`ECVF_SetByCode`)로 넣고 `Unset`으로 뺀다. 원래 값과 그 우선순위가 그대로 돌아온다.
- 서브시스템은 월드에 속한다. 타이틀로 나가거나 PIE를 끝내면 월드와 함께 사라지면서 값을 되돌린다.
- 50은 조정하는 값이 아니다. 엔진은 50에서만 깊이를 보고 확대해 불 앞에 선 것의 윤곽을 지킨다.

테스트 `BossFight.Dragon.FireResolution.*`가 드래곤의 모든 공격, 끊긴 브레스, 남은 불꽃과 겹친 불을 확인한다. 타이틀로 나갈 때와 PIE를 끝낼 때는 `BossFight.Smoke.OneRun`이 확인한다.

### 드래곤의 몸 충돌

드래곤의 피직스 바디(`PHYS_Dragon`)가 검에 맞는 면이면서 플레이어를 막는 면이다([ADR 0025](../developing/decisions/0025-dragon-bodies-push-the-player-around-their-motion-and-the-tail-passes-through.md)). 이동용 캡슐은 따로 두지 않는다.

컴포넌트마다 반응이 다르다. 반응은 `ABFBossCharacter`의 생성자가 정한다.

| 컴포넌트 | Pawn | `HitDetection` | Camera | 정한 때 |
|---|---|---|---|---|
| 루트 캡슐(`CollisionCylinder`) | Ignore | Ignore | Ignore | Pawn은 몸 충돌을 만들 때, Camera는 근접 카메라를 만들 때 정했다. `HitDetection`은 채널의 기본값이다. `BossBounds`에는 Block으로 반응한다(위 "전투 경계") |
| 메시(`CharacterMesh0`)의 피직스 바디 | Block | Overlap | Ignore | Pawn은 몸 충돌을, `HitDetection`은 드래곤을, Camera는 근접 카메라를 만들 때 정했다 |

1. 바디는 큰 마디와 발가락에 캡슐 하나씩 둔다. 모두 49개다. 바디의 면은 메시 면에서 27cm 넘게 나가지 않는다. 스크립트는 메시 정점까지 잰 거리의 문턱 25cm(`MaxShapeDeviation`)로 캡슐을 계산한다. 키보다 높은 바디 밑은 지나간다.
2. 바디는 세 파일이 만든다. `SourceArt/Authoring/Dragon/build_dragon_bodies.py`가 정점을 내보내고 바디를 넣는다. `fit_dragon_bodies.py`가 캡슐을 계산한다. `dragon_bodies.json`이 그 결과다. 테스트 `BossFight.Dragon.BodyPushOut.Shapes`가 에셋과 이 파일을 견준다.
3. 플레이어의 이동 스윕은 선 바디에 막힌다. 애니메이션으로 움직이는 바디는 스윕하지 않는다. 그래서 `UBFBossBodyPushOutComponent`가 매 프레임 플레이어를 몸 밖으로 옮긴다.
4. 순서는 드래곤 포즈, 밀어내기, 플레이어 이동이다. 컴포넌트가 틱 선행 조건으로 이 순서를 지킨다.
5. 미는 방향은 `PushDirection`이 정한다. 드래곤의 값은 `AroundMotion`이다. `MinMotionSpeed`(300cm/s)보다 빠른 바디는 플레이어를 진행 방향의 옆이나 뒤로 민다(`ResolvePushAroundMotion`). 느린 바디는 바디 축의 가장 가까운 점에서 플레이어 쪽 수평으로 민다(`BFBossBodyPushOutRules::ResolvePush`). `AwayFromBody`는 빠른 바디도 느린 바디와 같은 방향으로 민다. 한 접촉 안에서는 느린 바디도 처음 민 방향을 되돌리지 않는다(`KeepPushFromTurningBack`, ADR 0038). 기준이 되는 가장 빠른 바디가 프레임마다 바뀌고 바디의 속도가 `MinMotionSpeed`를 오르내려 플레이어가 앞뒤로 떨리기 때문이다. 이어서 미는 방향에서 가장 빠른 바디의 진행 방향 성분은 뺀다. 남는 것이 없으면 가까운 옆으로 민다. 지키던 방향으로 `MaxDetour`보다 멀리 가야 하면 원래 방향으로 민다. 접촉이 끝나고 `ContactMemory`가 지나면 지키던 방향을 버린다. 한 프레임의 이동은 `MaxPushSpeed`로 자른다. 벽에 닿으면 벽을 따라 옮긴다. 발밑에 바닥이 있는지는 보지 않는다.
   - 플레이어의 메시는 캡슐과 함께 움직인다. 메시가 늦게 따라가는 메시 보간 코드는 지웠다(사용자, 2026-12-14).
6. 겹침이 남은 동안 플레이어의 이동은 드래곤을 무시한다. 엔진의 겹침 풀기가 플레이어를 바디 위로 띄우기 때문이다.
   움찔은 플레이어를 밀지 않는다. 밀어내기는 움찔하기 전의 바디로 계산한다(`GetBlockingBodies`). 움찔한 바디가 플레이어와 겹치는 동안에도 플레이어의 이동은 드래곤을 무시한다.
   몽타주의 노티파이 `UBFAnimNotifyState_BossNoPush`는 구간 동안 고른 본과 그 아래 본들의 바디가 밀지 않게 한다([ADR 0039](../developing/decisions/0039-montage-windows-choose-which-boss-parts-do-not-push.md)). 겹친 채 구간이 닫히면 떨어지거나 그 뒤에 보스의 판정 구간이 새로 열릴 때까지 밀지 않는다. 그 바디가 플레이어를 덮은 동안에는 컴포넌트가 안쪽으로 걸은 만큼을 되돌려 막는다(`TakeBackWalkInto`). 구간의 시각과 부위는 `SourceArt/Authoring/Dragon/build_dragon_no_push.py`에 있고, 몽타주를 다시 만들면 이 스크립트도 다시 돌린다.
   밀 때마다 로그 `BFBossBodyPush`에 민 부위, 옮긴 거리, 공격, 몽타주의 위치를 남긴다. 밀지 않는 부위가 덮은 동안에는 `BFBossBodyPush held`에 부위와 깊이를 남긴다. Shipping에는 없다.
7. `PassThroughBones`에 적은 본의 바디는 막지도 밀지도 않는다. 검에는 맞는다. 드래곤은 꼬리 본 여덟 개(`Tail_01`~`Tail_08`)를 적는다.
8. 메시의 컬링 바운드는 바디에서 나온다. 날개 끝에는 바디가 없다. 그래서 `BP_Dragon` 메시의 바운드 배율을 1.75로 둔다.

### 드래곤의 피격 반응

검에 맞은 부위가 맞은 방향으로 밀렸다가 돌아온다. 물리를 쓰지 않고 포즈를 계산한다([ADR 0034](../developing/decisions/0034-dragon-hit-reaction-as-a-computed-pose-over-the-playing-animation.md)). 히트스톱과 메시 흔들림은 그대로 두고 그 위에 더한다.

1. HP가 줄고 0보다 크게 남으면 `ABFBossCharacter::HandleDamaged`가 맞은 본, 공격 무게, 공격자 위치, 맞은 점을 `UBFBossAnimInstance::AddHitReaction`에 넘긴다. `Dormant`와 `Awaken` 상태에서는 넘기지 않는다.
2. `FBFBossHitReaction`이 맞은 본에서 부모로 올라가며 `DA_Dragon_HitReaction`의 부위(`Chains`)를 찾는다. 부위는 머리, 배, 꼬리, 앞다리 둘, 뒷다리 둘, 날개 둘이다. 적중마다 용수철을 하나 둔다. 용수철의 식은 `BFBossHitReactionRules`에 있다.
3. 한 부위에 겹친 밀림의 합은 `MediumDistance`의 `MaxStackedHits`(1.3)배에서 자른다.
4. `ABP_Dragon`의 끝에 애님 노드가 둘 있다. 바라보기 릭 뒤다. `BF Boss Flinch`는 부위의 본을 돌리고 `Pelvis`를 옮긴다. `BF Boss Hold Feet`는 손과 발을 원래 자리로 되돌린다. 무릎은 움찔이 민 쪽으로 가지만 늘 클립에서 굽던 쪽으로 굽는다(`KneeAim`). 굽는 쪽은 기준 포즈의 다리에서 읽어 허벅지와 함께 돌린다. 다리가 거의 펴진 자세에서 무릎이 반대쪽으로 뒤집히지 않는다. 이 규칙은 클립의 관절이 거꾸로 꺾이지 않는다고 본다. 거꾸로 꺾인 클립이 들어오면 `KneesDoNotSnap` 테스트가 실패한다. 발이 제자리에 있는 채 몸이 밀리면 다리가 접히거나 펴진다. 그 각도가 커지기 전에 몸을 덜 옮긴다(`ReachCorrection`). 다리 하나로 재면 접히는 각은 0.21rad, 펴지는 각은 클립에서 굽은 각의 0.30배까지다. 이 값은 상수 `MaxFold`, `MaxOpenShare`보다 작다. 반복마다 한도를 다시 걸기 때문이고, 횟수(`ReachPasses`)를 바꾸면 한도도 바뀐다. 다리가 펴질수록 같은 이동에 무릎이 더 많이 돌기 때문에 거리가 아니라 각도로 정한다. 한도에는 서서히 닿는다. 클립이 다리를 펴는 동안에도 몸이 한 프레임에 튀지 않는다. 움찔하지 않는 동안 두 노드는 포즈를 그대로 넘긴다.
5. 공격 어빌리티가 켜질 때 `PrepareHitReaction`이 몽타주에서 판정 구간과 날아가는 판정의 방출 시각을 읽는다. 그 판정을 움직이는 부위는 `AttackFadeSeconds`(0.1초)에 걸쳐 줄어 구간이 열리기 한 프레임 전에 0이 되고 구간 안에서 0이다. 첫 스윕이 직전 프레임의 자세에서 시작하기 때문이다. 구간이 끝나면 같은 시간에 걸쳐 되살아난다. 몽타주가 섹션을 건너뛰면 건너뛴 구간은 세지 않는다(`StretchStart`). 건너뛴 프레임에 앞 섹션의 끝에서 재생한 판정은 센다(`StretchBeforeJump`). 판정이 `Pelvis` 아래에 있으면 몸 전체의 이동과 배의 움찔도 0이 된다.
6. 머리 바라보기, 록온 지점, 밀어내기는 움찔하기 전의 자리를 읽는다(`UBFBossAnimInstance::GetFlinchRemoval`).
7. 사망하면 남은 움찔을 0.1초에 걸쳐 없애고 새 적중을 받지 않는다(`LetGoOfHitReaction`). 재도전하면 `ResetForRetry`가 바로 지운다.
8. 세기는 `StrengthScale`(1.3) 하나로 정한다. 본 하나가 도는 각도는 부위의 `MaxAnglePerBone`을 넘지 않는다. 가장 크게 밀릴 때 넘는 부위는 모든 각도를 같은 비율로 줄인다(`PushRotation`). 한도에서 자르면 조금만 밀려도 한도에 닿아, 밀림의 방향이 바뀌는 한 프레임에 본이 끝에서 끝으로 돈다. 세기를 더 올리면 배, 꼬리, 날개가 먼저 이 한도에 걸려 덜 밀린다.

한 프레임에 가장 크게 움직이는 부위는 꼬리다. 공격 중에 3타로 맞은 부위는 꼬리가 56cm, 다리가 40cm까지 움직인다. `AttacksHitWhereTheClipHits` 테스트의 상한은 다리 45cm, 그 밖의 부위 60cm다.

어느 부위를 맞든 무릎이 한 프레임에 움직이는 거리는 클립보다 28cm까지만 크다. 가장 큰 것은 배를 맞은 `RearingFireballs`의 오른쪽 앞다리다. `KneesDoNotSnap` 테스트의 상한은 30cm다. 이 테스트는 발끝이 클립의 자리에서 1cm 넘게 벗어나지 않는지도 본다. 두 테스트와 `SweepsFollowTheClip`은 `Dragon/Data`에 있는 공격 정의를 모두 읽어서 돈다. 새 공격은 따로 적지 않아도 든다.

에셋은 `SourceArt/Authoring/Dragon/build_dragon_hit_reaction.py`가 만든다. 바라보기와 눈꺼풀 스크립트(`build_dragon_lookat.py`, `build_dragon_eyelids.py`)는 바라보기 릭 뒤의 노드를 그대로 둔다. `build_dragon_base.py`는 애님 그래프를 비우고 처음부터 만든다. 그 뒤에는 바라보기, 눈꺼풀, 피격 반응 스크립트를 차례로 다시 돌린다. Data Validation은 스켈레톤에 없는 본을 적은 `DA_Dragon_HitReaction`을 실패로 처리한다.

### 공격 뒤의 선 자세

공격, 걷기, 돌기가 끝나고 선 자세로 돌아올 때 선 클립(`AS_Dragon_BattleReady`)은 늘 0초부터 다시 시작한다.

1. 공격 클립은 선 클립의 첫 자세에서 끝난다. 슬롯은 몽타주가 몸을 다 덮는 동안 바탕의 선 클립을 멈춰 둔다. 멈춘 때에서 이어 가면 블렌드 0.25초 동안 온몸이 다른 자세로 미끄러진다.
2. `ABP_Dragon`의 선 클립 노드는 `On Become Relevant`에 `UBFBossAnimInstance::OnStandBecomeRelevant`를 단다. 이 함수가 재생 시각을 0으로 되돌린다. 노드는 `build_dragon_base.py`가 만든다.
3. 공격이 끝나는 때는 그대로다. 어빌리티는 몽타주의 블렌드 아웃이 끝날 때 끝난다. 블렌드 아웃을 늘리면 다음 공격도 그만큼 늦어진다.

### 평소의 바라보기

드래곤이 서 있거나, 걷거나, 제자리에서 도는 동안과 공격의 종료 자세가 끝난 뒤에 머리와 목이 플레이어를 따라간다. 값은 `UBFBossWatchSettings` 에셋(`DA_Dragon_LookAt_Watch`)에 있고, `ABP_Dragon`의 `WatchSettings` 칸이 그 에셋을 가리킨다.

1. 켜는 조건은 `UBFBossCombatComponent::CanWatchTarget`이 보스의 상태에서 읽는다. 드래곤이 깨어 있고, 땅에 있고, 플레이어가 살아 있어야 한다. 걷기와 회전이 아닌 몽타주가 재생되면 끈다. 공격, 포효, 등장, 사망이 여기에 든다. 경직이나 이륙을 몽타주로 더하면 따로 적지 않아도 꺼진다. 공격의 뒷부분은 아래 "공격이 끝나 가는 동안"을 따른다.
2. 여러 바라보기가 겹치면 `BFBossLookAtRules::ChooseAim`이 하나를 고른다. 치트, 공격의 구간, 평소 순서로 이긴다.
3. `Weight`는 클립의 머리 동작을 얼마나 덮는지다. 1보다 작아야 숨과 걸음의 흔들림이 남는다. 머리가 실제로 도는 각도는 한계각에 `Weight`를 곱한 값까지다.
4. 공격이 시작되면 `AlphaBlendOutSeconds` 동안 놓는다. 타격 창이 열릴 때 세기는 0이고 몸의 자리는 평소의 바라보기가 없을 때와 같다. `BossFight.Dragon.Watch.AttacksAreTheSame`이 공격 정의를 모두 읽어서 본다.
5. 직선 브레스는 시작하자마자 구간이 열린다. 그때는 세기, 목뼈의 몫(`ChainShares`), 목을 돌리는 방식, 목을 드는 각도가 지금 값에서 구간의 값으로 `AlphaBlendSeconds` 동안 옮겨 간다. 그래서 `ChainShares`는 공격과 달라도 된다. `PivotBone`과 `AimDistance`는 같아야 한다. 다르면 머리가 튄다.
6. 평소의 바라보기가 머리를 돌리는 속도는 `MaxTurnDegreesPerSecond`를 넘지 않는다. 따라가는 속도와 블렌드를 더한 속도다. 넘을 프레임은 그만큼 느리게 간다. 공격의 구간이 머리를 넘겨받으면 그 블렌드가 끝날 때까지 이 상한을 지킨다. 그 뒤와, 머리가 클립의 자세로 돌아간 다음에 열린 구간은 구간의 속도로 돈다. 클립의 머리 동작은 세지 않는다. 클립의 동작을 거슬러 겨냥을 지키는 회전도 세지 않는다.
7. 머리의 쪽(왼쪽, 오른쪽)은 드래곤 앞의 움직이지 않는 점(`SteadyForwardDistance`)에서 잰다. 규칙은 `WatchAngles`다. 겨누는 기준점(`PivotBone`)은 머리에 있어서 바라보기와 숨쉬기로 좌우 3m를 움직인다. 거기서 재면 가만히 선 플레이어의 쪽이 바뀌어 보이고 머리가 좌우를 오간다.
   - 플레이어가 그 점의 바로 뒤의 선을 `SideSwitchDegrees`만큼 넘으면 머리가 반대쪽으로 간다. 여유각은 선 위에서 조금씩 움직이는 플레이어 때문에 있다. 지키는 쪽은 마지막 목표(`GoalYaw`)의 쪽이다. 머리가 클립의 자세로 돌아가면 그 쪽을 잊는다.
   - 플레이어가 그 점에서 `FarDistance`보다 멀면 머리에서 겨눈다. `CloseDistance`보다 가까우면 그 점에서 본 방향을 쓴다. 그 사이에서는 둘을 섞는다. 돌아간 머리가 플레이어의 바로 위에 오면 머리에서 잰 방향은 뜻이 없다. 그래서 머리와의 수평 거리가 `HeadCloseDistance`보다 가까울 때도 그 점의 방향을 쓰고, `HeadFarDistance`까지 섞는다. 머리 바로 옆에서는 머리에서 잰 방향이 숨쉬기만으로 크게 바뀌기 때문이다. 그래서 가까운 플레이어를 볼 때는 얼굴이 조금 빗나간다.

#### 공격이 끝나 가는 동안

공격 정의의 `bWatchAfterFollowThrough`가 켜져 있으면 몽타주가 `FollowThroughEnd`에 닿은 때부터 같은 에셋으로 플레이어를 다시 본다. 기본은 켬이다. 직선 브레스와 포효만 끈다. 값은 `build_dragon_patterns.py`가 쓴다.

- `UBFBossAnimInstance`가 몽타주의 시각을 읽고 `BFBossLookAtRules::WatchesInAttack`이 판단한다. 몽타주에 노티파이를 놓지 않는다. 공격의 `LookAt` 구간이 열려 있으면 그것이 이긴다.
- 공격이 끝날 때 같은 바라보기가 이어지므로 세기와 방향이 끊기지 않는다. 몽타주는 끝나기 전에 블렌드 아웃을 하고, 공격은 그 블렌드가 끝나야 끝난다. 그동안 `Montage_GetPosition`은 0이다. 그래서 `MontageInstances`에서 시각을 읽는다.
- 깨어 있음, 땅, 플레이어의 생존 조건은 평소와 같다. `UBFBossCombatComponent::CanWatchTargetInAttack`이 읽는다.
- `CanWatchTarget`은 공격이 끝날 때까지 거짓이다. 쉬는 목소리(`UBFBossVoiceComponent`)가 이 함수를 쓰기 때문이다.
- 새 공격은 `FollowThroughEnd`를 마지막 타격 창과 마지막 발사보다 뒤에 둔다. `BossFight.Dragon.Watch.ComesBackAfterTheFollowThrough`가 이것과 위의 규칙을 모든 공격 정의에서 본다.

#### 목의 자세

평소의 바라보기와 공격의 바라보기는 목뼈 셋(`Neck_01`~`Neck_03`)을 다르게 돌린다. 머리(`Head`)는 둘 다 대상을 겨눈다. 계산은 `CR_Dragon_LookAt`에 있다.

| 바라보기 | 목뼈 셋 | 목의 뿌리 |
|---|---|---|
| 평소 | 클립의 자세에서 세로축으로만 돈다. 클립의 목 모양이 남는다 | `NeckLiftDegrees`만큼 든다 |
| 공격 | 대상을 겨눈다. 목이 펴지고 클립의 모양이 일부 지워진다 | `NeckLiftDegrees`만큼 든다. 0보다 큰 공격은 불을 뿜는 동안의 직선 브레스뿐이다 |

- 목뼈가 대상을 겨누면 목이 아래로 숙여져 아래턱이 바닥에 묻힌다. 그래서 평소에는 옆으로만 돌린다.
- 불을 뿜는 동안의 직선 브레스는 목을 든다. 불이 머리 가까이 있는 플레이어의 위로 지나가고, 턱과 바닥의 사이가 넓어진다.
- 두 방식의 비율은 `FBFBossLookAtNeck`의 `Sideways`다. 1이 평소이고 0이 공격이다. 평소의 값은 `BFBossLookAtRules::WatchNeck`이 정하고, `AimWeights`와 `SidewaysTurns`가 본마다 값을 낸다.
- 머리는 비율과 상관없이 끝까지 겨눈다. 그래서 두 방식을 섞는 동안에도 머리의 방향은 튀지 않는다.

### 공격의 바라보기

공격 몽타주의 `LookAt` 트랙에 `UBFAnimNotifyState_BossLookAt`을 놓으면 그동안 머리와 목이 대상을 향한다. 무엇을 향하는지는 노티파이의 `Aim`이 정한다.

| `Aim` | 향하는 곳 |
|---|---|
| `FollowTarget` | 대상. 움직이면 따라간다 |
| `FollowSideways` | 가로는 대상을 따라간다. 세로는 구간이 열릴 때의 머리 각도를 지킨다 |
| `KeepPoint` | 구간이 열릴 때 대상이 있던 자리 |
| `KeepAngles` | 구간이 열릴 때의 머리 각도. 몸을 기준으로 한 각도다 |

- 화염구는 `FollowTarget` 하나를 쓴다.
- 직선 브레스는 구간 셋을 이어 쓴다. 준비 동안 따라가고, 불이 나오기 직전에 자리를 정하고, 불이 나오는 동안 가로로만 천천히 따라간다. `Aim`은 차례로 `FollowTarget`, `KeepPoint`, `FollowSideways`다. 설정 에셋은 차례로 `DA_Dragon_LookAt_Breath`, `DA_Dragon_LookAt_BreathFire`, `DA_Dragon_LookAt_BreathFollow`다.
- 뒤의 두 에셋은 벌린 입에서 나가는 불의 축을 겨눈다. 그래서 자리를 정할 때 머리가 올라간다.
- 설정의 `Nearest`는 가까운 대상을 겨누는 거리의 하한이다. 규칙은 `BFBossLookAtRules::AimDirection`이다. 0이면 하한이 없다. 직선 브레스의 세 에셋만 0보다 크다.
  - `PitchDistance`보다 가까운 대상은 세로로 그 거리에 있는 것처럼 겨눈다. 거리는 보스의 원점에서 잰다. 그래서 불이 바닥에 꽂히지 않는다.
  - `YawDistance`는 입에서 앞으로 잰 거리의 하한이다. 대상이 입 바로 밑에 있으면 가로 방향이 프레임마다 뒤집히기 때문에 있다.
- `KeepAngles`를 쓰는 공격은 지금 없다.
- `FollowSpeedDegreesPerSecond`가 머리가 도는 속도의 상한이다. `FollowEaseSeconds`는 그 속도까지 오르고 그 속도에서 멈추는 데 걸리는 시간이다. 0이면 바로 돌고 바로 멈춘다. `DA_Dragon_LookAt_BreathFollow`만 0보다 크다.
- 이어지는 구간은 `PivotBone`과 `AimDistance`가 같은 설정 에셋을 쓴다. 다르면 머리가 튄다. `ChainShares`는 다르면 섞여 넘어간다. 엔진은 앞 구간을 닫기 한 프레임 전에 다음 구간을 연다. 그래서 닫을 때 `Aim`까지 같은 구간만 닫는다.
- 마지막 구간이 닫히면 `AlphaBlendOutSeconds` 동안 가중치를 내려 클립의 자세로 돌아간다.

### 날아가는 판정

보스 몸에서 나가 정한 길을 따라 나는 판정 구다. 값은 `UBFBossProjectileDefinition` 에셋에 있다(`DA_Dragon_Projectile_*`).

1. 몽타주의 `Projectile` 트랙에 놓인 `UBFAnimNotifyState_BossProjectile`이 열리면 보스의 `UBFBossProjectileComponent`가 그 정의의 방출을 시작하고 닫히면 멈춘다. `EmitInterval`이 0이면 열릴 때 한 발, 0보다 크면 그 간격마다 한 발이다(`CountEmissions`).
2. 한 발은 `SpawnBone` 소켓에 `SpawnOffset`을 더한 자리에서 나간다. 방향은 그 순간 본 공간의 `SpawnDirection`이다. `bLevelDirection`이면 위아래 성분을 뺀다. 낸 뒤에는 몸이 돌아도 나간 방향으로 난다.
   - 드래곤의 직선 브레스(`DA_Dragon_Projectile_Breath`)와 화염 훑기(`DA_Dragon_Projectile_FlameSweep`)는 `Head` 본 공간의 `SpawnOffset`과 `SpawnDirection`으로 목 안쪽에서 나간다. 두 공격은 입을 크게 벌려서 소켓 `BreathMuzzle`이 위턱 앞니에 놓이기 때문이다. 큐 `GC_Dragon_Breath`와 `GC_Dragon_FlameSweep`도 저마다 같은 본, 위치, 방향을 쓴다. 정의와 큐의 값은 조립 스크립트의 같은 상수에서 나온다.
   - 두 공격의 판정 굵기는 보이는 불을 따라 커진다. 화염 훑기의 구는 반지름 0.2m로 나가 20m를 날고 8m로 끝난다. 드래곤의 루트에서 35~39m다. 입을 나가는 불보다 가늘게 시작한다. 머리 밑에서는 불이 플레이어의 위로 지나가므로 판정도 지나가게 하려는 것이다. 그래서 서 있는 플레이어는 11m부터 맞고, 11m에서는 오른쪽 50도까지, 12m에서는 60도까지, 14m에서는 80도까지, 16m부터는 90도까지 맞는다. 직선 브레스의 구는 목 안쪽에서 반지름 0.6m로 나가 입에서 약 0.8m가 되고 입에서 25m 앞에서 3.6m로 끝난다. 처음 크기는 머리가 따라갈 때 판정이 불보다 먼저 닿지 않게 잰 고정값이다(`LINE_BREATH_START_RADIUS`, Q-121). 그 밖의 불과 판정의 크기는 `breath_scale.py`의 `BREATH_SCALE`을 함께 쓴다(Q-099).
   - 불은 Fab의 `NS_DragonFlame_Fire01`을 고친 사본이다. 직선 브레스는 `NS_Dragon_LineFlame`, 화염 훑기는 `NS_Dragon_SweepFlame`이다. 원본은 볼에 가려지면 사라지고 몸에 부딪혀 볼과 목에 묻어서 목 안에서 시작할 수 없다.
   - 백점프 브레스(`DA_Dragon_Projectile_BackJumpBreath`)는 정의의 `FanCount`, `FanDegrees`, `FanSide`로 한 번에 구 일곱을 25°로 펼쳐 낸다. 한 부채꼴의 구는 적중 기록을 같이 쓴다. 큐(`GC_Dragon_BackJumpBreath`)도 같은 값으로 불줄기 일곱을 펼친다.
   - 백점프 브레스의 불은 `NS_Dragon_BackJumpFlame`이다. 뿜는 동안 머리가 땅에서 수평까지 들리므로 날아가는 중인 불은 입의 축보다 아래에 있다. 불에는 중력이 없다. 불이 느릴수록 줄기가 많이 휜다. 그래서 빠르게 내보내고 저항으로 늦춰, 입 가까이는 곧게 뻗고 땅에는 30m/초의 구와 함께 닿게 한다.
   - 네 불은 닿은 바닥에 그을음을 데칼로 남긴다(`M_Dragon_FlameSoot`). 평평한 바닥에만 남기고 몸에는 남기지 않는다. 그을음은 서서히 흐려져 사라진다.
   - 돌진 연속 공격의 불은 `NS_Dragon_RushFlame`이다. 공격의 시작을 알리는 불이라 판정이 없다. 큐(`GC_Dragon_RushCombo`)만 있고 날아가는 판정의 정의는 없다.
   - 직선 브레스의 입은 클립 사본(`AS_Dragon_LineBreath_*_RootMotion`)의 `Jaw`와 목 본의 키로 벌린다. 조립 스크립트의 `open_mouth`가 Fab 클립의 키를 읽어 매번 새로 쓴다.
   - 브레스의 구는 불의 방향을 그대로 따른다(`bLevelDirection` 끔). 소켓 `BreathMuzzle`은 직선 브레스의 준비 동안 머리를 겨누는 데만 쓴다.
   - 소켓은 조립 스크립트(`build_dragon_patterns.py`의 `muzzle`)가 없을 때만 만든다. 있으면 위치와 회전을 건드리지 않는다. 마감 위치는 사용자가 스켈레톤 에디터에서 옮긴다.
   - 일어서 화염구(`DA_Dragon_Projectile_Fireball`)는 소켓을 쓰지 않는다. 아래턱 본(`Jaw`)에 `SpawnOffset`을 더한 자리에서 나간다. 방향은 아래턱의 선(`Mouth`의 `Lean` 1)에서 대상 쪽으로 튼 것이다(`bAimAtTarget`). 트는 각도의 상한은 `MaxAimAngleDegrees`다. 아래턱의 선을 쓰는 이유는 `build_dragon_patterns.py`의 `FIRE_MOUTH`에 있다.
3. 직선(`Straight`)은 `Speed`로 날며 반지름이 `StartRadius`에서 사거리 `Range`의 `EndRadius`로 커지고 사거리에서 사라진다.
   - `bExplodeOnImpact`이면 대상이나 월드의 물체(땅, 벽, 턱)에 처음 닿은 자리에서 폭발한다. 일어서 화염구가 쓴다.
   - 폭발은 `ExplosionCue`를 실행하고 `ExplosionSeconds` 동안 반지름 `ExplosionRadius`의 구로 판정한다.
4. 포물선(`Lob`)은 낸 순간 대상의 발 자리로 `FlightSeconds` 동안 `ArcHeight`만큼 솟은 호를 그려 떨어지고 폭발한다. 지금 쓰는 정의는 없다.
5. 구는 틱마다 이전 위치에서 지금 위치까지 `HitDetection` 채널로 스윕한다. 폭발 구는 길이 0의 스윕이다. 맞은 액터마다 `HitAttack`과 `DamageEffect`로 `BFDamageApplication::ApplyAttackDamage`를 부른다. I-Frames와 가드가 몸의 판정과 같다.
6. 같은 정의의 구는 한 공격 발동 안에서 한 대상을 `MinHitInterval`보다 자주 맞히지 않는다. 공격 어빌리티가 시작할 때 기록을 비우고 끝날 때 방출을 멈춘다. 이미 난 구는 끝까지 난다.
7. 날아가는 동안의 연출은 `FlightCue`다. 구마다 붙인 앵커 컴포넌트에 로컬로 더하고 구가 사라지면 지운다. 터지지 않고 사거리 끝에 닿으면 판정만 끝나고 앵커와 큐는 `FlightFadeSeconds`(0.3초) 동안 같은 속도로 더 난다. 그동안 지난 비율(0에서 1)을 앵커에 붙은 이펙트의 `User.FlightFade`에 넣는다. 이펙트가 그 값으로 옅어지고, 1이 되면 큐를 지운다. 앵커는 틱마다 구의 위치로 옮기고 그 틱에 난 방향을 바라본다(`MoveCueAnchor`). 그래서 큐는 앵커 기준으로 이펙트를 놓는다.
   - 구가 나가는 순간의 연출은 `LaunchCue`다. 한 번에 여러 구를 펼쳐 내도 한 번만 실행한다. 큐에 나간 자리와 방향, 보스의 메시를 넘긴다. 일어서 화염구의 `GC_Dragon_FireballLaunch`는 그 자리에서 시작해 `Jaw` 본을 따라간다. 본은 발사체 정의의 `SpawnBone`과 같아야 한다.
8. 로그는 `BFBossProjectile`(방출 시작·끝, 발사, 폭발, 적중과 직전 적중에서 지난 시간)이다. 오버레이 `bf.Overlay.BossProjectiles`가 최근 0.5초의 스윕을 그린다.

### 피해

1. 공격 어빌리티가 `Event.Hit`를 받으면 대상의 ASC에 `DamageEffect`(`Content/_BossFight/Shared/GE_Damage`, 즉시)를 건다. 컨텍스트에는 소스 오브젝트로 지금 공격 정의, 그리고 `FHitResult`가 들어간다. 공격 배율은 `SetByCaller.AttackMultiplier`로 넘긴다.
2. 이펙트의 실행 계산 `UBFDamageExecution`이 공격자의 AttackPower와 대상의 `DamageNegationPhysical`을 공용 전투 세트에서 캡처한다. 피해는 `AttackPower × 공격 배율 × (1 − DamageNegationPhysical)`이다. 공격 정의의 속성(`DamageType`)이 화염이면 적용 쪽이 스펙에 `Damage.Fire`를 붙이고, 실행 계산이 물리 대신 `DamageNegationFire`를 쓴다. 로그 `BFDamage`에 속성이 남는다. 대상에 `State.IFrames`가 있으면 0이다. HP는 0 아래로 내려가지 않는다.
3. 스펙에 `Damage.Guarded`가 붙어 있으면(맞은 쪽이 막았다) 대상의 `GuardedDamageNegationPhysical`도 캡처해 피해에 `(1 − 가드 경감률)`을 더 곱한다(`BFDamageRules::CalculateGuardedDamage`). 화염이면 `GuardedDamageNegationFire`를 쓴다. 방패의 화염 가드 경감률은 물리의 절반이다. 가드 경감률은 방패의 값이다(`DA_Player_Shield`, `UBFShieldDefinition`, 0.8). 플레이어가 시작할 때 공용 전투 세트의 어트리뷰트에 넣는다. 실행 계산은 공용 전투 세트만 읽고 Stamina는 건드리지 않는다.
4. 보스도 같은 이펙트와 실행 계산을 쓴다.
5. 피해가 무적으로 막혔으면 히트스톱 큐를 실행하지 않는다. 가드로 막은 적중은 실행한다.

### 히트스톱

1. 공격 어빌리티는 맞은 대상의 ASC에 `GameplayCue.HitStop`을 실행한다. 공격자 자신에게는 한 공격에 한 번만 실행한다. 큐 파라미터의 소스 오브젝트는 지금 공격 정의다.
2. 큐 액터 `GC_HitStop`(`ABFGameplayCueNotify_HitStop`)이 대상의 `CustomTimeDilation`을 `DA_HitFeel`의 `HitStopTimeDilation`으로 낮춘다. 길이는 공격 정의의 무게로 `HitStopSeconds`에서 고른다.
3. 큐 액터는 `TG_PostUpdateWork`에서 틱한다. 월드의 실제 시간으로 길이가 지나면 원래 시간 배율로 돌린다. 그래서 히트스톱은 한 프레임쯤 늦게 끝난다. 전역 시간 배율은 바꾸지 않는다.
4. 대상이 공격자가 아니면 대상의 흔들 컴포넌트(`GetHitShakeComponent`)를 공격자에서 대상 쪽 수평 방향으로 흔든다. 오프셋은 `진폭 × (1 − 경과/길이) × cos(2π × 진동수 × 경과)`다(`GetHitShakeOffset`). 큐는 자기가 더한 오프셋만 갈고 끝나면 뺀다. 공중에서 죽은 보스의 낙하가 같은 메시의 높이를 옮기기 때문이다. 캡슐은 움직이지 않는다.
5. 큐는 VFX, SFX, 카메라 셰이크를 내지 않는다. 소리와 VFX는 아래 "베는 소리"와 "벤 적중의 이펙트"의 큐가 낸다.

### 베는 소리

검이 드래곤을 벨 때와 할퀴기가 플레이어를 벨 때 같은 소리를 낸다(Q-083).

1. 공격 정의의 `Contact`(`EBFAttackContact`)가 벤다(`Slash`)와 친다(`Strike`)를 가른다. 기본값은 친다이다. 플레이어의 약공격 셋과 드래곤의 할퀴기(제자리, 돌며, 연계의 첫 타, 돌진 연속 공격)가 벤다. 내려찍기, 꼬리, 물기, 충격파, 화염은 친다.
2. `BFDamageApplication::ApplyAttackDamage`가 피해를 건 뒤 같은 프레임에 `GameplayCue.Hit.Slash`를 맞은 쪽 ASC에 실행한다. 조건은 벤다, 막히지 않음, HP가 줄어듦 셋이다. 치트가 HP를 지켜서 줄지 않은 적중도 HP가 준 것으로 본다. HP를 0으로 만드는 적중도 낸다. 한 번 휘둘러 여러 번 닿아도 스윕이 액터마다 한 번만 넘기므로 소리도 한 번이다.
3. 큐 파라미터의 `Location`과 `Normal`은 맞은 자리와 그 법선이다. `EffectContext`에 `FHitResult`가 들어 있어 맞은 본도 읽을 수 있다.
4. `GC_Hit_Slash`가 맞은 자리에서 `MS_Hit_Slash`를 재생한다. MetaSound가 변주 다섯 가운데 하나를 무작위로, 바로 앞 것을 피해서 고른다. 감쇠는 `ATT_Hit_Slash`다.
5. 플레이어의 피격 큐 `GC_Player_Hit_Stagger`(`UBFGameplayCueNotify_PlayerHit`)는 소스 오브젝트의 `Contact`를 읽는다. 친 공격이면 갑옷 충격음과 신음을 섞은 `MS_Player_Hit_Stagger`(`BurstEffects`), 벤 공격이면 신음만(`SlashBurstEffects`) 낸다. 할퀴기는 모두 경직이라 이 큐만 가른다.
6. 음량, 감쇠, 큐는 `SourceArt/Authoring/HitSounds/build_hit_sounds.py`가 만든다. 앞발 내려찍기의 두 소리도 이 스크립트가 가져온다. 그 소리는 `GC_Dragon_ClawSlam`과 `GC_Dragon_ClawSlamPress`가 먼지와 함께 낸다(`Dragon/build_dragon_slam_fx.py`). 첫 타의 큐는 앞발이 닿고 1/60초 뒤에 있다.

### 벤 적중의 이펙트

벤 적중은 베는 소리와 함께 타격 이펙트와 핏줄기를 낸다(Q-089). 큐, 때, 자리는 위 "베는 소리"와 같다.

1. `GC_Hit_Slash`의 부모는 `UBFGameplayCueNotify_Slash`다. 소리는 엔진의 `BurstEffects`가 내고, 이펙트는 이 클래스가 스폰한다.
2. 값은 설정 에셋 `DA_SlashEffects`(`UBFSlashEffectSettings`)에 있다. 큐는 실행할 때마다 맞은 쪽에 따라 값 묶음(`FBFSlashEffects`)을 고른다. 드래곤은 `BossEffects`, 플레이어는 `PlayerEffects`다. 타격 이펙트가 비어 있으면 내지 않는다.
3. 벤 방향은 `FHitResult`의 `TraceStart`에서 `TraceEnd`까지다. 스윕의 한 걸음이라 닿은 순간의 무기나 발톱의 움직임이다. 스윕이 움직이지 않았으면 때린 쪽의 정면을 쓴다.
4. `BFSlashEffectRules::PlaceEffect`가 자리와 방향을 정한다. 맞은 자리를 때린 쪽이나 몸의 가운데로 옮긴다. 아래로 향한 방향은 눕힌다. 남는 방향이 없으면 때린 쪽에서 맞은 자리로 가는 수평 방향을 쓴다. 이펙트의 X축이 벤 방향이다.
5. 타격 이펙트에는 `User.Color`, `User.Size`, `User.Lifetime`을 넘긴다. 크기와 수명은 원래 값에 곱하는 배수다. DarkSoulsFX의 Hit 계열이 모두 이 이름을 쓴다. 다른 에셋으로 바꿀 때 이 이름이 없으면 테스트 `BossFight.SlashEffect.AssetsTakeTheValues`가 실패한다.
6. 핏줄기에는 무작위 `User.Seed`와 `User.Scale`을 넘긴다. 정렬 우선순위(`BloodSortPriority`)는 할퀴기의 흙먼지보다 핏줄기를 나중에 그리게 한다.
7. 드래곤 쪽의 타격 이펙트 `NS_Hit_Slash`는 DarkSoulsFX의 `NS_Hit_01`을 복사해 카메라 쪽으로 당긴 것이다. 드래곤의 비늘이 이펙트를 가리지 않게 한다. 더 옅게 하려면 `HitColor`의 알파를 낮춘다. 색 값만 낮추면 화면에서는 조금만 옅어진다.
8. 사본과 값은 `SourceArt/Authoring/HitEffects/build_hit_effects.py`가 만든다.

### 불에 맞는 이펙트와 소리

플레이어가 막지 못한 불에 맞으면 몸에 불꽃이 한 번 터지고 불에 맞는 소리가 난다(Q-098).

1. `BFDamageApplication::ApplyAttackDamage`가 피해를 건 뒤 같은 프레임에 `GameplayCue.Hit.Fire`를 맞은 쪽 ASC에 실행한다. 조건은 공격 정의의 `DamageType`이 화염, 막히지 않음, HP가 줄어듦 셋이다. 치트가 HP를 지켜서 줄지 않은 적중도 HP가 준 것으로 본다. HP를 0으로 만드는 적중도 낸다.
2. 적중마다 한 번이다. 화염구의 직격과 폭발은 공격 정의 하나와 `MinHitInterval`을 함께 쓰므로 둘이 겹쳐도 한 번만 맞는다.
3. 큐 파라미터에 자리를 넣지 않는다. 불은 몸을 감싸므로 `GC_Hit_Fire`가 몸의 `spine_03`에 붙어서 재생한다.
4. 불꽃 `NS_Hit_Fire`는 `DarkSoulsFX`의 `NS_Hit_09`를 복사한 것이다. 엔진의 버스트 큐는 Niagara에 사용자 파라미터를 넘기지 못하므로 색과 크기를 사본의 기본값에 둔다. `User.Camera Offset`이 불꽃을 카메라 쪽으로 당겨 기사의 몸이 가리지 않게 한다.
5. 목소리는 등급별 큐 `GameplayCue.Player.Hit.Fire.<등급>`이 그대로 낸다. 죽는 적중에서는 사망 외침만 난다.
6. 막은 불은 물리 공격과 같은 큐를 쓴다. `ABFPlayerCharacter::HandleGuardedHit`이 피해 종류를 가리지 않고, 버티면 `GameplayCue.Player.GuardHit`, 가드가 깨지면 `GameplayCue.Player.GuardBreak`를 실행한다(사용자, 2026-12-26).
7. 이펙트와 `GC_Hit_Fire`는 `SourceArt/Authoring/HitEffects/build_fire_hit.py`가, 소리는 `PlayerHit/build_player_hit_sfx.py`가 만든다.

### 드래곤의 발과 공격 소리

드래곤의 발, 휘두르기, 물기, 불, 충돌, 도약, 날개, 쓰러지는 몸이 소리를 낸다(Q-091, Q-097, Q-181). 목소리와 포효는 아래 "드래곤의 목소리"에 있다.

1. 화면의 효과가 있는 순간은 그 큐가 소리도 낸다. 발 먼지, 불줄기, 화염구 발사와 폭발, 고속 낙하, 일어서 화염구 뒤의 착지가 그렇다. 소리는 큐를 만드는 스크립트가 효과와 함께 넣는다.
2. 할퀴기, 꼬리, 물기는 큐가 따로 있다(`GameplayCue.Dragon.Swing.*`, `GameplayCue.Dragon.Bite`). 몽타주의 `Swing` 트랙이 켠다. 소리가 가장 큰 때를 클립에서 앞발이나 꼬리가 가장 빠른 때, 턱이 닫히는 때에 맞춘다. 소리의 앞부분은 그보다 먼저 시작한다. 이중 꼬리 휘두르기는 두 타의 소리가 다르고 둘째 타에 바닥을 끄는 소리가 이어진다. 두 소리는 사용자가 영상에서 고른 자리에 둔다(Q-157). 둘째 타의 바람은 꼬리가 가장 빠른 때보다 0.15초 먼저, 뒤에 선 플레이어를 지날 때 가장 크다.
3. 땅을 차고 뛰어오를 때(`GameplayCue.Dragon.TakeOff`)와 일어서며 앞발이 땅에서 떨어질 때(`GameplayCue.Dragon.RearUp`)의 큐는 몽타주의 `Body` 트랙이 켠다. 소리의 가장 센 0.1초를 발이 땅을 떠나는 키에 맞춘다.
4. 깨어남(`AM_Dragon_Equip`)은 발과 일어섬의 큐를 따로 쓴다(`GameplayCue.Dragon.Footfall.Awaken`, `GameplayCue.Dragon.AwakenRearUp`, Q-106). 인트로의 카메라가 드래곤에서 약 25m 떨어져 있어, 싸움의 발소리로는 들리지 않기 때문이다. 일어섬의 큐는 몽타주의 7.0초 전에 끝난다. 인트로가 끝나거나 건너뛰면 몽타주를 7.0초로 옮기므로, 그 자리에 걸친 큐는 한 번 더 난다. `BossFight.Intro.*`가 이것을 잡는다.
5. 이 큐들과 불줄기의 큐는 켜져 있는 동안만 소리를 낸다. 공격이 끊기거나 드래곤이 죽으면 큐가 꺼지면서 소리도 잦아든다. 휘두르기와 도약은 0.12초, 불은 0.35초다.
6. 같은 태그의 큐가 켜져 있으면 엔진은 다시 켜는 요청을 버린다. 그래서 왼 앞발과 오른 앞발의 태그가 다르고, 꼬리의 두 타도 태그가 다르다. 돌진 연속 공격의 오른 앞발처럼 같은 태그를 두 번 쓰는 공격에서는 첫 소리가 둘째가 시작하기 전에 끝난다.
7. MetaSound가 변주를 고르고 음높이를 조금 흔든다. 발소리는 다섯, 할퀴기는 넷 가운데 바로 앞 것을 피해서 고른다. 센 발소리는 같은 웨이브를 두 반음 낮추고 키운 것이다. 발소리는 한꺼번에 넷까지 난다(`SCON_Dragon_Footstep`).
8. 브레스의 웨이브는 앞부분을 한 번 낸 뒤 뒤쪽 1.1초를 되풀이한다. 불 길이가 공격마다 달라도 소리는 큐를 따라간다.
9. 음량, 감쇠, 큐의 시각은 `SourceArt/Authoring/Dragon/build_dragon_sounds.py`에 있다. 클립을 바꾸면 그 스크립트의 `swings()`, `bodies()`, `wings()`, `fall()`을 다시 돌린다. `BossFight.Dragon.Sound.EveryAttackIsHeard`가 소리 없는 공격과 도약을 잡고, 같은 묶음의 나머지 테스트가 아래 10~13을 잡는다.
10. 날갯짓(`GameplayCue.Dragon.Wing.Beat`)은 몽타주의 `Wing` 트랙이 실행한다. 때는 바람과 같은 `build_dragon_wind.py`의 `beats()`에서 잰다. 일어서 화염구에서는 발사마다 그 직전의 날갯짓 하나에만 난다. 고속 낙하에서는 부딪히기 전의 공중 날갯짓에 난다. 도약 소리에 날갯짓이 들어 있는 백점프와 고속 낙하의 첫 날갯짓, 그리고 깨어남에는 없다. 구간 노티파이로 켜 두지 않고 한 번 실행한다. 고속 낙하의 절반은 `Loop` 구간을 건너뛰는데, 켜 두면 그 자리에서 날갯짓이 가장 클 때 끊긴다.
11. 화염구 비행의 소리는 `GC_Dragon_Fireball`이 내고 불덩이를 따라간다. 다가올수록 커지는 것은 감쇠 에셋 `ATT_Dragon_FireballFlight`가 한다. 카메라에서 4.5m까지는 그대로이고 그 밖은 18m에 10dB씩 고르게 줄어든다. 큐가 꺼지면 0.05초에 멎는다.
12. 불줄기의 네 큐는 꺼질 때 불이 끊기는 소리(`MS_Dragon_BreathEnd`)를 한 번 낸다. 엔진의 `RemovalEffects`가 내므로 그로기나 죽음으로 끊겨도 난다. 재도전으로 끊기면 나지 않는다. `ABFBossCharacter::ResetForRetry`가 켜져 있는 큐에 알린다(`EndWithoutRemovalEffects`).
13. 쓰러지는 소리(`GameplayCue.Dragon.DeathFall`)는 `AM_Dragon_Death`의 5.36초에 한 번 실행한다. 가슴은 5.73초에 닿는다. 구간 노티파이로 켜 두면 몽타주의 끝(7.08초)에서 여운이 잘린다.
14. 쓰러지는 큐는 몸이 닿는 자리의 먼지(`NS_Dragon_DeathFallDust`)도 낸다. 오른 앞발(5.58초), 가슴(5.73초), 목과 머리(5.90초)의 먼지가 차례로 인다. 시각은 `build_dragon_death_fx.py`의 `PLACES`에 있고, 자리는 그 시각의 사망 클립의 뼈에서 잰다. 소리의 둘째 충격은 5.93초에 가장 크다. 짙은 층(`Puff`, `Streak`)은 처음에 빨리, 나중에 천천히 옅어진다. 그 사이에 옅은 층(`Haze`)이 짙어져 두 층이 끊기지 않고 이어진다. `Haze`는 승리 띠에 가리지 않게 몸통 아래쪽 높이로, 짙은 층보다 넓게 퍼지며, 10초쯤까지 가라앉는다. 노티파이의 `bTurnWithOwner`가 먼지를 드래곤의 방향으로 돌린다. 재도전하면 `ABFBossCharacter::ResetForRetry`가 드래곤에 붙은 이펙트를 바로 지운다. 켜져 있는 되풀이 큐가 쥔 이펙트(`GetLoopingEffects`)는 건드리지 않고, 그 큐가 꺼질 때 함께 끝난다. `BossFight.Dragon.RetryClearsTheDustOfTheFall`이 이것을 잡는다.

### 걷기를 멈출 때의 발

걷기 몽타주는 `Montage_Stop`으로 끈다. 엔진은 끊긴 몽타주의 노티파이를 부르지 않는다. 그래서 그때 떠 있던 발의 디딤은 `UBFBossLocomotionComponent`가 낸다(Q-182).

1. `StopWalk`가 발 넷을 적고 메시의 포즈 완료 델리게이트에 붙는다. 블렌드가 끝나면 뗀다. 걷는 동안과 서 있는 동안에는 보지 않는다.
2. 발의 높이는 발가락 본 가운데 가장 낮은 것에서 선 높이를 뺀 값이다. `PawStepRise`(15cm) 이상이면 떠 있고, `PawContactGap`(6cm) 이하로 내려오면 닿은 것이다. 본과 값은 걷기의 노티파이를 놓는 `build_dragon_ground_fx.py`와 같다. 발목 쪽 본(`MetaCarpals_*`, `Ball_*`)은 쓰지 않는다. 발가락이 닿은 뒤에도 최대 0.17초 동안 내려오기 때문이다.
3. 걷기의 노티파이는 24fps 키에 있어서 발이 닿고 몇 프레임 뒤에 난다. 그 사이에 멈추면 소리가 빠진다. 그래서 `PawStepLead`(0.1초) 안에 노티파이가 남은 발도 떠 있던 발로 센다.
4. 닿은 발은 `UBFAnimNotify_GameplayCue::Execute`로 `GameplayCue.Dragon.Footfall.Light`를 한 번 낸다. 로그는 노티파이와 같은 `BFCue execute`이고 애니메이션은 `AM_Dragon_Walk`다.
5. 다른 몽타주가 재생되거나 보스가 죽거나 재도전하면 바로 그만둔다.

### 드래곤의 목소리

드래곤이 자고 깨고 공격하지 않을 때 숨 쉬고 그르렁거리고, 공격하고 죽을 때 소리를 지르고, 포효한다(Q-094, Q-097). 소리는 모두 `Head` 본에서 난다.

| 목소리(`EBFBossVoice`, 약한 것부터) | 큐(`GameplayCue.Dragon.Voice.*`) | 나는 때 |
|---|---|---|
| `Idle` | `Idle.Growl`, `Idle.Exhale`, `Idle.ThroatGrowl`, `Idle.RollingGrowl`, `Idle.ThroatRumble` | 공격과 공격 사이. 인트로에서 눈을 뜬 뒤(`Growl`), 깨어나며 입을 벌릴 때(`RollingGrowl`)에도 쓴다 |
| `Idle` | `Sleep.Inhale`, `Sleep.Exhale` | 잠잘 때 가슴이 오르는 동안과 내려가는 동안 |
| `Windup` | `Windup`, `Brace` | 몸으로 치는 공격이 시작될 때 한 번, 직선 브레스의 자세를 잡는 동안 |
| `Strike` | `Strike`, `Fireball` | 할퀴기와 꼬리의 마지막 타(물기로 끝나는 공격은 내지 않는다), 화염구를 한 발 쏠 때마다 |
| `Shout` | `Rush`, `Dive`, `Breath` | 돌진을 시작할 때, 고속 낙하로 떨어질 때, 브레스와 화염 훑기의 불이 나오기 시작할 때 |
| `Roar` | `Roar.Battle`, `Roar.Awaken`, `Roar.Rearing`, `Roar.AfterBreath`, `Roar.BeforeSweep` | 전투 포효, 깨어나는 포효, 화염구 전에 일어설 때, 직선 브레스가 끝나고 고개를 들 때, 화염 훑기 앞에 고개를 들 때 |
| `Death` | `Death` | 죽는 동작이 시작될 때 한 번 |

1. 큐의 부모는 `ABFGameplayCueNotify_BossVoice`다. 켜질 때 보스의 `UBFBossVoiceComponent`에 차례를 묻는다. 더 센 목소리가 나고 있으면 소리 없이 켜져 있다. 아니면 나던 목소리를 0.12초에 걸쳐 잠재우고 소리를 낸다. 순서는 `BFBossVoiceRules::Interrupts`가 정한다.
2. 엔진의 소리 동시성(`USoundConcurrency`, 최대 1, Stop Lowest Priority)은 쓰지 않는다. 게임에서 녹음하니 두 목소리가 끝까지 함께 났다(2026-12-26). 원인은 찾지 않았다.
3. 공격과 죽음의 큐는 몽타주의 `Voice` 트랙이 켠다. 공격이 끊기면 노티파이가 끝나면서 목소리도 잦아든다. 한 몽타주의 목소리는 앞의 것이 잦아든 뒤에 시작한다. 첫 목소리는 0.15초에 시작한다. 그 사이에 그르렁이 잦아든다.
4. 공격 사이의 큐는 몽타주가 없으므로 `UBFBossVoiceComponent`가 켜고 끈다. 때는 `BFBossVoiceRules::Advance`가 정한다. 싸움이 시작됐고(`HasFightBegun`) `CanWatchTarget()`이 참일 때만 낸다. 그래서 인트로, 플레이어나 드래곤이 죽은 뒤, 재시작 뒤 드래곤이 깨기 전에는 나지 않는다. 조건이 풀리면 나던 소리도 잦아든다.
5. 간격, 변주마다의 길이와 잦기는 `UBFBossVoiceSettings`(`DA_Dragon_Voice`)에 있다. `DA_Dragon_Combat`이 이 에셋을 가리킨다. 간격은 앞 소리의 끝에서 다음 소리의 시작까지 4~8초이고 공격하는 시간도 센다. 바로 앞의 변주는 고르지 않는다.
6. 포효 다섯은 긴 포효 하나(`raw/c2.wav`)에서 자른 자리와 음높이를 달리해 만든다. 큐는 턱이 벌어지기 시작하는 때에 켜지고 턱이 닫힌 뒤 0.15초에 꺼진다. 화염 훑기 앞의 포효는 턱이 0.55초만 벌어져 있어서 닫힌 뒤 0.8초까지 저절로 잦아들게 둔다. 스크립트의 `jaws()`가 클립에서 턱의 각도를 잰다. 먼지나 파동 같은 포효의 이펙트는 목소리가 아니라 `GameplayCue.Dragon.Roar`에 넣는다.
7. 깨어나는 포효는 `AM_Dragon_Equip`이 켠다. 인트로가 끝나며 몽타주를 되감아도 같은 노티파이 안이라 큐가 꺼지지 않는다. 그래서 컷신의 포효가 조작이 돌아온 뒤까지 한 소리로 이어진다. 이 웨이브는 인트로를 거친 길이(약 5.6초)에 맞췄다. 인트로가 없으면 턱이 닫힐 때 잦아든다.
8. 잠자는 숨은 들숨과 날숨의 큐가 따로이고 자는 동작의 한 바퀴(4.96초) 안에서 둘 다 끝난다. 인트로는 첫 화면이 검을 때 자는 동작의 자리를 맞춘다. 한 바퀴의 끝이 `Wake`에 오므로 컷이 바뀌어도 숨이 이어진다. 마지막 날숨은 눈을 뜨기 전에 잦아든다. 눈을 뜰 때는 한 바퀴가 `SleepLeftAtEyesOpen`(0.1초)만 남고, 그 나머지를 `Wake`까지 느리게 재생한다. 그동안 몸은 거의 움직이지 않는다. 자리를 맞추면 동작이 숨의 한가운데로 갈 수 있다. 큐의 `LatestStartSeconds`보다 늦으면 그 숨은 소리를 내지 않는다.
9. 크기, 큐의 시각, 변주의 잦기는 `SourceArt/Authoring/Dragon/build_dragon_sounds.py`의 목소리 부분에 있다. `VOICE_DB`가 모든 목소리의 크기를 함께 바꾼다. 클립을 바꾸면 그 스크립트의 `mouths()`를 다시 돌린다. `BossFight.Dragon.Voice.AttacksHaveTheirVoices`가 목소리가 빠진 몽타주를 잡는다.

### 피격 반응

1. `UBFHitReactionAbility`는 `Event.Damaged`로 발동한다. 입력 태그가 없고 플레이어 블루프린트의 시작 어빌리티로 준다(`GA_Player_HitReaction`). 켜져 있는 동안 `State.HitReact`를 붙인다.
2. 방향은 `BFHitReactionRules::GetHitFromAngle`이 플레이어 정면 기준으로 공격자가 있는 쪽의 수평 각도를 구하고 `SelectHitDirection`이 네 구간(`EBFHitDirection`)으로 나눈다. 경계 각도는 `DA_DamageReaction`(`UBFDamageReactionSettings`)의 값이다. 공격자가 없으면 앞이다.
3. 피격 등급은 `Event.Damaged`의 `ContextHandle`의 소스 오브젝트(공격 정의)의 `HitGrade`다(`BFHitReactionRules::GetHitGrade`). 공격 정의가 아니면 경직이다. `SelectGradeReaction`이 등급과 방향에서 몽타주의 방향과 돌아서기를 고른다. 경직과 날려감은 맞은 방향을 쓴다. 넘어짐은 발동한 프레임에 공격자를 보도록 돌아서고(`SetActorRotation`, `GetYawToward`) 클립 하나를 쓴다. 쓰러짐은 돌지 않고 클립 하나를 쓴다.
4. 몽타주는 어빌리티 블루프린트의 데이터다. 경직은 `HitReactionMontages`(`AM_Player_HitReact_F/B/L/R`), 넘어짐은 `SmallBlowMontage`(`AM_Player_SmallBlow`), 날려감은 `LargeBlowMontages`(`AM_Player_LargeBlow_F/B/L/R`), 쓰러짐은 `FaceplantMontage`(`AM_Player_Faceplant`)다. 이름의 방향은 공격이 온 쪽이다. 블렌드 인은 0초이고 루트모션으로 맞은 반대쪽으로 민다.
5. 경직 몽타주의 구간은 `State.InputWindow.Dodge`(0초~0.5초), `State.CancelWindow.Dodge`와 `State.CancelWindow.Guard`(0.5초~끝), `State.CancelWindow.Attack`과 `State.CancelWindow.Move`(0.7초~끝)다. 몽타주는 `UBFAbilityTask_PlayMontageWithWindows`로 재생한다. 태스크가 시작할 때 0초에 열린 구간을 그 프레임에 연다. 끝날 때는 그 인스턴스의 구간만 닫는다.
6. 넘어짐, 날려감, 쓰러짐 몽타주는 한 슬롯 트랙에 세 구간을 잇는다. 넘어짐 클립, 그 클립의 마지막 1/60초를 0.3초로 늘인 누운 구간, 일어남 클립이다. 사이에 블렌드가 없어 누운 자세가 일어남까지 이어진다. 누운 시간은 몽타주 구간이라 히트스톱이 몽타주와 함께 늦춘다.

   | 몽타주 | 구성 | 길이 | `State.IFrames` | `State.CancelWindow.Dodge` | `State.InputWindow.Dodge` |
   |---|---|---|---|---|---|
   | `AM_Player_SmallBlow` | `Hurt_Heavy` 1.0 + 0.3 + `Getup_01` 1.833 | 3.133 | 0 ~ 2.333 | 2.333 ~ 끝 | 1.3 ~ 2.333 |
   | `AM_Player_LargeBlow_F/B/L/R` | `Knockdown_F/B/L/R` 1.4 + 0.3 + `Getup_02` 2.0 | 3.7 | 0 ~ 3.383 | 3.383 ~ 끝 | 1.7 ~ 3.383 |
   | `AM_Player_Faceplant` | `Knockdown_D` 1.0 + 0.3 + `Getup_02` 2.0 | 3.3 | 0 ~ 2.983 | 2.983 ~ 끝 | 1.3 ~ 2.983 |

   - 구르기가 열리는 때는 일어남 클립에서 머리가 선 높이에 온 때다(`Getup_01` 1.033초, `Getup_02` 1.683초). 넘어지는 순간부터 그때까지 `State.IFrames`라서 누운 동안의 적중은 피해가 0이다. 그 등급을 낸 적중의 피해는 그대로 들어간다.
   - 공격, 이동, 가드, Flask 캔슬 구간은 없다. 그 행동은 몽타주가 끝난 뒤에 나간다. 넘어진 동안의 막힘과 Stamina 회복은 경직과 같은 `State.HitReact`가 정한다.
   - 노티파이 스테이트는 그 틱의 재생 구간과 겹치는 동안 살아 있다. 그래서 구르기 캔슬이 열리는 틱에는 `State.IFrames`가 아직 붙어 있고 다음 틱에 떨어진다.
   - 구간 값과 누운 시간은 `SourceArt/Authoring/PlayerAbilities/build_player_hit_reaction.py`의 상수다. 이 스크립트가 경직 몽타주와 함께 만든다.
7. 피격 중의 막힘은 `UBFGameplayAbility`의 `HitReactionCancelWindowTag`가 정한다. `State.HitReact`가 있으면 그 어빌리티의 캔슬 타이밍 태그가 열려 있을 때만 발동한다(`BFHitReactionRules::CanStartDuringHitReaction`). 구르기와 백스텝은 `State.CancelWindow.Dodge`, 공격은 `State.CancelWindow.Attack`, 질주는 `State.CancelWindow.Move`, 가드는 `State.CancelWindow.Guard`다. 질주는 버퍼를 거치지 않으므로 캐릭터가 버튼을 누르고 있는 동안 이동 캔슬 타이밍에 다시 시작한다.
8. 피격 반응은 맞기 전에 보관된 입력을 지운다(`UBFAbilitySystemComponent::ClearInputBuffer`). 공격, 구르기, 백스텝의 선입력 정책에 `State.HitReact`가 막는 태그로 들어 있다. 맞은 뒤에 누른 입력은 보관되었다가 캔슬 타이밍에 나간다. 회피 입력 접수 구간 덕에 0.5초 안에 누른 구르기는 유효 시간으로 만료하지 않는다.
9. 구르기, 백스텝, 가드, 공격, 이동 캔슬은 피격 반응을 취소한다(`Ability.Player.Reaction.HitReact`).
10. 구르기 입력과 적중이 같은 프레임이면 구르기가 이긴다. 선입력 버퍼가 `TG_PrePhysics`에서 먼저 돌아 구르기가 `State.IFrames`를 붙이고, 같은 프레임의 피해는 0이라 `Event.Damaged`가 나오지 않는다.

### 사망과 다시 서기

1. `UBFDeathAbility`는 `Event.Death`로 발동한다. 시작 어빌리티로 준다(`GA_Player_Death`). 켜져 있는 동안 `State.Dead`를 붙인다. 공격, 회피, 질주, 피격 반응을 취소하고 선입력 버퍼와 모든 몽타주 구간을 지운다.
2. 사망 몽타주 `AM_Player_Death`(`Die_01`)는 블렌드 인 0초, 자동 블렌드 아웃 꺼짐이다. 재생 배율(`RateScale`)은 0.65다. 끝 자세로 남는다. 어빌리티는 몽타주 완료를 기다리지 않는다. 몸이 멈추는 1.75초에 Montage Notify `DeathRest`가 있다. 이름은 어빌리티 블루프린트의 `RestNotifyName`이다.
3. `State.Dead`는 모든 프로젝트 어빌리티의 발동을 막는다(`UBFGameplayAbility`의 `ActivationBlockedTags`). ASC는 죽은 동안 입력 태그를 버리고 로그를 남긴다. 피해가 와도 HP가 0이라 `Event.Damaged`가 나오지 않는다.
4. `State.Dead`가 붙으면 플레이어 캐릭터가 록온을 풀고 질주 입력을 놓는다. 이동 입력은 캡슐에 넣지 않는다. 카메라는 자유 리그로 돌아가고 시점 입력은 막지 않는다.
5. 메시의 피직스 바디가 누운 자세를 따라가므로 몸 위로 지나가는 스윕은 맞지 않는다.
6. 사망 연출은 순서로 간다. 몸이 멈춘다 → 누운 시간 → 디졸브 길이. 두 길이는 `DA_DamageReaction`의 `LieSeconds`, `DissolveSeconds`다. 디졸브가 끝나도 어빌리티는 끝나지 않는다. 그래서 다시 설 때까지 `State.Dead`가 붙어 있고 몸이 나타나지 않는다. 어빌리티는 `DeathRest` 알림(`OnPlayMontageNotifyBegin`)을 받은 때를 기준으로 삼는다. 히트스톱이 캐릭터의 시간 배율을 낮춰 몽타주를 늦추기 때문에 맞은 때가 아니라 멈춘 때에 맞춘다. 알림, 몽타주, 애님 인스턴스가 없으면 경고를 남기고 바로 순서를 건다. 순서의 시각은 `BFDeathRules`가 만든다.
7. 멈춘 때부터 누운 시간 뒤에 어빌리티가 ASC에 `GameplayCue.Player.Death.Dissolve`를 더한다(`AddGameplayCue`, 크기는 디졸브 길이). 큐 액터 `GC_Player_DeathDissolve`(`ABFGameplayCueNotify_DeathDissolve`)가 대상의 모든 스켈레탈 메시 슬롯(몸 11개, 검 1개, 방패 1개)을 `DissolveMaterials` 표의 디졸브판 MI로 바꿔 끼우고 `Dissolve Amount`를 0에서 1로 올린다. 몸 메시에 `NS_Player_DeathAsh`를 붙여 재를 내고, 같은 때에 `AshSound`를 몸에 붙여 재생한다. 몸이 돌아올 때(다시 서기) 남은 소리를 끈다. 어빌리티는 머티리얼과 입자를 다루지 않는다. 표에 없는 머티리얼은 스스로 `Dissolve Amount`를 가지면 그대로 쓴다. 피가 묻는 검의 `MI_Player_SwordBlood`가 그렇다. 그것도 없으면 경고를 남기고 건너뛴다.
8. 디졸브판 머티리얼은 `Content/_BossFight/Player/Materials/DeathDissolve/`에 있다. 기사 마스터 둘의 사본(Masked)이 마지막 함수 뒤에 `MF_DeathDissolve`를 끼운다. MI 사슬은 사본으로 부모만 바꿔 원래 텍스처 값을 그대로 쓴다. 평소에도 이 MI 사본을 쓴다(카메라 페이드 때문이다. 위 "카메라 가까운 플레이어 페이드"). 그래서 `DissolveMaterials` 표에는 원래 MI → 사본 행과 함께 사본 → 사본 행이 있다. 색, 테두리 폭, 재가 앞서는 정도는 `MF_DeathDissolve`의 파라미터이고 입자의 색과 수치는 `NS_Player_DeathAsh`의 값이다. 만드는 스크립트는 `SourceArt/Authoring/PlayerDeath/build_player_death_dissolve.py`다.
9. 저절로 다시 서지 않는다. 사망의 결과 메뉴에서 `Restart`를 고르면 전투 흐름 관리자의 `UBFFightFlowSubsystem::StartRetry`가 재도전을 시작한다(Q-025, 아래 "결과 화면과 메뉴 층"). 한 호출에서 `ABFPlayerCharacter::Respawn`, 모든 보스의 `ABFBossCharacter::ResetForRetry`를 차례로 부르고 재도전 횟수를 하나 늘린다([ADR 0030](../developing/decisions/0030-retry-resets-player-and-boss-in-place.md)). `ResetForRetry`는 트리를 멈추고 어빌리티, 몽타주, 쿨다운 효과, `State.Dead`, 이동, 투사체를 지운다. 그 뒤 HP를 채우고 `BeginPlay` 때의 자리로 옮기고 트리를 다시 켠다. 트리는 `Dormant`에서 시작한다. `Respawn`은 어빌리티를 모두 취소하고 버퍼, 구간 태그, 몽타주, 판정 구간, 구르기 버튼과 질주 상태를 지우고 록온을 푼다. 결과 메뉴의 다시 싸우기는 살아 있는 플레이어를 다시 세우므로 사망이 록온을 풀어 두지 않는다. 어빌리티를 취소한 뒤 시작 효과(`StartupEffects`) 밖의 활성 효과를 모두 지운다. 가드 버튼이 눌린 채 죽었으면 다시 누르기 전까지 가드가 서지 않는다. HP, Stamina, Flask 충전을 채우고 검 메시를 다시 보이게 한 뒤 게임 모드의 `FindPlayerStart` 위치로 옮긴다. 시작 지점이 없으면 `BeginPlay` 때의 변환을 쓴다. 레벨을 다시 열지 않는다. 어빌리티가 끝나면서 큐를 지우고(`RemoveGameplayCue`), 큐 액터가 원래 머티리얼을 되돌리고 재 입자를 지운다.

### HP와 Stamina 막대

1. `UBFGaugeViewModel`은 현재값과 최대값 어트리뷰트 짝을 받아 그 변경 델리게이트를 듣는다. HP 막대(`UBFHealthBarViewModel`)는 HP와 MaxHP를, Stamina 막대(`UBFStaminaBarViewModel`)는 Stamina와 MaxStamina를 묶는다. 두 하위 클래스는 비어 있고 `SetViewModelByClass`로 구별하려고 둔다. 값은 넷이다. `FillPercent`(HP ÷ MaxHP), `DelayedFillPercent`(지연 표시), `BarLength`, `BarHeight`다.
2. 길이는 `MaxHP × LengthPerPoint`를 `MaxBarLength`에서 자른다(`BFHealthBarRules::GetBarLength`). 값은 `DA_PlayerHealthBar`(`UBFHealthBarSettings`)에 있다. 막대의 높이도 그 에셋의 값이다.
3. 지연 표시는 `BFHealthBarRules::OnFillChanged`와 `Advance`가 계산한다. 채움이 줄 때마다 머무는 시간을 처음부터 센다. 연속 소모는 예외다. 뷰모델이 변경 데이터(`GEModData`)의 이펙트 스펙에서 `Effect.ContinuousDrain` 에셋 태그를 읽어 `OnFillChanged`에 넘긴다. 이 태그가 달린 소모로 채움이 줄면 지연 표시가 없던 경우는 새 채움과 같아지고(노란 부분이 생기지 않는다), 있던 경우는 그 값과 남은 머무는 시간을 그대로 둔다. 질주 소모(`GE_Player_SprintDrain`)가 이 태그를 단다(사용자, 2026-12-11). 머문 뒤에는 초당 `DelayedDrainPerSecond`(막대 전체의 비율)로 앞쪽 채움까지 줄어든다. 앞쪽 채움이 지연 표시를 넘으면 바로 같아진다.
4. 오를 때는 앞쪽 채움이 목표값을 바로 따라가지 않는다. `BFHealthBarRules::AdvanceDisplayedFill`이 매 틱 남은 거리의 일정 비율만큼 다가가고, 시간 상수는 설정의 `FillRiseSmoothingSeconds`다. Stamina 회복은 0.1초마다 한 번에 오르는 주기 이펙트라 그대로 찍으면 막대가 계단으로 찬다. 이 값이 0이면 바로 따라간다(HP 막대). 줄 때는 늘 바로 줄고 지연 표시가 따라온다. 지연 표시는 보이는 채움을 기준으로 삼는다. 게임 로직의 Stamina 값과 회복 규칙은 그대로다.
5. 위젯 `WBP_PlayerHUD`는 크기 상자(길이와 높이 바인딩) 안에 틀 이미지와 프로그레스 바 둘을 겹친다. 틀은 `T_UI_Battle_BarFrameL`의 Box 브러시(좌우 여백 21/500)라 길이가 바뀌어도 양 끝 장식이 늘지 않는다. 앞쪽 채움은 `MI_UI_Battle_HP`를 채움 브러시로 쓴다. 뒤쪽 채움은 겨자빛 노랑의 단색 채움이다(`DELAYED_FILL_COLOR`, 선형 (0.417, 0.293, 0.031)). HP와 Stamina가 같이 쓴다.
6. 두 막대는 화면 왼쪽 위에 위아래로 있다(HP (48, 48), Stamina (48, 66)). Stamina 막대는 HP 막대와 같은 구조다. 설정은 `DA_PlayerStaminaBar`(MaxStamina × 3.0px, 높이 20, 지연 0.5초 유지 뒤 초당 0.5, 오를 때 시간 상수 0.15초)다. 틀과 채움 여백은 HP 막대와 같다(`T_UI_Battle_BarFrameL`, 좌우 여백 21/500). 두 막대의 왼쪽 끝 장식과 채움 시작이 같은 자리에 온다(2026-12-10). 채움 색만 다르다. 채움은 `MI_UI_Battle_SP`의 자식 `MI_UI_PlayerStaminaFill`이다. `Tint`로 노란 텍스처를 초록으로 바꾼다. 틀의 크기는 코드가 읽지 않는다.

### 보스 체력 바

1. `UBFBossHealthBarViewModel`은 `UBFGaugeViewModel`의 자식이다. 보스의 HP와 MaxHP를 묶고 채움과 잔상은 플레이어 막대와 같은 규칙(`BFHealthBarRules`)으로 낸다. 여기에 `BossName`, `Opacity`, `bVisible`, `bDelayedFillVisible`을 더 낸다(2026-12-15).
2. `ABFHUD`가 매 틱 월드의 `ABFBossCharacter`를 찾아 묶는다. 이름은 `UBFBossCombatSettings::DisplayName`(`DA_Dragon_Combat`)에서 읽는다. 이어서 `UBFBossCombatComponent::IsEngaged`와 `IsDead`를 ViewModel의 `AdvancePresence`에 넘긴다. 전투 코드는 UI를 모른다.
3. `IsEngaged`는 보스의 StateTree가 돌고 있고 보스에게 `State.Dormant`가 없으면 참이다. 죽은 뒤에도 참이다. 보스가 없는 맵(Sandbox)에서는 묶을 대상이 없어 바가 보이지 않는다.
4. 보임 규칙은 `BFBossHealthBarRules`에 있다. `ShouldShow`는 싸움이 시작되었고, 죽지 않았거나 잔상이 아직 채움보다 길면 참이다. `AdvanceOpacity`는 `FadeInSeconds`에 걸쳐 0과 1 사이를 오간다. 나타날 때와 사라질 때의 시간이 같다. `bVisible`은 `Opacity`가 0보다 크면 참이다.
5. 위젯은 `WBP_PlayerHUD` 안에 있다. `SizeBox_BossBar`는 아래 가운데에 앵커를 두고 폭이 960으로 고정이다(`BOSS_BAR_LENGTH`). 높이만 `BarHeight`에 묶인다. 그래서 `DA_BossHealthBar`의 `LengthPerPoint`는 쓰지 않는다. 틀은 `T_UI_Battle_BarFrameEnemy`의 Box 브러시(좌우 여백 21/942), 앞쪽 채움은 `MI_UI_Battle_EnemyHP`다. 이름(`TextBlock_BossName`)은 채움이 시작하는 자리의 위에 있다.
6. 보스의 잔상(`ProgressBar_BossDelayed`)은 새로 만든 브러시로 단색을 그린다(`_solid_fill`). 프로그레스 바의 기본 채움 브러시는 리소스를 비워도 엔진의 채움 그림을 쓰고, 그 그림은 오른쪽 끝이 투명해진다. 플레이어 막대의 잔상은 아직 기본 브러시를 쓴다. 잔상은 채움보다 길 때만 그린다(`BFBossHealthBarRules::IsDelayedFillVisible`). 잔상은 채움 전체의 뒤에 깔려 있어서, 늘 그리면 바가 옅은 동안 반투명한 채움 뒤로 비친다.
7. 값은 사용자가 HTML 시안에서 골랐다(프리셋 A, 2026-12-15). `build_player_hud.py`의 `BOSS_*` 상수와 `DA_BossHealthBar`(높이 35, 잔상 0.5초 유지 뒤 초당 0.5, 옅음 변화 0.5초)에 있다.

### Flask 표시

1. `UBFFlaskViewModel`은 ASC의 FlaskCharges와 MaxFlaskCharges 변경을 듣고 `Charges`(정수), `ChargesText`, `bHasCharges`(`BFFlaskRules::HasCharge`의 결과), `Icon`을 낸다. `Icon`은 `BFFlaskRules::GetFill`의 단계(꽉 참, 절반, 4분의 1, 빔)에 맞는 텍스처이고, 텍스처는 `UBFFlaskIconSettings` 데이터 에셋 `DA_PlayerFlaskIcons`(`ABFHUD::FlaskIconSettings`)가 정한다(2026-12-15).
   - 꽉 참은 최대값일 때만이다. 최대값의 절반 이상은 절반, 1 이상은 4분의 1, 0은 빔이다. 최대 4회면 4 꽉 참, 3과 2 절반, 1 4분의 1, 0 빔이다.
2. 위젯의 왼쪽 아래에 십자 장비 칸이 있다(2026-12-11). 칸은 `T_UI_Battle_WeaponBox*`(0.95배)이고 왼쪽에 방패(`T_UI_Icon_Shield`), 오른쪽에 검(`T_UI_Icon_Sword`), 아래에 Flask, 위는 빈 칸이다. 가운데 칸은 없다. 자리는 1920×1080을 기준으로 하고 `build_player_hud.py`의 `CROSS_CELLS`에 있다. 아이콘은 방패 83×83, 검 94×94다(2026-12-11 조정).
3. 아래 칸에는 그림 하나(`Image_IconFlask`)가 있다. `SetBrushResourceObject`가 `Icon`에 바인딩돼 `T_UI_Icon_Flask_Full`, `_Half`, `_Quarter`, `_Empty` 중 하나를 그린다. 네 그림은 병 모델과 같은 시안에서 만들었고 병의 자리와 크기가 같다(`make_flask_icons.py`, Q-154). 개수 `TextBlock_FlaskCount`는 `ChargesText`에 바인딩되고 칸의 어두운 부분의 오른쪽 아래 구석에 붙는다(여백 오른쪽 1, 아래 5). 글꼴은 Dark Fantasy UI의 EB Garamond Bold(`FF_EBGaramond_Bold_Font`, 22)를 참조하고, 검은 외곽선 1px과 그림자(1, 1)를 더했다. HUD의 글자 위젯은 이것 하나뿐이다.

### 조준점

1. `ABFHUD`가 매 틱 폰의 `UBFLockOnComponent::GetPointLocation`을 읽어 `UBFLockOnReticleViewModel::Advance`에 넘긴다. 값이 없으면 록온이 없는 것이다. 이어서 ViewModel이 들고 있는 지점을 `ProjectWorldLocationToScreen`으로 투영해 `Place`에 넘긴다. 전투 코드는 UI를 모른다.
2. 걸릴 때의 수축과 풀릴 때의 옅어짐은 `BFLockOnReticleRules::Advance`가 계산한다. 상태는 셋이다(`Hidden`, `Locked`, `Releasing`). 지점이나 대상의 전환은 상태를 바꾸지 않는다. 그래서 조준점이 새 지점에 바로 나타나고 수축은 남은 시간만큼 이어진다. 옅어지는 동안 다시 걸리면 수축을 처음부터 재생한다.
3. 옅어지는 동안의 자리는 마지막으로 받은 지점의 월드 위치다.
4. 화면 안팎은 `BFLockOnReticleRules::IsOnScreen`이 정한다. 투영에 실패했거나 중심이 뷰포트 밖이면 숨긴다. 숨은 동안에도 시간은 흐른다.
5. 투영한 픽셀 좌표를 DPI 배율(`UWidgetLayoutLibrary::GetViewportScale`)로 나눠 위젯 좌표로 쓴다. 크기는 1080 높이 기준의 값이고 DPI 배율이 화면 높이에 맞춘다.
6. 위젯은 자리, 배율, 불투명도, 보임, 크기를 바인딩으로 받는다. 자리와 배율은 렌더 변환이다. UMG 애니메이션은 쓰지 않는다.
7. 그림은 UI 머티리얼 `M_UI_LockOnReticle`이 텍스처 없이 그린다. ViewModel이 다이내믹 머티리얼 인스턴스를 만들어 `DA_LockOnReticle`의 색, 불투명도, 지름의 비를 넣는다. 머티리얼도 `build_player_hud.py`가 만든다.

### 결과 화면과 메뉴 층

플레이어가 죽으면 `YOU DIED`, 드래곤이 죽으면 `VICTORY ACHIEVED`가 화면 가운데의 검은 띠 위에 나왔다 사라진다. 어느 문구든 사라지면 같은 결과 메뉴가 열리고 `Restart`이 재도전을 시작한다(Q-005, 2026-12-19. 사망은 Q-025, 2026-12-21). 결과 메뉴는 화면을 검게 덮은 뒤 아래쪽 띠에 선택지를 보인다(Q-021, 2026-12-21).

1. 메뉴 층(`UBFMenuLayer`, ZOrder 20)은 HUD의 기반 클래스 `ABFMenuHUD`가 `BeginPlay`에서 만든다. 게임 HUD(`ABFHUD`)와 타이틀 HUD(`ABFTitleHUD`)가 이를 상속하므로 두 맵 모두 같은 층에 메뉴를 올린다. `ABFHUD`는 이어서 결과 띠(`WBP_ResultBanner`, ZOrder 10)와 여는 막(`UBFBlackCoverWidget`, ZOrder 15)을 만든다. 플레이어 HUD는 ZOrder 0이다. 맵을 넘어갈 때의 막은 같은 위젯을 ZOrder 30에 하나 더 둔 것이고 기반 클래스가 만든다(아래 14).
2. 메뉴 층은 늘 활성인 CommonUI 활성화 위젯이고 안에 `UCommonActivatableWidgetStack`을 갖는다. 메뉴가 없을 때 입력 설정은 Game이다. 메뉴는 `ABFMenuHUD::FindMenuLayer(PC)->PushMenu<T>(Class, Init)`로 올리고(`ABFHUD::FindMenuLayer`도 같은 함수다), 메뉴 위젯의 `GetDesiredInputConfig`가 그동안의 입력을 정한다. 결과 메뉴는 Menu 입력이고 이동과 시점 입력을 무시한다. 메뉴는 `DeactivateWidget`이나 `CloseAllMenus`로 내린다. 스택은 닫힌 메뉴를 그다음 위젯 틱에 놓는다.
3. CommonUI가 입력 설정을 쓰려면 뷰포트 클라이언트가 `UCommonGameViewportClient`여야 한다(`DefaultEngine.ini`의 `GameViewportClientClassName`). 포커스된 CommonUI 버튼은 Slate의 Accept 키(Enter, Space, 게임패드 아래 버튼)로 눌린다(`DefaultGame.ini`의 `CommonButtonAcceptKeyHandling=TriggerClick`).
4. 사망 띠는 플레이어 ASC의 `State.Dead` 태그가 붙을 때, 승리 띠는 `UBFFightFlowSubsystem::OnBossDefeated`가 올 때 시작한다. `ABFBossCharacter::HandleOutOfHP`가 `HandleBossDefeated`를 부른다. 어느 결과를 보일지는 `BFResultBannerRules`의 순수 함수가 정한다. 플레이어가 죽었거나 사망 띠나 사망의 결과 메뉴가 떠 있는 동안에는 승리 띠를 띄우지 않는다(`ShouldStartVictory`). 플레이어가 죽으면 승리 띠와 결과 메뉴를 덮고 사망 띠로 간다(`GetPhaseAfterPlayerDeath`). 둘이 함께 죽으면 사망이 이긴다. 메뉴는 승리 띠와 사망 띠에서 한 번씩만 열린다(`ShouldOpenMenu`). 열린 메뉴의 단계는 앞선 띠에 따라 `VictoryMenu`나 `DeathMenu`다(`GetMenuPhase`).
5. 띠의 시간 진행은 HUD 틱이 `UBFResultBannerViewModel::Advance`로 넘긴다. 불투명도, 글자 배율, 끝남, 메뉴를 열 때는 `BFResultBannerRules`의 순수 함수가 정한다. 위젯은 문구, 글꼴, 색, 띠 높이, 불투명도, 배율, 보임을 바인딩으로 받는다. 위젯과 버튼에 박힌 미리보기 값(`RESULT TEXT`, 24pt, 64px, `BUTTON`)은 데이터 에셋의 값과 다르다. 그래서 연기 테스트가 화면의 값을 데이터 에셋과 견주면 바인딩을 확인하게 된다.
6. 문구와 시청각 값(띠 색과 불투명도, 띠 높이, 글자 색과 크기, 늦춤·페이드 인·유지·페이드 아웃 시간, 메뉴를 열기 전 시간, 버튼 문구)은 `UBFResultSettings` 데이터 에셋 `DA_ResultScreen`(`ABFHUD::ResultSettings`)에 있다. 메뉴를 열기 전 시간과 메뉴의 값은 승리와 사망이 함께 쓴다.
7. 결과 메뉴(`WBP_ResultMenu`)는 검은 막 `BlackoutImage`와 아래쪽 띠 `PromptBand`를 갖는다. 띠에는 안내 문구와 `Restart`(왼쪽), `Return to Title`(오른쪽)이 있다.
   - 열기: `ABFHUD::OpenResultMenu`가 연다. 일시 정지가 열려 있으면 먼저 `ClosePauseMenu`로 닫는다. 같은 프레임에 일시 정지가 열리면 월드가 멈춰 HUD 틱이 서고 막이 더 진행하지 않기 때문이다. 이어서 ViewModel을 열고 메뉴를 메뉴 층에 올린다. 올리기에 성공하면 플레이어 HUD의 보임을 보관하고 접는다.
   - 진행: 막은 `BlackoutSeconds`(1.0초) 동안 짙어지고, 이어서 띠가 `PromptFadeInSeconds`(0.4초) 동안 나타난다. HUD 틱이 `UBFResultMenuViewModel::Advance`로 시간을 넘기고, 불투명도는 `BFResultBannerRules`의 `GetBlackoutOpacity`, `GetPromptOpacity`가 정한다. 두 시간과 문구 `PromptText`는 `DA_ResultScreen`에 있다.
   - 선택을 받는 때: 띠가 다 나타난 뒤부터다(`CanChoose`). 그전에는 띠가 `HitTestInvisible`이라 포인터를 받지 않고, 두 버튼이 포커스를 받지 않으며, `RequestRetry`와 `RequestTitle`도 무시한다. 다 나타나는 순간 ViewModel이 `OnChoiceOpened`를 알리고, 위젯이 띠와 버튼을 풀고 포커스를 다시 정해 `Restart`에 준다.
   - 닫기: `ABFHUD::CloseResultMenu`가 ViewModel을 닫아 막을 걷고 보관한 HUD 보임을 돌려준다. 재도전(`HandleRetryStarted`), 사망(`StartResult`), 맵을 떠날 때(`EndPlay`) 이 함수를 부른다.
8. 재도전(`OnRetryStarted`)은 띠를 멈추고 메뉴를 모두 닫는다. `Restart`은 `UBFResultMenuViewModel::RequestRetry`를 거쳐 `UBFFightFlowSubsystem::StartRetry`를 부른다. 승리 뒤와 사망 뒤가 같은 제자리 초기화다. `ABFHUD::HandleRetryRequested`는 재도전 전에 `KeepHeldButtonsInert`를 부른다. 메뉴가 닫힌 뒤 쥔 버튼의 반복 입력이 새로 누른 것으로 들어오기 때문이다. 걷기 키는 플레이어 입력에 다시 눌러 넣어, 쥐고 있으면 재도전 뒤에도 걷는다. 결과 메뉴의 두 번째 버튼 `Return to Title`은 `RequestTitle`을 거쳐 `ABFHUD`가 `UBFResultSettings::TitleMap`(`Maps/Title/Title`)을 연다(Q-006). 여는 함수는 아래 14의 `ABFMenuHUD::CloseAndOpenMap`이다.
9. 위젯 트리, 바인딩, 버튼 스타일, 데이터 에셋 값은 `SourceArt/Authoring/UI/build_result_screen.py`가 만든다. 그림은 `Content/_ThirdParty/DarkFantasyUI/`의 텍스처만 쓴다. 결과 띠는 `T_UI_Elements_Shadow`, 결과 메뉴의 띠는 `T_UI_System_ActiveLight`와 위아래 선 `T_UI_System_Line`, 버튼은 `T_UI_System_SquareButton`이다.
10. 메뉴 넷(타이틀, 일시 정지, 조작 안내, 결과)은 `UBFMenuScreenWidget`을 상속하고 같은 선택 규칙을 따른다(Q-022, 규칙은 [game-rules.md](../game-rules.md)의 "UI"). 선택은 키보드·게임패드 포커스를 가진 버튼 하나다.
    - 강조: 메뉴 버튼(`UBFTextButton`)은 포커스를 받으면 선택 상태가 되어 스타일의 선택 브러시를 그린다. 버튼 스타일 넷의 호버 값은 호버가 없을 때의 값과 같다. 엔진의 포커스 외곽선은 `DefaultEngine.ini`의 `RenderFocusRule=Never`로 끈다.
    - 마우스 이동: 메뉴가 버튼에서 올라온 이동 이벤트를 받아 커서 밑의 버튼에 포커스를 준다. 멈춘 커서에도 Slate가 이벤트를 만들므로 앞 위치와 비교해 실제 이동만 센다(`BFMenuSelectionRules::IsMouseMove`). 엔진도 커서를 옮긴다. 패드가 입력일 때의 이동은 세지 않는다. 입력 방식이나 입력 설정이 바뀌면 앞 위치를 버린다.
    - 버튼 밖 누름: 메뉴 위젯이 `Visible`이라 누름을 받고, 답에 선택된 버튼을 포커스 대상으로 적는다. 대상을 적지 않으면 Slate가 커서 밑의 위젯이나 뷰포트에 포커스를 준다. 버튼의 우클릭과 가운데 클릭도 여기로 온다.
    - 잃은 포커스: 포커스가 바뀌면 다음 틱에 한 번 본다. 포커스가 없거나 메뉴를 담은 위젯(뷰포트, 창)에 있으면 `RequestRefreshFocus`로 마지막 선택에 돌려준다. 메뉴가 닫히면 보지 않는다. 결과 메뉴가 선택을 받기 전에는 돌려줄 버튼이 없다.
    - 첫 선택: 마지막 선택은 메뉴가 활성화될 때마다 지운다. 그래서 조작 안내를 닫으면 `Continue`로 돌아온다. CommonUI의 `bAutoRestoreFocus`는 `Controls`로 돌아오므로 쓰지 않는다.
    - 버튼 사이 이동은 위젯의 명시 내비게이션 규칙(결과 메뉴는 좌우, 타이틀 화면은 위아래)이 정한다.
11. 메뉴 소리는 넷(열기, 이동, 확인, 취소)이고 `UBFMenuScreenWidget::PlayMenuSound`가 낸다(Q-023, 규칙은 [game-rules.md](../game-rules.md)의 "UI"). 소리와 음량은 `UBFMenuSoundSettings` 데이터 에셋 `DA_MenuSounds`에 있고, 메뉴 넷의 `MenuSounds`가 가리킨다. `SourceArt/Authoring/UI/build_menu_sounds.py`가 만든다.
    - 이동: 마지막 선택과 다른 버튼이 선택되면 낸다(`BFMenuSelectionRules::IsSelectionMove`). 마지막 선택이 없는 첫 선택과 같은 버튼으로 돌아온 포커스에는 내지 않는다. 버튼 스타일의 호버 소리는 마우스에만 나므로 쓰지 않는다.
    - 누름과 겹침: 선택되지 않은 버튼을 마우스로 누르면 누름이 선택도 옮긴다. 이동 소리를 뗄 때까지 미룬다. 버튼 위에서 떼면 확인 소리만, 밖에서 떼면 이동 소리만 난다.
    - 확인과 취소: 버튼을 고르면 확인이다. 메뉴의 `GetCancelButton`이 돌려주는 버튼(조작 안내의 `Back`)은 취소다. 일시 정지 키와 B로 닫거나 돌아갈 때는 `UBFPauseScreenWidget`이 취소를 낸다.
    - 열기: 일시 정지 메뉴는 `ABFHUD::TryOpenPauseMenu`가 올린 뒤에, 결과 메뉴는 안내 문구 띠가 나타나기 시작할 때(`UBFResultMenuViewModel::OnPromptStarted`) 낸다. 결과 메뉴가 일시 정지를 닫고 열리는 프레임에는 두 메뉴의 열기 소리가 하나씩 난다.
    - 재생: `SpawnSound2D`를 맵 전환에도 남게 부른다. UI 소리라 멈춘 게임에서도 난다. Slate의 소리와 `PlaySound2D`는 맵을 열 때 엔진이 멈춘다.
    - 맵 열기: `ABFMenuHUD::CloseAndOpenMap`은 화면이 이미 검어도 0.1초(`OpenMapDelaySeconds`)가 지난 뒤에 맵을 연다. 소리는 오디오 갱신을 두세 번 거쳐야 시작하고, 맵 로드는 갱신을 막는다. 바로 열면 확인 소리가 로드가 끝난 뒤에 난다. 에디터의 첫 `Start`에서 1.2초 늦었다. 기다리는 동안 누름과 마우스 이동은 Slate 입력 전처리기가 막는다. 막지 않으면 남아 있는 메뉴의 다른 버튼이 동작한다. 일시 정지 메뉴는 맵을 열기 직전(`HandleMapOpening`)까지 열려 있고 게임도 멈춰 있다. 뗌은 지나가므로, `Return to Title`을 고를 때 누르고 있던 일시 정지 키와 B는 떼도 동작하지 않게 한다(`UBFPauseScreenWidget::DisarmActions`).
12. 승리 띠와 사망 띠는 소리를 하나씩 갖는다(Q-024). 소리와 음량(`Sound`, `SoundVolume`), 줄여 끄는 시간(`SoundFadeOutSeconds`)은 `DA_ResultScreen`에 있다. 쓰러짐, 무릎, 목소리는 `GC_Player_Death`와 `AM_Player_Death`가 따로 낸다.
    - 시작: 띠를 시작할 때 소리를 예약하고(`bResultSoundDue`), 띠가 보이는 첫 HUD 틱에 `ABFHUD::PlayResultSound`가 한 번 낸다. 메뉴 소리처럼 `SpawnSound2D`를 맵 전환에도 남게 부른다. UI 소리라 일시 정지 중에도 이어진다.
    - 줄여 끄기: `ABFHUD::FadeOutResultSound`가 남은 소리를 줄인다. 새 결과(`StartResult`), 재도전(`HandleRetryStarted`), `Return to Title`(`HandleTitleRequested`), `EndPlay`가 부른다. 이미 줄이고 있으면 아무것도 하지 않는다. PIE나 게임이 끝날 때만 바로 끊는다. 엔진은 맵을 열기 전에 HUD를 `Destroyed` 이유로 지우므로, 이 이유에서 끊으면 줄임이 잘린다.
    - 맵 전환: 오디오 갱신이 줄임을 진행하고 맵 로드는 갱신을 막는다. 로드 동안 음량이 머물다가 로드 뒤 남은 시간을 따라잡는다. 지금 값에서는 줄임(0.5초)이 화면이 닫히는 동안(0.6초) 끝난다. 게임 스레드가 남은 줄임 시간보다 오래 멈추면 그 뒤 첫 갱신에서 소리가 바로 꺼진다(2026-12-21, PIE 녹음).
13. 싸움은 여는 막에서 열린다(Q-075). `UBFBlackCoverWidget`은 화면을 덮는 검은 그림 하나다. 여는 막은 HUD와 결과 띠를 덮고 메뉴는 덮지 않는다. 입력을 받지 않는다.
    - 덮기: `ABFHUD::CoverOpening`이 덮는다. `BeginPlay`(첫 시작)와 `HandleRetryStarted`(재도전 셋)가 부른다. 시간 `OpeningBlackSeconds`와 `OpeningFadeSeconds`는 `DA_ResultScreen`에 있다.
    - 열기: 위젯이 자기 틱으로 연다. HUD 틱은 일시 정지에서 서지만 위젯 틱은 서지 않아서 화면이 검은 채로 남지 않는다. 한 프레임을 1/30초까지만 세므로 맵을 읽은 직후의 긴 프레임이 페이드를 삼키지 않는다.
    - 인트로와 겹칠 때: 인트로가 어두워지는 동안(`BFIntroRules::IsDark`) 막을 멈춘다. 막이 계속 걷히면 두 어둠 사이로 화면이 잠깐 밝아진다. 타이틀로 가려고 화면을 닫는 동안에도 같은 까닭으로 멈춘다(`UpdateOpeningHold`).
    - 결과 메뉴의 `BlackoutImage`는 다시 쓰지 않는다. 메뉴 위젯 안에 있고, 메뉴는 입력을 게임에 돌려주려고 재도전과 함께 닫힌다.
    - 드래곤의 자세: `AM_Dragon_Stand`의 블렌드 인은 0이다. 재도전은 앞 몽타주를 바로 끊으므로 블렌드가 있으면 바탕 포즈인 선 자세가 섞인다.
14. 맵을 넘어갈 때는 화면을 검게 닫고 나서 연다(Q-104). 타이틀의 `Start`, 일시 정지와 결과 메뉴의 `Return to Title`이 모두 `ABFMenuHUD::CloseAndOpenMap`을 쓴다. 막(`GetMapCover`)은 메뉴까지 덮는다.
    - 닫기: 지금 어둠에서 시작해 검어지기만 한다(`BFBlackCoverRules::GetClosingDarkness`). 막의 틱이 아니라 HUD의 코어 티커가 실제 시간으로 움직인다. 일시 정지에서도 돌고, 그리지 않는 창(최소화, `-nullrhi`)에서도 맵이 열린다.
    - 맵을 여는 때: 완전히 검은 프레임을 그린 다음 틱이다(`BFBlackCoverRules::CanOpenMap`). 맵을 읽는 동안 엔진은 새 프레임을 화면에 내지 않아 마지막 프레임이 남는다. 그 프레임이 검어야 한다. 엔진은 맵을 닫으며 위젯을 뷰포트에서 빼지만 그 화면은 나오지 않는다. 새 맵의 HUD가 `BeginPlay`에서 막을 다시 덮으므로 첫 프레임부터 검다. 그래서 로딩 화면 모듈이 필요 없다(2026-12-26, `-game` 녹화의 프레임으로 확인).
    - 타이틀 열기: `ABFTitleHUD`가 같은 막으로 검은 화면에서 연다. 여는 도중에 `Start`를 고르면 그때의 어둠에서 다시 닫는다.
    - 값: 닫는 시간은 떠나는 화면의 에셋에 있다. 타이틀은 `DA_TitleScreen`, 싸움은 `DA_ResultScreen`의 `ClosingFadeSeconds`다. 타이틀을 여는 시간은 `DA_TitleScreen`의 `OpeningFadeSeconds`다. 조립 스크립트는 닫는 시간을 상수 하나로 함께 쓴다.

### 전투 음악

싸움이 시작되면 곡을 처음부터 틀고 끝날 때까지 되풀이한다(Q-082). `ABFGameMode`의 `UBFMusicComponent`가 맡고, 값은 모두 `DA_BattleMusic`에 있다.

1. 싸움의 시작은 `UBFFightFlowSubsystem::HasFightBegun` 하나로 정한다. 보스가 깨어났고 인트로가 싸움을 붙잡고 있지 않으면 참이다. 보스 HP 바와 음악이 같은 함수를 읽어 같은 프레임에 시작한다.
2. 컴포넌트는 매 틱 상태를 모으고 `BFMusicRules::Decide`가 신호(`EBFMusicCue`)를 정한다. 일시 정지 중에도 돈다. 처치, 재도전, 싸움을 떠남(`OnFightLeft`)은 이벤트로도 받아 같은 프레임에 반응한다. 재도전은 한 호출 안에서 끝나 틱만으로는 놓친다.
3. 신호마다의 동작은 다음과 같다.

| 신호 | 때 | 음악 |
|---|---|---|
| `Play` | 싸우는 중, 타이틀 화면 | 곡의 처음부터. `FadeInSeconds` 동안 커진다(전투는 0초) |
| `PlayPaused` | 일시 정지 | 이어지고 `PausedShare`만큼 작아진다 |
| `Victory` | 처치 | `VictoryFadeSeconds` 동안 줄어 끝난다 |
| `Death` | 사망 | `DeathFadeSeconds` 동안 줄어 끝난다 |
| `None` | 싸움 없음, 재도전, 다른 맵으로 감 | `LeaveFadeSeconds` 동안 줄어 끝난다 |

4. 처치와 사망의 줄임은 띠의 소리(`DA_ResultScreen`의 `DelaySeconds`)보다 짧아야 한다. 처치 뒤 줄어드는 동안 죽으면 그때부터 `DeathFadeSeconds`로 다시 줄인다. `UAudioComponent::FadeOut`은 두 번째 줄임을 무시하므로 `AdjustVolume`을 쓴다. 연기 테스트가 지킨다.
5. `LeaveFadeSeconds`의 줄임은 맵을 읽는 동안에도 이어진다. 게임 인스턴스가 소리가 끝날 때까지 오디오 컴포넌트를 쥔다. 쥐지 않으면 맵을 읽는 도중의 가비지 컬렉션이 소리를 끊는다(Q-082, Q-084에서 녹음으로 확인했다). 전투의 값은 타이틀 맵을 열기까지의 시간(`DA_ResultScreen`의 `ClosingFadeSeconds`)과 재도전의 검은 화면(`OpeningBlackSeconds`)보다 길 수 없다. 타이틀 맵이 열리면 타이틀 음악이 시작한다. 줄임 시간의 상한은 모두 `BossFight.Music.EndsInTime`이 지킨다.
6. MetaSound `MS_Music`이 곡을 되풀이하고 크기를 바꾼다. 곡, 되풀이 구간, 크기는 입력으로 받으므로 다른 곡은 데이터 에셋만 더하면 된다. 크기를 오디오 스레드에서 바꾸므로 맵을 읽는 동안에도 줄어들고, 맵이 열린 직후의 긴 프레임에도 고르게 커진다. 오디오 컴포넌트의 페이드는 맵을 읽는 동안 멈추고, 긴 프레임만큼 건너뛴다.
7. 웨이브 플레이어는 파일 끝의 한 표본 앞에서 되풀이한다. 그래서 되풀이 시작도 한 표본 앞에 둔다. 까닭은 `SourceArt/Authoring/Music/build_music.py`에 적혀 있다. 이 스크립트가 전투와 타이틀의 음악 에셋을 만들고 `BP_GameMode`와 `BP_TitleHUD`에 데이터 에셋을 잇는다.

### 타이틀 화면

게임은 `Maps/Title/Title`에서 시작한다(`DefaultEngine.ini`의 `GameDefaultMap`). 화면은 단색 검은 바탕에 로고 그림 `T_UI_Title_Logo`와 버튼 `Start`, `Quit`만 둔다(Q-016, 2026-12-21). `Start`는 Arena를 열고 `Quit`은 게임을 끝낸다(Q-006, 2026-12-19). 에디터 시작 맵(`EditorStartupMap`)은 Sandbox 그대로다.

1. Title 맵의 게임 모드는 `BP_TitleGameMode`(`ABFTitleGameMode`)다. 기본 폰과 관전자 폰이 없고 `PlayerCanRestart`가 거짓이라 플레이어 캐릭터가 생기지 않는다. HUD 클래스는 `BP_TitleHUD`(`ABFTitleHUD`)다. 엔진은 늘 HUD 액터를 하나 만들지만 게임 HUD(`ABFHUD`, `WBP_PlayerHUD`)는 생기지 않는다.
2. `ABFTitleHUD`는 기반 클래스가 만든 메뉴 층에 타이틀 화면(`UBFTitleScreenWidget`)을 올린다. 화면은 Menu 입력이고 첫 포커스는 `Start`다.
3. 위젯은 ViewModel(`UBFTitleScreenViewModel`)의 버튼 문구만 바인딩으로 받는다. 게임 이름은 글자 대신 로고 그림으로 보인다. ViewModel의 이름은 HUD 로그에만 쓴다. 버튼을 누르면 ViewModel의 `RequestStart`나 `RequestQuit`이 델리게이트를 내고, HUD가 듣는다. `Start`는 `UBFTitleSettings::FightMap`을 `ABFMenuHUD::CloseAndOpenMap`으로 열고, `Quit`은 `UKismetSystemLibrary::QuitGame`을 부른다.
    - 엔진이 패키지에 든 목록의 PSO를 아직 만들고 있으면 `Start`는 맵을 바로 열지 않는다(Q-175). 타이틀이 그대로 움직이고 버튼 문구가 `ShaderPrepLabel`과 진행률로 바뀐다. 남은 수가 0이 되거나 `MaxShaderPrepSeconds`가 지나면 연다. 판단은 `BFShaderPrepRules`에 있다. 남은 수(`FShaderPipelineCache::NumPrecompilesRemaining`)는 둘을 더한 것이다. 하나는 목록에서 아직 만들지 않은 PSO다. 목록은 프리캐싱 줄에 서지 않고(`r.ShaderPipelineCache.UsePrecachingThreadPool=0`) 파일 캐시의 작업 수로 센다. 다른 하나는 프리캐싱의 요청 가운데 우선순위가 높은 것이다(`r.PSOPrecaching.MinPriorityForActivePrecacheRequests=2`). 엔진이 켤 때 만드는 글로벌 컴퓨트 PSO 수천 개는 우선순위가 낮아 세지 않는다. 대부분 싸움에 쓰이지 않는다. 두 값은 `DefaultEngine.ini`의 `[SystemSettings]`에 있다. 기다림이 끝나면 버튼 문구를 되돌린다. 기다리는 동안 `Quit`은 듣고, 다시 누른 `Start`는 듣지 않는다. 만들 목록은 [testing.md](../developing/code-standards/testing.md)의 "PSO 목록"에 있다.
4. 이름, 버튼 문구, 여는 맵, 화면을 열고 닫는 시간은 `UBFTitleSettings` 데이터 에셋 `DA_TitleScreen`(`ABFTitleHUD::TitleSettings`)에 있다. 버튼에 박힌 미리보기 값(`BUTTON`)은 데이터 에셋과 다르다.
5. 위젯 트리, 바인딩, 버튼 스타일, 데이터 에셋, HUD와 게임 모드 블루프린트, Title 맵은 `SourceArt/Authoring/UI/build_title_screen.py`가 만든다. 바탕은 그림 없는 검은 이미지(`Image_Black`)다. 그림은 생성한 로고 `T_UI_Title_Logo`와 키트의 버튼 빛 `MI_UI_Title_ActiveLightPulse`만 쓴다. 키트의 타이틀 배경과 장식 그림은 쓰지 않는다. 에셋은 `UI/Title/`과 `Maps/Title/`에 있다.
6. 배치는 다음과 같다(Q-019, 2026-12-21). 로고는 화면 폭의 85%이고 중심은 화면 높이의 43%다. 메뉴는 로고 바로 아래에 EB Garamond 20pt로 촘촘히 선다. 선택된 버튼은 키트의 빛 띠 위에 밝은 글자로, 나머지는 어두운 글자로 그린다. 글자색은 버튼 스타일 `BP_TitleButtonStyle`의 텍스트 스타일(`BP_TitleTextStyle_Normal`, `BP_TitleTextStyle_Focus`)이 정하고, `UBFTextButton`이 현재 텍스트 스타일을 라벨에 적용한다.
7. 음악은 `ABFTitleHUD`의 `UBFMusicComponent`가 튼다(Q-084). 전투 음악과 같은 부품이고 위 "전투 음악"에 있다. 값은 `DA_TitleMusic`에 있다. 첫 틱에 곡의 처음부터 0.5초 동안 커진다. 화면이 다 열릴 때(0.6초) 음악도 다 올라와 있다. `Start`를 고르면 `Leave`를 불러 화면이 닫히는 시간(0.6초)과 같은 시간 동안 줄인다(Q-104).

### Flask

1. `UBFFlaskAbility`는 `InputTag.Flask`(`IA_Flask`, R, 게임패드 X, 키는 `Gamepad_FaceButton_Left`)로 발동한다. 공용 선입력 버퍼에 보관한다. 충전이 0이면 비용 검사에서 실패해 아무 일도 없다.
2. 공격, 구르기, 백스텝, 가드 피격, Guard Break, 피격 반응, 사망 중에는 시작하지 않는다. 공격, 구르기, 백스텝 몽타주의 `State.CancelWindow.Flask`(이동 캔슬 타이밍과 같은 구간)가 열려 있으면 시작한다(`BFFlaskRules::CanStartFlask`). 피격 반응은 `UBFGameplayAbility`의 기본 규칙이 막는다. 가드 중에 누르면 가드를 취소하고 마신다.
3. 켜져 있는 동안 `State.Recovering`을 붙인다. `AM_Player_Flask`(2.5초)를 `UpperBody` 슬롯에서 재생한다(블렌드 인 0.25초). 재생은 태스크의 직접 재생(`UBFAbilityTask_PlayMontageWithWindows::PlayMontageWithBlendSettings`)이다. 이어 마시기와 새로 마시기는 앞 태스크를 끝내고 새 태스크를 만든다. 회복과 이어 마시기 판단의 노티파이는 지금 태스크의 인스턴스 ID로 거른다. 끝까지 마시면 블렌드 아웃 0.9초를 클립 끝 0.25초 전인 2.25초에 시작한다. 블렌드 아웃은 커브 `Curve_Player_FlaskBlendOut`을 따른다. 커브는 정지에서 출발해 시간의 1/3쯤에 가장 빠르고 천천히 멈춘다. 이동, 공격, 가드, 구르기, 피격으로 끊기면 어빌리티의 `CancelBlendOut`(에르미트 0.5초)으로 멈춘다. 몽타주 구간은 `State.WeaponHidden`(0~2.15초), `State.FlaskVisible`(0.27~2.15초, `FLASK_SHOW_SECONDS`~`FLASK_HIDE_SECONDS`), `State.InputWindow.Flask`(0.60~2.15초), `State.CancelWindow.Flask`(2.15초~끝), 노티파이 `FlaskChainOpen`(1.75초), 공격·가드 캔슬 타이밍(1.65초~끝), 이동 캔슬 타이밍(2.15초~끝)이다. 병은 오른손이 오른쪽 허리 뒤에 멈추는 0.27초에 나타난다. 넣는 동작(1.65초 뒤)에는 상체 전체(`spine_01`과 그 아래, 상체 레이어의 뿌리)가 클립 자신의 꺼냄을 거꾸로 따라간다. 오른손은 꺼냄 경로를 `thigh_r` 기준으로 거꾸로 따라가 2.15초에 꺼낸 자리로 돌아간다. 2.15초 뒤에는 꺼냄을 거꾸로 돌리지 않고, 상체가 그 자세에서 이동 자세(`AS_Player_Idle` 첫 프레임)로 클립 끝(2.5초)까지 옮겨 간다. `spine_01`은 컴포넌트 회전을 이동 자세에 맞춰서, 서 있을 때 블렌드 아웃이 옮길 것이 거의 없다. 두 관절 IK(`upperarm_r`, `lowerarm_r`)가 손을 두고, 손의 방향은 컴포넌트 공간에서 돌며, 나머지 상체 본은 로컬 회전을 섞는다. 굽기는 한 번 저장한 클립의 재생 포즈에서 하고, 이동 키는 빌드가 쓴 값을 다시 쓴다. 읽은 포즈는 키가 아니다(스켈레톤이 `weapon_r`을 키의 1/6로 재생한다). 두 번째 저장 뒤의 검사(`_stow_guard`)가 1.65초까지 모든 트랙이 굽기 전과 같은지, 모든 시각에 뼈 길이와 스케일이 그대로인지 확인하고, 어긋나면 빌드를 멈춘다. 곡선은 ADR 0014의 키 파일 `SourceArt/Authoring/PlayerAbilities/stow_keys.py`에 있고 `build_player_flask.py`가 반전 단계 뒤에 굽는다. 본의 부모는 클립의 포즈에서 읽는다(`SK_DarkKnight`에는 스켈레톤의 보정 본 71개가 없다). 이동 캔슬 시각(`MOVE_OPEN_SECONDS`)과 칼 시각(`WEAPON_REVEAL_SECONDS`)은 따로 둔 값이다.
4. 회복은 몽타주의 `FlaskHeal` 노티파이(1.0초)에서 한다. 노티파이 위치는 어빌리티가 몽타주에서 읽는다(`HealNotifyName`, `ChainRewindNotifyName`, `ChainOpenNotifyName`, `ChainMotionJoinNotifyName`, `ChainMotionLeaveNotifyName`). `GE_Player_FlaskCharge`(충전 −1)와 `GE_Player_FlaskHeal`(HP += MaxHP × 0.4)을 건다. 한 번 마실 때 한 번만 회복한다(`BFFlaskRules::ShouldHeal`).
5. 다시 누르기는 공용 선입력 버퍼가 맡는다. 어빌리티의 `InputWindowTag`는 `State.InputWindow.Flask`, `InputCancelWindowTag`는 `State.CancelWindow.Flask`다. 입력 구간 안의 누름은 유효 시간(0.35초)으로 만료하지 않고 보관된다. 그 전의 누름은 0.35초 뒤에 만료한다. 입력 구간은 되감는 위치(`CHAIN_REWIND_SECONDS`, 0.60초)에서 연다. 더 늦게 열면 이어 마신 직후의 누름이 만료해 회복이 빠진다.
   - 이어 마시기는 `FlaskChainOpen` 노티파이(1.75초)에서만 일어난다. 노티파이에서 어빌리티가 버퍼에 보관된 Flask 누름을 가져온다(`UBFAbilitySystemComponent::TakeInputHeldForCancelWindow`). 몽타주 노티파이는 분기점이라 프레임이 길어도 그 위치에서 울린다(10fps 포함). 그래서 이어 마시기의 경계는 1.75초 하나다. 공격과 가드로 끊는 때(`ACTION_OPEN_SECONDS`, 1.65초)와는 따로 둔 값이다. 그 전에 보관된 누름은 이어 마시고, 그 뒤에 누른 것은 어느 시각이든 보관되었다가 2.15초에 새로 마신다.
   - 2.15초에 `State.CancelWindow.Flask`가 열리면 버퍼가 보관된 누름을 실행하고 ASC가 켜져 있는 어빌리티에 `InputPressed`를 보낸다.
   - 어빌리티는 몽타주 위치에서 병이 손에 있는지 읽는다(`IsFlaskInHand`: 그 위치에 `State.FlaskVisible` 구간이 열려 있는가). 2.15초에는 캔슬 타이밍의 시작이 `State.FlaskVisible`의 끝보다 한 프레임 먼저 올 수 있어서 태그 대신 위치를 읽는다.
   - 결정은 `BFFlaskRules::DecideFlaskPress`다. 충전이 없으면 거절한다. 병이 손에 있고 1.75초 전에 보관된 누름이면 이어 마신다. 병이 손에 있는데 보관된 누름이 아니면 거절한다(구간 설계상 일어나지 않는다). 이어 마시기는 몽타주를 `FlaskChainRewind` 노티파이(0.60초) 위치에서 관성 블렌드(`ChainBlendIn`, 0.2초)로 다시 재생하고 1.0초 노티파이에서 회복한다. 노티파이는 프레임 도중에 울리고 새 재생은 같은 프레임에 한 프레임만큼 진행되므로, 시작 위치를 그 프레임에서 앞 재생이 노티파이까지 쓴 시간만큼 당긴다. 당긴 시작 위치는 입력 구간이 열리기 전일 수 있다. 그래서 어빌리티가 되감는 위치에서 열려 있는 구간을 이어 마신 그 프레임에 연다(`OpenMontageWindowsAt`). 회복 간격은 프레임 길이와 상관없이 1.15초다. 엔진은 몽타주의 무게를 진행보다 먼저 갱신해서, 노티파이에서 시작한 재생은 그 프레임에 무게 0으로 포즈에서 빠진다(`UAnimInstance::UpdateMontageEvaluationData`). 그러면 `UpperBody` 슬롯이 그 프레임에 아래 포즈를 내 팔이 내려온다. 어빌리티가 새 재생에 그 프레임의 무게 갱신을 해 준다(`FAnimMontageInstance::UpdateWeight`).
   - 이어 마시는 동안의 자세는 따로 만든 클립 `AS_Player_Potion_Chain_01`이 낸다. 몽타주는 두 클립을 같은 시각으로 두 슬롯에서 재생한다. 그래서 회복, 구간, 되감기의 시각은 클립과 상관없다.
     - 마시는 클립만으로 이으면 넣는 동작(손이 420cm/s로 내려감)에서 꺼내는 동작(손이 올라감)으로 바로 넘어간다. 관성 블렌드는 목표를 지나가는 쪽의 속도를 버리므로 손이 한두 프레임에 되돌아선다(Q-080에서 잼).
     - 이어 마시는 클립은 0.60~1.75초가 한 바퀴다. 1.75초와 0.60초의 자세와 속도가 같아서 되감아도 이을 것이 없다. 곡선은 ADR 0014의 키 파일 `SourceArt/Authoring/PlayerAbilities/chain_keys.py`에 있고 `build_player_flask.py`의 `_build_chain_clip`이 굽는다. 병은 입 근처에 머물고 고개가 삼킨다. 팔의 자세는 마시는 클립이 입에서 내려오는 길의 앞 7cm쯤만 쓴다(키 파일의 `lower`). 가슴과 고개가 함께 움직이므로 손이 실제로 오가는 거리는 24cm쯤이다. 마실 때는 병 입구가 마시는 클립에서 투구 앞에 멈춘 자리에 머문다(두 관절 IK). 모금 사이에 고개를 숙여도 병은 입구 쪽이 아래로 6° 넘게 기울어 있고, 입구가 조금 물러나(키 파일의 `away`) 투구와의 틈을 지킨다. 뼈 길이는 `SK_DarkKnight`로 읽는다.
     - 어느 클립을 보일지는 `BFFlaskRules::ShouldShowChainMotion`이 정한다. 이어 마신 뒤에는 이어 마시는 클립이다. 처음 마실 때는 보관된 누름이 있고 병이 입에 닿은 뒤(노티파이 `FlaskChainMotionJoin`, 1.20초)부터다. 다음 누름이 없으면 병을 내리기 전(`FlaskChainMotionLeave`, 1.20초)에 마시는 클립으로 돌아가 병을 넣는다. 두 시각은 키 파일에 있고 지금은 같다. 손이 멈추는 때라서 전이가 정지에서 출발한다. 한 번만 마시면 마시는 클립만 보인다.
     - 끊기면 블렌드 아웃이 끝날 때까지 끊긴 클립에 머문다(`UBFPlayerAnimInstance::UpdateFlaskMotion`).
   - 병이 손에 없으면(넣는 중에 누른 누름이 2.15초에 실행되면) 몽타주를 처음부터 다시 재생한다(꺼냄부터 새로 마신다).
   - 보관된 Flask 누름이 있으면 이동 입력으로 끝내지 않는다(`ABFPlayerCharacter::IsFlaskPressQueued`, `BFInputBufferRules::IsHeldForCancelWindow`).
6. 구르기와 백스텝은 언제든 Flask를 취소한다. 맞으면 피격 반응이 Flask를 취소한다. 회복 전이면 HP도 충전도 변하지 않는다. 공격과 가드로는 1.65초 전에 끊을 수 없다. 1.65~2.15초에는 이동 입력을 쥔 채로도 공격과 가드가 바로 나간다. Flask와 가드는 나중에 누른 쪽이 이긴다. 쥐고 있던 가드(`ABFPlayerCharacter::UpdateGuardRequest`)는 그 뒤에 누른 Flask가 보관되어 있으면 이어 마실 때까지 기다린다(`BFGuardRules::ShouldRaiseHeldGuard`). 보관된 Flask는 그 뒤에 가드를 누르는 순간 버려진다.
   - 마시는 소리와 회복 연출은 큐 둘이다(Q-090). `GC_Player_Flask_Drink`는 몽타주의 `FlaskDrinkSfx` 구간이 켜고 끈다. 끊기면 구간이 닫히고 소리가 짧게 줄어들며 멈춘다. `GC_Player_Flask_Heal`은 `UBFFlaskAbility::Heal`이 HP를 채운 자리에서 실행하고, 이펙트와 소리를 함께 낸다. HP가 가득 차 있어도 난다. 큐 배치에는 오프셋이 없어서 `DA_Player_Flask`의 `HealCueHeight`가 캡슐 중심에서의 높이를 정한다. 메시가 아니라 캡슐에 붙어서 몸을 젖혀도 이펙트가 선다. 소리 파일, 크기, 시각은 `build_player_flask_cues.py`에 있다.
7. 캐릭터는 `State.WeaponHidden`의 태그 이벤트로 검 메시의 `SetVisibility`를 바꾼다. 소켓과 판정 구성은 그대로다. 몽타주가 끊기면 구간 태그가 지워져 검이 바로 보인다.
   - Flask 병도 같은 결이다. 캐릭터의 `FlaskMesh`(스태틱 메시 컴포넌트, 충돌 없음)는 `State.FlaskVisible`이 열려 있는 동안만 보인다. 끊기면 태스크가 그 인스턴스의 구간을 닫아서 검이 나타나는 그 프레임에 병이 사라진다. 이어 마시기는 같은 프레임 안에서 구간을 닫고 다시 열어 화면에서는 계속 보인다. 다시 서면 숨긴다.
   - 메시, 소켓 이름, 머티리얼은 `UBFFlaskDefinition` 데이터 에셋 `DA_Player_Flask`가 정한다. 캐릭터의 `FlaskDefinition`이 가리킨다. `BeginPlay`에서 병을 소켓에 붙이고 찬 병 머티리얼을 슬롯 이름별로 넣는다. `SetFlaskFilled(false)`는 빈 병 머티리얼로 바꾼다. 지금은 부르는 곳이 없다(빈 Flask 동작은 worklist PL-06).
   - 소켓 `flask_r`은 `SK_DarkKnight`의 `weapon_r` 본(손 `hand_r` 아래, 클립이 쥐는 손으로 움직인다)에 있다. 위치는 병을 감싼 손 모양과 함께 정했다. 손 모양은 키 파일 `SourceArt/Authoring/PlayerAbilities/grip_keys.py`에 있고 둘은 짝이다. 손과 병, 투구와 병 사이의 틈은 `measure_player_flask_fit.py`가 잰다(Q-154). `build_player_flask_bottle.py`는 소켓을 처음 만들 때와 옛 병의 값이 남아 있을 때만 변환을 쓴다. 그 뒤에 손으로 맞춘 값은 지킨다.
   - 병은 슬롯이 셋이다. `Flask_Scale`은 비늘과 입구 테두리(`M_Player_Flask_Scale`, 빠진 비늘 틈이 빛난다), `Flask_Glass`는 탁한 몸통(`M_Player_Flask_Glass`), `Flask_Liquid`는 입구에서 보이는 내용물의 겉면(`M_Player_Flask_Contents`, Unlit)이다. 몸통은 불투명하다. 반투명으로 만들면 어두운 곳에서 유리의 겉면이 사라지고 내용물만 떠 보인다. 내용물의 빛은 텍스처에 구워 두었고, 보는 각도가 기울수록 어두워져 병의 가장자리는 갈색 유리로 남는다. 빈 병은 같은 머티리얼에서 빛을 끄고, 내용물을 숨기는 마스크 머티리얼(`M_Player_Flask_ContentsHidden`)을 쓴다. 프로젝트는 Substrate를 켜서 레거시 셰이딩 모델은 Substrate 변환을 거친다.
   - 모델은 `make_player_flask_bottle.py`가 Blender에서 만든다. 윤곽과 앞면 비늘의 자리는 시안 그림(저장소 밖의 `Private/SourceArt/Generated/PlayerFlaskBottle/concept/`)에서 읽는다. 병을 손에 맞춰 깎지 않는다. 병 머티리얼을 다시 만들면 카메라 페이드가 빠지므로 `build_player_camera_fade.py`의 `fade_player_flask`를 이어서 돌린다.
8. 마시는 동안 걷는다. `BFFlaskRules::ShouldForceWalk`(가드 또는 `State.Recovering`)가 참이면 `SelectMaxWalkSpeed`가 걷기 속도(150cm/s)를 고른다. 질주 입력은 `State.CancelWindow.Move` 전까지 버린다. 이동 입력이 있으면 2.15초의 이동 캔슬 타이밍에 Flask가 끝난다(공격과 같은 규칙).
9. 클립 `AS_Player_Potion_01`은 Fab 클립 `UE5_SSH_Potion_01_Seq`를 복제해 스켈레톤을 바꾸고 루트모션을 끈 뒤, 미러 데이터 테이블 `MDT_Player_DarkKnight`로 좌우를 반전해 구웠다. 표는 `_l`/`_r` 짝과 함께 미러 평면 위의 본(루트, 골반, 척추, 목, 머리)을 자기 자신으로 넣는다. 행이 없는 본은 엔진이 반전하지 않는다. 반전 뒤 `weapon_r` 트랙은 원본 키로 되돌린다. 스켈레톤을 바꿀 때 이동 키가 바뀐 손 트랙은 반전 뒤 원본 짝 본의 이동 키를 X 반사해 다시 쓴다. 원본은 왼손으로 마신다. 마지막으로 오른손과 오른팔을 병에 맞춘다(`_fit_bottle`, Q-154). 병이 손에 있는 동안 손가락이 병을 감싸고, 마시는 동안 두 관절 IK가 병 입구의 아래 끝을 아랫입술 높이에, 투구에서 약 2cm 앞에 둔다. 손목이 병을 눕힌다. 손 모양, 시각, 손목이 눕히는 각도(`MOUTH_UP`), 아래 끝의 높이(`LOWER_EDGE`), 거리(`RIM_GAP`)는 `grip_keys.py`에 있다. 이어 마시는 클립은 이 결과에서 시작하므로, 병의 크기나 소켓을 바꾸면 두 클립을 다시 만든다. 만드는 스크립트는 `SourceArt/Authoring/PlayerAbilities/build_player_flask.py`다.

### 개발자 오버레이

`UBFDebugOverlaySubsystem`(`Debug/`)이 게임과 PIE 월드마다 하나 생긴다. 상태를 읽기만 하고 전투 코드와 판정 코드에는 그리기 호출이 없다. 디버그 그리기와 캔버스 글자로 그린다.

| 콘솔 변수 | 읽는 것 | 그리는 것 |
|---|---|---|
| `bf.Overlay.Sweeps` | 플레이어 `UBFHitSweepComponent`의 `LastHitWindowSweeps` | 스윕마다 끝 위치의 캡슐, 시작점과 끝점을 잇는 선, 맞은 지점. 맞은 스윕은 초록이다. 맞지 않은 스윕 중 그 프레임의 마지막 서브스텝은 빨강, 그 사이를 채운 서브스텝은 마젠타다. 맞은 스윕을 나중에 그려서 다른 색에 덮이지 않는다. 맞은 지점은 노랑이다 |
| `bf.Overlay.SweepThickness` | 실수 변수. 기본값 0.5 | `bf.Overlay.Sweeps`의 캡슐과 선의 굵기. 월드 단위(cm)다. 0이면 화면 1픽셀 선이다 |
| `bf.Overlay.HitSweepThicknessScale` | 실수 변수. 기본값 2 | 맞은 스윕의 굵기에 곱하는 배수다. 맞은 스윕은 `SweepThickness × 배수`로 그린다. `SweepThickness`가 0이면 맞은 스윕도 1픽셀 선이다 |
| `bf.Overlay.BossProjectiles` | 보스 `UBFBossProjectileComponent`의 `GetRecentSweeps` | 최근 0.5초의 날아가는 판정 스윕. 끝 위치의 구와 시작점과 끝점을 잇는 선. 맞은 스윕은 초록, 아닌 것은 빨강이다. 굵기는 `bf.Overlay.SweepThickness`와 배수를 따른다 |
| `bf.Overlay.EnemySweeps` | 적의 `UBFHitSweepComponent`와 `UBFBossProjectileComponent` | 이번 프레임에 적의 공격이 닿는 곳. 열린 판정 구간의 캡슐과 날아가는 판정의 구를 노랑으로 그린다 |
| `bf.Overlay.IFrames` | 플레이어 ASC의 `State.IFrames` | 태그가 붙어 있는 동안 플레이어 위치에 노란 구. 반지름은 콜리전 캡슐의 반높이와 반지름 중 큰 값이다 |
| `bf.Overlay.InputBuffer` | 플레이어 ASC의 보관 입력 | 입력 태그와 남은 유효 시간. 접수 구간의 면제를 받은 입력은 "캔슬까지"로 보인다 |
| `bf.Overlay.Windows` | 플레이어 ASC의 태그 | 캔슬 타이밍과 회피, Flask 입력 접수 구간이 열렸는지 |
| `bf.Overlay.Damage` | `IBFTargetable` 액터 ASC의 HP와 HP 변경 델리게이트 | 대상마다 HP, MaxHP, 마지막 피해 |

- 켜고 끄는 변수의 기본값은 모두 꺼짐이다. 모두 꺼져 있으면 아무것도 그리지 않는다.
- `bf.Overlay.Damage`를 끄면 대상의 HP 변경 델리게이트를 푼다.
- 마지막 피해는 HP를 바꾼 이펙트의 변화량이다. HP가 0일 때 맞아 HP가 그대로이면 값이 바뀌지 않을 수 있다.
- 디버그 그리기가 빠지는 구성(`ENABLE_DRAW_DEBUG`가 0)에서는 서브시스템을 만들지 않는다.

### 조정 패널

조정 패널은 게임을 실행한 채로 에셋의 값을 바꾸고 치트를 켜는 개발용 창이다. F6이나 콘솔 명령 `bf.Tuning`으로 연다. F7은 창을 띄운 채 조작을 게임과 패널 사이에서 옮긴다. 코드는 모듈 `BossFightTuning`에 있다. SlateIM으로 그리는 까닭은 [ADR 0035](../developing/decisions/0035-developer-tuning-panel-in-slateim-changes-assets-in-memory.md)에 있다.

| 부품 | 책임 |
|---|---|
| `BFTuningCatalog` | 플레이어, 보스, HUD, 게임 모드의 참조를 따라가며 에셋을 찾는다. 에셋의 프로퍼티를 값의 목록으로 만든다. 카메라 리그에서는 시야각, 붐의 X와 Z, 록온 구도의 Y만 넣는다. 플러그인의 클래스는 이름으로 찾는다 |
| `BFTuningNames` | 자주 쓰는 값 24개의 한국어 이름과 바꾼 값이 먹는 때 |
| `FBFTuningSession` | 값을 바꾸고 원래 값을 기억한다. 되돌리고 JSON으로 쓴다. 저장하는 동안에는 원래 값을 에셋에 넣어 둔다 |
| `BFTuningApply` | 에셋의 값을 복사해 둔 곳에 바꾼 값을 다시 넣는다. HP와 Stamina의 최대값, HUD 막대, 조준점, 전투 경계, 발밑 그늘, 무기, 방패가 그런 곳이다 |
| `FBFCameraViews`, `BFCameraViewRules` | 시야각을 견주는 세 판(63, 75, 90). 63은 저장된 값이다. 75와 90은 시야각과 함께 록온 리그의 붐과 구도를 Q-119 전의 값으로 되돌린다. 위치 지연은 그대로다. 0.6초에 걸쳐 바꾼다. 패널의 "시야각" 줄과 콘솔 명령 `bf.Tuning.View 63\|75\|90`이 같은 함수를 부른다(Q-111, Q-119) |
| `UBFCheatSubsystem` | 치트와 공격 반복. 콘솔 명령 `bf.Cheat.*`와 패널이 같은 함수를 부른다 |
| `UBFFightBotSubsystem`, `BFFightBotRules`, `FBFFightBotRecord` | 혼자 싸우는 봇. 명령줄에 `-BFFightBot`이 있을 때만 생긴다. 플레이어의 입력 길로 싸우고 기록을 쓴다. 쓰는 법은 [testing.md](../developing/code-standards/testing.md)의 "혼자 싸우는 봇"에 있다 |
| `BFSoundSwitches`, `UBFSoundSwitchSubsystem` | 스피커, BGM, SFX 스위치. 아래 "소리 스위치"에 있다 |
| `FBFTuningInput` | 패널이 조작을 쥔 동안 커서를 내고 플레이어 캐릭터의 입력을 막는다 |
| `FBFTuningPanel`, `BFTuningWidgets` | 화면. 값의 목록과 되돌리기는 화면을 모른다 |

- 게임 모듈은 패널을 모른다. `BossFightTuning`이 `BossFight`를 참조하고 반대로는 참조하지 않는다.
- Shipping 빌드에서 패널과 치트, `BossFightTuning`은 빠진다. 엔진의 `SlateIM` 모듈은 남는다. RigVM이 GameplayInsights를, GameplayInsights가 SlateIM을 조건 없이 켜기 때문이다.
- 월드가 끝나면 바꾼 값을 모두 되돌린다.
- 에셋의 값을 새 곳에 복사해 두는 코드를 쓰면 `BFTuningApply`에 다시 넣는 코드를 더한다.
- 꽂은 값은 `Saved/Tuning/Pins.txt`에, 내보낸 JSON은 `Saved/Tuning/`에 남는다. JSON을 원본에 옮기는 법은 [assets.md](../developing/code-standards/assets.md)의 "조정 패널의 JSON"에 있다.
- 에디터 빌드와 Development 패키지에 들어간다. Shipping에는 들어가지 않는다.

#### 소리 스위치

스위치의 상태는 콘솔 변수에 있다(Q-095). 패널의 `소리` 줄에 단추 셋이 있고, 매 프레임 같은 변수를 읽고 쓴다. 콘솔에서 바꾸면 열린 패널에도 바로 보인다. 단추의 도구 설명에 지금 상태가 글로 나온다.

| 스위치 | 상태 | 끄면 |
|---|---|---|
| `bf.Sound.Speaker` | 엔진의 `au.MuteAudio`(값이 반대다) | PC의 스피커만 조용하다. 게임의 소리와 녹음은 그대로다 |
| `bf.Sound.BGM` | 같은 이름의 변수 | 사운드 클래스 `SC_Music`의 소리가 들리지 않는다. 곡은 계속 나아가고, 다시 켜면 그 자리부터 들린다 |
| `bf.Sound.SFX` | 같은 이름의 변수 | 사운드 클래스가 없는 소리가 들리지 않는다. 음악 말고 모든 소리다 |

- 게임 음악은 `MS_Music` 하나가 낸다. 그 클래스가 `SC_Music`이다. 다른 소리에는 클래스를 넣지 않는다. 음악을 내는 새 소리를 만들면 `SC_Music`을 넣는다.
- `SC_Music`의 값은 엔진의 기본 클래스와 같다. 그래서 스위치가 없는 Shipping의 소리는 바뀌지 않는다.
- 실행 인자 `-BFSpeaker=`, `-BFBGM=`, `-BFSFX=`에 0이나 1을 붙이면 그 값으로 시작한다. 없으면 셋 다 켜져 있다. `Editor.ps1`과 `Run-Tests.ps1`이 이 인자를 붙인다.
- 게임 인스턴스가 끝나면 BGM과 SFX는 시작할 때의 값으로 돌아간다. 스피커는 바꾼 값으로 남는다.

## 데이터 에셋으로 두는 것

수치와 구성은 코드에 넣지 않는다. 형식은 각 스펙에서 정한다. 데이터 에셋으로 두는 것은 다음과 같다.

- 입력 액션과 입력 태그의 매핑
- 선입력 버퍼의 유효 시간
- 행동별 Stamina 소모와 회복 규칙
- 공격 정의가 담는 값
  - 몽타주, 몽타주 시작 위치, 재생 속도
  - 공격별 배율(데미지 이펙트의 `SetByCaller.AttackMultiplier`)
  - Stamina 소모
  - 무게(히트스톱과 셰이크의 세기)
  - 연계의 다음 공격(약공격 입력)
  - 판정 형태(스윕, 브레스, 지속 피해 구역, 구형 범위). 보스 공격에서 더한다
- 무기 정의가 담는 값
  - 부여할 어빌리티와 입력 태그
  - 입력 태그별 첫 공격
  - 스윕 형상
  - 검 궤적의 값(`Trail`)과 날에 묻는 피의 값(`Blood`)
- 몽타주 노티파이가 담는 구간
  - 판정 구간, 방향 보정 구간, 캔슬 타이밍, 회피와 Flask 입력 접수 구간, I-Frames
  - 공격 정의는 구간을 다시 적지 않는다
- 전투 설정(`DA_Combat`)이 담는 값
  - 선입력 유효 시간과 방향 보정 회전 속도
  - Stamina 소모 치트의 기본값
  - 스윕을 나누는 기준과 상한
- 타격감 설정(`DA_HitFeel`)이 담는 값
  - 무게별 히트스톱 길이와 히트스톱 시간 배율
  - 메시 흔들림의 진폭과 진동수
- 피격 설정(`DA_DamageReaction`)이 담는 값
  - 피격 방향의 경계 각도(앞, 뒤)
  - 가드가 막는 범위의 반각(`GuardHalfAngle`, 90°)
  - 막은 적중이 Stamina를 내릴 수 있는 하한의 배율(`GuardStaminaFloorScale`, 1.0. 하한은 −배율 × MaxStamina)
  - 사망 연출의 누운 시간, 디졸브 길이
- 방패 정의(`DA_Player_Shield`)가 담는 가드 경감률. 공격 정의가 담는 가드 소모량(`GuardStaminaCost`), 가드 피격 크기(`GuardHitSize`), 피격 등급(`HitGrade`)
- 가드 피격 어빌리티 블루프린트가 담는 크기별 몽타주, Guard Break 어빌리티 블루프린트가 담는 몽타주
- 피격 반응 어빌리티 블루프린트가 담는 경직의 방향별 몽타주, 넘어짐과 쓰러짐의 몽타주, 날려감의 방향별 몽타주. 사망 어빌리티 블루프린트가 담는 사망 몽타주와 몸이 멈추는 알림 이름
- 넘어짐, 날려감, 쓰러짐 몽타주의 누운 시간(0.3초)과 구간 시각. 제작 스크립트의 상수다
- 사망 몽타주의 재생 배율과 몸이 멈추는 알림의 위치
- 디졸브 큐(`GC_Player_DeathDissolve`)가 담는 원래 MI와 디졸브판 MI의 표, 디졸브 파라미터 이름, 재 Niagara 시스템
- 디졸브 함수(`MF_DeathDissolve`)의 재 색, 불씨 색, 테두리 폭, 재가 앞서는 정도, 노이즈 크기와 흐름. 재 Niagara 시스템(`NS_Player_DeathAsh`)의 재 색, 불씨 색, 입자 수, 수명, 크기, 오르는 힘
- HP 막대 설정(`DA_PlayerHealthBar`)이 담는 값
  - HP 1당 길이, 막대 높이, 길이 상한
  - 지연 표시의 머무는 시간과 줄어드는 빠르기
- 조준점 설정(`DA_LockOnReticle`)이 담는 값
  - 중심과 번짐의 지름, 중심 가장자리의 폭, 색 둘, 번짐의 불투명도, 머티리얼
  - 걸릴 때의 시간, 시작 배율, 시작 불투명도, 지수. 풀릴 때의 시간
- 발 디딤 설정(`DA_Player_Footstep`)이 담는 값
  - 트레이스 길이(30cm), 같은 발의 최소 간격(0.15초)
  - 표면 × 세기 칸마다 발 디딤 사운드 웨이브와 먼지 값(먼지 수, 부스러기 수, 크기 배율, 속도 배율, 색)
  - 세기마다 갑옷 사운드 웨이브
  - MetaSound, 감쇠, 동시 재생, 발 층과 갑옷 층의 음량(0dB, −6dB), 음량 흔들림(±2dB), 피치 흔들림(±5%), 데이터 채널
- 발 디딤 노티파이가 담는 발, 트레이스 본, 세기, 큐 태그
- 록온 지점 목록(본 이름, `UBFLockOnPointSet`)
- 보스 상처 설정(`DA_Dragon_Wounds`)이 담는 값
  - 단계마다의 HP 비율과 상처의 값, 단계가 드러나는 시간, 눈빛이 꺼지는 시간, 재질 파라미터의 이름
- 보스 이동 설정(`DA_Dragon_Locomotion`)이 담는 값
  - 걷기와 왼쪽·오른쪽 회전 몽타주(90°와 45°)
  - 회전 시작 각도, 45° 회전을 쓰는 최대 각도, 회전을 끊을 수 있는 남은 시간, 걷기 조향 속도, 걷기 블렌드 아웃, 멈춘 뒤 다시 걷는 여유(`WalkStopTravel`)
  - 걷기를 멈출 때 지켜볼 발(바닥 본, 발가락 본, 선 높이), 떠 있다고 볼 높이, 닿았다고 볼 높이, 멈춘 걷기가 내지 못한 디딤을 찾는 시간
- 보스 밀어내기 설정(`DA_Dragon_BodyPushOut`)이 담는 값
  - 이동 속도 상한과 상한을 켜는 칸, 띄우는 간격, 한 프레임에 푸는 횟수
  - 미는 방향
  - 막지 않는 본 목록, 바디가 메시에서 벗어나도 되는 거리
- 보스 전투 설정(`DA_Dragon_Combat`)이 담는 값
  - 깨어나는 거리, 접근 시작 거리, 접근 멈춤 거리, 다시 고르는 간격, 회복 시간과 그 편차
  - 보스의 이름, 인트로 설정
- 음악 설정(`DA_BattleMusic`, `DA_TitleMusic`)이 담는 값
  - MetaSound와 곡, 되풀이의 시작과 길이
  - 크기, 일시 정지에서 남기는 몫, 커지는 시간, 줄이는 시간 넷(일시 정지, 처치, 사망, 재도전과 다른 맵으로 감)
- 전투 경계 설정(`DA_Arena_Boundary`)이 담는 값
  - 반지름, 몸 여유, 드래곤을 막는 여유, 턱의 높이, 턱에서 벽까지의 거리
  - 벽의 높이·두께·조각 수·머티리얼
- 인트로 설정(`DA_Dragon_Intro`)이 담는 값
  - 시안(시퀀스, 깨어나는 속도, 눈알이 볼 곳, 켤 GameplayCue와 그 시각과 자리)
  - 페이드 시간(0.4초), 어둠을 유지하는 시간(0.5초)과 그 상한(1.5초), 인트로 동안 플레이어를 숨길지
  - 눈을 뜨는 시간(0.15초), 눈알이 옮겨 가는 시간(0.07초), 싸움이 시작될 때 깨어남 몽타주의 위치(7.5초)
- 패턴마다의 값은 데이터 에셋이 아니라 트리 `ST_Dragon`에 있다. 위 "값의 자리"를 따른다
- 보스 공격 정의(`DA_Dragon_Attack_*`)가 담는 값
  - 몽타주, 재생 속도, 조준 각도, 본 도형과 반지름(구간마다 다르면 `WindowShapes`), 나누는 값
  - 공격 준비의 추적 속도(`TrackingRate`, 0이면 끔), 추적을 시작하는 몽타주 위치(`TrackingStart`), 추적을 나누는 회전 곡선(`TrackingCurve`)과 다 돌 때의 감속(`TrackingEaseSeconds`), 방향을 고정하는 앞당김(`FacingLockLead`), 판정 중 추적 속도(`HitTrackingRate`, 0이면 고정)와 그 회전이 끝나는 몽타주 위치(`HitTrackingEnd`)
  - 선택 연결(`OptionalLinkFrom`, `OptionalLinkTo`, `OptionalLinkChance`)과 종료 자세의 끝(`FollowThroughEnd`)
  - 대상 자리로 뛰어드는 값(`Dive`). 워핑 목표의 이름 셋, 맞는 순간 루트와 대상의 거리, 앞 구간이 맡는 몫, 거리의 하한과 상한, 고리에서 떨어질 거리다. 고속 낙하만 쓴다
  - 타마다 다시 겨누는 값(`Aims`). 워핑 목표의 이름, 고정하는 몽타주 위치, 맞는 자리, 축, 짧아지고 길어지는 한계, 회전의 한계다. 돌진 연속 공격만 쓴다
  - 충격파(`Shockwave`). 여는 몽타주 위치, 길이, 반지름, 어느 쪽을 보고 막아도 막히는지다. 고속 낙하만 쓴다
  - 피해에 쓰는 공격 정의(`DA_Dragon_*Hit`)와 데미지 이펙트. 판정 구간마다 다르면 구간 순서대로 `WindowHitAttacks`에 둔다(이중 꼬리 휘두르기는 `DA_Dragon_TailSwipeDoubleHit`, `DA_Dragon_TailSwipeDoubleHit2`)
- 피해 쪽 공격 정의(`DA_*Hit`, `UBFAttackDefinition`)의 속성(`DamageType`, 물리나 화염)과 닿는 방식(`Contact`, 벤다나 친다)
- 날아가는 판정의 정의(`DA_Dragon_Projectile_*`, `UBFBossProjectileDefinition`)가 담는 값
  - 길(직선, 포물선), 나가는 본과 오프셋과 방향, 낼 간격
  - 직선의 속도, 처음과 끝 반지름, 사거리, 닿으면 폭발하는지. 포물선의 나는 시간, 솟는 높이
  - 폭발 반지름과 시간
  - 최소 간격, 피해 쪽 공격 정의, 데미지 이펙트, 나는 동안과 폭발의 GameplayCue 태그
- 방패 정의(`UBFShieldDefinition`)의 화염 가드 경감률(`GuardedDamageNegationFire`)

## 폴더

| 경로 | 담는 것 |
|---|---|
| `Source/BossFight/` | 런타임 모듈. 기능별 하위 폴더를 둔다. 아래 "소스 폴더"에 있다 |
| `Source/BossFightEditor/` | 에디터 모듈. 에디터 전용 제작 함수와 에셋 검사기를 둔다([ADR 0015](../developing/decisions/0015-editor-only-authoring-functions-in-a-separate-editor-module.md)) |
| `Source/BossFightUncookedOnly/` | 애님 그래프 노드를 두는 모듈(`UncookedOnly`). 에디터와 쿠킹하지 않은 실행에서 로드되고 쿠킹한 게임에는 없다 |
| `Source/BossFightTuning/` | 개발용 모듈. 조정 패널, 치트, 혼자 싸우는 봇을 둔다. Shipping에서 빠진다([ADR 0035](../developing/decisions/0035-developer-tuning-panel-in-slateim-changes-assets-in-memory.md)) |
| `Build/Scripts/` | Gauntlet의 C# 테스트. `RunUAT`가 컴파일한다. 부르는 법은 [testing.md](../developing/code-standards/testing.md)의 "Gauntlet으로 돌리기"에 있다 |
| `Content/_BossFight/` | 이 프로젝트의 에셋과 구매 에셋의 수정본·파생물. 아래 "콘텐츠 폴더"에 있다 |
| `Content/_ThirdParty/<에셋 이름>/` | 게임이나 조립 스크립트가 쓰는 구매 에셋과 무료 에셋. 규칙은 [assets.md](../developing/code-standards/assets.md)의 "콘텐츠 폴더"에 있다 |
| `Content/_Fab/`, `Content/Fab/` | 아직 쓰지 않는 구매 에셋과 새로 받은 에셋. Git이 추적하지 않는다. 게임이 참조하지 않는다 |
| `<공유 폴더>/Private/SourceArt/Generated/<이름>/` | 생성 원본과 긴 프롬프트. 저장소 밖에 있고 공개하지 않는다. 조립 스크립트는 `SourceArt/Authoring/shared_sources.py`로 찾는다 |
| `SourceArt/Authoring/<주제>/` | 에셋을 만드는 에디터 파이썬 스크립트. MCP `execute_python`으로 돌린다. 다시 돌리면 에셋을 스크립트의 값으로 덮어쓰고 다시 저장한다. 에디터에서 조정한 값도 덮인다 |
| `SourceArt/Authoring/VisualReview/` | 외관 판정 영상을 찍고 합치는 스크립트. 에셋을 만들지 않는다. 부르는 법은 [testing.md](../developing/code-standards/testing.md)의 "공용 촬영 도구"에 있다 |
| `docs/` | [문서 체계](../README.md) |

### 소스 폴더

모듈은 런타임 모듈 `BossFight`, 에디터 모듈 `BossFightEditor`, 애님 그래프 노드의 모듈 `BossFightUncookedOnly`, 개발용 모듈 `BossFightTuning` 넷이다. 런타임 AnimBP가 쓰는 그래프 노드를 에디터 모듈에 두면 AnimBP를 컴파일할 때와 `-game`으로 실행할 때 경고가 난다. 테스트는 `BossFight`의 `Tests/`에 둔다. 에디터 모듈의 코드를 보는 테스트는 그 코드와 같은 폴더에 둔다. 조정 패널과 치트의 테스트는 `BossFightTuning`의 `Tests/`에 둔다. `BossFight`는 에디터 전용 모듈에 의존하지 않는다. 게임 타깃은 `BossFightEditor`와 `BossFightUncookedOnly`를 빌드하지 않는다([ADR 0015](../developing/decisions/0015-editor-only-authoring-functions-in-a-separate-editor-module.md)).

`BossFight`의 폴더는 다음과 같다.

| 폴더 | 담는 것 |
|---|---|
| `AbilitySystem/` | ASC, 어빌리티 베이스, AttributeSet, 네이티브 태그 |
| `Character/` | 베이스 캐릭터, 플레이어 캐릭터, 보스 캐릭터, 훈련용 더미 |
| `Player/` | 플레이어 컨트롤러, 게임 모드, 전투 흐름 관리자, 인트로 |
| `Input/` | 입력 태그 매핑, 입력 전달 |
| `Camera/` | 카메라 요청 컴포넌트와 디렉터, 인트로 시퀀스 재생. `GameplayCameras` 헤더는 이 폴더와 `BossFightEditor`의 카메라 제작 함수 파일에서만 포함한다 |
| `Combat/` | 공격·무기·방패 정의, 판정 스윕, 피해, 가드, 피격, 히트스톱, 검 궤적, 록온 |
| `Arena/` | 전투 경계의 액터, 설정 형식, 갈 수 있는지 검사하는 순수 규칙 |
| `Debug/` | 개발자 오버레이 |
| `Boss/` | 보스의 이동, 밀어내기, 전투, 바라보기, AnimBP 부모, 설정 형식 |
| `Boss/AI/` | 보스 AI 컨트롤러, 보스 StateTree의 태스크와 조건 |
| `UI/` | HUD 액터, ViewModel, UI 순수 규칙과 설정 형식 |
| `Audio/` | 음악의 컴포넌트, 순수 규칙, 설정 형식 |
| `Footstep/` | 발 디딤 노티파이, 발 디딤 컴포넌트, 발 디딤 큐, 칸 찾기와 변형 고르기 규칙, 설정 형식 |
| `Tests/` | 자동화 테스트와 테스트용 클래스 |

`BossFightEditor`의 폴더는 다음과 같다. 제작 스크립트(`SourceArt/Authoring/`)가 MCP `execute_python`에서 제작 함수를 부른다.

| 폴더 | 담는 것 |
|---|---|
| `Authoring/` | 애니메이션 제작 함수(`UBFAnimationAuthoringLibrary`) |
| `Camera/` | 카메라 리그 제작 함수(`UBFCameraAuthoringLibrary`). `GameplayCameras` 헤더를 포함한다 |
| `Validation/` | 에셋 규칙(`BFAssetRules`), Data Validation 검사기(`UBFAssetRulesValidator`), 그 테스트 |

### 그래프 노드 배치

스크립트나 MCP로 그래프 노드를 만들면 노드 위치도 함께 정한다. 위치를 정하지 않으면 모든 노드가 (0,0)에 겹친다. 사용자가 2026-12-11에 정했다. 처음 사례는 `CR_Free`와 `CR_LockOn`이다.

대상은 블루프린트, AnimBP, 머티리얼, StateTree, 카메라 리그, MetaSound처럼 노드 그래프를 가진 에셋이다.

#### 배치 규칙

- 흐름은 왼쪽에서 오른쪽으로 놓는다. 부모나 입력을 왼쪽에, 자식이나 출력을 오른쪽에 둔다.
- 같은 깊이의 노드는 한 열에 세로로 쌓는다. 순서는 연결된 핀의 순서를 따른다.
- 열 간격은 400으로 둔다. 행 간격은 250으로 둔다. 노드가 250보다 길면 그 노드 아래 행을 노드 높이만큼 내린다.
- 다른 노드의 입력 핀으로 들어가는 값 노드는 그 노드의 바로 왼쪽 열에 둔다.
- 간격 값은 스크립트 맨 위의 상수로 둔다.

#### 쓰는 도구

엔진에 자동 정렬 툴이 있으면 그 툴을 먼저 쓴다. 없으면 노드마다 위치를 넣는다.

| 그래프 | 도구 |
|---|---|
| 블루프린트, AnimBP | `BlueprintToolset.ArrangeGraphLayered`, `ArrangeNodes`, `SetNodePosition` |
| 머티리얼 | `MaterialToolset.LayoutExpressions` |
| MetaSound | `MetaSoundAuthoringToolset.LayoutGraph` |
| 카메라 리그, 카메라 에셋 | `UBFCameraAuthoringLibrary::SetGraphNodePosition`. 그래프 이름은 `NodeTree`와 `Transitions`다 |
| 위에 없는 그래프 | `IObjectTreeGraphObject::OnGraphNodeMoved`나 `UEdGraphNode`의 `NodePosX`·`NodePosY`를 쓴다. 쓸 수 없으면 제작 함수를 `BossFightEditor`에 더한다 |

#### 확인

1. 에셋 에디터를 연다.
2. `SlateInspectorToolset.Screenshot`으로 그래프를 찍는다.
3. 겹친 노드와 노드를 가로지르는 연결선이 없는지 본다.
4. 겹친 것이 있으면 위치를 고치고 다시 찍는다.

### 콘텐츠 폴더

`Content/_BossFight/`는 소유자별로 나눈다.

| 폴더 | 담는 것 |
|---|---|
| `Player/` | 플레이어와 게임 모드의 블루프린트. 어빌리티(`Abilities/`), 애니메이션(`Animation/`), 몽타주(`Montages/`), 큐(`Cues/`), 소리(`Audio/`), 카메라(`Camera/`), 데이터와 GameplayEffect(`Data/`), Flask의 메시, 머티리얼, 설정(`Flask/`), 이펙트(`FX/`), 머티리얼(`Materials/`), 메시와 스켈레톤(`Mesh/`) |
| `Dragon/` | 드래곤의 블루프린트, AnimBP, 머리 바라보기의 컨트롤 릭. StateTree(`AI/`), 애니메이션(`Animations/`), 몽타주(`Montages/`), 큐(`Cues/`), 소리(`Audio/`), 데이터와 초기화 이펙트(`Data/`), 이펙트(`FX/`), 발톱 궤적(`ClawTrail/`), 피격 반응의 설정(`HitReaction/`), 인트로 시퀀스(`Intro/`), 머티리얼(`Materials/`), 텍스처(`Textures/`), 포효 이펙트의 메시(`Meshes/`), 피직스 에셋(`Physics/`) |
| `TrainingDummy/` | 훈련용 더미의 블루프린트, 초기화 이펙트와 록온 지점(`Data/`) |
| `Shared/` | 양쪽이 쓰는 GameplayEffect, 큐, 타격감 설정(`DA_HitFeel`), 발 디딤 에셋(`Footstep/`. 물리 머티리얼, 먼지 데이터 채널과 시스템, MetaSound·감쇠·동시 재생, 시험 구역의 머티리얼), 베는 소리(`Audio/Hit/`), 음악(`Music/`), 피 이펙트(`FX/Blood/`), 타격 이펙트와 그 설정(`FX/Hit/`) |
| `Input/` | 입력 액션, 매핑 컨텍스트, 입력 태그 매핑 |
| `UI/` | HUD의 블루프린트와 위젯, HUD의 설정, 아이콘 텍스처, 메뉴 소리(`Audio/`). 화면마다 하위 폴더를 둔다(`Title/`, `Intro/`, `Pause/`, `Result/`) |
| `Arena/` | `Maps/Arena`의 배경. `Meshes/`, `Textures/`, `Materials/`. 발밑 그늘의 데칼 머티리얼도 여기에 있다 |
| `Maps/` | 레벨. 공용 레벨은 `Maps/Sandbox`다. 드래곤과 싸우는 레벨은 `Maps/Arena`다. 그 전투 경계의 설정이 같은 폴더에 있다. 게임이 시작하는 레벨은 `Maps/Title/Title`이고 그 게임 모드 블루프린트가 같은 폴더에 있다. 세 레벨 모두 쿠킹 대상이다(`DefaultGame.ini`의 `MapsToCook`) |
| `Scratch/` | 임시 에셋. Git이 무시한다(2026-12-11). 남길 에셋은 정식 폴더로 옮겨서 올린다 |

## 명명

### 이름의 기준

코드는 역할의 이름을 쓴다. 콘텐츠는 정체의 이름을 쓴다.

- C++ 클래스와 시스템은 `Boss`를 쓴다(`ABFBossCharacter`). 어떤 보스에든 쓰이는 코드이기 때문이다.
- 특정 공격을 가리키는 태그, 에셋, 콘텐츠 폴더는 `Dragon`을 쓴다.
- 용어는 [glossary.md](../glossary.md)를 따른다.

### C++ 타입

C++ 타입은 엔진 접두사 뒤에 `BF`를 붙인다. 예는 `ABFCharacterBase`, `UBFGameplayAbility`, `FBFHitResult`, `EBFHitDirection`, `IBFTargetable`이다.

예외는 둘이다. `BF` 이름을 가진 클래스의 private 중첩 타입에는 `BF`를 붙이지 않는다. 예는 `UBFHitSweepComponent::FWindow`와 `FSample`이다. `BF` 이름을 가진 네임스페이스 안의 테스트 지역 타입에도 붙이지 않는다. 예는 `BFInputBufferTestData::FFixture`와 `BFStaminaTestData::FPlayerFixture`다. 두 경우 모두 엔진 접두사(`F`, `E`)는 붙인다. 바깥 이름이 이미 프로젝트를 가리키기 때문이다. Lyra도 같은 방식으로 쓴다(`FPhaseObserver`, `FPerContextData`). 최상위 타입과 public 타입에는 `BF`를 붙인다.

### 콘솔 명령과 콘솔 변수

이름은 `bf.<분류>.<이름>`이다. 접두사 `bf`는 소문자로 쓰고 분류와 이름은 파스칼 표기로 쓴다. 엔진의 `r.Shadow.MaxResolution`, `t.MaxFPS`와 같은 방식이다. 예는 `bf.Overlay.Sweeps`, `bf.Trail.Opacity`, `bf.Cheat.BossPattern`이다. 콘솔은 대소문자를 가리지 않으므로 옛 표기(`BF.Overlay.Sweeps`)로 쳐도 동작한다. 2026-12-17에 `BF.`로 시작하던 이름을 이 규칙으로 바꿨다. 수락된 ADR과 보관된 스펙에는 옛 표기가 남아 있다.

### 게임플레이 태그

게임플레이 태그는 `AbilitySystem/BFGameplayTags.h`에 C++ 네이티브 태그로 선언한다. `Config/`의 태그 목록에는 이 프로젝트의 태그를 넣지 않는다. 태그는 그 태그를 처음 쓰는 스펙이 선언한다. 이름을 바꾼 태그는 `Config/DefaultGameplayTags.ini`에 옛 이름에서 새 이름으로 가는 리다이렉트를 둔다. 다른 브랜치의 에셋이 옛 이름을 담고 있을 수 있기 때문이다.

| 뿌리 | 쓰임 | 예 |
|---|---|---|
| `InputTag` | 입력 액션이 바뀌는 태그 | `InputTag.Attack.Light` |
| `UI` | CommonUI UI 액션. `UI.Action.<이름>`. 키는 `Config/DefaultInput.ini`의 `CommonUIInputSettings`에 있다 | `UI.Action.Pause`, `UI.Action.Back` |
| `Ability` | 어빌리티의 식별과 차단. `Ability.<소유자>.<종류>.<이름>` | `Ability.Player.Attack.Light`, `Ability.Player.Guard.Shield` |
| `State` | 액터에 붙는 상태 | `State.HitWindow`, `State.CancelWindow`, `State.IFrames`, `State.Guard` |
| `Damage` | 데미지 이펙트의 성질. 속성과 가드 여부 | `Damage.Fire`, `Damage.Guarded` |
| `Hit` | `Event.Hit`이 어떤 타격인지 | `Hit.Shockwave` |
| `Hitzone` | 부위. 뿌리만 선언했고 쓰지 않는다 | `Hitzone` |
| `Event` | 게임플레이 이벤트 | `Event.Hit` |
| `SetByCaller` | GameplayEffect에 넘기는 값의 이름 | `SetByCaller.AttackMultiplier` |
| `Cooldown` | 쿨다운. `Cooldown.<소유자>.<이름>` | `Cooldown.Dragon.RightClawSwipe`, `Cooldown.Dragon.NoAttack` |
| `Effect` | GameplayEffect의 에셋 태그. 이펙트의 성질을 알린다 | `Effect.ContinuousDrain` |
| `GameplayCue` | 연출. 엔진이 이 뿌리를 요구하고 직접 선언한다. 아래 태그는 네이티브로 선언한다. 한 소유자의 큐는 `GameplayCue.<소유자>.<이름>`이다. 누구에게나 쓰는 큐는 소유자 단계 없이 쓴다 | `GameplayCue.Player.Swing.Light1`, `GameplayCue.Dragon.Roar`, `GameplayCue.Dragon.Swing.Tail`, `GameplayCue.HitStop`, `GameplayCue.Hit.Slash` |

- 소유자는 `Player`와 `Dragon`이다.
- 종류 단계는 부모 태그로 묶어 가리키기 위해 둔다. 예는 `Attack`, `Dodge`, `Guard`, `Recover`, `Reaction`(피격 반응과 사망)이다. 필요한 스펙이 더한다.
- 이름은 용어집의 코드 열을 따른다. 낱말은 파스칼 표기로 쓰고 띄어쓰기를 붙인다.

### 에셋 접두사

Epic의 관례 접두사를 쓴다. 검사기가 이 표를 검사한다. 표를 바꾸면 같은 변경에서 `BFAssetRules.cpp`의 접두사 목록도 바꾼다.

| 접두사 | 에셋 | 접두사 | 에셋 |
|---|---|---|---|
| `BP_` | 블루프린트 | `AM_` | 몽타주 |
| `GA_` | 어빌리티 블루프린트 | `AS_` | 애님 시퀀스 |
| `GE_` | GameplayEffect | `ABP_` | AnimBP |
| `GC_` | GameplayCue | `ST_` | StateTree |
| `DA_` | DataAsset | `WBP_` | 위젯 |
| `CT_` | 커브 테이블 | `IA_`, `IMC_` | 입력 액션, 매핑 컨텍스트 |
| `SK_`, `SM_` | 스켈레탈 메시, 스태틱 메시 | `M_`, `MI_`, `T_` | 머티리얼, 인스턴스, 텍스처 |
| `NS_` | 나이아가라 시스템 | `LS_` | 레벨 시퀀스 |
| `Curve_` | 커브(CurveFloat) | `PM_` | 물리 머티리얼 |
| `NDC_` | 나이아가라 데이터 채널 | `MS_` | MetaSound 소스 |
| `SW_` | 사운드 웨이브 | `ATT_`, `SCON_`, `SC_` | 사운드 감쇠, 사운드 동시 재생, 사운드 클래스 |
| `SKEL_` | 스켈레톤 | `BS_` | 블렌드스페이스 |
| `CS_` | 카메라 셰이크 | `MPC_` | 머티리얼 파라미터 컬렉션 |
| `NPC_` | 나이아가라 파라미터 컬렉션 | | |
