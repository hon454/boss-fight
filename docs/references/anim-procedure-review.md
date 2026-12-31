# 애니메이션 생성 잠정 절차 검토

| 항목 | 값 |
|---|---|
| 대상 | ADR 0013(proposed)의 5단계 절차 |
| 조사일 | 2026-12-05. 모든 출처의 확인일이 이 날짜다 |
| 방법 | 웹 조사. 하위 에이전트 6개를 썼다. 모두 Sonnet 5.5다. 4개가 주제별로 찾고, 2개가 추천을 좌우하는 페이지를 다시 읽었다. 조사자(Opus 5.5)는 Blender MCP 툴 설명과 애드온 상태를 직접 읽었다 |
| 하지 않은 것 | 계정, 로그인, 결제, 유료 생성 호출, 다운로드, 저장소 파일 수정, 언리얼과 Blender 씬 조작 |
| 중복 | `anim-generation-pipeline.md`, `ai-vfx-animation-workflows.md`, `asset-sourcing.md`에 있는 내용은 되풀이하지 않는다 |

## 신뢰도 표시

| 표시 | 뜻 |
|---|---|
| 확인함 | 조사자가 원문을 직접 읽었다. Blender MCP 툴 설명과 `get_addon_status` 결과가 여기에 든다 |
| 확인(재) | 하위 에이전트가 읽고, 재확인 에이전트가 같은 페이지를 다시 읽어 일치했다 |
| 확인(하위) | 하위 에이전트 하나가 페이지를 읽었다 |
| 요약 | 검색 요약만 봤다 |
| 추정 | 출처가 없는 조사자의 판단이다 |
| 확인 못 함 | 찾지 못했거나 접근이 막혔다 |

## 결론

1. 잠정 절차의 뼈대는 맞다. "영상으로 동작을 먼저 정하고 그 영상을 보고 키를 찍는다"는 순서다. 그러나 두 단계를 바꿔야 한다.
2. 가장 큰 개선점은 3단계(ChatGPT·Gemini 포즈 시안)를 기본 경로에서 빼는 것이다. 대신 에이전트가 드래곤 에셋의 리그로 시작·핵심·끝 포즈를 잡아 렌더한다. 그 렌더를 영상 모델의 키프레임으로 넣는다. 이유는 아래와 같다.
   - 이미지 모델이 네발·날개 크리처의 비율을 포즈 사이에 지킨다는 근거가 없다(확인 못 함). 반대 방향의 실패 보고는 있다.
   - 리그 렌더는 비율이 정확하다. 끝 프레임이 우리 리그의 자세라 Blender로 옮길 때 맞추기 쉽다(추정).
   - 시작·끝 프레임을 받는 모델이 여럿 있다. Kling 3.0·O3(Higgsfield API), Seedance 2.5, Veo 3.1, Wan 3.0이다. Kling 4.0 직접 API는 중간 키프레임까지 최대 10장 받는다(확인(재)).
   - 영상 모델은 사이 동작, 타이밍, 무게 이동을 만든다. M0b에서 모자랐던 것이 바로 이것이다.
   - 이 경로는 아직 약하다. 크리처를 키프레임 사이로 잇는 품질의 근거가 없다. Higgsfield API에는 Kling 4.0이 없다(확인(재)). Kling 소비자 약관은 입력을 학습에 쓴다고 적는다. 개발자 약관은 읽지 못했다.
3. 두 번째 개선점은 5단계에서 에이전트가 영상을 눈으로만 보지 않게 하는 것이다. 프레임을 뽑아 Blender 카메라 배경에 깔고 같은 카메라로 겹쳐 본다. 극값 프레임에서 타이밍을 수치로 뽑는다. 사슬별 지연을 계산해 검사한다.
4. Blender MCP의 `generate_video`로 블로킹을 리스타일하는 방법은 이 문제를 풀지 못한다. 이 툴은 레이아웃 렌더의 카메라, 동작, 타이밍을 그대로 지킨다(확인함). 동작을 새로 만들지 않으므로 M0b의 동작 품질 문제가 남는다(추정). 다른 영상-투-영상 경로(Aleph, Kling `base_video`, Luma)는 동작을 얼마나 바꾸는지 근거가 없어 1차 시험에서 뺀다.
5. 영상 단계 전에 비용 0원의 보정 시험을 먼저 한다. 드래곤 에셋의 클립을 영상으로 렌더하고, 에이전트가 그 영상만 보고 다시 키를 찍게 한다. 원본 곡선과 비교하면 "영상을 보고 키를 찍는 단계"의 상한을 잰다. ADR 0013이 "근거가 없다"고 적은 바로 그 단계다.
6. 사용자가 정할 것은 다섯 가지다. 아래 "사용자가 정할 것"에 적는다.

## 1. 단계별 검증

### 1a. 이미지 모델이 크리처의 동일성과 비율을 지키는가

결론은 근거가 없다는 것이다. 네발·날개 크리처의 포즈 시트를 비교한 벤치마크나 사례를 찾지 못했다(확인 못 함).

| 모델(2026-12 현재) | 참조 이미지 | 알려진 실패 | 신뢰도 |
|---|---|---|---|
| OpenAI `gpt-image-2`, `2.5`, `2.6`(flare, sunburst 변종). `gpt-image-1` 계열은 가격표에서 빠졌다 | 공식 가이드는 최대 장수를 적지 않는다. 예시는 4장이다 | 공식 문서가 "반복 등장하는 캐릭터는 생성 사이에 일관되지 않을 수 있다"고 적는다. 카메라 지정은 외형 단서일 뿐 보장이 아니라고 적는다 | 확인(하위). [가이드](https://developers.openai.com/api/docs/guides/image-generation), [프롬프트 가이드](https://developers.openai.com/cookbook/examples/multimodal/image-gen-models-prompting-guide), [가격](https://developers.openai.com/api/docs/pricing) |
| OpenAI 사용자 보고(2026-04-26~27) | | 스프라이트 시트에서 좌우 팔다리가 뒤바뀐다. 비전 모델 검수도 같은 실수를 한다. 작성자는 미해결이라 했다. 사람형 사례다 | 확인(하위). [포럼](https://community.openai.com/t/developing-sprite-sheets-with-gpt-image-2/1379831) |
| Google `gemini-nano-banana-2.1`, `gemini-3.1-flash-image`(NB2), `gemini-3-pro-image`(Pro) | 요청당 최대 14장. Pro는 객체 6, 캐릭터 5, 스타일 3이다 | "캐릭터 참조"가 사람 밖의 생물에 맞는지는 문서에 없다 | 확인(하위). [문서](https://aistudio.google.com/docs/image-generation) |
| Gemini 사용자 보고(2025-12-21~2026-06-13) | | Pro가 출력의 10~20%에서 참조 이미지를 통째로 무시한다. 공식 수정 답변이 없다 | 확인(하위). [포럼](https://discuss.ai.google.dev/t/nano-banan-pro-ignoring-prompt-and-reference-images/112781) |

판단(추정)은 다음과 같다.

- 3D 렌더에서 회화풍으로 흐르는 문제와 날개·다리 개수 오류의 크리처 보고는 찾지 못했다.
- 정확한 측면 뷰와 고정 카메라는 이미지 모델이 아니라 엔진이나 Blender 렌더가 맡아야 한다.
- 포즈 시안을 영상 입력으로 쓰면 비율 오차가 영상으로 옮는다. 그 영상을 보고 리그에 키를 찍으면 비율 차이를 에이전트가 다시 풀어야 한다.

### 1b. 영상 모델이 키프레임을 받아 크리처 동작을 만드는가

| 모델 | 시작·끝 프레임 | 중간 키프레임 | 최대 길이 | fps | 카메라 고정 파라미터 | 신뢰도 |
|---|---|---|---|---|---|---|
| Kling 4.0 (Kling 직접 API) | 지원. 4.0 Flash는 미지원 | 최대 10장(`middle_frame`) | 3~30초. Flash 20초 | 문서에 없다 | 없다. 프롬프트로 지시한다 | 확인(재). [문서](https://kling.ai/document-api/api/usage-guide/kling-4-0.md). 화이트리스트 문구는 없고 Flagship 리소스 팩이나 잔액이 필요하다 |
| Kling 3.0, O3 (Higgsfield API) | 3.0 Pro는 `last_image_url`, O3는 `/kling-video/o3/first-last-frame` | 없다 | 3~15초 | 확인 못 함 | 확인 못 함 | 확인(재). [3.0 Pro](https://docs.higgsfield.ai/docs/models/kling-3/pro-image-to-video.md), [O3](https://docs.higgsfield.ai/docs/models/kling-o3/first-last-frame.md) |
| Seedance 2.5 (BytePlus) | 지원 | 확인 못 함. 참조 이미지 30장 | 4~30초 | 출력 fps는 문서에 없다 | 확인 못 함 | 확인(하위). [문서](https://docs.byteplus.com/docs/en/modelark/seedance-2-5.md) |
| Veo 3.1 GA (Vertex) | 지원 | 확인 못 함 | 4, 6, 8초 | 24 | 확인 못 함 | 확인(하위). [문서](https://docs.cloud.google.com/vertex-ai/generative-ai/docs/models/veo/3-1-generate). Gemini API의 Veo 3.1 프리뷰는 2026-10-22에 종료됐다 |
| Gemini Omni 1.2 Flash | 첫·끝 보간 | 확인 못 함 | 3~15초 | 확인 못 함 | 확인 못 함 | 확인(하위). [발표](https://blog.google/innovation-and-ai/technology/developers-tools/introducing-gemini-omni-1-2-flash/) |
| Runway Gen-4.5 | 첫 프레임만 | 해당 없음 | 2~10초 | 확인 못 함 | 카메라 필드가 없다 | 확인(하위). [API](https://docs.dev.runwayml.com/api.md) |
| Wan 3.0 (Alibaba) | 지원 | 확인 못 함 | 2~30초 | 30 | 프롬프트로 지시한다 | 확인(하위). [문서](https://www.alibabacloud.com/help/en/model-studio/wan3-video-generation-guide) |
| Luma Ray 3.2 | 키프레임 | 최대 16장 | 확인 못 함 | 확인 못 함 | 확인 못 함 | 확인(하위). [API](https://lumalabs.ai/api.md) |

- Higgsfield는 이 모델 가운데 Kling 4.0, Seedance 2.5, Wan 3.0을 묶어 판다. Veo와 Runway는 API 가격표에 없다(확인(하위), [API](https://higgsfield.ai/higgsfield-api)).
- Higgsfield 웹의 Kling 4.0은 Frames 모드에서 키프레임 10장을 받는다(확인(하위), [블로그](https://higgsfield.ai/blog/kling-4-0-on-higgsfield)).
- Higgsfield API 문서의 모델 목록에는 Kling 4.0이 없다(확인(재), [모델](https://docs.higgsfield.ai/docs/models/video-generation.md)). 같은 회사의 API 가격 페이지에는 Kling 4.0 가격이 있다. 두 페이지가 어긋난다. 문서는 "콘솔에서 확인하라"고 적는다.
- 모션 컨트롤은 사람 전제다. Kling Motion Control 문서는 모션 영상에 실제 사람 동작을 권한다(확인(하위), [문서](https://kling.ai/document-api/api/video/motion-control.md)). Higgsfield 가이드의 예시도 전부 사람이다(확인(하위)).
- 네발·날개 크리처의 동작 품질을 독립적으로 비교한 자료는 하나뿐이다. [Kapwing 2026-02-09](https://www.kapwing.com/resources/best-ai-video-models-for-realistic-animals/)는 구형 모델 기준이고 드래곤 결과가 적다(확인(하위)). 최신 모델의 크리처 평가는 확인 못 함이다.
- 측면 뷰 유지는 어느 모델도 파라미터로 보장하지 않는다. 시작·끝 프레임이 같은 측면 렌더면 카메라가 유지될 가능성이 크다(추정).

### 1c. 영상을 읽고 Blender에서 키를 찍는 단계

참고 영상으로 에이전트가 리그에 키를 찍은 사례는 기존 문서의 영상 1(전갈 클립)뿐이다. 독립 근거가 아니다(`ai-vfx-animation-workflows.md`). 품질을 검증한 공개 사례는 찾지 못했다(확인 못 함).

| 근거 | 내용 | 신뢰도 |
|---|---|---|
| [BlenderGym](https://arxiv.org/html/2504.01786v1)(CVPR 2025) | VLM은 사람 Blender 사용자보다 확실히 뒤진다. 검증 단계를 늘리면 나아진다. 애니메이션은 다루지 않는다 | 확인(하위) |
| [VIGA](https://fugtemypt123.github.io/VIGA-website/) | 생성·검증 반복과 4개 중 최선 고르기가 한 번에 만들기보다 낫다. 정적 장면 기준이다 | 확인(하위) |
| [Puppeteer](https://arxiv.org/html/2508.10898v1) | 리그 메시를 렌더해 영상 모델에 넣고, CoTracker3 2D 추적 손실로 관절 회전을 최적화한다. 영상 여러 개를 만들어 최선을 고른다. 코드 공개는 확인 못 함이다 | 확인(하위) |
| [MoCapAnything 논문](https://arxiv.org/html/2512.10881v1) | 고정 카메라를 전제한다. 드래곤과 날개 결과는 없다 | 확인(하위) |
| [Blender RNA 소스](https://raw.githubusercontent.com/blender/blender/main/source/blender/makesrna/intern/rna_tracking.cc) | `MovieTrackingMarker.co`가 정규화 좌표다. `track.markers.find_frame()`으로 프레임별 위치를 읽는다. 에이전트가 2D 궤적을 수치로 얻을 수 있다 | 확인(하위). main 브랜치라 5.3 고정은 아니다 |
| `CameraBackgroundImage`의 영상 클립 배경 | 5.3 API에 `clip`, `clip_user`, `offset`, 앞·뒤 표시가 있다 | 요약. docs.blender.org가 403을 냈다 |

품질을 올리는 구체적 방법은 아래 "2. 개선안"에 적는다.

## 2. 개선안

각 안에 판정을 붙인다.

| 개선안 | 판정 | 근거 |
|---|---|---|
| A. 포즈 시안을 건너뛰고 렌더에서 바로 영상을 만든다 | **채택.** 단, 시작 프레임 하나가 아니라 리그로 잡은 시작·핵심·끝 포즈 렌더를 키프레임으로 넣는다 | 1a의 비율 근거 부재. Kling 4.0의 키프레임 10장(확인(재)). 끝 자세가 리그 자세라 Blender에서 맞출 기준이 생긴다(추정) |
| B. 엔진이나 Blender의 러프 블로킹을 렌더해 영상-투-영상으로 리스타일한다 | **H3 경로(`generate_video`)는 제외한다. 나머지 경로는 미검증이라 1차 시험에서 뺀다.** | `generate_video`는 카메라, 동작, 타이밍을 그대로 지킨다(확인함, 툴 설명과 [문서](https://www.mcp-for-blender.com/docs/tools/blockout-to-video) 확인(재)). 동작 품질이 블로킹 품질에 묶인다(추정). Aleph 2.0, Kling `base_video`, Luma Modify의 flex·reimagine이 동작을 얼마나 바꾸는지는 근거가 없다(확인 못 함) |
| C. 영상 프레임을 Blender 카메라 배경에 깔고 로토스코핑처럼 맞춘다 | **채택.** 핵심 개선이다 | ffmpeg 9.0.2가 이 PC에 있다(확인함). 영상 클립 배경과 트래킹 마커의 bpy 접근(위 1c). 렌더 카메라와 영상 카메라가 같으면 `look`으로 겹친 화면을 비교한다(추정) |
| D. 정면과 측면 영상을 따로 뽑는다 | **기각.** 한 클립에 주 시점 하나만 쓴다 | 따로 만든 두 영상은 서로 다른 연기다. 타이밍과 진폭이 맞지 않는다(추정). 두 시점을 한 번에 만드는 공식 기능은 찾지 못했다(확인 못 함). 좌우 방향은 리그 대칭과 정면 렌더 검수로 다룬다(추정) |
| E. 타이밍은 영상에서, 포즈는 드래곤 에셋의 클립에서 가져온다 | **채택(보조).** 블로킹의 기본 재료로 쓴다 | 드래곤 에셋 클립의 F-curve에서 포즈를 읽어 영상의 극값 시각에 계단 키로 놓는다. 시간 재매핑은 스크립트로 한다. NLA 스케일만 쓰면 이즈와 홀드도 같은 비율로 늘어난다(추정, 하위 에이전트의 설계) |
| F. 사람 애니메이터의 블로킹→블로킹 플러스→스플라인→폴리시를 적용한다 | **채택.** 단계마다 사용자 확인을 둔다 | 계단 키로 포즈와 박자를 먼저 정한다([Pluralsight](https://www.pluralsight.com/resources/blog/software-development/stepped-vs-spline-curves-blocking-animation), 확인(하위)). M0b는 처음부터 곡선으로 찍었다. 블로킹에서 사용자가 포즈를 거르면 스플라인 작업이 헛돌지 않는다(추정) |
| G. 사전학습 2D 추적기로 궤적을 수치로 뽑는다 | **후보(다운로드 필요).** 1차 시험에서는 빼고 C로 먼저 잰다 | TAPIR·BootsTAPIR는 Apache 2.0, CoTracker3는 CC-BY-NC다([tapnet](https://github.com/google-deepmind/tapnet), [co-tracker](https://github.com/facebookresearch/co-tracker), 확인(하위)). 2D 궤적을 본 회전으로 바꾸는 공개 도구는 없다(확인 못 함). 스크립트를 새로 써야 한다 |
| H. 2차 동작을 절차적으로 얹고 굽는다 | **채택(폴리시 단계).** | [Wiggle 2](https://github.com/shteeve3d/blender-wiggle-2)(GPL-3.0, 굽기 기능), [Jiggle Physics](https://github.com/naelstrof/blender-jiggle-physics)(Blender 4.2 이상)가 있다(확인(하위)). Blender 5.3 동작은 확인 못 함이다. 굽은 키는 FBX로 나간다(추정) |
| I. 영상 여러 개를 만들고 고른다 | **채택.** | Puppeteer와 VIGA가 최선 고르기로 나아졌다(위 1c) |

### 에이전트가 계산할 검사

하위 에이전트가 애니메이션 원칙을 수치 검사로 옮겼다(추정). M0b의 "한 덩어리로 움직인다"를 직접 잡는 것은 첫 두 줄이다.

| 검사 | 계산 | 기준을 정하는 법 |
|---|---|---|
| 사슬 지연 | 척추, 목, 꼬리, 날개 사슬에서 부모와 자식 회전 곡선의 교차상관 지연 | 드래곤 에셋의 클립(`Skill10_Start`, `Skill2_1_Single`)에서 같은 값을 재서 목표로 삼는다 |
| 한 덩어리 지표 | 공통 곡선 하나가 설명하는 분산 비율 | 드래곤 에셋의 클립과 비교한다 |
| 타이밍 일치 | 머리, 날개 끝, 꼬리 끝의 극값 프레임을 영상 궤적의 극값과 비교 | 허용 오차는 스펙에서 정한다 |
| 홀드와 오버슈트 | 핵심 포즈의 속도 0 근처 프레임 수, 말단 본의 오버슈트 후 정착 | 드래곤 에셋의 클립과 비교한다 |
| 관통과 미끄러짐 | 매 프레임 정점 최저 높이, 접지한 발의 이동 | M0b 수치를 기준선으로 쓴다 |

## 3. 에이전트 조작 경로

### 이미지

| 서비스 | 공식 API | 공식 MCP | CLI | 가격 | 구독과 API | 입력 학습 | 소비자 웹 자동화 |
|---|---|---|---|---|---|---|---|
| OpenAI 이미지 | Image API `generations`, `edits`, Responses API `image_generation`. 조직 인증이 필요하다 | 찾지 못했다(확인 못 함) | Codex CLI의 내장 `image_gen`이 `gpt-image-2`를 쓴다. 구독 한도를 쓰고 Free는 안 된다 | 이미지 입력 100만 토큰당 8달러, 출력 30달러. `gpt-image-2` 1024² high는 장당 0.211달러 | 별개다. Codex는 구독 한도, API 키는 API 과금이다 | API는 기본적으로 학습에 쓰지 않는다. ChatGPT는 기본값이 학습이고 끌 수 있다 | 이용약관이 출력을 자동으로 추출하는 것을 금한다(시행 2026-01-01) |
| Gemini 이미지 | Gemini API `generateContent` | `mcp-genmedia`가 있으나 Google 공식 지원 제품이 아니라고 적혀 있다. Vertex와 GCS가 필요하다 | Gemini CLI 확장 `nanobanana`. AI Studio 키가 필요하다 | NB 2.1은 1K 장당 0.0336달러, Pro는 1K·2K 0.134달러 | 별개다. AI Pro 구독자는 월 10달러 Cloud 크레딧을 API에 쓸 수 있다 | 유료 API는 제품 개선에 쓰지 않는다. Gemini 앱은 기본값이 학습이다 | Gemini 앱 약관을 읽지 못했다(확인 못 함) |

출처는 모두 확인(하위)다. OpenAI는 [가이드](https://developers.openai.com/api/docs/guides/image-generation), [Codex 이미지](https://learn.chatgpt.com/docs/image-generation), [데이터](https://developers.openai.com/api/docs/guides/your-data), [이용약관](https://openai.com/policies/terms-of-use/)이다. Google은 [가격](https://aistudio.google.com/docs/pricing), [약관](https://aistudio.google.com/docs/terms), [AI 플랜](https://aistudio.google.com/docs/google-ai-plans), [mcp-genmedia](https://github.com/GoogleCloudPlatform/vertex-ai-creative-studio/tree/main/experiments/mcp-genmedia), [nanobanana](https://github.com/gemini-cli-extensions/nanobanana)다.

- Gemini API의 이미지 모델에는 무료 등급이 없다(확인(하위)).
- 2026-02에 Codex `image_gen`이 Plus 구독인데도 API 키를 요구했다는 보고가 있다. 답변은 없다(확인(하위), [포럼](https://community.openai.com/t/codex-app-forcing-me-to-pay-for-and-use-an-api-key-for-imagegen/1374122)).
- 두 서비스 모두 API가 있으므로 소비자 웹을 브라우저로 자동화할 필요가 없다(추정).

### 영상

| 서비스 | 공식 API | 공식 MCP, CLI | 가격 | 구독과 API | 입력 학습 | 자동 접근 약관 |
|---|---|---|---|---|---|---|
| Higgsfield | `api.higgsfield.ai`, Python·TS SDK | MCP `mcp.higgsfield.ai/mcp`(OAuth), CLI `@higgsfield/cli` | API 초당 Kling 4.0 0.1257달러, Kling 3.0 0.0714달러, Seedance 2.5 0.1177달러, Wan 3.0 0.0375달러(확인(재)). 7일 출시 할인 표시가 있어 할인 전후인지 모른다. 구독 Starter 월 19달러 270크레딧, Plus 월 59달러 1,200크레딧 | 별개다. MCP와 CLI는 구독 크레딧을 쓰고 무제한 혜택이 적용되지 않는다. API는 선불 잔액이고 1년 뒤 만료된다. 최소 충전 5달러는 도움말에서 읽었고 재확인 때는 찾지 못했다 | 입력과 출력을 학습에 쓸 수 있다(4.4조). 옵트아웃이 없고 삭제만 된다. Enterprise는 제외다(확인(재)) | 웹 스크래핑을 금한다(5.2(vi)). API, MCP, CLI는 허용한다(1.2조)(확인(재)) |
| Kling 직접 | `api-singapore.klingai.com` | 찾지 못했다 | 4.0 720p 초당 0.157달러, 1080p 0.235달러. 리소스 팩 선불 | 확인 못 함 | 소비자 약관(2026-04-21) 4.7조가 입력과 출력을 학습에 쓸 수 있다고 적는다. 중단은 이메일 통지뿐이다. 서면 허락 없는 상업 이용을 금한다(4.6조). 개발자 약관과 개인정보처리방침은 페이지가 본문을 내지 않아 읽지 못했다 | 확인 못 함 |
| Runway | 개발자 API | 호스팅 MCP `mcp.runwayml.com/mcp`. 구독 크레딧으로 Gen-4.5, Seedance 2.0, Kling 3.0을 부른다 | 1크레딧 0.01달러. Gen-4.5 초당 12크레딧, Aleph 2.0 28크레딧 | MCP는 구독, API는 크레딧 구매 | 입력과 출력을 학습에 쓸 수 있고 옵트아웃 조항이 없다 | 자동 접근을 금하고 API 키 사용은 허용한다 |
| Seedance (BytePlus) | ModelArk API | 찾지 못했다 | 공식 가격을 읽지 못했다 | 잔액 30달러 이상이어야 켜진다 | 읽지 않았다 | 읽지 않았다 |
| Google Veo, Omni | Vertex(Veo 3.1 GA), Gemini API(Omni 1.2 Flash) | `mcp-genmedia`(위와 같다) | Omni 1.2 Flash 720p 초당 0.07달러. Veo 직접 가격은 확인 못 함 | Cloud 결제 | 유료 Gemini API는 제품 개선에 쓰지 않는다. Veo 개별 조항은 읽지 않았다 | 확인 못 함 |

출처는 확인(하위)다. [Higgsfield API](https://higgsfield.ai/higgsfield-api), [Higgsfield API 도움말](https://higgsfield.ai/creator-hub/help-center/integrations/what-is-the-higgsfield-api), [MCP](https://higgsfield.ai/mcp), [CLI](https://higgsfield.ai/cli), [요금](https://higgsfield.ai/pricing.md), [약관](https://higgsfield.ai/terms), [Kling 가격](https://kling.ai/document-api/pricing/base/video.md), [Runway 가격](https://docs.dev.runwayml.com/guides/pricing/), [Runway MCP](https://runway.com/news/mcp), [Runway 약관](https://runway.com/terms-of-use), [Seedance 2.0](https://docs.byteplus.com/docs/en/modelark/seedance-2-0.md)이다.

- Kling 약관 출처는 [user-policy](https://kling.ai/docs/user-policy)다(확인(재)).
- 렌더를 올릴 서비스는 입력 학습 정책을 보고 고른다.
- Higgsfield의 가격은 페이지끼리 어긋난다. Kling 3.0이 API 표는 초당 0.0714달러, 2026-09-16 블로그는 0.112달러다(확인(하위)).

### Blender MCP의 생성 툴

| 항목 | 내용 | 신뢰도 |
|---|---|---|
| `generate_image` | Nano Banana로 이미지 한 장을 만든다. 씬 카메라 화면을 넣으면 같은 구도의 사실적 프레임으로 다듬는다. 참조 최대 6장 | 확인함(툴 설명) |
| `generate_video` | 씬 카메라로 본 애니메이션을 평면 셰이딩 레이아웃 영상으로 렌더한다. MiniMax H3 Max가 카메라, 동작, 타이밍, 배치를 지키고 외형을 새로 만든다. 1~15초, 480p·768p·1080p | 확인함(툴 설명) |
| fal 엔드포인트 | `minimax/h3-max/3d-to-video`. 초당 480p 0.05달러, 768p 0.08달러, 1080p 0.16달러에 요청당 0.50달러, 최소 5초 과금 | 확인(하위). [fal](https://fal.ai/models/minimax/h3-max/3d-to-video) |
| 비용 | 영상 한 개가 자기 fal 키로 480p 약 0.75~1.25달러, 1080p 약 1.30~2.90달러다. Premium은 135~290크레딧이다 | 확인함(툴 설명) |
| 필요한 것 | fal.ai API 키를 애드온 패널이나 환경변수 `BLENDERMCP_FAL_API_KEY`에 넣는다. 또는 Premium을 구독한다. 영상은 Pro(월 20달러, 1,500크레딧) 이상이다 | 확인(재). [문서](https://www.mcp-for-blender.com/docs/tools/blockout-to-video), [Premium](https://mcp-for-blender.com/premium) |
| 현재 상태 | 애드온 2.2, Blender 5.3.0, `media`의 image와 video가 모두 off다. `up_to_date`는 true다 | 확인함(`get_addon_status`) |
| 버전 충돌 | 문서는 이미지와 영상 생성에 애드온 2.4.0 이상이 필요하다고 적는다. 서버는 2.2를 최신으로 보고 툴도 노출한다. 어느 쪽이 맞는지 확인 못 함이다 | 확인(재) |
| 데이터 | 레이아웃 렌더와 이미지는 fal.ai나 Premium 서버로 올라간다. 보관 기간은 확인 못 함이다. fal은 익명·집계 사용 데이터를 모델 개발에 쓸 수 있다 | 확인(하위). [fal 약관](https://fal.ai/terms) |

- fal 약관은 서면 허락 없이 "서비스와 상호작용하는 스크립트나 앱"을 만드는 것을 금한다고 적는다. 보통의 API 키 사용이 여기에 드는지는 확인 못 함이다(확인(하위)).
- 이 툴의 용도는 개선안 B다. 이 문제에는 맞지 않는다.

### 사용자가 할 일

| 서비스 | 가입 | 키 | 결제 |
|---|---|---|---|
| Higgsfield API | console.higgsfield.ai 가입 | 콘솔에서 API 키를 만든다 | 선불 잔액을 충전한다 |
| Higgsfield MCP·CLI | 구독 가입 | OAuth 브라우저 로그인 | 월 구독(19달러부터) |
| Kling 직접 | kling.ai 개발자 가입 | 콘솔 키 | 리소스 팩 구매나 잔액 충전 |
| OpenAI API | platform.openai.com 가입, 조직 인증 | API 키 | 크레딧 충전 |
| Gemini API | AI Studio | API 키 | Cloud Billing 연결이나 선불 충전(최소 10달러, 요약) |
| fal.ai(Blender MCP) | fal.ai 가입 | API 키 | 선불 크레딧(365일 만료) |

## 4. 권장 절차

### 1안. 리그 키포즈 → 키프레임 영상 → 겹쳐 보며 블로킹

| 단계 | 누가, 무엇으로 | 승인 지점 | 예상 비용 |
|---|---|---|---|
| 0. 보정 시험 | 에이전트 둘. 준비 세션이 드래곤 에셋의 클립 하나를 측면 mp4로 렌더하고, 액션을 지운 리그 `.blend`를 만든다. 키 세션은 이 둘만 받아 키를 찍는다. 비교 세션이 원본 곡선과 비교한다. 키 세션이 드래곤 에셋 `.blend`의 원본 곡선을 읽지 못하게 한다 | 사용자가 결과를 보고 1단계로 갈지 정한다 | 0원 |
| 1. 동작 메모 | 에이전트. 박자, 길이, 핵심 포즈를 적는다. 드래곤 에셋의 클립과 검사 기준값을 함께 적는다 | 없음 | 0원 |
| 2. 키포즈 | 에이전트. 드래곤 에셋의 리그 `.blend`에서 시작(`BattleReady` 0프레임), 핵심 1~3개, 끝 포즈를 잡는다. 고정 측면 카메라, 단색 배경으로 렌더한다 | **사용자가 키포즈를 승인한다** | 0원 |
| 3. 영상 | 에이전트. 5초 영상을 두 묶음으로 만든다. 묶음 가는 시작·끝 프레임만 넣는다(Higgsfield API의 Kling O3나 3.0, 또는 Seedance 2.5). 묶음 나는 중간 키프레임까지 넣는다(Kling 4.0 직접 API). 묶음마다 3~4개다 | **사용자가 결제를 승인한다.** 에이전트가 접촉 시트를 만들어 올린다. **사용자가 하나를 고른다** | 한 번에 5초 × 초당 0.07~0.24달러, 곧 0.36~1.18달러다. 8번이면 약 3~10달러다. Higgsfield 가격에는 출시 할인이 섞였을 수 있다. 최소 충전액은 확인 못 함이다 |
| 4. 겹쳐 보기 준비 | 에이전트. ffmpeg로 프레임을 뽑아 Blender 카메라 배경에 깐다. 렌더 카메라와 같은 카메라를 쓴다. 극값 프레임을 표로 뽑는다 | 없음 | 0원 |
| 5. 블로킹 | 에이전트. 극값 시각에 계단 키를 놓는다. 포즈는 2단계 포즈와 드래곤 에셋의 클립 포즈를 쓴다. 라이브 Blender MCP로 탐색한다 | **사용자가 블로킹 영상을 보고 승인한다** | 0원 |
| 6. 스플라인과 폴리시 | 에이전트. 사이 키, 사슬 지연, 2차 동작 굽기, 검사를 돈다. 헤드리스로 다시 만들어 FBX로 내보낸다 | **사용자가 드래곤 에셋의 클립과 나란히 보고 판정한다** | 0원 |

- 가장 불확실한 단계는 3단계다. 영상 모델이 리그 키프레임 사이를 무게감 있게 잇고, 다리와 날개를 녹이지 않는지 근거가 없다.
- 묶음 가와 나를 비교하는 이유가 있다. M0b의 실패에는 포즈 자체("무너짐"이 아니라 "웅크림")도 들어 있다. 중간 키프레임은 에이전트의 포즈 설계를 영상에 다시 넣는다. 시작·끝만 넣으면 영상 모델이 중간 포즈를 정한다.
- 두 번째로 불확실한 단계는 5단계다. 겹친 화면을 보고 121본 리그에 옮기는 정확도는 0단계가 잰다.
- 렌더를 올리는 서비스는 입력 학습 정책으로 고른다. Higgsfield와 Kling(소비자 약관)은 입력을 학습에 쓴다. Kling 개발자 약관은 읽지 못했다.

### 2안. AI 포즈 시안 → 키프레임 영상(잠정 절차를 고친 판)

1안의 2단계 포즈를 에이전트가 잘 잡지 못할 때 쓴다. 포즈 설계 자체가 병목일 때다.

| 단계 | 누가, 무엇으로 | 승인 지점 | 예상 비용 |
|---|---|---|---|
| 1. 렌더 | 에이전트. 엔진이나 Blender에서 측면 렌더를 찍는다 | 없음 | 0원 |
| 2. 포즈 시안 | 에이전트가 프롬프트를 쓴다. 렌더를 편집 입력으로 넣는다. 새로 그리기보다 편집이 안전하다(추정). 모델은 `gpt-image-2.5` API나 Nano Banana Pro API다 | **사용자가 결제를 승인한다** | 포즈 한 장 0.13~0.21달러. 10장이면 2달러 안팎 |
| 3. 시안 검수 | 에이전트. 렌더와 실루엣을 겹쳐 몸통 길이, 날개폭, 다리 수, 좌우를 잰다. 비율이 10% 넘게 다르면 버린다(추정 기준) | **사용자가 시안을 고른다** | 0원 |
| 4. 영상 | 1안 3단계와 같다. 첫 프레임은 우리 렌더, 중간과 끝은 시안이다 | 1안과 같다 | 1안과 같다 |
| 5~6. 키 작업 | 1안 4~6단계와 같다. 끝 자세를 리그에서 다시 잡아야 한다 | 1안과 같다 | 0원 |

- 가장 불확실한 단계는 2~3단계다. 시안의 비율 오차가 영상과 키 작업으로 옮는다.
- ChatGPT·Gemini 웹을 브라우저로 조작하지 않는다. OpenAI 이용약관이 자동 추출을 금한다. API를 쓴다.

### 첫 클립 시험에서 잴 것

대상은 "Stance Break 진입"이다. M0b 결과를 기준선으로 쓴다.

| 항목 | M0b 값 | 성공 기준 제안 |
|---|---|---|
| 사용자 판정 | "예상보다 훨씬 낮다" | M0b 클립, 새 클립, 드래곤 에셋의 `Skill2_1_Single`을 나란히 본다. 사용자가 새 클립이 M0b보다 확실히 낫다고 판정한다 |
| 사슬 지연 | 꼬리 본마다 1.5프레임, 목·날개 2프레임. 진폭이 작다 | 드래곤 에셋의 클립에서 잰 지연과 진폭의 절반 이상이다(추정 기준) |
| 한 덩어리 지표 | 재지 않았다 | 드래곤 에셋의 클립과 비슷한 범위다 |
| 골반 하강 | 52cm | 영상의 몸통 하강 비율과 맞는다 |
| 관통 | 지느러미 -96cm, 턱 -12cm, 왼날개 -125cm | 모두 M0b보다 작다. 대기 자세의 지느러미 -22cm는 따로 본다 |
| 발 미끄러짐 | 0.02cm | 1cm 이하다 |
| 끝 자세 이어짐 | 첫 프레임 본 차 0.13cm | 10cm 이하다 |
| 타이밍 일치 | 해당 없음 | 머리, 날개 끝, 꼬리 끝 극값이 고른 영상과 2프레임 안이다(추정 기준) |
| 공정 | 반복 9번, 약 16분 | 영상 한 개를 고르기까지의 생성 수, 지출 달러, 에이전트 벽시계 시간, 사용자 확인 분 |
| 보정 시험(0단계) | 해당 없음 | 드래곤 에셋의 클립을 영상만 보고 다시 찍은 결과의 본별 곡선 오차와 사용자 판정 |

실패 판정은 미리 정한다.

- 0단계에서 에이전트가 드래곤 에셋의 클립을 영상만 보고 비슷하게 재현하지 못하면 병목은 5단계다. 이때는 영상 생성에 돈을 쓰기 전에 ADR 0013의 "다시 검토할 조건"을 논의한다.
- 0단계는 통과하고 첫 클립이 사용자 판정에서 지면 병목은 3단계(영상 품질)다. 다른 영상 모델이나 2안을 시험한다.

## 사용자가 정할 것

1. 1안을 기본으로 할지 정한다. 1안은 ChatGPT·Gemini 포즈 시안을 기본 경로에서 뺀다.
2. 0단계 보정 시험을 영상 생성보다 먼저 할지 정한다.
3. 렌더를 올릴 영상 서비스를 정한다. Higgsfield는 입력을 학습에 쓰고 옵트아웃이 없다. Kling 소비자 약관도 입력을 학습에 쓴다. Kling 개발자 약관은 사용자가 브라우저로 읽거나 Kling에 물어야 한다.
4. 조작 경로를 정한다. Higgsfield API(선불)와 Higgsfield MCP·CLI(구독)는 과금이 따로다. 가입, 키 발급, 결제는 사용자가 한다.
5. 첫 시험 예산 상한을 정한다. 1안의 영상 비용은 3~10달러로 추정한다.

## 확인하지 못한 것

- 어떤 생성 도구도 실행하지 않았다. 크리처 품질은 모두 미검증이다.
- Higgsfield API에서 Kling 4.0을 쓸 수 있는지. 문서 목록에는 없고 가격 페이지에는 있다.
- Kling 개발자 약관과 개인정보처리방침. 페이지가 본문을 내지 않았다.
- BytePlus, Luma, Alibaba, MiniMax의 입력 학습 정책.
- Gemini 앱 약관의 자동화 조항.
- Blender 매뉴얼과 API 페이지(403). `CameraBackgroundImage`의 영상 클립 필드는 요약만 봤다.
- Blender MCP의 애드온 버전 요구(문서 2.4.0, 서버 2.2 최신 표시).
- Wiggle 2와 Jiggle Physics의 Blender 5.3 동작.
- 영상 모델의 출력 fps(Kling, Seedance, Luma).
