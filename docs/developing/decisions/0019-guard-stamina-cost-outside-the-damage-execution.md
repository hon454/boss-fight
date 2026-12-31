---
status: accepted
date: 2026-12-10
supersedes: []
superseded-by: null
---

# 0019. 막은 적중의 Stamina 소모는 피해 계산 밖에서 맞은 쪽이 깎는다

가드로 막은 적중이 HP 피해를 줄이면서 Stamina도 깎아야 하는 문제를 마주해, 맞은 쪽이 피해 계산 밖에서 Stamina 비용 이펙트를 따로 거는 쪽을 택하고 피해 실행 계산이 Stamina까지 깎는 쪽을 택하지 않았다. 실행 계산이 공용 전투 세트만 읽는다는 경계를 지키고 Guard Break를 소모 직후의 Stamina로 판단하기 위해서이며, 한 번의 적중이 이펙트 둘(피해, 가드 비용)로 나뉘는 것을 받아들인다.

## 맥락과 문제

- 막은 적중은 세 가지를 한다. HP 피해에 방패 경감률을 더 적용한다. Stamina를 깎는다. 깎은 뒤의 Stamina로 가드 피격과 Guard Break 가운데 하나를 고른다.
- 피해 실행 계산은 공용 전투 세트의 어트리뷰트만 캡처한다. Stamina는 플레이어 세트에만 있고 보스에게는 없다.
- Stamina 소모에는 이미 비용 이펙트 경로가 있다. 회복 지연과 소모 치트(`bf.Cheat.WaiveStaminaCost`)가 그 경로에 붙어 있다.

## 검토한 선택지

1. 맞은 쪽이 피해 계산 밖에서 깎는다. 공용 단계 `BFDamageApplication::ApplyAttackDamage`가 무적을 먼저 보고 맞은 쪽의 `IsGuardingAgainst`로 가드를 판단한다. 막았으면 데미지 스펙에 `Damage.Guarded`를 붙여 걸고 맞은 쪽의 `HandleGuardedHit`을 부른다. 실행 계산은 태그를 보고 가드 경감률만 더 적용한다.
2. 실행 계산이 가드 판정, 경감, Stamina 소모를 모두 한다.

## 결정

선택지 1. 구현 세션이 2026-12-09에 골랐고 스펙 `2026-12-09-guard-and-guard-break`의 검증을 통과했다. 사용자가 2026-12-10에 수락했다.

| 선택지 | 버린 이유 |
|---|---|
| 2 | 실행 계산이 플레이어 전용 세트를 읽어야 한다. 비용 이펙트 경로를 거치지 않아 회복 지연과 소모 치트를 다시 붙여야 한다. Guard Break 판단에 필요한 소모 직후의 Stamina를 실행 계산 안에서는 얻지 못한다 |

- 플레이어는 `BFGuardRules::ResolveGuardStamina`로 결과를 정하고 `GE_Player_GuardCost`(즉시, `SetByCaller.StaminaCost`)를 건 다음 `Event.GuardHit`이나 `Event.GuardBreak`를 보낸다.
- 막은 적중만 Stamina를 0 아래로 내린다. 하한은 `GuardStaminaFloorScale`이 정한다.
- 가드 경감률은 방패 정의(`UBFShieldDefinition`)에서 공용 전투 세트의 `GuardedDamageNegationPhysical`로 옮겨 두고 실행 계산이 캡처한다.

## 결과

- 좋은 점: 실행 계산이 공용 전투 세트만 읽는 경계가 그대로다. 보스가 가드를 하게 되어도 `IsGuardingAgainst`와 `HandleGuardedHit`만 구현하면 된다.
- 감수할 점: 적중 하나가 이펙트 둘로 나뉜다. 피해를 주는 새 경로는 반드시 `ApplyAttackDamage`를 거쳐야 가드가 적용된다. 데미지 스펙을 직접 걸면 가드를 건너뛴다.
- 다시 검토할 조건: 보스에게 Stamina나 그에 해당하는 가드 자원이 생긴다.
- 지켜지는지 확인하는 방법: 자동화 테스트 `BossFight.Guard.*`와 `BossFight.Attack.Damage.*`.
