# 작업: tool-anim

- 브랜치: `bj/feature/tool-anim`
- 목표: DNF_Tool 프레임워크(탭으로 여러 툴 전환) + 애니메이션 툴 메인 기능 완성. 이펙트·맵 툴은 탭 자리만.
- 관련 문서: `Docs/Tool/TOOL.md`, `Docs/Tool/Anim/ANIM_TOOL.md`, `Docs/FORMAT.md`
- **상태: 5-2까지 `bj/develop`에 머지됨 (2026-12-08, `e5aee54`). 완료 문서.** 이어서 할 일은 `ANIM_TOOL.md` 11절, 함정은 `TOOL.md` 6절, 엔진 요청은 `TOOL.md` 7절로 옮겼다. 6단계(직렬화)는 새 브랜치·새 작업 문서로 시작한다.

> 작업 문서 규칙: 브랜치당 하나. 매 단계 끝에 "진행 상태"를 갱신한다. 다른 작업에도 계속 적용될 결정은 머지 전에 TOOL.md / ANIM_TOOL.md로 옮기고 여기에는 옮긴 위치만 남긴다. 머지 후 `Docs/Work/done/`으로 옮긴다.

## 진행 상태

| 단계 | 내용 | 상태 |
|---|---|---|
| 1 | `DNF_Tool.vcxproj`: C++20, ImGui dllimport, include 경로 (Debug/Release x64). 엔진 DLL 복사는 `UpdateLib.bat`이 담당(Tool 빌드 후 이벤트는 중복이라 제거) | 완료 |
| 2-1 | 진입점 교체: `pch.h`, `DNF_Tool.cpp`, `CToolApp.h/.cpp`, vcxproj 등록. 고정 창 1600×900, DPI 인식, ImGui WndProc 전달(컨텍스트 있을 때만), 엔진 초기화(Net_Connect 없음) | 완료 (Debug/Release 빌드, Debug 실행 확인) |
| 2-2 | `CToolShell`, `CToolBase`, `CToolContext`, `CEmptyTool`: ImGui, 메뉴바, 탭(Anim/Effect/Map 빈 툴), 툴별 도킹스페이스, 상태바 | 완료 (Debug/Release 빌드, 실행·정상 종료 확인. 탭 전환 화면은 사용자 확인) |
| 2-3 | `CToolViewport`: 백버퍼 복사, 종횡비, 마우스 변환. 셸이 소유하고 `CToolContext::pViewport`로 빌려 줌. 빈 툴에 Scene 창 + 마우스 좌표 표시 | 완료 (사용자 확인: 회색 화면 + 검정 레터박스, 비율 유지, 좌표. 끝 좌표 900 표시는 반올림 문제라 floor로 수정) |
| 3-1 | `CAnimFrameList`(번호 나열 파싱·서식·펼치기), `CAnimClip`(펼친 결과, 시간 조회, loop/loopFrom/speed, 구간 속도) | 완료 (Debug/Release 빌드, 엔진 없이 단독 컴파일 테스트 40항목 통과) |
| 3-2 | `CAnimEvent`(이벤트·키), `CAnimClip` 확장(`ANIM_CLIP_DESC`, 이벤트 검증·키 정렬), `CAnimPlayer`(재생, 반복(loopFrom), 배속·PlayRate, 이벤트 커서, 열린 이벤트·Stop, 스크럽, Refresh_Clip) | 완료 (Debug/Release 빌드, 단독 컴파일 테스트 통과: 커서·반복 경계·다중 바퀴·End 우선·이동·편집 후 위치 유지) |
| 3-3 | `CAnimEventType`: 이벤트 종류 표 (색·모양·파라미터 스키마·기본값), 기본 이벤트 생성, 빠진 값 채우기 | 완료 (Debug/Release 빌드, 단독 테스트 통과) |
| 4-1 | `CEditHistory`(Undo, 통째 저장), `CAnimDocument`(편집 원본·클립 재생성), `CAnimTool`(클립 목록·속성·재생 창, 편집 메뉴, Ctrl+Z/Y), `CToolApp` 등록 교체 | 완료 (Release→Debug 빌드, 실행 5초 확인, 문서·Undo 단독 테스트 통과. 화면은 사용자 확인 필요) |
| 4-1b | `CAnimSpriteSet`(sprite.json + 시트 PNG를 엔진 `CTexture`로), "스프라이트" 미리보기 창(캔버스·피벗·반전·확대, ImGui로 그림) | 빌드(Release→Debug)·실행 확인. 실제 불러오기·화면은 사용자 확인 필요 |
| 4-2 | `CAnimTrackWidget`(언리얼 시퀀서식 트랙: 이름 열 + 눈금자·ms 비례 프레임 칸·재생 위치·반복 구간·종류별 그룹 줄·이벤트 막대/마커, 이동·길이 드래그, 우클릭 메뉴(이름·삭제·추가), Delete, 확대/이동), `ANIM_EVENT::strName`, 문서 이벤트 메서드(`Add_Event`/`Remove_Event`/`Set_EventSpan`/`Set_EventName`), "트랙" 창, (후속) 재생 창을 트랙 도구 줄로 합침 | 빌드(Release→Debug)·실행 6초 확인(병합 후 재확인), 문서 이벤트 단독 테스트 통과. 화면·조작은 사용자 확인 필요 |
| 4-3 | `CAnimInspectorWidget`(이벤트: 이름 + 스키마 값 입력, 스키마 밖 키 읽기 전용 / 프레임 구간: 프레임별 ms·구간 ms 일괄·구간 속도), 트랙 프레임 구간 선택(클릭·드래그·Shift), 문서 메서드(`Set_SegmentMs`·`Apply_SegmentSpeed`·`Set_EventNum`·`Set_EventStr`), 병합: 클립 속성 ms 표·전체 ms → 인스펙터, 트랙 메뉴 이름 변경 → 인스펙터 | 빌드(Release→Debug)·실행 6초 확인, 문서 단독 테스트 3종 통과. 화면·조작은 사용자 확인 필요 |
| 5-1 | `Shader_ToolSprite.hlsl`(UV 사각형·점 샘플링·단색 pass), `CToolSpriteRenderer`(그리기 명령 `TOOL_SPRITE_DRAW` 하나로 엔진 CShader·CVIBuffer_Rect 렌더), `CAnimSpriteSet::Build_DrawCmd`(피벗·반전 계산 한 곳), Scene에 재생 프레임·캔버스·피벗 표시, Scene 휠 확대. 병합: 스프라이트 창 그림 제거 → 불러오기·정보·보기 옵션만 | 빌드(Release→Debug)·실행, fxc 셰이더 컴파일, **Claude Code가 화면 자동 조작으로 확인**(불러오기·재생·확대·반전, 아래 확인 목록 1~10) |
| 5-2 | `CAnimSpriteComponent`(래퍼 컴포넌트, `CComponent` 상속: Play_Clip/Update(Tick)/이벤트·클립 끝 델리게이트 창구/Build_DrawCmd, 편집기 전용 `Get_Player`) + `CToolCharacter`(`CGameObject` 상속, 원형 Clone, Transform 위치·바라보는 방향, 툴 렌더러로 그림). `CAnimTool`은 재생기를 직접 들지 않고 캐릭터·컴포넌트를 쓴다. 스프라이트 창 [반전] = 캐릭터 방향 | 빌드(Release→Debug)·실행, **Claude Code 화면 자동 확인**(불러오기·클립 추가·나열 `0~11`·반복 재생·반전·Undo·정상 종료). 아래 확인 목록 11~16은 사용자 확인 |
| 6 | 직렬화: anim.json 읽기/쓰기를 파일 하나에 모음, 저장 확인(`Has_Unsaved`/`Save`). 형식은 기획에 따라 바뀔 수 있음 | |

- 단계 재배치(2026-12-08): 스프라이트 데이터가 아직 없어 그림이 필요 없는 클립 편집·트랙을 먼저 한다.

- 빌드: 1단계 직후 빌드는 기존 템플릿 `DNF_Tool.cpp`(리소스 ID 없음) 때문에 실패. 2-1에서 교체 후 확인.
- 2-1 메모
  - ServerLib 헤더(`CEventQueue.h`, `CClient.h`)가 `<queue> <mutex> <thread>`를 pch에 기대므로 툴 pch에도 Client와 같은 표준 헤더를 둔다.
  - `framework.h`, `targetver.h`, `DNF_Tool.h`, `small.ico` 템플릿 잔재는 이후 정리됨 (2026-12-08 확인: 폴더·vcxproj 모두 없음).
  - Release exe가 Debug 엔진 DLL을 로드하면 `TimerManager_Add_Timer(wstring)`에서 크래시(0xC0000005). Debug/Release CRT의 `std::wstring` 배치가 달라서다. DLL 출력 경로가 구성별로 나뉘지 않아 마지막에 빌드한 구성의 DLL이 남는다 → 아래 엔진 요청 참고.

- 2-2 메모
  - `imgui_internal.h`(DockBuilder)는 pch.h에서만 include한다. Debug의 엔진 `#define new DBG_NEW`가 placement new를 깨서 `push_macro/undef/pop_macro`로 감쌌다.
  - 탭 전환은 요청만 받고 다음 프레임 시작에 적용한다 (한 프레임에 두 툴 창이 섞이지 않게). 초기화 실패 시 이전 툴에 머물고 탭 선택도 되돌린다.
  - 비활성 툴 도킹스페이스는 KeepAliveOnly로 유지하되, 한 번도 들어가지 않은 툴은 제출하지 않는다 (노드가 먼저 생기면 기본 배치가 안 만들어짐).
  - 창 배치 파일: `DNF_Tool/Bin/imgui_tool.ini` (`../Bin/` 상대경로라 Default·Bin 어느 쪽에서 실행해도 같음).
  - ImGui `ViewportsEnable`은 끔 (고정 창 + 백버퍼 복사 구조).
  - 한글 UI 문자열: vcxproj에 `/execution-charset:utf-8` 추가(승인됨). `/utf-8`은 원본 문자셋까지 UTF-8로 바꿔 아직 CP949인 엔진·ServerLib 헤더가 깨진다(C2018, C4828). 툴 소스는 BOM이 있어 원본 문자셋과 무관하게 UTF-8로 읽힌다. 폰트는 맑은 고딕.
  - 상태 표시(상태 메시지 | 현재 툴 | FPS)는 하단 상태바 대신 메뉴바 오른쪽 끝에 구분선으로 나눠 표시 (사용자 요청).
  - 사용자 확인: 탭 3개 전환 시 배치 유지, 재실행 후에도 배치 유지.
  - 종료 시 저장 확인(WM_CLOSE → `Has_Unsaved`)은 저장하는 툴이 생기는 6단계에서 붙인다.

- 2-3 메모
  - 이전 프로젝트 대비 개선: `GetCursorPos` 대신 ImGui 마우스 좌표, 전역 해상도 대신 실제 백버퍼 크기로 배율 계산, 바깥은 clamp 대신 false 반환, hovered는 `IsItemHovered`(이미지 자체), 백버퍼 크기가 바뀌면 복사본 재생성, 싱글톤 아님.
  - 복사 시점: `Draw → Render_World → Capture_Frame → ImGui`. FLIP 스왑체인이라 `GetBuffer(0)`이 항상 현재 백버퍼.
  - 툴 배경 지우기 색을 검정 → 어두운 회색으로 바꿈 (레터박스와 구분).
  - Scene 창 이름은 툴마다 달라야 한다 (`"Scene##<툴>"`). 한 창은 한 도킹 노드에만 들어가기 때문.
  - 기존 `imgui_tool.ini`에는 Scene 창이 없는 배치가 저장돼 있어 `imgui_tool.ini.bak`으로 이름을 바꿔 두었다 (필요 없으면 삭제).

- 3-1 메모
  - AnimCore는 표준 라이브러리만 쓴다 (엔진 타입·매크로·CBase 없음, 값 타입). `namespace Tool`, 파일은 `CAnim*` 이름 + `10. Anim` 필터.
  - 검증 방법: 스크래치 폴더에 표준 헤더만 담은 가짜 `pch.h`를 두고 `cl /W4`로 단독 컴파일·테스트. 엔진 헤더 없이 컴파일되면 "엔진을 모름"이 지켜진 것.
  - `std::min`/`std::max`는 `(std::min)(...)`로 쓴다. 툴 pch가 `NOMINMAX` 없이 Windows.h를 포함하기 때문.
  - 구간 속도는 반올림 때문에 ×2 후 ×0.5가 원래 값과 1ms 다를 수 있다 (예: 33 → 17 → 34). 정확한 되돌리기는 Undo로 한다.
  - 상한: 스프라이트 번호 99999, 펼친 프레임 4096장, 프레임 ms 1~60000, 배속 0.05~20.

- 4-1 메모
  - 패널은 `CAnimTool.cpp` 안의 함수(`Draw_ClipListPanel` 등)로 두고 필요한 상태만 인자로 받는다 (TOOL.md 3절).
  - 문서가 바뀌면 같은 프레임 안에서 바로 재생기·입력칸을 맞춘다 (`Sync_FromDocument`를 창 사이마다 호출, 삭제된 클립을 읽지 않게).
  - ImGui 입력칸은 char 버퍼(`ANIM_CLIP_EDIT_UI`)를 쓴다. 입력 중인 칸은 ImGui가 자체 버퍼를 쓰므로 문서 값으로 덮어써도 타이핑이 끊기지 않는다.
  - `imgui_tool.ini`에 빈 툴 시절 Animation 배치가 남아 있으면 기본 배치(`Build_DefaultLayout`)가 적용되지 않아 새 창이 떠 있는 상태로 보인다. 드래그로 붙이거나 ini를 지운다(삭제는 승인).
  - VS가 솔루션을 연 채로 `.vcxproj.filters`를 밖에서 고치면 VS가 메모리의 이전 내용으로 덮어쓸 수 있다 (4-1 등록분 파일 항목이 사라졌던 적 있음, 원인 확인 필요). 필터를 고친 뒤 VS에서 다시 로드하고, 커밋 전 필터 항목을 확인한다.
  - 패널 안에서 문서를 수정하면 같은 프레임 안에서 클립이 '오류 ↔ 정상'으로 바뀔 수 있다. 만든 클립 포인터(`Get_Clip`)는 패널 맨 위에서 받아 두지 말고 쓰기 직전에 다시 받고, null 여부로 판단한다 (오류 문자열로 판단하면 어긋남. 4-1에서 null 접근 크래시 발생 후 수정).
  - 빌드 확인은 Release → Debug 순서 (Bin이 구성 공용이라 마지막 exe가 Debug 엔진 DLL과 맞아야 함). 섞이면 `TimerManager_Add_Timer`에서 0x0 읽기 위반.

- 4-1b 메모
  - 5단계 렌더러 전에 실물 확인용으로 ImGui `AddImage`에 시트 SRV를 직접 그린다 (엔진·셰이더 변경 없음). Scene 창 위 실제 렌더는 5단계.
  - 시트 크기는 SRV → Texture2D 설명에서 읽어 UV를 계산한다.
  - 엔진 `CTexture::Create`는 실패 시 메시지 박스를 띄우고, 경로를 `wsprintf` 서식 문자열로 쓴다 → 툴이 파일 존재·`%` 포함 여부를 먼저 검사한다. (엔진 리뷰 사항: `%`가 든 경로에서 깨짐)
  - 불러오기는 해석·시트 로드가 모두 성공했을 때만 교체한다. 경로는 아직 저장하지 않는다.
  - ImGui DX11 백엔드는 선형 필터라 확대 시 약간 흐리다. 필요하면 그리기 콜백으로 포인트 샘플러.
  - 테스트 리소스: 사용자 로컬 `E:\DnFResource\...\bin\out\ac_body0022.sprite.json` (프로젝트 밖, 커밋 안 함)

- 4-2 메모
  - 트랙은 `Draw_AnimTrack(입력, 상태, 요청)` 함수 하나. 문서·재생기를 모르고, 조작 결과를 `ANIM_TRACK_REQUEST`로 돌려주면 `CAnimTool::Apply_TrackRequest`가 문서 메서드로 반영한다 (다른 툴에서도 재사용 가능).
  - 시간 축은 만든 클립이 아니라 **원본 `vecFrameMs`**로 계산한다 → 나열 입력 중 오류여도 마지막 성공한 길이로 트랙이 보인다. 범위를 벗어난 이벤트는 빨간 테두리 + 이름 앞 `(!)`.
  - 드래그는 매 프레임 `Set_EventSpan`을 병합 키 `event_span:<번호>`로 부르고, 마우스를 놓으면 `End_Merge` → 드래그 한 번 = Undo 한 단계.
  - Ctrl·Shift를 누른 동안은 줄 영역의 세로 휠 스크롤을 끈다 (휠을 확대·좌우 이동에 씀).
  - 기존 `imgui_tool.ini`가 있으면 새 "트랙" 창은 기본 배치에 들어가지 않고 떠 있다 (4-1 메모와 같은 이유). 드래그로 붙이거나 ini를 지운다.
  - 원래 4-2 항목이던 **구간 선택**(구간 속도·구간 ms용)은 4-3의 구간 속도 UI와 함께 한다.
  - (4-2 후) **재생 창을 트랙 도구 줄로 합침**: 재생/일시정지·처음부터·한 칸 이동·미리보기 속도·현재 위치 표시가 트랙과 재생 창에 겹쳐 있었다. 재생 버튼도 위젯은 요청(`bTogglePlay`, `bRestart`, `iStepFrames`, `fPlayRate`)만 돌려주고 툴이 재생기에 반영한다. "재생" 창과 `Draw_PlaybackPanel` 제거.
  - (4-3에서 완료) 클립 속성의 프레임별 ms 표 → 트랙 프레임 구간 선택 + 인스펙터.

- 4-3 메모
  - 인스펙터도 트랙처럼 문서를 모르는 위젯(`Draw_AnimInspector(입력, 상태, 요청)`). 반영은 `CAnimTool::Apply_InspectorRequest`. 구간 적용은 트랙 상태의 선택 구간 기준.
  - 선택은 이벤트 하나 또는 프레임 구간 하나 (`ANIM_TRACK_STATE::Select_Event` / `Select_Frames`가 서로를 지움). 인스펙터는 둘 중 하나를 보여 준다.
  - 프레임 줄 클릭은 재생 위치 이동이 아니라 구간 선택(그 프레임으로 재생 위치도 옮김). 재생 위치만 옮기려면 눈금자.
  - 입력칸은 칸마다 병합 키(`event_param:<i>:<키>`, `event_name:<i>`, `frame_ms:<f>`)라 칸 하나를 끄는/타이핑하는 동안이 Undo 한 단계.
  - `Set_AllFrameMs`는 `Set_SegmentMs`(전체 = 0~끝)로 합쳤다. AnimCore 구간 함수는 범위 밖 구간을 거부한다(붙이지 않음).
  - 문서가 값 타입·범위를 한 번 더 맞춘다 (`Set_EventNum`: INTEGER 반올림, BOOL 0/1, 범위 clamp, 문자열 키에 숫자 거부). 위젯이 잘못 보내도 데이터가 깨지지 않게.
  - 남은 중복: `Copy_ToBuffer`가 `CAnimTool.cpp`와 `CAnimInspectorWidget.cpp`에 각각 있다. 공용 툴 유틸 파일을 만들 때 합친다 (새 파일·vcxproj 승인 필요).

- 5-1 메모
  - 렌더 경로: `Render_World`(엔진 Draw 뒤) → `CToolSpriteRenderer::Begin`(백버퍼 RTV 다시 잡기, 원본 뷰포트, 캔버스 행렬) → `Draw_*`. 엔진 공개 API만 쓴다 (`CShader::Add_EffectVariable`로 `g_vUVRect` 등록, `Set_GPU_Texture(SRV)`, `CVIBuffer_Rect`). 엔진 수정 없음.
  - 좌표: 월드 픽셀, y 아래가 + (스프라이트 캔버스와 같은 방향). 캔버스 행렬에서 y를 뒤집고, 사각형은 세로 크기를 음수로 줘서 v=0이 위에 오게 한다. 피벗 = 월드 원점, 카메라는 캔버스 가운데.
  - 셰이더·버퍼는 렌더러가 직접 소유한다 (ResourceManager는 전역 키·해제 API 없음).
  - 렌더러는 지금 `CAnimTool`이 소유. 두 번째 툴이 쓰면 셸 소유 + `CToolContext`로 옮긴다.
  - **HLSL은 BOM 없는 UTF-8**: fxc/D3DCompile이 BOM을 `error X3000: Illegal character`로 거부한다 (CLAUDE.md 7절 예외로 옮김).
  - 셰이더 위치 `DNF_Tool/Bin/Shader/` (클라이언트와 같은 관례). `Bin/`이 gitignore라 커밋 시 `git add -f`. 경로는 `../Bin/Shader/...`라 Default·Bin 어디서 실행해도 같다.
  - 4-1b의 ImGui `AddImage` 미리보기는 제거했다. 스프라이트 창은 불러오기·정보·보기 옵션(반전·캔버스·확대)과 "그릴 수 없는 이유" 글자만.
  - 기존 `imgui_tool.ini`에서는 스프라이트 창이 Scene과 같은 칸의 탭으로 남아 Scene을 가린다. 새 기본 배치는 왼쪽 아래 칸 → 드래그로 옮기거나 ini를 지운다(삭제는 승인).
  - **화면 자동 확인 방법**: 스크래치패드 `ui.ps1`(SetCursorPos·mouse_event·SendKeys + 창 캡처). SendKeys에서 `~`는 Enter라 `{~}`로 쓴다.
  - (5-1 후 수정) 프레임 나열 편집·Undo로 **프레임 수**가 바뀌면 트랙을 자동으로 다시 맞춘다 (`CAnimTool::m_iSyncedFrameCount`). ms만 바뀐 경우(구간 ms·속도)는 맞추지 않는다: 확대해서 편집하던 화면이 튀지 않게.
  - (5-1 후 수정, **3-2부터 있던 크래시**) 프레임 수를 줄이면(Undo, 나열 타이핑) `vector subscript out of range`. 원인: 문서가 클립을 같은 주소(`m_vecBuilds[i].tClip`)에 다시 만들어, `CAnimPlayer::Refresh_Clip`이 맨 앞에서 부르던 `Get_ClipMs()`가 이전 포인터로 **새 클립**의 범위 밖 프레임을 읽었다. 수정: 재생기가 현재 프레임의 시작 ms(`m_iFrameStartMs`)를 직접 기억하고, `m_iFrame`은 `Set_Frame`으로만 바꾼다. `Refresh_Clip`은 이전 클립을 읽지 않는다. 단독 테스트 `test_refresh.cpp`(디버그 CRT)로 수정 전 재현 → 수정 후 통과 확인, 화면 자동 확인도 통과.
  - 교훈: 문서 안 객체의 주소는 "바뀔 수 있다"뿐 아니라 **같은 주소에 다른 내용이 올 수 있다**. 포인터를 받은 쪽은 갱신 전에 이전 포인터로 읽지 않는다 (TOOL.md 3절 버전 번호 규칙의 보충).

- 5-2 메모
  - 원형 키: `Tool_Anim_Proto_Component_Sprite`, `Tool_Anim_Proto_GameObject_Character` (전역, 해제 API 없음 → 접두사). 등록은 `CToolCharacter::Register_Prototypes`, 생성은 `CToolCharacter::Spawn`(GameObject_Desc로 Clone, Transform은 엔진 기본 원형). 등록 실패(이미 있는 키) 시 넘긴 원형은 툴이 해제한다 (엔진 `Add_Prototype`은 실패해도 해제하지 않음).
  - 컴포넌트·캐릭터의 데이터는 **확정 아님** (사용자 지시). 엔진 컴포넌트가 정해지면 옮기는 것은 이미 정해진 계획이다.
  - 이벤트 델리게이트는 창구만 열어 둠 (사용자 지시: 받는 쪽 미구현). 툴은 구독하지 않는다.
  - 화면 피벗 = Transform (x, y − z). 지금 캐릭터는 원점에 있어 화면은 5-1과 같다.
  - 반복 횟수는 컴포넌트가 센다 (`Play_Clip`에서 0). [처음부터]는 재생기 직접 조작이라 5-1처럼 횟수를 유지한다.
  - 새 필터 `02. Object` 추가 (`CToolCharacter`). `CAnimSpriteComponent`는 `10. Anim\01. Tool`.
  - Debug 종료 시 메모리 누수: 사용자 확인으로 출력 없음 (아래 16).
  - 커밋 `e5aee54`.

## 사용자 확인 목록 (화면 조작이 필요한 것)

> 확인하면 줄 끝에 `OK` 또는 문제를 적는다. 2026-12-08: Claude Code가 화면 자동 조작(5-1 메모)으로 1~10을 확인했다. 사용자도 한 번 더 본다.

| # | 단계 | 시나리오 | 기대 결과 | 결과 |
|---|---|---|---|---|
| 1 | 4-1b | 스프라이트 창 [열기...] → `ac_body0022.sprite.json` | 이름·프레임 수·캔버스 500×500 표시, 오류 없음 | OK (Claude 자동) |
| 2 | 5-1 | 클립 재생 중 Scene 창 | 피벗 십자선이 발밑, 프레임이 재생 위치를 따라 바뀜 | OK (Claude 자동) |
| 3 | 5-1 | 스프라이트 창 [반전] 켜기 → Scene | 피벗 기준으로 좌우 대칭 (몸이 옆으로 밀리지 않음) | OK (Claude 자동) |
| 4 | 4-1 | 클립 속성에서 나열을 잘못 입력(`0,,a`) → 고치기 반복 | 크래시 없음, 오류 표시 후 정상 복귀 | OK (Claude 자동) |
| 5 | 4-3 | 트랙 프레임 줄 클릭 / 드래그 / Shift+클릭 | 노란 테두리 + 세로 띠, 인스펙터가 구간 정보로 바뀜, 재생 위치가 고른 프레임으로 | 클릭·드래그 OK (Claude 자동), Shift+클릭은 미확인 |
| 6 | 4-3 | 구간 선택 → 인스펙터 [ms 적용] (예: 50) → Ctrl+Z | 구간 칸 폭이 바뀌고, Ctrl+Z 한 번에 원래대로 | OK (Claude 자동) |
| 7 | 4-3 | 구간 선택 → [속도 적용] ×2 | 구간 ms가 절반(반올림), 트랙 칸 폭 반영 | OK (Claude 자동) |
| 8 | 4-3 | 이벤트 클릭 → 인스펙터 이름 입력 | 트랙 막대 글자가 바로 바뀜. 타이핑 전체가 Undo 한 단계 | OK (Claude 자동) |
| 9 | 4-3 | 이벤트 값 드래그(예: hitbox 값) → Ctrl+Z | 드래그 한 번 = Undo 한 단계 | OK (Claude 자동) |
| 10 | 4-3 | 이벤트 선택 중 프레임 줄 클릭 (또는 그 반대) | 선택이 서로 풀림 (하나만 선택) | OK (Claude 자동) |
| 11 | 5-2 | 스프라이트 불러오기 → 클립 추가 → 나열 `0~11`, [반복] 켜기 | Scene에 캐릭터가 걷고, 트랙 도구 줄 "반복 N회"가 늘어남 (5-1과 같은 화면) | 사용자 확인 필요 (Claude 자동 OK) |
| 12 | 5-2 | 스프라이트 창 [반전] 켜기/끄기 | Scene 캐릭터가 피벗 기준으로 좌우가 바뀜. 재생은 끊기지 않음 | 사용자 확인 필요 (Claude 자동 OK) |
| 13 | 5-2 | 재생 중 [일시정지] → [<] [>] → 트랙 눈금자 드래그(스크럽) | 프레임이 한 칸씩/드래그 위치로 바뀌고 Scene 그림이 따라감 | 사용자 확인 필요 |
| 14 | 5-2 | 클립 2개 만들고 목록에서 번갈아 선택 | 선택한 클립이 처음부터 재생, "반복" 횟수가 0부터 다시 | 사용자 확인 필요 |
| 15 | 5-2 | 나열 `0~11` 재생 중 Ctrl+Z로 이전 나열(`0`)로 되돌리기, 다시 Ctrl+Y | 크래시 없음, 트랙 자동 맞춤 | 사용자 확인 필요 (Claude 자동: Undo OK) |
| 16 | 5-2 | VS에서 Debug 실행(F5) → 위 조작 후 창 닫기 | 출력 창에 메모리 누수(`Detected memory leaks`) 없음, 종료 시 크래시 없음 | OK (사용자: 누수 출력 없음) |

## 결정 기록

| 날짜 | 결정 | 이유 | 옮긴 위치 |
|---|---|---|---|
| 2026-12-08 | 전 프로젝트 C++20 | 툴 자체 델리게이트 등 엔진과 같은 기능 사용 | CLAUDE.md 9절 |
| 2026-12-08 | ImGui는 엔진 DLL export 사용, 컨텍스트는 툴 셸만 | 엔진 소스 공유, 이중 컨텍스트 방지 | TOOL.md 4절 |
| 2026-12-08 | 뷰포트 = 백버퍼 복사 (이전 프로젝트 방식 개선) | 현재 엔진 API만으로 가능 | TOOL.md 5절 |
| 2026-12-08 | 창 고정 크기(1600×900 상수), DPI 인식 코드로 켬 | 엔진 Resize가 MRT·원본 뷰포트까지 바꿔야 해서 범위가 큼 | TOOL.md 5절 |
| 2026-12-08 | 엔진 씬 하나 + 툴이 오브젝트 소유 (임시) | 비활성 툴 오브젝트 갱신 방지, 레벨=툴 구조 회피 | TOOL.md 4절 |
| 2026-12-08 | 패널 = 함수, 상태는 책임별 타입으로 분리 | 패널 객체 방식의 보일러플레이트·데이터 이중화 제거, 상태 몰림 방지 | TOOL.md 3절 |
| 2026-12-08 | 시간: 데이터 정수 ms, 런타임 float 초 | 엔진 DT와 일관, 프레임마다 빼서 누적 오차 없음 | ANIM_TOOL.md 3절 |
| 2026-12-08 | 영상 참고 기능 제외 | 범위에 비해 과함 | ANIM_TOOL.md 6절 |
| 2026-12-08 | `Public`/`Private` 하위 폴더 금지, 분류는 vcxproj 필터로만 | 사용자 지시 | TOOL.md 2절 |
| 2026-12-08 | 프레임별 ms가 시간의 유일한 원천, 구간 속도는 편집 동작, `speed`·`loopFrom` 추가 | 실제 길이 계산 단순화, 이벤트 타이밍 가독성. 문제가 생기면 구간 속도 기능은 뺀다 | ANIM_TOOL.md 3절 |
| 2026-12-08 | 스프라이트 번호는 텍스트 나열(`0,1,2,7,12,210~216`), 쓴 모양 보존, 저장은 기존 `sequence` | 단일·범위 혼합 입력, 파일 형식 유지 | ANIM_TOOL.md 3-1절 |
| 2026-12-08 | 단계 재배치: AnimCore → 툴 UI(클립·트랙) → 렌더러 | 스프라이트 데이터 준비 전 | 이 문서 진행 상태 |
| 2026-12-08 | 이벤트 커서: 이전 프로젝트 `Emit_Notifies` 방식(정렬 키 + 커서)을 프레임 기준으로 개선. End 우선 정렬, 닫힌 시작, loopFrom 경계 이벤트 금지, 열린 이벤트·Stop | 시간 기준 비교의 float 오차 제거, 반복 시 짝 깨짐 방지 | ANIM_TOOL.md 4절 |
| 2026-12-08 | 코드 파일 수 제한 5개(.h/.cpp 쌍=1), 넘거나 vcxproj 변경 시 시작 전 승인 | 사용자 지시 (3-2에서 승인 없이 9개 수정) | CLAUDE.md 5절 |
| 2026-12-08 | 엔진 매크로 사용 (`NS_BEGIN`/`NS_END`/`USING`/`FD`) | 사용자가 누락분 수정(23b91d2) | CLAUDE.md 8절 |
| 2026-12-08 | 애니메이션 데이터 형식은 유동적: 기능만 구현, 직렬화는 파일 하나에 (6단계) | 기획에 따라 anim.json·이벤트 종류가 크게 바뀔 수 있음 | ANIM_TOOL.md 7절 |
| 2026-12-08 | Undo = 문서 통째 저장 + 병합 키, 공통 수정 함수(`Modify_Clip`) | 수정 종류마다 명령 클래스를 만들던 방식 대비 기능·형식 변경에 강함 | TOOL.md 3절 |
| 2026-12-08 | 툴 필터는 중첩: `10. Anim\00. Core`(AnimCore) / `10. Anim\01. Tool`(UI·문서). `11. AnimTool` 폐기 | `1x` 번호는 툴 하나씩(11 Effect, 12 Map)이라 충돌. 옮길 코드와 툴 전용 코드를 필터로 구분 | TOOL.md 2절 |
| 2026-12-08 | 이벤트 종류 표를 타입 있는 스키마로 (가안 `EventTypes`의 json 기본값 대신) | 가안은 값 타입·범위가 없어 인스펙터가 위젯을 고를 수 없고 json 의존. 스키마로 위젯·기본값·빠진 값 채우기를 한 표에서 해결 | ANIM_TOOL.md 4절 |
| 2026-12-08 | 이벤트에 선택 이름 `strName` 추가 (A안), 트랙은 언리얼 시퀀서식(이름 열 + 막대 안 이름) | 같은 종류 이벤트가 여럿이면 종류 이름만으로 구분이 안 됨. 비면 종류 이름을 써서 기존 데이터도 그대로 보임 | ANIM_TOOL.md 4절·8절 |
| 2026-12-08 | Scene 렌더 = 툴 셰이더 + `CToolSpriteRenderer`(입력은 `TOOL_SPRITE_DRAW` 하나), 스프라이트 창의 그림은 Scene으로 합침 | 엔진 렌더 경로로 실제 모습 확인, 점 샘플링으로 확대 시 선명, 보는 곳 하나 | ANIM_TOOL.md 10절 |
| 2026-12-08 | HLSL 파일은 BOM 없는 UTF-8 | 셰이더 컴파일러가 BOM을 거부 (X3000) | CLAUDE.md 7절 |
| 2026-12-08 | 한 기능은 한 창에만. 재생 창을 트랙 도구 줄로 합침, 기능이 쌓이면 병합안을 먼저 제안 | 창마다 같은 기능(재생·스크럽·현재 위치)이 있으면 어디서 조작할지 헷갈리고 고칠 곳이 늘어 툴 사용 난이도가 오른다 (사용자 피드백) | TOOL.md 3절 |

## 미결 질문

- 서버가 애니메이션 판정(히트박스 타이밍)을 직접 계산할 계획이 있는가 → 런타임 시간 단위에 영향
- 애니메이션 툴 기능 목록 확정 (ANIM_TOOL.md 6절의 포함 후보)

## 엔진에 요청할 것 (리뷰 범위라 사용자가 반영)

> 최신 목록은 `TOOL.md` 7절로 옮겼다. 아래는 이 작업 당시 기록.

| 항목 | 필요한 시점 | 내용 |
|---|---|---|
| Release ImGui export | 완료 | Release\|x64 전처리기에 `IMGUI_API=__declspec(dllexport)` |
| 구성별 DLL 분리 | Release 툴/클라 실행 확인 전 | 엔진 dll·lib 출력과 `UpdateLib.bat` 복사 대상이 Debug/Release 공용이라 구성이 섞인다. 예: 엔진 `OutDir`을 `Bin\$(Configuration)\`로, bat에 구성 인자 전달, 툴·클라 `OutDir`/라이브러리 경로도 구성별로. 또는 sln에서 Tool→Engine 프로젝트 종속성 추가(같은 구성으로 엔진도 빌드). vcxproj/sln 변경이라 승인 필요 |
| 해상도 변경(Resize) A안 | 창 크기 조절이 필요할 때 | 스왑체인·DSV·`m_tOriginViewPort`·디퍼드 MRT 5개·RenderManager 전체화면 행렬·카메라 뷰포트·UI 캔버스·입력 창 크기를 함께 갱신. 이전 엔진 `Graphic_Device.cpp:58-124`는 일부만 처리 |
| 마우스 좌표 변환 API | UI 툴 전 | `InputManager_Set_ViewportMapping(이미지 영역, 게임 해상도)` 같은 형태. 설정 시 `m_tMousePos`를 게임 픽셀로 변환 |
| 입력 차단 | 툴 단축키 충돌 시 | ImGui가 입력을 가져갈 때 엔진 입력을 막는 수단 |
| 오프스크린 렌더 | 한 툴에 미리보기 여러 개가 필요할 때 | 전용 DSV 포함 생성/크기 변경/해제, Begin/End(뷰포트 설정·복원), RenderManager 출력 타깃 지정 |
