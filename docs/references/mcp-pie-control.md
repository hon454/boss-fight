# MCP로 PIE 제어와 캡처

| 항목 | 값 |
|---|---|
| 조사일 | 2026-12-04 |
| 방법 | 켜 둔 UE 5.9 프리뷰 에디터에서 `unreal-mcp` 툴을 직접 실행했다. 템플릿 맵 `Lvl_ThirdPerson`과 `BP_ThirdPersonCharacter`를 썼다. 시간은 에디터 Python의 `time.perf_counter()`로 `call_tool` 앞뒤를 쟀다(MCP 왕복 시간은 빠진다). |
| 증거 | 자료는 저장소에 없다 |

| 표시 | 뜻 |
|---|---|
| 표시 없음 | 실행해 확인했다. |
| 툴 설명 | 툴 설명문만 읽었다. |
| 추정 | 확인하지 않은 판단이다. |

따르는 순서와 인자는 [검증 기준](../developing/code-standards/testing.md)에 있다.

## 요약

| 항목 | 판정 | 조건 |
|---|---|---|
| AC1 PIE 시작·종료 | 된다 | |
| AC2 입력 주입 | 조건부 | `InputToolset`은 누르기·유지·떼기가 한 호출이다. 따로 보내지 못한다 |
| AC3 스크린샷 | 조건부 | 해상도는 뷰포트 크기와 `maxResolution` 중 작은 쪽. 최소화 상태에서는 UI가 빠진다. 파일 저장은 Python 필요 |
| AC4 영상 | 조건부 | 최소화 상태에서는 실패. 소리 없음 |
| AC5 로그 | 된다 | 시각·심각도 인자가 없어 표식과 정규식으로 거른다 |
| AC6 상태 조회 | 된다 | ASC 툴은 PIE 액터를 받는다. ASC 있는 대상은 아직 못 해 봤다 |

## AC1 PIE 시작과 종료

툴은 `EditorToolset.EditorAppToolset`의 `StartPIE`, `StopPIE`, `IsPIERunning`이다.

| 호출 | 걸린 시간 |
|---|---|
| `StartPIE {}` (워밍업 2초) | 2.39초 |
| `StartPIE {"options": {"warmupSeconds": 0}}` | 0.31초 |
| `StopPIE {}` | 0.25초 |

- 워밍업 0으로 시작한 직후 넣은 0.5초 이동 입력이 반영됐다(191.7cm).
- 시작 호출부터 이동 확인까지 0.82초가 걸렸다(입력 0.5초 포함).
- 템플릿 맵은 돌아온 즉시 조작할 수 있다. 무거운 맵은 확인하지 않았다.
- 엔진 로그의 `Play in editor total start time`은 0.24초였다.
- 이미 실행 중이면 `A play session is already running.` 오류가 난다. 꺼져 있는데 종료하면 `A play session is not currently running.` 오류가 난다.
- 툴 설명에 따르면 시작 요청 전체의 제한 시간은 30초이다. `bSimulate`, `playMode`, `startTransform` 옵션이 있다(시험하지 않음).

## AC2 입력 주입

툴은 `InputToolset.InputToolset`의 `ApplyInput(entries, durationSeconds)`와 `IsInputApplied(entries)`이다. 5.9 정식판(CL 61469031)부터 `ApplyInput`은 두 인자를 `request` 하나로 감싸 받는다(2026-12-11). 아래 측정은 그 전 프리뷰에서 했다.

| 입력 | 유지 | 결과 |
|---|---|---|
| `IA_Move` y=1 | 2초 | (0, 0, 302) → (960.2, 0, 92.2), 960cm |
| `IA_Move` y=1 | 0.5초 | 208cm |
| `IA_Move` y=1 | 0초 | 0.1cm (한 틱) |
| `IA_Move` y=-1 | 2초 | 957cm 뒤로 |
| `IA_Jump` | 0.5초 | z 302 → 최고 429 |
| `IA_Jump` | 0초 | z 92 → 최고 220 (탭도 점프) |
| 키 `W` | 1초 | 463cm |
| 키 `Gamepad_LeftY` x=1 | 1초 | 458cm |
| 키 `SpaceBar` | 0.5초 | z 92 → 219 |
| 키 `Gamepad_FaceButton_Bottom` | 0.5초 | z 92 → 219 |

- 유지 시간은 초 단위로 지정된다. `MaxWalkSpeed`는 500이다.
- 2초 이동 거리는 읽는 시점과 시작 상태에 따라 달라진다. 지면에 정지한 상태에서 시작해 반환 0.5초 뒤에 읽으면 955.9~957.0cm였다(새 PIE 5회, `impl-fix/remeasure.json`). 반환 직후에 읽으면 940.9~942.2cm였다. 점프 직후 공중에서 시작하면 869~876cm였다(검증 세션 측정).
- 한 실행에서 1104cm가 나왔고 그때 창이 최소화돼 있었다. 검증 세션이 최소화 상태에서 다시 쟀을 때는 보이는 상태와 같았다(반환 직후 941cm). 1104cm의 원인은 확인하지 못했다.
- 툴 설명은 `key`를 레거시 매핑용이라고 한다. 실제로는 매핑 컨텍스트를 거쳐 Enhanced Input 캐릭터가 움직였다. 키 매핑과 패드 매핑 확인에 쓸 수 있다.
- 여러 `entries`를 한 번에 넣을 수 있다. Python에서 두 `ApplyInput`을 겹쳐 보내면 이동 중 점프가 된다.
- 입력 중 `IsInputApplied`는 액션에 `true`를 돌려줬다.
- 에디터가 포커스가 없거나 최소화돼 있어도 입력은 들어갔다. 최소화한 채 `StartPIE`를 불러도 2.18초에 시작했고 입력이 정상이었다(검증 세션 확인).
- PIE가 아니면 `uses instance dispatch but its dispatch target could not be resolved` 오류가 난다.
- `SlateInspectorToolset`에는 `KeyDown`과 짝이 되는 해제가 있다(툴셋 설명). PIE 캐릭터에 닿는지는 시험하지 않았다.
- 시험하지 않은 것은 `IA_Look`과 우스틱, 2D 키(`Gamepad_Left2D`), 마우스이다.

## AC3 스크린샷

툴은 `SceneCaptureToolset.SceneCaptureToolset.CaptureGameViewport(world, maxResolution)`이다. 두 인자 모두 필수다.

- 긴 변이 `maxResolution`을 넘으면 비율을 유지해 줄인다. 뷰포트보다 키우지는 않는다. 뷰포트가 1260×1203일 때는 7680을 줘도 1260×1203이었다. 뷰포트가 2491×1182일 때는 1280 → 1280×607, 1920 → 1920×911, 7680 → 2491×1182였다.
- 캡처 한 장은 0.21~0.32초가 걸린다.
- 반환은 PNG(`image.data` base64, 약 1.7MB)다. 파일은 남지 않으므로 Python에서 디코드해 저장한다.
- 다른 창이 전체 화면을 덮은 상태에서도 정상으로 찍혔다(`ac3_covered.png`). 덮개 창이 최상위인 것은 캡처 시작 전에 확인했다. 덮개 창은 캡처 뒤에도 떠 있었다. 캡처 순간마다 확인한 것은 아니다.
- 최소화 상태에서는 장면이 새로 그려진 채 찍힌다. 대신 `The UI drawn over the viewport could not be captured; the image shows the scene only.` 경고가 붙는다. 이 상태의 캡처는 HUD 검증에 쓸 수 없다.
- UMG HUD가 실제로 찍히는지는 템플릿에 HUD가 없어 확인하지 못했다(툴 설명에는 찍힌다고 나온다).
- `CaptureEditorViewport`는 PIE 중에도 에디터 월드를 찍는다(툴 설명).

## AC4 영상

순서는 `StartViewportRecording` → 입력 → `StopViewportRecording`이다. `RecordViewport`는 지정 시간 동안 반환하지 않는다(툴 설명).

| 조건 | 해상도 | 길이 | 프레임 | 실제 fps | 누락 |
|---|---|---|---|---|---|
| `frameRate` 60 | 1260×1204 | 4.82초 | 279 | 57.9 | 0 |
| `frameRate` 0 (모든 프레임) | 1260×1204 | 4.84초 | 356 | 73.6 | 0 |
| 60, 창이 가려짐 | | 3.00초 | 176 | 58.7 | 0 |
| 60, 최소화 | | | | 실패 | |
| 60, 뷰포트 2491×1182, 5회 | 1280×606 | 약 3초 | 159~163 | 53.2~54.5 | 0 |

- 실제 fps는 뷰포트 크기와 에디터 부하에 따라 달라진다. 위의 앞 세 줄은 뷰포트 1260×1204에서 잰 값이다. 뷰포트 2491×1182에서 검증 세션은 60 지정 53.7~54.7fps, 0 지정 62.2fps를 얻었다.
- 영상은 H.264 MP4이고 오디오가 없다. 위 값은 에디터에 포커스가 없는 상태에서 잰 값이다.
- 최소화 실패 메시지는 `The viewport presented no frames while recording; nothing was saved.`이다.
- 60fps면 카메라 움직임, 동작 전환, 수 프레임 길이의 히트스톱을 눈으로 볼 수 있다고 본다(추정, 실제 전투로 확인하지 않음). 프레임 간격이 정확히 일정한지는 확인하지 않았다.
- `frameRate` 기본값은 15다.
- 원본은 `Saved/Recordings/`에 생기고 용량 한도를 넘으면 오래된 것부터 지워진다(툴 설명).
- 프레임은 `MediaToolset`의 `GetVideoInfo`, `SkimVideo`, `SampleFrames`(호출당 최대 30장)로 읽는다.

## AC5 로그

툴은 `ConsoleToolset.LogsToolset.GetLogEntries(logCategory, pattern, maxEntries, logFilePath, maxCharsPerEntry)`이다. 5.9 정식판(CL 61469031)부터 이름이 `Engine.LogSubsystem.GetLogEntries`다. 인자는 같다(2026-12-11).

- 로그 줄의 형식은 `[2026.12.04-14.09.58:757][ 82]LogPython: Warning: 내용`이다. 시각은 UTC이다. `Log`/`Display` 수준의 줄은 심각도 단어가 없거나 `Display:`이다.
- 로그 파일은 늦게 써진다. 방금 `unreal.log`로 쓴 줄이 같은 호출에서도, 바로 다음 호출에서도 없었다. 잠시 뒤에는 있었다. 끝 표식이 보일 때까지 `asyncio.sleep`을 두고 다시 읽는다.
- 시각이나 심각도로 거르는 인자가 없다. 그래서 `unreal.log`로 시작·끝 표식을 남긴다. `pattern`으로 `Warning|Error|Fatal` 줄과 표식을 함께 뽑는다. 그다음 표식 사이를 자른다.
- 일부러 낸 `unreal.log_warning`/`log_error`가 걸러져 나오는 것을 확인했다.
- `GetVerbosity`, `SetVerbosity`, `GetLogCategories`가 있다(시험하지 않음).

## AC6 상태 조회

- `LevelToolset.FindActors`는 PIE 중에 PIE 월드의 액터를 돌려준다.
- `ActorToolset.GetActorTransform`, `GetComponents`, `ObjectToolset.GetProperties`가 PIE 액터와 컴포넌트를 읽는다. `Velocity`, `MovementMode`, `MaxWalkSpeed`는 `CharMoveComp`에서, `JumpMaxCount`는 폰에서 읽는다(컴포넌트에서 읽으면 `could not be read` 오류).
- `AbilitySystemInspectorToolset`의 네 툴 모두 PIE 폰을 받아 `Actor 'BP_ThirdPersonCharacter0' does not have an AbilitySystemComponent.` 오류를 냈다. 이 오류는 `LogScript: Warning`으로 로그에도 남는다.
- `RewindDebuggerToolset.RewindDebuggerToolset.GetSessionInfo`는 `IsActive: false`였다. 툴셋 이름을 `RewindDebuggerToolset`으로 줄여 부르면 `is not registered` 오류가 난다. 녹화를 시작하는 툴은 이 툴셋에 없다(툴 설명).

## 한계와 대안

| 한계 | 대안 |
|---|---|
| `InputToolset`으로 누르기와 떼기를 따로 보낼 수 없다 | 유지 시간을 정해 한 호출로 보낸다. 겹침은 Python에서 `ApplyInput`을 비동기로 겹친다 |
| 입력 타이밍이 프레임 단위로 정확하지 않다(추정: 호출 스케줄이 에디터 틱에 의존) | 프레임 단위 판정(선입력 창, 캔슬 창, 무적 프레임)의 대안은 자동화 테스트다. MCP의 `AutomationTestToolset`(`DiscoverTests`, `RunTests`)으로 돌릴 수 있다 |
| 스크린샷이 파일로 저장되지 않는다 | `execute_python`에서 base64를 디코드해 저장 |
| 해상도가 뷰포트 크기에 묶인다 | 에디터 레이아웃을 키운다. `playMode: PlayMode_InEditorFloating`이나 `HighResShot` 콘솔 명령은 시험하지 않았다 |
| 최소화하면 UI가 빠지고 녹화가 실패한다 | 창을 복원한 뒤 실행한다(가려져 있어도 된다) |
| 영상에 소리가 없다 | SFX는 로그나 GameplayCue 상태로 확인하고, 청취 판정은 마일스톤 게이트에서 사용자가 한다 |
| 로그를 시각·심각도로 거를 수 없다 | 표식과 정규식 |
| ASC 상태 조회를 실제 대상으로 못 해 봤다 | ASC가 생기는 첫 스펙에서 확인한다. 안 되면 `ObjectToolset`이나 Python으로 읽는다 |

자체 MCP 툴셋이 필요한 항목은 지금은 없다.

## 확인하지 못한 것

- 무거운 맵에서의 시작 시간과 녹화 fps.
- 세션 도중 에디터 창이 최소화되고 뷰포트 크기가 1260×1203에서 2491×1182로 바뀐 원인.
- 화면 잠금, 원격 데스크톱 연결 해제 상태의 캡처.
