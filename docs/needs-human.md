# 사람이 할 일

사람이 지금 답해야 공장이 다시 도는 일만 둔다. 플레이하며 볼 것은 여기에 올리지 않고 [play-check.md](play-check.md)에 둔다. 밀린 결정은 [worklist.md](worklist.md)의 DQ에 있고, 공장장이 필요할 때 여기에 올린다. 늘 비우는 것이 목표다. 비어 있으면 답을 기다리는 일감이 없다. 찬 장면 때문에 기다리는 일감은 확인표에서 본다. 근거는 [ADR 0027](developing/decisions/0027-one-factory-loop-runs-the-work-queue-in-two-modes.md)과 [ADR 0043](developing/decisions/0043-play-checks-live-in-eight-scenes-with-three-questions-each.md)이다.

2026-12-31에 작업 저장소를 공개 저장소로 바꿨다. 그 전의 커밋 해시, 태그, 브랜치는 옛 저장소의 것이다.
`context/`와 저장소 밖 공유 폴더의 자료는 저장소에 없다.

## 쓰는 법

- 공장장이 올리고 지운다. 한 줄에 항목 하나: `- <올린 날> | <일감 ID> | <할 일> | <판정 대상 리비전> | <자료>`.
- 승인과 판정은 적힌 리비전에만 유효하다. 그 뒤에 바뀌면 다시 올린다.
- 답이 나오면 그 줄을 지우고 결과를 제자리로 보낸다. 지우는 일과 결과 기록은 같은 커밋에서 한다.

| 답 | 결과가 가는 곳 |
|---|---|
| 결정 | `game-rules.md`, 스펙, ADR |
| 승인 | `queue.json`의 상태 |

- 영상이나 그림을 보고 골라야 하는 결정은 질문지 아티팩트로 만들고 여기에는 질문지의 이름만 적는다.

## 결정


## 승인
