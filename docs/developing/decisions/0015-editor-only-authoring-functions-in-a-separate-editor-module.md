---
status: accepted
date: 2026-12-07
supersedes: []
superseded-by: null
---

# 0015. 제작 함수는 별도 에디터 모듈에 둔다

AnimBP의 스테이트 머신을 스크립트로 만들려면 `AnimGraph` 같은 에디터 전용 모듈이 필요한 상황에서, 런타임 모듈에 에디터 의존성이 섞인다는 우려를 마주해, 새 에디터 모듈 `BossFightEditor`를 만드는 쪽을 택하고 `BossFight.Build.cs`의 `Target.bBuildEditor` 조건부 의존성을 택하지 않았다. 런타임 모듈이 에디터 코드를 모르게 하기 위해서이며, 모듈이 하나 늘고 기존 제작 함수를 모두 옮겨야 한다는 점을 받아들인다.

## 맥락과 문제

- 에셋은 `SourceArt/Authoring/`의 스크립트가 만든다. MCP와 파이썬으로 안 되는 일은 C++ 제작 함수가 맡는다.
- 지금 제작 함수는 런타임 모듈 `BossFight` 안에 `WITH_EDITOR`로 감싸여 있다. 엔진 런타임 모듈의 타입만 썼기 때문에 가능했다.
- 스테이트 머신 제작은 `UnrealEd`, `AnimGraph`, `BlueprintGraph`가 필요하다. 거리 커브 굽기는 `AnimationModifiers`, `AnimationBlueprintLibrary`가 필요하다. 모두 에디터 전용 모듈이다.
- 전제 확인(스펙 `2026-12-06-locomotion-speed-stop-state-machine`)에서 조건부 의존성 구성으로 에디터 타깃과 게임 타깃이 빌드됐다.

## 검토한 선택지

1. `BossFight.Build.cs`에 `Target.bBuildEditor` 조건부 의존성을 둔다.
2. 새 에디터 모듈 `BossFightEditor`를 만든다.

## 결정

선택지 2. 사용자가 2026-12-07에 정했다. 제작 함수는 카메라 것까지 모두 새 모듈로 옮긴다.

| | 조건부 의존성 | 새 에디터 모듈 |
|---|---|---|
| 런타임 모듈의 에디터 의존 | 있다. `WITH_EDITOR`와 빌드 조건으로 가린다 | 없다 |
| UFUNCTION 시그니처 | 에디터 모듈 타입을 쓰면 게임 타깃에서 깨질 수 있다 | 제한이 없다 |
| 바꿀 것 | `Build.cs` 한 곳 | 모듈 폴더, `.uproject`, 타깃 파일, 기존 함수 이동 |
| 전제 확인 | 빌드됐다 | 빌드해 보지 않았다 |

## 결과

- 좋은 점: 런타임 모듈이 에디터 전용 모듈에 기대지 않는다. 제작 함수가 에디터 모듈의 타입을 자유롭게 쓴다.
- 감수할 점: 모듈이 둘이 된다. `UBFAnimationAuthoringLibrary`와 `UBFCameraAuthoringLibrary`를 옮긴다.
- [ADR 0006](0006-gameplay-cameras-plugin-behind-a-request-boundary.md)과의 관계: 0006은 `GameplayCameras` 헤더를 카메라 모듈 안에서만 포함하게 한다. 이 ADR은 그 범위에 `BossFightEditor`의 카메라 제작 함수 파일을 더한다. 사용자가 새 ADR을 따로 쓰지 않고 여기서 정하기로 했다. 전투 코드가 플러그인 API를 직접 부르지 않는다는 0006의 결정은 그대로다.
- 미확인: 새 모듈 구성으로 두 타깃이 빌드되는지.
- 다시 검토할 조건: 새 모듈 구성이 빌드되지 않을 때.
- 지켜지는지 확인하는 방법: 검증 에이전트가 `BossFight.Build.cs`에 에디터 전용 모듈 이름이 있으면 실패로 본다. 런타임 모듈에 제작 함수가 남아 있으면 실패로 본다. `GameplayCameras` 헤더를 포함하는 파일이 `Source/BossFight/Camera/`와 `BossFightEditor`의 카메라 제작 함수 파일 밖에 있으면 실패로 본다. 게임 타깃 빌드가 성공해야 한다.
