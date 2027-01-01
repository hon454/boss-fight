# 테스트

이 문서는 테스트의 종류, 병합 조건, PIE 호출, 촬영 도구, 패키징 빌드를 정한다. 무엇을 테스트로 남기고 언제 전체를 돌리는지의 근거는 [ADR 0036](../decisions/0036-tests-guard-only-silent-rules-and-the-full-run-comes-before-the-merge.md)에 있다. MCP 툴이 이렇게 동작하는 근거와 한계는 [mcp-pie-control.md](../../references/mcp-pie-control.md)에 있다.

## 수용 기준을 확인하는 방법

스펙의 수용 기준마다 아래 가운데 하나로 확인한다. 스펙이 방법을 정한다.

| 방법 | 쓰는 때 | 하는 쪽 |
|---|---|---|
| 자동화 테스트 | 조용히 깨지는 규칙. 순수 로직, 프레임 단위 판정, 상태의 순서 | 작업자가 쓰고 `Run-Tests.ps1`이 돌린다 |
| Data Validation 검사기 | 에셋이 지켜야 하는 규칙 | 작업자가 쓰고 `Run-Tests.ps1`이 돌린다. 아래 "에셋 검사"에 있다 |
| 한 판 연기 테스트 | 한 판의 흐름이 끝까지 도는지 | `Run-Tests.ps1`의 전체 실행에 든 `BossFight.Smoke.OneRun`. 아래 "한 판 연기 테스트"에 있다 |
| 사람의 판정 | 외관, 손맛, 연출, 시청각 값 | 사용자. 스펙의 판정 지점과 단계 끝의 한 판 플레이 |
| 에이전트의 PIE 확인 | 위 방법이 닿지 않는 동작을 작업 중에 볼 때 | 작업자. 아래 "PIE 호출"을 쓴다 |

- 사람의 판정은 수용 기준의 정식 확인 방법이다. 자동화하지 못한다고 기준을 빼지 않는다.
- 동행 모드에서는 판정 지점에서 멈추고 묻는다. 자율 모드에서는 추천안으로 진행하고 `docs/play-check.md`에 올린다. 막는 지점은 `docs/needs-human.md`에 올린다.
- 단계 끝에는 사용자가 한 판을 플레이해 판정한다. 단계는 [worklist.md](../../worklist.md)의 "단계"에 있다.
- 사람의 판정은 그 리비전에만 유효하다. 그 뒤에 바뀌면 다시 판정받는다.
- 외관 영상은 사용자가 요청하거나 판정에 필요할 때만 찍는다. 아래 "외관 영상"에 있다.
- PIE 확인의 결과는 완료 보고의 근거에 한 줄로 적는다. 파일을 남기는 규칙은 없다.

## 남기는 테스트

테스트는 세 종류뿐이다. 새 테스트와 이미 있는 테스트에 같은 기준을 쓴다.

1. 조용히 깨지는 규칙의 자동화 테스트. 깨져도 화면이나 로그로 바로 드러나지 않는 규칙에 쓴다.
2. 에셋 규칙의 Data Validation 검사기.
3. 한 판 연기 테스트. 자동화 테스트 하나가 시작부터 승리, 사망, 재도전까지 한 판을 돈다.

아래에 드는 테스트는 쓰지 않는다. 이미 있으면 지우거나 다른 테스트에 합친다.

- 튜닝 값이나 에셋 값을 다시 적은 것. 시각과 수치가 필요하면 에셋에서 읽는다.
- 더 큰 테스트가 같은 확인을 하는 것
- 엔진이나 치트의 동작을 보는 것
- 깨지면 플레이에서 바로 보이는 것

지키는 순서는 이렇다.

- 새 테스트는 넣을 때 한 번 일부러 깬다. 합치거나 줄인 테스트는 옮긴 규칙마다 깬다. 실제로 실패하는 것을 보고 되돌린다.
- 깬 방법과 실패한 결과를 완료 보고에 적는다.
- 테스트를 지울 때는 같은 고장을 잡는 다른 확인을 완료 보고에 적는다. 없으면 왜 없어도 되는지 적는다.
- 합칠 때는 옮길 확인을 먼저 넣고 옛 테스트를 지운다.
- 기능을 끄거나 임시 구현으로 바꿔 테스트를 통과시키지 않는다. 막히면 "막힘"으로 보고한다.

## 한 판 연기 테스트

`BossFight.Smoke.OneRun`이 실제 `Title` 맵에서 PIE를 시작해 전투와 메뉴를 거쳐 `Title`로 돌아온다. 도는 단계와 순서는 `Source/BossFight/Tests/BFSmokeTest.cpp`의 `FBFSmokeOneRunTest::RunTest`에서 본다. 뒤 일감은 자기 구간을 그 안에 더한다.

- `-nullrhi`에서 돈다. 엔진은 이때 위젯을 그리지도 틱하지도 않는다. 그대로 두면 닫힌 메뉴가 스택에 남으므로 `Slate.SkipWidgetDrawingInHeadlessMode`를 0으로 둔다.
- 맵에 닿을 때마다 PIE 뷰포트에 포커스를 주고 메뉴 층을 다시 활성화한다. 에디터의 CommonUI는 PIE 뷰포트가 포커스 경로에 있을 때만 입력 설정을 적용한다.
- PIE는 창을 닫아 끈다. `Exit` 명령으로 끄면 GameplayCameras ensure가 난다.
- 게임이 입력을 받는 동안 PIE에서 Esc를 누르면 에디터가 PIE를 끈다. 일시 정지는 게임패드 Menu로 열고, Esc는 플레이어 입력에 바로 넣는다.
- PC의 커서 대신 테스트의 커서를 쓴다(`PinCursor`). Slate가 PC의 커서 위치로 이동 이벤트를 만들기 때문이다.
- CommonInput은 3초 안의 마우스와 패드 전환이 30번을 넘게 이어지면 1초 동안 마우스로 묶는다. 전환이 많은 단계 앞에서는 `AddInputPause`로 그 횟수를 지운다.
- 결과 화면은 전투마다 끝까지 기다리지 않는다. `ShortenResults`가 `DA_ResultScreen`의 사본으로 띠와 암전을 줄인다. 시간을 보는 단계만 원래 에셋으로 돈다.
- 소리는 월드의 시간 배율을 따르지 않고 실제 시간으로 흐른다. 소리가 겹치는 순서를 보는 단계에서는 배율을 올리지 않는다.
- 소리의 종류, 순서, 활성 상태는 본다. 실제로 들리는지와 크기는 보지 못한다. 사람이 듣는다.
- 실제 시간으로 돌므로 컴퓨터가 바쁘면 한 프레임이 0.1~0.4초까지 길어진다. 새 검사는 프레임 길이에 기대지 않게 쓴다. 자리는 그 일이 일어난 호출 안에서 재고, 시각은 그 일이 일어난 무렵의 프레임 길이만큼 늦어도 받아들인다.
- 느린 프레임은 `-ExecCmds`의 테스트 명령 앞에 콘솔 변수를 붙여 만든다. 예: `-ExecCmds="t.MaxFPS 10,Automation RunTests BossFight.Smoke.OneRun;Quit"`. `t.UnsteadyFPS 1`은 8~32프레임으로 들쭉날쭉하게, `CauseHitchesHitchMS 350,CauseHitches 1,t.MaxFPS 60`은 몇 초마다 0.35초를 멈추게 한다.

## 병합 조건

`Tools/Run-Tests.ps1`의 통과 기록이 병합 조건이다. `Merge-Item.ps1`은 브랜치 HEAD에 대한 통과 기록이 없으면 거절한다. 스크립트의 동작은 [workspaces.md](../workspaces.md)의 "테스트 기록"에 있다.

- 병합 조건은 빌드와 전체 실행의 통과다. 두 모드가 같다.
- 작업 중에는 관련 테스트만 `-Filter`로 돌린다. 이런 실행의 기록은 다른 파일에 남고 전체 기록을 덮어쓰지 않는다.
- 전체는 병합 직전의 마지막 커밋에서 돌린다. 리뷰 뒤에 코드를 고치거나 커밋을 더하면 다시 돌린다.
- `Source/`나 `.uproject`가 바뀐 일감은 Shipping 컴파일도 통과해야 한다(ADR 0036). 전체 실행이 테스트 앞에서 컴파일하고 결과를 기록에 남긴다. 좁힌 실행은 컴파일하지 않는다.

## 자동화 테스트를 명령줄로 돌리기

에디터 없이 자동화 테스트를 돌리는 길이다. `Run-Tests.ps1`이 이 방식을 쓴다. 2026-12-04에 엔진 테스트 `System.Core.Math.TruncationFunctions`로 확인했다.

- 에디터를 끈 상태에서 `UnrealEditor-Cmd.exe <uproject> -ExecCmds="Automation RunTests <이름>; Quit" -unattended -nullrhi -nosplash -BFSpeaker=0 -log`를 실행한다. `-BFSpeaker=0`은 PC의 스피커를 끈다.
- 이름이 하나도 안 맞으면 로그에 `No automation tests matched`가 남고 에디터는 255로 끝난다. `Tools\Run-Tests.ps1`은 이것과 `Found 0`을 실패로 판정한다.
- 에디터 안에서 돌릴 때는 `AutomationTestToolset.AutomationTestToolset`의 `DiscoverTests`, `ListTests`, `RunTests`, `GetTestResults`를 이 순서로 부른다.
- 선입력 창, 캔슬 창, 무적 프레임 같은 프레임 단위 판정은 자동화 테스트로 한다. 영상의 프레임 수를 세어 판정하지 않는다.

## 에셋 검사

에셋 규칙은 두 곳에서 돈다. 규칙과 예외는 [assets.md](assets.md)의 "자동으로 검사하는 규칙"에 있다.

| 때 | 하는 것 | 어기면 |
|---|---|---|
| `Run-Tests.ps1` | `BossFight.Assets.ProjectAssets`가 `Content/_BossFight/`와 `Content/_ThirdParty/`를 검사한다. `Content/_BossFight/Scratch/`는 뺀다. 에셋을 메모리에 읽지 않는다 | 테스트가 실패한다 |
| 에디터에서 저장할 때 | `UBFAssetRulesValidator`가 저장한 에셋을 검사한다. 자동 저장은 검사하지 않는다 | Message Log와 에디터 로그의 `AssetCheck`에 오류가 나온다. 저장은 막지 않는다 |

- 에셋 검사만 돌리려면 `Run-Tests.ps1 -Filter BossFight.Assets`를 쓴다.
- 다른 에셋이 참조하는 에셋을 지울 때는 저장 검사가 돌지 않는다. 끊긴 참조는 `Run-Tests.ps1`이 잡는다.
- `BossFight.Assets`의 테스트 다섯 개는 더해서 1초가 걸리지 않는다(2026-12-30 측정).

## PIE 호출

에이전트가 PIE에서 동작을 직접 볼 때 쓰는 도구다. 확인에 필요할 때만 쓴다. 출력 파일은 자기 작업 공간의 `context/out/pie/`에 둔다.

### 전제

- 자기 작업 공간의 에디터가 켜져 있다. `Tools/Editor.ps1 status`로 보고, 꺼져 있으면 `start`로 켠다. 스크립트가 호출마다 프로젝트 경로를 확인한다. 세부는 [workspaces.md](../workspaces.md)의 "에디터와 MCP"에 있다.
- 에디터 하나는 한 번에 한 세션만 쓴다.
- PIE 영상 촬영은 한 번에 에디터 하나만 한다. 아래 "촬영 잠금"을 따른다.
- 에디터 창을 **최소화하지 않는다**. 최소화되면 영상 녹화가 실패하고 스크린샷에서 UI가 빠진다. 다른 창에 가려지는 것은 괜찮다.
- 화면의 긴 변이 1280픽셀 미만이거나 원격 데스크톱 세션이 끊기면 에디터가 "The current resolution is too low" 창에서 멈춘다.
- 시나리오의 맵이 열려 있다. 기본값은 `/Game/_BossFight/Maps/Sandbox`다. 드래곤은 `Maps/Arena`를 쓴다. 아래 "드래곤 시나리오"에 있다.
- PIE가 꺼져 있다.
- 맵과 에셋은 저장하지 않는다.

### 부르는 법

`Tools/Editor.ps1`의 `call -Toolset <툴셋> -Tool <툴> -Arguments '<JSON>'`이나 `python`으로 부른다. 아래의 `툴셋.툴` 표기에서 마지막 점 뒤가 툴 이름이다. 여러 툴을 이어 부를 때는 `python` 안에서 `call_tool`로 부른다.

| 별칭 | 툴셋 이름 |
|---|---|
| App | `EditorToolset.EditorAppToolset` |
| Level | `EditorToolset.LevelToolset` |
| Actor | `EditorToolset.ActorToolset` |
| Input | `InputToolset.InputToolset` |
| Capture | `SceneCaptureToolset.SceneCaptureToolset` |
| Logs | `Engine.LogSubsystem` |
| Media | `MediaToolset.MediaToolset` |
| Python | `editor_toolset.toolsets.python_scripting.PythonScriptingTools` |

Python은 `Editor.ps1 python -Code '<코드>'`나 `-File <경로>`로 돌린다. 스크립트가 엔진의 `execute_python`을 부른다. 엔진의 사용 안내는 `call -Toolset editor_toolset.toolsets.python_scripting.PythonScriptingTools -Tool read_me`로 본다.

- `unreal`과 `asyncio`는 미리 import돼 있다. import는 스크립트 맨 위에만 둔다.
- 스크립트의 마지막 식이 반환값이다.
- 스크립트 안에서 다른 툴은 `await call_tool('<툴셋>.<툴>', 인자=값)`으로 부른다.
- 호출마다 네임스페이스가 새로 만들어진다. 상수는 매번 다시 적는다.
- 저장소 안의 스크립트와 출력 폴더는 `unreal.Paths.project_dir()` 기준으로 정한다. `G:/BossFight/...`를 박아 쓰면 워크트리의 세션이 메인의 파일을 쓴다.

### 순서

예시는 `Sandbox`에서 "오른쪽으로 2초 이동 → 스크린샷 → 로그 수집 → 종료"다. 아래 코드의 `NAME`은 이번 확인의 이름으로 바꾼다.

#### 0. 확인과 표식

에디터 창이 최소화됐는지 확인한다. 최소화돼 있으면 PowerShell로 포커스를 뺏지 않고 복원한다. 최소화 여부는 이 창 상태와 스크린샷 경고로만 판단한다.

```powershell
Add-Type -Namespace W -Name U -MemberDefinition '[DllImport("user32.dll")] public static extern bool ShowWindow(System.IntPtr h, int c); [DllImport("user32.dll")] public static extern bool IsIconic(System.IntPtr h);'
$h = (Get-Process UnrealEditor | Where-Object MainWindowHandle -ne 0 | Select-Object -First 1).MainWindowHandle
if ([W.U]::IsIconic($h)) { [void][W.U]::ShowWindow($h, 4); Start-Sleep 2 }
"minimized=$([W.U]::IsIconic($h))"
```

그다음 아래 Python을 실행한다.

```python
NAME='move-right'
d=unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'context/out/pie/'+NAME+'/'
import os
os.makedirs(d,exist_ok=True)
unreal.log('BFPIE BEGIN '+NAME)
{'dir':d,
 'pie':await call_tool('EditorToolset.EditorAppToolset.IsPIERunning'),
 'level':await call_tool('EditorToolset.LevelToolset.GetCurrentLevel'),
 'dirty':[p.get_name() for p in list(unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages())+list(unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages())]}
```

`pie`가 `false`이고 `level`이 시나리오의 맵인지 확인한다. `dirty`는 기록해 두고 5단계에서 비교한다. 맵이 다르면 Level.`LoadLevel` `{"levelPath": "/Game/_BossFight/Maps/Sandbox", "unsavedChangesPolicy": "Fail"}`를 부른다.

#### 1. 시작

App.`StartPIE` `{}`를 부른다. 기본값은 뷰포트 PIE와 워밍업 2초다. 호출이 돌아오면 바로 조작할 수 있다.

- Capture.`ListWorlds` `{}`를 부른다. `worldType`이 `PIE`인 항목의 `world.refPath`가 월드 경로다. Sandbox의 월드 경로는 `/Game/_BossFight/Maps/UEDPIE_0_Sandbox.Sandbox`다.
- Level.`FindActors` `{"filter": {"actorType": {"refPath": "/Script/Engine.Character"}}}`를 부른다. 결과의 `actorPath`가 폰 경로다. Sandbox의 폰 경로는 `<월드>:PersistentLevel.BP_PlayerCharacter_C_0`이다. 훈련용 더미(`BP_TrainingDummy_C_0`)도 함께 나온다.

#### 2. 입력

거리를 재는 이동은 **지면에 정지한 상태**에서 시작한다. `ApplyInput`이 반환하면 **0.5초 기다린 뒤** 위치를 읽는다. 반환 직후에는 캐릭터가 아직 제동 중이다. `StartPIE {}` 직후는 정지 상태다. 다른 동작 뒤에는 `MovementMode`가 `MOVE_Walking`이고 `Velocity`가 0인지 먼저 확인한다.

```python
import json
P={'refPath':'/Game/_BossFight/Maps/UEDPIE_0_Sandbox.Sandbox:PersistentLevel.BP_PlayerCharacter_C_0'}
async def state():
    t=(await call_tool('EditorToolset.ActorToolset.GetActorTransform',actor=P))['translation']
    m=json.loads(await call_tool('EditorToolset.ObjectToolset.GetProperties',instance={'refPath':P['refPath']+'.CharMoveComp'},properties=['Velocity','MovementMode']))
    return {'pos':t,'move':m}
before=await state()
await call_tool('InputToolset.InputToolset.ApplyInput',request={'entries':[{'action':{'refPath':'/Game/_BossFight/Input/IA_Move.IA_Move'},'value':{'x':1,'y':0,'z':0}}],'durationSeconds':2.0})
await asyncio.sleep(0.5)
after=await state()
{'before':before,'after':after,'dy':after['pos']['y']-before['pos']['y']}
```

Sandbox의 시작 위치에서 `dy`는 825~875cm다. 2026-12-08에 848.3cm였다(달리기 430cm/s). 시작 위치 앞 8m에 훈련용 더미가 있어 막힌다. 다른 시나리오의 문턱은 스펙이 정한다.

입력만 넣을 때는 Input.`ApplyInput`을 직접 불러도 된다. 인자는 `request` 하나다. `entries`와 `durationSeconds`를 그 안에 넣는다(`{"request": {"entries": [...], "durationSeconds": 0.1}}`). 호출은 떼기까지 끝난 뒤 돌아온다.

| 하려는 것 | entry |
|---|---|
| 앞/뒤 | `IA_Move`, `y` = 1 / -1 |
| 오른쪽/왼쪽 | `IA_Move`, `x` = 1 / -1 |
| 구르기·백스텝 | `{"action": {"refPath": "/Game/_BossFight/Input/IA_Dodge.IA_Dodge"}, "value": {"x":1,"y":0,"z":0}}`, `durationSeconds` 0.1. 이동 입력이 함께 있으면 구르기, 없으면 백스텝이다 |
| 질주 | `IA_Move`와 `IA_Dodge`를 같은 `entries`에 넣고 0.3초보다 길게 누른다 |
| 록온 켜고 끄기 | `IA_LockOn`, `durationSeconds` 0 |
| 시점 | `IA_Look`(패드 스틱, 초당 회전), `IA_MouseLook`(마우스 이동량). x가 yaw다 |
| 키·패드 매핑 확인 | `{"key": {"keyName": "Gamepad_FaceButton_Right"}, "value": {"x":1,"y":0,"z":0}}`(구르기 버튼) |

- `durationSeconds` 0은 한 틱 탭이다.
- `IA_Dodge`를 0으로 누르면 처리되지 않았다(`handledTicks` 0). 0.1로 누르면 구른다(2026-12-11). 결과의 `handledTicks`가 0이면 입력이 처리되지 않은 것이다.
- 동시에 누를 것은 `entries`에 함께 넣는다.
- 누르는 시점이 어긋나는 조합(이동 중 구르기)은 `asyncio.ensure_future(call_tool('InputToolset.InputToolset.ApplyInput', ...))`로 겹쳐 보낸다.
- 입력 도중의 상태를 읽을 때도 입력을 겹쳐 보낸다. 루프에서 `GetActorTransform`을 샘플링한다.

#### 3. 캡처

스크린샷은 직접 호출하면 파일이 남지 않는다. Python으로 저장한다.

```python
import base64
NAME='move-right'
d=unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'context/out/pie/'+NAME+'/'
W={'refPath':'/Game/_BossFight/Maps/UEDPIE_0_Sandbox.Sandbox'}
r=await call_tool('SceneCaptureToolset.SceneCaptureToolset.CaptureGameViewport',world=W,maxResolution=1920)
p=d+'after-move.png'
open(p,'wb').write(base64.b64decode(r['image']['data']))
{'path':p,'w':r['width'],'h':r['height'],'warnings':r['warnings']}
```

- 저장한 파일은 열어서 PIE 화면인지 눈으로 확인한다. Media.`ReadImageFile` `{"path": "<경로>"}`나 파일 읽기 도구로 연다.
- `The UI drawn over the viewport could not be captured` 경고는 창이 최소화됐다는 뜻이다. 0단계의 PowerShell로 창을 복원하고 다시 찍는다.
- 이 툴은 화면에 뜬 디버그 글자를 담지 못한다. 디버그 글자가 필요하면 엔진 명령 `Shot showui`로 찍는다.
- StateTree Debugger와 Unreal Insights의 화면은 이 툴로 찍지 못한다. [workspaces.md](../workspaces.md)의 "MCP로 닿지 않는 화면"을 따른다.

영상이 필요하면 녹화를 켜고 입력을 넣은 뒤 녹화를 끈다. `RecordViewport`는 끝날 때까지 반환하지 않으므로 쓰지 않는다.

```python
import shutil
NAME='backstep'
d=unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'context/out/pie/'+NAME+'/'
W={'refPath':'/Game/_BossFight/Maps/UEDPIE_0_Sandbox.Sandbox'}
s=await call_tool('SceneCaptureToolset.SceneCaptureToolset.StartViewportRecording',options={'source':'GameViewport','world':W,'frameRate':60,'maxResolution':1280,'maxDurationSeconds':20})
await call_tool('InputToolset.InputToolset.ApplyInput',request={'entries':[{'action':{'refPath':'/Game/_BossFight/Input/IA_Dodge.IA_Dodge'},'value':{'x':1,'y':0,'z':0}}],'durationSeconds':0.1})
await asyncio.sleep(2.0)
v=await call_tool('SceneCaptureToolset.SceneCaptureToolset.StopViewportRecording',recordingId=s['recordingId'])
shutil.copy(v['filesystemPath'],d+'backstep.mp4')
{k:v[k] for k in ('width','height','durationSeconds','frameCount','achievedFrameRate','droppedFrameCount','warnings')}
```

- `frameRate`는 반드시 지정한다(기본값 15).
- `frameRate` 60에서 `achievedFrameRate`가 **45 이상**이고 `droppedFrameCount`가 0이면 그 영상으로 움직임을 본다.
- 이 조건을 채우지 못하면 에디터 부하를 줄이거나 `maxResolution`을 낮춰 다시 녹화한다.
- 녹화가 끝날 때마다 엔진이 `Saved/Recordings/`의 크기를 본다. 4096MB(`r.SceneCaptureToolset.RecordingsDiskBudgetMB`)를 넘으면 오래된 녹화부터 지운다. 필요한 녹화는 바로 복사한다.
- 영상은 Media.`SkimVideo` `{"path": "<경로>", "maxFrames": 6, "maxEdge": 360}`로 확인한다.
- 특정 구간은 Media.`SampleFrames` `{"path": "<경로>", "startSeconds": 0.0, "endSeconds": 0.5, "maxFrames": 30}`로 확인한다.
- 가장자리의 빨간 테두리는 녹화 표시다.

##### 소리 출력

- 스피커를 끈 채로 녹음한다. `Editor.ps1 start`로 켠 에디터는 이미 꺼져 있다. 스피커를 꺼도 녹음의 크기는 같다(Q-095에서 0.01dB 차이).
- 음악만, 또는 음악 말고 나머지만 녹음하려면 콘솔 명령 `bf.Sound.SFX 0`이나 `bf.Sound.BGM 0`을 쓴다. PIE가 끝나면 두 값은 PIE를 시작할 때의 값으로 돌아간다.
- 포커스가 없는 에디터는 앱 음량이 0이라 출력 녹음이 무음이다.
- 녹음하는 동안만 콘솔 변수 `au.DisableAppVolume`을 1로 둔다. 끝나면 0으로 되돌린다. 설정 파일에는 쓰지 않는다.
- 녹음은 `unreal.AudioMixerLibrary.start_recording_output(world, 최대초)`와 `stop_recording_output(world, unreal.AudioRecordingExportType.WAV_FILE, 이름, 폴더)`로 한다. 파일은 `Saved/BouncedWavFiles/<폴더>/`에 생긴다. `context/out/pie/`로 복사한다.
- 같은 녹음에 `play_sound2d`로 낸 대조음을 하나 넣어 녹음 경로가 소리를 담는지 먼저 본다.
- 출력은 로그의 게임 시각보다 0.1~0.17초 늦다. 시각을 맞출 때 이 지연을 잰다.
- `au.DumpActiveSounds`는 PIE의 소리를 세지 못한다.

#### 4. 종료

App.`StopPIE` `{}`를 부른다.

#### 5. 로그와 정리

0단계의 표식 이후, 곧 PIE 시작부터 종료까지의 경고와 오류를 뽑는다.

```python
NAME='move-right'
d=unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'context/out/pie/'+NAME+'/'
unreal.log('BFPIE END '+NAME)
for _ in range(60):
    lines=await call_tool('Engine.LogSubsystem.GetLogEntries',pattern=r'BFPIE (BEGIN|END)|\]\w+: (Warning|Error|Fatal):',maxEntries=0,maxCharsPerEntry=0)
    if any(l.endswith('BFPIE END '+NAME) for l in lines): break
    await asyncio.sleep(0.5)
b=max(i for i,l in enumerate(lines) if l.endswith('BFPIE BEGIN '+NAME))
e=max(i for i,l in enumerate(lines) if l.endswith('BFPIE END '+NAME))
found=lines[b+1:e]
open(d+'log-warnings.txt','w',encoding='utf-8').write('\n'.join(found))
{'count':len(found),'lines':found[:50],
 'pie':await call_tool('EditorToolset.EditorAppToolset.IsPIERunning'),
 'dirty':[p.get_name() for p in list(unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages())+list(unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages())]}
```

- 특정 카테고리만 보려면 `GetLogEntries`에 `logCategory`(예: `"LogPython"`)를 더한다. 이때 표식이 걸러질 수 있다. 구간을 자른 결과를 `']LogXxx: '`로 거른다.
- 로그 파일은 늦게 써진다. 끝 표식이 보일 때까지 다시 읽는 반복문을 빼지 않는다.
- 로그 시각은 UTC다.
- `pie`가 `false`이고 `dirty`가 0단계의 값과 같은지 확인한다.

### 상태 읽기

PIE 중에 폰 `refPath`로 아래 툴을 부른다.

| 읽을 것 | 툴 |
|---|---|
| 위치 | Actor.`GetActorTransform` |
| 컴포넌트 | Actor.`GetComponents` |
| 프로퍼티 | `EditorToolset.ObjectToolset.GetProperties` `{"instance": {"refPath": "<폰>.CharMoveComp"}, "properties": ["Velocity", "MovementMode"]}` |
| GAS | `GASToolsets.AbilitySystemInspectorToolset`의 `GetAttributeValues`, `GetActiveTags`, `GetActiveEffects`, `GetGrantedAbilities` `{"actor": {"refPath": "<ASC를 가진 액터>"}}`. ASC가 없으면 오류가 난다 |

`RewindDebuggerToolset.RewindDebuggerToolset`은 쓰지 않는다.

### 시험용 공격

에디터 빌드의 PIE에서 콘솔 명령 `bf.Cheat.TestAttack`이 시험용 공격 액터(`ABFTestHitSweepActor`)를 플레이어 곁에 놓는다. 액터는 간격마다 플레이어를 공격한다.

| 인자 | 값 | 기본값 |
|---|---|---|
| 1 | 간격(초), 0보다 크다 | 2 |
| 2 | 공격력, 0보다 크다 | 100 |
| 3 | `front`, `back`, `left`, `right`, `rotate` | `front` |
| 4 | 가드 소모량(막았을 때 깎이는 Stamina), 0 이상 | 30 |
| 5 | 가드 피격 동작, `small`(`Guard_Hit_01`) 또는 `large`(`Guard_Hit_02`) | `small` |
| 6 | 피격 등급, `stagger`, `smallblow`, `largeblow`, `faceplant` | `stagger` |

- 인자 없이 부르거나 `off`로 부르면 끈다.
- `rotate`는 앞, 오른쪽, 뒤, 왼쪽 순서로 돈다.
- 액터는 플레이어를 따라간다. 방향은 플레이어의 yaw를 기준으로 유지한다.
- 판정은 길이가 0인 구 하나(반지름 40cm)다. 매 틱 플레이어 메시의 `spine_04` 위치에 놓는다. 뼈가 없으면 캡슐 중심 30cm 위다.
- 넘어짐, 날려감, 쓰러짐 동작 중에 낸 적중은 `State.IFrames`로 피해가 0이다. 로그의 `hits`가 1 이상이고 `negated=1`이면 판정은 닿았다.
- 가드 중에 넘어짐, 날려감, 쓰러짐을 막으면 등급과 상관없이 큰 가드 피격(`large`)이 나온다.
- 액터는 레벨에 저장되지 않는다.
- 첫 공격은 간격이 지난 뒤에 나온다. 가드를 시험할 때는 가드를 그보다 오래 누른다.
- Guard Break를 내려면 가드 소모량을 남은 Stamina 이상으로 준다. 최대 126에서 딱 맞게 깨려면 `bf.Cheat.TestAttack 2 100 front 126`이다. 치트 `bf.Cheat.WaiveStaminaCost 0`으로 소모를 켜고 잰다.
- Python에서는 `unreal.SystemLibrary.execute_console_command(<PIE 월드>, 'bf.Cheat.TestAttack 1.5 100 rotate')`로 부른다. 월드에 `None`을 넘기지 않는다.

### 드래곤 시나리오

드래곤의 판단을 볼 때는 맵 `/Game/_BossFight/Maps/Arena`를 연다. 월드 경로는 `/Game/_BossFight/Maps/UEDPIE_0_Arena.Arena`다. `Sandbox`에는 드래곤이 없다.

PIE를 시작하면 드래곤이 원점에서 똬리를 틀고 있다. 플레이어는 드래곤의 정면 5000cm에서 시작한다. 드래곤의 AI는 켜져 있다.

PIE를 시작하기 전에 콘솔 명령 `log LogStateTree Verbose`를 부른다. 부르지 않으면 상태가 바뀐 줄이 남지 않는다.

| 볼 것 | 로그에서 찾을 줄 |
|---|---|
| 상태에 든 시각 | `LogStateTree: BFBossAIController_0: Enter state '{...}Root(0); Awaken(2)'` |
| 대기, 깨어남, 사망의 몽타주 | `BFBoss montage begin montage=AM_Dragon_Death`, `BFBoss montage end montage=...` |
| 공격의 시작 | `BFBossCombat start attack=DA_Dragon_Attack_... started=1` |
| 뛸 자리가 없어 고르지 못함 | `BFBossMove blocked direction=... distance=...`. 결정마다가 아니라 검사마다 한 줄이다. 막힌 채로 기다리면 약 0.2초마다 남는다. 횟수를 셀 때는 이어진 줄을 한 번으로 묶는다 |
| 사망 | `BFBoss out of HP` |

| 순서 | 할 일 | 기대하는 것 |
|---|---|---|
| 1 | PIE를 시작하고 그대로 둔다 | `Dormant`에 머문다. `AM_Dragon_Stand`가 되풀이된다 |
| 2 | `bf.Cheat.SkipIntro`를 부른 뒤 드래곤 3500cm 안으로 걸어간다. 부르지 않으면 인트로가 나온다 | `Awaken`에 든다. 약 12초 뒤 `Battle`에 든다 |
| 3 | 앞, 옆, 뒤, 먼 곳으로 자리를 옮긴다 | 자리마다 맞는 패턴이 나온다. 패턴이 끝나면 `Recover`에 든다. `Awaken`이 끝난 뒤 60초 동안 `Roar`가 나오지 않는다. 옆 90° 8m에 붙어 따라다니면 그쪽의 몸 돌리며 할퀴기가 이어지고 `Turn`에 들지 않는다. 오른쪽 60° 19m에 서면 쿨다운이 아닐 때 `FlameSweep`이 나온다. 정면 6m나 배 밑에 붙으면 쿨다운이 아니고 뒤가 비었을 때 `BackJumpBreath`나 `BackJumpBreathBelly`나 `DiveSlam`, `DiveSlamBelly`가 나온다. 뒤가 30m 넘게 비었으면 불 다음의 백점프는 낙하다. 드래곤이 5m 안에 20초 머물면 다음 행동으로 `Relocate`에 든다. 정면 24~33m에 서면 쿨다운이 아니고 앞이 비었을 때 `RushCombo`가 나온다. 뒤나 앞이 막혔으면 막힘 로그가 남고 다른 행동이 나온다. 공격이 맞지 않는 자리(옆 5m)에 붙어 따라다니면 8초 뒤 `RoarWhenIdle`이 나온다. 20초 머물면 걸어서 옮긴다 |
| 4 | 드래곤의 HP를 0으로 만든다 | 그 순간 `Dead`에 들고 `AM_Dragon_Death`가 한 번 재생된다. 비틀거리다 약 6.2초 뒤에 몸이 바닥에 닿고 마지막 자세로 멈춘다. 승리 띠는 그 뒤에 나타난다 |
| 5 | 드래곤 둘레를 걷는다 | 상태가 바뀌지 않는다. 드래곤의 위치와 방향이 그대로다 |

- 2번 대신 먼 곳에서 피해를 줘도 `Awaken`에 든다.
- 멈춰 있는 시간은 이어진 `Wait`와 `Recover`를 더해서 잰다. `Wait`는 0.2초마다 다시 든다.
- 선택은 무작위다. 패턴 하나를 보려면 그 패턴만 자격을 얻는 자리에 선다. 자격은 `SourceArt/Authoring/Dragon/build_dragon_statetree.py`의 `PATTERNS`에 있다.
- 공격 하나를 되풀이해 보려면 `bf.Cheat.RepeatAttack <이름>`을 쓴다. `off`로 끈다.
- 자리와 상관없이 공격만 보려면 `bf.Cheat.BossAI off` 뒤에 `bf.Cheat.BossPattern <이름>`을 쓴다.
- 상태의 순서와 자격은 자동화 테스트 `BossFight.Dragon.AI.*`가 본다.

### 에디터를 죽이는 호출

아래 호출은 에디터를 크래시시킨다. 쓰지 않는다.

- Python의 `execute_console_command(None, 'MAP CHECK')`. 월드에 `None`을 넘기면 죽는다.
- PIE의 런타임 위젯에 Python `set_editor_property`를 쓰는 것. `StopPIE`에서 죽는다. 런타임 객체의 값은 읽기만 한다.
- 애님 그래프의 상태 머신에 이름이 `None`인 상태를 더하는 것. 그래프 이름을 바꾸는 단계에서 어서션으로 죽는다.

### 에디터를 끌 때

애니메이션 에셋 에디터가 열린 채로 에디터를 끄면 종료 중에 크래시가 난다. 2026-12-05와 2026-12-06에 한 번씩 났다. 크래시가 난 곳은 엔진의 창 정리 코드다(`SAssetShortcut` 소멸자).

1. 저장할 것을 저장한다.
2. 열린 에셋 에디터를 닫는다. `unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).close_all_editors_for_asset(asset)`를 연 에셋마다 부른다.
3. `Tools/Editor.ps1 stop -Workspace <작업 공간>`으로 끈다. 스크립트가 `unreal.SystemLibrary.quit_editor()`를 부르고 프로세스가 끝날 때까지 기다린다. 에디터가 답하지 않으면 `/F` 없는 `taskkill`을 보낸다.

- 스크립트가 시간 안에 끄지 못하면 종료 코드 4로 끝난다. 에디터가 저장 창을 띄웠을 수 있다. 강제로 끄지 않고 사용자나 공장장에게 알린다.
- 저장하지 않은 변경은 `get_dirty_content_packages()`와 `get_dirty_map_packages()` 둘 다로 본다.
- 자동화 테스트를 돌리면 `/Temp/Untitled_*` 맵이 남는다. 세션이 켠 에디터에서는 이 맵을 저장할 것에서 뺀다. 사용자가 쓰던 에디터에서는 빼지 않는다.
- 종료 중에 크래시가 나면 다음에 켤 때 복구 창이 뜬다. 복구하지 않는다.
- 엔진을 정식판으로 올린 뒤에 이 절이 아직 필요한지 다시 확인한다.

### 알려진 제약

- `InputToolset.ApplyInput`은 x가 0인 항목을 y가 0이 아니어도 "zero Value"로 거부한다. 패드 스틱의 피치만 주입할 수 없다.
- PIE 중 `CaptureGameViewport` 한 번이 게임 프레임을 0.21~0.25초 멈춘다. 프레임별 수치를 재는 구간 안에서는 찍지 않는다.
- `ApplyInput` 호출이 시작되는 프레임 하나가 0.10~0.16초로 늘어난다(2026-12-05). 프레임별 수치를 잴 때는 그 프레임을 뺀다.
- 에디터를 켠 뒤 처음 도는 PIE는 같은 장면도 다르게 나온다. 브레스 장면에서 드래곤의 자리가 최대 99cm 달랐다(2026-12-28). 할퀴기, 꼬리, 매달리기 장면에서는 같았다. 원인은 모른다.
- 전후를 견주는 측정은 첫 PIE를 통째로 버린다. 둘째 PIE부터 잰다.
- PIE 중에는 `AddToSceneFromAsset`와 Python 스폰으로 액터를 추가할 수 없다. 촬영용 액터는 에디터 월드에 놓고 PIE를 켠다. 끝나면 `LoadLevel(Discard)`로 버린다.
- `AnimationLibrary.get_bone_pose_for_time`에 클립 길이를 넘는 시간을 넘기면 엔진 ensure가 난다. 길이를 반올림한 값을 넘기지 않는다.

## 촬영 잠금

PIE 영상 촬영과 프레임 측정은 한 번에 에디터 하나만 한다. 잠금 파일로 지킨다.

1. 촬영을 시작하기 전에 `BossFightShared\Notes\RECORDING.lock`이 있는지 본다.
2. 파일이 있고 적힌 PID의 프로세스가 살아 있으면 기다린다. 30분 넘게 그대로면 파일에 적힌 세션에 알린다.
3. 적힌 PID의 프로세스가 없으면 그 잠금은 죽은 잠금이다. 지우고 4번으로 간다.
4. 파일이 없으면 만든다. 세션 이름, 작업 공간, 시각, 촬영하는 에디터의 PID를 한 줄로 적는다.
5. 촬영이 끝나면 파일을 지운다. 촬영이 실패해도 지운다.

- 두 에디터가 함께 찍으면 카메라의 자리가 최대 1.96cm 달라진다. 혼자 찍으면 0.17cm다(2026-12-28). 그래서 촬영과 측정은 한 번에 하나만 한다.
- `Notes` 바로 아래의 하위 폴더에 있는 `RECORDING.lock`도 같은 잠금으로 본다.
- `Tools/Editor.ps1 start`는 PID가 살아 있는 잠금이 있으면 에디터를 켜지 않는다. 죽은 PID의 잠금은 무시하고 지운다.

## 외관 영상

외관, 손맛, 연출은 사용자가 판정한다. 영상은 사용자가 요청하거나 판정에 필요할 때만 찍는다. 시청각 값의 후보 2~3개를 보일 때도 이 절을 따른다. 구도가 같아야 사용자가 견줄 수 있다.

### 구도

| 구도 | 카메라 | 보는 것 |
|---|---|---|
| 옆 | 캐릭터의 이동 방향과 직각, 가슴 높이를 8.3도 내려다본다, 온몸과 무기가 들어오는 거리 | 발 디딤, 보폭, 자세 |
| 위 | 캐릭터 바로 위에서 내려다본다 | 몸과 상체의 방향, 이동 방향 |
| 게임 카메라 | 플레이할 때의 카메라 그대로 | 플레이어가 실제로 보는 모습 |
| 확대 | 볼 부위에 붙인다(발, 손, 무기) | 관통, 쥔 모양, 발 미끄러짐 |

- 스펙이 구도를 정한다. 정하지 않았으면 옆과 게임 카메라를 찍는다.
- 발을 보는 영상은 바닥에 격자가 보이게 찍는다.
- 해를 등진 구도로 찍지 않는다. 역광에서는 손과 무기의 세부가 보이지 않는다.
- 옆 구도는 동작 내내 캐릭터의 온몸과 무기가 화면에 들어와야 한다. 잘린 영상은 사용자에게 넘기지 않는다.
- 보는 화면이 영상을 정사각형으로 잘라 보여 줄 수 있다. 캐릭터와 무기는 화면 가운데의 정사각형(한 변이 영상의 세로 길이) 안에 둔다.

### 길이와 파일

- 동작 하나에 3~8초다. 반복 동작은 주기를 세 번 넘게 담는다.
- 빠른 동작은 느린 재생본(0.25배)을 함께 둔다. 파일 이름 끝에 `_slow`를 붙인다.
- 전후 비교 영상은 왼쪽에 이전, 오른쪽에 이후를 둔다.
- 찍은 뒤 `SampleFrames`로 프레임을 뽑아 직접 본다. 보지 않은 영상을 사용자에게 넘기지 않는다.
- 프레임을 찍는 반복문 안에서 `await asyncio.sleep`을 부른다. 빼면 게임 시간이 흐르지 않아 반복문이 끝나지 않는다.

### 공용 촬영 도구

도구는 `SourceArt/Authoring/VisualReview/`에 있다. 외관 영상은 이 도구로 찍는다.

| 파일 | 도는 곳 | 하는 일 |
|---|---|---|
| `capture.py` | 에디터 안(`Editor.ps1 python`) | PIE를 켜고 동작 하나를 고른 구도로 녹화한다. MP4와 같은 이름의 JSON을 출력 폴더의 `video/`에 남긴다 |
| `compose.py` | 에디터 밖(셸의 Python, ffmpeg와 Pillow) | 전후 비교 영상, 정지 화면, 프레임 시트를 만든다 |

출력 폴더는 자기 작업 공간의 `context/out/capture/`다.

#### 촬영 호출 예

`Editor.ps1 python -Code`에 아래 코드를 넣어 촬영을 시작한다.

```python
ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
exec(open(ROOT+'SourceArt/Authoring/VisualReview/capture.py', encoding='utf-8').read())
OUT = ROOT+'context/out/capture'
launch(call_tool, out_dir=OUT, name='run_side', view='side', inputs=[move(0, 1, 3.5)], seconds=3.5, slow=True)
```

1분쯤 뒤에 다음 `Editor.ps1 python` 호출로 결과를 읽는다. `<작업 id>`는 `launch`가 돌려준 값이다.

```python
exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/VisualReview/capture.py', encoding='utf-8').read())
status('<작업 id>')
```

- `out_dir` 인자가 출력 폴더다. 작업 워크트리의 `context/out/capture/` 아래를 준다.
- `launch`는 바로 돌아온다. 촬영은 에디터 안에서 이어진다.
- 느린 재생본까지 찍는 호출은 40~120초가 걸린다. 그래서 `launch`를 쓴다.
- 여러 동작은 `launch_batch(call_tool, [dict(...), dict(...)])`로 차례로 찍는다. 인자는 `capture`와 같다.
- `status()`는 모든 작업의 상태를 돌려준다. 상태가 `done`이면 `status('<작업 id>')['result']`에 결과가 있다.
- `await capture(call_tool, ...)`는 촬영을 그 자리에서 기다린다. 보통 속도 한 번(약 15초)일 때만 쓴다.
- 촬영하는 동안 다른 에디터 작업을 하지 않는다. CPU 부하는 프레임 끊김을 만든다.

#### 촬영 인자

| 인자 | 값 | 뜻 |
|---|---|---|
| `out_dir` | 경로 | 출력 폴더. 영상과 JSON은 `video/`, 녹화 원본은 `raw/`에 둔다 |
| `name` | 문자열 | 파일 이름. 느린 재생본은 끝에 `_slow`를 붙인다 |
| `view` | `side`, `top`, `zoom`, `game` | 구도. 옆, 위, 확대, 게임 카메라다 |
| `inputs` | 목록 | 입력 순서. 아래 함수로 만든다 |
| `seconds` | 초 | 첫 입력부터 찍을 게임 시간. 영상은 그 앞에 서 있는 0.4초를 더 담는다 |
| `prepare` | `('lock_on',)` | PIE를 켠 뒤 녹화 전에 할 준비 동작. 록온이 걸리지 않으면 찍지 않는다 |
| `bone` | 본 이름 | `zoom` 구도가 겨눌 본(`foot_l`, `hand_r`). 없는 본이면 찍지 않는다 |
| `slow` | `True`, `False` | `True`이면 시간 배율 0.25로 다시 찍어 `_slow` 영상을 함께 남긴다 |
| `start` | `((x, y), yaw)` | 시작 위치와 방향을 직접 정한다. 비우면 도구가 정한다 |
| `frame` | `full`, `body`, `dragon` | 옆 구도의 거리. 기본값은 `full`이다. 아래 "옆 구도의 거리"에 있다 |
| `anchor`, `setup`, `action` | 액터 이름, 함수 | `anchor`는 카메라를 붙일 액터다(`BFBossCharacter`). `dragon`에만 쓰고 옆과 위 구도에서만 된다. `setup(world, pawn)`은 PIE를 켠 뒤, `action(world, pawn)`은 첫 입력과 함께 부른다 |

| 입력 함수 | 누르는 입력 |
|---|---|
| `move(x, y, 초, start=0)` | `IA_Move`. x는 오른쪽, y는 앞이다 |
| `walk(x, y, 초, start=0)` | `IA_Move`를 0.3배 크기로 누른다. 걷기다 |
| `sprint(x, y, 초, start=0)` | `IA_Move`와 `IA_Dodge`를 함께 누른다. 질주다 |
| `hold(액션 이름, 초, start=0, value=(1, 0))` | 그 밖의 입력 액션 |

입력의 길이와 시작은 게임 시간이다. 도구가 시간 배율로 나눠 `ApplyInput`에 넣는다.

#### 도구가 정하는 것

- 도구는 해를 등지도록 시작 방향을 정한다. 옆과 확대 구도의 카메라는 이동 방향과 직각이고 해가 카메라 뒤에 있다.
- 록온이 없는 동작은 `(-1500, 0)`에서 시작한다. 도구는 이동 경로를 캡슐 트레이스로 확인하고, 막히면 찍지 않는다.
- 록온 동작은 더미에서 12m 떨어진 원 위에서 시작한다. 촬영 중간에 해가 카메라 바로 뒤에 오도록 출발 각도를 정한다.
- 카메라는 PIE 폰의 캡슐에 붙인 `CameraComponent`다. PIE를 끄면 사라진다. 위 구도의 카메라는 방향을 월드에 고정한다.
- 위 구도는 가운데 정사각형에 한 변 420cm를 담는다. 확대 구도는 발이면 한 변 150cm, 손이면 200cm를 담는다. 세 구도 모두 잰 세로 시야각으로 거리를 정한다.
- 확대 구도의 카메라는 캡슐을 따라가지 않는다. 시작할 때 본이 바닥에서 40cm 안이면 발, 아니면 손으로 본다. 구르기는 화면에 들어오지 않으므로 옆 구도로 본다.
- 도구는 녹화하는 동안 `t.MaxFPS`를 50으로 두고 끝나면 되돌린다.
- 도구는 록온 같은 탭 입력을 0.1초 누른다. 결과의 `handledTicks`가 0이면 세 번까지 다시 누른다.
- 도구는 녹화 시작 0.15초와 화면 가장자리 4픽셀(녹화 표시 테두리)을 잘라 낸다.
- 영상의 가로는 1288픽셀이다. 세로는 PIE 창의 비율을 따른다.
- 프레임 조건을 못 채우면 도구는 최대 세 번 다시 찍는다. 조건은 `achievedFrameRate` 45 이상, `droppedFrameCount` 0, 초당 30프레임 이상, 긴 변 1280 이상, 이웃한 프레임 간격이 평균의 2배 이하다.
- 끝내 못 채우면 도구는 영상을 만들지 않고 JSON의 `reasons`에 이유를 남긴다.
- 느린 재생본은 보통 속도 영상과의 이동 거리 차이가 3cm 이하여야 한다. 끝내 못 채우면 `_slow` 영상을 만들지 않는다.

#### 옆 구도의 거리

옆 구도는 화면 가운데의 정사각형(한 변이 영상의 세로 길이)에 동작을 담는다. 정사각형의 한 변은 카메라가 겨눈 점의 거리에서 잰 길이다.

| `frame` | 정사각형의 한 변 | 겨누는 높이(바닥 위) | 담는 동작 |
|---|---|---|---|
| `full` | 430cm | 133cm | 약공격 3연타, 구르기, 백스텝, 달리기 |
| `body` | 310cm | 113cm | 달리기, 백스텝. 공격과 구르기는 잘린다 |
| `dragon` | 6000cm | 500cm | 드래곤의 대기, 걷기, 90도 회전. 카메라는 `anchor`에 붙고 루트에서 꼬리 쪽으로 900cm 뒤를 겨눈다. 위 구도도 한 변 6000cm다. 날개를 편 동작(6334cm)은 잘린다 |

- 카메라는 겨눈 점을 8.3도 내려다본다. 바닥 격자가 보인다.
- 엔진은 세로 시야각을 카메라의 16:9 비율로 정한다(`AspectRatio_MaintainYFOV`). PIE 창의 비율은 세로 시야각을 바꾸지 않는다.
- 도구는 화면에 점 하나를 투영해 세로 시야각을 잰다. JSON의 `camera.tan_v`가 잰 값이다.
- `full`과 `body`의 값은 2026-12-08에 뼈, 검, 방패의 위치를 매 틱 기록해 정했다.
- `dragon`의 값도 재서 정했다(자료는 저장소에 없다).
- 망토와 투구 장식은 천 시뮬레이션이라 기록에 들어가지 않았다. 프레임을 뽑아 눈으로 확인했다.
- 걷기는 재지 않았다. 걷기를 `body`로 찍으면 정사각형 안에 드는지 프레임을 뽑아 확인한다.
- 공격, 구르기, 무기가 바뀌면 이 값으로 다시 찍어 정사각형 안에 드는지 확인한다.
- 사용자는 2026-12-09에 `full` 하나를 표준으로 정했다. `body`는 달리기나 백스텝을 크게 볼 때만 쓴다.

#### 촬영 결과

| JSON 키 | 뜻 |
|---|---|
| `reasons` | 영상을 만들지 않은 이유. 비어 있으면 통과다 |
| `frame_game_times` | 프레임마다의 게임 시간. 표시 시각에 시간 배율을 곱했다 |
| `input_start_game_in_video` | 영상 안에서 첫 입력을 누른 게임 시각 |
| `travel_cm` | 첫 입력부터 멈출 때까지 캡슐이 간 거리 |
| `travel_diff_cm` | 느린 재생본에만 있다. 보통 속도 영상과의 거리 차이 |
| `pelvis_screen` | 녹화를 시작할 때 골반의 화면 위치. 가로와 세로의 비율이다 |
| `frame` | 옆 구도의 `frame` 값. 다른 구도에서는 `null`이다 |
| `camera` | 카메라의 상대 위치, 피치, 시야각. 잰 세로 시야각(`tan_v`), 계산값(`expected_tan_v`), 정사각형의 한 변(`square_cm_at_aim`)이 있다 |
| `time_conversion_error` | 표시 시각에 배율을 곱한 값과 실제 게임 시간의 최대 차이 |
| `attempt_log` | 시도마다의 결과 |

`capture`의 반환값 `editor`에 원상 복구 확인이 있다. 확인하는 것은 PIE 꺼짐, 저장하지 않은 패키지, 에디터 레벨의 액터, `t.MaxFPS`다.

#### 합성 호출 예

셸에서 부른다. 도구는 영상 옆의 JSON을 읽는다. 시각은 첫 입력부터 잰 게임 시간이다.

```powershell
python SourceArt/Authoring/VisualReview/compose.py compare <이전>.mp4 <이후>.mp4 --ac AC10 --move run --view side --title "달리기 발 미끄러짐" --caption "디딘 발이 격자 위에서 밀리는지 본다" --label-before "고치기 전" --label-after "고친 뒤"
python SourceArt/Authoring/VisualReview/compose.py still <영상>.mp4 --at 1.2 --out still.png
python SourceArt/Authoring/VisualReview/compose.py sheet <영상>.mp4 --start 0.5 --step 0.1 --count 8 --out sheet.png
python SourceArt/Authoring/VisualReview/compose.py still <영상>.mp4 --at 1.2 --out still_square.png --square
```

- `compare`는 두 영상을 첫 입력 시각에 맞춰 좌우로 붙인다. 길이는 짧은 쪽에 맞춘다.
- `compare`의 칸 라벨은 `--label-before`, `--label-after`에 준 글자다. 주지 않으면 "이전", "이후"를 쓴다.
- `compare`의 파일 이름은 `<AC>_before_after_<동작>_<구도>.mp4`다. `<AC>`는 `--ac`에 준 수용 기준 번호다. 폴더는 `--out-dir`이고, 비우면 이후 영상의 폴더다.
- `still`은 고른 시각의 PNG 한 장을 만든다. `sheet`는 일정 간격의 프레임을 한 줄로 붙인 PNG를 만든다.
- `still`과 `sheet`에 `--square`를 주면 가운데 정사각형만 남긴다.
- `compare`와 `--square`가 없는 `sheet`는 영상을 줄이기만 한다.

#### 알려진 제약

- 느린 재생본의 이동 거리는 보통 속도 영상과 몇 cm 다르다. 2026-12-08에 걷기 0.03~0.17cm, 달리기 1.11~1.55cm, 질주 0.97~1.57cm였다.
- 보통 속도 영상끼리도 같은 입력의 거리가 2cm 넘게 흔들린다. 달리기 3.5초 다섯 번이 1493.4~1497.5cm였다.
- 질주의 길게 누르기는 실제 시간으로 잰다. 도구는 느린 재생본에서 `IA_Dodge`를 늦게 눌러 질주 시작의 게임 시각을 맞춘다.
- 이동 입력이 둘 이상인 테이크는 느린 재생본에서 한 번 누름으로 합쳐진다. 3cm 검사가 이 영상을 거부한다.
- 입력을 시각으로 넣은 약공격 3연타와 구르기 두 번은 느린 재생본이 3cm 검사에서 거부됐다(2026-12-08).
- PIE 창이 좁아져 긴 변이 1280 아래로 떨어지면 도구가 영상을 거절한다.
- PIE 창이 너무 커도 프레임 조건을 못 채운다. 2026-12-10에 PIE 2491×1182는 34~46fps였고, 1370×692는 약 49fps로 통과했다. 긴 변이 1280을 조금 넘게 창을 줄이고 찍는다.
- 옆과 확대 구도의 카메라는 캐릭터와 함께 움직인다. 미끄러짐은 디딘 발과 바닥 격자를 견줘 본다.
- 록온 중에도 붙인 카메라로 찍힌다. JSON의 `locked_on_end`가 녹화 끝의 록온 상태다.
- PIE에 액터를 스폰하는 길이 없어서 카메라를 폰에 붙인다. 폰이 아닌 대상을 찍으려면 도구를 넓힌다.
- 도구는 `Sandbox`를 가정한다. 시작 위치 `(-1500, 0)`, 더미 이름 `TrainingDummy`, `DirectionalLight` 하나가 그 가정이다.

## 패키징 빌드

이 절은 Win64 Development 패키징과 패키징 빌드의 실행 확인 절차다. 명령은 PowerShell에서 자기 작업 공간의 루트를 작업 폴더로 실행한다. 메인 워크스페이스의 경로를 박아 쓰지 않는다. 다른 작업 공간의 출력을 지우거나 그 프로젝트를 쿠킹하게 된다. 패키징 빌드의 화면은 확인하지 않는다.

```powershell
$ws = (git rev-parse --show-toplevel) -replace '/', '\'
$pkg = "$ws\Saved\Packages\Win64-Development"
$out = "$ws\context\out\package"
New-Item -ItemType Directory -Force $out | Out-Null
```

### 전제

- 에디터가 꺼져 있다. 켜져 있으면 저장하지 않은 변경이 없는지 확인한 뒤 끈다. 끄는 방법은 위 "에디터를 끌 때"에 있다.
- 새 `.cpp`나 빌드 설정을 고쳤으면 커밋한 뒤 패키징한다. 커밋 전에는 유니티 빌드 충돌이 가려진다.
- 쿠킹 대상은 `Config/DefaultGame.ini`의 `[/Script/UnrealEd.ProjectPackagingSettings]`에 있다. `+MapsToCook`은 `Sandbox`, `Arena`, `Title/Title` 세 줄이다.
- 테스트용 코드(`Source/BossFight/Tests/`)는 `WITH_EDITOR` 가드 안에 있어 게임 타깃에 들어가지 않는다.
- 게임 타깃은 가드와 상관없이 이 폴더의 파일을 컴파일하지 않는다. 게임 타깃의 유니티 파일에 이 폴더의 파일이 없다(2026-12-22 확인).

### 쿠킹 범위

- `MapsToCook`이 없고 `-map`도 없으면 5.9 쿠커는 `GameDefaultMap`과 그 참조만 쿠킹한다. 시작 패키지와 엔진·플러그인 패키지가 더해진다. 2026-12-05에 `GameDefaultMap`이 `Sandbox`일 때 쿠킹 648개로 확인했다.
- 지금 `GameDefaultMap`은 `Title`이다(Q-006). 2026-12-22에 `MapsToCook` 세 줄로 쿠킹 1217개였다. 2026-12-19에는 1169개였다. 그 뒤에 더한 에셋이 쿠킹 대상에 들었다.
- `MapsToCook`에 맵을 더하면 그 맵이 `GameDefaultMap`에 더해져 쿠킹된다. 이 설정이 쿠킹 대상을 정한다.
- 쿠킹 뒤 `Saved/Cooked/Windows/BossFight/Metadata/ReferencedSet.txt`에서 `/game/`으로 시작하는 줄이 프로젝트 패키지 목록이다.
- 패키지 안의 목록은 아래 명령으로 얻는다. 맵은 `Arena.umap`, `Sandbox.umap`, `Title/Title.umap`, 엔진의 `Entry.umap` 네 개여야 한다.

```powershell
& "G:\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealPak.exe" "$pkg\BossFight\Content\Paks\BossFight-Windows.utoc" -List > "$env:TEMP\utoc-list.txt"
Select-String -Path "$env:TEMP\utoc-list.txt" -Pattern '\.umap"'
```

### 패키징

1. 이전 출력을 지운다.

```powershell
Remove-Item -Recurse -Force "$ws\Saved\Packages" -ErrorAction SilentlyContinue
```

2. PSO 목록을 놓고 패키징한다. 2분을 넘을 수 있으므로 백그라운드로 돌린다. 목록은 아래 "PSO 목록"에 있다.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File "$ws\Tools\Update-PsoList.ps1" -Place
& "G:\Epic Games\UE_5.9\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$ws\BossFight.uproject" -noP4 -platform=Win64 -clientconfig=Development -build -cook -stage -pak -archive "-archivedirectory=$pkg" -unattended -utf8output *> "$out\package.log"
```

어느 에디터든 Live Coding이 켜져 있으면 `-build` 단계가 실패한다. 이때는 위 명령에 `"-UbtArgs=-WaitMutex -NoHotReloadFromIDE"`를 더한다. 까닭은 [workspaces.md](../workspaces.md)의 "빌드"에 있다.

3. 종료 코드가 0이고 로그 끝에 `BUILD SUCCESSFUL`이 있는지 확인한다. 로그에 `Success - 0 error(s), 0 warning(s)`도 있어야 한다.

- 2026-12-05의 소요 시간은 65초다(셰이더와 DDC가 데워진 상태). 셰이더를 새로 컴파일하는 쿠킹은 192초였다. 2026-12-19에는 123초, 2026-12-22에는 97초였다.
- 실행 파일은 `$pkg\BossFight.exe`다.
- 쿠킹 중간 산물은 `Saved/Cooked/`와 `Saved/StagedBuilds/`에 남는다. Git에 올라가지 않는다.
- 쿠킹 로그의 개수는 `Cooked packages <N> Packages Remain 0 Total <N>` 줄이다.

4. 목록이 들어갔는지 본다. 종료 코드가 1이면 빠진 것이다.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File "$ws\Tools\Update-PsoList.ps1" -Check -Package $pkg
```

### PSO 목록

게임은 켤 때 PSO 목록에 있는 셰이더 조합을 미리 만든다(Q-175). 목록에는 싸움에 쓰인 조합이 모두 들어 있다. 엔진의 PSO 프리캐싱은 일부를 놓치고 일부를 늦게 만들어, 처음 그리는 프레임이 길어진다.

- 목록은 `BossFightShared\PsoList\BossFight_PCD3D_SM6.spc`에 있다. 에셋 이름이 들어 있어 공개 저장소에 넣지 않는다. 쿠킹은 `Build\Windows\PipelineCaches`에서 읽는다. `-Place`가 그리로 복사한다.
- 목록이 없거나 낡아도 패키징과 게임은 된다. 맞지 않는 항목은 빠지고, 그 조합은 처음 그릴 때 만든다.
- 목록은 DirectX 12(SM6)와 기록한 품질 설정(Epic)에 맞는다. 다른 설정에서는 프리캐싱만 듣는다.
- 드라이버가 만든 셰이더는 `%LOCALAPPDATA%\D3DSCache`에 실행 파일의 경로마다 따로 쌓인다. 같은 실행 파일도 새 경로에서 켜면 첫 실행이 되고, 고정한 경로에서 다시 켜면 두 번째 실행이 된다(2026-12-31, 해시가 같은 파일 셋으로 확인). 첫 실행은 새 경로에서만 잴 수 있다.

머티리얼, 이펙트, 렌더링 설정(`r.`로 시작하는 값과 후처리), 엔진 버전 가운데 하나가 바뀌면 다시 기록한다. 출시할 패키지를 만들기 전에도 다시 기록한다.

1. 패키징한다. 낡은 목록이 있어도 된다. 기록은 패키지 안의 목록을 쓰지 않는다.
2. 기록한다. 봇이 다섯 판을 싸우고, 스크립트가 목록을 만들어 놓는다. 10분쯤 걸리고 촬영 잠금을 쥔다.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File "$ws\Tools\Update-PsoList.ps1" -Record -Package $pkg
```

3. 다시 패키징하고 `-Check`로 확인한다.

타이틀의 `Start`는 준비가 끝날 때까지 기다린다. 기다리는 시간의 상한은 `UBFTitleSettings::MaxShaderPrepSeconds`다. 로그의 `BFTitleHUD shader prep` 줄에 기다린 시간과 남은 수가 있다.

### 실행과 종료

맵 인자 없이 띄우면 `GameDefaultMap`인 `Title`이 열린다. 아래 명령은 첫 인자로 `Arena`를 열어 "스폰 확인"을 한다. 타이틀은 아래 "타이틀 확인"에서 맵 인자 없이 따로 띄운다.

폴더 루트의 `BossFight.exe`는 `BossFight\Binaries\Win64\BossFight.exe`를 띄우는 실행기다. 실행기를 죽여도 자식이 남는다. 끌 때는 자기 패키지 폴더(`$pkg`)에서 뜬 프로세스만 고른다. 이름으로 모두 끄면 다른 작업 공간의 게임도 꺼진다.

```powershell
$cmds = 'obj list class=BP_GameMode_C, obj list class=BP_PlayerCharacter_C, obj list class=BFAbilitySystemComponent, GetAll BFCombatAttributeSet MaxHP, GetAll BFCombatAttributeSet HP, GetAll BFPlayerAttributeSet MaxStamina, GetAll BFPlayerAttributeSet Stamina'
$args = @('/Game/_BossFight/Maps/Arena', '-windowed', '-ResX=1280', '-ResY=720', '-log', "-abslog=$out\run.log", "-ExecCmds=`"$cmds`"")
function Get-OwnGame { Get-Process BossFight -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$pkg\*" } }
$stub = Start-Process "$pkg\BossFight.exe" -ArgumentList $args -PassThru
Wait-Process -Id $stub.Id -Timeout 3 -ErrorAction SilentlyContinue
$child = Get-OwnGame | Where-Object Path -like '*Binaries*' | Select-Object -First 1
$null = Wait-Process -Id $child.Id -Timeout 60 -ErrorAction SilentlyContinue
$child.Refresh(); "alive_after_60s=$(-not $child.HasExited)"
Get-OwnGame | Stop-Process -Force
$t = Get-Date; while ((Get-OwnGame) -and ((Get-Date) - $t).TotalSeconds -lt 15) {}
"remaining=$((Get-OwnGame | Measure-Object).Count)"
```

- `alive_after_60s=True`와 `remaining=0`이어야 한다.
- 입력은 넣지 않는다. 창을 클릭하면 `LogBossFight: ... input tag pressed InputTag.Attack.Light` 줄이 남는다. 이 줄은 오류가 아니다.
- 프로세스는 강제 종료 직후 잠시 남는다. 위 반복문이 최대 15초 기다린다.

### 프레임 제한

게임은 60fps를 넘지 않는다. `Config/DefaultEngine.ini`의 `[/Script/Engine.Engine]`이 프레임 범위의 위와 아래를 모두 60으로 둔다. 테스트 `BossFight.Config.FrameRateCap`이 이 값을 본다.

- `-game` 실행과 패키징 빌드에 걸린다. 에디터의 PIE와 자동화 테스트에는 걸리지 않는다. PIE를 60으로 보려면 콘솔에서 `t.MaxFPS 60`을 부르고, 끝나면 `t.MaxFPS 0`으로 되돌린다.
- 성능의 여유를 재려면 실행 인자 `-novsync`를 주고 `-ExecCmds`에 `t.MaxFPS 1000`을 넣는다. 0보다 큰 `t.MaxFPS`가 이 제한보다 앞선다. `-novsync`가 없으면 모니터의 주사율에 묶인다.
- `t.MaxFPS`를 설정 파일에 두지 않는다. 엔진이 시작할 때 저장된 사용자 설정(`GameUserSettings.ini`)의 `FrameRateLimit`으로 덮는다. 그 값은 한 번 실행한 PC에서 0(제한 없음)이다(2026-12-23 확인).

### 다른 작업과 섞이지 않은 측정

1% low와 긴 프레임은 패키지한 게임으로, 같은 PC에서 다른 작업이 돌지 않을 때 잰다.

- 에디터 실행 파일의 `-game`으로 재지 않는다. 가비지 컬렉션 한 번이 37~54ms였다. 파이썬 플러그인이 그 안에서 약 18ms를 썼다. 패키지에서는 0.5~3.0ms다(2026-12-30).
- 재는 동안 파이썬으로 모든 객체를 훑거나 캐릭터를 순간 이동시키지 않는다. 그 프레임이 길어진다.
- 다른 워크트리가 빌드하거나 셰이더를 컴파일하거나 영상을 만들면 그 값을 버린다. 같은 패키지의 고속 낙하가 조용할 때 71.0fps와 87.5fps, 바쁠 때 40.3~59.8fps였다(1% low, 1440p Epic, 제한 없음, 2026-12-30).

### 수직 동기화

패키징 빌드와 `-game` 실행은 수직 동기화를 켠 채 시작한다. `Config/DefaultEngine.ini`의 `[SystemSettings]`가 `r.VSync=1`을 둔다. 테스트 `BossFight.Config.VSync`가 이 값을 본다.

- 저장된 사용자 설정의 `bUseVSync`가 `False`여도 켜진다. 엔진은 `[SystemSettings]`에 `r.VSync`가 있으면 저장된 값을 쓰지 않는다.
- 성능을 잴 때는 `-novsync`로 끈다. 켜 두면 GPU가 클럭을 낮춰 GPU 시간이 길게 나올 수 있다. 가만히 선 장면에서 끄면 2790MHz에 7.4ms, 켜면 1320MHz에 11.3ms였다(2026-12-28, RTX 4090, 2560×1440 창).
- 지금 값은 콘솔에서 `r.VSync`를 불러 본다. `-csvCaptureFrames`로 시작한 CSV의 메타데이터 `vsyncenabled`는 켜져 있어도 `0`이므로 쓰지 않는다.
- 에디터는 `[SystemSettings]`를 읽지 않아 꺼져 있다. PIE를 찢어짐 없이 보려면 콘솔에서 `r.VSyncEditor 1`과 `t.MaxFPS 60`을 부른다. 끝나면 둘 다 `0`으로 되돌린다.
- `r.VSyncEditor`를 켠 채로 촬영하거나 프레임을 재지 않는다. 상한을 풀어도 PIE가 주사율에 묶인다. 프레임 시간의 중앙값이 10~12ms에서 16.7ms로 바뀌었다(2026-12-28, 60Hz 모니터).

### 반투명의 해상도

드래곤이 불을 뿜는 동안에만 반투명을 절반 해상도로 그린다. 구조는 [overview.md](../../architecture/overview.md)의 "불을 뿜는 동안의 해상도"에 있다.

- 켜고 끌 때마다 로그 `BFFireResolution halved=… percentage=…`가 남는다. 그림이나 프레임을 견줄 때 이 줄로 때를 찾는다.
- 바꾸기 전과 견주려면 콘솔에서 `r.SeparateTranslucencyScreenPercentage 100`을 부른다. 콘솔에서 정한 값이 게임의 값보다 앞서서, 그 뒤로는 불에도 낮아지지 않는다. 되돌리려면 `UnsetCVar r.SeparateTranslucencyScreenPercentage`을 부르거나 다시 켠다.

### 혼자 싸우는 봇

`Tools/Run-FightBot.ps1`이 패키지를 띄우면 봇이 드래곤과 다섯 판을 싸우고 게임을 끈다. 판의 길이, 승패, 드래곤이 쓴 공격, 끊긴 프레임을 JSON 한 파일에 적는다. 에디터는 쓰지 않는다.

```powershell
Set-Content "$pkg\BUILD.txt" "$(Get-Date -Format 'yyyy-MM-dd')-$(git -C $ws rev-parse --short HEAD)"
powershell -NoProfile -ExecutionPolicy Bypass -File "$ws\Tools\Run-FightBot.ps1"
```

- 패키징한 직후에 `BUILD.txt`를 쓴다. 기록에 남는 커밋이 여기서 온다. 없으면 스크립트가 거절한다.
- 인자와 종료 코드는 스크립트의 머리 주석에 있다. 봇의 인자는 `Source/BossFightTuning/BFFightBotSubsystem.cpp`의 `FBFFightBotOptions::Read`에 있다.
- 봇은 화면을 덮은 검정이 다 걷히고 0.75초 뒤에 첫 입력을 낸다. 첫 시작, 재도전, 인트로 뒤가 같다. 로그의 `BFFightBot first move` 줄에 그 시각이 남는다.
- 가운데 한 판은 무적을 풀고 진다. 나머지 판에서는 맞으면 반응하지만 HP가 줄지 않는다.
- 도는 동안 촬영 잠금을 쥔다. 잠금이 있으면 시작하지 않는다.
- 게임은 출력 폴더의 `user/`를 자기 사용자 폴더로 쓴다. 사용자의 설정과 저장 파일을 읽거나 쓰지 않는다.
- 끊긴 프레임은 33.3ms를 넘은 프레임이다. 1% low는 가장 느린 1% 프레임의 평균 길이를 fps로 바꾼 값이다.
- 드래곤 HP가 90초 동안 줄지 않거나 한 판이 15분을 넘으면 막힘으로 끝난다. 그때의 자리와 상태가 기록의 `stall`에 남는다.
- 판이 끝날 때마다 기록을 다시 쓴다. 게임이 크래시하면 `result`가 `unfinished`로 남고 스크립트가 실패로 끝난다.
- 수직 동기화를 끈 채로 잰다. 스크립트가 게임에 `-novsync`를 주고, 기록의 `r.VSync`가 0이 아니면 실패로 끝난다. 켠 채로 재려면 `-Window -VSync`를 준다.
- 화면을 숨긴 채 재도 된다. 창을 띄운 판과 견주면 프레임 시간의 중앙값은 16.67ms로 같고 GPU 시간의 차이는 0.1~0.5ms다(2026-12-27, RTX 4090).
- 기록의 `renderScalePercent`는 3D 장면을 그리는 해상도의 비율이다. 2560×1440에서 엔진의 기본값은 61%다.
- 다섯 판에 안 나온 드래곤 공격은 `unusedAttacks`에 남는다. 다른 싸움은 `-GameArgs:-BFBotSeed=<수>`로 만든다.
- 화면을 그리지 않는 `-nullrhi`에서는 봇이 이기지 못한다. 플레이어의 자세가 갱신되지 않아 칼이 맞지 않는다.

#### Gauntlet으로 돌리기

`Tools/Run-Gauntlet.ps1`은 같은 봇을 엔진의 테스트 틀인 Gauntlet(`RunUAT RunUnreal`)으로 돌린다. 통과와 실패만 알면 되는 확인에는 `Run-Gauntlet.ps1`을 쓰고, 프레임 시간을 재거나 CSV를 볼 때는 `Run-FightBot.ps1`을 쓴다.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File "$ws\Tools\Run-Gauntlet.ps1" -Fights 2
```

| 항목 | `Run-FightBot.ps1` | `Run-Gauntlet.ps1` |
|---|---|---|
| 게임을 띄우고 끝을 판정하는 쪽 | 스크립트 | Gauntlet과 `Build/Scripts/`의 C# 테스트 |
| 크래시와 막힘 | 실패 | 실패 |
| 느린 판 | 기록만 한다 | 기준을 넘으면 실패 |
| 엔진의 CSV | `-Csv` | 없음 |
| 다른 패키징과 동시에 돌리기 | 된다 | 안 된다. `RunUAT`는 엔진마다 하나만 돈다 |

- 판의 평균이 58fps 아래이거나 50ms를 넘은 프레임이 있으면 실패한다. `-MinAverageFps`와 `-MaxFrameMs`로 바꾼다.
- 실패하면 까닭이 출력의 끝과 출력 폴더의 `result.txt`에 한 줄로 나온다. 종료 코드는 152다.
- 크래시 뒤에 게임이 꺼지지 않고 멈추는 때가 있다. 테스트는 60초를 기다린 뒤 게임을 끄고 크래시로 끝낸다.
- 크래시는 `-ExecCmds "debug crash"`로, 막힘은 `-GameArgs:-BFBotHoldAttacks`로 일부러 낸다.
- C# 테스트를 고치면 다음 실행이 다시 컴파일한다. 게임을 띄우지 않고 컴파일만 하려면 `RunUAT.bat -CompileOnly "-ScriptsForProject=$ws\BossFight.uproject"`를 부른다.
- C# 프로젝트는 엔진을 DLL로만 참조한다. 엔진 프로젝트를 참조하면 설치 폴더 안에서 다시 빌드될 수 있다.
- Gauntlet의 기본 테스트(`DefaultTest`)는 쓰지 않는다. 시작 전에 패키지의 `BossFight/Saved`를 지우고, 사용자 PC에서는 로그 창을 띄운다.

### 로그 확인

로그는 `-abslog`로 정한 파일이다. 반드시 `-abslog`를 지정한다. 크래시, Fatal, ensure는 아래 명령으로 찾는다. 결과가 없어야 한다.

```powershell
Select-String -Path "$out\run.log" -Pattern 'Fatal|ensure|Assertion failed|Unhandled Exception|Critical error'
```

### 스폰 확인

`-ExecCmds`의 콘솔 명령은 맵 로드 직후 첫 프레임(`[0]`)에 실행된다. 게임 코드를 더하지 않고 로그에 남는다. 아래 줄을 찾는다.

| 확인할 것 | 로그에서 찾을 줄 | 기대값 |
|---|---|---|
| 맵 | `LogLoad: LoadMap: /Game/_BossFight/Maps/Arena?Name=Player` | 같음 |
| 게임 모드 | `LogLoad: Game class is 'BP_GameMode_C'` | 같음 |
| 폰 | `Obj List: class=BP_PlayerCharacter_C` 다음 줄 | 1개 |
| ASC | `BFAbilitySystemComponent ... BP_PlayerCharacter_C_<번호>.AbilitySystemComponent` | 2개. 폰과 `BP_Dragon_C_0`이 하나씩 소유 |
| MaxHP | `CombatAttributes.MaxHP = (...CurrentValue=671.333374)` | 671.33 |
| HP | `CombatAttributes.HP = (BaseValue=671.333374,CurrentValue=671.333374)` | MaxHP와 같음 |
| MaxStamina | `PlayerAttributes.MaxStamina = (...CurrentValue=126.000000)` | 126 |
| Stamina | `PlayerAttributes.Stamina = (BaseValue=126.000000,CurrentValue=126.000000)` | MaxStamina와 같음 |

MaxHP와 MaxStamina의 `BaseValue`는 `CurrentValue`와 같다. 즉시 초기화 이펙트가 값을 정하기 때문이다. `GetAll BFCombatAttributeSet`은 드래곤 줄(`BP_Dragon_C_0`, 4000)도 낸다. 위 값은 폰의 줄이다. 2026-12-22에 다시 확인했다. 드래곤의 값은 2026-12-26에 2400에서 4000으로 바꿨다(Q-045).

### 타이틀 확인

맵 인자 없이 띄워 게임이 `Title`에서 시작하는지 본다. "실행과 종료"의 명령에서 `$cmds`와 `$args`만 아래로 바꾸고 나머지는 같다. 60초 뒤 `alive_after_60s=True`와 `remaining=0`, "로그 확인"의 결과 없음도 같다.

```powershell
$cmds = 'obj list class=BP_TitleGameMode_C, obj list class=BP_PlayerCharacter_C, obj list class=BFHUD, obj list class=BFTitleHUD, obj list class=WBP_TitleScreen_C'
$args = @('-windowed', '-ResX=1280', '-ResY=720', '-log', "-abslog=$out\run.log", "-ExecCmds=`"$cmds`"")
```

| 확인할 것 | 로그에서 찾을 줄 | 기대값 |
|---|---|---|
| 맵 | `LogLoad: LoadMap: /Game/_BossFight/Maps/Title/Title?Name=Player` | 같음 |
| 게임 모드 | `LogLoad: Game class is 'BP_TitleGameMode_C'` | 같음 |
| 타이틀 화면 | `LogBossFight: BFTitleHUD title screen=WBP_TitleScreen_C_<번호> active=1 menus=1 settings=DA_TitleScreen name='BossFight'` | 같음 |
| 플레이어 캐릭터 | `Obj List: class=BP_PlayerCharacter_C` 다음 줄 | 0개 |
| 게임 HUD | `Obj List: class=BFHUD` 다음 줄 | 0개 |
| 타이틀 HUD와 화면 | `Obj List: class=BFTitleHUD`, `class=WBP_TitleScreen_C` 다음 줄 | 1개씩 |

2026-12-22에 위 값을 다시 확인했다.

### 플레이테스트 빌드

사용자가 플레이할 빌드는 항상 `BossFightShared\Builds\current`에 둔다. Windows 방화벽은 허용 여부를 실행 파일의 전체 경로로 기억한다. 폴더 이름이 바뀌면 허용 창이 다시 뜬다. Development 빌드는 엔진의 Trace 제어 포트(TCP 1985)를 연다.

1. 위 확인을 모두 통과한 패키지를 준비한다.
2. `Builds\current`에서 뜬 게임이 있으면 사용자에게 꺼 달라고 한다.
3. 아래 명령으로 이전 빌드의 이름을 되돌리고 새 빌드를 복사한다.

```powershell
. Tools\lib\BossFightTools.ps1
$builds = Join-Path (Get-BFSharedRoot) 'Builds'
$current = "$builds\current"
$name = "$(Get-Date -Format 'yyyy-MM-dd')-$(git rev-parse --short HEAD)"
if (Test-Path $current) { Rename-Item $current (Get-Content "$current\BUILD.txt" -TotalCount 1) -ErrorAction Stop }
Copy-Item -Recurse $pkg $current -ErrorAction Stop
Set-Content "$current\BUILD.txt" $name
```

- `BUILD.txt`의 첫 줄은 패키징한 날짜와 커밋이다. 패키징한 커밋이 `HEAD`가 아니면 `$name`에 그 커밋을 직접 적는다.
- 사용자에게는 `Builds\current\BossFight.exe`와 `BUILD.txt`의 이름을 함께 알린다.
- 이전 빌드를 이름을 바꾼 폴더에서 켜면 허용 창이 다시 뜰 수 있다.
- 작업 공간 안의 출력은 `$pkg` 경로를 그대로 쓴다. 폴더 이름에 커밋을 넣지 않는다.
- 재거나 찍으려고 켜는 패키지도 `$ws\Saved\Packages\Win64-Development`에서만 켠다. 일감 번호를 붙인 폴더에서 켜면 켤 때마다 새 경로가 되어 사용자 화면에 허용 창이 뜬다(사용자, 2026-12-31).
- 패키지가 여럿이면 이름을 붙인 폴더에 보관한다. 켜기 전에 그 폴더의 이름을 `Win64-Development`로 바꾸고, 끈 뒤에 되돌린다. 같은 드라이브라 바로 바뀐다. `BossFight\Binaries\Win64\BossFight.exe`까지의 나머지 경로도 같아야 하므로, 아카이브가 만든 `Windows` 폴더를 옮긴다.
- 첫 실행을 재느라 새 경로가 꼭 필요하면, 켜기 전에 허용 창이 뜬다는 것을 보고해 사용자에게 알린다.
- 이 포트는 명령줄로 끌 수 없다. 설치한 엔진이라 엔진의 빌드 설정(`UE_TRACE_ALLOW_TCP_CONTROL`)도 바꾸지 못한다.

### 알려진 경고

2026-12-05에 경고는 두 건이다. 둘 다 엔진 출처다. 쿠킹 단계의 경고는 0건이다. 2026-12-19에는 패키징 로그에 경고가 없었다. UAT가 에디터 타깃(`BossFightEditor`)도 함께 빌드했지만 Fab 경고는 나오지 않았다. 실행 로그에는 `LogToolsetRegistry` 한 건만 나왔다. 2026-12-22에도 같았다.

| 단계 | 줄 | 처리 |
|---|---|---|
| 빌드(UBT) | `Warning: Plugin 'Fab' does not list plugin 'ToolsetRegistry' as a dependency, but module 'FabToolset' depends on module 'ToolsetRegistry'.` | 엔진의 Fab 플러그인이 낸다. 고치지 않는다. 게임 타깃만 빌드하면 나오지 않는다 |
| 패키징 빌드 실행 | `LogToolsetRegistry: Warning: Unable to register Toolset PerfToolset.CsvProfilerToolset: invalid tool list` | 엔진 플러그인이 낸다. 고치지 않는다 |

- 쿠킹 로그의 `Failed to SetupSDK for platform`과 `Attempting to load config data for ...` 줄은 `Display` 수준이다. 경고로 세지 않는다.
- 위 목록에 없는 경고나 오류가 `Content/_BossFight/`와 `Source/`에서 나오면 실패다.
