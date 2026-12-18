# 작업: tool-packer

- 브랜치: `bj/feature/tool-packer` (`bj/develop`에서, tool-anim 5-2 머지 후)
- 목표: 외부 `AnimPacker.exe`(명령줄)를 DNF_Tool의 "Packer" 탭으로 옮긴다. 팀원이 레포만 받아도 Rabi 출력 → 시트 PNG + sprite.json을 만들 수 있게.
- 관련 문서: `Docs/Tool/TOOL.md`, `Docs/FORMAT.md` 1절(sprite.json), `Docs/Tool/Packer/PACKER_TOOL.md`(사양), `Docs/Work/done/tool-anim.md`
- 원본: `E:\DnFResource\DnfAnimTools\DnfAnimTools\packer\main.cpp` (사용자 로컬, 427줄)
- 2026-12-18 `done/`으로 옮김. Rabi 폴더 입력은 2026-12-10에 NPK 입력으로 바뀌었다 (`Work/tool-npk.md`). 아래 확인 목록도 그쪽 목록으로 대체됐다.

## 진행 상태

| 단계 | 내용 | 상태 |
|---|---|---|
| 1 | `CSpritePacker`(Rabi 출력 읽기, 줄 배치, 시트 PNG, sprite.json 저장), `CPackTool`(Packer 탭: 입력 폴더 목록, 출력 폴더, 피벗, 페이지, 여백, [패킹], 로그), `CToolApp` 등록(Animation 다음 탭), vcxproj, filters(`13. Packer`) | 빌드(Release→Debug), 실행, **Claude Code 자동 확인**: 외부 AnimPacker와 같은 입력(`ac_body0022`)으로 비교 → sprite.json 바이트 동일, 시트 PNG 픽셀 동일(2048×939). 실패 폴더 로그, Animation 탭에서 결과 열기, 정상 종료. 아래 확인 목록은 사용자 확인 |

## 가정, 범위

- 입력: IMG 하나 = 폴더 하나. 그 폴더 안에 Rabi가 뽑은 이미지와 위치 정보 파일이 **같이 있다** (사용자 지시).
  - A) `sheet.png` + `sheet_layout.txt` (Rabi "가로 시트". 실제 확인한 형식)
  - B) `frame_NNN.png` + `trim_offsets.txt` (Rabi "개별 PNG". 원본 패커가 지원해서 함께 옮김)
  - 줄 형식: `frame_000  x=0  y=0  size=33x97  left=231  top=226  원본캔버스=500x500`
- 출력: `<출력폴더>/<IMG이름>.sprite.json` + `<IMG이름>_<장>.png` (같은 폴더, FORMAT.md 1절). Animation 탭 [열기...]로 바로 읽힌다.
- 이번에 빼는 것: `--anim`(동작별 줄 정리). anim.json 형식(tool-anim 6단계)에 기대므로. 지금은 프레임 번호 순 배치. 엔진, 툴이 읽는 결과는 같고 시트 모양만 다르다.

## 메모

- 1단계 메모
  - 원본 패커와 다른 점: stb → DirectXTex(WIC, `WIC_FLAGS_FORCE_RGB | IGNORE_SRGB`로 바이트 그대로 RGBA), 명령줄 → 폴더 고르기 창(`IFileOpenDialog`, 여러 개 선택), `--anim` 제외. 배치, sprite.json 글자 모양은 원본과 같다 (비교로 확인).
  - PNG 파일 크기는 원본(stb)과 다르다 (압축기 차이). 픽셀은 같다.
  - COM: 엔진, 툴 어디에도 `CoInitialize`가 없어 `CPackTool::Initialize`에서 `CoInitializeEx`(STA), `Free`에서 이 툴이 올린 몫만 `CoUninitialize`.
  - 패킹은 동기 실행이라 큰 IMG 여러 개면 그동안 화면이 멈춘다. 불편하면 작업 스레드로 옮긴다.
  - 설정(입력, 출력, 피벗)은 저장하지 않는다. 껐다 켜면 다시 고른다.
  - 남은 중복: UTF-16→UTF-8 변환이 `CAnimTool.cpp`, `CPackTool.cpp`, `CSpritePacker.cpp`에 각각 있다 (tool-anim의 `Copy_ToBuffer`와 함께 공용 툴 유틸 파일로 합칠 후보, 새 파일, vcxproj 승인 필요).
  - B 형식(`frame_NNN.png` + `trim_offsets.txt`)은 테스트 입력이 없어 확인하지 못함 (확인 필요). 원본 패커 코드를 그대로 옮겼다.
  - 빌드 시 `ServerLib/Public/Net_Header.h` C4819 경고(CP949)는 기존 것. 이번 변경과 무관.

## 사용자 확인 목록

| # | 시나리오 | 기대 결과 | 결과 |
|---|---|---|---|
| 1 | Packer 탭 → [폴더 추가...]로 Rabi IMG 폴더 여러 개 선택(Ctrl/Shift) | 목록에 폴더 이름이 쌓이고, 같은 폴더는 한 번만. 툴팁에 전체 경로 | 사용자 확인 필요 (Claude 자동: 1개 OK) |
| 2 | [출력 폴더...] → [패킹] | 결과 창에 `[완료] 이름: 프레임 N개 → 시트 M장`, 출력 폴더에 sprite.json + png | 사용자 확인 필요 (Claude 자동 OK) |
| 3 | 레이아웃 파일이 없는 폴더를 섞어 패킹 | 그 폴더만 빨간 `[실패]`, 나머지는 계속 성공 | 사용자 확인 필요 (Claude 자동 OK) |
| 4 | Animation 탭 → 스프라이트 [열기...]로 만든 sprite.json → 클립 재생 | 외부 패커 결과와 같은 그림, 피벗 발밑 | 사용자 확인 필요 (Claude 자동: 불러오기 OK) |
| 5 | 페이지 크기를 512로 줄여 패킹 | 시트가 여러 장(`_0`, `_1` …)으로 나뉘고 Animation 탭에서 그대로 읽힘 | 사용자 확인 필요 |
| 6 | [출력 폴더 열기] | 탐색기에서 출력 폴더가 열림 | 사용자 확인 필요 |

## 결정 기록

| 날짜 | 결정 | 이유 | 옮긴 위치 |
|---|---|---|---|
| 2026-12-08 | 패커를 외부 exe 대신 툴 탭으로 | 패커를 계속 써야 하고, 팀원이 레포만으로 쓸 수 있게 (사용자 결정) | PACKER_TOOL.md 1절 |
| 2026-12-08 | PNG는 DirectXTex(WIC), json은 엔진 nlohmann | 툴에 이미 링크됨, 새 외부 라이브러리 없음 | PACKER_TOOL.md 4절 |
