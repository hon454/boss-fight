# Full Body IK 절차적 드래곤 영상(Z8eqaFG7lZQ)

| 항목 | 값 |
|---|---|
| 조사일 | 2026-12-09 |
| 방법 | `/watch:watch`로 영상을 받았다. 수동 영어 자막 632줄을 전부 읽었다. 장면 전환 프레임 64장 가운데 20장을 봤다. 07:45, 10:13, 14:42는 1024px 프레임으로 다시 봤다. 설명란과 챕터는 `video.info.json`에서 읽었다. Epic 블로그 두 편은 내장 브라우저로 원문을 읽었다. 포럼 글 하나는 요약기가 읽었다. 설치된 `G:\Epic Games\UE_5.9`의 플러그인 소스와 `BossFight.uproject`를 읽었다. 에디터, 빌드, MCP는 쓰지 않았다. 아무것도 설치하지 않았다. |
| 계기 | 코디네이터가 드래곤 애니메이션 제작의 후보로 이 영상을 평가하라고 했다. |
| 관련 문서 | [video2rig.md](video2rig.md), [ai-vfx-animation-workflows.md](ai-vfx-animation-workflows.md), [dragon-clip-authoring-trial.md](dragon-clip-authoring-trial.md), [owned-fab-assets.md](owned-fab-assets.md), [ADR 0014](../developing/decisions/0014-author-added-animations-from-curve-files-with-user-review-loop.md), 같은 날의 조사 [ai-dragon-animation-workflow.md](ai-dragon-animation-workflow.md)(이하 "워크플로 조사") |

저장소 밖 공유 폴더의 자료는 여기에 없다.

## 신뢰도 표시

| 표시 | 뜻 |
|---|---|
| 확인(화면) | 영상 프레임에서 직접 봤다. |
| 확인(내레이션) | 자막에서 읽었다. 발표자의 말이다. 화면으로는 확인하지 않았다. |
| 확인(설명란) | 영상 설명란과 챕터 원문을 읽었다. |
| 확인(읽음) | 원문 페이지, 엔진 소스, 프로젝트 파일을 직접 읽었다. |
| 요약만 | 요약기가 준 내용만 봤다. |
| 추정 | 조사자의 해석이다. 자료가 말하지 않는다. |
| 모름 | 어느 자료에도 없거나 열지 못했다. |

## 요약

1. 이 영상은 AI 생성 도구가 아니다. Epic 공식 채널의 UE5 Early Access 기능 소개다(확인(설명란)). 2021-08-24에 올라왔고 길이는 29분 12초다. 발표자는 Epic 에반젤리스트 Andreas Suika다(확인(내레이션)).
2. 영상이 보이는 것은 클립 제작 방법이 아니라 런타임의 절차적 애니메이션 층이다. 클립 파일 없이 매 프레임 포즈를 계산한다(확인(내레이션)).
   1. Control Rig의 Full Body IK(FBIK) 노드가 발 두 개와 머리의 위치만으로 전신을 세운다.
   2. Blueprint 다리 컴포넌트(`BP_Leg`, `BP_LegManager`)가 라인 트레이스로 발 디딤 위치를 정한다. 커브 에셋 두 개가 발의 전진과 들림을 만든다.
   3. Post Process AnimBP가 그 위에 2차 동작을 얹는다. 꼬리, 날개, 혀와 팔은 RigidBody 물리다. 척추 기울기와 눈 깜빡임은 Control Rig다.
   4. Aim 노드와 FBIK가 머리를 근처 사과 쪽으로 뻗게 한다. 가중치는 거리와 내적으로 정한다.
3. 시연 드래곤은 두 발로 걷는 작은 귀여운 캐릭터다(확인(화면)). 날개는 물리로 흔들리기만 한다. 공격, 비행, 피격, 사망은 나오지 않는다(확인(내레이션)). 발표자는 애니메이션 실력이 부족해 절차적 방식을 시험했다고 말한다(확인(내레이션)).
4. UE 5.9에서 영상의 FBIK 노드는 다른 구현으로 바뀌었다. 지금 "Full Body IK" 노드는 `FRigUnit_PBIK`다. 영상 때의 `Fullbody IK` 노드는 5.0부터 deprecated다(확인(읽음)). 설정 이름이 영상과 다르다.
5. 우리 프로젝트에는 `ControlRig`, `FullBodyIK`, `AnimationWarping`, `MotionWarping` 플러그인이 이미 켜져 있다(확인(읽음), `BossFight.uproject`). 추가 비용과 다운로드가 없다.
6. 영상의 프로젝트 파일이 공개됐는지는 모른다. 블로그는 Valley of the Ancient 샘플만 가리킨다(확인(읽음)). 2023-06-01 포럼 질문 "where is the project?"의 답은 확인하지 못했다(요약만).
7. 같은 시기 Epic의 큰 보스(Valley of the Ancient의 The Ancient One)는 이 기법을 손으로 만든 애니메이션 위에 얹었다(확인(읽음)). 블로그는 FBIK 층이 "enhancing the animator's intent, not replacing it"이라고 적는다. 우리에게 맞는 쓰임은 이 모델이다(추정).
8. 조사자는 이 방법을 클립 제작 수단으로 쓰지 말라고 판단한다(추정). 런타임 층으로는 일부를 가져올 가치가 있다고 본다(추정). 후보는 플레이어 바라보기, 꼬리 2차 동작, 선회 때 척추 기울기, 발의 지면 맞춤이다. ADR 0014는 건드리지 않는다. 런타임 층은 새 시스템이라 스펙이 필요하다.

## 영상의 흐름

챕터는 설명란에 있다(확인(설명란)). 0:00 Intro, 4:45 Character, 6:22 Base Pose, 8:23 Foot Placement, 14:13 Post Animation Blueprint, 16:05 Tail Physics, 18:53 Spine Physics, 22:58 Red Apples다. 설명란의 철자 "Bass Pose", "Food Placement"는 고쳐 적었다.

장면 전환 프레임이 비는 구간이 있다. 01:09~05:10, 05:55~08:05, 14:33~16:00, 16:00~18:11, 22:26~25:25다. 이 구간의 노드와 값은 내레이션으로만 안다.

| 시각 | 내용 | 신뢰도 |
|---|---|---|
| [00:10](https://youtu.be/Z8eqaFG7lZQ?t=10) | 목표는 UE5의 새 FBIK 솔버로 100% 절차적 캐릭터를 만드는 것이다 | 확인(내레이션) |
| [00:33](https://youtu.be/Z8eqaFG7lZQ?t=33) | 걷기 로직은 Blueprint에 있다. FBIK는 발 위치만으로 드래곤 포즈를 잡는다 | 확인(내레이션) |
| [01:09](https://youtu.be/Z8eqaFG7lZQ?t=69) | 솔버 설명용 불가사리 리그. 팔다리 다섯 개, 팔다리마다 본 네 개다 | 확인(화면, 내레이션) |
| [01:34](https://youtu.be/Z8eqaFG7lZQ?t=94) | 솔버 설정은 체인 루트, 이펙터, 본 설정, 솔버 설정이다. 반복 횟수가 높으면 CPU 비용이 는다 | 확인(내레이션) |
| [03:19](https://youtu.be/Z8eqaFG7lZQ?t=199) | 본 설정은 회전 강성, 위치 강성, 축 잠금, 각도 제한(예 -45~45°), 선호 각도다 | 확인(내레이션) |
| [04:49](https://youtu.be/Z8eqaFG7lZQ?t=289) | 드래곤은 두 발, 큰 눈, 혀, 날개, 작은 팔, 긴 꼬리를 가졌다 | 확인(화면, 내레이션) |
| [05:01](https://youtu.be/Z8eqaFG7lZQ?t=301) | 애니메이션을 조각으로 나눈다. 기본 포즈 Control Rig, 꼬리 물리, 척추 Control Rig, 날개 물리, 혀와 팔 물리, 눈 Control Rig를 Post Process AnimBP가 섞는다 | 확인(내레이션) |
| [06:48](https://youtu.be/Z8eqaFG7lZQ?t=408) | 기본 포즈 Control Rig는 발과 머리 컨트롤로 FBIK를 푼다. `Project to new Parent`로 발 컨트롤을 트레이스 지점에 둔다 | 확인(내레이션) |
| [07:20](https://youtu.be/Z8eqaFG7lZQ?t=440) | 골반이 가만있으면 자동 걷기가 무게 없이 보인다. 발 컨트롤의 z에 0.5를 곱해 더한다. `Verlet (Vector)` 노드(Strength 50, Damp 0.1, Blend 5)를 거쳐 `pelvis`에 Offset Transform을 건다. 리그 계층에 `JawCtrl`, `HeadCtrl`, `LookAt` 컨트롤이 보인다 | 확인(화면, 07:45 1024px), 확인(내레이션) |
| [08:09](https://youtu.be/Z8eqaFG7lZQ?t=489) | 발표자는 리깅을 1년 전에 시작해 애니메이션 실력이 부족하다고 말한다. 그래서 절차적으로 얼마나 갈 수 있는지 시험했다 | 확인(내레이션) |
| [08:36](https://youtu.be/Z8eqaFG7lZQ?t=516) | 다리 컴포넌트와 다리 관리자 컴포넌트다. 관리자는 적어도 한 발이 디뎠는지 답한다. 10:13 프레임에서 `BP_Leg`의 부모 클래스는 Scene Component다 | 확인(내레이션), 확인(화면, 10:13 1024px) |
| [09:12](https://youtu.be/Z8eqaFG7lZQ?t=552) | 목표 위치는 라인 트레이스다. 실패하면 더 긴 트레이스, 그래도 실패하면 이전 목표를 쓴다. 목표가 발에서 일정 거리 넘게 떨어지면 다시 디딘다 | 확인(내레이션) |
| [10:13](https://youtu.be/Z8eqaFG7lZQ?t=613) | 발걸음은 진행률로 시작점과 목표를 보간한다. 커브 에셋 `Step_Speed_Curve`(S자)와 `Step_Height_Curve`가 쓰인다. 함수 `Take Footstep`에서 `Replant Speed Curve`, `Replant Height Curve`, `Step Height`를 읽는다 | 확인(화면, 10:13 1024px), 확인(내레이션) |
| [10:45](https://youtu.be/Z8eqaFG7lZQ?t=645) | 디버그 표시로 트레이스, 발 위치, 마지막 디딤 지점을 본다 | 확인(화면, 내레이션) |
| [11:08](https://youtu.be/Z8eqaFG7lZQ?t=668) | AnimBP 이벤트 그래프가 발 위치를 읽어 Control Rig에 넘긴다. Control Rig 함수가 다시 트레이스해 지면 노멀로 발 회전을 정한다. 경사에서 발이 면에 붙는다 | 확인(내레이션) |
| [12:25](https://youtu.be/Z8eqaFG7lZQ?t=745) | 문제가 둘이다. 턱이 땅에 박히고, 골반 무게가 사라졌다. `ProcessPelvis` 함수가 머리 아래 트레이스 거리로 골반을 앞뒤로 돌린다 | 확인(내레이션) |
| [13:53](https://youtu.be/Z8eqaFG7lZQ?t=833) | `a.AnimNode.ControlRig.Debug`로 게임 화면에 Control Rig 디버그를 그린다 | 확인(내레이션), 확인(읽음, 엔진 소스) |
| [14:14](https://youtu.be/Z8eqaFG7lZQ?t=854) | Post Process AnimBP는 스켈레탈 메시에 붙인다. 모든 뷰포트에서 켤 수 있다 | 확인(화면, 내레이션) |
| [14:42](https://youtu.be/Z8eqaFG7lZQ?t=882) | 순서는 입력 포즈, 꼬리 RigidBody, 캐시, 척추 Control Rig, 본별 블렌드, 날개 RigidBody, 혀와 팔 RigidBody, 눈 Control Rig다. 14:42 프레임의 `ABP_DinoDragonPost`에는 앞부분이 보인다. `InputPoseCache`, `Local To Component`, `RigidBody`, `Component To Local`, `TailPhysics` 캐시, `Lean Amount`를 받는 Control Rig, `Layered blend per bone`, `SplineAdjustment` 캐시 순서다. 뒷부분은 화면 밖이다 | 확인(화면, 14:42 1024px, 앞부분만), 확인(내레이션) |
| [15:35](https://youtu.be/Z8eqaFG7lZQ?t=935) | 조각마다 끌 수 있어 디버그가 쉽다. 플랫폼이나 거리에 따라 층을 끄고 켤 수 있다 | 확인(내레이션) |
| [16:13](https://youtu.be/Z8eqaFG7lZQ?t=973) | 꼬리는 본 8개다. 자동 생성 캡슐의 y, z 위치와 roll, yaw를 0으로 정리한다. Linear damping 1, angular damping 120이다. 30에서 시작했다 | 확인(내레이션) |
| [16:52](https://youtu.be/Z8eqaFG7lZQ?t=1012) | 꼬리가 땅에 처지는 문제는 모터를 세게 하면 떨림이 생긴다. 질량 중심을 부모 쪽으로 옮기고 자식으로 갈수록 질량을 줄인다. 모터는 약하게 위로 둔다 | 확인(내레이션) |
| [18:16](https://youtu.be/Z8eqaFG7lZQ?t=1096) | RigidBody 노드의 linear, velocity scale을 세 축 모두 조정했다. 드래곤이 쿵쿵 걸을 때 차이가 컸다 | 확인(내레이션) |
| [18:56](https://youtu.be/Z8eqaFG7lZQ?t=1136) | 선회할 때 척추가 뻣뻣하고 꼬리가 따라오지 않는다. 회전 변화량을 -1~1로 만들어 작은 Control Rig에 넣는다 | 확인(내레이션) |
| [19:51](https://youtu.be/Z8eqaFG7lZQ?t=1191) | 꼬리 본과 척추 본을 반대 방향으로 굽힌다. 본 위치 비율을 커브로 평가해 가중치로 쓴다. 목은 증가와 감소의 보간 속도를 다르게 둔다 | 확인(내레이션) |
| [21:19](https://youtu.be/Z8eqaFG7lZQ?t=1279) | 날개 피직스 에셋은 꼬리보다 흐느적거린다. 세 번째 피직스 에셋은 혀와 팔이다 | 확인(화면, 내레이션) |
| [21:56](https://youtu.be/Z8eqaFG7lZQ?t=1316) | 눈 깜빡임과 눈 돌림은 무작위 값, 누적 시간, 이음매 없는 커브로 만든다. 눈 Control Rig 그래프는 05:43 프레임에 보인다 | 확인(내레이션), 확인(화면, 05:43) |
| [23:09](https://youtu.be/Z8eqaFG7lZQ?t=1389) | Control Rig 에디터에서도 Post Process AnimBP의 물리가 돈다 | 확인(내레이션) |
| [23:55](https://youtu.be/Z8eqaFG7lZQ?t=1435) | 사과 바라보기는 Aim 노드다. 결과를 컨트롤이 아니라 그 부모 공간에 넣어 위에 키를 얹을 수 있게 한다 | 확인(내레이션) |
| [25:06](https://youtu.be/Z8eqaFG7lZQ?t=1506) | 사과의 구 트리거가 드래곤의 함수를 부른다. 그 함수는 사과 위치를 저장한다. AnimBP가 Control Rig에 넘긴다 | 확인(화면, 내레이션) |
| [25:29](https://youtu.be/Z8eqaFG7lZQ?t=1529) | 문제는 등 뒤의 사과도 계속 본다는 것이다 | 확인(내레이션) |
| [25:53](https://youtu.be/Z8eqaFG7lZQ?t=1553) | 거리를 0~1로 바꾼 값과 방향 내적(문턱 0.5)을 곱해 가중치를 만든다. Accumulate 보간으로 목표 쪽으로 천천히 옮긴다 | 확인(내레이션) |
| [28:32](https://youtu.be/Z8eqaFG7lZQ?t=1712) | Valley of the Ancient의 Ancient가 이 기법을 많이 쓴다. FBIK 설정 에디터를 개발 중이다 | 확인(내레이션) |

## 방법의 정체

| 항목 | 값 | 신뢰도 |
|---|---|---|
| 종류 | 엔진 내장 기능을 엮은 런타임 절차적 애니메이션. 생성형 AI가 없다 | 확인(내레이션) |
| 입력 | 스켈레탈 메시, 피직스 에셋, 캐릭터 이동과 회전, 라인 트레이스 결과, 바라볼 목표 위치 | 확인(내레이션) |
| 출력 | 매 프레임의 포즈. 클립 파일이 아니다 | 확인(내레이션) |
| 클립으로 굽기(런타임 층) | 영상은 다루지 않는다. Post Process AnimBP의 결과를 애님 시퀀스로 굽는 경로는 확인하지 않았다 | 모름 |
| Sequencer에서 키 찍기 | 기본 포즈 Control Rig를 레벨에 놓고 바로 애니메이션을 찍을 수 있다고 말한다(08:01). The Ancient One은 Control Rig를 Sequencer에서 키로 찍고 Linked Animation Sequence로 구웠다 | 확인(내레이션), 확인(읽음) |
| 로직 위치 | 다리 계획과 사과 저장은 Blueprint다. 10:13 프레임의 탭 이름이 `BP_DinoDragon`, `BP_Leg`, `BP_LegManager`, `CR_DinoDragon`, `ABP_DinoDragon`이다 | 확인(화면, 10:13 1024px), 확인(내레이션) |
| 라이선스 | 엔진 기능이다. Unreal Engine EULA를 따른다. 추가 라이선스가 없다 | 추정 |
| 비용 | 없다. 플러그인은 엔진에 들어 있고 프로젝트에서 이미 켜져 있다 | 확인(읽음) |
| 하드웨어 | 게임 실행 중의 CPU 비용이다. GPU 생성이 없다. 솔버 반복 횟수가 비용을 정한다. 5.9 PBIK의 기본 반복은 20이다 | 확인(내레이션), 확인(읽음) |
| 프로젝트 파일 | 공개 여부를 모른다. 블로그(2021-08-25)는 Valley of the Ancient 샘플만 가리킨다 | 확인(읽음), 모름 |

## UE 5.9에서의 상태

설치된 엔진 소스를 읽었다(확인(읽음)).

| 기능 | 5.9 소스 | 영상과 다른 점 |
|---|---|---|
| Full Body IK 노드 | `Plugins/Experimental/FullBodyIK`의 `PBIK` 모듈, `FRigUnit_PBIK`(표시 이름 "Full Body IK") | 영상의 노드는 `FullBodyIK` 모듈의 `Fullbody IK`다. `Deprecated = "5.0"`이다 |
| 플러그인 상태 | 폴더는 `Experimental` 아래다. `.uplugin`의 `IsBetaVersion`, `IsExperimentalVersion`은 둘 다 `false`다 | 둘 다 사실로만 적는다 |
| 이펙터 | 본 이름, 목표 트랜스폼, `PositionAlpha`, `RotationAlpha`, `StrengthAlpha`, `PullChainAlpha`, `PinRotation` | 영상의 "offset alpha", "strength"에 대응한다고 본다(추정) |
| 본 설정 | `RotationStiffness`, `PositionStiffness`, 축별 제한(`MinX`~`MaxZ`), `bUsePreferredAngles` | 영상과 개념이 같다 |
| 솔버 설정 | `Iterations`(기본 20), `SubIterations`, `MassMultiplier`, `bAllowStretch`, 루트 동작(`EPBIKRootBehavior`) | 영상의 "pin root"는 루트 동작 설정으로 바뀌었다고 본다(추정) |
| 루트 입력 | 루트 위의 본은 무시한다. 루트와 이펙터 사이의 본만 푼다 | |
| 제외 본 | `ExcludedBones` 배열. 빼면 굽지 않고 제약에도 들지 않는다 | 영상에 없다 |
| IK Rig의 FBIK | `IKRig` 플러그인의 `IKRigFullBodyIK` 솔버 | AnimBP의 IK Rig 노드로 쓰는 다른 경로다 |
| RigidBody 노드 | `AnimNode_RigidBody`. `OverridePhysicsAsset`을 받는다 | 꼬리 전용 피직스 에셋을 따로 줄 수 있다 |
| Post Process AnimBP | `USkeletalMesh::GetPostProcessAnimBlueprint()` | |
| 기타 Control Rig 노드 | `ProjectTransformToNewParent`, `SpringInterp`, `RigUnit_PointSimulation`(Verlet), 디버그 CVar `a.AnimNode.ControlRig.Debug` | |

더 새로운 대안은 워크플로 조사의 "엔진 런타임 층"에 있다. `Locomotor`(네 발 걸음새), Foot Placement, Stride·Orientation Warping, Physics Control, Control Rig Dynamics가 그 목록이다. 이 문서는 그 표를 옮기지 않는다.

## 큰 보스에 쓴 사례

Epic 블로그 "Animating and rigging the robot in Valley of the Ancient"(Jeremiah Grant, 2021-08-05)를 읽었다(확인(읽음)). 보스 The Ancient One은 이 영상과 같은 층 구조를 손으로 만든 애니메이션 위에 얹었다.

- 몸 동작은 Sequencer에서 Control Rig로 키를 찍었다. Linked Animation Sequence로 게임용 애님 시퀀스를 만들었다.
- 피스톤, 기어, 엉덩이 장갑은 별도 Control Rig가 절차적으로 움직인다. 그 Control Rig는 Post Process AnimBP에 있다. Sequencer 재생 중에도, 스테이트 머신 재생 중에도 돈다.
- 조준 때 FBIK 층이 발을 디딘 채 몸을 플레이어 쪽으로 기울이고 오른손을 뻗는다. 블로그는 이 층이 가산이라고 적는다.
- FBIK 노드의 가중치는 켤 때 빠르고 끌 때 느리다. `FInterp(Alpha, (10:2))`다.
- 손 방향은 솔버 뒤에 Aim으로 다시 맞춘다. 솔버는 대략의 자세만 맡긴다.

## 다른 경로와 비교

| 항목 | 이 영상(런타임 절차) | video2rig | 현재 경로(ADR 0014, Blender 스크립트 키) |
|---|---|---|---|
| 정체 | 엔진 런타임 층 | AI 영상에서 리그 모션 추출 | 곡선 파일에서 스크립트가 키 계산 |
| 생성형 AI | 없다 | image-to-video 모델, DINOv2 판독기 | 없다(참고 영상에 AI 영상을 쓸 수 있다) |
| 출력 | 매 프레임 포즈 | Blender Action | Blender Action, FBX |
| 리타깃 | 필요 없다 | 필요 없다 | 필요 없다 |
| 발 고정 | 트레이스로 디딘 발이 월드에 붙는다(내레이션) | `main`에 없다 | 키 파일의 발 계획 |
| 루프 | 루프가 필요 없다. 발 계획이 계속 돈다 | `main`에 없다 | 키 파일에서 맞춘다 |
| 2차 동작 | 물리와 Control Rig가 매 프레임 만든다 | 영상에 있으면 따라온다 | 재지 않은 채널이 움직이지 않았다(워크플로 조사) |
| 큰 단발 공격 | 만들지 못한다 | 가장 맞는 쓰임 | 꼬리 휘두르기가 통과했다 |
| 품질 근거 | 귀여운 2족 소형 캐릭터 시연. 사람 판정 기록이 없다 | 제작자 자신의 보고 | 사용자 판정 통과 1건 |
| 프로젝트 규칙 | 다리 계획을 C++로 옮겨야 한다. Control Rig 그래프의 수식이 ADR 0003의 "로직"인지 모른다 | 외부 도구, AGPL | ADR 0014 그대로 |

세 경로는 경쟁하지 않는다(추정). 앞의 두 경로는 클립을 만든다. 이 영상은 클립 위에서 런타임에 고친다.

## 우리 리그에 맞는가

`SK_Dragon`은 본 121개이고 최상위 본은 `Root`다([owned-fab-assets.md](owned-fab-assets.md)). 본 이름은 피직스 바디 목록에서 읽었다(확인(읽음), `ac8_physics-bodies_battleready-t0.json`).

| 부위 | 본 | 이 영상의 기법 | 판단 |
|---|---|---|---|
| 루트와 몸통 | `Root`, `Pelvis`, `Spine_01`~`03` | FBIK 루트를 `Pelvis`에 두면 `Root`는 풀지 않는다 | 루트모션과 충돌하지 않는다(추정) |
| 뒷다리 | `Thigh`, `Calf`, `Tarsus`, `MetaTarsus`, `Ball`, `Toe_01`~`03` | 발 끝 본을 이펙터로 둔다. 무릎 방향은 선호 각도로 정한다 | 된다. 관절이 사람보다 하나 많아 본 설정이 더 든다(추정) |
| 앞다리 | `Clavicle`, `Upperarm`, `Lowerarm`, `Carpals`, `MetaCarpals`, `Hand`, 손가락 | 시연 드래곤은 앞다리가 작은 팔이고 물리로만 흔든다 | 네 발 디딤은 시연에 없다. 이펙터 넷을 같은 솔버에 넣어야 한다(추정) |
| 날개 | `Wing_Clavicle_l/r`, `Wing_01`~`17_l/r` | 물리로 흔든다 | 날개는 `ExcludedBones`로 솔버에서 뺀다(추정). 날갯짓, 접기, 펼치기는 만들지 못한다 |
| 꼬리 | `Tail_01`~`08` | RigidBody 물리와 선회 기울기 | 시연과 본 수(8)가 같다. 가장 바로 옮길 수 있다(추정) |
| 목과 머리 | `Neck_01`~`03`, `Head` | Aim과 FBIK로 목표를 본다 | 오늘 시험의 머리 고정 결함과 바로 이어진다(아래) |
| 턱과 혀 | `Jaw`, `Tongue_01`~`03` | 혀는 물리다. 턱은 다루지 않는다 | 입 동작은 클립이 맡는다 |
| 지느러미 | `Fin_01`~`12` | 해당 없음 | 솔버에서 뺀다(추정) |

### IK 본이 없어도 된다

Foot Placement와 Warping은 IK 발 본을 요구한다. 우리 언리얼 스켈레톤에는 IK 본이 없다(워크플로 조사). FBIK 이펙터는 본 이름과 목표 트랜스폼만 받는다(확인(읽음)). 그래서 FBIK는 가상 본이나 파생 스켈레톤 없이 붙일 수 있다(추정).

### 피직스 에셋

꼬리를 RigidBody로 돌리려면 `PHYS_Dragon`의 캡슐이 먼저 맞아야 한다. 지금 `Tail_05`의 반지름이 322cm다([owned-fab-assets.md](owned-fab-assets.md)). 드래곤 구성 스펙 초안의 AC3가 형상을 다시 잡는다. 같은 피직스 에셋을 Hitzone 판정과 몸 충돌에도 쓸 계획이다. 꼬리 물리에는 `OverridePhysicsAsset`으로 꼬리 전용 에셋을 따로 줄 수 있다(확인(읽음)). 물리로 흔든 꼬리를 판정 위치에 반영할지는 정해야 한다(추정).

### 오늘 시험과의 관계

옆걸음 v3는 머리를 `BattleReady` 자리에 80%, 방향을 100% 붙잡았다(워크플로 조사). 이유는 플레이어 바라보기였다. 워크플로 조사는 바라보기를 클립에서 빼서 런타임으로 넘기라고 권한다. 이 영상의 바라보기(25:53)가 그 런타임 쪽의 구체적인 구현 예다.

- 거리 가중치와 방향 내적 가중치를 곱한다. 등 뒤의 목표는 보지 않는다.
- Accumulate 보간으로 천천히 옮긴다.
- 결과를 컨트롤의 부모 공간에 넣는다. 클립의 머리 움직임이 그 위에 남는다.

## 클립 종류별 쓸모

| 종류 | 이 영상으로 되는가 | 근거와 판단 |
|---|---|---|
| 로코모션 루프(옆걸음, 뒷걸음, 달리기) | 생성에는 약하다. 클립 위 보정에는 맞다 | 시연 걷기는 2족 소형이고 품질 판정 기록이 없다. 보스의 무게감 기준에 미치는지 근거가 없다(추정). 네 발 걸음새 생성은 워크플로 조사의 `Locomotor`가 더 가깝다. 클립 위에 발 지면 맞춤과 꼬리 물리를 얹는 것은 맞다(추정) |
| 선회(45°, 180°) | 보정만 된다 | 회전 변화량으로 척추와 꼬리를 반대로 굽히는 층(18:56)이 선회 클립의 뻣뻣함을 줄인다(추정). 선회 동작 자체는 만들지 못한다 |
| 큰 단발 공격 | 만들지 못한다 | 생성 수단이 아니다. 물기 방향을 플레이어 쪽으로 조금 비트는 가산 층으로는 쓸 수 있다. The Ancient One의 조준 층이 그 예다(확인(읽음), 적용은 추정) |
| 비행, 이륙 | 해당 없다 | 날개는 흐느적거리는 물리뿐이다(확인(내레이션)) |
| 피격 반응, 사망 | 영상에 없다 | 물리로 섞는 방식은 Physics Control이 맞다(워크플로 조사). 이 영상의 RigidBody 노드 요령(질량 분배, 약한 모터)은 그때 참고가 된다(추정) |
| 대기와 바라보기 | 가장 맞다 | 바라보기, 눈 깜빡임, 꼬리 흔들림을 모든 클립 위에 얹는다(추정). 우리 드래곤에는 눈과 눈꺼풀 본이 있다([owned-fab-assets.md](owned-fab-assets.md)) |

## 판단

조사자는 이 방법을 클립 제작 수단으로 쓰지 말라고 판단한다. 런타임 층으로는 일부를 가져올 가치가 있다고 본다. 둘 다 추정이다. 결정은 ADR에 쓴다.

### 클립 제작에 쓰지 않는 이유

1. 생성형 AI가 없다. 프로젝트의 생성 목적에 직접 기여하지 않는다.
2. 시연이 우리 품질 기준과 멀다. 두 발 소형 캐릭터이고, 발표자 스스로 애니메이션 실력이 부족하다고 했다.
3. 공격, 비행, 이륙처럼 비어 있는 큰 클립을 만들지 못한다.
4. Post Process AnimBP의 결과를 클립으로 굽는 경로를 확인하지 못했다.
5. FBIK Control Rig를 Sequencer에서 키로 찍는 경로는 있다(08:01, The Ancient One). 그러나 그것은 Blender 컨트롤 리그 대신 언리얼 IK 리그로 키를 찍는 일이다. 생성 수단이 아니라 키를 찍는 도구가 바뀌는 것이다(추정).

### 런타임 층으로 가져올 이유

1. 오늘 시험의 결함 하나(머리 고정)를 클립 밖에서 푸는 구체적인 방법이다.
2. 엔진 기능이고 플러그인이 이미 켜져 있다. 비용과 다운로드가 없다.
3. 같은 시기 Epic의 큰 보스가 손으로 만든 애니메이션 위에 같은 층을 얹었다.
4. 층마다 끌 수 있어 디버그와 비교가 쉽다(확인(내레이션)).
5. 꼬리 본 수가 시연과 같다. 물리 설정 요령을 그대로 시험할 수 있다.

### ADR이 필요한가

| 쓰임 | ADR 0014 | 필요한 것 |
|---|---|---|
| 런타임 층(바라보기, 꼬리 물리, 선회 기울기, 지면 맞춤) | 건드리지 않는다. 0014는 클립 제작 절차다 | 새 시스템이라 스펙이 필요하다. 층 구성이 되돌리기 어려우면 별도 ADR이 필요하다(추정) |
| 절차적 동작을 클립에 구워 넣기 | 0014의 4단계("스크립트가 키를 넣는다")와 다른 제작 수단이 된다 | 새 ADR이 필요하다(추정) |
| FBIK Control Rig를 Sequencer에서 키로 찍기 | 0014의 4단계는 드래곤 에셋의 Blender 컨트롤 리그에 키를 넣는다 | 새 ADR이 필요하다(추정). FK만 쓴 Sequencer 경로는 IK가 없어 발이 43~104cm 미끄러졌다([asset-sourcing.md](asset-sourcing.md)). FBIK 리그가 그 공백을 메울 수 있다(추정) |

## 가장 작은 시험

런타임 층은 새 시스템이다. 아래 시험은 스펙 초안의 재료다. 빌드와 에디터 작업이 들어가므로 위임 워크트리 하나를 배정받아 그 에디터에서 한다.

드래곤 AnimBP는 아직 없다. `Content/_BossFight/Dragon/`에는 `Data`, `Materials`, `Physics`만 있다(확인(읽음)). M2a 드래곤 구성은 미뤄졌다(옛 roadmap). 시험은 `Content/_BossFight/Scratch/`의 임시 AnimBP로 하거나 M2a를 기다린다.

### 시험 1. 드래곤 머리의 플레이어 바라보기

1. 임시 드래곤 AnimBP의 시퀀스 재생 뒤에 Control Rig 노드 하나를 둔다.
2. Control Rig는 `Neck_01`~`03`과 `Head`만 돌린다. Aim 결과에 거리 가중치와 내적 가중치를 곱한다.
3. 목표 위치와 가중치 입력은 C++ AnimInstance가 채운다. 목표 선택 판단은 C++에 둔다.
4. 입력 클립은 원본 `BattleReady`와 `Walk`다.
5. 플레이어를 드래곤 둘레로 한 바퀴 돌게 하고 PIE 영상을 남긴다.

잴 것은 다음과 같다.

- 머리 방향과 플레이어 방향의 각도 차이
- 플레이어가 등 뒤로 넘어갈 때 머리 각속도의 최댓값(튐 여부)
- 가중치가 0과 1 사이를 오가는 데 걸린 시간
- 사용자가 영상을 보고 받아들이는지

### 시험 2. 꼬리 RigidBody

시험 1이 통과하면 한다. 꼬리 전용 피직스 에셋을 만들어 `OverridePhysicsAsset`으로 준다. 영상의 요령(질량을 부모 쪽으로, 자식 질량 감소, 약한 모터)을 따른다. `90L_Slow`와 `Walk`에서 꼬리 끝의 지연과 떨림을 잰다.

## 사용자와 정할 것

1. Control Rig 그래프의 수식(가중치, 보간)이 ADR 0003의 "로직"에 드는지. 지금 예외는 AnimBP의 애님 그래프뿐이다.
2. 물리로 흔든 꼬리를 Hitzone 판정 위치에 반영할지.
3. 런타임 층을 M2의 드래곤 구성에 넣을지, M4 폴리시로 미룰지.

## 확인하지 못한 것

- 장면 프레임 64장 가운데 20장만 봤다. 위의 빈 구간은 내레이션으로만 안다.
- 영상의 프로젝트 파일 공개 여부. 포럼 질문의 답글을 읽지 못했다.
- 121본 리그에서 PBIK의 CPU 비용. 영상에 수치가 없다.
- 영상 설정 이름과 5.9 PBIK 설정 이름의 정확한 대응.
- 네 발 이펙터를 한 솔버에 넣었을 때의 안정성.
- Post Process AnimBP나 런타임 층의 결과를 애님 시퀀스로 굽는 방법.
- 블로그가 가리키는 Inside Unreal 방송 "Motion Warping and Full-Body IK". 보지 않았다.

## 출처

- 영상: https://youtu.be/Z8eqaFG7lZQ (Unreal Engine 채널, 2021-08-24)
- Epic 블로그: https://www.unrealengine.com/en-US/blog/full-body-ik-procedural-dragon-animations (Andreas Suika, 2021-08-25)
- Epic 블로그: https://www.unrealengine.com/tech-blog/animating-and-rigging-the-robot-in-valley-of-the-ancient (Jeremiah Grant, 2021-08-05)
- 포럼: https://forums.unrealengine.com/t/full-body-ik-procedural-dragon-animations-where-is-the-project/1185435
- 엔진 소스: `Engine/Plugins/Experimental/FullBodyIK/FullBodyIK.uplugin`, `Source/PBIK/Public/RigUnit_PBIK.h`, `PBIK_Shared.h`, `Core/PBIKSolver.h`, `Source/FullBodyIK/Private/RigUnit_FullbodyIK.h`, `Plugins/Animation/IKRig/Source/IKRig/Public/Rig/Solvers/IKRigFullBodyIK.h`, `Source/Runtime/AnimGraphRuntime/Public/BoneControllers/AnimNode_RigidBody.h`, `Plugins/Animation/ControlRig/Source/ControlRig/Private/AnimNode_ControlRigBase.cpp`
- 프로젝트: `BossFight.uproject`, `옛 스펙 2026-12-09-dragon-setup`(초안)
