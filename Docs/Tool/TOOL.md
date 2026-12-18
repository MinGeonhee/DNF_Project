# DNF_Tool 공통 규칙

DNF_Tool 안의 **모든 툴**(애니메이션, 이펙트, 맵 …)이 지키는 구조와 규칙이다.
공통 규약은 `Docs/CLAUDE.md`, 툴별 사양은 `Docs/Tool/<툴>/`, 진행 중인 작업은 `Docs/Work/`를 본다.

| 문서 | 내용 |
|---|---|
| `Docs/Tool/TOOL_USAGE.md` | **사용법** (Packer → Character → Animation, 탭별 조작, 지금의 한계) |
| `Docs/Tool/Anim/ANIM_TOOL.md` | 애니메이션 툴 사양 (AnimCore 경계, 이벤트, 데이터, 좌표). 11절 = 현재 상태, 남은 작업 |
| `Docs/Tool/Packer/PACKER_TOOL.md` | Packer 툴 사양 (원작 NPK → sprite.json). 6절 = 남은 작업 |
| `Docs/Tool/Simulation/SIMULATION_TOOL.md` | Simulation 툴 사양. 3절 = 현재 상태, 남은 작업 |
| `Docs/Work/tool-map.md` | Map 툴 (사양 문서는 아직 없다. 작업이 끝나면 `Docs/Tool/Map/`에 만든다) |
| `Docs/Tool/Effect/` | 툴 작업을 시작할 때 같은 형식으로 만든다 |

## 1. 기본 방침

- 툴은 **엔진 기반**으로 만든다. 엔진 DLL을 링크하고 엔진 타입, 매니저를 쓴다.
- 엔진에 아직 없는 기능(예: 애니메이션 컴포넌트)은 툴에서 독립적으로 만들고, 나중에 지시가 있을 때 엔진으로 옮긴다. 이런 코드는 엔진을 모르게 만든다.
- 엔진 외 부분(창, 엔진 초기화, 오브젝트 구성)은 **Client의 흐름을 참고**한다. 서버 관련 코드(`Net_Connect` 등)는 툴에서 쓰지 않는다.
- C++ 표준은 **C++20**이다.
- `Docs/ref/`의 코드는 참고용 가안이다. 그대로 옮기지 않고 필요한 기능을 근거와 함께 다시 정한다.

## 2. 구조

- 실제 폴더는 `Default/`(pch, vcxproj), `Public/`(*.h), `Private/`(*.cpp)뿐이다. **`Public`, `Private` 아래에 하위 폴더를 만들지 않는다.**
- 분류는 `.vcxproj.filters`의 **필터**로만 한다. include는 파일 이름만 쓴다 (`"CAnimTool.h"`).

```
필터
├ 00. Default     DNF_Tool.cpp (wWinMain: 창 + CToolApp)
├ 01. Framework   툴이 늘어나도 바뀌지 않는 부분
│   CToolApp        엔진 초기화, 메인 루프
│   CToolShell      ImGui 초기화, 도킹스페이스, 상단 탭, 메뉴, 상태바
│   CToolBase       툴 하나의 인터페이스
│   CToolContext    툴들이 공유하는 서비스 묶음 (Device, Context, CGameManager*, 뷰포트, 렌더러)
│   CToolViewport   Scene 창 (백버퍼 복사, 종횡비 유지, 마우스 좌표 변환, 게임 픽셀 → 화면 좌표)
│   CToolSpriteRenderer  2D 그리기 (그리기 명령 하나 → 엔진 셰이더, 사각형 버퍼). 지금은 Anim 툴 소유, 두 번째 툴이 쓰면 셸 소유로
│   CEditHistory    Undo/Redo (툴 종류와 무관)
├ 02. Object      엔진 기반 툴 오브젝트 (CGameObject 상속)
├ 1x. <툴>        툴별 코드 (예: 10. Anim, 11. Effect, 12. Map, 14. Simulation, 15. Character). 번호 하나 = 툴 하나.
│                 지금 13. Packer는 10. Anim 아래에 있다. 14. Npk는 툴이 아니라 가져온 NPK 해석 코드
│   00. Core        엔진을 모르는 코어 (나중에 엔진으로 옮김. 예: AnimCore)
│   01. Tool        툴 UI, 문서 (툴 전용. 예: CAnimTool, CAnimDocument)
└ 98. pch
```

- 파일 이름이 한 폴더에 모이므로, 툴별 파일은 이름에 툴 이름을 넣어 겹치지 않게 한다 (예: `CAnimTool`, `CAnimDocument`).

### 새 툴 추가 절차
1. `C<툴>Tool : CToolBase`를 만들고 `1x. <툴>` 필터에 넣는다.
2. 시작 시 등록 코드 한 줄을 추가한다 (`Register_Tool<C<툴>Tool>()`).
3. `Docs/Tool/<툴>/<툴>_TOOL.md`에 사양을 쓴다.

공용 코드(셸, 탭, 메뉴, 저장 처리)는 고치지 않는다. 고쳐야 한다면 구조 문제이므로 먼저 보고한다.

### 툴 전환
- 모든 툴은 시작 시 등록해 두고, 처음 들어갈 때 한 번 초기화한다. 탭 전환은 활성 툴만 바꾼다 (상태 유지, 재로딩 없음).
- 툴마다 도킹스페이스 ID를 다르게 해 탭을 바꿔도 각 툴의 창 배치가 유지되게 한다.
- 저장은 툴의 `Save()` / `Has_Unsaved()`로만 한다. 종료 시 모든 툴에 확인한다.

## 3. 패널과 상태

ImGui는 즉시 모드다. 화면 요소를 객체로 들고 있지 않는다.

- **패널은 함수다.** 필요한 상태만 인자로 받는다. 읽기만 하면 `const&`로 받는다. 인자가 4개를 넘으면 패널을 나눈다.
- **한 기능은 한 창에만 둔다.** 같은 조작, 표시(재생 컨트롤, 스크럽, 현재 위치 등)를 여러 창에 두지 않는다. 창은 역할로 나눈다(선택 / 전체 값 / 시간 축 / 보기 / 선택 항목 상세). 기능이 쌓여 창끼리 겹치기 시작하면 합치는 안을 먼저 제안한다.
- **상태는 툴이 소유하되 책임별로 나눈다.** 예: 문서 / 선택 / Undo / 미리보기 / 패널 UI 상태를 각각 별도 타입으로. 하나의 거대한 상태 구조체를 만들지 않는다.
- **수정은 문서 타입의 메서드로만** 한다. 패널이 필드를 직접 바꾸지 않는다. 수정 경로는 Undo(`CEditHistory`)를 거친다.
- **Undo는 통째 저장 방식이다** (`CEditHistory<T>`, 헤더 전용 템플릿).
  - 수정 전후의 문서 데이터(T, 복사 가능한 값 타입)를 저장한다. 수정 종류마다 되돌리기 명령을 만들지 않는다 → 편집 기능, 데이터 형식이 바뀌어도 Undo 코드는 그대로.
  - 드래그, 타이핑처럼 연속 입력은 같은 병합 키로 기록해 한 단계로 합치고, 입력이 끝나면(`ImGui::IsItemDeactivated`) `End_Merge`를 부른다.
  - 문서는 "원본을 바꾸는 람다"를 받는 공통 수정 함수를 두어(예: `CAnimDocument::Modify_Clip`), 새 편집 기능에 Undo가 자동으로 붙게 한다.
  - 저장 여부는 `Mark_Saved` / `Is_Dirty`로 판단한다. 최대 200단계.
- 문서가 바뀔 때마다 오르는 **버전 번호**(`Get_Revision`)로 재생기, 입력칸이 다시 읽을지 판단한다. 문서 안 객체의 주소는 추가, 삭제, Undo로 바뀔 수 있으니 들고 있지 않는다. 같은 주소에 다른 내용이 다시 만들어질 수도 있으므로, 버전이 바뀐 뒤에는 이전 포인터로 아무것도 읽지 않는다 (예: 재생기는 필요한 시간 값을 직접 기억한다).
- 단축키는 `ImGui::GetIO().WantTextInput`이면 처리하지 않는다 (입력칸 자체 Ctrl+Z가 우선). 키보드 내비가 켜져 있어 Space는 단축키로 쓰지 않는다 (마지막에 누른 버튼도 함께 눌림).
- 같은 툴 안의 패널끼리는 이벤트 없이 같은 상태를 읽는다. 툴과 툴 사이에만 툴 자체 델리게이트를 쓴다.
- 여러 툴이 쓰는 UI는 공용 위젯 함수로 뺀다. 인스펙터는 가능하면 데이터(종류 표, 값 타입)로 그린다.
- 클래스는 무거운 자원, 내부 상태가 있을 때만 쓰고(예: `CToolViewport`), 공통 Panel 부모 클래스를 상속하지 않는다.
- "보기" 메뉴, 기본 도킹 배치에 쓰는 창 목록은 `{ 이름, 열림 여부, 그리기 함수 }` 표로 둔다.

## 4. 엔진과 함께 쓸 때의 규칙

- **ImGui**: 엔진 DLL이 export한 것을 쓴다 (`IMGUI_API=__declspec(dllimport)`). 컨텍스트 생성, 초기화는 **툴 셸만** 한다. 엔진의 `CImGuiManager`는 쓰지 않는다.
- **오브젝트 소유 (임시 구조)**: 엔진 씬은 툴 전체에 하나만 등록한다. 툴별 오브젝트는 각 툴이 소유하고 `Update_World` / `Render_World`에서 직접 갱신, 렌더한다. 오브젝트는 `CGameObject` 상속 + 프로토타입 Clone으로 만든다.
  - **전환 조건**: 엔진이 안정되고 Client가 씬, 레이어, 렌더 그룹 기반으로 바뀌면, Client를 표본 삼아 위 두 함수만 엔진 호출로 교체한다.
- **Debug 전용 엔진 기능 금지**: `ImGuiUpdate` 등 `#ifdef _DEBUG` 기능에 기대지 않는다. 툴은 Release에서도 동작해야 한다.
- **입력**: 엔진 입력(DirectInput)은 ImGui 입력창과 무관하게 키를 읽는다. 툴 단축키, 뷰포트 조작은 `io.WantCaptureKeyboard` / `WantCaptureMouse`일 때 막는다.
- **UI 문자열 인코딩**: 툴은 `/execution-charset:utf-8`로 빌드해 한글 리터럴을 그대로 ImGui에 넘긴다. `/utf-8`은 쓰지 않는다 (CP949로 남은 엔진, ServerLib 헤더가 깨진다). 툴 소스는 반드시 UTF-8(BOM)이어야 한다.
- **리소스 키**: `ResourceManager`는 전역 키이고 해제 API가 없다. 툴 리소스 키에는 `Tool_<툴>_` 접두사를 붙인다.
- **경로**: 엔진은 실행 위치 기준 상대경로(`../../DNF_Engine/...`)를 쓴다. 작업 폴더는 `DNF_Tool/Default`여야 한다 (VS 디버깅 기본값). exe는 `DNF_Tool/Bin/<구성>/`에 있어 그 폴더에서 바로 실행하면 깊이가 달라 경로가 깨진다.

## 5. 뷰포트, 해상도

- 방식: 엔진이 백버퍼에 그린 뒤 **백버퍼를 텍스처로 복사**해 Scene 창에 `ImGui::Image`로 보여 준다 (이전 프로젝트 방식).
- 창은 **고정 크기**이고 해상도는 상수 하나로 정의한다 (기본 2560×1440, 16:9). 게임 해상도 = 백버퍼 = 창 클라이언트 크기.
- 예외: 실행 중 `1` = 창 QHD(2560×1440), `2` = 창 FHD 모드(FHD의 90%, 1728×972, 16:9. FHD 모니터에서 제목 표시줄, 작업 표시줄까지 들어가게. 들어가면 작업 영역 가운데, 아니면 왼쪽 위에 둔다) (`CToolShell::Handle_WindowSizeKeys`, 글자 입력 중, Ctrl/Alt/Shift와 함께면 무시). **창 크기만 바꾸고 백버퍼는 QHD 그대로**다. DXGI가 화면을 창 크기로 줄여 보여 주고, ImGui는 `DisplaySize`를 백버퍼 크기로 고정하고 마우스 좌표를 WndProc에서 같은 비율로 키운다. 줄어든 만큼 UI 배율(백버퍼 ÷ 창, FHD 모드 = 1.48)을 스타일, 폰트에 곱해 **글씨는 QHD와 같은 크기로 보인다** (`CToolShell::Apply_UiScale`: 보관해 둔 원본 스타일에 DPI × 창 배율을 곱해 다시 적용, 다음 프레임 시작에 바꾼다). 대신 한 화면에 들어가는 양이 줄고, 고정 폭으로 그린 표 열 제목이 잘릴 수 있다. 엔진 Resize가 없어서 택한 방식이라 FHD에서는 글자가 조금 흐려진다. 메뉴바 오른쪽에 지금 창 크기를 표시한다. (1/2 키 전환, FHD 클릭 위치, 입력 중 무시, FHD 모드 창이 화면에 들어감: 사용자 확인 2026-12-12)
- DPI 인식은 코드로 켠다 (`ImGui_ImplWin32_EnableDpiAwareness`, 창 생성 전). 폰트는 DPI 배율을 곱한다.
- Scene 창은 종횡비를 유지하고 남는 영역은 검정으로 둔다. 마우스 좌표는 ImGui 좌표 기준으로 계산해 백버퍼 픽셀로 바꾼다 (`CToolViewport::Get_MouseInGame`).
- Scene 위에 디버그 도형을 그릴 때는 반대 방향 `CToolViewport::Game_To_Screen`(백버퍼 픽셀 → ImGui 화면 좌표)을 쓰고, 같은 창 이름으로 `ImGui::Begin`을 다시 불러 그 창의 그리기 목록에 그린다 (이미지 영역으로 클립). 월드 ↔ 게임 픽셀 변환은 툴마다 한 곳에 둔다 (예: Simulation의 `SIMULATION_VIEW`).
- 한계: 화면이 하나뿐이라 한 툴 안에서 미리보기 여러 개를 동시에 띄울 수 없다. `CToolViewport`는 SRV를 어디서 가져오는지 내부에서만 결정해, 나중에 엔진 오프스크린 SRV로 바꿀 수 있게 둔다.

## 6. 함정 (실제로 겪은 문제)

빌드, 실행
- 출력은 `Bin/Debug`, `Bin/Release`로 나뉜다 (exe, 엔진 DLL, lib 모두). 예전에는 `Bin`이 구성 공용이라 Release exe가 Debug 엔진 DLL을 로드해 `TimerManager_Add_Timer`에서 접근 위반이 났다. `Bin/` 바로 아래에 남은 예전 exe, `DNF_Engine.dll`은 쓰지 않는다.
- 실행 중인 `DNF_Tool.exe`가 있으면 링크가 실패한다. 빌드 전에 툴을 끈다.
- VS가 솔루션을 연 채로 밖에서 `.vcxproj.filters`를 고치면 VS가 이전 내용으로 덮어쓸 수 있다. 고친 뒤 VS에서 다시 로드하고, 커밋 전 필터 항목을 확인한다.
- `.vcxproj`/`.filters`는 외부 도구로 고칠 때 줄 끝(CRLF/LF), BOM을 유지한다 (Git Bash `sed`는 줄 끝을 바꿔 매칭이 실패한 적 있음).

인코딩, 헤더
- 툴 소스는 UTF-8(BOM), **`.hlsl`은 BOM 없는 UTF-8** (셰이더 컴파일러가 BOM을 `X3000 Illegal character`로 거부). CLAUDE.md 7절.
- `imgui_internal.h`는 `pch.h`에서만 include한다. Debug 엔진의 `#define new DBG_NEW`가 placement new를 깨서 `push_macro/undef/pop_macro`로 감쌌다.
- 툴 pch가 `NOMINMAX` 없이 Windows.h를 포함한다 → `(std::min)(a, b)`처럼 괄호로 쓴다.
- ServerLib 헤더가 `<queue> <mutex> <thread>`를 pch에 기대므로 툴 pch에도 둔다. `Net_Header.h`의 C4819 경고는 기존 것(ServerLib).

ImGui, 상태
- 문서 안 객체 포인터는 버전이 바뀐 뒤 읽지 않는다. **같은 주소에 다른 내용이 다시 만들어진다** (`CAnimPlayer::Refresh_Clip` 크래시 원인, 3절).
- 패널 안에서 문서를 고치면 같은 프레임 안에서 클립이 '오류 ↔ 정상'으로 바뀔 수 있다. 만든 클립 포인터는 쓰기 직전에 다시 받고 null로 판단한다.
- Scene 창 이름은 툴마다 달라야 한다 (`"Scene##<툴>"`). 한 창은 한 도킹 노드에만 들어간다.
- `imgui_tool.ini`에 예전 배치가 남아 있으면 새 창이 기본 배치에 들어가지 않고 떠 있다. 끌어 붙이거나 ini를 지운다.
- 파일 고르기 창은 `OFN_NOCHANGEDIR` / `FOS_NOCHANGEDIR`를 켠다. 작업 폴더가 바뀌면 상대 경로(`../Bin/...`)가 깨진다.

엔진
- 엔진 `CTexture::Create`는 실패 시 메시지 박스를 띄우고 경로를 `wsprintf` 서식으로 쓴다 → 툴이 파일 존재, `%` 포함 여부를 먼저 검사한다.
- 엔진 `PrototypeManager_Add_Prototype`은 키가 이미 있으면 실패하고 넘긴 원형을 해제하지 않는다 → 툴이 해제한다.
- COM 초기화가 엔진, 툴 어디에도 없다. WIC(PNG), 셸 대화상자를 쓰는 툴은 스스로 `CoInitializeEx`하고 자기 몫만 내린다 (Packer).

git
- `DNF_Tool/Default/GpuFrameTime.csv`는 추적 중인 파일인데 실행할 때마다 바뀐다. 커밋에서 뺀다.
- 툴 셰이더는 `DNF_Tool/Bin/Shader/`에 있고 `Bin/`이 ignore라 `git add -f`로 올린다.
- 테스트용 원작 리소스(sprite.json, png)는 각자 로컬에서 만든다 (TOOL_USAGE.md). 커밋하지 않는다.

## 7. 엔진에 요청할 것 (리뷰 범위라 사용자가 반영)

| 항목 | 필요한 시점 | 내용 |
|---|---|---|
| Release ImGui export | 완료 | Release\|x64 전처리기에 `IMGUI_API=__declspec(dllexport)` |
| 구성별 DLL 분리 | 완료 | 엔진, 클라, 툴, 서버 `OutDir`을 `Bin\$(Configuration)\`로, `UpdateLib.bat`에 구성 인자 전달, lib는 `EngineSDK/Lib/<구성>`. sln에 Tool→Engine 종속성 추가 |
| 해상도 변경(Resize) | 창 크기 조절이 필요할 때 | 스왑체인, DSV, `m_tOriginViewPort`, 디퍼드 MRT 5개, RenderManager 전체화면 행렬, 카메라 뷰포트, UI 캔버스, 입력 창 크기를 함께 갱신 |
| 마우스 좌표 변환 API | UI 툴 전 | `InputManager_Set_ViewportMapping(이미지 영역, 게임 해상도)` 같은 형태 |
| 입력 차단 | 툴 단축키 충돌 시 | ImGui가 입력을 가져갈 때 엔진 입력을 막는 수단 |
| 오프스크린 렌더 | 한 툴에 미리보기 여러 개가 필요할 때 | 전용 DSV 포함 생성/크기 변경/해제, Begin/End, RenderManager 출력 타깃 지정 |
| 경로 서식 문자열 | 리뷰 | `CTexture::Create`가 경로를 `wsprintf` 서식으로 써서 `%`가 든 경로에서 깨짐 |
