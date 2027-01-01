# 작업 공간

이 문서는 작업 공간, 역할, 일감 브랜치, 저장소 규칙, 에디터와 MCP, 빌드, 공유 폴더를 정한다. 공장 루프와 두 모드의 근거는 [ADR 0027](decisions/0027-one-factory-loop-runs-the-work-queue-in-two-modes.md)에 있다. 워크트리마다 포트를 하나씩 주는 구조는 [ADR 0020](decisions/0020-parallel-specs-in-delegated-worktrees-with-one-port-each.md)에서 이어 왔다. 일하는 방식의 다른 문서는 [README.md](README.md)에서 찾는다.

## 작업 공간

| 경로 | 역할 | 브랜치 | 에디터 포트 |
|---|---|---|---|
| `G:\BossFight` | 메인 워크스페이스. 공장장, 사용자 세션, 공장 파일, 스펙(`context/specs/`) | 항상 `main` | 8000 |
| `G:\BossFightWorkTree1` | 작업 워크트리. 작업자가 일감 하나를 맡는다 | `item/Q-NNN` 또는 분리 HEAD | 8001 |
| `G:\BossFightWorkTree2` | 위와 같다 | 위와 같다 | 8002 |
| `BossFightShared` | 저장소 밖 공유 폴더. 아래 "공유 폴더"에 구조가 있다 | 없음 | 없음 |

워크트리와 공유 폴더는 `G:\BossFight`의 형제 폴더로 둔다. 하위에 두면 `git clean`이 공유 폴더를 지울 수 있다.

### 메인 워크스페이스

- 메인 워크스페이스에서는 브랜치를 바꾸지 않는다.
- 일감은 작업 워크트리로만 보낸다.
- 메인의 세션은 작업 워크트리의 파일을 읽기만 한다. 고치는 일은 그 워크트리의 작업자가 한다.
- 메인 에디터는 사용자가 그 세션에 직접 지시할 때만 쓴다.
- 예외가 둘 있다.
  - 공격 클립의 임시 임포트는 작업 워크트리가 모두 차 있으면 메인 에디터에서 한다. [animation-authoring.md](../architecture/animation-authoring.md)의 "규칙" 6번에 있다.
  - VFX 제작 세션은 작업 워크트리가 모두 차 있으면 메인 에디터를 쓴다. 아래 "VFX 제작"에 있다.

### 작업 워크트리

- 작업 워크트리에는 역할을 고정하지 않는다.
- 빈 워크트리의 조건은 셋이다. HEAD가 분리돼 있다. 추적 파일에 변경이 없다. 그 워크트리의 에디터가 꺼져 있다. `Content/`가 서브모듈이면 아래 "Content가 서브모듈일 때"의 조건이 더해진다.
- 작업 워크트리에서는 `main`을 체크아웃하지 않는다. `main`은 메인 워크스페이스가 쥐고 있다.
- 작업 워크트리는 둘이다. 2026-12-24에 더한 셋째는 2026-12-29에 지웠다. 촬영과 측정은 한 번에 하나만 할 수 있어 셋째가 줄을 늘렸다(Q-140). 다시 늘리려면 사용자에게 먼저 묻는다. 2026-12-30에 데브리 임팩트(Q-156)를 만들려고 셋째를 잠시 두었다가 병합한 뒤 지웠다(사용자).

### 병렬의 조건

1. 두 일감의 "건드릴 에셋 폴더"가 겹치지 않는다. 공장장이 배정 전에 스펙에서 확인한다.
2. C++ 공용 파일은 겹쳐도 된다. 나중에 병합하는 쪽이 `main`을 당겨 와 `Run-Tests.ps1`을 다시 돌린다.
3. PIE 영상 촬영은 한 번에 에디터 하나만 한다. [testing.md](code-standards/testing.md)의 "촬영 잠금"을 따른다.
4. 빌드는 겹쳐 요청해도 된다. 엔진이 한 번에 하나씩 돌린다. 아래 "빌드"에 제약이 있다.

## 역할

| 역할 | 누구인가 | 하는 일 |
|---|---|---|
| 공장장 | 메인 워크스페이스의 세션 하나 | `docs/queue.json`을 루프로 돈다. 스펙을 쓰고 일감을 배정하고 병합한다. 공장 파일을 고친다 |
| 작업자 | 일감 하나에 새 서브에이전트 하나(`worker`) | 배정된 워크트리에서 스펙대로 구현하고 커밋한다. 근거를 붙여 완료를 보고한다. 리뷰어를 띄우지 않는다 |
| 리뷰어 | 새 서브에이전트(`reviewer`) | C++나 조립 스크립트를 바꾼 diff를 작성 근거 없이 읽는다. 파일을 고치지 않고 에디터를 켜지 않는다 |
| 제작 세션 | 사용자가 판마다 보고 말하는 별도 세션 | 클립, VFX, 소리를 만든다. 아래 "제작 세션"에 있다 |

- 공장장은 동행 모드(`attended`)나 자율 모드(`autonomous`)로 돈다. 모드는 `docs/queue.json`의 `mode`에 있다.
- 루프, 모드 전환, 떠나기 전 합의, 돌아왔을 때 브리핑은 `run-factory` 스킬이 맡는다.
- 리뷰는 공장장이 `review-change` 스킬로 돌린다. 작업자는 정의 파일에서 서브에이전트를 띄울 수 없게 막았다. 기준은 [code-review.md](code-standards/code-review.md)에 있다.
- 별도 세션은 두 경우에만 띄운다. 제작 세션일 때와 사용자가 "세션으로 해"라고 할 때다.
- 용어는 [glossary.md](../glossary.md)를 따른다.

## 모델

모델 기본값은 에이전트 정의 파일(`.claude/agents/*.md`)의 앞머리에 둔다. 공장장과 제작 세션은 정의 파일이 없으므로 사용자가 세션을 열 때 고른다. 리뷰어는 작성자와 다른 모델을 쓴다. 모델마다 놓치는 결함이 달라서다. 2026-12-22 Opus 5.6과 Sonnet 5.6이 나온 뒤 사용자가 다시 정했다.

| 역할 | 모델 | 추론 수준 | 정하는 곳 |
|---|---|---|---|
| 공장장, 동행 모드 | Opus 5.6 | medium | 추천 |
| 공장장, 자율 모드 | Opus 5.6 | high | 추천 |
| 제작 세션 | Opus 5.6 | medium | 추천 |
| 작업자 | Opus 5.6 | medium. 아래 "작업자를 high로 띄우는 일감"은 high | 정의 파일. high는 공장장이 띄울 때 준다 |
| 리뷰어 | Fable 5.2 | high | 정의 파일 |
| 탐색과 조사 서브에이전트 | Sonnet 5.6 | medium | 띄우는 세션 |

- 정의 파일은 별칭(`opus`, `fable`)을 쓴다. 새 모델이 나오면 별칭이 가리키는 모델이 바뀐다. 그때 이 표를 다시 정한다.
- Opus 5.6과 Sonnet 5.6은 Claude Code 2.1.354 이상에서 쓴다.

### 작업자를 high로 띄우는 일감

공장장은 아래에 드는 일감의 작업자를 추론 수준 high로 띄운다.

- 입력 타이밍이나 입력 캔슬을 바꾼다.
- 애니메이션 전환을 바꾼다.
- StateTree의 구조를 바꾼다.
- 리뷰에서 높음 지적이 나왔다.

### 다시 정하는 때

medium 작업자로 일감 다섯 개를 닫으면 공장 로그의 리뷰 줄을 본다. 높음과 중간 지적 수, 리뷰 회차를 그 전 일감과 견준다. 나빠졌으면 작업자를 high로 되돌리자고 사용자에게 제안한다.

## 공장 파일과 context

### 공장 파일

아래 여섯 파일은 메인 워크스페이스의 경로로 `main`에 바로 적는다. 커밋할 때 경로를 지정한다.

| 파일 | 고치는 쪽 |
|---|---|
| `docs/queue.json` | 공장장 |
| `docs/needs-human.md` | 공장장 |
| `docs/play-check.md` | 공장장 |
| `docs/factory-log.md` | 공장장 |
| `docs/worklist.md` | 공장장 |
| `docs/inbox.md` | 누구든 덧붙인다 |

- 작업자 브랜치는 이 여섯 파일을 바꾸지 않는다. `Merge-Item.ps1`은 브랜치 diff에 이 파일이 있으면 거절한다.
- 다른 세션이 대기열이나 사람이 할 일을 바꿔야 하면 공장장에게 보고하거나 `docs/inbox.md`에 적는다.
- 공장장은 일감을 닫을 때 공장 파일 밖의 문서(game-rules, ADR, architecture)도 `main`에 바로 고친다. 절차는 [specs.md](specs.md)의 "닫는 법"에 있다.
- `docs/references/agent-limits.md`도 `main`에 바로 적는다. 스크립트가 막지 않는 약속이다.

### context

`context/`는 Git이 무시하는 작업 폴더다. 각 작업 공간의 루트에 있다.

| 위치 | 담는 것 | 쓰는 쪽 |
|---|---|---|
| `G:\BossFight\context\specs\Q-NNN-<영어 kebab 제목>.md` | 일감의 스펙 | 공장장. 작업자와 리뷰어는 절대 경로로 읽는다 |
| `<워크트리>\context\plan.md` | 작업자의 계획 | 작업자 |
| `<워크트리>\context\out\<스크립트 이름>\` | 조립 스크립트와 촬영 도구의 출력 | 스크립트 |
| `<워크트리>\context\test-results\` | `Run-Tests.ps1`의 기록과 로그. 파일 이름은 아래 "테스트 기록"에 있다 | `Run-Tests.ps1` |

- `Assign-Item.ps1`은 새 배정 때 그 워크트리의 `context/`를 비운다. `test-results`는 남긴다.
- 닫은 스펙은 `BossFightShared\Archive\Specs\`로 옮긴다.
- 스펙의 양식과 쓰는 법은 [specs.md](specs.md)에 있다.

## 일감 브랜치와 스크립트

기계적인 일은 `Tools/`의 PowerShell 스크립트가 한다. Windows PowerShell 5.1과 PowerShell 7에서 돈다. 부르는 법은 `powershell -NoProfile -ExecutionPolicy Bypass -File Tools\<스크립트>.ps1`이다. 인자와 예는 각 스크립트의 머리 주석에 있다.

| 스크립트 | 하는 일 | 부르는 쪽 |
|---|---|---|
| `Editor.ps1` | 작업 공간의 에디터를 켜고 끄고 부른다. 아래 "에디터와 MCP" | 에디터를 쓰는 모든 세션 |
| `Build-Editor.ps1` | 에디터 타깃을 `-WaitMutex -NoHotReloadFromIDE`로 빌드한다. 아래 "빌드 명령" | 코드를 고친 세션 |
| `Assign-Item.ps1` | 빈 작업 워크트리에 `item/Q-NNN`을 만든다. 아래 "배정" | 공장장 |
| `Run-Tests.ps1` | 빌드하고 자동화 테스트를 돌려 기록을 남긴다. 아래 "테스트 기록" | 작업자, 공장장 |
| `Run-FightBot.ps1` | 패키징한 게임에서 봇이 다섯 판을 싸우게 하고 기록을 확인한다. [testing.md](code-standards/testing.md)의 "혼자 싸우는 봇" | 성능과 한 판의 흐름을 확인하는 세션 |
| `Run-Gauntlet.ps1` | 같은 봇을 엔진의 Gauntlet으로 돌려 크래시, 막힘, 느린 판을 실패로 끝낸다. [testing.md](code-standards/testing.md)의 "Gauntlet으로 돌리기" | 통과와 실패만 확인하는 세션 |
| `Merge-Item.ps1` | 점검 뒤 `main`에 스쿼시 병합하고 워크트리를 비운다. 아래 "병합" | 공장장 |
| `Release-Item.ps1` | 병합 없이 배정을 푼다. 아래 "배정 해제" | 공장장 |
| `Start-Autonomous.ps1` | 자율 모드 시작 태그 `auto-<yyyy-MM-dd>-<HHmm>`을 `main`에 찍는다 | 공장장 |
| `Check-Planning.ps1` | `queue.json`의 칸과 상태 낱말, worklist 표의 칸 수, needs-human과 play-check의 줄 형식, 장면의 상한을 검사한다. 찬 장면과 거기에 걸린 일감도 보여 준다 | 공장장 |
| `SessionStart.ps1` | 세션 시작 훅. 아래 "세션 시작 훅" | 훅 |
| `Check-Content.ps1` | 작업 공간 하나의 Content 서브모듈 상태를 검사한다. 문제가 있으면 종료 코드 1이다. 아래 "Content가 서브모듈일 때" | 공장장. 공장을 멈출 때와 다시 돌릴 때 작업 공간마다 돌린다 |
| `Update-PsoList.ps1` | 게임이 켤 때 미리 만들 PSO의 목록을 기록하고, 놓고, 패키지에서 확인한다 | 패키징하는 사람. 순서는 [testing.md](code-standards/testing.md)의 "PSO 목록"에 있다 |
| `Set-ContentConfig.ps1` | Content 서브모듈에 필요한 Git 설정과 공유 LFS 폴더를 넣는다 | 공장장. 서브모듈로 바꾼 뒤와 Content를 새로 복제한 뒤에 한 번 |
| `Check-PublicGuard.ps1` | 공개하면 안 되는 말, 파일, 주소를 커밋할 때와 올릴 때 막는다. 아래 "유출 방지 검사" | Git 훅, `Merge-Item.ps1` |
| `Tests\Test-ContentTools.ps1` | 가짜 저장소에서 배정, 테스트, 병합, 해제를 시험한다 | 이 스크립트들을 고친 세션 |
| `Tests\Test-PublicGuard.ps1` | 가짜 저장소, 원격, 목록으로 유출 방지 검사와 훅을 시험한다 | 이 검사나 훅을 고친 세션 |

- 공통 함수는 `Tools/lib/BossFightTools.ps1`에 있다. Content 서브모듈을 다루는 함수는 `Tools/lib/BossFightContent.ps1`에 있다. 공장 파일 파서는 `Tools/lib/BossFightPlanning.ps1`에 있고 `Check-Planning.ps1`, `SessionStart.ps1`, 배정과 병합 스크립트가 함께 쓴다.
- 공유 폴더의 자리는 환경 변수 `BOSSFIGHT_SHARED`로 바꾼다. 아래 "공유 폴더"에 있다.
- 엔진 경로는 `.uproject`의 `EngineAssociation`과 에픽 런처의 설치 목록으로 찾는다. `-EngineRoot`나 환경 변수 `BOSSFIGHT_UE_ROOT`로 바꿀 수 있다.
- 스크립트를 시험할 때는 저장소를 복제한 폴더에서 돌린다. 실제 `main`에는 시험 병합을 하지 않는다.

### 배정

`Assign-Item.ps1 -Item Q-NNN [-Worktree BossFightWorkTree1] [-DryRun]`은 아래를 차례로 한다.

1. 빈 작업 워크트리를 고른다. `-Worktree`를 주면 그 워크트리를 쓴다.
2. `main`에서 `item/Q-NNN` 브랜치를 만들어 그 워크트리에 체크아웃한다.
3. 그 워크트리의 `context/`를 비운다. `test-results`는 남긴다.

- `queue.json`의 상태가 `approved`가 아니면 거절한다. `-AllowDraft`는 승인 전에 전제를 시험할 때만 쓴다.
- 스펙 파일의 "건드릴 에셋 폴더"를 읽어 진행 중인 일감, 판정을 기다리는 일감과 겹치면 거절한다. 어느 한쪽의 폴더를 모르면 멈춘다. 공장장이 직접 겹치지 않음을 확인했을 때만 `-AllowUnknownOverlap`을 준다.
- 일감의 `scenes`에 든 장면이 [play-check.md](../play-check.md)에서 차 있으면 거절한다. 물음과 진행 중인 일감을 더해 3이면 찬 것이다. `scenes`가 `[]`이면 보지 않는다. 건너뛰는 옵션은 없다. 까닭은 [ADR 0043](decisions/0043-play-checks-live-in-eight-scenes-with-three-questions-each.md)에 있다.
- 에디터가 켜진 워크트리도 배정한다. 단 그 워크트리의 HEAD에서 `main`으로 바꿀 때 `Content/`, `Config/`, `Source/`, `Plugins/`, `BossFight.uproject` 아래 파일이 하나라도 달라지면 거절한다. 그때는 `Editor.ps1 stop`으로 끄고 배정한 뒤 필요하면 다시 켠다. 에디터가 읽는 파일이 그대로면 켠 채 둬도 안전하다.
- 공장장은 배정한 워크트리를 `queue.json`의 `worktree`에 적는다.
- `Content/`가 서브모듈이면 아래 "Content가 서브모듈일 때"의 조건이 더해진다.

### 테스트 기록

`Run-Tests.ps1 -Worktree BossFightWorkTree1 [-Filter BossFight] [-SkipBuild] [-OneProcess]`의 통과 기록이 병합 조건이다.

1. 그 워크트리의 에디터 타깃을 빌드한다. 그 워크트리의 에디터가 켜져 있으면 끄라고 알리고 멈춘다.
2. 전체 실행이고 브랜치가 코드를 바꿨으면 게임 타깃 `BossFight`를 Shipping으로 컴파일한다. 패키징은 하지 않는다. 컴파일이 실패하면 테스트를 돌리지 않고 종료 코드 1로 끝난다.
3. 명령줄로 자동화 테스트를 돌린다. 방식은 [testing.md](code-standards/testing.md)의 "자동화 테스트를 명령줄로 돌리기"다.
4. 필터가 `BossFight`이면 두 프로세스로 나눠 함께 돌린다. 하나는 `BossFight.Dragon`이고 다른 하나는 나머지 전부다. `-OneProcess`를 주면 나누지 않는다.
5. 결과를 `<워크트리>\context\test-results\`에 쓴다. 파일 이름은 아래 표를 따른다. 필터, 찾은 테스트 수, 통과와 실패 수, Shipping 컴파일의 결과와 걸린 초, 로그 경로, 시각이 들어간다. 나눠 돌린 실행은 `parts`에 프로세스마다의 수와 로그가 따로 있다.

| 실행 | 파일 | `Merge-Item.ps1` |
|---|---|---|
| 전체 실행: 필터가 `BossFight`이고, 빌드했고, 커밋하지 않은 변경이 없다 | `<HEAD 해시>.json` | 읽는다 |
| 그 밖의 실행: 필터를 좁혔거나, `-SkipBuild`이거나, 커밋하지 않은 변경이 있다 | `<HEAD 해시>-<시각>-partial.json` | 읽지 않는다 |

- 코드를 바꿨다는 것은 `main`과의 갈래 지점 뒤로 `Source/`나 `BossFight.uproject`가 바뀌었다는 뜻이다. `.md` 파일은 세지 않는다.
- 찾은 테스트가 0개이거나 실패가 있으면 종료 코드 1로 끝난다. 두 프로세스 가운데 하나만 그래도 전체가 실패다.
- 두 프로세스는 에디터의 테스트 목록도 로그에 남긴다. 스크립트가 목록과 결과를 견준다. 어느 쪽에서도 돌지 않았거나 두 번 돈 테스트가 있으면 실패다. 새 테스트의 갈래는 `Source/`의 테스트 이름에서 읽으므로 스크립트를 고치지 않는다.
- 병합 조건은 `<HEAD 해시>.json`의 통과다. 한 판 연기 테스트도 전체 실행에 든다.
- 전체 실행 뒤에 좁힌 실행을 해도 같은 커밋의 전체 기록은 남는다. 작업 중에는 관련 테스트만 돌리고 전체 실행은 마지막 커밋에서 한다. 까닭은 [ADR 0036](decisions/0036-tests-guard-only-silent-rules-and-the-full-run-comes-before-the-merge.md)에 있다.
- `Content/`가 서브모듈이면 아래 "Content가 서브모듈일 때"의 조건이 더해진다.

### 병합

병합 방식은 `main`으로의 스쿼시다. 일감 하나가 커밋 하나가 된다. 병합은 한 번에 하나만 한다.

`Merge-Item.ps1 -Item Q-NNN -MessageFile <파일> [-DryRun]`은 아래가 모두 맞을 때만 병합한다. `Content/`가 서브모듈이면 아래 "Content가 서브모듈일 때"의 조건이 더해진다.

1. 브랜치 HEAD에 대한 통과 기록이 `context/test-results/`에 있다. 브랜치가 코드를 바꿨으면 그 기록에 Shipping 컴파일의 성공도 있다.
2. 브랜치 diff에 공장 파일이 없다.
3. 메인 워크스페이스가 `main`에 있다.
4. 다른 병합이 돌고 있지 않다. 잠금 파일은 저장소 git 폴더의 `bossfight-merge.lock`이다.
5. 메인 에디터가 꺼져 있다.
6. 메인 워크스페이스에 스테이징된 변경이 없다. `Content/`가 서브모듈이면 예외가 하나 있다. 스테이징된 내용이 이 일감의 스쿼시와 똑같으면 멈춘 병합으로 보고 이어 간다.
7. 메인 워크스페이스의 `Content/`, `Config/`, `Source/`, `Plugins/`, `BossFight.uproject`에 커밋하지 않은 변경과 추적하지 않는 파일이 없다.
8. 일감 브랜치가 `main`의 끝 커밋을 품고 있다. 또는 갈래 지점 뒤로 `main`이 문서만 바꿨다. 문서는 `docs/` 아래의 파일과 `.md` 파일이다.
9. 일감 브랜치에 `main`에 없는 커밋이 있다.
10. 일감 브랜치의 워크트리에 커밋하지 않은 변경이 없다. 7번의 폴더에 추적하지 않는 파일도 없다.
11. 스쿼시가 깨끗하게 들어간다. `git merge-tree`가 충돌을 찾지 못한다. 스쿼시가 쓰는 경로에 메인 워크스페이스의 커밋하지 않은 변경이 없다.
12. 유출 방지 검사가 병합 메시지, 브랜치가 더한 줄과 파일, 메인 저장소의 이메일 주소에서 막을 것을 찾지 못한다. 아래 "유출 방지 검사"에 있다.

- 8번에서 `main`이 문서만 움직였으면 스쿼시가 3-way로 합친다. 테스트를 다시 돌리지 않는다. 사용자가 2026-12-11에 확인했다.
- 8번에서 `main`이 코드, 에셋, `Config/`, `Tools/`를 바꿨으면 실패한다. 그 워크트리에서 `main`을 병합하고 `Run-Tests.ps1`을 다시 돌린다.
- 11번이 충돌을 찾으면 그 워크트리에서 `main`을 병합해 충돌을 푼다.
- `Content/_BossFight/Scratch/`는 Git이 무시한다. 점검에 걸리지 않고 병합에도 실리지 않는다.
- `-DryRun`은 점검과 바뀔 파일 목록을 보이고 병합하지 않는다.
- 병합 뒤 스크립트가 워크트리를 `main`에 맞추고 브랜치를 지운다. `-KeepBranch`는 둘 다 건너뛴다.
- 병합 메시지 파일이 없거나 비었으면 아무것도 스테이징하기 전에 멈춘다. 형식은 아래 "저장소"의 커밋 메시지다.
- git이 스쿼시를 거절하면 스크립트는 메인 워크스페이스가 반쯤 병합된 채 남았는지 알린다. 반쯤 남았으면 되돌리기 전에 사용자에게 묻는다.
- 프로세스가 강제로 끝나 잠금 파일이 남으면 병합 스크립트가 도는 프로세스가 없는지 확인한 뒤 지운다. 파일에 시각, 브랜치, PID가 적혀 있다.

#### 병합 뒤

1. 스크립트는 `main`과 일감 브랜치의 트리가 같은지 확인한다. 다른 곳이 갈래 지점 뒤에 `main`이 바꾼 문서뿐이면 같은 것으로 본다.
2. 같으면 워크트리를 `main`의 분리 HEAD로 돌려 비운다. 그 워크트리의 에디터가 켜져 있어도, 이 전환이 에디터가 읽는 파일(`Content/`, `Config/`, `Source/`, `Plugins/`, `BossFight.uproject`)을 바꾸지 않으면 에디터를 켠 채 비운다. 바꾸면 비우지 않고 할 명령을 출력한다.
3. 일감 브랜치를 `git branch -D`로 지운다. 스쿼시 병합은 git이 병합으로 보지 않아 `-d`가 거절하기 때문이다.

### 배정 해제

`Release-Item.ps1 -Item Q-NNN`은 병합 없이 워크트리를 비우고 `item/Q-NNN`을 지운다. 쓰는 경우는 셋이다.

- 실패해서 버리는 일감의 브랜치.
- 시험만 하고 끝낸 브랜치.
- 병합은 끝났는데 남은 브랜치. 병합 때 그 워크트리의 에디터가 켜져 있었고, `main`으로 바꾸면 에디터가 읽는 파일이 달라지던 경우가 해당한다.

스크립트는 아래 가운데 하나라도 맞으면 아무것도 바꾸지 않고 끝난다. `Content/`가 서브모듈이면 아래 "Content가 서브모듈일 때"의 조건이 더해진다.

| 조건 | 종료 코드 |
|---|---|
| 브랜치가 `main`이거나 메인 워크스페이스에 체크아웃돼 있다 | 2 |
| 브랜치가 없다 | 2 |
| 그 워크트리를 에디터가 열고 있고, `main`으로 바꾸면 에디터가 읽는 파일(`Content/`, `Config/`, `Source/`, `Plugins/`, `BossFight.uproject`)이 달라진다 | 2 |
| 그 워크트리에 커밋하지 않은 변경이 있다 | 2 |
| 그 워크트리의 `Content/`, `Config/`, `Source/`, `Plugins/`, `BossFight.uproject`에 추적하지 않는 파일이 있다 | 2 |
| 그 브랜치에서 rebase, bisect, merge, cherry-pick, revert가 진행 중이다 | 2 |
| 병합 잠금 파일이 있다 | 3 |
| 브랜치의 내용이 `main`에 다 있지 않고 `-DiscardUnmerged`가 없다 | 5 |

- 브랜치 끝 커밋이 `main`의 조상이면 다 있다고 본다.
- 아니면 갈래 지점 뒤 브랜치가 바꾼 경로마다 판정한다. 브랜치 끝의 상태가 `main` 끝과 같거나 갈래 지점 뒤의 `main` 커밋이 그 상태로 썼으면 다 있다고 본다.
- 다 있지 않으면 빠진 경로와 그 경로를 고친 커밋을 출력하고 종료 코드 5로 끝난다.
- 세션은 사용자가 대화에서 승낙한 뒤에만 `-DiscardUnmerged`를 준다.
- 스크립트는 지우기 전과 뒤에 브랜치 끝 커밋의 전체 해시를 출력한다. git이 그 커밋을 갖고 있는 동안은 `git branch <이름> <해시>`로 되살린다. 병합을 되돌린 일감에는 이 명령을 출력하지 않는다. 되살려도 병합할 수 없기 때문이다.
- 브랜치를 지우는 사이에 커밋이 더해졌거나 다른 워크트리가 쥐었으면 브랜치를 남기고 종료 코드 4로 끝난다.
- 스크립트는 reset, stash, clean을 쓰지 않는다. 묻는 프롬프트를 띄우지 않는다.

### Content가 서브모듈일 때

이 절은 `Content/`가 서브모듈인 저장소에만 적용한다. `Content/`가 일반 폴더이면 스크립트는 이 조건을 보지 않는다.

- 워크트리마다 Content 저장소가 따로 복제된다. 워크트리의 Content에서 만든 커밋은 그 복제본에만 있다.
- 스크립트는 복제본 사이에서 커밋을 PC 안의 경로로 옮긴다. GitHub에 올리거나 GitHub에서 받지 않는다.
- 메인 워크스페이스의 Content는 `main` 브랜치에 둔다. 일감의 Content 커밋은 Content의 `item/Q-NNN` 브랜치에 쌓는다.
- 에셋을 고치면 Content에 먼저 커밋한다. 이어서 메인 저장소에 가리키는 커밋을 커밋한다.

#### 공유 LFS 폴더

모든 복제본은 LFS 파일을 `BossFightShared\ContentLfs`에 함께 둔다. 환경 변수 `BOSSFIGHT_CONTENT_LFS`로 바꿀 수 있다.

- 복제본의 `lfs.storage`가 이 폴더가 아니면 배정, 병합, 해제가 멈춘다. `Run-Tests.ps1`은 경고만 한다.
- 이 폴더에 `git lfs prune`을 쓰지 않는다.
- `Set-ContentConfig.ps1`은 복제본의 지금 LFS 폴더에만 있는 파일을 찾으면 그 복제본을 바꾸지 않는다. 그 파일을 공유 폴더에 먼저 복사한다.
- 크기가 커밋에 적힌 것과 다른 LFS 파일은 없는 파일로 본다.
- 환경 변수 `GIT_LFS_SKIP_SMUDGE`가 켜져 있어도 스크립트는 Content를 옮길 때 이 변수를 뺀다. 손으로 옮길 때는 이 변수를 먼저 끈다.

#### 새 작업 공간에 Content 받기

이 PC에 워크트리를 더할 때는 공유 LFS 폴더를 쓴다. GitHub에서 LFS 파일을 다시 받지 않는다.

1. 환경 변수 `GIT_LFS_SKIP_SMUDGE`를 `1`로 두고 그 워크트리에서 `git submodule update --init Content`를 부른다. 그 뒤 변수를 지운다.
2. 메인 워크스페이스에서 `Tools\Set-ContentConfig.ps1`을 돌린다. `lfs.storage`가 공유 폴더로 잡힌다.
3. 그 워크트리에서 `git -C Content lfs checkout`을 부른다. 파일이 공유 폴더에서 나온다.
4. `git -C Content config user.email`이 GitHub의 noreply 주소인지 확인한다. 아니면 넣는다.
5. `Tools\Check-Content.ps1 -Workspace <그 워크트리>`가 `ok`를 내는지 확인한다.

다른 PC나 새 폴더에서는 메인 저장소를 복제한 뒤 `git submodule update --init Content`와 `git -C Content lfs pull`을 부른다. LFS 파일 1.3GB를 GitHub에서 받는다. 2026-12-31에 새 폴더에서 이 순서로 받아 빌드, 전체 테스트, 패키징을 통과시켰다. GitHub의 무료 한도는 내려받기 한 달 10GiB다.

#### 더해지는 조건

Content가 깨끗하다는 것은 네 가지가 모두 맞다는 뜻이다. 그 작업 공간에 Content 복제본이 있다. 메인 저장소의 HEAD가 가리키는 커밋에 Content가 있다. 추적 파일에 변경이 없다. 추적하지 않는 파일이 없다. Content의 `.gitignore`가 무시하는 파일은 세지 않는다.

| 스크립트 | 더해지는 조건과 동작 | 어긋나면 |
|---|---|---|
| `Assign-Item.ps1` | Content가 깨끗하고 진행 중인 merge나 rebase가 없는 워크트리만 비었다고 본다. 필요한 커밋을 메인 워크스페이스의 Content에서 받고, 워크트리의 Content에도 `item/Q-NNN`을 만든다 | 종료 코드 3. 메인 워크스페이스의 Content에서 받을 수 없거나 Content에 같은 이름의 브랜치가 남아 있으면 2 |
| `Run-Tests.ps1` | 시작할 때와 끝날 때 Content를 본다. 기록의 `content`에 커밋 해시를 넣는다 | 시작할 때 깨끗하지 않으면 `-partial` 기록이 된다. 워크트리가 `item/Q-NNN`에 있는데 Content가 같은 이름의 브랜치에 없어도 그렇다. 도는 동안 바뀌면 실패다 |
| `Merge-Item.ps1` | 워크트리의 Content가 깨끗하고 `item/Q-NNN` 브랜치에 있다. 테스트 기록의 Content 커밋이 그 커밋이다. 메인 워크스페이스의 Content가 `main`에 있고 깨끗하며, 그 커밋까지 빨리 감기가 된다. 멈춘 병합이 있으면 그 일감만 이어 간다. 되돌린 병합의 브랜치가 남아 있으면 어느 일감도 병합하지 않는다. 표식이 없어도 그 브랜치가 `main`보다 먼저 가리킨 Content 커밋이 `main`이 지금 가리키는 커밋의 조상이면 병합하지 않는다. 브랜치에 `main`에 없는 변경이 있다. 공유 LFS 폴더에 그 커밋의 파일이 다 있다 | 종료 코드 2 |
| `Release-Item.ps1` | 워크트리의 Content가 깨끗하다. 메인 워크스페이스의 Content가 공유 LFS 폴더를 쓰고, `main`이 가리키는 커밋을 자기 `main` 브랜치에 갖고 있다. 그 일감의 병합이 멈춰 있거나 일부만 되돌려져 있지 않고, 읽을 수 없는 표식이 없다. 표식 없이 메인 워크스페이스의 Content가 앞서 있으면, 그 브랜치의 Content 커밋이 이미 `main`에 들어가 있다. 브랜치의 Content 커밋이 `main`이 가리키는 Content 커밋의 이력에 들어 있다 | 앞의 네 조건이 어긋나면 2. `-DiscardUnmerged`를 줘도 거절한다. 마지막 조건이 어긋나면 병합되지 않은 것으로 보고 5 |

- 에디터가 읽는 파일이 달라지는지 볼 때는 `Content` 안에서 바뀐 파일을 본다.
- 메인 워크스페이스 Content의 `main` 브랜치 끝은 병합됐다는 근거가 아니다. 멈춘 병합도 그 브랜치를 옮긴다.
- Content가 어긋나 있으면 `Check-Content.ps1`이 상태와 할 일을 함께 출력한다. 할 일은 Content가 앞섰는지 뒤처졌는지에 따라 다르다.
- 병합과 해제가 끝나면 워크트리의 Content도 `main`이 가리키는 커밋으로 옮기고 Content의 `item/Q-NNN`을 지운다.

#### 병합의 순서

`Merge-Item.ps1`은 메인 워크스페이스의 Content를 먼저 빨리 감고, 이어서 메인을 스쿼시한다. 다른 일감이 Content를 먼저 바꿨으면 빨리 감기가 되지 않아 거절한다. 작업자가 그 워크트리에서 아래를 차례로 한다.

1. Content를 `item/Q-NNN` 브랜치에 둔다.
2. `main`이 가리키는 Content 커밋을 합친다. `git -C Content fetch G:\BossFight\Content main` 뒤에 `git -C Content merge <커밋>`을 부른다. 커밋 해시는 거절 문구에 있다.
3. 새 Content 커밋을 가리키게 메인 저장소에 커밋한다.
4. 메인 저장소의 `main`을 병합한다.
5. `Run-Tests.ps1`을 다시 돌린다.

`git merge main`을 먼저 부르면 Content가 가리키는 커밋과 어긋난다. 어긋난 모양에 따라 아래처럼 맞춘다.

| 모양 | 할 일 |
|---|---|
| 병합이 `Content`에서 충돌해 멈췄다 | `git merge --abort`를 부른다. 이 명령은 Content를 브랜치에서 떼어 놓는다. 위의 순서를 1번부터 한다 |
| 병합은 됐고 Content가 뒤처졌다 | `git -C Content fetch G:\BossFight\Content main` 뒤에 `git -C Content merge --ff-only <가리키는 커밋>`을 부른다. 가리키는 커밋을 새로 커밋하지 않는다. 옛 커밋으로 돌아간다 |
| Content가 브랜치에서 떨어졌다 | `git -C Content switch item/Q-NNN`을 부르고 `Check-Content.ps1`을 다시 돌린다 |

#### 멈춘 병합

스쿼시나 커밋이 실패하면 `Merge-Item.ps1`은 종료 코드 4로 끝난다. 이때 메인 워크스페이스의 Content는 이미 일감의 커밋에 있고, `main`은 아직 그 커밋을 가리키지 않는다.

- 스크립트는 Content를 옮기기 직전에 저장소 git 폴더에 표식 `bossfight-merge-content.json`을 쓴다. 병합이 끝나고 가리키는 커밋과 실제 커밋이 같으면 지운다.
- 원인을 고치고 같은 명령을 다시 돌린다. 스크립트가 멈춘 곳에서 이어 간다. 그 일감의 브랜치에 커밋이 더 생겼어도 테스트를 통과하면 이어 간다.
- 표식이 있는 동안 스크립트는 다른 일감의 병합과 멈춘 일감의 해제를 종료 코드 2로 거절한다.
- 메인 워크스페이스의 Content가 앞서 있는데 표식이 없으면 어느 일감도 병합하지 않는다. 아래 "표식이 없거나 읽을 수 없을 때"를 따른다.
- 이렇게 표식 없이 앞서 있는 동안에는 해제도 거절될 수 있다. 스크립트는 Content 커밋이 `main`에 들어가지 않은 브랜치를 해제하지 않는다. 그 브랜치의 병합이 멈춘 것일 수 있다. 메인 워크스페이스의 Content가 앞서 있지 않으면 이 조건은 없다.
- 병합이 끝났거나 그 브랜치가 없으면 표식은 낡은 것이다. Content를 옮기지 못한 병합의 표식도 그렇다. 다음 병합이나 해제가 알리고 지운다.
- 병합을 되돌려도 그 일감의 브랜치가 남아 있는 동안에는 표식이 남는다. 아래 "멈춘 병합 되돌리기"를 따른다.
- `git submodule update`는 Content의 HEAD만 되돌리고 `main` 브랜치는 그대로 둔다. 병합은 여전히 멈춰 있다. `git -C Content switch main`을 부른 뒤 그 일감의 병합을 다시 돌린다.
- 표식을 읽을 수 없으면 병합과 해제를 모두 거절한다. 아래 "표식이 없거나 읽을 수 없을 때"를 따른다.
- 병합이나 해제가 도는 동안에는 잠금 파일 `bossfight-merge.lock`이 있다. 이때 `Check-Content.ps1`과 세션 시작 훅은 멈췄다고 하지 않고 돌고 있다고 적는다.
- 잠금 파일에 적힌 프로세스가 끝났으면 두 스크립트는 잠금이 남았다고 적고 멈춘 병합도 함께 적는다. 남은 잠금은 "병합" 절의 끝에 적은 대로 지운다.
- 그동안 `main`에서는 경로를 지정해 커밋한다(`git commit -- <경로>`). `git commit -a`나 `git add -A`를 쓰면 가리키는 커밋이 문서 커밋에 실려 간다. 코드 없이 에셋만 `main`에 들어간다.

가리키는 커밋이 이미 실려 갔으면 할 일은 그 일감이 바꾼 것에 따라 다르다.

| 일감이 바꾼 것 | 스크립트의 동작 | 할 일 |
|---|---|---|
| Content와 코드 | 표식이 남는다. `Check-Content.ps1`이 메인 워크스페이스에서 실패한다. 다른 일감의 병합은 그대로 거절한다 | 그 일감의 워크트리에서 `main`을 병합한다. `Run-Tests.ps1`을 돌린 뒤 `Merge-Item.ps1`을 돌린다. 남은 코드가 들어가면 표식이 지워진다 |
| Content만 | 그 일감을 병합된 것으로 센다. `Check-Content.ps1`은 통과한다. 다음 병합이나 해제가 표식을 지운다 | `Release-Item.ps1`로 해제한다. `Merge-Item.ps1`은 커밋할 것이 없다고 하고 종료 코드 2로 거절한다. 에셋을 되돌리려면 해제한 뒤 새 변경으로 되돌린다 |

커밋이 실패하면 스쿼시가 스테이징된 채 남는다. 그 뒤에 일감의 브랜치가 바뀌었으면 스크립트는 옛 스쿼시를 거절한다. 사용자에게 먼저 묻는다. 사용자가 승낙하면 스테이징된 파일만 푼다. 파일은 `git diff --cached --name-only`로 찾는다. 명령은 `git restore --staged --worktree --no-recurse-submodules -- <파일>`이다.

##### 표식이 없거나 읽을 수 없을 때

표식을 다시 쓰면 멈춘 병합을 그대로 이어 갈 수 있다. 공장장이 사용자와 함께 아래를 차례로 한다.

1. `Check-Content.ps1`을 메인 워크스페이스에서 돌린다. Content가 `main` 브랜치에 없으면 `git -C Content switch main`을 부르고 다시 돌린다.
2. 멈춘 일감을 찾는다. `is on` 줄의 커밋을 어느 브랜치가 가리키는지 `git ls-tree item/Q-NNN Content`로 본다. 읽을 수 없는 표식은 파일의 내용도 본다.
3. 그 일감의 병합이 멈춘 것이 맞는지, 그 병합을 손으로 되돌린 적이 없는지 사용자에게 묻는다. 멈춘 것이 아니면 표식을 쓰지 않는다. 되돌린 적이 있으면 표식을 쓰지 않고 그 일감을 해제한 뒤 아래 "되돌린 일감을 다시 넣기"를 따른다.
4. 아래 명령으로 표식을 쓴다. `from`은 병합 전에 `main`이 가리키던 커밋이다. `to`는 `is on` 줄의 커밋이다. `Merge-Item.ps1`이 그 브랜치를 표식 없이 거절했으면(문구에 `no merge record says why`가 있다) `to`에는 그 문구의 `Its old Content commit`을 쓴다. 이렇게 쓰면 되돌린 일감은 표식이 있어도 계속 거절된다. 둘 다 전체 해시를 쓴다.
5. `Check-Content.ps1`을 다시 돌린다. 그 일감의 병합이 멈췄다고 하거나 그 일감의 Content가 병합 없이 `main`에 있다고 하면 6번으로 간다. 그 병합이 되돌려졌다고 하면 6번을 하지 않고 그 일감을 해제한다.
6. `Merge-Item.ps1`을 다시 돌린다. 버릴 일감이면 아래 "멈춘 병합 되돌리기"를 따른다.

```powershell
[ordered]@{ item = 'Q-NNN'; branch = 'item/Q-NNN'; from = '<커밋>'; to = '<커밋>'; started = (Get-Date -Format s) } | ConvertTo-Json |
    Set-Content -LiteralPath G:\BossFight\.git\bossfight-merge-content.json -Encoding ascii
```

`from`은 보통 `points at` 줄의 커밋이다. 가리키는 커밋이 문서 커밋에 실려 갔으면 `points at` 줄은 이미 일감의 커밋이다. 이때는 `git log --first-parent --raw --no-abbrev -- Content`에서 그 앞의 커밋을 찾는다. `from`에 없는 커밋을 쓰면 되돌린 뒤에도 스크립트가 일부만 되돌린 것으로 본다. 이때는 표식을 바른 커밋으로 다시 쓴다.

표식 없이 되돌리지 않는다. 표식이 없으면 되돌린 일감이 남아 있어도 스크립트가 다른 일감을 멈추지 않는다. 표식 없이 이미 되돌렸으면 다른 일을 하기 전에 그 일감을 해제한다. 그 브랜치를 rebase하거나 `git reset`으로 커밋을 뭉치지 않는다. 브랜치의 이력에서 옛 Content 커밋이 사라지면 스크립트가 되돌린 일감을 알아보지 못하고 코드만 `main`에 들어간다.

표식이 없어도 `Merge-Item.ps1`은 되돌린 일감 자신을 종료 코드 2로 거절한다. 스크립트는 두 가지가 맞으면 되돌린 것으로 본다.

- 브랜치가 어떤 Content 커밋을 `main`보다 먼저 가리켰다.
- 그 커밋이 `main`이 지금 가리키는 Content 커밋의 조상이다.

되돌린 적이 없는 일감도 아래 경우에는 이 판정에 걸린다.

| 경우 | 할 일 |
|---|---|
| 병합이 멈춘 뒤 가리키는 커밋이 문서 커밋에 실려 갔고 표식을 잃었다. 그 뒤 다른 일감이 들어갔거나, 브랜치가 가리키는 커밋을 여러 번 커밋했다 | 표식을 다시 쓴다 |
| `-KeepBranch`로 병합한 뒤 같은 브랜치에서 일을 더 했다 | 해제하고 새 브랜치로 옮긴다 |
| `main`이 가리키기 전에 다른 일감의 Content 커밋을 받아 그대로 가리켰다 | 해제하고 새 브랜치로 옮긴다 |
| 아직 병합하지 않은 다른 일감의 브랜치를 합쳤다 | 해제하고 새 브랜치로 옮긴다 |
| 다른 일감이 이 일감의 Content 커밋을 받아 먼저 들어갔다 | 해제하고 새 브랜치로 옮긴다 |

이 경우들에서는 거절 문구와 해제 문구의 `git drops its assets`가 맞지 않는다. 에셋은 `main`에 있다.

새 브랜치로 옮기는 순서는 다음과 같다. 되돌린 일감에는 쓰지 않는다. 되돌린 일감은 아래 "되돌린 일감을 다시 넣기"를 따른다.

1. 일감을 해제한다. 출력된 `Branch tip`, `Old Content commit`, `Content branch tip`을 적어 둔다. `main`에 없는 커밋이 있으면 해제가 종료 코드 5로 멈춘다. 사용자의 승낙을 받고 `-DiscardUnmerged`를 준다.
2. 같은 워크트리에 일감을 다시 배정한다.
3. 되돌린 일감이 아닌지 확인한다. `git -C Content diff --name-only <Old Content commit> HEAD`를 부른다. 출력에 이 일감의 파일이 나오면 되돌린 일감이다. 여기서 멈추고 아래 "되돌린 일감을 다시 넣기"를 따른다.
4. 에셋을 합친다. `git -C Content merge <Content branch tip>`을 부르고 새 Content 커밋을 가리키게 메인 저장소에 커밋한다. `Already up to date`가 나오면 에셋은 이미 `main`에 있다. 커밋할 것이 없으므로 5번으로 간다.
5. 코드를 옮긴다. `git merge --squash <Branch tip>`을 부르고 커밋한다.
6. `Run-Tests.ps1`을 돌린다. 공장장이 평소처럼 병합한다.

##### 멈춘 병합 되돌리기

되돌리기는 일감을 버리는 절차다. 일감을 계속하려면 되돌리지 않고 병합을 다시 돌린다. 버리려면 해제하기 전에 병합을 되돌린다. 스크립트는 이 일을 하지 않는다. 공장장이 사용자의 승낙을 받고 메인 워크스페이스에서 아래를 차례로 한다.

1. 스쿼시가 스테이징돼 있으면 위의 명령으로 푼다.
2. 병합 전에 `main`이 가리키던 Content 커밋을 찾는다. `Check-Content.ps1`의 출력에서 `Before it main pointed at` 뒤에 있다. Content가 `main` 브랜치에 없으면 `git -C Content switch main`을 먼저 부른다.
3. Content의 파일을 그 커밋의 것으로 돌린다. `git -C Content restore --source=<커밋> --staged --worktree -- :/`을 부른다.
4. Content의 `main`에 되돌리는 커밋을 만든다. `git -C Content commit -m "<메시지>"`를 부른다. 일감을 다시 넣을 수도 있으면 이 커밋의 해시를 적어 둔다.
5. 메인 저장소가 그 커밋을 가리키게 한다. `git commit -m "<메시지>" -- Content`를 부른다. 이때 `Check-Content.ps1`은 가리키는 커밋을 손으로 커밋하지 말라고 한다. 되돌리는 중에는 그 문구와 상관없이 이 단계를 한다.
6. `Check-Content.ps1`이 통과하는지 확인한다. 출력에 그 병합이 되돌려졌고 브랜치가 남아 있다고 나온다.
7. `Release-Item.ps1`에 `-DiscardUnmerged`를 주어 일감을 해제한다. 스크립트가 표식도 지운다.

표식은 되돌린 뒤의 상태도 알려 준다.

| 상태 | 스크립트의 동작 | 할 일 |
|---|---|---|
| 일감의 파일이 모두 병합 전으로 돌아갔고 브랜치가 남아 있다 | 모든 일감의 병합을 종료 코드 2로 거절한다. 되돌린 일감도 거절한다 | 7번을 한다 |
| 병합이 끝났는데 브랜치가 남아 있고, 그 뒤에 일감의 파일이 바뀌었다 | 모든 일감의 병합을 종료 코드 2로 거절한다. 잃은 것은 없다 | `Release-Item.ps1`로 그 일감을 해제한다 |
| 일감의 파일이 일부만 돌아갔거나 다른 내용으로 바뀌었다 | 모든 일감의 병합과 그 일감의 해제를 종료 코드 2로 거절한다. `Check-Content.ps1`이 메인 워크스페이스에서 실패한다 | 그 뒤에 `main`의 Content에 더해진 것이 있으면 사용자에게 묻는다. 2번부터 다시 한다 |

##### 되돌린 일감을 다시 넣기

되돌린 뒤에는 일감의 옛 Content 커밋이 이미 Content `main`의 이력에 있다. 옛 브랜치가 `main`의 Content를 합치면 Git은 되돌린 상태를 새것으로 본다. 에셋이 사라지고 코드만 남는다. 그래서 되돌린 브랜치는 병합하지 않는다. `git branch`로 되살려도 `Merge-Item.ps1`이 거절한다. 해제한 일감을 새로 배정하고 아래를 차례로 한다.

1. 해제할 때 출력된 두 해시를 찾는다. `Branch tip`은 옛 코드의 커밋이고 `Old Content commit`은 옛 Content 커밋이다. `Content branch tip`은 쓰지 않는다. 작업자가 되돌린 상태를 받았으면 옛 커밋이 아니다.
2. `Assign-Item.ps1`로 일감을 다시 배정한다. 아래는 작업자가 그 워크트리에서 한다.
3. 코드를 옮긴다. `git merge --squash <Branch tip>`을 부르고 커밋한다. 충돌하면 풀고 커밋한다. Content가 가리키는 커밋은 바뀌지 않는다.
4. 되돌리기 4번에서 만든 커밋의 해시를 찾는다. `git -C Content log`에서 그때 쓴 메시지로 찾는다. 되돌리는 커밋이 여럿이면 모두 찾는다.
5. 에셋을 되살린다. `git -C Content revert --no-edit <찾은 해시>`를 부른다. 여럿이면 새것부터 부른다. 새 Content 커밋이 생긴다.
6. 에셋이 옛것과 같은지 확인한다. `git -C Content diff --name-only <Old Content commit> HEAD`를 부른다. 출력에 일감의 파일이 없어야 한다.
7. 새 Content 커밋을 가리키게 메인 저장소에 커밋한다.
8. `Run-Tests.ps1`을 돌린다. 공장장이 평소처럼 병합한다.

5번이 충돌하면 되돌린 뒤에 다른 것이 같은 파일을 바꾼 것이다. `git -C Content revert --abort`를 부르고 어느 쪽을 쓸지 사용자에게 묻는다.

병합이 멈춘 뒤에 브랜치에서 Content 커밋을 더 만들었으면 이 순서는 그 커밋의 에셋을 되살리지 않는다. 3번이 `Content`에서 충돌하면 이 경우다. 6번의 확인도 그 에셋을 보지 못한다. 해제할 때 `Content commits that are only on the branch` 아래에 출력된 커밋을 사용자에게 보이고 그 에셋을 어떻게 넣을지 정한다.

## 저장소

- 이 저장소는 Git LFS를 쓰지 않는다. 바이너리 에셋은 `Content` 저장소에만 두고 LFS로 추적한다. 새 바이너리 확장자를 쓰면 먼저 `Content`의 `.gitattributes`에 더한다.
- 메인 저장소의 원격은 GitHub의 공개 저장소 `hon454/boss-fight`다. 올리지 않은 커밋은 이 PC에만 있다.
- 메인 저장소에서 원격에 올리는 브랜치는 `main`과 `page`뿐이다. 사용자가 말할 때만 올린다.
- `Content`의 원격은 GitHub의 비공개 저장소 `hon454/boss-fight-content`다. 스크립트는 이 원격에 올리거나 이 원격에서 받지 않는다. 올리는 일은 사용자가 한다. 올리지 않은 Content 커밋은 이 PC에만 있다.
- `Content` 저장소를 공개로 바꾸지 않는다. 이유는 [ADR 0041](decisions/0041-content-is-a-private-submodule-that-the-factory-tools-handle.md)에 있다.
- 메인 워크스페이스 `G:\BossFight`는 항상 `main`이다.
- stash, reset, 히스토리 수정은 어느 세션이든 사용자에게 먼저 묻는다.
- 엔진 업그레이드 시험은 폴더를 통째로 복사해 따로 한다.
- 커밋 메시지는 Conventional Commits 형식이다. 제목 줄은 영어로 쓴다. 빈 줄 뒤 본문에 주요 변경을 한국어 불릿으로 적는다.

```
feat(combat): add sweep-based melee hit detection

- 히트 윈도우 동안 프레임 사이 무기 소켓 궤적을 스윕
- 같은 스윙에서 이미 맞은 액터는 제외
```

### 유출 방지 검사

`Check-PublicGuard.ps1`은 공개하면 안 되는 것이 메인 저장소에 들어가거나 GitHub에 올라가지 않게 막는다. `Tools/Hooks/`의 Git 훅이 커밋하고 올릴 때마다 부른다. `Merge-Item.ps1`은 Content를 옮기기 전에 같은 검사를 한다.

| 막는 것 | 커밋할 때 | 올릴 때 |
|---|---|---|
| 목록에 있는 말 | 더한 줄, 새 경로, 커밋 메시지 | 원격에 없는 커밋 모두와 끝 커밋의 트리 전체 |
| 작성자나 커미터의 이메일이 정한 noreply 주소가 아닌 것 | 지금 만드는 커밋 | 원격에 없는 커밋 모두 |
| `.uasset`, `.umap`, 소리, `.fbx`, `.blend`, LFS 포인터 | 더하거나 고친 파일 | 위와 같다 |
| 허용한 폴더와 확장자 밖의 파일 | 더하거나 고친 파일 | 위와 같다 |
| 그림의 메타데이터에 든 개인정보와 생성 ID | 더하거나 고친 그림 | 위와 같다 |
| `main`과 `page`가 아닌 브랜치, 모든 태그 | 막지 않는다 | 막는다 |

- 목록은 `BossFightShared\Private\PublicGuard\`에 있다. 막을 말이 들어 있으므로 저장소에 넣지 않는다. `words.txt`는 막을 말, `exceptions.txt`는 예외, `noreply.txt`는 이메일 주소다. 쓰는 법은 `Tools/lib/BossFightGuard.ps1`의 `Read-BFGuardList` 주석에 있다.
- 목록이 없으면 커밋은 경고만 하고 올리기는 막는다.
- 검사는 막은 말이나 주소를 출력하지 않는다. 파일과 줄 번호, `words.txt`의 줄 번호를 출력한다.
- 허용한 폴더와 확장자는 `Tools/lib/BossFightGuard.ps1`의 맨 위에 있다. 새 폴더나 새 확장자를 공개할 때는 이 표에 더한다.
- 메인 저장소의 이메일은 `Tools\Set-ContentConfig.ps1 -NoReply`로 넣는다. 훅은 `Tools\Set-ContentConfig.ps1 -Hooks`로 건다. 저장소마다 한 번이면 된다. 모든 워크트리가 메인 워크스페이스의 훅을 쓴다.
- 훅을 걸면 Git은 `.git/hooks`의 Git LFS 훅을 부르지 않는다. `Tools/Hooks/`의 훅이 Git LFS를 이어 부른다.
- 훅을 `--no-verify`로 건너뛰지 않는다. 막힌 것이 틀렸으면 `exceptions.txt`에 더할지 사용자에게 묻는다.
- 커밋 하나의 트리 전체를 보려면 `Check-PublicGuard.ps1 -Tree <커밋>`을 부른다.

## 에디터와 MCP

에디터는 `Tools/Editor.ps1` 하나로 다룬다. 메인 세션, 공장장, 작업자 모두 같다. Claude Code의 MCP 서버 설정으로 에디터에 붙지 않는다. 근거는 [ADR 0031](decisions/0031-sessions-reach-the-editor-through-one-script.md)에 있다.

### `Editor.ps1`

`powershell -NoProfile -ExecutionPolicy Bypass -File G:\BossFight\Tools\Editor.ps1 <명령> -Workspace <작업 공간>`으로 부른다. `-Workspace`를 빼면 스크립트가 든 작업 공간이다.

| 명령 | 하는 일 |
|---|---|
| `start` | 그 작업 공간의 에디터를 자기 포트로 켜고, 에디터가 그 프로젝트 경로로 답할 때까지 기다린다 |
| `stop` | 에디터에 종료를 요청하고 프로세스가 끝날 때까지 기다린다. 에디터가 답하지 않으면 `/F` 없는 `taskkill`을 보낸다 |
| `status` | 에디터가 켜져 있는지, PID와 프로젝트 경로를 출력한다 |
| `python -Code '<코드>'` 또는 `-File <경로>` | 에디터 안에서 Python을 실행하고 마지막 식의 값을 출력한다 |
| `call -Toolset <이름> -Tool <이름> -Arguments '<JSON>'` | 엔진 도구 하나를 부른다 |
| `list` | 엔진 도구 묶음 목록을 출력한다 |
| `describe -Toolset <이름>` | 그 묶음의 도구와 입력 형식을 출력한다 |

- 호출마다 연결을 새로 연다. 에디터를 언제 껐다 켜도 다음 호출이 붙는다.
- 호출마다 에디터의 프로젝트 경로를 대조한다. 다른 작업 공간의 에디터면 호출하지 않고 종료 코드 5로 끝난다.
- 에디터가 꺼져 있으면 종료 코드 6으로 끝나고 켜는 명령을 알려 준다.
- 결과가 `-MaxPrint`(기본 20000자)보다 길면 `<작업 공간>\context\out\editor\`에 파일로 쓰고 경로를 출력한다.
- Python 안에서는 맨 위에서 `await`를 쓸 수 있고 `call_tool(이름, **인자)`로 엔진 도구를 부른다. `print`는 결과가 아니라 에디터 로그로 간다. 돌려받을 값은 스크립트의 마지막 식으로 둔다.
- 조립 스크립트는 `exec(open(...).read())`로 불러 쓰는 형식이다. 각 파일 머리의 예를 `python -Code`에 그대로 넣는다.
- 도구는 `list`와 `describe`로 찾는다. 함수 문서는 `call -Toolset editor_toolset.toolsets.python_scripting.PythonScriptingTools -Tool get_symbol`로 본다.
- 내장 툴셋으로 안 되는 일이 있으면 자체 툴셋을 만들지 않는다. 사용자와 먼저 논의한다.
- `.uproject`나 `Config/`를 고치기 전에 에디터가 켜져 있는지 `status`로 확인한다.

### 에디터 켜기

- 스크립트는 폴더 이름에서 포트를 정한다. 메인 폴더 이름이면 8000, 그 뒤에 `WorkTree<N>`이 붙으면 8000+N이다. 다른 이름이면 켜지 않는다.
- 스크립트는 `-ModelContextProtocolPort=N`을 붙여 켜고 PID를 출력한다. 엔진은 실행 인자의 포트를 설정값보다 먼저 쓴다(`ModelContextProtocolSettings.cpp:21`).
- 그 포트를 다른 프로세스가 쓰고 있거나 같은 `.uproject`의 에디터가 이미 켜져 있으면 켜지 않는다.
- 실행 인자 없이 켠 에디터는 설정값 8000으로 서버를 열어 메인 에디터와 다툰다. 그래서 작업 워크트리의 에디터를 손으로 켜지 않는다.
- 스크립트는 촬영 잠금을 확인한다. 살아 있는 PID의 잠금이 있으면 켜지 않는다. 규칙은 [testing.md](code-standards/testing.md)의 "촬영 잠금"에 있다.
- 메인 에디터는 사용자가 직접 지시할 때만 켠다.
- 스크립트가 켠 에디터는 PC의 스피커가 꺼져 있다. 게임은 소리를 그대로 내므로 녹음에는 남는다. `Run-Tests.ps1`도 스피커를 끈다. 사용자가 직접 켠 에디터는 스피커가 켜져 있다.

| `start`의 옵션 | 하는 일 |
|---|---|
| `-Speaker` | 스피커를 켠다. 사용자가 이 PC에서 소리를 들을 때만 쓴다 |
| `-GameSound All`, `BGM`, `SFX`, `None` | 게임이 낼 소리를 고른다. 모두(기본), 음악만, 음악 말고 나머지만, 없음 |

켠 뒤에는 콘솔 명령 `bf.Sound.Speaker`, `bf.Sound.BGM`, `bf.Sound.SFX`에 0이나 1을 붙여 바꾼다.

#### 누가 켜고 끄는가

세션이 에디터를 직접 켜고 끈다. 사용자에게 부탁하지 않는다. 사용자가 2026-12-05에 정했다.

- 에디터가 필요한데 꺼져 있으면 그 일을 하는 세션이 `start`로 켠다. 공장장은 작업자를 보내기 전에 에디터를 켜 둘 필요가 없다.
- 핫 리로드로 되면 핫 리로드를 쓴다.
- 에디터 빌드가 필요하면 세션이 에디터를 끄고 빌드한 뒤 다시 켠다.
- 끄기 전에 저장하지 않은 변경을 확인한다. 변경이 있으면 끄지 않고 공장장에게 알린다.
- 배정, 병합, 배정 해제 스크립트는 켜진 작업 에디터를 끄지 않는다. 브랜치를 바꿀 때 에디터가 읽는 파일이 달라지지 않으면 에디터를 켠 채 진행한다. 달라지면 멈추고 에디터를 끄라고 알린다.

#### 언제 끄는가

세션은 에디터로 하는 단계가 끝나면 자기가 켠 에디터를 바로 끈다. 사용자가 2026-12-15에 정했고, 2026-12-19에 "단계가 끝나면 바로"로 좁혔다. 에디터를 켜는 데 30초쯤 걸리므로 다시 켜는 비용이 작다.

- 에디터로 하는 단계(PIE 확인, 조립 스크립트 실행, 촬영)가 끝나면 끈다. 다음 단계에서 필요하면 다시 켠다.
- 늦어도 최종 보고를 쓰기 전에 끈다.
- 사용자가 에디터에서 직접 볼 것이 있으면 켜 둔다.
- 저장하지 않은 변경이 있으면 위 "누가 켜고 끄는가"를 따른다.
- 최종 보고에 에디터의 상태를 적는다. 켜 두었으면 PID와 까닭을 적는다.
- 에디터 안에서 도는 Python 스크립트가 끝난 뒤에 끈다. 도는 중에 끄면 스크립트의 정리 코드가 이미 내려간 모듈을 불러 에디터가 크래시한다(2026-12-29).
- 스크립트의 `finally`에서 `unreal` 함수를 부르지 않는다. 재질을 다시 만든 실행에서는 `get_statistics`를 부르지 않는다. 둘 다 에디터가 크래시한 적이 있다(2026-12-29).
- 끄는 절차는 [testing.md](code-standards/testing.md)의 "에디터를 끌 때"에 있다.

세션은 자기가 켜지 않은 에디터를 끄지 않는다.

- 사용자가 켠 에디터는 끄지 않는다.
- 다른 세션이 켠 에디터는 끄지 않는다. 예외로, 공장장은 자기가 보낸 작업자가 돌아온 뒤 남긴 에디터를 끈다. 절차는 `run-factory` 스킬의 7번에 있다.
- 남은 에디터가 작업을 막으면 PID를 적어 공장장에게 알린다.

남은 에디터는 다음 세션을 막는다. `Editor.ps1 start`는 같은 `.uproject`의 에디터가 켜져 있으면 켜지 않는다. 켜진 에디터는 그 워크트리의 빌드와 `Run-Tests.ps1`을 막는다. 세션이 중간에 멈추면 에디터가 남는다. 남은 에디터를 누가 켰는지는 나중에 알 수 없다.

### 작업자 정의

작업자는 정의 파일 `.claude/agents/worker.md` 하나로 띄운다. 워크트리 경로는 브리프의 "워크트리" 줄로 넘긴다.

- 작업자는 `git -C <워크트리>`와 절대 경로로 일한다. 에디터는 `Editor.ps1 -Workspace <워크트리>`로 다룬다.
- 정의 파일은 세션이 시작할 때 읽힌다. 고친 뒤에는 공장장 세션을 다시 시작한다.
- 정의 파일은 Claude Code 전용 어댑터다. 규칙 본문은 `docs/`와 스킬에 둔다([ADR 0028](decisions/0028-agents-md-loads-one-routing-skill-and-hooks-only-report-state.md)).

### 호출이 바로 돌아오게 하는 설정

`Config/DefaultEditorPerProjectUserSettings.ini`의 MCP 절에 `MaximumProtocolVersion=Version2025_11_25`를 둔다. 이 줄을 지우지 않는다.

- 이 줄이 없으면 엔진의 MCP 서버가 tasks 확장을 알리는 클라이언트의 툴 호출을 작업(task)으로 답한다. 결과가 호출의 답으로 오지 않는다.
- 서버는 프로토콜이 `2026-07-28`이고 클라이언트가 tasks 확장을 알리면 호출을 작업으로 만든다(`ModelContextProtocolServer.cpp:1483`). 엔진의 기본 상한이 `2026-07-28`이다(`ModelContextProtocolVersion.h:26`).
- `Editor.ps1`은 `2025-11-25`로 연결하고 tasks 확장을 알리지 않는다. 이 줄은 다른 MCP 클라이언트가 에디터에 붙을 때를 위한 것이다.
- 에디터는 켜질 때 이 값을 읽는다. 상한을 내려서 못 쓰게 되는 기능은 확인하지 않았다. 엔진을 올리면 이 절을 다시 확인한다.

### `.mcp.json`

- `.mcp.json`에는 Unreal 에디터를 두지 않는다. 지금은 Blender 서버만 있다.
- `.mcp.json`은 추적하지 않는다. 작업 공간마다 로컬 파일로 둔다. 저장소에는 견본 `.mcp.json.example`을 둔다.

### MCP로 닿지 않는 화면

StateTree Debugger와 Unreal Insights의 화면은 MCP로 읽지 못한다. 이 화면을 쓰는 방법은 목적에 따라 고른다. 사용자가 2026-12-12에 정했다.

| 목적 | 방법 | 예 |
|---|---|---|
| 분석. 세션이 판단의 근거로 쓴다 | GUI를 쓰지 않는다. 콘솔 명령(`Editor.ps1`), 로그, trace 파일을 쓴다 | StateTree 전이는 `LogStateTree` 로그를 Verbose로 올려 읽는다 |
| 보여 주기. 사용자에게 보일 자료나 포트폴리오 자료다 | 컴퓨터 사용으로 GUI를 조작하고 화면을 찍는다 | 단계 끝 판정 때 보일 StateTree Debugger 화면, 공개 문서에 넣을 Insights 화면 |

- 스펙이 화면 캡처를 정했으면 스펙을 따른다.
- trace는 `.utrace` 파일로 남긴다. 명령줄로 분석하는 방법은 아직 확인하지 않았다.
- 컴퓨터 사용으로 찍은 화면을 파일로 남기는 방법은 아직 확인하지 않았다. 처음 쓰는 세션이 확인하고 여기에 적는다.

컴퓨터 사용은 앱마다 사용자의 허용을 받아야 한다. 허용은 세션 단위이고 최대 24시간 유효하다. 에이전트는 허용 창을 대신 누르지 못한다.

1. 보여 주기 자료가 필요한 세션은 첫 단계에서 허용을 요청한다.
2. 필요한 앱을 한 번에 요청한다. 보통 UnrealEditor와 UnrealInsights다.
3. 자율 모드에 들어가기 전에 공장장은 이 허용을 떠나기 전 합의에 넣는다.
4. 허용을 받지 못했으면 그 화면 작업을 미루고 공장장에게 알린다.

## 빌드

같은 엔진을 쓰는 에디터와 빌드는 엔진 전체에 걸친 잠금 두 개를 나눠 쓴다. 2026-12-10에 확인했다.

| 잠금 | 범위 | 결과 |
|---|---|---|
| UBT 단일 실행 뮤텍스 | UBT 경로마다 하나다(`UnrealBuildTool.cs:460`). 이 엔진에서는 하나다 | 두 워크트리의 빌드는 동시에 돌지 않는다. `-WaitMutex`가 있으면 앞 빌드를 기다린다 |
| Live Coding 뮤텍스 | 에디터 실행 파일 경로마다 하나다(`LiveCodingModule.cpp:1155`) | 어느 에디터든 Live Coding이 켜져 있으면 다른 워크트리의 기본 빌드가 거절된다. 메시지는 `Unable to build while Live Coding is active`다 |

- `-NoHotReloadFromIDE`를 붙인 빌드는 Live Coding 검사를 건너뛴다(`HotReload.cs:272`).
- 워크트리마다 `Binaries`가 따로다. 그래서 다른 워크트리의 에디터가 쓰는 DLL을 덮지 않는다.
- 같은 워크트리의 에디터가 켜져 있으면 그 에디터의 DLL을 덮을 수 없다. 이때는 Live Coding을 쓰거나 에디터를 닫는다.

### 빌드 명령

사용자가 2026-12-10에 정했다.

- 빌드는 항상 `-WaitMutex -NoHotReloadFromIDE`를 붙여 실행한다. `Build-Editor.ps1`과 `Run-Tests.ps1`이 붙인다. 스크립트 없이 빌드할 때는 세션이 직접 붙인다.
- 같은 작업 공간의 에디터가 켜져 있으면 `Build-Editor.ps1`은 빌드하지 않는다. `-Force`는 이 확인을 건너뛴다.
- 빌드를 겹쳐 요청해도 된다. 차례로 돈다.

## 제작 세션

제작 세션은 클립, 소리, VFX를 판마다 사용자에게 보이고 판정을 받는다. 사용자가 공장장을 거치지 않고 직접 상대한다.

- 판정 반복은 한 번에 하나만 연다. 드래곤 클립의 AI 영상 시안 단계는 예외다. 여러 클립의 시안을 나란히 해도 된다(사용자, 2026-12-22). 사용자가 넘기라고 하면 세션은 한 번 알리고 따른다.
- Blender만 쓰는 작업은 워크트리 없이 공유 폴더에서 한다.
- 확정 전에는 저장소와 에디터를 건드리지 않는다. VFX는 예외다. 아래 "VFX 제작"에 있다.
- 판 기록은 메인 워크스페이스에서 `main`에 한 줄로 커밋한다.
- 확정되면 임포트를 일감으로 `docs/inbox.md`에 올린다. 공장장이 작업자에게 맡긴다.
- 판을 확정한 세션은 클립 교훈을 [animation-authoring.md](../architecture/animation-authoring.md)에 직접 올린다.
- 애니메이션 제작의 규칙은 [animation-authoring.md](../architecture/animation-authoring.md)에 있다.

### VFX 제작

Niagara와 머티리얼은 에디터 안에서만 만들 수 있다. 그래서 VFX 제작 세션은 확정 전에도 에디터를 쓴다. 사용자가 2026-12-12에 정했다.

- 빈 작업 워크트리가 있으면 그 에디터를 쓴다. 모두 차 있으면 메인 에디터를 쓴다.
- 에셋은 `Content/_BossFight/Scratch/<이펙트 이름>/`에만 만든다. Git이 이 폴더를 무시한다.
- C++, `Config/`, 추적하는 에셋은 고치지 않는다. 그런 변경이 필요해지면 멈추고 사용자에게 알린다.
- 메인 에디터를 쓰는 동안 병합 요청이 오면 Scratch를 저장하고 에디터를 끈다. `Merge-Item.ps1`은 메인 에디터가 켜져 있으면 병합하지 않는다.
- PIE 영상은 [testing.md](code-standards/testing.md)의 "촬영 잠금"을 따른다.
- 확정되면 일감으로 받는다. 받는 워크트리는 Scratch 파일을 같은 상대 경로로 복사하고 그 에디터에서 정식 폴더로 옮긴다. 패키지 경로가 같아야 참조가 깨지지 않는다.

## 공유 폴더

공유 폴더의 기본값은 작업 폴더와 같은 폴더 아래의 `BossFightShared`다. 환경 변수 `BOSSFIGHT_SHARED`로 바꾼다. 워크트리를 메인과 다른 폴더 아래에 두면 환경 변수를 쓴다. 다시 만들 수 있거나 큰 운영물을 둔다. 결정, 규칙, 공장 로그처럼 근거가 되는 기록은 저장소에 둔다. 새 클립은 `Clips\`에만 둔다.

```
BossFightShared\
├─ Source\      구매·다운로드 원본. 고치지 않는다
├─ Clips\       Clips\<Dragon|Player>\<클립 이름>\{reference, blend, preview, fbx, reports}, Clips\<대상>\common\
├─ Models\      메시·텍스처 작업
├─ Sfx\         생성·조달한 소리
├─ Vfx\         VFX 작업 파일
├─ Review\      질문지 작업 폴더
├─ Notes\       세션 공유 노트, 조사 초안, 이동 기록
├─ Tools\       외부 도구(video2rig)
├─ ContentLfs\  Content 복제본이 함께 쓰는 LFS 파일. git lfs prune을 쓰지 않는다
├─ Builds\      패키징한 빌드. Builds\<날짜>-<커밋>\
├─ PsoList\     패키지에 넣는 PSO 목록(testing.md의 "PSO 목록")
├─ Private\     공개하지 않는 자료. 유출 방지 검사의 목록(PublicGuard)이 여기에 있다
└─ Archive\     버린 시험, 닫은 스펙(Specs), 옛 측정 기록(Evidence)
```

- 에디터가 스스로 쓰는 것은 각 작업 공간의 `Saved`에 둔다. `Logs`, `Autosaves`, `Recordings`, `Cooked`가 여기에 든다.
- 저장소의 `.claude/settings.json`에 `permissions.additionalDirectories`로 이 경로를 넣는다. 체크아웃으로 모든 워크트리에 같이 온다.
- 데스크톱 앱의 "BossFight" 프리셋의 추가 폴더에 공유 폴더와 작업 워크트리를 모두 넣는다. 워크트리용 프리셋은 만들지 않는다.
- 공유 폴더의 백업은 아직 없다. 확정된 클립의 키 파일과 스크립트는 저장소에 넣는다.

## 세션 시작 훅

- 세션 시작 훅은 하나만 둔다. 저장소의 `.claude/settings.json`에 등록한다. 명령은 `powershell -NoProfile -ExecutionPolicy Bypass -File "$CLAUDE_PROJECT_DIR/Tools/SessionStart.ps1"`이다.
- 훅은 오류가 나도 세션을 막지 않는다. 오류는 한 줄로 출력한다.
- 훅은 지침을 넣지 않고 상태만 보여 준다([ADR 0028](decisions/0028-agents-md-loads-one-routing-skill-and-hooks-only-report-state.md)).
- 출력하는 것은 여섯 가지다. 내 작업 공간과 에디터 포트(켜짐 여부), 일감 브랜치, 대기열의 모드와 상태별 개수, needs-human의 절별 개수, 확인표의 물음 수와 찬 장면, 수신함 줄 수다.
- 일감 브랜치는 `git worktree list`에서 읽는다. 공장 파일은 메인 워크스페이스의 `docs/`에서 읽는다.
- `Content/`가 서브모듈이고 상태나 Git 설정이 어긋나 있으면 경고를 한 줄 더한다. 멈췄거나 돌고 있는 병합이 있으면 그 줄에 일감 번호를 적는다. 할 일은 적지 않고 `Check-Content.ps1`의 이름만 적는다.
- 유출 방지 검사의 훅이 걸려 있지 않거나 메인 저장소나 Content 복제본에 noreply 주소가 없으면 경고를 한 줄 더한다.
- 메인 워크스페이스가 `main`이 아니면 경고를 한 줄 더한다.
