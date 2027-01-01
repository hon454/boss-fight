---
name: bossfight-development
description: BossFight 저장소에서 설계, 구현, 리뷰, 빌드, 테스트, 에셋 작업을 하거나 저장소에 관한 질문에 답하기 전에 반드시 불러온다. 작업에 적용되는 지침을 안내하고 작업 전, 작업 중, 작업 후의 절차를 정한다.
---

# BossFight Development

BossFight는 UE 5.9로 만드는 소울라이크 드래곤 보스전 한 판이다. 1인 개발자의 포트폴리오이고, 언제 봐도 완성된 형태를 유지하는 것이 목표다. 규칙 본문은 `docs/`에 있다. 이 스킬은 어디를 읽을지 안내하고, 자주 놓치는 규칙만 다시 적는다.

## 역할

- **공장장**: 메인 워크스페이스(`G:\BossFight`)에서 대기열을 도는 세션이다. `run-factory` 스킬을 따른다.
- **작업자**: 작업 워크트리(`G:\BossFightWorkTree1`, `G:\BossFightWorkTree2`)에서 일감 하나를 맡는 서브에이전트다. 정의는 `.claude/agents/worker.md`에 있고, 워크트리는 브리프로 받는다.
- **리뷰어**: 변경을 읽기만 하는 서브에이전트다. `review-change` 스킬이 부른다.
- **제작 세션**: 사용자가 판마다 보고 말하는 클립, VFX, 소리 제작 세션이다.

낱말의 뜻은 [glossary.md](../../../docs/glossary.md)를 따른다.

## 안내

| 일 | 읽을 것 |
|---|---|
| 대기열을 돌거나, 모드를 바꾸거나, 자리를 비우거나 돌아올 때 | `run-factory` 스킬 |
| 공장장이 C++나 조립 스크립트 변경을 병합 전에 리뷰할 때 | `review-change` 스킬 |
| 영상이나 그림을 보고 고르는 질문을 할 때 | `decision-questionnaire` 스킬 |
| 스펙을 쓰거나 읽을 때 | [specs.md](../../../docs/developing/specs.md) |
| C++를 쓰거나 고칠 때 | [cpp.md](../../../docs/developing/code-standards/cpp.md) |
| 에셋을 만들거나 가져오거나 고칠 때 | [assets.md](../../../docs/developing/code-standards/assets.md) |
| 테스트, PIE, 촬영, 패키징 | [testing.md](../../../docs/developing/code-standards/testing.md) |
| 워크트리, 에디터, MCP, 빌드, 브랜치, 병합, 커밋 형식 | [workspaces.md](../../../docs/developing/workspaces.md) |
| 문서를 쓰거나 고칠 때 | [doc-standards.md](../../../docs/developing/doc-standards.md) |
| 결정과 그 이유를 찾거나 남길 때 | [decisions/](../../../docs/developing/decisions/README.md) |
| 게임 규칙(전투 수치, 판정, 보스 동작) | [game-rules.md](../../../docs/game-rules.md) |
| 모듈 구조, 폴더, 명명 | [overview.md](../../../docs/architecture/overview.md) |
| 애니메이션 클립 작업 | [animation-authoring.md](../../../docs/architecture/animation-authoring.md) |
| 제품 범위와 목표 | [PRD.md](../../../docs/PRD.md) |
| 할 일과 순서 | [worklist.md](../../../docs/worklist.md), [queue.json](../../../docs/queue.json) |
| 사람이 답해야 공장이 도는 일(결정, 승인) | [needs-human.md](../../../docs/needs-human.md) |
| 사용자가 한 판을 플레이하며 볼 물음 | [play-check.md](../../../docs/play-check.md) |
| 아이디어나 범위 밖 발견 | [inbox.md](../../../docs/inbox.md)에 한 줄 덧붙인다 |

## 작업 전

- 자기 작업 공간을 확인한다. 공장장은 `G:\BossFight`, 작업자는 배정받은 워크트리다. 세션 시작 훅이 워크스페이스, 포트, 대기열 상태를 보여 준다.
- 일감의 스펙이나 브리프를 읽는다. 스펙은 `G:\BossFight\context\specs\`에 있다.
- 바꿀 영역의 규칙 문서를 위 안내표에서 찾아 읽는다.

## 작업 중

- 에디터는 `Tools/Editor.ps1 <명령> -Workspace <자기 작업 공간>`으로만 다룬다. 메인 에디터(포트 8000)는 사용자가 직접 지시할 때만 켠다.
- 엔진 도구는 `Editor.ps1 list`로 찾고 `Editor.ps1 call`로 부른다.
- 에셋을 스크립트로 만들면 `SourceArt/Authoring/`의 조립 스크립트를 고치고 다시 돌린다. 출력은 자기 워크트리의 `context/out/`에 둔다.
- 범위 밖에서 발견한 것은 고치지 않고 보고하거나 [inbox.md](../../../docs/inbox.md)에 적는다.

## 작업 후

- 에디터로 하는 단계가 끝나면 자기가 켠 에디터를 바로 끈다. 예외는 [workspaces.md](../../../docs/developing/workspaces.md)의 "언제 끄는가"에 있다.
- 빌드와 자동화 테스트를 `Tools\Run-Tests.ps1`로 돌린다. 이 결과가 병합 조건이다.
- 완료를 보고할 때 근거를 붙인다. 커밋 해시, 실행한 명령, 그 결과다.

## 변경 리뷰

- `Source/`나 `SourceArt/Authoring/`를 바꾼 변경은 병합 전에 공장장이 `review-change` 스킬로 리뷰한다. 작업자는 Run-Tests를 통과시키고 보고하는 데서 멈춘다.

## 변경 제출

- 일감 하나는 `item/Q-NNN` 브랜치에서 하고, 공장장이 `Tools\Merge-Item.ps1`로 스쿼시 커밋 하나로 `main`에 넣는다.
- 커밋은 Conventional Commits 형식이다. 제목은 영어, 본문은 한국어 글머리표다. 예는 [workspaces.md](../../../docs/developing/workspaces.md)에 있다.
- 작업자는 자기 `item/Q-NNN` 브랜치에 커밋한다. `main`에는 공장장만 커밋한다. 그 밖의 세션은 사용자가 요청할 때만 커밋한다.
- `Content/`는 비공개 저장소의 서브모듈이다. 에셋을 고치면 `Content` 안에서 먼저 커밋하고, 이어서 메인 저장소에 가리키는 커밋을 커밋한다. 순서는 [workspaces.md](../../../docs/developing/workspaces.md)의 "Content가 서브모듈일 때"에 있다.

## 자주 놓치는 규칙

- 기능을 끄거나 임시 구현으로 바꿔서 빌드나 테스트를 통과시키지 않는다. 막히면 "막힘"으로 보고한다.
- 근거 없는 완료 보고는 완료가 아니다.
- 사람의 승인과 판정은 그 리비전에만 유효하다. 그 뒤에 바뀌면 다시 받는다.
- 수용 기준을 낮추거나 지우려면 사용자 승인을 받는다.
- 저장소의 파일과 커밋 메시지에 다른 상용 게임의 이름, AI 대화와 아티팩트의 주소, 생성 ID를 쓰지 않는다. 라이선스에 관해 확인하지 않은 판단을 적지 않는다. 궁금한 것은 사용자에게 묻는다.
- 공장 파일(`queue.json`, `needs-human.md`, `play-check.md`, `inbox.md`, `factory-log.md`, `worklist.md`)은 `main`에서만 고친다. 공장장만 고치고, `inbox.md`는 누구든 덧붙인다.
- 수락된 ADR의 본문은 고치지 않는다. 결정이 바뀌면 새 ADR을 쓴다.
- stash, reset, 히스토리 수정은 사용자에게 먼저 묻는다.
- 게임 로직은 C++에, 판단 구조는 StateTree 에셋에, 튜닝 값은 데이터 에셋에 둔다.
- 쓰는 구매 에셋은 `Content/_ThirdParty/<에셋 이름>/`에 둔다. 원본 데이터는 고치지 않는다. 외부 에셋을 더하면 같은 변경에서 출처 표에 행을 더한다.
- `Content/Fab/`과 `Content/_Fab/`의 에셋을 참조하지 않는다. Git이 두 폴더를 추적하지 않는다.
- `git worktree remove --force`와 Content의 `git lfs prune`을 쓰지 않는다. 앞의 것은 Git이 무시하는 에셋까지 지우고, 뒤의 것은 작업 공간들이 함께 쓰는 LFS 파일을 지운다.
- 서브에이전트에게 일을 맡길 때 이 스킬을 먼저 읽으라고 지시한다.
