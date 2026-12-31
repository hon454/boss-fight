# AI VFX와 애니메이션 생성 워크플로 레퍼런스

| 항목 | 값 |
|---|---|
| 조사일 | 2026-12-05. 2026-12-08에 "ElevenLabs 생성 모델", "영상→크리처 모션 도구의 성숙도", "Kimodo 시험" 절을 더했다 |
| 방법 | 웹 검색, 공식 페이지 읽기, GitHub README, 유튜브 5개 분석, 설치된 UE 5.9 플러그인 소스와 에디터 로그 읽기. 에디터, 빌드, MCP는 쓰지 않았다. 생성 도구를 실행해 시험하지 않았다. |
| 2026-12-08 방법 | ElevenLabs Claude 커넥터의 `creative_get_flow_node_types`와 `creative_get_model_schema`를 불렀다. 크레딧을 쓰지 않았다. `gh api`로 GitHub 저장소의 별, 포크, 커밋, 이슈를 셌다. 웹 검색 2회를 했다. 생성은 하지 않았다 |
| 2026-12-08 Kimodo 시험 방법 | UE 5.9 프리뷰 에디터에서 AnimGenOffline과 Kimodo 플러그인을 켜고 `SK_DarkKnight`로 클립 25개를 생성했다. 시험 뒤 플러그인 설정을 되돌리고 만든 클립을 지웠다 |
| 관련 문서 | `asset-sourcing.md`(2026-12-04). 이 문서는 그 뒤에 바뀐 것과 빠진 것을 적는다. 2026-12-09의 후속 조사는 [ai-dragon-animation-workflow.md](ai-dragon-animation-workflow.md)에 있다. |

## 신뢰도 표시

| 표시 | 뜻 |
|---|---|
| 확인 | 페이지, 파일, 자막을 직접 읽었다. |
| 확인(하위) | 하위 에이전트가 페이지를 읽고 본문을 옮겼다. |
| 요약 | 검색 요약이나 모델 요약만 봤다. |
| 추정 | 출처가 없는 조사자의 판단이다. |
| 직접 실행 | 도구를 이 PC에서 돌렸다. 수치는 그 결과에서 쟀다. |

## 핵심 결론

1. 사람형이 아닌 골격에는 "내 모델을 렌더 → 영상 생성 모델 → 영상에서 관절 복원" 경로가 생겼다. video2rig가 대표다. 만든 사람이 자기 도구를 보고한 것이고, 우리 드래곤으로는 시험하지 않았다. 코드만으로 키를 찍은 결과는 같은 채널이 "blocky"라고 평가했다.
2. 설치된 UE 5.9에는 Niagara, 머티리얼, TextureGraph, Control Rig, Sequencer용 Epic 툴셋이 있고 이 프로젝트 에디터 로그에서 마운트됐다. VFX 조립과 FK 키 입력은 추가 설치 없이 시험할 수 있다(툴 호출은 시험하지 않았다).
3. `owned-fab-assets.md`는 VFX를 "충분함"으로 적는다. 드래곤 화염, 타격, 폭발 VFX를 보유한다. 검 트레일은 하나뿐이다. VFX 에셋을 PIE에서 확인한 기록은 이 조사에 없다.

## 유튜브 레퍼런스

영상 3(V6WqvqOZdiE), 영상 4(AS92HYsEBqo)와 같은 채널의 z1mgtUvTdqg는 [video2rig.md](video2rig.md)에 세부가 있다. 5개 모두 접근했다. 각 영상의 자막 전문을 읽고, 장면 프레임 20장을 저해상도 접촉 시트로 봤다. 영상 전체를 재생해 보지 않았다. 움직임의 품질은 판정하지 않았다. 아래 내용은 제작자의 주장이다(확인: 자막과 설명란).

| 영상 | 제목, 채널, 게시일 | 워크플로(입력 → 도구 → 출력 → 반입) | 도구와 버전 | 한계 |
|---|---|---|---|---|
| [h_mR2BRibZ8](https://www.youtube.com/watch?v=h_mR2BRibZ8) | New Insane AI Animation Workflow with GPT-6 Astra, Stefan 3D AI, 2026-09-14 | 부품별 3D 생성 → Blender 조립과 UV → 영상 생성으로 동작 참고 영상 → 에이전트가 Blender MCP로 리깅하고 프레임을 보며 키 입력 → Unity | Tripo P2, Blender, 영상 모델(자막상 "Cidens 2.5", Seedance 2.5로 추정), GPT-6 Astra, Codex CLI | 전갈. 클립마다 영상 2회 생성과 피드백 1~2회. 약 2시간. 대칭적인 다리를 사람이 지적해 고쳤다. Tripo 홍보 링크가 있다 |
| [peHi4w1SKEA](https://www.youtube.com/watch?v=peHi4w1SKEA) | AI Can Now Make Game VFX. Here's My Workflow, Can It Code?, 2026-11-09 | 영상 모델로 주문 전체의 참고 영상 → 요소를 플립북, 코드, 3D 모델로 분해 → 에이전트가 Python으로 Niagara 조립 → UE 5.8과 Godot 4.7 | Claude Opus 5.5, Seedance 2.5, GPT image, Tripo, Kimodo, video2rig | 영상 한 장으로는 3D 주문이 안 된다. 플립북 3방식 중 영상이 가장 사실적, GPT 시트가 근접, 코드만이 가장 덜 사실적. 영상 방식은 주문당 약 3달러. 알파 처리와 루프 방법은 말하지 않았다. 스킬 파일은 Patreon 유료. Tripo 후원 |
| [V6WqvqOZdiE](https://www.youtube.com/watch?v=V6WqvqOZdiE) | I Tested 9 AI Video Models for Game Animation. Most Failed, Can It Code?, 2026-10-23 | 그리핀의 정면·측면 렌더 → 영상 모델 9종 → video2rig → UE 5.8 | Seedance 2.5·2.0, Kling 4.0·3.0, MiniMax H3, Wan 3.0, Grok 1.5, FLUX 3, Gemini Omni 1.1, Higgsfield | 달리기와 이륙은 합격 모델이 없다. 승자는 걷기 Seedance 2.0, 공격 MiniMax, 비행 Seedance 2.5. 두 시점의 타이밍이 어긋나는 것이 주 실패다. 5초 클립 9~35 크레딧. Higgsfield 후원 |
| [AS92HYsEBqo](https://www.youtube.com/watch?v=AS92HYsEBqo) | AI Can Now Animate Any Monster. Opus 5.5 Built the Tool, Can It Code?, 2026-10-17 | 3D 모델 → UniRig 골격 → 두 시점 렌더 → Seedance → 몬스터별로 학습한 DINOv2 관절 판독기 → Blender Action → 게임 | Seedance 2.5, UniRig, DINOv2, Blender, Godot 4.7, Opus 5.5 | 점 추적, SAM 2, Depth Anything, AP-10K, MoCapAnything은 이 용도에서 실패했다. 가려진 손은 추측이다. 두 시점이 다른 동작이면 다시 생성한다 |
| [evK-Y83Qlco](https://www.youtube.com/watch?v=evK-Y83Qlco) | Crazy AI Animation Workflow - Opus 5.5, Can It Code?, 2026-09-27 | 코드 키프레임(시도 1, 2) → 실패 → 측면 렌더 → Seedance → 외곽선 맞추기(클립당 약 30분) → Godot | Opus 5.5, GPT-6 Astra(Codex), Tripo, Seedance 2.5, Blender, Godot 4 | 단일 시점은 깊이를 모른다. 사람이 물건을 드는 동작은 실패했다. 다리 교차 프레임은 수작업 표시가 필요했다. 곰은 14회 반복 |

## VFX 방법론

| 방법 | 내용과 근거 | 품질 | 신뢰도 |
|---|---|---|---|
| 영상 생성 → 플립북 | 검은 배경 영상 → 프레임 추출 → 격자 시트 → SubUV. [영상 2](https://www.youtube.com/watch?v=peHi4w1SKEA), [Atlas Cloud 글](https://www.atlascloud.ai/blog/tips/video-to-sprite-sheet)(홍보 글, Godot에서만 시험) | 개인 데모. 상용 게임 사례는 찾지 못했다 | 확인(영상), 요약(글) |
| 이미지 모델 → 시트·텍스처·마스크 | GPT 이미지가 시트를 한 장으로 그린다(영상 2). 투명 배경 지원은 [OpenAI 문서](https://developers.openai.com/api/docs/guides/image-generation)에 설정이 있으나 모델별 지원은 확인하지 못했다. [제3자 문서](https://docs.apiyi.com/en/faq/image-transparent-background)는 2026-09-30에 gpt-image-2의 투명 설정이 종료됐다고 한다. 노이즈·마스크 전용 방법은 찾지 못했다 | 데모. 타일링 품질은 미확인 | 확인(영상), 요약 |
| 생성형 에디터 플러그인 | [MythicLemon AI Flipbook Generator](https://forums.unrealengine.com/t/mythiclemon-ai-flipbook-generator-niagara-vfx-spritesheets-from-text-prompts/2724414)는 OpenAI 이미지로 플립북과 Niagara 시스템을 만든다고 한다. [Ludus AI](https://ludusengine.com/blog/ai-workflows-unreal-engine)는 설명 한 줄로 Niagara를 조립한다고 한다 | 공급사 주장. 미시험 | 요약 |
| 서드파티 UE MCP 서버 | [aadeshrao123](https://github.com/aadeshrao123/Unreal-MCP), [voodoofox](https://github.com/voodoofox/unreal-mcp)가 Niagara 툴을 표방한다. Ultimate Engine CoPilot(유료)은 5.9 Preview 2 지원을 표방한다 | 공급사 주장. 미시험 | 요약 |
| LLM·에이전트가 Niagara 조립 | 영상 2는 Python 스크립트로 조립한다. UE 5.9 `NiagaraToolsets`에는 시스템 생성, 이미터·모듈·렌더러 추가, 입력 설정, 컴파일 상태와 문제 조회 툴이 있다 | 실험(Experimental) 플러그인 | 확인(엔진 소스) |
| 에이전트가 머티리얼 조립 | `EditorToolset`의 `MaterialToolset`에 표현식 추가와 연결 툴이 있다. `TextureGraphToolset`은 TextureGraph 에셋을 만든다 | 실험 | 확인(엔진 소스) |
| 셰이더 코드 생성 | Niagara custom HLSL 스킬은 단일 표현식만 허용하고 CPU와 GPU 양쪽 호환을 요구한다. 머티리얼 Custom 노드는 조사하지 않았다 | 제한적 | 확인(엔진 소스) |
| 시뮬레이션 → 플립북(비AI) | EmberGen, `NiagaraFluids`와 [Niagara Flipbook Baker](https://dev.epicgames.com/documentation/en-us/unreal-engine/niagara-flipbook-baker-quick-start-guide-in-unreal-engine), Blender 시뮬레이션(추정) | 프로덕션에서 쓰는 방식이다(추정) | 확인(Baker 문서), 추정 |
| AI가 시뮬레이션을 대체하는가 | 대체한다는 근거를 찾지 못했다. [EmberGen 2.0 Alpha](https://digitalproduction.com/2026/12/01/embergen-2-alpha-sparse-smoke-simulation/)(2026-11-25 출시) 기사에는 AI 언급이 없다 | | 확인(하위), 추정 |

### Niagara 반입 경로

| 항목 | 경로 | 신뢰도 |
|---|---|---|
| SubUV | 격자 시트를 임포트하고 Sprite Renderer의 Sub UV 모듈로 재생한다. Baker 기본값은 8x8, 1024px | 확인(하위, Epic 문서) |
| 알파(AI 영상) | 검은 배경이면 Additive 머티리얼을 쓴다. 연기처럼 어두운 요소는 휘도를 알파로 만들어야 한다. 휘도 알파는 어두운 연기에 맞지 않는다 | 요약(Additive), 추정(나머지) |
| 알파(Baker) | Divide 노드로 premultiplied black을 제거한다 | 확인(하위) |
| 루프 | 첫·끝 프레임 지정 생성이나 크로스페이드로 이음새를 만든다. AI 영상의 루프 방법을 설명한 근거는 찾지 못했다. 루프가 필요한 것은 브레스다. 슬래시, 스파크, 충격은 1회 재생이다 | 추정 |
| 모션 벡터 | 엔진 머티리얼 함수 `Flipbook_MotionVectors`와 [커뮤니티 튜토리얼](https://forums.unrealengine.com/t/community-tutorial-level-up-your-flipbooks-with-motion-vectors-and-subuv-blending-unreal-5-tutorial/2694470)이 있다. AI 영상은 모션 벡터가 없어 [TFlow](https://forums.unrealengine.com/t/tflow-motion-vector-generator/652676) 같은 도구로 만들어야 한다. EmberGen은 [직접 내보낸다](https://forums.jangafx.com/t/exporting-volumetric-textures/1977). Baker 문서에는 언급이 없다 | 요약, 추정(AI 영상) |

## 애니메이션 방법론

### 사람형이 아닌 골격(드래곤)

드래곤은 본 121개, 4족과 날개다. 조사 시점에는 UE에서 루트 본이 `Root` 위의 `Dragon`이라 루트모션이 추출되지 않았다. 2026-12-05의 루트 본 정리 뒤로 최상위 본은 `Root`이고 루트모션이 추출된다(확인: `owned-fab-assets.md`).

| 방법 | 드래곤에 쓸 수 있는가 | 근거 | 신뢰도 |
|---|---|---|---|
| 영상 → 모션, [video2rig](https://github.com/canitcode/video2rig) | 쓸 수 있을 가능성이 있다(추정). 세부는 [video2rig.md](video2rig.md)에 있다. README는 트롤, 늑대, 와이번, 켄타우로스를 시험했다고 한다. 우리 리그는 미시험. 영상 3에서는 이륙에 합격한 모델이 없다. 이륙·내려찍기는 클립 제작 스펙의 후보다. 손가락은 맞추지 않는다 | AGPL-3.0, 로컬 CLI, NVIDIA RTX 30 이상, 생물마다 판독기 학습 약 40분(RTX 4070). 입력은 4~8초 영상, 이동은 한 클립에 하나. 팔다리가 교차하면 두 시점 | 확인 |
| [MoCapAnything](https://animotionlab.github.io/MoCapAnything/)(V2 가중치 2026-07-13) | 불확실. 임의 골격을 표방한다. 영상 4의 늑대 시험은 제자리 달리기였다. 날개 종의 학습 여부는 모른다 | 공개 [저장소](https://github.com/phongdaot/MocapAnything)는 논문의 원본 코드가 아닌 재구현이다. MIT(RMBG-1.4와 Truebones 데이터 제외). 공식 링크 `animotionlab26/MocapAnything`은 내용을 확인하지 못했다 | 확인(하위) |
| 텍스트 → 모션, [AnyTop](https://github.com/Anytop2025/Anytop) | 연구 수준. 임의 위상과 인비트윈을 지원한다. 학습 데이터에 비행 생물 부분집합이 있고 판타지 드래곤은 명시되지 않았다 | MIT, 사전학습 모델 공개, 데이터 Truebones Zoo는 구매 필요. 클립 최대 9.8초. 2025년 4월 공개 | 확인(하위) |
| 텍스트 → 모션, Tripo·Meshy | 낮다. Tripo의 리타깃은 프리셋 방식이다. `rig_type=others`의 크리처 품질 자료가 없다 | [Tripo changelog](https://developers.tripo3d.ai/en/docs/changelog) | 요약 |
| 에이전트가 키 입력(Blender 코드) | 된다. 품질이 문제다. 영상 5는 코드만의 걷기를 각진 동작으로 평가했다. 영상 1은 참고 영상과 피드백을 더해 전갈 클립을 얻었다 | 영상 1, 5 | 확인(자막) |
| 에이전트가 키 입력(UE Sequencer) | 가능성이 있다. FK Control Rig는 임의 스켈레톤에 레이어로 얹을 수 있고, 툴로 컨트롤 값을 키로 찍고 AnimSequence로 내보낼 수 있다 | `AnimationAssistantToolset` 스킬 문서 | 확인(엔진 소스), 실행 미시험 |
| 인비트윈·포즈 보조, [Cascadeur 2026.3](https://digitalproduction.com/2026/12/01/cascadeur-2026-3-creature-ik-metahuman-mocap/) | 부분적. 다족 IK 패널과 긴 체인(꼬리)이 있다. 날개 지원은 언급이 없다 | 2026.3은 2026-11 말 출시. MCP와 Python API, 클라우드 텍스트→모션(크레딧). [요금 페이지](https://cascadeur.com/plans)는 4족 AutoPosing을 Pro 기능으로 적는다 | 확인(하위) |
| AI 리타게팅 | 비인간형용 AI 리타게터를 찾지 못했다. 찾은 Blender 애드온은 사람형용 규칙 기반이다 | [예](https://github.com/MondRubberduck/Bulletproof-Retarget) | 요약 |
| 절차적 방식 | 가능. `asset-sourcing.md`의 판단이 그대로다 | | 추정 |

#### 영상 생성 모델 선택지(video2rig 입력)

video2rig는 첫 프레임을 지정하는 image-to-video면 된다고 한다. 시험한 것은 Seedance뿐이다([README](https://github.com/canitcode/video2rig), 확인). 영상 3의 순위는 한 생물, 라운드당 한 프롬프트의 결과라 일반화하지 않는다.

| 모델 | 로컬 | 비고 | 신뢰도 |
|---|---|---|---|
| [Wan 2.2 TI2V-5B](https://huggingface.co/Wan-AI/Wan2.2-TI2V-5B) | 24GB 이상(RTX 4090 예시) | Apache 2.0, 생성물 권리 주장 없음. 720p 5초에 9분 미만. video2rig와의 조합은 미시험. 영상 3이 시험한 것은 Higgsfield의 Wan 3.0이고 공개 가중치가 아니다(추정) | 확인(하위) |
| Wan 2.2 I2V-A14B | 단일 GPU 예시가 80GB 이상 | 이 PC(RTX 4090 24GB)에는 부담 | 확인(하위) |
| [LTX-2.3](https://github.com/Lightricks/LTX-2/blob/main/LICENSE-2) | 가능(요약) | 연 매출 1천만 달러 미만 무료. 생성물 권리 주장 없음. 2.5의 라이선스는 읽지 않았다 | 확인(하위) |
| Seedance 2.5 (Dreamina, BytePlus) | 불가 | 아래 라이선스 주의를 본다. API 출시 여부와 가격은 출처끼리 어긋난다 | 요약 |
| Kling | 불가 | 약관 4.4는 소유를 인정하고 4.6은 서면 허가 없는 상업 이용을 금한다. 유료 약관은 읽지 않았다 | 확인(하위) |
| Higgsfield(여러 모델) | 불가 | 소유를 주장하지 않고 상업 이용을 막지 않는다. 생성물을 학습에 쓸 수 있다. 하위 모델의 더 엄한 정책이 우선한다 | 확인(하위) |

### 사람형(플레이어)

| 방법 | 내용 | 신뢰도 |
|---|---|---|
| [Kimodo](https://github.com/nv-tlabs/kimodo) | 텍스트·제약 → 사람 모션. 코드 Apache-2.0. [SOMA-RP-v1.1](https://huggingface.co/nvidia/Kimodo-SOMA-RP-v1.1)은 상업 이용 가능([NVIDIA Open Model License](https://www.nvidia.com/en-us/agreements/enterprise-software/nvidia-open-model-license/), 생성물 권리 주장 없음). 최대 10초, 30fps. 로컬. SMPL-X 판은 비상업. 관절 수는 모델 카드 30, 다른 출처 27·77이다. UE 5.9 프리뷰의 AnimGenOffline, Kimodo 플러그인으로 에디터 안에서 생성된다. 플러그인이 SOMA 스켈레톤과 `SK_DarkKnight` 사이의 IK 리타기터를 스스로 만든다. 구운 AnimSequence에는 플러그인 참조가 남지 않는다(아래 "Kimodo 시험") | 확인(하위), 요약(SMPL-X), 직접 실행(UE 5.9) |
| [HY-Motion 1.0](https://huggingface.co/tencent/HY-Motion-1.0/blob/main/LICENSE.txt) | 2025-12-30 판. **라이선스 지역이 EU, 영국, 한국을 제외한다.** 제외 지역의 사용은 허가되지 않는다 | 확인(하위) |
| [MetaHuman 5.8 단일 카메라 바디 캡처](https://dev.epicgames.com/documentation/metahuman/metahuman-5-8-release-notes-in-unreal-engine) | 실험 기능, Windows 전용. 5.9에서의 상태는 확인하지 않았다 | 확인(하위) |
| Cascadeur Text to Motion | 클라우드, 크레딧. 키 2개 사이를 잇는 인비트윈도 한다 | 확인(하위) |
| 영상 → 사람 모션(video2rig) | README는 사람이 통나무를 드는 예를 시험했다. 깊이 오차가 있다. 영상 5도 단일 시점 사람 동작의 실패를 보였다 | 확인 |
| Uthana, Move.ai, DeepMotion | 최신 가격과 조건을 조사하지 못했다. `asset-sourcing.md`의 항목이 그대로다 | |

## ElevenLabs 생성 모델(2026-12-08)

ElevenLabs는 효과음 외에 여러 회사의 이미지·영상 모델을 묶어 제공한다. Higgsfield와 같은 집합형 서비스다.

| 종류 | 모델 | Free 플랜 | 신뢰도 |
|---|---|---|---|
| 이미지 | GPT Image 2·2.5·2.6, Nano Banana·Pro·2·2.1, Seedream 4~5.5, FLUX 1 Kontext·2 Pro·3, Krea, Recraft, Ideogram, Kling O1 Image, Wan 2.5, Runway Gen-4 Image | 쓸 수 있다 | 확인(`available_models`) |
| 이미지 후처리 | 배경 제거(BiRefNet v2), 지우개(Bria), Topaz 업스케일 | 쓸 수 있다 | 확인 |
| 투명 배경 | 이미지 노드에 `background: transparent` 매개변수가 있다. 모델마다 지원 여부는 확인하지 못했다. 커넥터 설명은 Seedream 5.5가 투명 배경을 지원한다고 적는다 | | 확인(매개변수), 요약(모델별) |
| 영상 | Seedance 2.5(edit, extend, flash 포함)·2·1 Pro, Kling 4·3 Pro·O3 Pro·2.6, Kling Motion Control, MiniMax H3·H3 Max, Veo 3.1, Wan 2.5·2.6, Runway Gen-4.5·Aleph 2, LTX v2, Gemini Omni 1.1·1.2, FLUX 3 Video | **잠겼다.** 영상 모델은 스키마 조회도 "video generation needs a paid plan" 오류를 돌려준다 | 확인(`creative_get_model_schema` 목록과 오류) |
| 영상 입력 | 영상 노드에 `start_frame`, `end_frame`, `reference_images`, `reference_video` 입력 포트가 있다. 모델마다 받는 포트는 확인하지 못했다 | | 확인(노드 설명) |
| 후처리 | Sandbox 노드에 ffmpeg, vips, Python, Pillow, numpy가 있다 | 쓸 수 있다 | 확인(노드 설명) |

- 영상 모델 목록은 [anim-procedure-review.md](anim-procedure-review.md)의 후보(Seedance 2.5, Kling 4, MiniMax H3)를 모두 포함한다.
- 이미지 생성은 커넥터로 부른다.

### 확인하지 못한 것

- Kling 4가 이 커넥터에서 중간 키프레임 여러 장을 받는지. Higgsfield 웹은 10장을 받는다.
- 영상 5초 한 개의 크레딧. Starter(월 30,000크레딧)로 만들 수 있는 개수.
- 이미지·영상 생성물의 상업 이용 조건과 입력의 학습 사용 여부. 효과음 약관만 읽었다([elevenlabs-sfx-workflow.md](elevenlabs-sfx-workflow.md)).
- Free 플랜 이미지의 상업 이용 여부. 효과음은 Free가 개인 용도뿐이다.

## 영상→크리처 모션 도구의 성숙도(2026-12-08)

video2rig 계열은 공개된 지 두 달이 안 됐다. 쓰는 사람의 독립 보고를 찾지 못했다.

| 항목 | [video2rig](https://github.com/canitcode/video2rig) | [anymove](https://github.com/Patch-gg/anymove) |
|---|---|---|
| 관계 | 원본. 유튜브 채널 Can It Code가 만들었다 | video2rig의 방법을 Patch(게임 플랫폼 회사)가 다시 만든 판. README가 방법의 출처를 Can It Code로 적는다 |
| 라이선스 | AGPL-3.0 | Apache-2.0 |
| 공개 | 2026-10-23 | 2026-10-27 |
| 별, 포크 | 340, 66 | 714, 74 |
| 커밋 | 3개. 기여자 1명. 마지막 푸시 2026-11-03 | 12개. 기여자 3명. 마지막 푸시 2026-11-13 |
| 이슈와 PR | 열린 것 10개. 2026-11-12 이후 외부 PR 7개에 작성자 응답이 없다 | 열린 것 4개. 2026-12-01 보안 검토 이슈에 응답이 없다 |
| 영상 모델 | Seedance(fal 등 외부 API) | MiniMax H3 Max(fal). 5초에 0.26달러 |
| 리그 | 자기 리그를 쓴다고 적는다 | 생성한 메시에 자체 골격(드래곤 42본)을 자동으로 만든다. 기존 리그를 쓰는 절차는 README에 없다 |

모두 확인(`gh api`, README). 2026-12-08 기준이다.

### anymove README가 밝힌 한계

수치는 제작사가 자기 도구를 보고한 것이다(확인(README)).

- 쓸 만한 동작 하나에 클립 약 7개가 들었다. 잡은 클립의 58%가 검사를 통과했다.
- 동작 하나에 약 3달러, 새 크리처(동작 5개)에 약 17달러와 몇 시간이 든다.
- 잘하는 것은 큰 단일 동작이다. 포효, 내려찍기, 일어서기, 가슴 치기, 발 구르기, 이륙이 해당한다.
- 꼬리 휘두르기는 실패했다. 두 시점이 꼬리 끝 위치를 다르게 본다. T-rex의 것은 여섯 번 뒤 뺐다.
- 박쥐형 날개는 맞았다. 새 날개는 15~30px 어긋났다.
- 발이 걸음마다 1~2cm 미끄러진다. 발을 고정하는 처리가 없다.
- 빠른 달리기는 빠른 걷기처럼 보인다.
- 만든 애니메이션은 그 크리처에만 맞는다. 새 모델에는 판독기를 새로 학습한다.
- NVIDIA GPU가 있어야 한다. 판독기 학습에 12GB, 안전하게는 24GB다.

### 이 프로젝트에 대한 판단(추정)

- 드래곤의 이착륙, 포효, 내려찍기에는 도움이 될 가능성이 있다. 꼬리 휘두르기에는 근거가 없다. [dragon-clip-authoring-trial.md](dragon-clip-authoring-trial.md)의 시험 클립이 꼬리 휘두르기였다.
- 우리 드래곤은 121본 Fab 리그다. 두 도구 모두 우리 리그로 시험한 기록이 없다.
- 클립 7개 중 하나꼴로 쓸 만하다면 결과물보다 반복 비용이 크다. 첫 시험은 동작 하나로 잰다.
- anymove가 Apache-2.0이라 video2rig보다 라이선스 부담이 작다. 다만 기존 리그 절차가 없어 손이 더 갈 수 있다.

## Kimodo 시험(2026-12-08)

빈 Flask 동작의 후보를 만들려고 시험했다. 프롬프트는 "마신 뒤 병이 빈 것을 알아채고 병을 뒤집어 한 번 턴다"다. 후보 25개를 만들었고 사용자가 모두 버렸다. 동작은 나중에 다시 만든다([worklist.md](../worklist.md)).

| 항목 | 값 | 신뢰도 |
|---|---|---|
| 생성 경로 | 파이썬으로 레벨 시퀀스를 열고 Animation Mixer 트랙에 생성 섹션을 더하면 자동으로 생성된다. 생성 함수는 스크립트에 드러나 있지 않다 | 직접 실행 |
| 시간 | 콜드 로드 약 1분 45초, 새 프롬프트 약 15초, 같은 프롬프트 2~3초 | 직접 실행 |
| 자원 | VRAM 6.2~8.4GB, 인코더 캐시 4.65GB(`Intermediate/AnimGenOffline`) | 직접 실행 |
| 구간별 프롬프트 | 섹션의 `AnimDescriptionChannel`에 시각별 키를 넣으면 된다. "내림"처럼 끝 동작을 따로 준 경우만 팔이 내려왔다 | 직접 실행(후보 2개) |
| 손·전신 포즈 제약 | 채널이 스크립트에 드러나지 않는다. UI에서 컨트롤 릭으로 잡는 구조로 보인다 | 추정(시도하지 못함) |
| 발 미끄러짐 | XY 이동 폭 0.1~0.5cm | 직접 실행(25개) |
| 손가락 | 움직이지 않는다(검지 회전 변화 0도) | 직접 실행(25개) |
| 시작과 끝 | 손을 든 채 시작한다. 마지막 한 프레임이 바인드 포즈로 튄다 | 직접 실행(25개) |
| 세밀한 동작 | "입 위에서 병을 뒤집어 한 번 턴다"는 13개 중 하나도 나오지 않았다 | 직접 실행(수치와 정지 프레임) |

### 시험의 한계

- 품질 단계는 기본값(Medium)만 썼다. 스크립트로 읽거나 바꾸지 못했다.
- 캐릭터에 병이 없어 "뒤집기"는 판정하지 못했다.
- 에디터 창이 최소화되면 생성이 로그 없이 멈춘다.
- 녹화 도구가 디스크 한도를 지키려고 `Saved/Recordings`의 오래된 녹화를 지운다.

## 도구 비교

| 도구(버전, 날짜) | 용도 | 비용 | 라이선스와 권리 | 로컬 | 자동화 |
|---|---|---|---|---|---|
| UE 5.9 프리뷰 Epic 툴셋(실험. MCP는 5.8에서 2026-06 도입, 요약) | Niagara, 머티리얼, 시퀀서 | 무료 | 엔진 EULA | 예 | MCP |
| video2rig(2026-10 공개, 11-03 갱신) | 크리처 모션 복원 | 무료 | AGPL-3.0. README는 만든 애니메이션이 사용자 것이라 한다 | 예(영상 생성 제외) | CLI |
| anymove(2026-10-27 공개, 11-13 갱신) | 크리처 모션 복원. video2rig 방법의 재구현 | 무료. 동작 하나에 약 3달러(영상 생성 포함, 제작사 주장) | Apache-2.0 | 예(영상 생성 제외) | CLI, 에이전트 스킬 |
| UniRig(06-04 갱신, 2026) | 자동 리깅 | 무료 | MIT | 예 | CLI. 드래곤에는 기존 리그가 있어 불필요(추정) |
| AnyTop(2025-04 모델 공개) | 임의 골격 모션 | 데이터 구매 | MIT, 데이터 별도 | 예 | CLI |
| Kimodo SOMA-RP v1.1(모델 카드 표기 "04/10/2026") | 사람 모션 | 무료 | NVIDIA Open Model License | 예 | CLI |
| Cascadeur 2026.3(2026-11) | 포즈·인비트윈 | 월 Indie 19달러, Pro 49달러(FAQ). 같은 페이지의 원화는 15,214원, 39,235원이라 어긋난다. 무료는 비상업, `.casc`만. 원화와 달러의 차이는 환율과 할인(11-26~12-07, 연간 첫해 40%) 중 무엇인지 확인하지 못했다 | 매출 10만 달러 미만 Indie | 예(AI Cloud 제외) | MCP, Python |
| Wan 2.2(2025-07) | 로컬 영상 | 무료 | Apache 2.0 | 예 | CLI |
| LTX-2.3(출시일 찾지 못함. LTX-2 라이선스 날짜 2026-01-05) | 로컬 영상 | 조건부 무료 | LTX-2 Community | 예 | CLI(추정) |
| Seedance 2.5(2026, 날짜 상충) | 영상 | 크레딧. 영상 2는 클립당 0.5~1달러 | 아래 | 아니오 | BytePlus API(video2rig 문서) |
| GPT image(2.5: 2026-09-08, 2.6: 2026-11-04, 요약) | 텍스처, 시트 | 구독 또는 API | 약관을 확인하지 않았다 | 아니오 | API, Codex |
| EmberGen(2.0 Alpha 2026-11-25) | 시뮬레이션 플립북 | Indie 영구 300달러, 연 유지 180달러(선택), 매출 100만 달러 미만 | 상용 라이선스 | 예 | 스크립팅 API는 예정 |
| Tripo(P2. 출시일 찾지 못함) | 3D, 리깅 | 크레딧 | 확인하지 않았다 | 아니오 | MCP, API |

### 라이선스 주의

- [Dreamina 약관](https://dreamina.capcut.com/clause/dreamina-terms-of-service)(2026-01-22)은 생성물이 사용자 것이라 한다. 같은 약관이 서비스를 "대체로 사적·비상업용"으로 두고 상업 목적 접근을 금한다. 유료 등급이 상업 이용을 포함한다는 말은 2차 출처뿐이다. 두 조항의 관계는 확인하지 못했다(확인(하위)).
- BytePlus 약관에서는 생성물 소유 조항을 찾지 못했다(확인(하위)).
- AGPL-3.0 도구의 코드를 저장소에 복사하지 않는다(추정).
- 게임을 Steam에 올리면 출시물에 든 생성 AI 콘텐츠를 신고해야 한다([2차 출처](https://vgkami.com/steam-ai-disclosure-rules-in-a-practical-guide-for-game-developers/), 요약).

## 이 프로젝트의 후보

"바로 시험 가능"은 추가 결제와 계정 없이 시작할 수 있다는 뜻이다. 품질을 보장하지 않는다. 결정은 이 문서에 쓰지 않는다.

### 드래곤 공격 클립 추가 제작

| 후보 | 분류 | 이유 |
|---|---|---|
| UE Sequencer FK Control Rig + Epic 툴셋 | 바로 시험 가능 | 클립 제작 시험 스펙의 경로 (b)다 |
| Blender 코드 키프레임 | 바로 시험 가능 | 경로 (a)다. 드래곤 에셋의 클립을 참고 자세로 쓰면 낫다(추정) |
| video2rig + 로컬 Wan 2.2 | 사용자 결정 필요 | 무료지만 모델 다운로드가 필요하다. 조합은 미시험 |
| video2rig + Seedance, Kling, Higgsfield | 사용자 결정 필요 | 유료, 계정, 상업 이용 조건 |
| video2rig나 anymove + ElevenLabs 영상 모델 | 사용자 결정 필요 | ElevenLabs 영상은 유료 플랜이 필요하다. 꼬리 휘두르기는 anymove가 실패를 보고했다 |
| Cascadeur Pro | 사용자 결정 필요 | 유료. 날개 지원 불명 |
| AnyTop, MoCapAnything 재구현 | 사용자 결정 필요 | Truebones 데이터 구매나 가중치 다운로드가 필요하고 결과가 불확실하다 |
| 클라우드 텍스트→4족 프리셋(Meshy, Tripo) | 부적합 | 우리 리그의 새 공격을 만들지 못한다(추정) |

2026-12-09에 사용자가 이 표의 후보를 줄였다. 결정은 [worklist.md](../worklist.md)의 "버린 것"과 [ai-dragon-animation-workflow.md](ai-dragon-animation-workflow.md)의 "사용자 결정"에 있다.

스펙에 반영을 검토할 사실은 두 가지다.

- 경로 (a), (b) 외에 "참고 영상 기반" 변형(영상 1)이 있다.
- ADR 0004와 0007의 "4족 생성 도구가 사실상 없다"는 전제는 video2rig 계열로 달라졌을 수 있다. 우리 드래곤으로 확인하기 전에는 바뀌었다고 보지 않는다.

### 플레이어 근접 타격 VFX(슬래시 궤적, 히트 스파크)

| 후보 | 분류 | 이유 |
|---|---|---|
| 보유 Fab VFX를 변형 | 바로 시험 가능 | Dark Souls FX에 타격과 트레일이 있다. 검 트레일은 하나뿐이다 |
| 에이전트가 Niagara 리본 궤적과 스파크를 조립(Epic 툴셋) | 바로 시험 가능 | 궤적은 무기 소켓의 리본, 스파크는 코드 파티클로 만든다. 영상 생성이 필요 없다(추정) |
| 에이전트가 TextureGraph나 머티리얼로 슬래시 마스크 제작 | 바로 시험 가능 | |
| GPT 이미지로 슬래시·스파크 텍스처 | 사용자 결정 필요 | 구독이나 API를 쓴다 |
| 영상 생성 플립북 슬래시 | 부적합 | 궤적은 실제 스윕을 따라야 해서 고정 영상이 맞지 않는다(추정) |
| 서드파티 UE MCP 플러그인 | 부적합 | 내장 툴셋이 있고, 규칙상 먼저 논의해야 한다 |

VFX는 AGENTS 규칙대로 GameplayCue로 낸다.

### 드래곤 브레스와 지면 충격

| 후보 | 분류 | 이유 |
|---|---|---|
| 보유 VFX 에셋을 변형 | 바로 시험 가능 | Dragon & Flame FX(화염 11종, 화염방사 4종), Dark Souls FX(폭발). Niagara Examples Pack의 임팩트는 5.7 전용이라 옮겨 와야 할 수 있다 |
| `NiagaraFluids` + Baker로 화염·먼지 플립북 | 바로 시험 가능 | 무료. 모션 벡터는 별도 |
| 에이전트 Niagara 조립(이미터 계층, 타이밍) | 바로 시험 가능 | 영상 2의 분해 방식을 따른다 |
| 로컬 Wan 2.2·LTX 화염 플립북 | 사용자 결정 필요 | 모델 다운로드가 필요하다 |
| Seedance 플립북, GPT 시트 | 사용자 결정 필요 | 유료, 계정 |
| EmberGen | 사용자 결정 필요 | 유료 |
| 영상 하나를 통째로 붙인 브레스 | 부적합 | 3D 방향성이 없다(영상 2) |

### 확인한 환경

- GPU는 RTX 4090 24GB다(확인: `nvidia-smi`).
- 프로젝트 로그 `Saved/Logs/BossFight.log`에서 `AllToolsets`, `NiagaraToolsets`, `TextureGraphToolset`, `AnimationAssistantToolset`이 마운트됐다(확인). `.uproject`에는 항목이 없지만 `AllToolsets`가 기본 활성이다. 라이브 에디터의 툴 목록과 호출은 확인하지 않았다.
- `NiagaraFluids` 플러그인의 활성 여부는 확인하지 않았다.

## 한계와 확인하지 못한 것

- 어떤 생성 도구도 실행하지 않았다. 품질 평가는 제작자나 공급사의 주장이다.
- 유튜브 5개 중 3개 이상은 홍보나 후원, 유료 배포와 연결돼 있다. 4개는 같은 채널이라 독립 근거가 아니다.
- AI VFX나 AI 모션 캡처를 쓴 출시 게임의 사례를 찾지 못했다.
- 비인간형 AI 리타게터를 찾지 못했다.
- AI 영상 플립북의 루프, 알파, 모션 벡터 처리의 검증된 절차를 찾지 못했다.
- BytePlus AI 서비스 약관 본문, OpenAI 이미지 약관, Tripo 약관을 읽지 못했다.
- Uthana, Move.ai, DeepMotion의 최신 가격을 조사하지 못했다.
- Epic 공식 [MCP 문서](https://dev.epicgames.com/documentation/unreal-engine/unreal-mcp-in-unreal-editor)는 실험 기능이라 API가 바뀔 수 있다고 적는다(확인(하위)).
