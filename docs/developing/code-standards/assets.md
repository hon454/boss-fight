# 에셋 규칙

에셋을 만들거나 가져오거나 고칠 때 지킨다.

## 콘텐츠 폴더

근거는 [ADR 0040](../decisions/0040-split-content-by-origin-and-keep-unused-fab-assets-out-of-git.md)에 있다.

`Content/`는 비공개 저장소 `boss-fight-content`의 서브모듈이다. 근거는 [ADR 0041](../decisions/0041-content-is-a-private-submodule-that-the-factory-tools-handle.md)에 있다.

- 에셋을 고치면 `Content` 안에서 먼저 커밋한다. 이어서 메인 저장소에 `Content`가 가리키는 커밋을 커밋한다.
- 일감의 에셋 커밋은 Content의 `item/Q-NNN` 브랜치에 쌓는다. 순서는 [workspaces.md](../workspaces.md)의 "Content가 서브모듈일 때"에 있다.
- 커밋한 뒤 `Tools\Check-Content.ps1 -Workspace <작업 공간>`이 `ok`를 내는지 본다.
- `Content`에 추적하지 않는 파일이 있으면 테스트 기록과 병합이 거절된다. `Fab/`, `_Fab/`, `Scratch/`, `Developers/`, `Collections/`는 Content 저장소의 `.gitignore`가 뺀다.

| 폴더 | 담는 것 | 규칙 |
|---|---|---|
| `Content/_BossFight/` | 이 프로젝트의 에셋. 구매 에셋에서 만든 수정본과 파생물(클립 사본, 몽타주)도 여기에 둔다 | 게임플레이 큐와 데이터 에셋은 이 폴더에만 둔다. 게임은 이 폴더에서만 큐를 찾고, 조정 패널은 이 폴더의 데이터 에셋만 보여 준다 |
| `Content/_ThirdParty/<에셋 이름>/` | 게임이나 조립 스크립트가 쓰는 구매 에셋과 무료 에셋. Fab과 Epic에서 가져온 것이다 | 원본 데이터(지오메트리, 본, 애니메이션 키, 텍스처 픽셀)는 고치지 않는다. 임포트 설정과 연결 설정(텍스처 압축, 머티리얼 슬롯, 피직스 에셋 지정)은 바꿀 수 있고, 바꾼 것은 출처 표에 적는다. 공개 저장소에 올릴 수 없다 |
| `Content/_Fab/` | 아직 쓰지 않는 구매 에셋과 무료 에셋, 엔진 템플릿의 마네킹 | Git이 추적하지 않는다. 언제든 지울 수 있어야 한다. 다른 폴더의 에셋과 조립 스크립트가 참조하지 않는다 |
| `Content/Fab/` | Fab에서 새로 받은 에셋이 들어오는 자리 | `Content/_Fab/`과 같은 규칙을 따른다 |

엔진 템플릿의 폴더(`Variant_Combat`, `ThirdPerson`, `LevelPrototyping`)는 2026-12-30에 지웠다.

이름과 폴더 구조는 [overview.md](../../architecture/overview.md)의 "폴더"와 "명명"을 따른다.

### 새 에셋을 둘 자리

| 에셋 | 자리 |
|---|---|
| 직접 만든 것, 구매 에셋의 파생물, 생성형 AI로 만든 것 | `Content/_BossFight/` |
| 쓰기로 한 구매·무료 에셋과 그 에셋이 참조하는 에셋 | `Content/_ThirdParty/<에셋 이름>/` |
| 아직 쓰지 않는 구매·무료 에셋 | `Content/_Fab/<에셋 이름>/` |
| 쓸지 정하지 않은 임시 에셋 | `Content/_BossFight/Scratch/` |

- `<에셋 이름>`은 받은 폴더의 이름을 그대로 쓴다.
- Epic 런처로 받은 에셋은 `Content/<에셋 이름>/`에 들어올 수 있다. 그러면 에디터에서 `Content/_Fab/<에셋 이름>/`으로 옮긴다.

### 쓰는 구매 에셋을 꺼내는 순서

`_Fab/`이나 `Fab/`의 에셋을 쓰기로 하면 다음 순서로 옮긴다.

1. 쓸 에셋을 에디터의 이동 기능으로 하나씩 옮긴다. 자리는 `Content/_ThirdParty/<에셋 이름>/`의 같은 하위 경로다.
2. 옮긴 에셋이 참조하는 에셋도 같은 방법으로 옮긴다.
3. 옛 자리에 남은 리다이렉터를 정리한다. 리다이렉터를 참조하는 에셋을 먼저 다시 저장한다. 그다음 리다이렉터를 지운다.
4. 에셋 검사를 돌린다. `Fab reference` 오류가 나오면 오류에 적힌 에셋을 2번부터 옮긴다. 오류가 0개가 될 때까지 되풀이한다.
5. 같은 변경에서 출처 표에 행을 더하거나 고친다.

- 여러 에셋을 한 번의 호출로 옮기지 않는다. 2026-12-30에 폴더 하나의 25개를 한 번에 옮겼을 때 `SK_Dragon`과 그 스켈레톤의 옛 자리에 사본이 남았다. 까닭은 확인하지 못했다. 하나씩 옮겼을 때는 남지 않았다.
- 탐색기나 `git mv`로 옮기지 않는다. 에셋이 서로를 옛 경로로 찾아 참조가 끊긴다.
- 리다이렉터의 파일만 지우지 않는다. 그것을 참조하던 에셋의 참조가 끊긴다.
- 원본 데이터를 바꿔야 하면 `Content/_BossFight/`에 사본을 만들어 고친다.

## 자동으로 검사하는 규칙

Data Validation 검사기가 `Content/_BossFight/`와 `Content/_ThirdParty/`의 에셋을 검사한다. `Content/_BossFight/Scratch/`는 검사하지 않는다. 검사기를 돌리는 방법은 [testing.md](testing.md)의 "에셋 검사"에 있다.

| 오류 문구의 이름 | 검사하는 폴더 | 규칙 |
|---|---|---|
| `Fab reference` | `_BossFight/`, `_ThirdParty/` | `Content/Fab/`과 `Content/_Fab/`의 에셋을 참조하지 않는다. Git이 두 폴더를 추적하지 않아서 다른 작업 공간에서 참조가 끊긴다 |
| `Temporary reference` | `_BossFight/` | `Scratch/`와 엔진 템플릿 폴더의 에셋을 참조하지 않는다. Git이 `Scratch/`를 무시해서 다른 워크트리에서 참조가 끊긴다. 템플릿 폴더는 지웠고, 다시 들여오면 이 규칙이 잡는다 |
| `Broken reference` | `_BossFight/` | 없는 에셋을 참조하지 않는다. C++ 모듈(`/Script/`)과 `/Engine/Transient`는 보지 않는다 |
| `Name` | `_BossFight/` | 에셋 이름은 [overview.md](../../architecture/overview.md)의 "에셋 접두사" 표를 따른다. 표에 없는 종류는 보지 않는다 |

### 예외

끊긴 참조의 예외는 `BFAssetRules.cpp`의 `AllowedBrokenReferences`에 에셋과 없는 경로를 한 쌍으로 적는다. 에셋이 그 경로를 더 참조하지 않으면 테스트가 실패한다. 그때 그 쌍을 지운다.

지금 예외는 `SKEL_DarkKnight`가 가리키는 `/Game/Characters/Mannequins/Meshes/SKM_Quinn`과 `/Game/DF_KNIGHT/MESHES/DEFAULT/SKM_Manny`다. 두 경로에는 지금 에셋이 없다. 사용자가 2026-12-23에 정했다.

## 출처

- 직접 만들지 않은 에셋(Fab 구매, 무료, 생성물)을 추가하면 같은 변경에서 [asset-provenance.md](../../architecture/asset-provenance.md)의 표에 행을 더한다.
- 긴 프롬프트와 생성 원본은 저장소에 넣지 않는다. 공유 폴더의 `Private/SourceArt/Generated/<이름>/`에 둔다. 공유 폴더의 자리는 [workspaces.md](../workspaces.md#공유-폴더)에 있다.

## 생성과 구매

- SFX를 비롯한 에셋 공백은 생성형 AI로 만드는 것을 먼저 시도한다. 생성은 이 프로젝트의 주요 목적 가운데 하나다. VFX와 배경은 구매 후보도 처음부터 함께 본다([ADR 0033](../decisions/0033-generate-sfx-first-but-weigh-purchases-for-vfx-and-backgrounds.md)).
- 생성물도 다른 에셋과 같은 규칙과 판정을 거친다.
- 추가 AI 모델, 유료 생성 서비스, 에셋 구매는 쓰기 전에 사용자와 정한다. 계정 생성, 로그인, 결제는 사용자가 한다.

## 조립 스크립트

- 에셋을 스크립트로 만들거나 다시 만들 때는 `SourceArt/Authoring/` 아래의 조립 스크립트를 쓰고 고친다. 손으로 고친 에셋은 다음 실행 때 덮인다.
- 공유 폴더의 원본을 읽는 스크립트는 `SourceArt/Authoring/shared_sources.py`로 경로를 얻는다. 첫 에셋을 바꾸기 전에 모든 원본이 있는지 확인한다.
- 스크립트의 출력(측정값, 촬영 영상)은 그 워크트리의 `context/out/<스크립트 이름>/`에 쓴다.
- `delete_asset`은 `True`를 돌려주고도 파일을 남길 때가 있다. 지운 뒤에 파일이 없어졌는지 `git status`로 확인한다. 남아 있으면 파일을 지운다.
- 텍스처의 `srgb`는 `set_editor_property('srgb', ...)`로 바꾼다. `texture.srgb = ...`는 엔진에 변경을 알리지 않는다.
- 애니메이션 클립 작업은 [animation-authoring.md](../../architecture/animation-authoring.md)를 따른다.

## 조정 패널의 JSON

사용자가 조정 패널에서 바꾼 값을 JSON으로 넘기면 원본에 옮긴다. 항목마다 에셋 경로(`asset`), 프로퍼티(`property`), 바꾸기 전 값(`from`), 바꾼 값(`to`)이 있다.

1. `memo`와 `cheats`를 읽는다. 치트를 켠 채 정한 값이면 보고에 적는다.
2. 에셋에 저장된 지금 값을 읽어 `from`과 견준다. 프로퍼티가 float이면 `from`을 float로 읽어 견준다. float로 읽어 같으면 같은 값이다.
3. 두 값이 다르면 그 항목을 옮기지 않는다. 지금 값과 `from`, `to`를 사용자에게 알린다.
4. `SourceArt/Authoring/`에서 그 에셋을 만드는 조립 스크립트를 찾는다.
5. 스크립트에 그 값이 있으면 스크립트의 값을 `to`로 고치고 다시 돌린다.
6. 스크립트에 그 값이 없으면 에셋의 값만 고쳐 저장한다. 스크립트가 에셋을 새로 만드는 방식이면 스크립트에 그 값을 더한다.
7. 에셋을 다시 읽어 모든 항목이 `to`와 같은지 확인한다.
8. 바뀐 값을 적은 문서가 있으면 함께 고친다. [game-rules.md](../../game-rules.md)와 `docs/architecture/`에서 옛 값을 찾는다.

플레이어와 보스의 HP, Stamina, 공격력의 `asset`은 어트리뷰트의 초기화 이펙트를 가리킨다. 이펙트의 `Modifiers`는 `GetProperties`로 읽어 값을 고치고 `SetProperties`로 통째로 되돌려 쓴다. 이때 이름에 `Channel`이 든 칸을 지운다. 남기면 쓰기가 실패한다.
