# C++ 작성 규칙

C++ 파일을 쓰거나 고칠 때 지킨다. 리뷰어는 이 문서를 기준으로 지적한다.

## 로직의 자리

- 게임 로직은 전부 C++로 쓴다. 블루프린트 이벤트 그래프에 로직을 넣지 않는다. AnimBP의 애님 그래프는 예외다.
- 블루프린트와 에셋은 데이터와 콘텐츠만 담는다. DataAsset, GameplayEffect, 몽타주, StateTree 에셋, AnimBP, 위젯 레이아웃, 값만 채우는 C++ 파생 블루프린트가 여기에 든다.
- 보스 AI의 판단 구조(문턱, 계층, 전이)는 StateTree 에셋에 둔다. C++ 노드는 범용 부품으로 쓴다([ADR 0023](../decisions/0023-boss-statetree-owns-the-decision-structure.md), [ADR 0026](../decisions/0026-boss-statetree-owns-pattern-choice-too.md)).
- 튜닝할 수치는 코드에 하드코딩하지 않는다. 아래 "튜닝 값"대로 에셋으로 뺀다.
- 전투 코드는 카메라에 요청만 보낸다. Gameplay Cameras 플러그인 API를 직접 부르지 않는다([ADR 0006](../decisions/0006-gameplay-cameras-plugin-behind-a-request-boundary.md)).
- VFX, SFX, 셰이크, 히트스톱은 GameplayCue로 낸다. 어빌리티 안에서 직접 스폰하지 않는다.

## 용어

- 식별자, 게임플레이 태그, 데이터 에셋 이름에는 소울라이크 장르의 용어를 쓴다(Stamina, Guard, Flask, Lock-On). 목록은 [glossary.md](../../glossary.md)에 있다.
- 특정 게임의 고유 명사(지명, 인물, 아이템 이름)는 쓰지 않는다.

## 이름

- 새 C++ 타입은 엔진 접두사 뒤에 `BF`를 붙인다(`ABFCharacterBase`, `UBFGameplayAbility`, `FBFLockOnPoint`, `EBFLocomotionGait`, `IBFTargetable`).
- 예외는 둘이다. `BF` 이름을 가진 클래스의 private 중첩 타입과 `BF` 이름을 가진 네임스페이스 안의 테스트 지역 타입에는 `BF`를 붙이지 않는다(`UBFHitSweepComponent::FWindow`, `BFInputBufferTestData::FFixture`). 엔진 접두사는 붙인다. 최상위 타입과 public 타입에는 `BF`를 붙인다.
- 태그, 폴더, 에셋의 이름은 [overview.md](../../architecture/overview.md)의 "폴더"와 "명명"을 따른다.

## 클래스 선언

- 엔진과 엔진 플러그인의 함수를 `override`할 때는 엔진 선언과 같은 접근 수준에 둔다. 접근 수준은 클래스마다 다르므로 엔진 헤더에서 확인한다. 접근 수준이 달라도 컴파일러, UBT, UHT는 경고하지 않는다.

## 주석

- 주석으로 동작을 설명하지 않는다. 이름과 구조로 드러낸다. 동작을 글로 다시 쓰면 코드가 바뀔 때 글이 어긋난다. 코드로 알 수 없는 이유는 ADR에 쓴다.

## 판단 로직

- 판단 로직은 액터와 컴포넌트 밖의 순수 함수로 뺀다. 함수는 네임스페이스에 둔다(`BFPlayerMovementRules`, `BFStaminaRules`, `BFLockOnTargeting`). 순수 함수는 월드와 액터 없이 자동화 테스트가 확인할 수 있다.
- 순수 함수마다 `Tests/`에 자동화 테스트를 둔다.

## 튜닝 값

- C++ 클래스가 직접 읽는 튜닝 값은 `UBF<주제>Settings` 데이터 에셋에 둔다. 클래스는 `UDataAsset`을 상속하고 `UCLASS(BlueprintType, Const)`로 선언한다. GameplayEffect와 커브 테이블에 두는 값은 그 에셋에 그대로 둔다.
- 프로퍼티는 `EditDefaultsOnly, BlueprintReadOnly`로 선언한다. 범위가 있으면 `ClampMin`과 `ClampMax`를, 단위가 있으면 `Units`를 메타에 적는다.
- 설정 에셋은 `TObjectPtr<const UBF<주제>Settings>`로 참조한다. 이렇게 하면 에디터가 범위와 단위를 보여 주고 코드는 에셋의 값을 바꾸지 못한다.
- 예외는 조정 패널 하나다. 패널은 실행 중에 에셋의 값을 메모리에서만 바꾸고 월드가 끝나면 되돌린다([ADR 0035](../decisions/0035-developer-tuning-panel-in-slateim-changes-assets-in-memory.md)).
- 새 프로퍼티는 조정 패널에 저절로 나온다. 플레이어, 보스, HUD, 게임 모드에서 참조로 닿는 에셋이어야 한다. 패널은 `ClampMin`, `ClampMax`, `Units`를 막대의 범위와 단위로 쓴다.
- 에셋의 값은 쓸 때마다 읽는다. 복사해 두면 패널에서 바꾼 값이 먹지 않는다. 복사가 필요하면 `BFTuningApply`에 다시 넣는 코드를 더한다.

## 디버그 그리기

- 디버그 그리기와 개발자 오버레이의 색과 표현은 엔진 관례를 따른다. 트레이스와 스윕은 안 맞으면 빨강, 맞으면 초록이다(엔진 트레이스 디버그의 기본값). 관례는 엔진 소스에서 확인하고, 관례가 없는 것만 새로 정한다.
