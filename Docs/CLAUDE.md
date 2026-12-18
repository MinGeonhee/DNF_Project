# DNF_Project 공통 규약

이 파일에는 모든 작업에 공통으로 적용되는 규약만 둔다.
툴 작업, 세션별 지시는 별도 `.md` 파일로 분리한다.

## 1. 문서 안내

| 문서 | 내용 | 언제 읽나 |
|---|---|---|
| `Docs/Tool/TOOL.md` | DNF_Tool 공통 구조, 규칙 (모든 툴), 6절 함정, 7절 엔진 요청 | DNF_Tool 작업 전 |
| `Docs/Tool/TOOL_USAGE.md` | DNF_Tool 사용법 (Packer → Character → Animation) | 툴을 처음 쓸 때, 테스트 전 |
| `Docs/Tool/<툴>/<툴>_TOOL.md` | 툴별 사양 + 현재 상태, 남은 작업 (`Anim/ANIM_TOOL.md` 11절, `Packer/PACKER_TOOL.md` 6절, `Simulation/SIMULATION_TOOL.md` 3절) | 해당 툴 작업 전 |
| `Docs/Work/<작업명>.md` | 작업 단위 문서: 단계 계획, 진행 상태, 결정 기록, 미결 질문, 엔진 요청 | 작업 재개 시 가장 먼저 |
| `Docs/Shared/SHARED.md` | SharedLib 경계, 좌표, 타일 격자, 맵 충돌 규칙 | SharedLib 코드를 읽거나 리뷰하기 전, 맵, 충돌을 다룰 때 |
| `Docs/Engine/ENGINE.md` | 엔진 매니저, 컴포넌트 구조 (State는 `STATE.md`, Desc 이름은 `NAMING.md`) | DNF_Engine 코드를 읽거나 리뷰하기 전 |
| `Docs/FORMAT.md` | sprite.json / character.json / clip.json / action.json 형식 | 애니메이션 데이터를 다룰 때 |

- 읽는 순서: `CLAUDE.md` → 해당 `TOOL.md`(툴별 사양 포함) → 해당 `Work/*.md`.
- **새 세션 시작 (작업을 이어받을 때)**
  1. `git status`, 현재 브랜치 확인. 진행 중인 작업 문서(`Work/<브랜치 작업명>.md`)가 있으면 그것부터.
  2. 없으면(새 작업) 툴별 사양의 "현재 상태, 남은 작업" 절에서 할 일을 고르고, `bj/develop`에서 브랜치, 작업 문서를 만든다.
  3. 툴을 직접 돌려 볼 때는 `TOOL_USAGE.md`. 테스트용 원작 리소스는 각자 로컬에서 뽑는다 (커밋 금지).
  4. 첫 작업 전에 이 문서 3~5절(작성 권한, 승인, 파일 수)을 다시 확인한다.
- 루트 `CLAUDE.md`(`@Docs/CLAUDE.md` 한 줄)가 있어야 Claude Code가 이 문서를 자동으로 읽는다.
- 작업 문서는 브랜치 하나에 하나(`bj/feature/tool-anim` → `Work/tool-anim.md`). 매 단계 끝에 진행 상태를 갱신한다.
- 다른 작업에도 계속 적용될 결정은 머지 전에 공통, 툴별 문서로 옮기고, 작업 문서에는 옮긴 위치만 남긴다. 머지 후 `Work/done/`으로 옮긴다.

## 2. 프로젝트 구조

| 프로젝트 | 종류 | 내용 |
|---|---|---|
| `DNF_Engine` | DLL | 렌더링, 리소스, 입력, 사운드, 충돌, UI, 이벤트(EventBus) |
| `DNF_Client` | exe | 게임. `EngineSDK/Inc`, `EngineSDK/Lib`로 엔진 사용 |
| `DNF_Tool` | exe | 애니메이션 편집기 |
| `DNF_Server` | exe | 서버 |
| `ServerLib` | lib | 소켓, 서버/클라이언트, NetVar |
| `SharedLib` | lib | 엔진 없이 돌아가야 하는 게임 규칙(맵 충돌, 이후 보스 시뮬). Server, Client, Tool이 함께 쓴다. **엔진 헤더를 include하지 않는다** (매크로는 `SharedLib_Macro.h`) |
| `Protocol` | 헤더 | `Packet.h` |
| `Library` | 외부 라이브러리 | ImGui, DirectXTK, DirectXTex, Effects11, FMOD 등 |

엔진 반영 순서: 엔진을 빌드하면 빌드 후 이벤트로 `UpdateLib.bat`가 실행되어
dll → `DNF_Client/Bin/<구성>`, `DNF_Tool/Bin/<구성>`, lib → `EngineSDK/Lib/<구성>`, `Public/*.h` → `EngineSDK/Inc`로 복사된다.
출력은 구성별로 나뉜다 (`Bin/Debug`, `Bin/Release`). 셰이더(`Bin/Shader`)와 fmod, D3DCompiler DLL 원본은 `Bin/`에 그대로 두고, bat가 DLL을 구성 폴더로 복사한다.
exe를 직접 실행할 때는 작업 폴더를 `<프로젝트>/Default`로 둔다 (상대 경로 기준. VS 디버깅은 기본값이 이 폴더다).
**엔진 헤더를 고쳤다면 엔진을 먼저 빌드해야 Client/Tool에 반영된다.**

## 3. 작성 권한

- 요청하면 코드를 직접 작성해도 되는 곳: **DNF_Tool**
- 그 외(DNF_Engine, DNF_Client, DNF_Server, ServerLib, SharedLib)는 **리뷰만** 한다. 코드를 대신 쓰지 않는다.

## 4. 승인이 필요한 작업

아래 작업은 무엇을 왜 하는지 먼저 말하고, 승인을 받은 뒤 진행한다.

- `.vcxproj` / `.sln` 변경
- 파일 삭제
- 엔진 공개 API(`DNF_Engine/Public` 헤더) 변경
- git 커밋, 푸시

## 5. 작업 단위와 빌드

- 한 번에 수정하는 **코드 파일은 5개 이하**로 한다.
  - 같은 이름의 `.h`/`.cpp` 쌍은 **한 개**로 센다 (예: `CAnimClip.h` + `CAnimClip.cpp` = 1개).
  - 문서(`.md`)는 세지 않는다. `.vcxproj`/`.filters`는 4번 승인 대상이라 따로 승인받는다.
  - 넘을 것 같으면 **시작 전에** 어떤 파일을 왜 고치는지 말하고 승인받는다. 승인 없이 넘기지 않는다.
- 단계가 끝날 때마다 멈추고 보고한다.
- 빌드 확인은 Claude Code(MSBuild)와 사용자(Visual Studio) 둘 다 한다.
- 빌드 구성은 **Debug|x64와 Release|x64 둘 다** 확인한다. 출력이 `Bin/<구성>`으로 나뉘어 있어 순서는 상관없다.
- 빌드 전에 실행 중인 exe(`Get-Process DNF_Tool`)가 없는지 확인한다 (있으면 링크 실패).
- `.vcxproj`/`.filters`에 새 파일을 등록하는 것도 매번 승인받는다 ("진행해"를 등록 승인으로 해석하지 않는다).
- 빌드 명령 (PowerShell, 솔루션 루트에서):

```powershell
$msbuild = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -find "MSBuild\**\Bin\MSBuild.exe" | Select-Object -First 1
& $msbuild DNF_Project.sln /t:DNF_Engine /p:Configuration=Debug /p:Platform=x64 /m
& $msbuild DNF_Project.sln /t:DNF_Engine /p:Configuration=Release /p:Platform=x64 /m
# 프로젝트 이름: DNF_Engine, DNF_Client, DNF_Tool, DNF_Server, ServerLib
```

- 실행 확인: Claude Code가 exe를 실행해 구동, 로그를 확인해도 된다. 화면이 맞는지는 사용자가 판단한다.

## 6. 건드리지 않는 것

- 원작 리소스(NPK/IMG/추출 PNG), Oodle DLL(`oo2*.dll`), `DNF.exe`, `sk.dat`은 커밋하지 않는다 (`.gitignore`).
- `Library/ooz/`, `Library/ooz.zip`도 커밋하지 않는다 (GPL v3, 팀 안에서 따로 공유). Packer가 Oodle로 압축된 IMG를 풀 때 쓴다 (`Tool/Packer/PACKER_TOOL.md` 5절).
- `Library/` 아래 외부 라이브러리는 수정하지 않는다.

## 7. 소스 인코딩

- 모든 소스 파일은 **UTF-8(BOM)**으로 통일한다. 새 파일도 UTF-8(BOM)으로 만든다.
  - 예외: 셰이더(`.hlsl`)는 **BOM 없는 UTF-8**. 셰이더 컴파일러가 BOM을 거부한다(`error X3000: Illegal character`).
- 아직 CP949로 남은 파일을 고쳐야 하면, 수정 전에 알리고 인코딩부터 확인한다 (그대로 UTF-8로 저장하면 한글 주석이 깨진다).
- 일괄 변환은 파일 수 제한(5절)을 넘는 작업이므로 별도로 승인받아 한 커밋으로 진행한다.

## 8. 코드 스타일

- 클래스 이름은 `C` 접두사를 붙인다.
- 멤버 변수는 `m_` 접두사 + 헝가리안 표기를 쓴다.
- 함수 이름은 이름만 봐도 기능을 유추할 수 있게 짓는다.
- 주석은 한국어로 쓴다.
- 같은 기능이 여러 곳에 분산되어 있으면, 하나로 묶을 구조를 제안한다.
- 엔진 매크로(`Engine_Macro.h`)를 쓴다. 직접 풀어 쓰지 않는다.
  - 네임스페이스: `NS_BEGIN(Tool)` … `NS_END` (안쪽은 들여쓰지 않는다)
  - `.cpp`의 using: `USING(Tool)`
  - 전방 선언: `FD CToolViewport;` (다른 네임스페이스면 `NS_BEGIN(Engine)` `FD CGameManager;` `NS_END`)
  - AnimCore처럼 엔진을 모르는 코드도 같은 매크로를 쓴다 (pch로 들어온다). 엔진으로 옮길 때도 그대로 쓸 수 있다.

## 9. C++ 표준

모든 프로젝트는 **C++20**을 쓴다.

| 프로젝트 | 표준 |
|---|---|
| DNF_Engine | C++20 |
| DNF_Client | C++20 |
| DNF_Tool | C++20 |
| DNF_Server | C++20 |
| SharedLib | C++20 |

- 툴 자체 델리게이트 등 엔진 헤더와 같은 기능을 툴에서 쓰기 위해 표준을 통일한다.
- `.vcxproj`의 `LanguageStandard`(`stdcpp20`)를 Debug|x64, Release|x64 모두에 맞춘다. (vcxproj 변경이므로 4번 승인 절차를 따른다)

## 10. git

- 기준 브랜치는 `bj/develop`이다. 작업 브랜치는 항상 여기서 만든다. 이름 형식: `bj/feature/<작업명>` (예: `bj/feature/tool-anim`)
- 브랜치 이름은 소문자만 쓴다. Windows는 대소문자를 구분하지 않아 `BJ`와 `bj`가 충돌한다.
- `bj` 같은 이름 하나짜리 브랜치를 새로 만들지 않는다. `bj/...` 브랜치들과 공존할 수 없다.
- `main`, `develop`으로의 머지는 사용자만 한다.
- 커밋에서 뺄 것: `DNF_Tool/Default/GpuFrameTime.csv`(실행할 때마다 바뀜). `Bin/` 아래 커밋할 파일(툴 셰이더 등)은 `git add -f`.
- 커밋 메시지 형식: `<타입> : <내용>`
  - `feat` : 기능 추가
  - `fix` : 버그 수정
  - `refactor` : 기존 코드 리팩토링
  - `docs` : 문서 수정

## 11. 이벤트 / 델리게이트 함정

- 구독 결과는 항상 `CSubscription`으로 받아 멤버로 보관한다. 반환값을 버리면 즉시 구독이 해제된다(`[[nodiscard]]`). 끊을 때는 `CSubscription::Unsubscribe()`를 쓴다.
- 델리게이트는 복사, 이동을 금지한다. 이벤트를 쏘는 객체 안에 값 멤버로 두고, 구독 창구만 공개한다.
- EventBus 채널은 실행 중에 삭제하지 않는다. `Clear_All`은 `Free`에서만 호출하고, `Release_Manager`에서 EventBus는 맨 마지막에 해제한다.
- 헤더의 템플릿, inline 함수 안에 static 변수를 두지 않는다. exe와 dll이 각자 다른 복사본을 가지게 된다.

## 12. 답변, 보고 방식

- 코드로 확인하지 않은 것은 단정하지 않는다. 묻거나 `(확인 필요)`로 표시한다.
- 사용자가 설명할 수 없는 코드는 넣지 않는다.
- 한국어로 답한다. 길이는 제한하지 않는다.
- 새 구조를 추가하거나 변경을 제안할 때는 다음 근거를 반드시 포함한다.
  - 기존에 어떤 문제가 있었는가
  - 왜 이렇게 바꾸는가
  - 어떤 부분이 개선되는가
  - 근거의 "문제"는 실제 결함, 비용(크래시, 중복, 규약 위반 등)만 쓴다. 이미 정해진 계획(예: 엔진 컴포넌트가 정해지면 옮김)이나 일부러 비워 둔 기능(예: 이벤트 받는 쪽)을 문제로 쓰지 않는다.
- 설명 수준은 C++ 학습 1년차 이상을 기준으로, 학습자가 이해할 수 있게 쓴다.
- 화면 확인이 필요한 변경은 단계 보고에 **사용자가 직접 테스트할 시나리오**(조작 → 기대 결과)를 함께 적고, 작업 문서의 "사용자 확인 목록"에 남긴다.

## 13. 설계 방침

- 애니메이션 데이터 형식(clip.json, action.json 구조, 이벤트 종류, 파라미터)은 기획에 따라 크게 바뀔 수 있다. 요청된 기능만 구현하고, 파일 읽기/쓰기는 직렬화 파일 하나에 모은다. 이벤트 종류는 표(`CAnimEventType`)로만 정의한다. 형식에 맞춘 대규모 검증, 변환 코드를 미리 만들지 않는다.
- 툴의 래퍼 컴포넌트, 캐릭터(`CAnimSpriteComponent`, `CToolCharacter`)가 들고 있는 데이터는 임시다. 코드, 문서에 `[임시]`로 표시한다.
- `Docs/ref/`(가안, 이전 프로젝트 코드)는 참고용이다. 그대로 옮기지 않고 이유를 따져 대안과 근거를 함께 제안한다. 이전 프로젝트(PrevProject_*)는 "방식은 따르되 단점은 개선"의 기준으로 쓴다.
- 한 기능은 한 창에만 둔다. 기능이 쌓여 창끼리 겹치기 시작하면 지적받기 전에 병합안을 먼저 제안한다 (TOOL.md 3절).