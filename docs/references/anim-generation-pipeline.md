# AI 영상 기반 애니메이션 제작 절차 레퍼런스

| 항목 | 값 |
|---|---|
| 조사일 | 2026-12-05 |
| 방법 | 웹 검색과 페이지 읽기. 하위 에이전트 5개가 넓게 찾고, 추천을 좌우하는 페이지는 조사자가 다시 읽었다. 도구를 설치하거나 실행하지 않았다. |
| 관련 문서 | [ai-vfx-animation-workflows.md](ai-vfx-animation-workflows.md), [asset-sourcing.md](asset-sourcing.md), [owned-fab-assets.md](owned-fab-assets.md). 이 문서는 거기에 없는 것을 적는다. |

## 신뢰도 표시

| 표시 | 뜻 |
|---|---|
| 확인 | 조사자가 페이지를 직접 읽었다. |
| 확인(하위) | 하위 에이전트가 페이지를 읽었다. |
| 요약 | 검색 요약만 봤다. 가격은 출처끼리 어긋나는 것이 많다. |
| 이전 문서 | `ai-vfx-animation-workflows.md`나 `asset-sourcing.md`에서 옮겼다. 신뢰도는 그 문서를 본다. |
| 추정 | 출처가 없는 조사자의 판단이다. |

## 핵심 결론

1. 드래곤용 추천은 video2rig 절차다. 우리 렌더로 판독기를 학습해 우리 리그에 직접 맞춘다.
2. 플레이어용 추천은 "우리 에셋을 넣지 않은 AI 영상 → MetaHuman 단일 카메라 바디 캡처 → 리타깃" 절차다. 5.9에서의 동작은 확인하지 못했다.
3. AI 영상을 써서 크리처 애니메이션을 만든 독립 사례는 찾지 못했다(확인(하위)).

## 단계별 도구

### 1단계. 이미지(콘셉트, 키 포즈)

| 도구 | 비용 | 로컬 | 라이선스 | 신뢰도 |
|---|---|---|---|---|
| [FLUX.2 [klein] 4B](https://bfl.ai/legal/non-commercial-license-terms) | 무료 | 예 | Apache 2.0. 9B와 dev는 비상업(링크는 비상업 조항) | 요약 |
| [Qwen-Image-Edit](https://huggingface.co/InstantX/Qwen-Image-ControlNet-Union)(링크는 포즈 ControlNet) | 무료 | 예 | Apache 2.0(Edit 판의 카드는 미확인) | 요약 |
| [FLUX.1 Kontext [dev]](https://bfl.ai/legal/non-commercial-license-terms) | 무료 | 예 | 비상업 | 요약 |
| [GPT image](https://developers.openai.com/api/docs/pricing) | 이미지 입력 100만 토큰당 8달러, 출력 30달러 | 아니오 | 약관 미확인 | 확인(하위) |
| Gemini 이미지, Midjourney | 조사하지 못함 | | | |

- 포즈 시트와 턴어라운드의 일관성 품질은 비교하지 못했다.
- video2rig를 쓰면 첫 프레임은 우리 모델의 렌더여야 한다([HOW-IT-WORKS](https://github.com/canitcode/video2rig/blob/main/docs/HOW-IT-WORKS.md), 확인). 이때 AI 이미지는 첫 프레임이 아니라 포즈 구상에만 쓴다(추정).

### 2단계. 영상(동작 확인)

| 도구 | 시작·끝 프레임 | 비용 | 로컬 | 주의 | 신뢰도 |
|---|---|---|---|---|---|
| [Wan 2.2 TI2V-5B](https://huggingface.co/Wan-AI/Wan2.2-TI2V-5B) | 모델 카드는 텍스트·이미지→영상만 적는다. 끝 프레임 지정은 확인하지 못했다 | 무료 | 예, RTX 4090 | Apache 2.0, 720p 24fps | 확인 |
| [LTX-2](https://github.com/Lightricks/LTX-2/blob/main/packages/ltx-pipelines/README.md) | 키프레임 보간 파이프라인이 있다 | 무료(매출 조건) | 예. 24GB에서 도는지는 확인하지 못했다 | [라이선스](https://github.com/Lightricks/LTX-2/blob/main/LICENSE-2)는 이전 문서 | 확인(파이프라인) |
| Seedance, Kling, Veo, Runway, MiniMax | 일부가 지원한다 | 버전과 가격을 공식 페이지에서 확인하지 못했다. 이전 영상은 Seedance 클립당 0.5~1달러라 했다 | 아니오 | 약관은 이전 문서를 본다 | 이전 문서 |
| [HunyuanVideo 1.5](https://huggingface.co/tencent/HunyuanVideo-1.5/blob/main/LICENSE) | | | | **라이선스가 한국에 적용되지 않는다. 쓰지 않는다** | 확인 |
| [Sora](https://help.openai.com/en/articles/20001152-sora-shutdown-faq) | | | | API가 2026-09-24에 종료됐다 | 확인(하위) |

- Wan의 14B 이미지→영상은 이전 문서가 80GB 이상 예시를 적는다. 끝 프레임이 필요하면 LTX를 먼저 시험한다(추정).
- 카메라 고정, 최대 길이, 해상도, fps는 모델별로 확인하지 못했다. 카메라 고정은 프롬프트로 요청하고 결과를 눈으로 거른다(추정).
- video2rig의 입력은 4~8초, 두 시점이면 720p, 한 시점이면 480p다([README](https://github.com/canitcode/video2rig), 확인).
- 로컬 영상 모델과 video2rig의 조합은 시험 기록이 없다. 제작자는 Seedance만 시험했다(확인).

### 3단계. 영상 → 모션 (비인간형)

| 도구 | 우리 리그에 맞추는가 | 날개·꼬리 | 라이선스, 사양 | 신뢰도 |
|---|---|---|---|---|
| [video2rig](https://github.com/canitcode/video2rig) | 예. 자기 아마추어를 쓴다. 와이번과 커스텀 리그를 시험했다 | 관절로 읽는다. 날개 전용 설명은 없다 | AGPL-3.0. 만든 애니메이션은 사용자 것. RTX 30 이상. 학습 약 40분(RTX 4070), 5초 클립 판독 약 1분 | 확인 |
| [MoCapAnything V2](https://github.com/phongdaot/MocapAnything) | 예. [자기 FBX와 동작 1개 이상](https://github.com/phongdaot/MocapAnything/blob/main/examples/custom_rig/README.md)을 넣고 BVH를 얻는다. 리그별 학습이 없다. 영상의 동물이 리그와 달라도 된다(예: 독수리 → 앵무새) | 비행 생물 예시는 있다. 18본 날개는 미확인 | MIT. 논문 원본이 아닌 재구현. VRAM 미확인 | 확인 |
| [Puppeteer](https://github.com/Seed3D/Puppeteer) | 아니오. 자체 생성한 리그를 움직인다 | 언급 없음 | Apache-2.0 | 확인 |
| [Motion2Motion](https://lhchen.top/Motion2Motion) | 영상 입력이 아니다. 리그 간 모션 전이 | 본 대응을 지정 | 라이선스 미확인 | 요약 |
| DeepLabCut SuperAnimal | 2D 키포인트만. 3D 변환이 따로 필요 | 날개 대응 없음(추정) | 모델 라이선스 미확인 | 요약 |
| 상용 영상 모션 캡처 | 4족과 날개 지원을 찾지 못했다 | | | 요약 |

다음 방법은 영상에서 사용자 리그의 골격 모션을 내지 않는다(확인(하위)).

| 방법 | 내는 것 |
|---|---|
| [AnimateAnyMesh](https://animateanymesh.github.io/AnimateAnyMesh/), [Animate3D](https://animate3d.github.io/), [V2M4](https://github.com/WindVChen/V2M4), [ActionMesh](https://huggingface.co/facebook/ActionMesh/blob/main/README.md), [Motion 3-to-4](https://github.com/Inception3D/Motion324), [SWiT-4D](https://animotionlab.github.io/SWIT4D/) | 변형 메시 |
| [RigAnything](https://arxiv.org/abs/2502.09615) | 정지 메시의 자체 리그 |
| [AniMer](https://arxiv.org/abs/2412.00837), [GenZoo](https://genzoo.is.tue.mpg.de/) | SMAL 템플릿의 자세 |
| [AnyTop](https://github.com/anytop2025/anytop) | 사용자 골격의 모션. 영상 입력이 없다 |

MoCapAnything의 주의는 두 가지다.

- 영상 4의 시험에서는 이 용도에 실패했다(이전 문서). 그 제작자는 경쟁 도구 video2rig의 제작자다.
- 이전 문서가 확인하지 못한 `animotionlab26/MocapAnything` 링크는 `phongdaot/MocapAnything`으로 이동한다(확인).

video2rig의 한계는 다음과 같다([HOW-IT-WORKS](https://github.com/canitcode/video2rig/blob/main/docs/HOW-IT-WORKS.md), 확인).

- 영상의 실수를 그대로 재현한다. 발 미끄러짐과 부유가 남는다.
- 발 고정, 필터, 이동 거리를 더하지 않는다. 제자리 걸음 영상은 제자리로 남는다.
- 두 시점 모두에서 가려진 사지는 추측한다.
- 손가락은 맞추지 않는다.
- 모델, 리그, 시작 프레임이 바뀌면 판독기를 다시 학습한다.

### 3단계. 영상 → 모션 (인간형)

| 도구 | 비용 | 출력 | 라이선스, 사양 | 신뢰도 |
|---|---|---|---|---|
| [MetaHuman 단일 카메라 바디 캡처](https://dev.epicgames.com/documentation/metahuman/metahuman-animation-from-mono-video-capture-in-unreal-engine) | 무료(요약) | 언리얼 애님 시퀀스 | 실험 기능, 5.8 이상, Windows. Fab 플러그인. 5.9 지원과 라이선스 전문은 미확인 | 확인 |
| [Rokoko Vision](https://www.rokoko.com/pricing) | 무료 월 30초. Basic 월 10달러(연 결제) 600초 | 무료 FBX. Basic부터 BVH와 커스텀 캐릭터 | 상업 이용 조항 미확인 | 확인 |
| [GEM-X](https://github.com/NVlabs/GEM-X) | 무료, 로컬 | SOMA 몸 모델. FBX 출력은 확인하지 못함 | 코드 Apache 2.0(일부 OpenMDW-1.1). 가중치 약관은 따로 | 확인 |
| [SAM 3D Body](https://github.com/facebookresearch/sam-3d-body) | 무료, 로컬 | 프레임별 MHR 메시 | SAM License | 확인(하위) |
| [GVHMR](https://github.com/zju3dv/GVHMR), WHAM, TRAM, PromptHMR | 무료, 로컬 | SMPL 계열 | [SMPL 상업 이용은 유료 계약](https://smpl.is.tue.mpg.de/license.html). 상업 게임에는 권하지 않는다 | 요약, 추정 |
| [DeepMotion](https://www.deepmotion.com/faq), [Move.ai](https://docs.move.ai/knowledge/move-ai-pricing-plans-credits), [Uthana](https://uthana.com/pricing), [QuickMagic](https://www.itechguides.com/products/quickmagic/pricing), [Flow Studio](https://www.autodesk.com/kr/products/flow-studio/compare) | 가격 출처가 어긋난다 | FBX(서비스별 차이) | 무료 등급의 상업 이용 미확인 | 요약 |

- MetaHuman 플러그인은 포럼에 설치 실패와 5.8.2의 GPU 크래시 보고가 있다([포럼](https://forums.unrealengine.com/t/epic-games-metahuman-animator-markerless-motion-capture-plugin/2729293), 요약).
- MetaHuman은 [폴더의 영상 파일을 가져온다](https://dev.epicgames.com/documentation/metahuman/metahuman-animator-01-import-your-footage-in-unreal-engine)(확인). 캘리브레이션 절차는 없다.
- [내보낼 때](https://dev.epicgames.com/documentation/metahuman/metahuman-animator-02-process-and-export-your-animation-in-unreal-engine) "Performer Skeleton"을 고르면 MetaHuman이 아닌 캐릭터로 리타깃할 스켈레탈 메시가 생긴다(확인).
- 전신 촬영의 화각, fps, 구도 조건은 찾지 못했다. 가이드라인 페이지는 얼굴만 다룬다(확인).
- 생성 영상은 실사가 아니다. 어느 도구도 생성 영상에서의 정확도를 확인하지 않았다.
- Kimodo(텍스트·제약 → 모션)는 이전 문서를 본다. HY-Motion은 한국에서 쓸 수 없다.

### 4단계. 프로젝트 리그에 올리고 정리

| 작업 | 드래곤 | 플레이어 |
|---|---|---|
| 리타깃 | video2rig는 드래곤 에셋의 리그에 직접 맞춘다. 드래곤 에셋의 `.blend`에서 IK와 컨스트레인트를 어떻게 처리하는지는 시험해야 한다 | UE IK Retargeter. `IKRetargetBatchOperation`으로 일괄 처리(요약). Dark Knight에는 호환 스켈레톤 방식 |
| 발 고정 | 드래곤 에셋의 다리 IK를 켜고 접지 구간을 스크립트로 고정한다(추정). 이전 시험의 IK 경로는 미끄러짐 0.02cm였다 | 리타기터의 Speed Planting(요약). Soulslike Action RPG 클립과 같은 발 높이 보정 |
| 루트모션 | 접지한 발에서 이동을 구해 `Root` 키를 만든다(추정) | 캡처의 월드 이동이나 골반 이동을 `root`로 옮긴다(추정) |
| 지면 관통 | 자동 도구를 찾지 못했다. 정점 높이를 재고 손으로 고친다. 이전 시험에서 지느러미와 날개가 문제였다 | 눈으로 보고 손으로 고친다 |
| 클립 이어짐 | 첫·끝 프레임을 `BattleReady` 같은 기준 자세에 맞춘다. 이전 시험의 기준은 최대 본 차 10cm 이하였다. 영상에 끝 프레임을 지정하면 우리 렌더가 영상 모델에 한 장 더 들어간다. 지정하지 않으면 끝 구간을 손으로 블렌드한다(추정) | 대기·이동 클립의 자세에 맞추고 몽타주 블렌드로 잇는다(추정) |
| 날개·꼬리 | 영상에서 안 읽히면 지연 추종 스크립트나 드래곤 에셋 클립의 레이어를 얹는다(추정) | 해당 없음 |
| 언리얼 반입 | 기존 `reexport` 설정으로 FBX를 내보낸다 | 애님 시퀀스 |

- Blender 5.x를 지원하는 무료 [Retarget](https://extensions.blender.org/add-ons/retarget/) 애드온이 있다(요약). 발 고정 애드온의 5.3 지원은 확인하지 못했다.
- UE 5.9의 IK Retargeter는 접촉 근접 IK와 비틀림 분배를 더했다([릴리스 노트](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-9-release-notes), 요약).
- video2rig는 동작 데이터 없이 우리 리그의 무작위 포즈로 학습한다(확인). 그래서 날개와 꼬리의 대응 데이터 부족이 덜할 것이다(추정). 좌우 날개가 겹치는 프레임의 품질은 미확인이다.

## 실제 사례

| 사례 | 내용 | 결과와 손질 | 신뢰도 |
|---|---|---|---|
| Can It Code? 채널 | 크리처. 이전 문서의 유튜브 5개 | 독립 근거가 아니다 | 이전 문서 |
| [UE 포럼, Gemini → Leonardo](https://forums.unrealengine.com/t/experimenting-with-ai-assisted-3d-animation-gemini-to-leonardo-ai-workflow/2757114) | 대상 미상 | 결과 보고 없음. 답글은 프레임 사이 비율 변화를 지적하고 AI 영상을 시각 참고로만 쓰라고 권했다 | 확인(하위) |
| [Reallusion 소개 글](https://discussions.reallusion.com/t/showcase-spotlight-ai-video-mocap-for-indie-game-developers-jose-antonio-tijerins-workflow/16887) | 사람. 휴대폰 영상의 AI 모션 캡처(생성 영상이 아님) | 본 떨림, 발 미끄러짐, 다리 누락을 손질했다. 공급사 글 | 확인(하위) |
| [80.lv](https://80.lv/articles/creating-gameplay-animations-without-an-expensive-mocap-suit/) | 소울라이크 기사 공격. 실사 영상 참고 수작업(AI 아님) | 손질 시간 없음 | 확인(하위) |

생성 영상 → 3D 애니메이션으로 출시한 게임은 찾지 못했다.

## 자동화 정도

| 단계 | 자동화 | 사람이 반드시 하는 일 |
|---|---|---|
| 이미지 | 로컬은 [ComfyUI API](https://docs.comfy.org/development/comfyui-server/api-examples)(요약) | 설치·다운로드 승인, 콘셉트 선택 |
| 영상 | ComfyUI API 또는 유료 API. 설치된 Blender MCP의 `generate_video`는 비용이 든다 | 계정과 결제, 동작의 좋고 나쁨 판정 |
| video2rig | CLI 전부. `check`가 두 시점 불일치를 잡는다 | 라이선스 판단, 결과 판정 |
| MetaHuman 캡처 | 에디터 작업. Python이나 MCP 가능 여부 미확인 | Fab에서 플러그인 설치 |
| Rokoko | 웹 UI. 공개 API는 확인하지 못함 | 계정, 업로드 |
| 리타깃과 정리 | UE Python, Blender Python | 관통과 타이밍 판정 |
| 키프레임(참고 영상) | Blender Python | 품질 판정과 마무리 |
| 손맛 | 불가 | 사용자 플레이 판정 |

[Cascadeur 2026.3](https://digitalproduction.com/2026/12/01/cascadeur-2026-3-creature-ik-metahuman-mocap/)의 MCP와 Python은 이전 문서를 본다.

## 후보 절차 비교

### 드래곤

| 항목 | D1. video2rig | D2. 참고 영상 키프레임 | D3. MoCapAnything V2 |
|---|---|---|---|
| 이미지 | 우리 렌더(첫 프레임). AI 이미지는 포즈 구상 | AI 콘셉트. 우리 렌더를 넣지 않는다 | 영상 생성에 따른다 |
| 영상 | Seedance 또는 로컬 Wan·LTX, 두 시점 | 로컬 Wan·LTX, 측면과 정면을 따로 | 단일 시점 |
| 모션 | 판독기 학습 → 리그 피팅 | 에이전트나 사람이 드래곤 에셋의 IK 리그에 키를 찍는다 | 사전학습 모델 |
| 예상 비용 | 0원(로컬). Seedance는 클립당 약 0.5~1달러에 재시도 | 0원 | 0원 |
| 사람 손질 | 중. 발, 이동, 관통, 날개 | 상. 타이밍과 무게감 | 불명. 상으로 본다(추정) |
| 영상이 우리 메시여야 하는가 | 예 | 아니오 | 아니오 |
| 우리 에셋의 AI 처리 | 학습과 입력 | 없음 | 입력만(리그의 참조 임베딩). 학습 없음 |
| 자동화 | 높음 | 중 | 중 |
| 위험 | 로컬 영상 조합 미시험. 영상 3에서 달리기와 이륙은 합격한 모델이 없었다(비행은 있었다) | 에이전트 키프레임은 사용자가 이미 낮게 판정했다. 참고 영상이 있으면 낫다는 근거는 제3자 영상뿐이다. 생성 용의 비율이 우리 용과 다르다 | 영상 4의 실패 보고. 날개 품질 불명 |

**추천은 D1이다.** 목표 절차에 맞고 우리 리그에 직접 맞추는 것이 확인된 후보다. D3는 D2와 함께 시험할 수 있다. 리그별 학습이 없고 영상이 우리 메시일 필요가 없다. D1을 쓰지 못하면 최종본은 D2에 사람 손질을 더해야 한다(추정).

D1의 시험 순서를 아래와 같이 제안한다.

1. 도구와 모델을 내려받는 것을 사용자에게 승인받는다.
2. 지상 동작 하나(물기나 앞발 공격)를 두 시점으로 만든다.
3. 날개를 크게 쓰는 동작 하나를 만든다.
4. 드래곤 에셋의 클립과 나란히 재생해 사용자가 판정한다.

### 플레이어

| 항목 | P1. MetaHuman 캡처 | P2. Rokoko Vision | P3. GEM-X 로컬 |
|---|---|---|---|
| 이미지 | AI 일반 기사 콘셉트. Dark Knight 렌더를 넣지 않는다 | 같음 | 같음 |
| 영상 | 로컬 Wan·LTX. 전신, 고정 카메라 | 같음 | 같음 |
| 모션 | 언리얼 안에서 해석 | 웹 업로드 | 로컬 CLI |
| 리그 | MetaHuman 몸 → 마네킹 리타깃(추정) | FBX → IK Retargeter | SOMA → 변환 → IK Retargeter |
| 예상 비용 | 0원(요약) | 월 30초 무료, 이후 월 10달러 | 0원 |
| 사람 손질 | 중. 발, 손과 검, 타이밍 | 중 | 중~상. 변환 작업 |
| 자동화 | 중(미확인) | 낮음 | 높음 |
| 위험 | 실험 기능. 5.9 미확인. 설치 문제 보고 | 계정 필요. 상업 조항 미확인 | 가중치 약관과 FBX 경로 미확인 |

**추천은 P1이다.** 결과가 언리얼 애님 시퀀스라 중간 변환이 적고 비용이 없다(추정). 5.9에서 플러그인이 설치되지 않으면 P2로 바꾼다.

플레이어 동작별 판단은 다음과 같다(추정).

| 동작 | 판단 |
|---|---|
| Flask 마시기 | P1에 맞는다. 몸의 이동이 작다 |
| 차지 유지와 해제 | Soulslike Action RPG 클립 변형이 먼저다 |
| 큰 베기 | 생성 영상의 검과 팔이 무너지기 쉽다. 직접 촬영한 영상이 나을 수 있다 |
| 물려서 흔들림 | 플레이어를 턱 소켓에 붙인다. 루프 자세만 만든다 |

## 확인하지 못한 것

- 어떤 도구도 실행하지 않았다. 품질 평가는 없다.
- MetaHuman 바디 캡처의 5.9 지원, 라이선스 전문, 생성 영상 입력 결과.
- video2rig의 로컬 영상 모델 조합, 18본 날개의 결과, 드래곤 에셋 컨트롤 리그와의 호환.
- 영상 모델의 공식 가격, 카메라 고정, 길이, 해상도.
- 상용 모션 캡처의 상업 이용 조항.
- AWOL은 검색 요약만 봤다.
- MetaHuman 5.9 설치와 Performer Skeleton의 마네킹 리타깃은 시험하지 않았다.
