# ADR (Architecture Decision Record)

소스 코드로 알 수 없는 결정과 그 이유를 남긴다. 형식은 MADR 최소형에 한 문단 요약(Y-statement)을 더한 [TEMPLATE.md](TEMPLATE.md)다.

ADR에 적힌 옛 커밋 해시는 공개하기 전 저장소의 것이다. 저장소 밖의 경로와 `SourceArt/Generated/`는 개발 PC에만 있다. 모두 이 저장소에서 열리지 않는다.

## 언제 쓰는가

세 조건을 모두 만족할 때만 쓴다.

| 조건 | 뜻 |
|---|---|
| 되돌리기 어렵다 | 나중에 바꾸면 실제 비용이 든다. |
| 맥락 없이는 의아하다 | 코드를 읽는 사람이 "왜 이렇게 했지"라고 물을 만하다. |
| 실제 절충이 있었다 | 진짜 대안이 있었고 구체적 이유로 하나를 골랐다. |

해당하는 예는 다음과 같다.

- 엔진 기능과 플러그인 채택.
- 모듈 경계.
- 데이터 형식.
- 의도적으로 하지 않기로 한 것(예를 들면 리플리케이션 없음).
- 당연해 보이는 길에서 벗어난 선택.

해당하지 않는 것은 다음 자리에 둔다.

- 명명, 폴더, 형식 같은 규약 → architecture.
- 수치 튜닝 값 → 데이터 에셋.
- 작업 순서와 일정 → 일감 목록과 공장 대기열.

## 만드는 법

1. [TEMPLATE.md](TEMPLATE.md)를 `NNNN-kebab-제목.md`로 복사한다. 번호는 마지막 번호 다음 번호를 쓴다. 제목은 주제가 아니라 문제와 고른 해법을 담는다.
2. `status: proposed`로 두고 사용자와 논의한다. 조용히 쓰지 않는다.
3. 사용자가 수락하면 `status: accepted`로 바꾸고 아래 목록에 한 줄을 추가한다.
4. 그 결정이 정한 규약을 architecture, `docs/developing/`, 스킬이 서술하고 있으면 같은 변경에서 함께 고친다.

짧게 쓴다. 채울 내용이 없는 절은 뺀다.

## 불변 규칙

- 수락된 ADR의 본문은 고치지 않는다.
- 예외가 한 번 있었다. 저장소를 공개하려고 옛 ADR 여섯의 정해진 줄만 고쳤다([ADR 0042](0042-edit-listed-lines-of-old-adrs-once-for-the-public-repository.md)).
- 결정이 바뀌면 새 ADR을 쓴다. 새 ADR의 `supersedes`에 옛 파일명을 적는다.
- 옛 ADR은 `status: superseded`와 `superseded-by` 두 필드만 바꾼다.
- 대체 없이 폐기하면 `status: deprecated`로 바꾼다.
- 제안을 사용자가 받아들이지 않으면 `status: rejected`로 바꾸고 결정 절에 이유를 쓴다. 목록에 한 줄을 남긴다.
- 구현이 ADR과 충돌하면 코드를 ADR에 맞춘다. 맞추지 않으려면 새 ADR을 제안하고 작업을 멈춘다.

## 목록

추가할 때 번호, 제목, 상태를 한 줄씩 적는다. 사용자가 0001~0011을 2026-12-04에, 0012를 2026-12-05에, 0014를 2026-12-06에, 0015를 2026-12-07에, 0016을 2026-12-08에, 0019와 0020을 2026-12-10에, 0021을 2026-12-26에, 0023을 2026-12-12에, 0025를 2026-12-14에, 0026을 2026-12-15에, 0027과 0028을 2026-12-18에, 0029, 0030, 0031을 2026-12-19에, 0032를 2026-12-22에, 0033을 2026-12-23에, 0034~0037을 2026-12-24에, 0038과 0039를 2026-12-29에, 0040을 2026-12-30에, 0041과 0042를 2026-12-31에, 0043을 2027-01-01에 수락했다. 0017은 아직 제안이라 목록에 없다.

| 번호 | 제목 | 상태 |
|---|---|---|
| [0001](0001-single-player-only-with-standard-gas-structure.md) | 싱글플레이 전용으로 만들되 GAS 표준 구조는 따른다 | accepted |
| [0002](0002-engine-built-in-mcp-as-the-only-editor-bridge.md) | 에디터 제어는 엔진 내장 MCP만 쓴다 | accepted |
| [0003](0003-game-logic-in-cpp-assets-hold-data-only.md) | 게임 로직은 C++, 에셋은 데이터 전용 | accepted |
| [0004](0004-dragon-boss-from-a-non-unreal-fbx-asset.md) | 보스는 언리얼 포맷이 없는 드래곤 에셋으로 만들고 없는 클립은 직접 제작한다 | accepted |
| [0005](0005-one-checkout-sequential-specs-on-squashed-branches.md) | 체크아웃 하나에서 스펙을 순차로 진행하고 브랜치를 squash 병합한다 | superseded (0020) |
| [0006](0006-gameplay-cameras-plugin-behind-a-request-boundary.md) | Gameplay Cameras 플러그인을 요청 경계 뒤에 둔다 | accepted |
| [0007](0007-generate-assets-first-buy-second.md) | 에셋 공백은 생성을 먼저, 구매를 나중에 | superseded (0033) |
| [0008](0008-isolate-third-party-assets-for-a-public-repository.md) | 공개 저장소를 위해 외부 에셋을 격리한다 | superseded (0012) |
| [0009](0009-route-player-input-through-ability-input-tags.md) | 플레이어 입력은 어빌리티 입력 태그를 거친다 | accepted |
| [0010](0010-frame-to-frame-socket-sweeps-with-bone-hitzones.md) | 프레임 사이 소켓 스윕과 본 기반 Hitzone | accepted |
| [0011](0011-ui-with-mvvm-and-commonui.md) | UI는 UMG에 MVVM과 CommonUI를 더한다 | accepted |
| [0012](0012-fab-assets-keep-source-data-but-allow-import-and-link-settings.md) | 구매 에셋은 격리하되 원본 데이터만 고정하고 임포트·연결 설정은 허용한다 | superseded (0040) |
| [0013](0013-author-added-animations-from-ai-reference-video-keyed-in-blender.md) | 추가 애니메이션은 AI 영상을 참고로 삼아 에이전트가 Blender에서 만든다 | superseded (0014) |
| [0014](0014-author-added-animations-from-curve-files-with-user-review-loop.md) | 추가 애니메이션은 곡선 파일에서 스크립트가 키를 만들고 사용자가 영상을 보며 반복한다 | superseded (0032) |
| [0015](0015-editor-only-authoring-functions-in-a-separate-editor-module.md) | 제작 함수는 별도 에디터 모듈에 둔다 | accepted |
| [0016](0016-dodge-input-window-on-attack-montages.md) | 공격 중 회피 입력은 몽타주의 접수 구간으로 받고 그 밖의 선입력은 한 칸에 유효 시간으로 받는다 | accepted |
| [0018](0018-dragon-clips-from-ai-video-read-by-a-rig-trained-reader.md) | 드래곤 새 클립은 AI 영상을 우리 리그로 학습한 판독기로 읽어 키의 바탕으로 삼을 수 있다 | rejected (2026-12-10, 시험에서 에이전트 경로가 나았다) |
| [0019](0019-guard-stamina-cost-outside-the-damage-execution.md) | 막은 적중의 Stamina 소모는 피해 계산 밖에서 맞은 쪽이 깎는다 | accepted |
| [0020](0020-parallel-specs-in-delegated-worktrees-with-one-port-each.md) | 메인 워크스페이스는 `main`에 고정하고 스펙은 포트를 하나씩 가진 위임 워크트리에서 병렬로 진행한다 | superseded (0027) |
| [0021](0021-dragon-look-at-judged-in-cpp-posed-by-control-rig-aim.md) | 드래곤의 바라보기는 클립에 굽지 않고 C++가 판단하며 Control Rig의 Aim이 포즈를 만든다 | accepted |
| [0022](0022-lock-on-points-as-bone-name-and-offset-in-a-data-asset.md) | 록온 지점은 데이터 에셋에 본 이름과 오프셋으로 적고 소켓과 스켈레톤 사본을 쓰지 않는다 | rejected (2026-12-11, 사용자가 오프셋을 뺐다. 본 이름만 적는다) |
| [0023](0023-boss-statetree-owns-the-decision-structure.md) | 보스 StateTree가 판단 구조를 갖고 C++ 노드는 범용 부품으로 둔다 | superseded (0026) |
| [0024](0024-dragon-physics-bodies-block-the-player-with-a-cpp-push-out.md) | 드래곤의 피직스 바디가 플레이어의 이동을 막고, 루트 캡슐은 막지 않으며, C++ 밀어내기가 겹침을 푼다 | superseded (0025) |
| [0025](0025-dragon-bodies-push-the-player-around-their-motion-and-the-tail-passes-through.md) | 꼬리를 뺀 드래곤의 피직스 바디가 플레이어를 막고, C++ 밀어내기는 움직이는 바디의 옆이나 뒤로 플레이어를 민다 | accepted |
| [0026](0026-boss-statetree-owns-pattern-choice-too.md) | 보스 StateTree가 패턴 선택까지 갖고, 패턴 하나를 상태 하나로 둔다 | accepted |
| [0027](0027-one-factory-loop-runs-the-work-queue-in-two-modes.md) | 공장장 하나가 일감 대기열을 루프로 돌리고, 사용자가 자리에 있는지에 따라 두 모드로 판정한다 | accepted |
| [0028](0028-agents-md-loads-one-routing-skill-and-hooks-only-report-state.md) | AGENTS.md가 안내용 메타 스킬 하나를 반드시 읽게 하고, 훅은 상태만 보여 준다 | accepted |
| [0029](0029-two-procedure-skills-and-specs-outside-the-repository.md) | 절차 스킬은 공장 운영과 변경 리뷰 둘만 두고, 스펙은 저장소 밖 `context/`에 둔다 | accepted |
| [0030](0030-retry-resets-player-and-boss-in-place.md) | 재도전은 레벨을 다시 열지 않고 게임 쪽 흐름 관리자가 플레이어와 보스를 제자리에서 초기화한다 | accepted |
| [0031](0031-sessions-reach-the-editor-through-one-script.md) | 모든 세션은 Claude Code의 MCP 연결 대신 스크립트 하나로 에디터를 다룬다 | accepted |
| [0032](0032-new-dragon-clips-start-from-a-confirmed-seedance-draft.md) | 드래곤의 새 클립은 Seedance 시안을 사용자가 확정한 뒤 키 파일로 리그에서 만든다 | accepted |
| [0033](0033-generate-sfx-first-but-weigh-purchases-for-vfx-and-backgrounds.md) | SFX는 AI로 생성하고 VFX와 배경은 구매 후보도 처음부터 함께 본다 | accepted |
| [0034](0034-dragon-hit-reaction-as-a-computed-pose-over-the-playing-animation.md) | 드래곤의 피격 반응은 재생 중인 애니메이션 위에 계산한 포즈를 더해 만든다 | accepted |
| [0035](0035-developer-tuning-panel-in-slateim-changes-assets-in-memory.md) | 개발용 조정 패널은 SlateIM으로 만들고 설정 에셋의 값을 메모리에서만 바꾼다 | accepted |
| [0036](0036-tests-guard-only-silent-rules-and-the-full-run-comes-before-the-merge.md) | 테스트는 조용히 깨지는 규칙만 남기고 전체 실행은 병합 직전에 한다 | accepted |
| [0037](0037-remove-the-disabled-early-push-code.md) | 꺼 둔 "미리 비켜나기" 코드는 보관하지 않고 지운다 | accepted |
| [0038](0038-a-contact-keeps-its-push-direction-even-when-the-body-slows.md) | 한 번 닿아 있는 동안에는 느린 바디도 처음 민 방향을 지킨다 | accepted |
| [0039](0039-montage-windows-choose-which-boss-parts-do-not-push.md) | 몽타주에 놓은 구간에서 고른 부위는 플레이어를 막기만 하고 밀지 않는다 | accepted |
| [0040](0040-split-content-by-origin-and-keep-unused-fab-assets-out-of-git.md) | `Content/`를 직접 만든 것, 쓰는 구매 에셋, 쓰지 않는 구매 에셋으로 나누고 쓰지 않는 것은 Git에 넣지 않는다 | accepted |
| [0041](0041-content-is-a-private-submodule-that-the-factory-tools-handle.md) | `Content/`를 비공개 저장소의 서브모듈로 두고 공장 도구가 두 저장소를 함께 다룬다 | accepted |
| [0042](0042-edit-listed-lines-of-old-adrs-once-for-the-public-repository.md) | 저장소를 공개하려고 옛 ADR의 정해진 줄만 한 번 고친다 | accepted |
| [0043](0043-play-checks-live-in-eight-scenes-with-three-questions-each.md) | 플레이 확인은 막는 일과 나눠 여덟 장면의 확인표에 두고, 장면마다 물음을 셋까지만 쌓는다 | accepted |
