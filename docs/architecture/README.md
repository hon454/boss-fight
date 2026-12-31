# architecture

게임 코드가 따르는 구조와 규약이다. 구조나 규약을 바꾸는 변경은 같은 커밋에서 이 폴더를 고친다. 일하는 방식(작업 공간, 테스트, 리뷰, 스펙, 결정 기록)은 [developing/README.md](../developing/README.md)에 있다.

소스 폴더, 태그 계층, 에셋 접두사, 콘텐츠 폴더의 규약은 [overview.md](overview.md)의 "폴더"와 "명명"에 있다. GAS 클래스와 AttributeSet 세 세트의 구성은 overview.md의 "GAS 골격"에 있다. C++ 작성 규칙은 [cpp.md](../developing/code-standards/cpp.md)에 있다. [Source/AGENTS.md](../../Source/AGENTS.md)는 그 문서를 가리킨다. Claude Code는 `Source/`의 파일을 Read할 때 이 파일을 싣는다(2.1.335에서 확인).

| 문서 | 읽을 때 |
|---|---|
| [overview.md](overview.md) | 새 클래스, 시스템, 태그, 에셋을 추가할 때. 기술 선택, 데이터 흐름, 경계, GAS 골격, 폴더와 명명 규약 |
| [asset-provenance.md](asset-provenance.md) | 직접 만들지 않은 에셋을 추가할 때. 같은 변경에서 표에 행을 추가한다 |
| [animation-authoring.md](animation-authoring.md) | 애니메이션 클립을 만들거나 고칠 때. 클립의 제약, 사용자가 원하는 방향, 규칙, 점검표 |
| [glossary.md](../glossary.md) | 식별자, 게임플레이 태그, 데이터 에셋 이름을 지을 때. 문서에 용어를 쓸 때 |
| [testing.md](../developing/code-standards/testing.md) | 테스트를 쓰거나 PIE에서 동작을 볼 때 |
| [workspaces.md](../developing/workspaces.md) | 에디터를 켜거나 빌드·병합할 때. 작업 공간, MCP 포트, 공유 폴더 |
