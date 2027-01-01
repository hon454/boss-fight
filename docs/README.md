# 문서 체계

이 프로젝트의 문서는 아래 종류다. 문서와 문장을 쓰는 규칙은 [developing/doc-standards.md](developing/doc-standards.md)에 있다.

문서에 나오는 공유 폴더 `BossFightShared\`와 `context/`는 저장소에 없다. 개발 PC에만 있는 작업 자료다. `Q-NNN`은 일감 번호다.

## 문서 종류

| 문서 | 담는 것 | 수명 |
|---|---|---|
| [PRD.md](PRD.md) | 목표, 비목표, 전투 필러, 필수 시스템 목록, 품질 기준 | 거의 불변. 바꾸려면 사용자 승인을 받는다 |
| [game-rules.md](game-rules.md) | 확정된 게임 규칙과 수치 기준 | 규칙이 확정되거나 바뀔 때 고친다. 대안을 버린 결정은 ADR로 간다 |
| [inbox.md](inbox.md) | 아이디어와 수정 요청의 수신함 | 누구든 덧붙인다. 공장장이 분류한다 |
| [worklist.md](worklist.md) | 영역별 일감, 단계, 결정이 필요한 것, 버린 것 | 공장장만 고친다 |
| [queue.json](queue.json) | 공장 대기열. 모드와 일감의 순서·상태 | 공장장만 고친다 |
| [needs-human.md](needs-human.md) | 사람이 답해야 공장이 도는 일(결정, 승인) | 늘 비운다. 답이 나오면 그 자리에서 지운다 |
| [play-check.md](play-check.md) | 플레이 확인표. 한 판을 플레이하며 볼 물음을 장면별로 셋까지 둔다 | 공장장만 고친다. 답이 나오면 그 자리에서 지운다 |
| [factory-log.md](factory-log.md) | 공장장의 사건 기록. 한 줄에 사건 하나 | 공장장만 덧붙인다 |
| [developing/](developing/README.md) | 일하는 방식. 작업 공간, 스펙 쓰는 법, 코드·문서 기준, ADR | 살아 있음. ADR은 불변이다 |
| 스펙 | `context/`의 작업 문서. 저장소에 없다. 의도, 수용 기준, 판정 지점, 건드릴 에셋 폴더. 규칙은 [developing/specs.md](developing/specs.md) | 일감이 끝나면 `BossFightShared\Archive\Specs\`로 간다 |
| [architecture/](architecture/README.md) | 게임의 구조. 모듈 경계, 데이터 흐름, 태그·폴더·명명 규약, 에셋 출처 표 | 구조나 규약을 바꾸는 변경에서 함께 고친다 |
| [glossary.md](glossary.md) | 게임 용어와 작업 방식 용어 | 용어를 바꾸는 변경에서 함께 고친다 |
| [references/](references/README.md) | 외부 자료와 엔진 소스를 조사한 결과, 출처와 신뢰도 | 조사 시점의 기록 |

공장 파일 여섯(inbox, worklist, queue.json, needs-human, play-check, factory-log)의 근거는 [ADR 0027](developing/decisions/0027-one-factory-loop-runs-the-work-queue-in-two-modes.md)과 [ADR 0043](developing/decisions/0043-play-checks-live-in-eight-scenes-with-three-questions-each.md)이다.

## 무엇을 어디에 쓰는가

- 프로젝트가 왜 존재하고 무엇을 하지 않는가 → PRD.
- 게임이 어떤 규칙과 수치로 도는가 → game-rules.
- 떠오른 아이디어, 고치고 싶은 점 → inbox.
- 할 일과 할 만한 일 → worklist. 순서는 queue.json.
- 사람이 고르거나 승인해야 공장이 도는 것 → needs-human.
- 사람이 플레이하며 볼 것 → play-check.
- 이 일감이 무엇을 만족해야 끝나는가 → 스펙.
- 코드가 어떤 구조와 규약을 따르는가 → architecture.
- 어떻게 일하는가 → developing.
- 왜 이 방식을 골랐고 무엇을 버렸는가 → ADR.
- 외부 자료나 엔진 소스에서 무엇을 확인했는가 → references.
- 그 밖에 코드, 에셋, 커밋 기록으로 알 수 있는 것 → 쓰지 않는다.

일감이 끝날 때 스펙의 내용을 어디로 옮기는지는 [developing/specs.md](developing/specs.md)의 "닫는 법"에 있다.
