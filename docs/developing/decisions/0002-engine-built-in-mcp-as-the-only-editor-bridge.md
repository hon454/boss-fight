---
status: accepted
date: 2026-12-04
supersedes: []
superseded-by: null
---

# 0002. 에디터 제어는 엔진 내장 Epic MCP만 쓰고 자체 툴셋은 논의 후에만 추가한다

에이전트가 언리얼 에디터를 직접 다뤄야 하고 엔진을 최신 프리뷰로 계속 올리는 상황에서, MCP 구현이 엔진 버전마다 깨질 수 있다는 우려를 마주해, 엔진 5.9에 내장된 Epic의 `ModelContextProtocol` 플러그인을 택하고 서드파티 Unreal MCP를 택하지 않았다. GAS와 StateTree 전용 툴셋과 엔진과의 동반 업데이트를 얻기 위해서이며, 플러그인이 실험 단계라 프리뷰 사이에 툴이 바뀔 수 있다는 점을 받아들인다.

## 맥락과 문제

엔진 5.9의 `Engine/Plugins/Experimental/ModelContextProtocol`은 에디터 안에서 HTTP 서버로 뜨고 Claude Code용 `.mcp.json`을 생성한다. 툴은 `list_toolsets`, `describe_toolsets`, `describe_tools`, `call_tool` 네 개만 노출하고 나머지는 필요할 때 찾아 호출한다. `Engine/Plugins/Experimental/Toolsets`에 GAS, StateTree, Blueprint, Input, GameplayTags, AutomationTest, Niagara, Physics, RewindDebugger, SceneCapture, LiveCoding 등의 툴셋이 있다.

## 검토한 선택지

1. 엔진 내장 Epic MCP만 쓴다.
2. 서드파티 Unreal MCP 플러그인을 프로젝트에 설치한다.
3. 내장 MCP를 기본으로 하고, 부족한 기능은 프로젝트 C++로 자체 툴셋을 추가한다.

## 결정

선택지 3. 내장 MCP에서 시작하고, 자체 툴셋은 부족함이 실제로 확인됐을 때 사용자와 논의한 뒤에만 추가한다. 서드파티는 대개 액터 배치와 블루프린트 편집 중심이라 이 프로젝트의 핵심 영역을 덜 다루고, 프리뷰 버전마다 빌드가 깨질 수 있다. 내장 플러그인은 자체 툴을 등록하는 인터페이스(`IModelContextProtocolTool`)를 공개한다.

## 결과

- 좋은 점: 엔진을 올리면 MCP도 함께 올라간다. GAS와 StateTree를 다루는 툴셋이 있다.
- 감수할 점: 실험 단계라 프리뷰 사이에 툴 이름과 동작이 바뀔 수 있다. Gameplay Cameras용 툴셋은 없다.
- 제약: 서버가 에디터 하나에 붙으므로 에디터 작업은 한 번에 한 세션만 한다.
- 다시 검토할 조건: 내장 툴셋으로 PIE 제어와 캡처, 또는 필수 에셋 편집이 되지 않을 때.
- 지켜지는지 확인하는 방법: `.mcp.json`에 `unreal-mcp` 외의 언리얼 서버가 생기거나 프로젝트에 MCP 툴 클래스가 추가되면 검증 에이전트가 사용자 논의 기록을 요구한다.
