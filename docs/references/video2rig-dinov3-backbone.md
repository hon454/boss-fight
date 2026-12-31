# video2rig 판독기의 DINOv3 교체 검토

| 항목 | 값 |
|---|---|
| 조사일 | 2026-12-09 |
| 계기 | 사용자가 video2rig 판독기가 쓰는 DINO 모델과 더 나은 대체 수단을 물었다. 이어서 DINOv3의 라이선스와 교체 지점을 확인하고 보고서를 저장소에 남기라고 했다 |
| 방법 | 코드: video2rig 클론(커밋 `2b94937`, 2026-11-03)의 `video2rig/reader/*.py`를 직접 읽었다. 같은 폴더의 venv에 설치된 transformers 5.27.0의 `dinov3_vit` 소스를 직접 읽었다. 라이선스: 하위 에이전트가 GitHub `facebookresearch/dinov3`의 `LICENSE.md`와 Hugging Face 모델 카드 `facebook/dinov3-vits16-pretrain-lvd1689m`를 원문으로 읽었다. README의 라이선스 절은 요약으로만 봤다. 교체는 실행해 보지 않았다 |
| 관련 문서 | [video2rig.md](video2rig.md), [dragon-ai-video-reference-trial.md](dragon-ai-video-reference-trial.md), [ADR 0018](../developing/decisions/0018-dragon-clips-from-ai-video-read-by-a-rig-trained-reader.md)(거절) |

저장소 밖 공유 폴더의 자료는 여기에 없다.

## 결론

- 교체 지점은 `video2rig/reader/net.py` 한 파일이다. 고칠 곳은 다섯 군데다. 학습·판독 스크립트는 `model.vit`을 이름으로만 다뤄서 고치지 않아도 된다(읽음).
- 설치된 transformers 5.27.0에 `DINOv3ViTModel`이 이미 있다. 새 패키지가 필요 없다(읽음).
- 라이선스는 Meta의 자체 라이선스(DINOv3 License, 2025-08-19판)다. 비상업 조항은 없다(읽음).
- 가중치는 받으려면 접근 승인이 필요하다. 계정과 동의는 사용자가 해야 한다.
- 기존 판독기는 다시 써먹을 수 없다. 교체하면 판독기를 새로 학습한다(약 35~46분, 비용 없음).
- 추천: 이번 시험은 DINOv2-small 그대로 간다. 떼어 둔 포즈 오차가 4px을 크게 넘거나 작은 부위가 흔들릴 때 DINOv3 ViT-S/16로 같은 렌더에서 다시 학습해 견준다. 교체가 효과 있는지는 확인하지 않았다.

## video2rig 판독기의 지금 구조

`net.py`에서 읽었다.

| 항목 | 값 |
|---|---|
| 기반 모델 | `BACKBONE = 'facebook/dinov2-small'`, Hugging Face의 `Dinov2Model` |
| 입력 | 448px 정사각형(종횡비를 지키고 회색으로 채움), ImageNet 정규화. 14px 패치 32×32개 |
| 고정 | 임베딩과 앞 4블록(`FROZEN = 4`)은 학습하지 않는다. 경계와 결 같은 낮은 수준의 특징은 렌더와 생성 영상이 같다는 이유다 |
| 디코더 | 패치 특징을 1×1 합성곱(96채널)으로 줄이고 키운다. 그림에서 바로 뽑는 얕은 가지(stride 4)를 섞는다. 14px 패치가 흐리게 만드는 가는 경계를 지키려는 것이다. 출력은 관절마다 112×112 히트맵이다 |
| 속도 | 원문 주석: 노트북 RTX 5070 Ti에서 그림 한 장의 한 스텝이 약 19ms다. 518px 전체를 학습하면 약 80ms였다 |
| 저장 | `torch.save`가 가중치, 관절 목록, 크기를 저장한다. 기반 모델 이름은 저장하지 않는다. 판독(`read.py`)은 `pretrained=False`로 같은 이름의 설정을 다시 받아 구조를 만든다 |

## DINOv3 라이선스

| 항목 | 내용 |
|---|---|
| 이름과 판 | DINOv3 License. Meta의 자체 계약이다. `LICENSE.md` 머리에 2025-08-19 갱신이라고 적혀 있다 |
| 범위 | 비독점, 전 세계, 양도 불가, 무상. 사용, 복제, 배포, 파생물 제작, 수정을 허락한다. 비상업 조항이나 용도 제한 조항은 없다 |
| 금지 | 법(무역 통제, 개인정보 보호 포함)을 지킨다. 역공학을 하지 않는다. 제재 대상이 아니어야 하고 ITAR 대상 활동, 군사·전쟁, 핵, 첩보, 총기·불법 무기와 관련한 용도에 쓰지 않는다 |
| 표기 | 연구 결과를 발표하면 DINO 자료를 썼다고 밝힌다. 제품 표기 의무는 찾지 못했다 |
| 재배포 | 가중치나 파생물을 재배포하면 같은 조건과 계약서 사본을 함께 준다 |
| 그 밖 | 파생물은 만든 사람의 것이다. Meta를 상대로 특허 소송을 내면 라이선스가 끝난다. 위반하면 Meta가 해지할 수 있고, 그때는 지우고 쓰지 않아야 한다. 캘리포니아 법을 따른다. Meta가 계약을 바꿀 수 있고 계속 쓰면 동의로 본다 |
| 코드와 가중치 | 둘 다 같은 라이선스다. 예외는 dino.txt의 BPE 어휘다. 이 예외의 조건은 읽지 않았다. |
| 받는 법 | Hugging Face에서 정보 제공에 동의해야 받을 수 있는 게이트 모델이다. Meta 다운로드 페이지에서 신청하면 승인 뒤 메일로 주소를 받는 경로도 있다. 신청 양식의 항목은 보지 못했다 |

DINOv2는 Apache 2.0이다. 바꾸면 이 프로젝트가 쓰는 도구에 Meta 자체 라이선스가 하나 더 붙는다. 이 프로젝트는 포트폴리오 비상업으로 정했고([ai-dragon-animation-workflow.md](ai-dragon-animation-workflow.md)의 6번), 가중치를 재배포하지 않으며 저장소에도 두지 않는다.

## DINOv3 모델

Hugging Face 모델 카드와 GitHub README의 표에서 옮겼다. 웹 이미지(LVD-1689M)로 학습한 것이다. 7B는 처음부터 학습했고 나머지는 7B에서 증류했다.

| 모델 | 파라미터 | 패치 | 차원 | 레지스터 토큰 |
|---|---|---|---|---|
| ViT-S/16 | 21M | 16 | 384 | 4 |
| ViT-S+/16 | 29M | 16 | 384 | 4 |
| ViT-B/16 | 86M | 16 | 768 | 4 |
| ViT-L/16 | 300M | 16 | 1024 | 4 |
| ViT-H+/16 | 840M | 16 | 1280 | 4 |
| ViT-7B/16 | 6,716M | 16 | 4096 | 4 |
| ConvNeXt Tiny/Small/Base/Large | 29M/50M/89M/198M | 없음 | | 없음 |

같은 크기로 견주려면 ViT-S/16을 쓴다. DINOv2-small과 차원(384)과 크기(약 21M)가 같다.

## 교체 지점

`net.py`와 transformers의 `modeling_dinov3_vit.py`를 견줘 찾았다. 실행해 보지 않았다.

| 곳 | 지금(DINOv2) | DINOv3에서 |
|---|---|---|
| 모델 이름과 클래스 | `facebook/dinov2-small`, `Dinov2Model`, `Dinov2Config` | `facebook/dinov3-vits16-pretrain-lvd1689m`, `DINOv3ViTModel`, `DINOv3ViTConfig` |
| 블록 목록 | `self.vit.encoder.layer` | `self.vit.model.layer` |
| 위치 정보 | 임베딩 안에서 더한다. 블록은 토큰만 받는다 | 회전 위치 임베딩(RoPE)이다. `pe = self.vit.rotary_emb(x)`를 만들어 블록마다 `blk(t, position_embeddings=pe)`로 넘겨야 한다. `forward`가 블록을 하나씩 직접 부르므로 빠뜨리면 위치 정보 없이 돈다 |
| 마지막 정규화 | `self.vit.layernorm` | `self.vit.norm` |
| 버리는 토큰 | 앞 1개(class 토큰), `[:, 1:]` | 앞 5개(class 1, 레지스터 4), `[:, 5:]`. `self.vit.config.num_register_tokens`로 읽는다 |
| 패치 크기 | `h // 14`, `w // 14` | `h // 16`, `w // 16`. 주석의 "32 x 32 patches of 14 px"도 고친다 |

그대로 두어도 되는 것:

- 임베딩을 고정하는 코드(`self.vit.embeddings.parameters()`)는 이름이 같다.
- 정규화 값. LVD-1689M 모델도 ImageNet 평균과 표준편차를 쓴다(모델 카드 기준, 처리기 설정은 직접 보지 않았다).
- `train.py`와 `dense.py`. `model.vit`의 학습 가능한 파라미터와 나머지를 나눠 학습률을 달리 줄 뿐이다.

정할 것:

- 입력 크기. 448px은 16으로 나눠지지만 패치가 28×28로 줄어 특징 지도가 거칠어진다. 같은 32×32를 쓰려면 512px로 올린다. 계산은 약 1.3배 늘 것으로 본다(추정). 히트맵 크기(`STRIDE`, `HEAT`)는 입력 크기를 따라간다.
- 고정할 블록 수. 4를 그대로 둘지는 시험해서 정한다.
- 판독기 파일에 기반 모델 이름 저장하기. 지금은 이름을 저장하지 않으니 판독 때도 같은 이름이 들어가게 해야 한다. 체크포인트에 `backbone`을 넣고 `read.py`가 그것을 읽게 고치는 것이 안전하다.

## 교체할 때의 순서

1. 사용자가 Hugging Face에서 DINOv3 접근을 신청하고, 이 PC에 로그인 토큰을 둔다. 토큰은 저장소에 두지 않는다.
2. video2rig 클론에서 `net.py`의 위 다섯 곳을 고치고 체크포인트에 기반 모델 이름을 넣는다. 원본 저장소는 AGPL이다. 고친 판은 로컬에서만 쓴다.
3. DINOv2 판독기를 학습한 것과 같은 렌더(포즈 3,000개)와 같은 스텝(9,000)으로 다시 학습한다.
4. 떼어 둔 포즈 오차와, 같은 생성 영상에서 발톱·발등·꼬리 끝의 프레임 간 흔들림을 두 판독기로 견준다.

## 확인하지 못한 것

- DINOv3로 바꾸면 이 드래곤의 판독 오차가 실제로 주는지.
- DINOv3 처리기 설정 파일의 정규화 값.
- Hugging Face 신청 양식의 항목과 승인에 걸리는 시간.
