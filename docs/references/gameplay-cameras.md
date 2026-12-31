# Gameplay Cameras 플러그인 레퍼런스

| 항목 | 값 |
|---|---|
| 조사일 | 2026-12-04 |
| 시험일 | 2026-12-05. 옛 스펙 `2026-12-04-gameplay-cameras-trial`(M0b 시험)에서 PIE로 쟀다. |
| 방법 | 엔진 5.9 소스를 직접 읽었다. 엔진을 올리면 다시 확인한다. |
| 플러그인 위치 | `Engine/Plugins/Cameras/GameplayCameras`. 아래 경로는 이 폴더 기준이고, `Public`은 `Source/GameplayCameras/Public`이다. |

| 표시 | 뜻 |
|---|---|
| 확인 | 소스에서 직접 봤다. |
| 실측 | 이 프로젝트의 PIE에서 재서 봤다. 조건은 아래 "M0b 시험 구성"에 있다. |
| 추정 | 소스에서 직접 확인하지 못했고 재지도 않았다. |

## 상태

- 버전 이름은 "0.1"이다.
- `IsExperimentalVersion=true`, `EnabledByDefault=true`이고 베타 표시는 없다(확인, `GameplayCameras.uplugin`).
- 모듈은 `GameplayCameras`(런타임), `GameplayCamerasUncookedOnly`, `GameplayCamerasEditor`이다.
- 의존 플러그인은 EnhancedInput, StateTree, TemplateSequence이다.

## 핵심 개념

| 클래스 | 역할 | 위치 |
|---|---|---|
| `UCameraAsset` | 디렉터 하나, 진입·이탈 전환, 노출 파라미터를 담는다 | `Public/Core/CameraAsset.h` |
| `UCameraRigAsset` | 카메라 노드의 트리, 게임플레이 태그, 전환 | `Public/Core/CameraRigAsset.h` |
| `UCameraNode` / `FCameraNodeEvaluator` | 노드는 데이터 객체와 런타임 평가기로 나뉜다 | |
| `UCameraDirector` / `FCameraDirectorEvaluator` | 매 프레임 어떤 리그를 켤지 정한다 | |
| `FCameraEvaluationContext` | 소유자별 컨텍스트. 변수 테이블과 컨텍스트 데이터 테이블을 가진다 | |
| `UCameraRigTransition` | 조건(리그 일치, 게임플레이 태그), 블렌드 노드, 초기 방향 설정 | |
| `UCameraShakeAsset` | 셰이크 노드의 트리와 블렌드 인·아웃 | |
| `UGameplayCameraComponent` | 카메라 에셋을 실행한다 | |
| `UGameplayCameraRigComponent` | 리그 하나를 실행한다 | |

리그 레이어는 Base, Main, Global, Visual이다(`Public/Core/CameraRigInstanceID.h`).

## 내장 노드

내장 노드는 `Public/Nodes` 아래에 있다. 모두 확인한 것이다.

| 분류 | 노드 | 내용 |
|---|---|---|
| 붐 암 | `BoomArm` | 오프셋, 길이 보간, 입력 슬롯이 있다. 입력 슬롯이 없으면 컨트롤러의 시점 회전을 쓴다. |
| 충돌 | `CollisionPush`, `OcclusionMaterial` | `CollisionPush`는 안전 위치(피벗, 폰, 사용자 변수)를 향해 구체 트레이스를 하고 밀고 당기는 보간이 있다. 비동기 옵션은 한 프레임 늦다. `OcclusionMaterial`도 있다. |
| 구도 | `DollyFraming`, `PanningFraming` | `DollyFraming`은 카메라를 레일 위에서 움직이고 `PanningFraming`은 제자리에서 회전시킨다. 둘 다 화면의 데드 존, 소프트 존, 하드 존을 쓴다. 대상은 `TargetInfos`로 받는다. 대상 정보는 액터와 소켓(본), 가중치, 형태(점, 자동 바운드, 수동 바운드)이다. 컨텍스트 데이터라 실행 중에 바꿀 수 있다. 벡터 변수 `TargetLocation`으로 대상을 줄 수도 있다. |
| 부착 | `AttachToActorGroup`, `AttachToActor`, `AttachToPlayerPawn` | `AttachToActorGroup`은 여러 액터의 가중 중심에 붙는다. |
| LookAt | 없음 | 전용 LookAt 노드는 없다. 가장 가까운 것은 `Public/Actions/AimAtActorCameraAction.h`다. |
| 오프셋과 렌즈 | `Offset`, `SplineOffset`, `FieldOfView`, `SplineFieldOfView`, `LensParameters`, `AutoFocus` | |
| 입력 | `InputAxisBinding2D`, `InputAccumulator2D`, `AutoRotateInput2D`, `DrivenControlRotation` | `InputAxisBinding2D`가 Enhanced Input의 `UInputAction` 배열을 받는다. |
| 감쇠 | `DampenPosition`, `DampenRotation` | 축별로 설정한다. |
| 블렌드 | Linear, Smooth, Easing, Orbit, LocationRotation, Pop | |
| 셰이크 | PerlinNoise(위치와 회전), Envelope, Composite | |

리그에 FOV를 정하는 노드가 없으면 시야각은 39.15°다(실측). `FCameraPose`의 기본값이 `FieldOfView=-1`, 초점 거리 35mm, 센서 폭 24.89mm이기 때문이다(확인, `Public/Core/CameraPose.h:271-306`). 템플릿 캐릭터의 `FollowCamera`는 90°다. 리그마다 `FieldOfView` 노드를 넣는다.

## 디렉터

- 내장 디렉터는 Single, PriorityQueue, StateTree("Activate Camera Rig" 태스크), Blueprint이다(확인).
- Blueprint 디렉터의 `RunCameraDirector`는 `BlueprintImplementableEvent`라 C++로 쓸 수 없다(확인).

### C++ 경로

- C++ 디렉터는 `UCameraDirector`를 상속해 `OnBuildEvaluator`를 재정의한다. 평가기는 `FCameraDirectorEvaluator::OnRun`에서 `OutResult.Add(context, rig)`를 호출한다(확인).
- 예시는 테스트 코드 하나뿐이다. `Source/GameplayCameras/Private/Tests/GameplayCamerasTestObjects.h`의 `UFixedTestCameraDirector`이다.
- 프로젝트 모듈에서 디렉터와 평가기를 만들 수 있다(실측). `UE_DECLARE_CAMERA_DIRECTOR_EVALUATOR`, `UE_DEFINE_CAMERA_DIRECTOR_EVALUATOR` 매크로가 `BossFight` 모듈에서 컴파일되고 링크된다. PIE에서 평가기가 매 프레임 한 번 돈다.
- 에디터의 디렉터 선택 창은 `UCameraDirector` 하위 클래스 가운데 Abstract와 Deprecated가 아닌 것을 받는다(확인, `Source/GameplayCamerasEditor/Private/Helpers/CameraDirectorClassPicker.cpp:17-34`). 프로젝트 클래스는 클래스 목록에 나온다(실측). 선택 창 자체는 모달이라 MCP로 열지 않았다.
- 선택 창은 명령 `ChangeCameraDirector`("Change Camera Director")가 연다. `FillCameraMenu`가 이 명령을 "Camera" 메뉴 구획에 넣는다(확인, `Source/GameplayCamerasEditor/Private/Toolkits/CameraAssetEditorToolkit.cpp:357-364`). 에디터 화면에서 그 메뉴가 어디에 붙는지는 보지 못했다.

### 디렉터에 대상 넘기기

- 리그에 Struct 배열 데이터 파라미터(`FCameraActorTargetInfo`)를 만들고 `PanningFraming`의 `TargetInfos`에 연결한다. 빌드가 DataID를 배정한다(실측).
- 디렉터 평가기는 `FindParameterDefinitionByName`으로 DataID를 찾는다. 그다음 초기 결과의 `ContextDataTable`에 `TrySetArrayDataNum`, `TrySetArrayData`로 쓴다(실측).
- 템플릿 `FCameraContextDataTable::SetStructArrayData`는 프로젝트 모듈에서 링크되지 않는다(실측). 이 호출 하나로 `FArrayEntryHelper` 생성자, `GetRawPtr`, `Resize`, 비공개 `FindEntry` 4개 기호가 풀리지 않았다.
- `AddData`와 `FindEntry`는 템플릿이 아니고 `UE_API`가 없다(확인, `Public/Core/CameraContextDataTable.h:71`, `:282-283`). `AddData`의 링크는 재지 않았다. 내보낸 것은 `TrySetArrayDataNum`, `TrySetArrayData`, `TrySetData`, `SetData`, `TryGetMutableRawDataPtr`이다.
- `FCameraActorTargetInfo`는 API 매크로 없이 선언돼 있지만 `FCameraActorTargetInfo::StaticStruct()`는 프로젝트 모듈에서 링크된다(실측). 시험의 스파이크는 `FindObject<UScriptStruct>`로 찾았다. 그럴 필요는 없었다.
- 본 이름으로 넘기는 경로만 쟀다. `SocketName`으로 넘기는 경로, `VariableTable.SetValue`, 벡터 변수 `TargetLocation`은 재지 않았다.

## 카메라 매니저와 셰이크

- 별도 카메라 매니저는 필수가 아니다. `bRunStandaloneCameraSystem`의 기본값은 true이다. `ActivateCameraForPlayerController`가 `SetViewTarget`을 호출한다(확인, `Private/GameFramework/GameplayCameraComponentBase.cpp:90-122`). 기본 `PlayerCameraManager`에서 뷰 타깃이 `GameplayCameraActor`가 된다(실측).
- 선택 사항인 `AGameplayCamerasPlayerCameraManager`는 다음을 더한다(확인). 이 매니저는 시험하지 않았다.
  - `ActivateGameplayCamera`
  - `StealPlayerController`
  - 모디파이어 리그
  - `StartCameraShakeAsset`
  - `ViewRotationMode`
- 컨트롤 회전을 맞추는 방법은 셋이다(확인).
  - `bSetControlRotationWhenViewTarget`
  - `UGameplayControlRotationComponent`(소스에서 "example"이라고 설명)
  - PreviewUpdate 모드
- 기본 `PlayerCameraManager`와 독립 실행 구성에서 기존 방식 셰이크가 재생된다(실측). `StartCameraShake`로 `UCameraShakeBase`를 틀면 카메라가 움직이고 끝나면 원위치로 돌아온다.
- 같은 구성에서 `UGameplayCameraComponent::StartCameraShakeAsset`으로 `UCameraShakeAsset`도 재생된다(실측).
- `AGameplayCamerasPlayerCameraManager`의 `DoUpdateCamera`도 `ApplyCameraModifiers`를 호출한다(확인, `Private/GameFramework/GameplayCamerasPlayerCameraManager.cpp:454`). 그 매니저에서도 기존 방식 셰이크가 재생될 것으로 추정한다.

## MCP로 에셋 만들기

- 전용 툴셋은 없다(확인, `Engine/Plugins/Experimental/Toolsets`).
- Python `AssetTools.create_asset`과 팩토리로 카메라 에셋, 리그 에셋, 셰이크 에셋을 만든다(실측).
- `ObjectToolset.SetProperties`로 노드의 편집 가능한 값을 바꾼다. 예는 `BoomOffset`, `BlendTime`, `FieldOfView`다(실측). 값은 JSON 문자열로 넘긴다.
- 에셋을 저장하면 PreSave가 빌드를 돌린다(실측).
- 노드 트리와 연결은 내장 툴로 직접 만들 수 없다(실측). 아래 프로퍼티에는 편집 플래그가 없다. `Instanced`인 것도 있고, `UArrayCameraNode::Children`(`Public/Nodes/Common/ArrayCameraNode.h:31`)과 `Connections`처럼 그냥 `UPROPERTY()`인 것도 있다(확인).
  - `UCameraRigAsset::RootNode`
  - `UArrayCameraNode::Children`
  - `EnterTransitions`와 `UCameraRigTransition::Blend`
  - `UCameraAsset::CameraDirector`
  - 데이터 파라미터와 `Connections`
- `ObjectToolset`은 이 프로퍼티를 "not marked for Blueprint or editor access"로 거부한다. Python은 "is protected and cannot be set"으로 거부한다(실측).
- 노드 클래스 대부분은 `UCLASS(MinimalAPI)`로 선언돼 있다(확인). 프로젝트 C++에서 `StaticClass`가 링크된다(실측). `UArrayCameraNode`, `UFieldOfViewCameraNode`, 그리고 `MinimalAPI`가 없는 `UPerlinNoiseLocationShakeCameraNode`로 확인했다.
- 시험에서는 C++ 제작 함수 라이브러리가 `FProperty` 리플렉션으로 이 프로퍼티를 채워 트리를 조립했다. 제작 함수가 필요했던 이유는 편집 플래그가 없어 Python과 `ObjectToolset`이 값을 쓰지 못하기 때문이다. 링크 문제 때문이 아니다. 제작 함수는 스파이크와 함께 지웠다. 태그 `spike/gameplay-cameras`에 남아 있다.
- 내장 툴로 완성된 리그를 얻는 길은 하나 있다. `AssetToolset.Duplicate`로 기존 리그를 복제하면 노드 트리 전체가 복사된다(실측). `CR_Free`를 복제했을 때 찾아본 노드 6개가 모두 따라왔다. 노드 구성이 같은 리그를 템플릿에서 복제한 뒤 값만 바꿀 수 있다.

### 에디터에서 손으로 할 일

제작 함수 없이 MCP만 쓰고 템플릿 리그도 없으면 사용자가 에디터에서 다음을 한다.

1. 리그 에디터에서 노드를 추가하고 루트와 자식으로 연결한다.
2. 리그의 진입 전환과 블렌드 노드를 만든다.
3. 리그에 인터페이스 데이터 파라미터를 만들고 노드 핀에 연결한다.
4. 카메라 에셋의 디렉터 클래스를 고른다.
5. 셰이크 에셋의 루트 노드와 하위 셰이크 노드를 만든다.

값 채우기, 리그 지정, 저장은 MCP로 한다.

## 알려진 문제

### `PanningFraming`의 패닝 플래그

`CanPanLaterally`, `CanPanVertically` 리더는 초기화만 되고 읽히지 않는다(확인, `Private/Nodes/Framing/PanningFramingCameraNode.cpp:35-36`). 두 값을 꺼도 패닝은 두 축 모두로 일어난다.

### 컨트롤 회전 되쓰기와 패닝

`bSetControlRotationWhenViewTarget=true`와 `PanningFraming`을 함께 쓰면 피치가 진동한다(실측). 진동 폭은 약 ±15°, 주기는 약 30프레임이었다.

- 패닝 회전은 들어온 포즈에 더하는 상대 오프셋이다(확인).
- 붐 암은 컨트롤 회전을 읽는다. 되쓰기가 켜져 있으면 그 회전에 이미 오프셋이 들어 있다.
- 그래서 오프셋이 두 번 더해진다.

우회는 되쓰기를 끄는 것이다. 그러면 대상 쪽으로 몸을 돌리는 일을 게임 코드가 한다. 시험에서는 요청 컴포넌트가 컨트롤 yaw를 대상 쪽으로 `RInterpTo`(속도 8)로 돌렸다. 패닝은 구도만 맞춘다. 이 방식에서 피치 진동은 없었다. 다만 스트레이프 중 피치가 0.5°에서 4.7° 사이로 천천히 움직였다.

### 구도 기본값과 컨트롤 yaw 회전

M1a에서 기본값(`DeadZone` 0.2, `ReframeDampingFactor` 10, `ReengageTime` 1초)으로 록온하면 카메라가 대상을 지나쳤다가 돌아왔다(실측). 화면 밖 왼쪽 40°에서 록온하면 대상이 화면 x 0.67까지 넘어갔다. 그 뒤 대상이 데드 존 안에 남아 가운데로 돌아오지 않았다.

- 원인은 재정렬이 늦게 붙는 것이다. 게임 코드가 컨트롤 yaw를 돌리는 동안 패닝 오프셋이 `ReengageTime` 동안 천천히 따라간다.
- `DeadZone` 0.02, `ReframeDampingFactor` 30, `ReengageTime` 0.1초에서 넘어감은 6px 이하였다.
- `ReengageTime`을 0으로 두면 엔진 ensure가 난다(실측, `BaseFramingCameraNode.cpp:297`). 데드 존에서 빠져나올 때 0으로 나눈다.

## M0b 시험 구성

- 레벨은 `/Game/_BossFight/Maps/Sandbox`, 폰은 템플릿 `BP_ThirdPersonCharacter`이다.
- 카메라 매니저는 기본 `PlayerCameraManager`이고 독립 실행 구성이다.
- 드래곤 `SK_Dragon`(스케일 1.0)을 (4000,0,0), yaw 90에 두고 `AS_Dragon_BattleReady`를 반복했다.
- 리그 3개를 썼다.
  - `CR_Free`는 `FieldOfView` 90, `AttachToPlayerPawn`, `BoomArm`(오프셋 -400,0,60), `CollisionPush`이다.
  - `CR_LockOn`은 `CR_Free`에 `PanningFraming`을 더했다. 대상은 데이터 파라미터 `LockOnTargets`로 받는다.
  - `CR_Fixed`는 `FieldOfView` 90, 월드 위치 (900,900,500), 월드 회전 피치 -20 yaw -135이다.
- 세 리그 모두 진입 전환이 SmoothBlend 0.6초다.
- 증거 자료는 저장소에 없다.

## M0b 시험 결과

| 항목 | 결과 | 잰 값 |
|---|---|---|
| C++ 디렉터 | 된다 | 빌드 경고 0. 디렉터 평가기가 23972프레임에 23972회 돌았다. 선택 창은 열어 보지 않았다 |
| 자유 리그 | 된다 | 마우스 `IA_MouseLook`과 패드 `IA_Look`이 컨트롤 회전을 거쳐 카메라를 돌린다. 벽 앞에서 카메라가 벽 면 10cm 앞(y=-420)에 멈췄다. 막지 않으면 y=-533.5다 |
| 록온 리그 | 조건부 | FOV 노드, 되쓰기 끔, 게임 쪽 컨트롤 yaw 회전이 있으면 된다. 8초 스트레이프 동안 1초 간격 표본 9개에서 대상 화면 y 0.486~0.519, 폰 화면 y 0.731~0.786 |
| 전환 요청과 경계 | 된다 | 요청 컴포넌트에 `GameplayCameras` 포함이 없다. 록온 진입 블렌드에서 프레임당 최대 0.39°였다. 해제 블렌드는 dt 합 0.599초에 끝났다 |
| 지점 전환 | 된다 | 본 Head, Spine_02, Tail_04, Hand_l 사이 전환에서 프레임당 최대 0.32~2.29°였다. 2초 뒤 지점이 화면 중앙(0.5±0.01)에 왔다 |
| 기존 방식 셰이크 | 된다 | 카메라 로컬 Z ±10을 0.999초 동안 냈다. 월드 dz 9.85, dx 1.74(피치 -10°) |
| 셰이크 에셋 | 된다 | Perlin XYZ 진폭 10으로 0.989초 동안 dx 8.78, dy 23.78, dz 17.61 |
| MCP 에셋 제작 | 조건부 | 내장 툴로는 에셋 생성, 값 채우기, 기존 리그 복제까지 된다. 새 노드 트리와 연결은 C++ 제작 함수나 에디터 손작업이 필요하다 |
| 고정 구도 리그 전환 | 된다 | 진입 0.601초, 복귀 0.596초에 목표 위치에 닿았다 |

### 시험에서 본 것

- Hand_l로 바꿀 때는 yaw가 거의 그대로(0.69°)라 패닝만 움직였다. 전환 뒤 90프레임 동안 피치가 7.4° 바뀌었고 첫 프레임들의 변화는 0.04°에서 0.29°로 늘었다. 한 프레임 튐이 없다는 가장 깨끗한 예다.
- 지점 전환 직전 프레임에 0.2초 이상 멈춤이 있으면 한 프레임에 7.28°, 21.21°가 바뀌었다. 멈춤은 스크린샷 캡처가 만들었다. 요청 컴포넌트의 `RInterpTo`는 속도×dt가 1 이상이면 한 프레임에 끝난다(8×0.21). 이 튐은 스파이크 코드의 것이다.
- 같은 마우스 주입(`IA_MouseLook` x=-150, 1초)의 결과가 달랐다. part3에서는 83프레임 동안 프레임당 -15°로 합 -1245°였다. part2에서는 dt 0.39초인 한 프레임에만 -26.25°가 들어갔다. 원인은 확인하지 못했다. 이 값은 감도로 쓰지 않는다.
- 폰을 벽에 붙이면 카메라가 폰 쪽으로 당겨져 캐릭터 메시 안에 들어갔다. 벽은 뚫지 않았지만 캐릭터가 화면을 가렸다. FOV 노드를 넣기 전 구성에서 봤다.
- FOV 90 구성에서도 폰이 벽에 붙으면(벽 면에서 50cm) 캐릭터가 화면을 가렸다. 카메라는 벽 면에서 10cm 앞에 멈췄다(실측, 검증 세션).
- 뷰포트 녹화를 시작하면 0.15~0.2초 멈춤이 생긴다(실측, 검증 세션 dt 0.196). 녹화 시작 직후의 프레임별 수치는 쓰지 않는다.
- 셰이크와 고정 구도는 자유 리그에서만 쟀다.

## M0b 판단용 요약

플러그인을 유지할지는 사용자가 정한다. 아래는 그 판단의 근거다.

### 유지에 찬성하는 근거

- 대형 보스의 다중 록온 지점이 데이터로 된다. 본 이름만 바꿔 넣으면 구도가 따라간다.
- 리그 전환 블렌드가 기본으로 있다. 록온, 해제, 고정 구도 진입과 복귀를 같은 방식으로 블렌드했다.
- 요청 경계가 성립한다. 게임 코드는 `GameplayCameras` 헤더 없이 요청만 보낸다. ADR 0006의 경계와 맞는다.
- 기존 방식 셰이크가 그대로 재생된다. GameplayCue에서 셰이크를 낼 때 플러그인에 묶이지 않는다.
- 충돌 회피, 구도 존, 감쇠, 셰이크 노드가 이미 있다.

### 유지에 반대하는 근거

- 실험 단계(0.1)이고 매 릴리스에 API가 바뀐다.
- `PanningFraming`에 버그가 둘 있다. 패닝 플래그가 무시되고, 컨트롤 회전 되쓰기와 함께 쓰면 진동한다.
- 컨텍스트 데이터 표의 템플릿 `SetStructArrayData`가 프로젝트 모듈에서 링크되지 않는다. 구조체 배열은 내보낸 `TrySetArrayDataNum`, `TrySetArrayData`로 쓴다.
- MCP 내장 툴로 새 노드 트리를 만들 수 없다. 템플릿 리그를 복제하거나, 자체 제작 함수를 두거나, 사용자가 에디터에서 노드를 잇는다.
- 기본 FOV가 39.15°라 FOV 노드를 빠뜨리면 바로 구도가 깨진다.
- 엔진 템플릿과 샘플에 사용 예가 없다. 문제를 만나면 엔진 소스를 읽어야 한다.

### 스프링 암으로 돌아갈 때 잃는 것

- 데이터 기반 다중 대상 구도. `PanningFraming`의 데드 존, 소프트 존, 하드 존을 C++로 다시 만든다.
- 리그 사이 블렌드. 블렌드 시간과 곡선을 카메라 매니저나 뷰 타깃 블렌드로 다시 만든다.
- 고정 구도 리그를 에셋으로 두는 방식. 고정 구도는 카메라 액터와 `SetViewTargetWithBlend`로 바꾼다.
- `CollisionPush`의 안전 위치 선택과 보간. 스프링 암의 충돌 검사로 바꾼다.
- 셰이크 에셋. 기존 방식 셰이크는 스프링 암에서도 그대로 쓴다.

### 컷신 카메라에 대한 근거

- 정적인 고정 구도 리그에 들어갔다 나오는 것은 리그 전환으로 된다. 블렌드는 0.6초 설정대로 끝났다.
- 움직이는 카메라와 시퀀서 연동은 시험하지 않았다.
- 결정은 M3에서 한다.

### GameplayCue에서 셰이크를 부르는 쪽

기존 방식 `UCameraShakeBase`가 맞다. GameplayCue는 `PlayerCameraManager::StartCameraShake`만 부르면 된다. 셰이크 에셋은 `UGameplayCameraComponent`나 `AGameplayCamerasPlayerCameraManager`를 알아야 해서 경계를 넘는다.

## 이 프로젝트에서 확인할 것

M0의 카메라 검증에서 확인했다. 결과는 위 "M0b 시험 결과"에 있다.

- 프로젝트 모듈의 C++ 디렉터가 에디터에서 선택되고 동작하는가. 동작한다. 클래스 목록에 나오지만 선택 창은 눈으로 보지 않았다.
- 구도 노드에 드래곤의 소켓 여러 개를 실행 중에 바꿔 넣을 수 있는가. 본 이름으로 바꿔 넣을 수 있다. 소켓 이름 경로는 재지 않았다.
- 기존 방식의 카메라 셰이크가 재생되는가, 아니면 `UCameraShakeAsset`으로 만들어야 하는가. 기존 방식이 재생된다. 셰이크 에셋도 재생된다.
- 카메라 리그 에셋을 MCP로 만들 수 있는가. 에셋 생성, 값 채우기, 기존 리그 복제가 된다. 새 노드 트리와 연결은 C++ 제작 함수나 에디터 손작업이 필요하다.
