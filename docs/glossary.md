# 용어집

사용자가 2026-12-05에 이 용어집을 확정했다. 용어를 바꾸면 같은 변경에서 이 문서와 코드를 함께 고친다.

## 쓰는 법

- 코드의 식별자, 게임플레이 태그, 데이터 에셋 이름에는 "코드" 열의 말을 쓴다.
- UI 문구에는 "한국어" 열의 말을 쓴다.
- 문서에서는 코드 용어를 그대로 써도 된다. 한국어로 쓸 때는 "한국어" 열의 말을 쓴다.
- 한국어 열은 소울라이크 장르의 한국어 표기를 따른다. 장르에서 정해진 말이 없으면 한국 커뮤니티가 쓰는 말을 따른다.
- 특정 게임의 고유 명사(지명, 인물, 아이템 고유 이름)는 쓰지 않는다.

수락된 ADR과 닫은 스펙은 쓴 날의 용어를 그대로 둔다. 용어가 바뀌어도 고치지 않는다.

## 근거 열의 뜻

| 근거 | 뜻 |
|---|---|
| 장르 | 소울라이크 장르의 게임이 한국어판에서 쓰는 말 |
| 커뮤니티 | 한국 커뮤니티에서 통용되는 말 |
| 프로젝트 | 이 프로젝트에서 정한 말 |

## 어트리뷰트

| 코드 | 한국어 | 근거 | 뜻 |
|---|---|---|---|
| HP / MaxHP | HP | 장르 | |
| Stamina / MaxStamina | 스태미나 | 장르 | 공격, 구르기, 질주, 가드에 쓴다 |
| FlaskCharges / MaxFlaskCharges | 물약 충전 | 프로젝트 | Flask를 마실 수 있는 남은 횟수와 최대 횟수(4). 다시 서면 가득 찬다 |
| Attack Power | 공격력 | 장르 | 공격이 주는 피해의 기준값. 공용 전투 세트(`UBFCombatAttributeSet`)의 `AttackPower`이고 초기화 이펙트가 정한다. 무기 정의에는 없다 |
| Damage Negation | 경감률 | 장르 | 속성별 피해 감소 비율. 물리와 화염 |

## 행동

| 코드 | 한국어 | 근거 | 뜻 |
|---|---|---|---|
| Light Attack | 약공격 | 커뮤니티 | 3연타 연계 |
| Dodge Roll | 구르기 | 장르 | 입력 방향으로 나간다 |
| Backstep | 백스텝 | 장르 | 방향 입력 없이 구르기 버튼을 눌렀을 때 |
| Sprint | 질주 | 프로젝트 | 구르기 버튼을 길게 누른다. 사용자가 2026-12-06에 "질주"로 정했다 |
| Gait | 걸음새 | 프로젝트 | 걷기, 달리기, 질주의 구분(`EBFLocomotionGait`). 자유 이동에서 입력을 놓은 순간의 속도로 골라 정지 클립과 제동을 정한다 |
| Guard | 가드 | 장르 | 방패로 막는다. HP 대신 스태미나가 깎인다 |
| Guard Break | 가드 브레이크 | 커뮤니티 | 가드 중 스태미나가 바닥나 무방비가 되는 상태 |
| Flask | 물약 | 프로젝트 | 충전식 회복 |
| Chain Drink | 이어 마시기 | 프로젝트 | 마시는 중 정한 구간에 Flask를 다시 눌러 병을 넣지 않고 다음 회복으로 넘어가는 것. 병은 입 근처에 두고 고개로 삼킨다. 구간은 `build_player_flask.py`의 `INPUT_OPEN_SECONDS`부터 `CHAIN_OPEN_SECONDS`까지다 |
| Lock-On | 록온 | 장르 | "록 온"으로 띄우지 않는다. 커뮤니티에서는 "락온"이라고도 한다 |
| Lock-On Reticle | 조준점 | 프로젝트 | 록온한 지점 위에 HUD가 그리는 점. 식별자는 `LockOnReticle`이다 |

## 전투 상태와 판정

| 코드 | 한국어 | 근거 | 뜻 |
|---|---|---|---|
| I-Frames | 무적 시간 | 커뮤니티 | 구르기 중 피해를 받지 않는 구간 |
| Hit Window | 판정 구간 | 프로젝트 | 무기 스윕이 켜져 있는 구간 |
| Hit Detection | 판정 | 프로젝트 | 무기 스윕이 맞은 대상을 찾는 일. 판정 전용 충돌 채널의 이름이 `HitDetection`이다 |
| Shockwave | 충격파 | 프로젝트 | 보스의 큰 동작이 바닥을 칠 때 보이는 몸보다 넓게 맞히는 짧은 판정. 공격 정의의 칸 `Shockwave`(`FBFShockwave`)로 정한다. 일어서 화염구의 착지는 본 도형 하나로 같은 일을 한다 |
| Hit Stop | 히트스톱 | 커뮤니티 | 맞은 순간 공격자와 맞은 쪽의 시간만 잠깐 느려지는 것. 전역 시간은 그대로다 |
| Turn Window | 방향 보정 구간 | 프로젝트 | 공격 선딜레이 중 몸이 입력 방향이나 록온 대상 쪽으로 도는 구간. 끝나면 방향이 고정된다 |
| Cancel Window | 캔슬 타이밍 | 커뮤니티 | 다음 행동으로 넘어갈 수 있는 구간 |
| Input Buffer | 선입력 | 커뮤니티 | 구간이 열리기 전에 들어온 입력을 보관했다가 실행하는 것. 보관하는 곳은 선입력 버퍼라고 한다 |
| Input Window | 입력 접수 구간 | 프로젝트 | 이 구간 안에 누른 입력은 유효 시간으로 만료하지 않고 그 입력의 캔슬 타이밍까지 보관된다. 공격 몽타주의 회피 입력 접수 구간이 그 예다 |
| Montage Window | 몽타주 구간 | 프로젝트 | 몽타주의 구간 노티파이가 연 구간. ASC가 몽타주 인스턴스마다 기록한다. 몽타주 어빌리티는 재생 태스크 `UBFAbilityTask_PlayMontageWithWindows`로 재생한다. 태스크는 시작 위치의 구간을 열고, 없어질 때 그 인스턴스의 구간을 닫는다 |
| Windup | 선딜레이 | 커뮤니티 | 공격의 판정 전 구간. 플레이어 공격과 보스 공격에 모두 쓴다 |
| Telegraph | 예고 | 커뮤니티 | 보스 공격의 선딜레이가 플레이어에게 공격을 알리는 것 |
| Recovery | 후딜레이 | 커뮤니티 | 공격 뒤 무방비 구간 |
| Hit Reaction | 피격 반응 | 프로젝트 | 플레이어가 피해를 받아 피격 등급과 맞은 방향에 맞는 동작을 하는 것(`UBFHitReactionAbility`) |
| Hit Grade | 피격 등급 | 프로젝트 | 공격 정의가 정하는 맞은 쪽의 동작 크기. 경직, 넘어짐, 날려감, 쓰러짐 넷이다(`EBFHitGrade`) |
| Attack Contact | 공격의 닿는 방식 | 프로젝트 | 공격 정의의 칸 `Contact`(`EBFAttackContact`). 벤다(Slash)와 친다(Strike) 둘이다. 플레이어의 약공격과 드래곤의 할퀴기가 벤다. 벤 적중은 베는 소리를 낸다 |
| Hit Direction | 피격 방향 | 프로젝트 | 플레이어 정면 기준으로 공격이 온 쪽. 앞, 뒤, 왼쪽, 오른쪽 넷이다(`EBFHitDirection`). 몽타주 이름의 `F/B/L/R`도 공격이 온 쪽이다 |
| Respawn | 다시 서기 | 프로젝트 | 죽은 플레이어가 재도전 때 시작 지점에서 HP, Stamina, Flask 충전이 가득 찬 채 되살아나는 것. 레벨을 다시 열지 않는다. 재도전 흐름은 game-rules의 "사망과 재도전"이 정한다 |
| `UBFFightFlowSubsystem` | 전투 흐름 관리자 | 프로젝트 | 드래곤의 처치를 받고, 메뉴의 `Restart`를 받아 재도전을 시작하는 월드 서브시스템. 한 호출에서 플레이어를 다시 세우고 보스를 초기화한다. 재도전 횟수를 센다([ADR 0030](developing/decisions/0030-retry-resets-player-and-boss-in-place.md)) |
| Delayed Fill | 지연 표시 | 프로젝트 | HP 막대와 Stamina 막대에서 줄어든 값을 잠깐 남겼다가 따라오게 그리는 뒤쪽 채움 |
| Stagger | 경직 | 커뮤니티 | 피격 등급 1. 맞은 방향의 피격 동작(`AM_Player_HitReact_F/B/L/R`) |
| SmallBlow | 넘어짐 | 프로젝트 | 피격 등급 2. 공격자를 보도록 돌아선 뒤 뒤로 밀리며 엎어지고 일어난다(`AM_Player_SmallBlow`). 이름은 사용자가 2026-12-11에 확정했다 |
| LargeBlow | 날려감 | 프로젝트 | 피격 등급 3. 맞은 반대쪽으로 멀리 날아가 엎어지고 일어난다(`AM_Player_LargeBlow_F/B/L/R`). 이름은 사용자가 2026-12-11에 확정했다 |
| Faceplant | 쓰러짐 | 프로젝트 | 피격 등급 4. 제자리에서 엎어지고 일어난다(`AM_Player_Faceplant`). 이름은 사용자가 2026-12-11에 확정했다 |
| Roar | 포효 | 커뮤니티 | 가까운 플레이어를 충격파로 날려 쓰러뜨리는 보스 패턴. 피해가 있다. 피해가 없는 포효 동작은 연출이고 이 용어로 부르지 않는다 |
| RearingRoar | 일어서 포효 | 프로젝트 | 드래곤 클립 `Skill1`. 뒷발로 일어서 날개를 펴고 포효한다. 앞발은 착지만 한다. 피해 있는 `Roar` 패턴의 동작 재료다 |
| RightClawSwipe | 오른 앞발 할퀴기 | 프로젝트 | 드래곤 클립 `Skill2_1_Single`. 몸을 비틀며 오른 앞발로 앞을 할퀴고 대기로 돌아온다. 반전판은 `LeftClawSwipe`다. 이 클립의 사본으로 만든 드래곤의 앞 패턴 이름이기도 하다(`DA_Dragon_Attack_RightClawSwipe`) |
| LeftClawSwipe | 왼 앞발 할퀴기 | 프로젝트 | 드래곤 클립 `AS_Dragon_LeftClawSwipe`. `RightClawSwipe`의 몸을 좌우로 반전하고 처음과 끝을 `BattleReady`에 이은 생성 클립이다(Blender v15a, 2026-12-18). 같은 이름의 앞 패턴이 있다(`DA_Dragon_Attack_LeftClawSwipe`) |
| TurnLeftClawSwipe | 왼쪽으로 돌며 할퀴기 | 프로젝트 | 드래곤이 왼쪽으로 135° 돌면서 오른 앞발로 왼쪽 옆의 플레이어를 할퀴는 패턴(`DA_Dragon_Attack_TurnLeftClawSwipe`). 이름의 `Left`는 도는 방향이다. 클립은 생성물 v16이다. 오른쪽과 함께 "몸 돌리며 할퀴기"라고 부른다 |
| TurnRightClawSwipe | 오른쪽으로 돌며 할퀴기 | 프로젝트 | 드래곤이 오른쪽으로 135° 돌면서 왼 앞발로 오른쪽 옆의 플레이어를 할퀴는 패턴(`DA_Dragon_Attack_TurnRightClawSwipe`). 이름의 `Right`는 도는 방향이다. 클립은 생성물 v8이다 |
| RightClawAndBiteCombo | 할퀴고 물기 연계 | 프로젝트 | 드래곤 클립 `Skill2_1_Combo`(`_1`, 오른 앞발 할퀴기)와 `Skill2_2`(`_2`, 뻗어 물기)로 된 연계. 연계 클립은 `_1`, `_2`로 번호를 붙인다. `_2`는 `_1`의 끝 자세에서만 시작한다 |
| RightClawSlam | 오른 앞발 내려찍기 | 프로젝트 | 드래곤 클립 `Skill4`. 가슴을 들고 몸을 틀며 오른 앞발로 강하게 내려찍는다. 반전판은 `LeftClawSlam`이다. "휩쓸기"라고 부르지 않는다. 이 클립의 사본으로 만든 드래곤의 앞 패턴 이름이기도 하다(`DA_Dragon_Attack_RightClawSlam`) |
| LeftClawSlam | 왼 앞발 내려찍기 | 프로젝트 | 드래곤 클립 `AS_Dragon_LeftClawSlam`. `RightClawSlam`의 몸을 좌우로 반전하고 처음과 끝을 `BattleReady`에 이은 생성 클립이다(Blender v4, 2026-12-18). 같은 이름의 앞 패턴이 있다(`DA_Dragon_Attack_LeftClawSlam`) |
| RearingFireballs | 일어서 화염구 | 프로젝트 | 드래곤 클립 `Skill7` 묶음(Start, Loop, End). 뒷발로 선 채 날개를 치며 화염구를 낸다 |
| FlameSweep | 화염 훑기 | 프로젝트 | 드래곤 클립 `Skill9`. 물러난 뒤 머리를 낮게 두고 부채꼴로 화염을 훑는다. 이 클립으로 만든 패턴의 이름이기도 하다(`DA_Dragon_Attack_FlameSweep`) |
| LineBreath | 직선 화염 브레스 | 프로젝트 | 드래곤 클립 `Skill10` 묶음(Start, Loop, End). 낮게 웅크려 정면으로 뿜는다. End의 포효는 마무리 연출이다 |
| BackJumpBreath | 백점프 브레스 | 프로젝트 | 드래곤이 곧게 뒤로 뛰면서 떠난 자리를 부채꼴 불로 훑는 패턴(`DA_Dragon_Attack_BackJumpBreath`). 클립은 생성물 v11이다. 트리에는 정면을 맡는 상태 `BackJumpBreath`와 배 밑을 맡는 상태 `BackJumpBreathBelly`가 있다 |
| DiveSlam | 고속 낙하 | 프로젝트 | 드래곤이 뒤로 30m 뛰어 떠오른 다음 플레이어 자리로 내리꽂으며 몸으로 쓸고 가는 패턴(`DA_Dragon_Attack_DiveSlam`). 클립은 생성물 v10의 세 토막(Start, Loop, End)이다. 트리에는 정면을 맡는 상태 `DiveSlam`과 배 밑을 맡는 상태 `DiveSlamBelly`가 있다 |
| RushCombo | 돌진 연속 공격 | 프로젝트 | 드래곤이 멀리 있는 플레이어에게 뛰어들며 앞발로 세 번 할퀴고 180° 돌아서는 패턴(`DA_Dragon_Attack_RushCombo`). 1타와 3타는 오른발, 2타는 왼발이다. 클립은 생성물 v11A다 |
| FlyingRoar | 날아올라 포효 | 프로젝트 | 드래곤 클립 `Skill11`. 날아올라 체공하고 제자리에 내려앉는다. 포효 효과와 마법 효과를 가지는 기술의 동작이다 |
| Battle | 전투 | 프로젝트 | 보스 StateTree의 상위 상태. 깨어난 뒤 죽을 때까지 패턴을 고른다 |
| Encounter | 조우 | 프로젝트 | 전투(`Battle`) 앞의 구간. 상위 상태 `Dormant`와 `Awaken`이 맡는다. 맵을 연 뒤 첫 만남에는 인트로가 나온다 |
| Intro | 인트로 | 커뮤니티 | 드래곤을 처음 만날 때 나오는 짧은 컷신. `UBFIntroSubsystem`이 맡는다. 재도전에는 나오지 않는다 |
| Take | 시안 | 프로젝트 | 인트로를 찍는 카메라 구성. 시퀀스 하나와 같다(`DA_Dragon_Intro`의 `Take`) |

## 보스

| 코드 | 한국어 | 근거 | 뜻 |
|---|---|---|---|
| Pattern | 패턴 | 커뮤니티 | 보스가 고르는 공격 한 가지. 보스 StateTree의 `Attack` 아래에 패턴마다 상태가 하나 있다. 그 밖의 상태가 더 있는 패턴은 셋이다. 포효는 `RoarWhenIdle`이, 백점프 브레스와 고속 낙하는 배 밑의 상태(`BackJumpBreathBelly`, `DiveSlamBelly`)와 `Relocate` 아래의 상태 둘씩이 더 있다. 거리, 각도, 쿨다운, 머무른 시간이 맞는 패턴 가운데 가중치에 따라 무작위로 고른다 |
| Dormant | 대기 | 프로젝트 | 조우의 첫 상위 상태. 드래곤이 똬리를 튼 채 숨 쉰다(클립 `Stand`). 피해를 받는다 |
| Awaken | 깨어남 | 프로젝트 | 드래곤이 일어나 포효하는 상위 상태(클립 `Equip`). 이 포효는 연출이고 `Roar` 패턴이 아니다. 끝나면 `Roar`의 쿨다운, `NoAttack`의 시간, `Relocate`의 시간이 걸린다 |
| Awaken Distance | 깨어나는 거리 | 프로젝트 | 대상이 이 거리 안에 들면 인트로가 시작된다. 인트로가 없거나 끝났으면 바로 `Dormant`에서 `Awaken`으로 간다. `DA_Dragon_Combat`의 `AwakenDistance`다 |
| Arena | 아레나 | 프로젝트 | 드래곤과 싸우는 맵(`Maps/Arena`) |
| TailSwipeDouble | 이중 꼬리 휘두르기 | 프로젝트 | 드래곤이 꼬리를 두 번 휘두르며 돌아서는 뒤 공격 패턴(`DA_Dragon_Attack_TailSwipeDouble`). 클립은 생성물 v35다(v30 b의 둘째 타 도약을 새로 만들고, 첫 타의 뒷발과 꼬리 뿌리를 고친 판) |
| Bone Shape | 본 도형 | 프로젝트 | 보스 판정에 쓰는 본에 붙은 캡슐이나 구(`FBFBoneSweepShape`) |
| Attack Tracking | 추적 | 프로젝트 | 보스가 공격 준비 중에 대상 쪽으로 도는 것 |
| Turn Curve | 회전 곡선 | 프로젝트 | 추적하는 동안 언제 많이 돌지 정하는 곡선. 앞발을 옮기는 동안 몰아서 돌고 발을 딛는 동안은 거의 돌지 않게 한다. 도는 각도의 상한은 바꾸지 않는다. 공격 정의 칸 `TrackingCurve`다 |
| Facing Lock | 방향 고정 | 프로젝트 | 판정 직전부터 보스가 더 돌지 않는 것. 플레이어의 Turn Window가 끝난 뒤와 같은 뜻이다 |
| Approach | 접근 | 프로젝트 | 패턴이 닿는 거리까지 걷는 StateTree 상태 |
| Relocate | 자리 옮기기 | 프로젝트 | 한자리에 오래 머문 보스가 다른 자리로 가는 StateTree 상태. 뒤로 뛰는 패턴을 쓸 수 있으면 그것으로, 아니면 걸어서(`RelocateWalk`) 간다 |
| Stay | 머문 시간 | 프로젝트 | 보스 자신이 한자리에 있은 시간(`StaySeconds`). 대상의 시간인 Dwell과 다르다 |
| Recover | 회복 | 프로젝트 | 패턴이 끝난 뒤 정해진 범위에서 굴린 시간만큼 서 있는 StateTree 상태. 패턴 상태의 완료 전이로만 든다 |
| Tag Cooldown | 태그 쿨다운 | 프로젝트 | 쿨다운을 정한 시간만큼 붙는 태그(`Cooldown.Dragon.<패턴>`)로 나타내는 방식. 패턴 상태가 끝날 때 걸고 진입 조건이 본다. 이름은 엔진 노드 `Set Tag Cooldown`을 따른다. 패턴의 쿨다운이 아닌 태그가 셋 있다. `Cooldown.Dragon.NoAttack`은 마지막 공격 뒤의 시간, `Cooldown.Dragon.Relocate`는 깨어난 뒤 아직 자리를 옮기지 않는 시간, `Cooldown.Dragon.BackJumpBreath`는 마지막 백점프가 불이었다는 기억이다 |
| Dwell | 머무른 시간 | 프로젝트 | 대상이 정한 거리 안에 이어서 있은 시간. 전역 태스크 `Boss Target Info`가 거리마다 센다(`DwellDistances`, `DwellSeconds`). 거리를 나가면 0부터 다시 센다. 패턴 상태의 진입 조건이 하한을 본다 |
| Hit Tracking | 판정 중 추적 | 프로젝트 | 방향 고정 뒤에도 보스가 정한 속도로 대상을 따라 도는 것. 공격 정의 칸 `HitTrackingRate`다. 0이면 방향 고정이 그대로다 |
| Window Shapes | 구간별 도형 | 프로젝트 | 판정 구간마다 따로 쓰는 본 도형 목록(`WindowShapes`). 비어 있는 구간은 공격의 `Shapes`를 쓴다 |
| Optional Link | 선택 연결 | 프로젝트 | 몽타주가 정한 확률로 한 구간 끝에서 다른 구간으로 건너뛰는 것(`OptionalLinkFrom`, `OptionalLinkTo`, `OptionalLinkChance`). 발동마다 보스 공격 어빌리티가 한 번 굴린다. 일어서 화염구의 2발과 3발이 이것이다 |
| Follow-through | 종료 자세 | 커뮤니티 | 마지막 판정 뒤 공격 자세가 남는 구간. 공격 정의 칸 `FollowThroughEnd`가 그 끝이다. 선딜레이 규칙의 하한은 170ms다 |
| Boss Projectile | 날아가는 판정 | 프로젝트 | 보스 몸에서 나가 정한 길을 따라 나는 판정 구(`UBFBossProjectileDefinition`, `UBFBossProjectileComponent`). 직선(`Straight`, 브레스의 커지는 구와 닿으면 터지는 화염구)과 포물선(`Lob`) 두 가지다. 한 발동 안에서 한 대상은 `MinHitInterval`보다 자주 맞지 않는다 |

## 게임플레이 태그

태그의 뿌리와 짓는 규칙은 [overview.md](architecture/overview.md)의 "게임플레이 태그"에 있다. 이 표는 선언된 입력 태그와 상태 태그의 뜻이다.

| 태그 | 뜻 |
|---|---|
| `InputTag.Move` | 이동 축 입력. 캐릭터가 직접 받는다 |
| `InputTag.Look.Stick` | 게임패드 스틱의 시점 입력. 초당 회전 속도로 쓴다 |
| `InputTag.Look.Mouse` | 마우스의 시점 입력. 이동량으로 쓴다 |
| `InputTag.LockOn` | 록온 켜고 끄기 |
| `InputTag.Walk` | 키보드 걷기 키(왼쪽 Alt). 누르는 동안 걷기 속도로 움직인다. 캐릭터가 직접 받는다 |
| `InputTag.Dodge` | 구르기 버튼. 캐릭터가 누른 길이를 판정해 아래 셋 중 하나로 바꾼다 |
| `InputTag.Dodge.DodgeRoll` | 이동 입력이 있을 때 짧게 놓음. 구르기를 발동한다 |
| `InputTag.Dodge.Backstep` | 이동 입력이 없을 때 짧게 놓음. 백스텝을 발동한다 |
| `InputTag.Dodge.Sprint` | 이동 중 길게 누름. 누르는 동안 질주한다 |
| `InputTag.Attack.Light` | 약공격 버튼(`IA_AttackLight`). 선입력 버퍼를 거쳐 약공격을 발동한다 |
| `InputTag.Guard` | 가드 버튼(`IA_Guard`, 게임패드 LB와 마우스 오른쪽 버튼). 누르는 동안 가드한다. 선입력 버퍼에 보관하지 않는다 |
| `InputTag.Flask` | Flask 버튼(`IA_Flask`, R과 게임패드 X, 키는 `Gamepad_FaceButton_Left`). 선입력 버퍼를 거쳐 Flask를 발동하고, 마시는 중에는 이어 마시기를 예약한다 |
| `InputTag.Pause` | 일시 정지 버튼(`IA_Pause`, Esc와 게임패드 Menu, 키는 `Gamepad_Special_Right`). 싸움 중 게임 HUD가 받아 일시 정지 메뉴를 연다. 메뉴가 열린 동안은 CommonUI UI 액션 `UI.Action.Pause`가 같은 키를 받아, 키를 뗄 때 닫는다 |
| `UI.Action.Pause` | 일시 정지 메뉴와 조작 안내를 닫는 CommonUI UI 액션. 키는 `IA_Pause`와 같다(Esc, `Gamepad_Special_Right`). 키를 누를 때 준비하고 뗄 때 닫는다. 포커스가 메뉴 밖에 있어도 받는다 |
| `UI.Action.Back` | 조작 안내에서 일시 정지 메뉴로 돌아가는 CommonUI UI 액션(게임패드 B, `Gamepad_FaceButton_Right`). 일시 정지 메뉴에서는 메뉴를 닫는다 |
| `State.Sprint` | 질주 중 |
| `State.LockOn` | 록온 중 |
| `State.Dodge` | 구르기나 백스텝 몽타주가 재생 중 |
| `State.IFrames` | 무적 시간. 피해를 받지 않는다 |
| `State.StaminaRegenDelay` | 스태미나 회복을 기다리는 중. 스태미나를 쓴 뒤, 그리고 공격·구르기·백스텝·가드 피격이 진행되는 동안과 끝난 뒤의 회복 지연 동안 붙는다 |
| `State.Attack` | 공격 어빌리티가 진행 중. 공격, 회피, Flask 입력을 선입력 버퍼에 보관하게 한다 |
| `State.CancelWindow.Attack` | 다음 공격의 캔슬 타이밍. 보관된 공격 입력이 실행된다 |
| `State.CancelWindow.Dodge` | 회피(구르기와 백스텝)의 캔슬 타이밍. 보관된 회피 입력이 실행된다 |
| `State.CancelWindow.Move` | 이동의 캔슬 타이밍. 이동 입력이 있으면 진행 중인 동작이 끝난다 |
| `State.CancelWindow.Guard` | 가드의 캔슬 타이밍. 가드를 누르고 있으면 진행 중인 동작이 끝나고 가드로 넘어간다. 공격, 구르기, 백스텝 몽타주에서 이동 캔슬 타이밍과 같은 시각에 열린다 |
| `State.CancelWindow.Flask` | Flask의 캔슬 타이밍. 공격, 구르기, 백스텝 몽타주에서는 이동 캔슬 타이밍과 같은 구간이고 보관된 Flask 입력이 실행된다. Flask 몽타주에서는 병을 넣은 뒤(2.15초~끝)에 열리고, 보관된 Flask 누름이 새로 마시기로 실행된다. 이어 마시기는 이 구간이 아니라 노티파이 `FlaskChainOpen`(1.75초)에서 일어난다 |
| `State.InputWindow.Flask` | Flask 몽타주의 Flask 입력 접수 구간(0.60~2.15초). 이 구간 안에 누른 Flask는 만료하지 않는다. 1.75초 전에 보관된 누름은 노티파이 `FlaskChainOpen`에서 이어 마시고, 그 뒤의 누름은 2.15초에 `State.CancelWindow.Flask`가 열릴 때 새로 마신다 |
| `State.InputWindow.Dodge` | 공격, 구르기, 백스텝, 피격 몽타주의 회피 입력 접수 구간(Input Window). 이 구간 안에 누른 구르기와 백스텝은 그 동작이 진행되는 동안 유효 시간으로 만료하지 않고 회피 캔슬 타이밍에 실행된다 |
| `State.HitWindow` | Hit Window(판정 구간). 무기 스윕이 켜져 있다 |
| `State.TurnWindow` | 방향 보정 구간(Turn Window). 몸이 이동 입력이나 록온 대상 쪽으로 공격 회전 속도로 돈다 |
| `State.HitReact` | 피격 반응 중. 공격, 구르기, 백스텝, 질주는 피격 몽타주의 자기 캔슬 타이밍이 열려야 시작한다 |
| `State.Dead` | 죽은 상태. 어빌리티가 발동하지 않고 입력 태그를 버리며 맞아도 반응하지 않는다. 다시 설 때 빠진다 |
| `State.Guard` | 가드 중. 정면 가드 범위에서 온 적중을 막는다. 스태미나 회복이 느린 회복 이펙트로 바뀐다 |
| `State.GuardHit` | 가드 피격(막은 적중의 동작) 중. 가드는 유지되고 스태미나가 회복되지 않는다 |
| `State.GuardBreak` | Guard Break 중. 구르기와 백스텝은 Guard Break 몽타주의 회피 캔슬 타이밍에, 나머지 행동은 몽타주가 끝나야 시작한다. 회복 지연은 Guard Break를 낸 적중부터 세고, 지연이 끝나면 이 상태에서도 스태미나가 회복된다 |
| `State.Recovering` | Flask를 마시는 중(회복 중). 걷기 속도로 움직이고 질주는 이동 캔슬 타이밍 전까지 나가지 않는다. |
| `State.WeaponHidden` | 검 메시가 숨는 구간. Flask 몽타주의 0~2.15초다. 소켓과 판정 구성은 그대로다 |
| `State.FlaskVisible` | 오른손의 Flask 병 메시가 보이는 구간. Flask 몽타주의 0.27~2.15초다. 검 구간과 따로 조정한다 |
| `Ability.Player.Reaction.HitReact` | 플레이어 피격 반응 어빌리티. 구르기, 백스텝, 공격, 이동 캔슬이 이 태그로 취소한다 |
| `Ability.Player.Reaction.Death` | 플레이어 사망 어빌리티. 다시 설 때까지 켜져 있다 |
| `Ability.Player.Guard` | 플레이어 가드 어빌리티들. 공격, 구르기, 백스텝, 피격 반응, Guard Break, 사망이 이 태그로 취소한다 |
| `Ability.Player.Guard.Shield` | 방패 가드 어빌리티(`UBFGuardAbility`). 가드 버튼을 누르는 동안 켜져 있다 |
| `Ability.Player.Reaction.GuardHit` | 가드 피격 어빌리티(`UBFGuardHitAbility`). 공격 정의의 가드 피격 값(작음, 큼)으로 몽타주를 고른다 |
| `Ability.Player.Reaction.GuardBreak` | Guard Break 어빌리티(`UBFGuardBreakAbility`) |
| `Ability.Player.Recover` | 플레이어 회복 어빌리티들. 이동 캔슬이 이 태그로 취소한다. 구르기와 백스텝, 가드, 약공격, 피격 반응, 사망 어빌리티도 시작할 때 이 태그로 취소한다 |
| `Ability.Player.Recover.Flask` | Flask 어빌리티(`UBFFlaskAbility`) |
| `Event.Hit` | 판정 구간의 스윕이 액터 하나를 맞힐 때마다 공격자에게 보내는 이벤트 |
| `Hit.Shockwave` | 몸이 아니라 공격의 충격파가 맞힌 `Event.Hit`의 Instigator 태그. 보스 공격 어빌리티가 가드의 방향을 따지지 않는 적중을 고를 때 본다 |
| `Event.Damaged` | 이펙트가 HP를 줄이고 0보다 크게 남겼을 때 맞은 액터에게 보내는 이벤트. Instigator는 공격자, 크기는 피해량이다. 피격 반응을 발동한다 |
| `Event.Death` | 이펙트가 HP를 0으로 만들었을 때 맞은 액터에게 보내는 이벤트. 사망 어빌리티를 발동한다 |
| `Event.GuardHit` | 막은 적중이 스태미나를 0보다 크게 남겼을 때 맞은 액터에게 보내는 이벤트. Instigator는 공격자, OptionalObject는 공격 정의다. 가드 피격 어빌리티를 발동한다 |
| `Event.GuardBreak` | 막은 적중으로 스태미나가 0 이하가 되거나 이미 0 이하일 때 맞은 액터에게 보내는 이벤트. Guard Break 어빌리티를 발동한다 |
| `Damage.Fire` | 화염 공격의 데미지 이펙트 스펙에 붙는 동적 태그. 실행 계산이 물리 대신 화염 경감률(`DamageNegationFire`)과 화염 가드 경감률(`GuardedDamageNegationFire`)을 쓴다 |
| `Damage.Guarded` | 맞은 쪽이 막은 적중의 데미지 이펙트 스펙에 붙는 동적 태그. 실행 계산이 가드 경감률을 적용하고 맞은 쪽은 `Event.Damaged`를 보내지 않는다 |
| `SetByCaller.AttackMultiplier` | 데미지 이펙트에 넘기는 공격 배율. 공격 정의의 값이다 |
| `SetByCaller.StaminaCost` | 비용 이펙트에 넘기는 Stamina 변화량(음수). 공격 비용에서는 공격 정의의 Stamina 소모, 가드 소모(`GE_Player_GuardCost`)에서는 막은 적중이 깎는 양이다 |
| `GameplayCue.HitStop` | 히트스톱 큐. 대상의 시간 배율을 무게별 길이만큼 낮추고 맞은 쪽의 메시를 흔든다 |
| `GameplayCue.Hit.Slash` | 베는 적중 큐. 베는 공격이 막히지 않고 HP를 깎으면 맞은 쪽에서 적중마다 한 번 실행한다. 때린 쪽이 누구든 같은 큐를 쓴다. 맞은 자리와 `FHitResult`를 넘긴다. 그 자리에서 베는 소리, 타격 이펙트, 핏줄기를 낸다 |
| `GameplayCue.Hit.Fire` | 불에 맞은 적중 큐. 화염 공격이 막히지 않고 HP를 깎으면 맞은 쪽에서 적중마다 한 번 실행한다. 몸에 붙은 불꽃과 불에 맞는 소리를 낸다. 목소리는 `GameplayCue.Player.Hit.Fire.<등급>`이 낸다 |
| `GameplayCue.Player.Death.Dissolve` | 사망 디졸브 큐. 사망 어빌리티가 몸이 멈추고 누운 시간이 지난 뒤 더하고 끝날 때 지운다. 대상의 모든 메시 슬롯을 디졸브판 머티리얼로 바꿔 재로 빠지게 하고 재 입자를 낸다. 지우면 원래 머티리얼로 돌아간다 |
| `GameplayCue.Player.Footstep` | 플레이어 발 디딤 큐. 발 디딤 노티파이가 바닥을 트레이스하고 로컬로 실행한다. 표면과 세기로 칸을 골라 발 디딤 층과 갑옷 층 소리를 내고 먼지 데이터 채널에 쓴다 |
| `GameplayCue.Player.Swing.Light1`~`3` | 플레이어 약공격 1~3타의 휘두름 큐. 몽타주의 노티파이가 칼날이 가장 빠르게 도는 구간의 시작에서 한 번 실행한다. `weapon_r` 소켓에 휘두름 소리를 붙여 낸다 |
| `GameplayCue.Dragon.Roar` | 드래곤 포효 큐. 포효 순간에 한 번 실행한다. 포효 VFX와 SFX를 붙일 자리다. |
| `GameplayCue.Dragon.Breath` | 직선 화염 브레스의 불줄기와 소리 큐. 뿜는 동안 켜져 있고, 꺼질 때 불이 끊기는 소리를 낸다. 목 안쪽에서 `Head` 본에 붙는다 |
| `GameplayCue.Dragon.FlameSweep` | 화염 훑기의 불줄기와 소리 큐. 뿜는 동안 켜져 있고, 꺼질 때 불이 끊기는 소리를 낸다. `Head` 본에 붙는다. 시작점과 방향은 큐 에셋이 준다 |
| `GameplayCue.Dragon.BackJumpBreath` | 백점프 브레스의 불줄기와 소리 큐. 뿜는 동안 켜져 있고, 꺼질 때 불이 끊기는 소리를 낸다. 목 안쪽에서 `Head` 본에 붙는다. 불줄기 일곱을 부채꼴로 낸다 |
| `GameplayCue.Dragon.DiveSlam` | 고속 낙하가 땅에 부딪힐 때의 먼지, 화면 흔들림, 소리 큐. 부딪힌 때부터 미끄러져 멈출 때까지 켜져 있고 `Root` 본에 붙는다. 퍼지는 먼지의 폭은 충격파의 폭과 같고, 미끄러질 때의 먼지의 폭은 몸 판정의 폭과 같다 |
| `GameplayCue.Dragon.ClawSlam` | 앞발 내려찍기의 첫 타가 땅에 닿을 때의 먼지, 화면 흔들림, 소리 큐. 치는 앞발 아래의 바닥에서 한 번 실행한다 |
| `GameplayCue.Dragon.ClawSlamPress` | 앞발 내려찍기의 둘째 타가 땅을 누를 때의 먼지, 화면 흔들림, 소리 큐. 누르는 앞발 아래의 바닥에서 한 번 실행한다. 먼지가 맞는 넓이를 채운다 |
| `GameplayCue.Dragon.Footfall.Heavy` | 드래곤의 발이 세게 땅을 디디거나 박찰 때의 먼지와 발소리 큐. 발 하나에 하나씩, 그 발 아래의 바닥에서 한 번 실행한다. 맞는 넓이를 뜻하지 않는다 |
| `GameplayCue.Dragon.Footfall.Light` | 드래곤이 걷거나 걷기를 멈출 때, 제자리에서 돌 때, 자세를 바꾸려고 발을 옮길 때 발마다 나는 옅은 먼지와 발소리 큐. 발 하나에 하나씩, 그 발 아래의 바닥에서 한 번 실행한다 |
| `GameplayCue.Dragon.Footfall.Awaken` | 깨어난 드래곤이 일어서며 발을 디딜 때의 먼지와 발소리 큐. 먼지는 `Light`와 같고, 소리는 인트로의 먼 카메라에서 들리도록 크다. 발 하나에 하나씩, 그 발 아래의 바닥에서 한 번 실행한다 |
| `GameplayCue.Dragon.Swing.ForeLeft`, `ForeRight` | 드래곤의 왼 앞발과 오른 앞발이 할퀼 때의 바람 소리 큐. 소리가 나는 동안 켜져 있고 그 앞발을 따라간다. 앞발이 가장 빠른 때에 가장 크다 |
| `GameplayCue.Dragon.Swing.Tail` | 이중 꼬리 휘두르기 첫 타의 바람 소리 큐. 소리가 나는 동안 켜져 있고 꼬리를 따라간다 |
| `GameplayCue.Dragon.Swing.TailSweep` | 이중 꼬리 휘두르기 둘째 타의 소리 큐. 바람 소리에 꼬리가 바닥을 끄는 소리가 이어진다. 소리가 나는 동안 켜져 있고 꼬리를 따라간다 |
| `GameplayCue.Dragon.Bite` | 물기 소리 큐. 맞지 않아도 난다. 턱이 닫힐 때 깨무는 소리가 난다 |
| `GameplayCue.Dragon.Voice.Idle.*` | 드래곤이 공격하지 않을 때 내는 그르렁과 숨소리 큐. 변주마다 하나다. 소리가 나는 동안 켜져 있고 머리를 따라간다 |
| `GameplayCue.Dragon.Voice.Sleep.Inhale`, `Exhale` | 잠자는 드래곤의 들숨과 날숨 소리 큐. 가슴이 오르는 동안과 내려가는 동안에 맞춰 켜져 있다 |
| `GameplayCue.Dragon.Voice.Brace` | 드래곤이 직선 브레스의 자세를 잡으며 내는 낮은 으르렁 큐. 불이 나오기 전에 끝난다 |
| `GameplayCue.Dragon.TakeOff` | 백점프와 고속 낙하에서 드래곤이 땅을 차고 뛰어오를 때의 소리 큐. 뒷발이 땅을 떠나는 때에 가장 크다 |
| `GameplayCue.Dragon.RearUp` | 화염구를 쏘려고 일어서며 앞발이 땅에서 떨어질 때의 소리 큐. 먼저 떨어지는 앞발의 때에 가장 크다 |
| `GameplayCue.Dragon.AwakenRearUp` | 깨어난 드래곤이 포효하려고 일어서며 앞발이 땅에서 떨어질 때의 소리 큐. 먼저 떨어지는 앞발의 때에 가장 크다 |
| `GameplayCue.Dragon.Wing.Beat` | 드래곤이 날개를 내려치는 소리 큐. 화염구를 쏘기 직전의 날갯짓과 고속 낙하의 공중 날갯짓에 하나씩 난다. 날개가 가장 빨리 내려가는 때에 가장 크다 |
| `GameplayCue.Dragon.Wing.Open` | 화염구를 쏘려고 일어서며 날개를 펼치는 소리 큐. `Wing.Beat`보다 7dB 작고 낮다 |
| `GameplayCue.Dragon.DeathFall` | 죽는 드래곤의 몸이 바닥에 떨어지는 소리와 먼지의 큐. 가슴이 닿기 직전에 한 번 실행한다. 몸통의 충격 뒤에 목과 머리의 충격이 이어진다 |
| `GameplayCue.Dragon.Voice.Roar.Battle`, `Awaken`, `Rearing`, `AfterBreath`, `BeforeSweep` | 드래곤의 포효 소리 큐. 차례대로 전투 포효, 깨어나는 포효, 화염구 전, 직선 브레스 뒤, 화염 훑기 앞이다. 턱이 벌어져 있는 동안 켜져 있고, 화염 훑기 앞의 것은 저절로 잦아들 때까지 켜져 있다. 다른 목소리를 끊고, 사망 비명에만 끊긴다 |
| `GameplayCue.Dragon.Voice.Breath`, `Fireball` | 불을 뿜기 시작할 때와 화염구를 한 발 쏠 때의 목소리 큐. 바로 앞의 변주를 피해서 고른다 |
| `GameplayCue.Dragon.Voice.Windup`, `Strike`, `Rush`, `Dive`, `Death` | 드래곤의 목소리 큐. 차례대로 준비 으르렁, 때리는 외침, 돌진의 큰 외침, 고속 낙하의 큰 외침, 사망 비명이다. 몽타주가 켜고 머리를 따라간다. 한 번에 하나만 들린다 |
| `GameplayCue.Dragon.RushCombo` | 돌진 연속 공격의 시작을 알리는 짧은 불과 소리 큐. 입을 벌리고 있는 동안 켜져 있고, 꺼질 때 불이 끊기는 소리를 낸다. 목 안쪽에서 `Head` 본에 붙는다. 피해는 없다 |
| `GameplayCue.Dragon.Fireball` | 날아가는 화염구의 불덩이와 소리 큐. 화염구 하나에 하나씩, 날아가는 동안 켜져 있고 불덩이를 따라간다 |
| `GameplayCue.Dragon.FireballLaunch` | 화염구가 입을 떠날 때 입 둘레로 터지는 불과 소리 큐. 쏠 때마다 한 번 실행한다. 화염구가 나간 자리에서 시작해 `Jaw` 본을 따라간다 |
| `GameplayCue.Dragon.FireballExplosion` | 화염구 착탄 폭발, 화면 흔들림, 소리 큐. 대상이나 월드의 물체(땅, 바위)에 닿는 순간 한 번 실행한다 |
| `GameplayCue.Dragon.RearingFireballsLanding` | 일어서 화염구 끝에 앞발로 내려 짚을 때의 땅 먼지, 화면 흔들림, 소리 큐. 소리는 내려찍기의 첫 타와 같다. 착지 충격이 맞히는 넓이를 채운다. 몽타주가 켠다 |
| `GameplayCue.Dragon.IntroRoarWave` | 인트로 포효의 굴절 파면 큐. 포효가 터질 때부터 인트로가 화면을 돌려줄 때까지 켜져 있다 |
| `GameplayCue.Dragon.IntroRoarDust` | 인트로 포효의 발밑 먼지 큐. 터지고 0.2초 뒤부터 인트로가 화면을 돌려줄 때까지 켜져 있다 |

## 작업 방식

공장의 구조와 그 근거는 [ADR 0027](developing/decisions/0027-one-factory-loop-runs-the-work-queue-in-two-modes.md)과 [developing/](developing/README.md)에 있다.

| 코드 | 한국어 | 근거 | 뜻 |
|---|---|---|---|
| | 공장장 | 프로젝트 | 일감 대기열을 루프로 도는 세션. 한 바퀴마다 `queue.json`, 결정 기록, git 기록을 읽고 다음 일감을 고른다. 스펙을 쓰고, 작업자에게 맡기고, 병합한다. 공장 파일은 공장장만 고친다 |
| `worker` | 작업자 | 프로젝트 | 일감 하나를 맡는 서브에이전트. 브리프가 준 작업 워크트리와 그 에디터만 쓴다. 일감 하나에 새 맥락 하나다 |
| `reviewer` | 리뷰어 | 프로젝트 | C++나 조립 스크립트를 바꾼 변경의 diff를 새 맥락에서 리뷰하는 서브에이전트. 파일을 고치지 않고 에디터를 쓰지 않는다. 기준은 [code-review.md](developing/code-standards/code-review.md)다. 공장장이 띄우고, 작성자와 다른 모델(Fable 5.2)을 쓴다 |
| | 제작 세션 | 프로젝트 | 클립, VFX, 소리처럼 사용자가 판마다 보고 말하는 제작을 맡는 별도 세션 |
| `Q-NNN` | 일감 | 프로젝트 | 할 일 하나. [worklist.md](worklist.md)에서는 영역 ID(예: `DB-12`)를 갖고, 대기열에 오르면 `Q-NNN`을 받는다. 코드 주석과 문서의 `Q-NNN`도 이 번호다. 스펙은 저장소에 없다 |
| `queue.json` | 대기열 | 프로젝트 | 공장장이 도는 일감의 순서와 상태([queue.json](queue.json)). 최상위 `mode`가 지금의 모드다 |
| `attended` | 동행 모드 | 프로젝트 | 사용자가 자리에 있는 모드. 공장장이 판정 지점에서 멈추고 묻는다 |
| `autonomous` | 자율 모드 | 프로젝트 | 사용자가 자리를 비운 모드. 공장장이 사용자가 고른 범위 안에서 멈추지 않고 추천안으로 진행한다. 막는 것은 [needs-human.md](needs-human.md)에, 플레이에서 볼 것은 [play-check.md](play-check.md)에 올린다 |
| `docs/play-check.md` | 플레이 확인표 | 프로젝트 | 사용자가 한 판을 플레이하며 볼 물음을 장면별로 모은 표. 공장을 막지 않는 확인만 둔다 |
| `scenes` | 장면 | 프로젝트 | 플레이 확인표의 여덟 갈래. `queue.json`의 일감마다 바꾸는 장면을 적는다. 물음과 진행 중인 일감을 더해 3이면 찬 장면이고, 그 장면의 일감은 시작하지 않는다 |
| | 판정 지점 | 프로젝트 | 스펙에서 사용자가 보고 정하는 자리. 설계가 갈리면 막는 지점, 조절할 값이면 안 막는 지점이다 |
| `context/specs/Q-NNN-<slug>.md` | 스펙 | 프로젝트 | 일감 하나의 작업 문서. 의도, 수용 기준, 판정 지점, 건드릴 에셋 폴더를 담는다. 공장장이 쓰고, 일감을 닫으면 `BossFightShared\Archive\Specs\`로 옮긴다. 규칙은 [specs.md](developing/specs.md)에 있다 |
| `context/` | context | 프로젝트 | git이 추적하지 않는 작업 문서 폴더. 메인의 `context/specs/`에 스펙을 두고, 작업 워크트리의 `context/`에 작업자 계획(`plan.md`), 스크립트 출력(`out/`), 테스트 기록(`test-results/`)을 둔다 |
| | 조용히 깨지는 규칙 | 프로젝트 | 코드가 바뀌면 눈에 보이는 증상 없이 깨지는 게임 규칙. 그래서 자동화 테스트로 지킨다 |
| `SourceArt/Authoring/` | 조립 스크립트 | 프로젝트 | 에디터를 통해 에셋을 만들거나 다시 만드는 Python 스크립트. 출력은 작업 워크트리의 `context/out/<스크립트 이름>/`에 쓴다 |
| `docs/factory-log.md` | 공장 로그 | 프로젝트 | 공장장만 덧붙이는 사건 기록. 사건은 시작, 승인, 리뷰, 반영, 판정 대기, 판정, 막힘, 모드 전환이다 |
| `docs/inbox.md` | 수신함 | 프로젝트 | 아이디어와 범위 밖 발견을 모으는 곳. 누구든 덧붙이고 공장장이 분류한다 |
| | 브리프 | 프로젝트 | 공장장이 작업자를 띄울 때 주는 글. 양식은 `run-factory` 스킬에 있다 |
| `item/Q-NNN` | 일감 브랜치 | 프로젝트 | 일감 하나의 브랜치. 작업 워크트리에서 만들고 스쿼시 커밋 하나로 `main`에 들어간다 |
| `BossFightWorkTree1`, `BossFightWorkTree2` | 작업 워크트리 | 프로젝트 | 작업자가 일하는 git 워크트리. 일감 브랜치가 체크아웃돼 있지 않으면 빈 워크트리다 |
| `queued`, `spec-draft`, `approved`, `in-progress`, `needs-human`, `blocked`, `paused` | 일감 상태 | 프로젝트 | `queue.json`의 상태 낱말. 차례로 대기, 스펙 작성 중, 승인됨, 진행 중, 사람의 답을 기다림, 선행 일감을 기다림, 사용자가 멈춤이다 |
| | 단계 | 프로젝트 | worklist.md의 "단계". 한 판의 흐름을 닫는 순서다. 단계 끝에 사용자가 한 판을 플레이해 판정한다 |
| | 판정 | 프로젝트 | 사람이 보고 통과 여부나 값을 정하는 일. 히트 판정과 다르다. 판정 지점과 단계 끝 판정이 있다 |
| | 확인 수단 | 프로젝트 | 수용 기준마다 붙이는 확인 방법. 자동화 테스트, Data Validation 검사, 작업자의 직접 확인, 사람의 판정 가운데 하나다 |
| | 한 판 연기 테스트 | 프로젝트 | 한 판의 흐름(입장부터 승리나 재도전까지)을 자동으로 돌려 보는 테스트. 생기면 병합 조건에 든다 |
| | 자율 승인 | 프로젝트 | 자율 모드에서 사용자가 범위를 정해 허용하면, 그 안의 스펙을 공장장이 스스로 승인하는 것 |
| `auto-<날짜>-<시각>` | 시작 태그 | 프로젝트 | 자율 모드를 시작할 때 `main`에 찍는 태그. 돌아와서 무엇이 들어갔는지 보는 기준이다 |
| | 메타 스킬 | 프로젝트 | 모든 세션과 서브에이전트가 먼저 읽는 `bossfight-development` 스킬. 안내표와 상시 규칙만 갖는다 |
| | 절차 스킬 | 프로젝트 | 반복 절차를 담은 스킬. `run-factory`와 `review-change`다 |
