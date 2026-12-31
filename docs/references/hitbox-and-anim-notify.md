# 히트박스 구성과 AnimNotifyState 설계 레퍼런스

| 항목 | 값 |
|---|---|
| 조사일 | 2026-12-05 |
| 방법 | UE 5.9 소스를 읽었다. 웹을 검색했다. |

이 문서는 결정이 아니다. 판정 방식의 기본 결정은 [ADR 0010](../developing/decisions/0010-frame-to-frame-socket-sweeps-with-bone-hitzones.md)에 있다. 아래 내용은 그 결정 안에서 고를 것을 다룬다. 옛 roadmap과 backlog는 지금 없다.

## 신뢰도 표시

| 표시 | 뜻 |
|---|---|
| 읽음 | 엔진 소스를 읽었다 |
| 요약 | 검색 요약, 하위 에이전트의 페이지 요약이다. 검증하지 않았다 |
| 추정 | 출처가 없는 조사자의 판단이다 |

엔진 경로의 기준은 `Engine/Source/Runtime/Engine/`이다. `GAS/`는 `Engine/Plugins/Runtime/GameplayAbilities/Source/GameplayAbilities/`다.

## 핵심 결론

1. 노티파이는 "구간"만 알리고, 상태를 가진 C++ 컴포넌트가 스윕한다. `UAnimNotifyState` 객체는 애셋에 놓인 노티파이마다 하나이고, 그 애셋을 재생하는 모든 액터가 공유한다. 그래서 액터별 이전 위치와 맞은 목록을 담을 수 없다.
2. 엔진은 프레임보다 짧은 구간도 Begin과 Tick을 부른다. 그러나 그때의 포즈는 구간 밖이다. 이전 위치 기록과 서브스텝을 직접 설계해야 한다.

## 질문 1. 히트 판정 방식 비교

| 방식 | 장점 | 단점 | 신뢰도 |
|---|---|---|---|
| 소켓 궤적 스윕 | 모델 궤적을 따른다. 형상과 폭을 데이터로 조절한다. ADR 0010의 선택이다 | 소켓을 지정해야 한다. 호를 직선 현으로 근사한다. 서브스텝이 필요하다 | 추정 |
| 본에 붙인 콜리전 프리미티브 오버랩 | 편집이 쉽다 | 위치가 프레임마다 이동만 하면 사이를 놓친다. ADR 0010이 오버랩 이벤트를 버렸다 | 읽음(ADR) |
| 피직스 에셋 바디를 공격 형상으로 사용 | 부위 모양을 다시 만들지 않는다 | 피격용 크기와 공격용 크기가 묶인다. 바디를 직접 스윕하는 코드가 필요하다 | 추정 |
| 애니메이션에서 구운 히트박스 데이터 | 프레임률과 무관하고 결정적이다. 에디터 없이 검증하기 쉽다 | 애니메이션을 고칠 때마다 다시 굽는다. 블렌드, 모션 워핑, IK 결과가 반영되지 않는다 | 추정 |

피직스 에셋 바디의 두 용도를 구분한다.

- 맞는 쪽(hurtbox)에 쓰면 스윕 결과의 `BoneName`으로 Hitzone을 찾는다. ADR 0010의 전제다.
- 때리는 쪽(hitbox)에 쓰는 것은 위 표의 셋째 행이다. 채택하려면 새 ADR이 필요하다(추정).

구운 데이터만으로 판정하는 것도 ADR 0010과 다른 결정이다. 새 ADR이 필요하다(추정).

### 낮은 프레임레이트의 터널링 대책

| 대책 | 내용 | 신뢰도 |
|---|---|---|
| 이전→현재 위치 스윕 | 최소 조건이다. 여러 구현이 이 방식이다 | 요약 ([MeleeTrace](https://github.com/rlewicki/MeleeTrace), [포럼](https://forums.unrealengine.com/t/melee-hit-trace-detection-at-lower-fps/484749)) |
| 고정 간격 서브스텝 | StableHitDetection은 경과 시간을 고정 간격(기본 약 1/60초)으로 나눈다. 중간 위치를 어떻게 구하는지는 설명이 없다 | 요약 ([문서](https://koorinonaka.github.io/StableHitDetectionProject/StableHitDetection/HitDetectionNotify)) |
| 날을 따라 샘플점 여러 개 | 긴 날의 중간 누락을 줄인다. 점 사이 간격을 반지름의 2배 이하로 둔다 | 추정 |
| 애니메이션을 중간 시각에서 평가 | 호를 정확히 따른다. `UAnimSequence::GetBoneTransform`이 본 하나를 시각으로 샘플한다. 부모 사슬 합성과 블렌드는 직접 처리해야 한다 | 요약 (검색), 비용은 추정 |

스윕은 모양을 평행 이동만 한다. 한 스텝 안의 회전은 반영하지 않는다. 회전이 큰 베기는 서브스텝으로 나눈다(추정).

### 같은 스윙의 중복 히트 제거

- 맞은 액터 목록을 두고 스윙이 시작할 때 비운다. ADR 0010이 요구한다(읽음).
- 부위 판정에서는 한 액터의 본 여러 개가 같은 스텝에 걸린다(추정). 액터당 하나만 남기는 규칙이 필요하다. 후보는 가장 빠른 충돌, 우선순위가 높은 Hitzone이다.
- 스윙 식별에는 판정 구간 단위의 키를 쓴다. 엔진은 구간 인스턴스마다 `NotifyInstanceID`를 준다(`Private/Animation/AnimInstance.cpp`의 `TriggerAnimNotifies`, 읽음).
- 한 공격이 여러 번 때리면 구간을 나누고 구간마다 목록을 비운다. 소켓 여러 개가 한 타격이면 목록을 공유한다(추정).
- 지속 판정(브레스, 지속 피해 구역)은 액터별 재타격 간격을 둔다(추정).

## 질문 2. AnimNotifyState 설계

### 판정 구간 노티파이가 가질 데이터 (추정)

| 데이터 | 용도 |
|---|---|
| 공격 식별 태그 | 어빌리티가 공격 정의 데이터를 찾는다. |
| 판정 구간 인덱스 | 다단히트 구분 |
| 판정 소스 이름 목록 | 소켓·본 이름. 무기와 몸 부위를 같은 방식으로 지정한다 |
| 형상 | 구, 캡슐, 시작·끝 소켓, 반지름, 샘플점 수 |

데미지 수치와 GameplayEffect는 노티파이에 넣지 않고 공격 정의 DataAsset에 둔다. 형상을 노티파이에 둘지 데이터 에셋에 둘지는 정해야 한다(질문 7).

### 책임 분리 (추정)

| 호출 | 하는 일 |
|---|---|
| NotifyBegin | 구간 시작을 알린다. 맞은 목록을 비우고 첫 샘플 위치를 잡는다 |
| NotifyTick | 트레이스를 컴포넌트에 맡기거나 아무것도 하지 않는다 |
| NotifyEnd | 마지막 구간을 처리하고 상태를 정리한다. 두 번 불려도 안전하게 만든다 |

NotifyBegin 시점에는 이전 샘플이 없다. 그대로 두면 첫 스윕의 길이가 0이고, 구간 시작 전후의 이동이 빠진다. 컴포넌트가 직전 프레임 위치를 계속 기록할지 정한다.

### 직접 트레이스와 위임의 비교

| 방식 | 장점 | 단점 |
|---|---|---|
| 노티파이가 트레이스 | 구성이 짧다 | 객체가 공유돼 상태를 담을 수 없다(`UCLASS(const, editinlinenew)`, 읽음). 대상별 맵이 필요하다. 에디터 미리보기에서도 호출될 수 있다 |
| 노티파이는 신호만, 컴포넌트가 트레이스 | 상태와 디버그가 한곳에 있다. 노티파이 없이 테스트한다. `overview.md`의 데이터 흐름과 맞는다 | 컴포넌트 tick과 포즈 갱신의 순서를 맞춰야 한다 |
| 노티파이는 신호만, 어빌리티 태스크가 트레이스 | 어빌리티 수명에 묶여 정리가 쉽다 | 어빌리티 밖의 판정(지속 구역)에 못 쓴다 |

표의 장단점은 공유 객체 사실을 빼면 추정이다.

### 호출 시점과 타이밍 (읽음)

- 일반(Queued) 노티파이는 포즈 확정 뒤에 불린다. `FinalizeBoneTransform`이 `ConditionallyDispatchQueuedAnimEvents`를 부른다(`Private/Components/SkeletalMeshComponent.cpp`). 따라서 NotifyTick에서 읽는 소켓 위치는 이번 프레임 값이다.
- 평가를 건너뛴 경우에는 같은 파일의 다른 경로가 이벤트를 보낸다. 이때 포즈는 갱신되지 않은 값일 수 있다(뒷문장은 추정).
- BranchingPoint 노티파이는 몽타주를 진행시키는 중에 바로 불린다(`Private/Animation/AnimMontage.cpp`의 `HandleEvents`). 이 시점의 본은 이전 프레임 값이다(추정). 판정에는 Queued를 쓴다.
- `ACharacter`의 메시는 `CharacterMovement` 뒤에 tick한다(`Private/Character.cpp:155`).
- 루트모션 몽타주를 재생하면 `CharacterMovement`의 이동 계산이 `TickCharacterPose`로 애님을 먼저 갱신하고 루트모션을 꺼낸다(`CharacterMovementComponent.cpp`의 `PerformMovement`, `TickCharacterPose`, 읽음). M1의 공격은 모두 루트모션이다(roadmap). 본 평가와 노티파이 디스패치는 그 뒤의 메시 tick에서 하는 것으로 보인다(추정). 구현 때 호출 순서를 로그로 확인한다.
- **`ACharacter`의 메시 기본값은 `AlwaysTickPose`다**(`Private/Character.cpp:125`). 이 값은 화면에 보일 때만 본을 갱신한다(`Classes/Components/SkinnedMeshComponent.h`의 설명). 화면 밖의 드래곤은 노티파이가 불려도 소켓이 낡았을 수 있다. `AlwaysTickPoseAndRefreshBones` 설정을 검토한다. 헤드리스 테스트에도 영향이 있다(추정).
- 구간 판정은 `Start <= 현재 위치 && End > 이전 위치`다(`Private/Animation/AnimSequenceBase.cpp`의 `GetAnimNotifiesFromDeltaPositions`). 한 프레임이 구간 전체를 건너뛰어도 Begin과 Tick이 불리고 다음 갱신에서 End가 불린다. 그때의 포즈는 구간 종료 뒤의 포즈다.
- 같은 조건 때문에 구간 첫 프레임과 끝 프레임의 포즈는 구간 경계와 정확히 일치하지 않는다. 컴포넌트가 몽타주 위치를 읽어 경계에서 자를지 정한다.
- `NotifyTick`은 프레임당 한 번이다. 서브스텝은 직접 만든다.
- 다른 액터의 포즈가 이번 프레임에 갱신됐는지는 tick 순서에 달렸다(추정). 피격자 본 위치가 한 프레임 늦을 수 있다.
- `NotifyTriggerChance`는 NotifyState에 적용되지 않는다(`AnimNotifyQueue.cpp`). `TriggerWeightThreshold`의 기본값은 `ZERO_ANIMWEIGHT_THRESH`다. 블렌드아웃 중에도 가중치가 거의 0이 될 때까지 구간이 유효하다. 필터 설정(LOD)은 판정 구간에서 끈다(뒷문장은 추정).
- `a.Notifies.DispatchPolicy`의 기본값은 `UpdatedSourcesOnly`다. 소스가 갱신되지 않은 tick에는 활성 상태가 유지된다.

### 블렌드아웃·중단 때의 End (읽음)

| 경우 | 동작 | 위치 |
|---|---|---|
| 자연 종료 | 구간이 큐에 없으면 다음 디스패치에서 End | `AnimInstance.cpp`의 `TriggerAnimNotifies` |
| 중단(`bInterrupted`) | `HandleEvents`가 바로 반환해 새로 큐에 넣지 않는다. 다음 디스패치에서 End | `AnimMontage.cpp`의 `HandleEvents` |
| 몽타주 종료 이벤트 | 같은 몽타주 인스턴스의 활성 구간에 End | `AnimInstance.cpp`의 `TriggerMontageEndedEvent` |
| AnimInstance 해제·교체 | 활성 구간 전부 End | `UninitializeAnimation`, `EndNotifyStates` |
| BranchingPoint, 몽타주 Terminate | `BranchingPointNotifyEnd` | `AnimMontage.cpp`의 `Terminate` |

포럼 요약은 중단 때 End가 불리지 않을 수 있다고 한다(요약, [글 1](https://forums.unrealengine.com/t/uanimnotifystate-how-to-tell-if-its-notifyend-was-called-by-interrupt/1674702), [글 2](https://forums.unrealengine.com/t/animnotifies-not-reliable-in-certain-circumstances/2657832)). 읽은 5.9 코드는 End를 보내는 경로를 가진다. 소스를 우선한다. 다만 다음을 주의한다.

- End는 중단 즉시가 아니라 다음 디스패치에 올 수 있다. 이미 다음 어빌리티가 시작했을 수 있다.
- End는 큐 몽타주 이벤트보다 먼저 처리된다(`DispatchQueuedAnimEvents`).
- 자연 종료인지는 `UAnimNotifyLibrary::NotifyStateReachedEnd`로 구분한다.
- 같은 몽타주를 다시 재생했을 때, 다음 디스패치에 새 인스턴스가 같은 노티파이를 큐에 넣으면(예: 시작 시각 0의 구간) 활성 구간과 합쳐져 End와 Begin이 불리지 않는다. `NoMergeOnConcurrentPlay` 플래그가 인스턴스를 분리한다(`AnimNotifyState.h`). 연타와 맞은 목록 초기화에 영향이 있다.
- 어빌리티의 `EndAbility`에서도 판정과 상태 태그를 정리하는 이중 안전장치를 둔다(추정).

### 재생 속도와 히트스톱

- roadmap M4 확정 사항은 이미 정했다. 공격자와 피격자의 시간 배율을 낮추고 전역 정지는 쓰지 않는다. 멈춘 동안 피격자의 메시만 흔든다. M1b에도 최소 히트스톱이 있다.
- 노티파이 위치는 애셋 시간이다. 재생 속도를 바꾸면 실제 지속 시간이 같은 비율로 바뀐다(추정). 선딜레이 규칙 검사는 재생 속도로 나눈 값을 써야 한다.
- 컴포넌트 tick의 `DeltaTime`에는 소유 액터의 `CustomTimeDilation`이 곱해진다(`Classes/GameFramework/Actor.h`의 `ExecuteTickHelper`, 읽음). 공격자를 느리게 하면 몽타주도 느려진다.
- `GlobalAnimRateScale`은 애님 갱신 시간에만 곱한다(`SkeletalMeshComponent.cpp`, 읽음).
- 엔진 주석은 이동량 0에서도 NotifyState는 추출한다고 적는다(`AnimSequenceBase.cpp:479`, 읽음). 몽타주 경로에서 완전 정지 때 Tick이 이어지는지는 확인하지 않았다.
- 정지 중 스윕은 같은 위치를 반복한다. 맞은 목록이 재타격을 막는다. 서브스텝은 게임 시간(느려진 시간)을 기준으로 한다(추정).

## 질문 3. GAS 연결

### 흐름 (추정)

1. 어빌리티가 `UAbilityTask_PlayMontageAndWait`로 몽타주를 재생한다.
2. 어빌리티가 `UAbilityTask_WaitGameplayEvent`로 판정 이벤트를 기다린다.
3. 노티파이나 컴포넌트가 `SendGameplayEventToActor`를 부른다.
4. 어빌리티가 payload의 `TargetData`나 `ContextHandle`에서 `FHitResult`를 꺼낸다.
5. 어빌리티가 GameplayEffectSpec을 만들고 context에 `FHitResult`를 넣어 적용한다.
6. `overview.md`의 흐름은 판정 코드가 본으로 Hitzone을 찾고, 실행 계산이 Hitzone 배율을 쓴다. GameplayCue가 context의 위치와 법선으로 연출한다.

### 확인한 사실 (읽음)

- `SendGameplayEventToActor`는 ASC의 `HandleGameplayEvent`를 바로 부른다(`GAS/Private/AbilitySystemBlueprintLibrary.cpp`).
- `FGameplayEventData`에는 `Instigator`, `Target`, `OptionalObject`, `ContextHandle`, `TargetData`, `EventMagnitude`, `InstancedEventData`가 있다(`GAS/Public/Abilities/GameplayAbilityTypes.h`).
- `FGameplayAbilityTargetData_SingleTargetHit`가 `FHitResult` 하나를 담고 `HasHitResult`가 참이다(`GameplayAbilityTargetTypes.h`).
- `WaitGameplayEvent`는 `OnlyTriggerOnce`와 `OnlyMatchExact` 인자를 가진다.
- `PlayMontageAndWait`는 `OnCompleted`, `OnBlendOut`, `OnInterrupted`, `OnCancelled`를 가진다. `Rate` 인자가 있다.
- 엔진에 `UAnimNotify_GameplayCue`와 `UAnimNotify_GameplayCueState`가 있다(`GAS/Public/AnimNotify_GameplayCue.h`).

### 싱글플레이에서 줄일 수 있는 것 (추정)

- `WaitTargetData`와 TargetActor는 쓰지 않는다. 대상은 스윕이 이미 안다.
- TargetData 복제, 예측 창, 서버 확인은 필요 없다.
- `TargetData`를 쓸지, `ContextHandle`의 HitResult만 쓸지는 취향의 문제다. 맞은 대상 하나당 이벤트 하나가 가장 단순하다.
- 컴포넌트가 어빌리티에 델리게이트로 직접 알리면 이벤트 태그도 생략할 수 있다. 반대로 이벤트를 쓰면 결합이 느슨해진다.

### Lyra와 엔진의 참고 위치

- Epic 문서에 따르면 Lyra의 `GA_Melee`는 전방 캡슐 트레이스 한 번을 서버에서 한다. 프레임 사이 스윕이 아니다. 데미지 GE를 적용하고 GameplayCue를 부른다(요약, [Abilities in Lyra](https://dev.epicgames.com/documentation/en-us/unreal-engine/abilities-in-lyra-in-unreal-engine)). 판정 구조의 참고로는 약하다.
- Lyra는 이 PC의 엔진 설치에서 확인하지 못했다. 클래스 경로는 적지 않는다.
- 읽을 만한 엔진 코드는 위의 `AbilityTask_PlayMontageAndWait`, `AbilityTask_WaitGameplayEvent`, `AnimNotify_GameplayCue`다.
- `Engine/Plugins/Experimental/GameplayTargetingSystem`이 있다. 내용은 읽지 않았다.

## 질문 4. 몽타주의 노티파이 종류와 관례

| 종류 | 형태 | 하는 일 | 근거 |
|---|---|---|---|
| Hit Window(판정 구간) | State | 스윕 켜기 | overview |
| Cancel Window(캔슬 타이밍) | State | 태그 부여. 캔슬 대상별로 태그를 나눌 수 있다 | overview |
| 콤보 입력 | State | 선입력 버퍼가 있으면 캔슬 타이밍과 합칠 수 있다 | 추정 |
| I-Frames(무적 시간) | State | 태그 부여 | roadmap |
| Hyper Armor(슈퍼아머) | State | 태그나 Poise 보정 | overview |
| 회전 제한·방향 고정 | State | 선딜레이 회전 속도 | roadmap |
| 모션 워핑 | State | `UAnimNotifyState_MotionWarping`(`Plugins/Animation/MotionWarping`) | 읽음(헤더) |
| 선딜레이·종료 자세·후딜레이 | State 또는 데이터 | 공격 정의의 구간 | overview |
| 트레일 | State | GameplayCueState나 Niagara의 Timed Niagara 노티파이 | 읽음(클래스 존재) |
| 사운드, 발소리, 충격 | Notify | GameplayCue | AGENTS.md |

프로젝트 규칙상 VFX와 SFX는 GameplayCue로 낸다. 따라서 엔진의 `PlaySound`, `TimedNiagaraEffect`를 직접 쓰지 않는 편이 규칙에 맞는다(추정).

태그를 여러 구간이 겹쳐 부여하면 개수로 세는 방식(`AddLooseGameplayTag`)이 안전하다. Begin과 End의 짝이 어긋나면 태그가 남는다(추정).

### 이름 규칙과 트랙 배치 (추정, 공식 관례는 찾지 못했다)

- 클래스는 `UBFAnimNotifyState_<구간 이름>` 형태로 한다. 용어는 glossary를 따른다(`HitWindow`, `CancelWindow`, `IFrames`, `HyperArmor`).
- `GetNotifyName`이 공격 태그와 소켓을 보여 주게 하고 `NotifyColor`를 종류별로 정한다.
- 트랙은 위에서부터 단계(선딜레이/종료 자세/후딜레이), 판정, 방어 상태, 캔슬, 이동·회전, 연출 순서로 고정한다.
- 시퀀스가 아니라 몽타주에 둔다. 시퀀스의 노티파이도 몽타주에서 불리므로(`HandleEvents`의 슬롯 트랙 수집, 읽음) 두 곳에 두면 중복된다.

## 질문 5. 큰 보스의 부위별 판정

### 이 드래곤의 본

원본 FBX의 본은 121개다(Blender 조사 `dragon_inspect.json`). 임포트한 스켈레톤도 121개이고 최상위 본은 `Root`다([owned-fab-assets.md](owned-fab-assets.md), 읽음. 2026-12-05의 루트 본 정리 뒤 값이다). 후보 본은 다음과 같다. 판정 소켓은 확인한 것이 없다.

- 물기: `Head`, `Jaw`
- 앞발: `Lowerarm_l/r`, `Hand_l/r`, `Carpals_l/r`, `MetaCarpals_l/r`
- 꼬리: `Tail_*` 사슬(owned-fab-assets는 8본으로 적는다)
- 날개: `Wing_*` (좌우 각 18본)

자동 생성한 `PHYS_Dragon`은 캡슐 112개다. 일부는 너무 크고(`Tail_05` 반지름 322cm) 겹침이 많다(owned-fab-assets, 읽음). 그대로 피격 판정에 쓰면 Hitzone이 틀릴 수 있다. 2026-12-05에 루트 본을 정리하기 전에는 루트모션이 추출되지 않았다.

### 구성안 (추정)

| 공격 | 판정 형태 | 구성 | 주의 |
|---|---|---|---|
| 물기 | 스윕 | `Head`·`Jaw` 소켓의 캡슐이나 구 | 앞섬을 데이터로 조절한다. 잡기는 닫히는 짧은 구간만 |
| 앞발 휘두르기 | 스윕 | 발목~발톱 캡슐과 손바닥 구 | 몸 바로 앞 안전지대를 확인한다 |
| 꼬리 | 스윕 | 꼬리 본 사슬을 따라 캡슐 여러 개 | 끝이 가장 빠르다. 서브스텝을 여기에 맞춘다 |
| 돌진 | 스윕 | 머리, 가슴, 다리 캡슐을 이동 내내 켠다 | 월드에 남기지 말고 본에 붙인다. 캡슐 이동 충돌과 판정을 분리한다 |
| 브레스 | 지속 | 입 소켓에서 뻗는 구·캡슐 연속 또는 원뿔 | 지속 시간에 따라 길이와 반지름이 커진다. 재타격 간격을 둔다. 지형 차폐를 정한다 |
| 지면 충격 | 범위 | 접지점의 구 오버랩 한 번 | 반지름이 퍼지면 시간에 따라 안팎을 판정한다 |
| 지속 화염 | 구역 | 별도 액터 | overview의 "지속 피해 구역" |

원뿔은 엔진 형상 스윕에 없다. 구 오버랩 뒤 각도를 거르거나, 점점 커지는 구 여러 개로 근사한다(추정).

## 질문 6. 디버그와 검증

### 시각화

- `DrawDebugSphere`, `DrawDebugCapsule`로 스텝마다 형상과 궤적을 그린다. `ENABLE_DRAW_DEBUG`가 꺼진 빌드에서는 빈 함수다(`Public/DrawDebugHelpers.h`, 읽음). 패키징 빌드의 개발자 오버레이 요구(roadmap M4)와 충돌할 수 있으니 빌드 구성을 확인한다.
- `UE_VLOG_CAPSULE`로 Visual Logger에 남기면 프레임을 되감아 본다(`VisualLogger.h`, 매크로 존재는 읽음).
- `UAnimNotifyState::DrawInEditor`를 재정의하면 몽타주 편집기에서 형상을 미리 본다(`AnimNotifyState.h`, 읽음).
- 판정 켜짐, 맞은 본, Hitzone, 공격 태그를 화면에 글자로 함께 표시한다.

### 자동화 테스트 (추정, 출처를 찾지 못했다)

| 대상 | 방법 |
|---|---|
| 데이터 검사 | 몽타주의 `Notifies`를 읽어 판정 구간 존재, 공격 태그, 소켓 존재, 겹침을 확인한다 |
| 선딜레이 규칙 | 판정 시작 시각 ÷ 재생 속도가 기준 이상인지 확인한다(roadmap M2) |
| 순수 로직 | 스윕 분할, 중복 제거, Hitzone 선택을 함수로 떼어 테스트한다 |
| 저프레임 누락 | 고정 큰 delta(예: 100ms)로 스윙을 재생해 얇은 대상을 맞히는지 본다. ADR 0010의 확인 방법이다 |
| 중단 정리 | 구간 중간에 몽타주를 중단하고 상태 태그와 트레이스가 남지 않는지 본다 |

헤드리스(`-nullrhi`) 테스트는 본 갱신 설정에 영향을 받을 수 있다(질문 2). 먼저 소켓이 움직이는지 확인한다.

## 질문 7. 이 프로젝트에 대한 제안

두 안 모두 ADR 0003, ADR 0010, `overview.md`의 데이터 흐름 안에 있다. 결정하지 않는다.

### 공통 (추정)

- 공격 정의 DataAsset이 데미지, GE, 무게(히트스톱), 판정 형태를 가진다.
- 판정 전용 trace channel을 둔다. 캐릭터 캡슐은 무시하고 피격용 바디만 응답한다. 드래곤의 피직스 에셋 바디가 응답해야 `BoneName`이 나온다.
- 맞음 하나가 GE 하나다. 연출은 GameplayCue다.
- 플레이어와 드래곤이 같은 컴포넌트를 쓴다.

### 안 A. 노티파이는 구간, 컴포넌트가 자기 tick에서 스윕

노티파이는 Begin과 End만 `UBFAttackTraceComponent`(가칭)에 알린다. 컴포넌트는 메시 뒤에 tick하도록 선행 조건을 걸고 직접 샘플한다.

| 근거 | 위험 |
|---|---|
| 상태가 한곳에 있다 | 병렬 애님 평가에서 포즈 확정 뒤에 도는지 확인해야 한다. `OnBoneTransformsFinalized` 같은 신호를 쓸지 정한다 |
| 노티파이 없이 테스트한다 | Begin/End 디스패치와 컴포넌트 tick의 순서에 따라 한 프레임이 빠지거나 더해진다 |
| 보스의 브레스·구역 판정에도 같은 컴포넌트를 쓴다 | 한 프레임보다 짧은 구간을 놓치지 않게 Begin과 End를 따로 처리해야 한다 |

### 안 B. NotifyTick이 컴포넌트의 샘플 함수를 호출

컴포넌트가 상태를 갖되 샘플 시점은 노티파이가 정한다.

| 근거 | 위험 |
|---|---|
| Queued 노티파이는 포즈 확정 뒤에 불려 순서가 보장된다 | 노티파이 디스패치 규칙(가중치, 병합, DispatchPolicy)에 판정이 묶인다 |
| 구현이 작다 | 구간이 겹치면 공용 노티파이 객체와 컴포넌트의 키 관리가 필요하다 |
| | NotifyBegin 전의 위치가 없다 |

어느 안이든 첫 버전은 "이전→현재 위치를 거리 기준으로 나눠 선형 보간"으로 시작하고, 저프레임 테스트가 실패하면 애니메이션 시각 샘플을 더하는 순서가 비용이 작다(추정).

### 스펙을 쓸 때 정해야 할 질문

1. 판정 구간의 단일 원천은 몽타주 노티파이인가, 공격 정의 DataAsset인가? `overview.md`는 공격 정의가 구간을 명시한다고 적고, 상태 태그는 노티파이가 부여한다고 적는다.
2. 소켓, 형상, 반지름은 노티파이, 공격 정의, 무기·부위 데이터 중 어디에 두는가?
3. 샘플 시점은 안 A와 안 B 중 어느 쪽인가?
4. 서브스텝의 기준은 시간인가, 이동 거리인가? 상한은 몇 번인가?
5. 호를 직선 현으로 근사해도 되는가?
6. 드래곤 메시의 본 갱신 설정은 `AlwaysTickPoseAndRefreshBones`로 하는가?
7. 한 스텝에 본 여러 개가 맞으면 어느 Hitzone을 고르는가?
8. 무기가 지형과 벽에 닿으면 어떻게 하는가?
9. 피격 방향은 스윕 이동 방향과 공격자 위치 중 무엇으로 정하는가?
10. 플레이어의 피격 형상은 캡슐인가, 피직스 에셋인가?
11. 맞음 통지는 GameplayEvent인가, 델리게이트인가? 판정 코드가 찾은 Hitzone을 실행 계산에 어떻게 넘기는가?
12. 몽타주를 중단할 때 판정과 상태 태그의 정리 책임은 누구인가?
13. roadmap이 정한 시간 배율 히트스톱을 `CustomTimeDilation`으로 구현하는가, 몽타주 재생 속도로 구현하는가? 배율은 0이 될 수 있는가?
14. 지속 판정의 재타격 간격과 지형 차폐 규칙은 무엇인가?
15. 판정 시각화를 패키징 빌드에서 어떻게 켜는가?

## 한계

### 확인하지 못한 것

- Lyra의 소스와 에셋.
- MeleeTrace와 StableHitDetection의 서브스텝 보간 방법.
- 완전 정지(시간 배율 0)에서 몽타주 NotifyState의 Tick.
- `SweepMulti`가 한 스켈레탈 메시에서 본 여러 개를 모두 돌려주는 조건. 스펙 전에 실험한다.
- 병렬 평가에서 컴포넌트 tick과 포즈 확정의 순서.
- 프로젝트의 드래곤 BP와 피직스 에셋의 현재 설정. 에디터를 쓰지 않았다.
- 노티파이 이름·트랙 배치의 공식 관례와 판정 구간 자동화 테스트의 외부 사례.
- Unreal Fest 2024의 근접 판정 발표([링크](https://forums.unrealengine.com/t/2109804))는 보지 않았다.
