# Packer 툴 사양

원작 NPK 안의 IMG → 시트 PNG + `<이름>.sprite.json`(FORMAT.md 1절)을 만드는 탭. 사용법은 `Docs/Tool/TOOL_USAGE.md` 2절.
만들어 온 과정은 `Docs/Work/done/tool-packer.md`(외부 AnimPacker 이식), `Docs/Work/tool-npk.md`(NPK 직접 읽기).

## 1. 목표

- 팀원이 레포와 NPK만 있으면 쓸 수 있게 DNF_Tool 탭으로 둔다. 외부 툴(Rabi, AnimPacker)은 필요 없다.
- 기본 설정의 결과는 예전 방식(Rabi 폴더 → 패킹)과 같다: `ik_body0000`에서 sprite.json(이름 줄 제외)과 시트 PNG가 바이트 단위로 같다 (2026-12-10 확인).

## 2. 입력, 출력

- 입력: NPK 파일 하나와 그 안에서 고른 IMG들. 지원 버전은 Ver2 / 4 / 5 / 6 (Ver5는 2026-12-15에 이펙트 IMG 21개로 확인, `Work/done/tool-hazard.md` 1단계). **Rabi 폴더 입력은 2026-12-10에 뺐다.**
- 출력: `<출력폴더>/<IMG이름>.sprite.json` + `<IMG이름>_<장>.png` (같은 폴더). IMG 이름 = NPK 안 파일 이름에서 `.img`를 뺀 것.
- 값의 출처:

| sprite.json | 출처 |
|---|---|
| `canvas` | IMG 프레임 표의 캔버스 크기 (프레임마다 적힌 값 중 가장 큰 것) |
| `pivot` | **사용자 입력** (기본 250,323. 음수면 캔버스 가운데). 패킹 한 번에 고른 IMG 전체 공통. [발밑 자동 찾기](`CSpritePacker::Find_FootPivot`)가 몸체 IMG의 가장 앞 프레임에서 발끝을 재서 채워 준다 (x = 캔버스 가운데, y = 맨 아래 불투명 픽셀 바로 아래. 지면은 보통 2~3픽셀 위라 눈으로 조정) |
| `frames[i].origin` | 칸의 캔버스 안 위치 (3절) |
| `frames[i].src`, `sheet` | 칸을 새 시트에 배치한 위치 |
| 빈 번호 | `null` |

- `pivot`은 sprite.json을 단독으로 볼 때만 쓰인다. character.json을 거치면 캐릭터 피벗이 대신 쓰인다 (FORMAT.md 3절).
- 링크 프레임은 원본 프레임의 위치와 크기를 그대로 쓴다. 1x1 이하인데 풀리지 않는 프레임은 빈 프레임으로 본다.

## 3. 칸과 배치

프레임 하나가 차지하는 "칸"을 여백 제거 방식(`PACK_TRIM`)으로 정한다. 칸 밖으로 나가는 그림은 잘린다.

| 여백 제거 | 칸 |
|---|---|
| 안 함 | 캔버스 전체 (예: 500x500) |
| **프레임마다** (기본) | 그 프레임의 그림 조각. 용량이 가장 작다. 게임 리소스용 |
| 모든 프레임 공통 영역 | 모든 프레임의 그림을 덮는 가장 작은 네모. 칸 크기가 같고 프레임끼리 위치가 맞는다 |
| 크기 직접 지정 | 캔버스 가운데를 중심으로 한 (가로 x 세로) |

- 줄 배치(shelf packing): 원작 번호 순으로 왼쪽→오른쪽, 가로가 넘치면 다음 줄, 세로가 넘치면 다음 장.
- 시트 가로 = 페이지 크기, 세로 = 실제로 쓴 높이. 페이지 64~16384, 간격 0~64. 페이지보다 큰 칸이 있으면 그 IMG는 실패.
- 세로 정렬(`PACK_VALIGN`): 한 줄 안에서 위 / 가운데 / 아래. 시트 PNG의 모양만 바뀌고 그려지는 위치는 같다.
- 개별 PNG로 내보내기(`bSeparatePng`): `<출력폴더>/<IMG이름>/frame_000.png`처럼 칸마다 한 장. **이때 만들어지는 sprite.json은 클라와 툴이 읽지 못한다** (시트 이름이 `_0.png` 꼴이 아님, FORMAT.md 1절). 그림만 필요할 때 쓴다.

## 4. 코드 구조

| 파일 | 필터 | 역할 |
|---|---|---|
| `CPackTool` | `10. Anim/13. Packer` | 탭 (`CToolBase`). 창: 패킹 설정 / 미리보기 / 결과. Scene은 쓰지 않는다 |
| `CSpritePacker` | `10. Anim/13. Packer` | 패킹만 (UI 모름). `Pack(SPRITE_PACK_DESC) → SPRITE_PACK_REPORT`. 칸 계산 `Get_CellRect`는 미리보기와 같이 쓴다 |
| `CNpkSource` | `10. Anim/13. Packer` | NPK 하나를 열어 IMG 목록과 푼 프레임(RGBA + 위치)을 준다. 아래 해석 코드를 부르는 곳은 여기뿐 |
| `NpkFile`, `ImgFile`, `Inflate`, `Bc7Prep`, `Oodle` | `14. Npk` | 외부(NpkViewer_v4)에서 가져온 해석 코드. **이름 규칙 예외**이고 프로젝트 규칙으로 고쳐 쓰지 않는다 |

- 미리보기는 **패킹하기 전 원본**만 보여 준다. 패킹 결과는 Animation 탭에서 확인한다 (한 기능은 한 창에만, TOOL.md 3절).
- IMG의 버전, 프레임 수는 목록의 그 줄이 처음 보일 때 읽는다 (NPK 하나에 IMG가 수백 개다).
- PNG: DirectXTex WIC. json: 엔진이 공개하는 `nlohmann::ordered_json`, frames는 한 줄에 하나.
- COM: 엔진, 툴 어디에도 `CoInitialize`가 없어 `CPackTool::Initialize`에서 `CoInitializeEx`(STA), `Free`에서 이 툴이 올린 몫만 내린다. 고르기 창과 WIC가 쓴다.
- 끌어다 놓기: `CPackTool`이 창 프로시저를 감싸 `WM_DROPFILES`만 받는다. 툴을 관리자 권한으로 띄우면 탐색기에서 놓을 수 없다.

## 5. Oodle (ooz)

- 아바타 IMG 상당수가 Oodle로 압축돼 있어(Ver4 포함) 사실상 필수다.
- 소스는 `Library/ooz/`에 둔다. GPL v3라 **커밋하지 않고** 팀 안에서 `Library/ooz.zip`으로 공유한다.
- 없어도 빌드된다 (`Oodle.cpp`가 `__has_include`로 확인). 그 경우 Oodle IMG만 실패하고 Packer 창에 빨간 안내가 뜬다. 넣은 뒤에는 툴을 다시 빌드한다.
- `Oodle.cpp`만 파일별 컴파일 설정이 다르다 (PCH 안 씀, 준수 모드와 SDL 검사 끔). 이유는 `Work/tool-npk.md` "1단계 결과".
- ooz를 넣어 빌드한 `DNF_Tool.exe`를 팀 밖으로 내보내면 GPL 조건(소스 공개)이 붙는다.

## 6. 남은 작업

| 항목 | 내용 |
|---|---|
| 화면 확인 | `Work/tool-npk.md`의 "사용자 확인" 목록 (3단계, 4단계, 내보내기 방식) |
| 개별 PNG의 sprite.json | 클라와 툴이 읽지 못한다 (3절). 읽게 할지, json을 만들지 않을지 정해야 한다 |
| 팔레트 | Ver6 IMG의 팔레트 번호 선택이 없다 (항상 0번) |
| 닷지 제거 | 이펙트 IMG를 다룰 때 다시 본다 (Rabi가 정확히 무엇을 하는지 확인 필요) |
| 설정 기억 | 출력 폴더, 피벗, 옵션을 저장하지 않는다 |
| 비동기 패킹 | 지금은 동기라 큰 IMG가 많으면 화면이 멈춘다 |
| 공용 유틸 | UTF-16→UTF-8 변환이 `CAnimTool.cpp`, `CPackTool.cpp`, `CSpritePacker.cpp`에 각각 있다. `Copy_ToBuffer`(Anim) 중복과 함께 공용 툴 유틸 파일로 합칠 후보 (새 파일, vcxproj 승인) |
