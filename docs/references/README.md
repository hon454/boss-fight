# 레퍼런스

외부 자료와 엔진 소스를 조사한 결과를 주제별로 남기는 곳이다. 설계 근거로 인용한다.

## 문서 목록

| 문서 | 내용 |
|---|---|
| [runtime-tuning-panel-videos.md](runtime-tuning-panel-videos.md) | 실행 중 조정 패널의 UE 5.9 예제 영상 두 편. 화면 구성, 내보내기, 만드는 순서, 우리 게임에 견준 의견 |
| [gameplay-cameras.md](gameplay-cameras.md) | Gameplay Cameras 플러그인의 5.9 상태, 노드, 디렉터, 위험 |
| [owned-fab-assets.md](owned-fab-assets.md) | 보유한 Fab 에셋의 내용과 공백 |
| [asset-sourcing.md](asset-sourcing.md) | 오디오(구매 후보, Sonniss와 Freesound 같은 무료 출처와 사용 조건, 생성 도구), 드래곤 애니메이션, 드래곤·근접 VFX, 아레나의 조달 후보 |
| [mcp-pie-control.md](mcp-pie-control.md) | `unreal-mcp`로 PIE 제어, 입력, 캡처, 로그, 상태 조회가 되는 범위와 한계 |
| [ai-vfx-animation-workflows.md](ai-vfx-animation-workflows.md) | AI로 게임 VFX와 애니메이션을 만드는 방법, 도구 비교, ElevenLabs의 이미지·영상 모델, 영상→크리처 모션 도구의 성숙도, 이 프로젝트의 후보 |
| [hitbox-and-anim-notify.md](hitbox-and-anim-notify.md) | 히트 판정 방식, AnimNotifyState 설계, GAS 연결, 큰 보스의 부위별 판정 |
| [anim-generation-pipeline.md](anim-generation-pipeline.md) | AI 이미지와 AI 영상으로 드래곤과 플레이어 애니메이션을 만드는 절차 후보, 단계별 도구 |
| [anim-procedure-review.md](anim-procedure-review.md) | ADR 0013 절차의 단계별 검증, 개선안, 에이전트가 생성 서비스에 닿는 경로와 가격, 권장 절차, 첫 시험에서 잴 것 |
| [dragon-clip-authoring-trial.md](dragon-clip-authoring-trial.md) | 새 드래곤 클립(이중 꼬리 휘두르기)을 Blender 스크립트와 사용자 반복으로 만든 시험의 과정, 방법, 한계. 이동 클립의 원본 범위 점검표, 옆걸음 판별 반복 기록(판마다 더함), 이동 클립에서 얻은 것 |
| [video2rig.md](video2rig.md) | Can It Code? 영상 세 편(AS92HYsEBqo, V6WqvqOZdiE, z1mgtUvTdqg)의 세부, video2rig 저장소의 사양·입출력·라이선스·한계, 드래곤 본과 제외 규칙의 대조 |
| [video2rig-dinov3-backbone.md](video2rig-dinov3-backbone.md) | video2rig 판독기의 기반 모델(DINOv2-small) 구조, DINOv3 라이선스와 모델 크기, `net.py`의 교체 지점, 교체 순서 |
| [ai-dragon-animation-workflow.md](ai-dragon-animation-workflow.md) | 드래곤 애니메이션을 AI로 만드는 경로 조사. 골격 무관 생성 모델, 영상→모션, AI 영상 모델, 보조 도구, UE 5.9 런타임층의 후보 표와 우리 리그 맞춤, 출처·굽기·런타임 3층 추천, 클립 분류별 추천, 가장 작은 시험, 유료 결정 항목, 새 ADR이 필요한 경우 |
| [dragon-ai-video-reference-trial.md](dragon-ai-video-reference-trial.md) | 드래곤 AI 영상 레퍼런스 시험(180° 회전)의 설계와 사용자 결정, Seedance 견적, video2rig 원문에서 확인한 규칙, 프롬프트 원칙, 후처리와 합격 기준 |
| [dragon-video-reader-retraining-trial.md](dragon-video-reader-retraining-trial.md) | 원본 클립 자세로 다시 학습한 video2rig 판독기와 DragonMoCap 논문 방식 축소판, ActionMesh V2를 견준 시험. 부위별 3D 오차, 시행착오, 한계, 새 판독기의 위치 |
| [procedural-fbik-dragon-video.md](procedural-fbik-dragon-video.md) | Epic의 UE5 Full Body IK 절차적 드래곤 영상(Z8eqaFG7lZQ)의 세부, UE 5.9에서 바뀐 노드, 큰 보스 사례, 클립 제작에는 쓰지 않고 런타임층(바라보기, 꼬리 물리, 선회 기울기, 지면 맞춤)으로만 가져오자는 판단과 시험안 |
| [elevenlabs-sfx-workflow.md](elevenlabs-sfx-workflow.md) | ElevenLabs 효과음을 브라우저와 커넥터로 만든 시험의 절차, 크레딧, 파일 형식, 손질, 요금제 조건 |
| [agent-limits.md](agent-limits.md) | 에이전트가 시도했다가 실패한 일감의 목록. 일감, 준 입력, 실패한 확인, 날짜, 모델, 다시 시도한 결과 |
| [2026-12-18-agent-workflow-research.md](2026-12-18-agent-workflow-research.md) | 외부의 에이전트 워크플로우 두 사례(Epic의 Lore 저장소, UE 5.9 웹 출시 스웜)의 지침 구조와 작업 절차, 우리 설계와 견준 것 |
| [2026-12-18-workflow-rediscussion-decisions.md](2026-12-18-workflow-rediscussion-decisions.md) | 일감과 워크플로우를 다시 논의해 정한 것의 기록 |
| [2026-12-18-worktree-and-shared-folder-research.md](2026-12-18-worktree-and-shared-folder-research.md) | 워크트리와 저장소 밖 공유 폴더를 쓰는 관행, UE 5.9와 Claude Code의 사정, 위험과 개선안 |
| [2026-12-21-dragon-close-range-design.md](2026-12-21-dragon-close-range-design.md) | 드래곤 근접 패턴 개편의 설계 기록(사용자와 정함). 자리마다 맡는 공격, 새 동작, 있는 행동의 변경, 순서 |
| [2026-12-21-dragon-close-range-rules-amendment.md](2026-12-21-dragon-close-range-rules-amendment.md) | 위 설계에 맞춘 PRD와 game-rules 수정안. 2026-12-22에 승인하고 반영했다 |

## 규칙

- 주제마다 파일 하나를 쓴다. 파일명은 주제를 나타내는 영어 kebab-case다.
- 다른 게임의 분석은 여기에 두지 않는다.
- 맨 위에 조사일과 조사 방법을 적는다.
- 사실마다 출처(링크나 파일 경로)와 신뢰도를 적는다. 직접 읽은 것, 요약만 본 것, 추정을 구분한다.
- 조사의 한계와 확인하지 못한 것을 적는다.
- 레퍼런스는 조사 시점의 기록이다. 결정은 여기에 쓰지 않는다. 결정은 ADR에 쓴다. 현재 동작의 근거로 쓰지 않는다.
- 다시 조사해 내용이 바뀌면 같은 파일을 고친다. 그리고 조사일을 갱신한다.
- 저작물을 길게 옮기지 않는다. 수치와 요지를 적는다. 출처는 링크한다.
