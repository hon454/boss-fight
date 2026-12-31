# 워크트리와 공유 폴더 조사 (2026-12-18)

UE 5.9의 Unreal Assistant가 생긴 뒤에도 워크트리를 쓰는 것이 맞는지, 저장소 밖 공유 폴더가 관행인지 조사했다. 조사는 서브에이전트가 했고 저장소는 고치지 않았다. 조사한 날의 기록이고 원격과 폴더의 사정은 그 뒤에 바뀌었다. 저장소 밖 공유 폴더의 자료는 여기에 없다.

## 결론

- UE 5.9 문서와 엔진 소스에 "워크트리를 쓰지 말라"는 말은 없다. worktree라는 낱말도 나오지 않는다.
- Epic의 스웜과 Lore는 "작업 하나에 체크아웃 하나"를 쓴다. 고정 워크트리 셋과 에디터마다 포트 하나인 지금 구조는 그 1인판이다.
- 구멍은 하나다. 메인 세션(8000)이 띄운 서브에이전트는 부모의 MCP 연결을 물려받아 메인 에디터에 붙는다. ADR 0027의 "작업자 서브에이전트가 위임 워크트리에서 일한다"와 맞지 않는다.

## Unreal Assistant

- 플러그인: `Engine\Plugins\Experimental\AIAssistant\AIAssistant.uplugin`(FriendlyName "Unreal Assistant", Experimental, 기본 켜짐). 예전 이름은 Epic Developer Assistant다.
- 패널은 Epic 서비스로 돌거나 외부 에이전트를 ACP(Agent Client Protocol)로 띄운다. 외부 에이전트는 claude-code, codex, cursor, opencode, antigravity, custom이다(`AIAssistantAgentSelection.h`). Claude Code는 `@agentclientprotocol/claude-agent-acp`로 띄운다(`AIAssistantExternalAgent.cpp`).
- 띄운 에이전트의 작업 폴더는 그 에디터의 `ProjectDir()`, MCP는 그 에디터 자신의 서버다(`AIAssistantAgentProcessHost.cpp`, `AIAssistantHostServices.cpp`). 워크트리 에디터에서 열면 그 워크트리와 포트로 맞는다(시험 안 함).
- [Unreal MCP in Unreal Editor](https://dev.epicgames.com/documentation/unreal-engine/unreal-mcp-in-unreal-editor):
  - 패널은 한 번에 에디터 하나에 붙는다. 여러 에디터에 붙이려면 터미널 에이전트를 쓰라고 한다.
  - 에디터마다 포트와 설정 항목을 따로 두고 항목 이름을 달리 지으라고 한다. 에이전트가 띄운 에디터에는 `-ModelContextProtocolPort`를 쓴다.
  - 툴 호출은 game thread에서 하나씩 처리하므로 겹쳐 보내지 않는다.

## Epic 스웜과 Lore

- 스웜 글: 작업마다 에이전트 스레드 하나와 별도 버전 관리 워크스페이스. 동기화된 사본 하나에서 하드 링크로 몇 초 만에 만들었다. 넓은 변경은 임시 저장(shelve) 뒤 통합 스레드가 반영했다. 도구 이름은 글에 없다.
- Lore [faq](https://github.com/EpicGames/lore/blob/main/docs/faq.md): 워크트리를 지원한다. `docs/how-to/run-parallel-instances-over-a-shared-store.md`는 브랜치, 빌드, 자동 도구마다 인스턴스를 두라고 한다.
- Lore 제안 `2026-10-31-copy-on-write-instance-clone.md`(Accepted): 사람이든 에이전트든 자기 편집과 빌드가 필요한 작업은 자기 작업 트리가 필요하다. 디스크는 copy-on-write로 아끼며 NTFS는 블록 공유가 안 된다(ReFS, Dev Drive는 된다).
- Lore는 스펙, 계획, 팀 작업 상태를 gitignore된 로컬 `context/`에 두고 ADR과 표준은 저장소에 둔다. 스웜은 상태와 보드를 사내 위키와 메시지에 두었다. "운영 상태는 저장소 밖, 결정과 규칙은 안"이 두 사례의 나눔이다.

## 이 PC의 Unreal 체크아웃

- DDC는 이미 공유된다. 엔진 기본값 `[Zen] AutoLaunch=true`, 데이터는 `%LOCALAPPDATA%\UnrealEngine\Common\Zen\Data`(3.8G). 체크아웃의 `DerivedDataCache`는 2MB 안팎이다.
- LFS 객체도 공유된다. 세 체크아웃 모두 `G:\BossFight\.git\lfs\objects`(4.8G)를 쓴다. 체크아웃된 `Content`(4.2~4.6G)는 체크아웃마다 든다.
- 체크아웃마다 드는 용량(Intermediate / Binaries / Saved): 메인 7.1G / 1.6G / 8.9G, WT1 2.9G / 160M / 3.2G, WT2 8.0G / 1.1G / 1.9G.
- G:는 NTFS다. 하드 링크나 CoW로 작업 공간을 빨리 찍는 이점은 지금 얻기 어렵다.

## Claude Code

- [worktrees](https://code.claude.com/docs/en/worktrees): 세션마다 워크트리 하나를 권한다. `claude --worktree`는 `.claude/worktrees/<name>/`에 만든다. 서브에이전트는 `isolation: worktree`. 기존 브랜치나 저장소 밖 위치에는 `git worktree add`로 직접 만드는 것도 인정한다(지금 방식).
- [sub-agents](https://code.claude.com/docs/en/sub-agents): 이름으로 참조한 MCP 서버는 부모 세션의 연결을 함께 쓴다.
- 데스크톱 앱의 워크트리 세션은 `.mcp.json`, 설정, 훅을 메인 체크아웃 루트에서 읽는다. 그래서 8000에 붙는다.
- [mcp](https://code.claude.com/docs/en/mcp): `.mcp.json`은 `${VAR}` 치환을 지원한다. 서브에이전트는 부모 연결을 쓰므로 이것으로는 풀리지 않는다.
- Claude가 만든 워크트리의 함정: `.git/config`의 필터를 끈다. 이 저장소의 LFS 필터가 거기에도 있어서 `.claude/worktrees/post-*`의 `.uasset`이 131바이트 LFS 포인터였다(확인). 종료 정리는 gitignore된 `Binaries`, `Intermediate`, `Saved`를 작업으로 치지 않는다. 원격이 없어 기본 출발점은 로컬 HEAD다.

## 위험

- 저장소에 git 원격이 없다. 저장소와 공유 폴더(72G) 모두 이 PC 밖에 사본이 없다.
- ADR 0027이 근거로 인용하는 결정 기록이 백업 없는 공유 폴더에 있다.
- `G:\BossFightAssets`는 workspaces.md에 "흡수한다"고 적혀 있지만 새 클립이 계속 쌓인다.

## 개선안

- **A. 고정 워크트리 셋을 유지하고 MCP 연결, 공유 폴더, 백업을 손본다.** 메인 `.mcp.json`에 에디터별 항목 셋(`unreal-main` 8000, `unreal-wt1` 8001, `unreal-wt2` 8002)을 두고 작업자는 자기 항목만 쓴다. 공유 폴더는 Lore의 `context/`처럼 운영 공간으로 두고, 인용되는 근거 문서는 저장소로 옮긴다. 원격과 외부 백업을 정한다. 위험: 시험 안 함, Generate Client Config는 `unreal-mcp` 항목만 고친다, 도구 목록이 세 배가 된다.
- **B. 작업자를 각 워크트리의 독립 세션(터미널 `claude`나 그 에디터의 Unreal Assistant 패널)으로 띄운다.** 폴더와 MCP가 저절로 맞는다. 에이전트가 띄운 세션은 사용자 승인 카드가 필요해 자율 루프와 맞지 않는다.
- **C. Claude Code 기본 워크트리로 일회용 작업 공간을 쓴다.** 가장 정석이지만 이 PC에서는 LFS 포인터, 매번 풀빌드, NTFS, 8000 연결, 폴더 이름으로 포트를 정하는 `Start-Editor.ps1` 때문에 막힌다. Dev Drive로 옮기고 `WorktreeCreate` 훅으로 LFS와 포트를 다룰 때 다시 본다.
