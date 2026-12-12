# Packer 툴 사양

Rabi(Npk Extractor Rabi) 출력 → 시트 PNG + `<이름>.sprite.json`(FORMAT.md 1절)을 만드는 탭.
외부 `AnimPacker.exe`(명령줄, 사용자 로컬 `E:\DnFResource\DnfAnimTools\DnfAnimTools\packer\main.cpp`)를 툴로 옮긴 것이다. 사용법은 `Docs/Tool/TOOL_USAGE.md` 3절.

## 1. 목표

- 패커를 계속 써야 하므로, 팀원이 레포만 받아도 쓸 수 있게 DNF_Tool 탭으로 둔다 (2026-12-08 사용자 결정).
- 결과는 외부 패커와 **같아야 한다**: 같은 입력이면 sprite.json 바이트 동일, 시트 PNG 픽셀 동일 (2026-12-08 `ac_body0022`로 확인).

## 2. 입력, 출력

- 입력: IMG 하나 = 폴더 하나. 이미지와 위치 정보 파일이 **같은 폴더**에 있다.
  - A) `sheet.png` + `sheet_layout.txt` (Rabi "가로 시트". 확인함)
  - B) `frame_NNN.png` + `trim_offsets.txt` (Rabi "개별 PNG". 원본 코드를 옮김, 확인 필요)
  - 줄 형식: `frame_000  x=0  y=0  size=33x97  left=231  top=226  원본캔버스=500x500`. `#` 줄은 주석.
  - 캔버스 정보가 없으면 500×500.
- 출력: `<출력폴더>/<IMG이름>.sprite.json` + `<IMG이름>_<장>.png` (같은 폴더). IMG 이름 = 폴더 이름에서 끝의 `.img`를 뺀 것.
- 값의 출처:

| sprite.json | 출처 |
|---|---|
| `canvas` | Rabi `원본캔버스` (키에 `캔버스` 또는 `canvas`가 든 값) |
| `pivot` | **사용자 입력** (아처 몸체 250,323. 음수면 캔버스 가운데). 패킹 한 번에 목록 전체 공통. [발밑 자동 찾기](`CSpritePacker::Find_FootPivot`)가 몸체 IMG의 가장 앞 프레임에서 발끝을 재서 입력칸을 채워 준다 (x = 캔버스 가운데, y = 맨 아래 불투명 픽셀 바로 아래. 지면은 보통 2~3픽셀 위라 눈으로 조정) |
| `frames[i].origin` | Rabi `left`, `top` (여백 제거 전 캔버스 위치) |
| `frames[i].src`, `sheet` | 패커가 새 시트에 배치한 위치 |
| 빈 번호 | `null` |

## 3. 배치

- 줄 배치(shelf packing): 원작 번호 순으로 왼쪽→오른쪽, 가로가 넘치면 다음 줄, 세로가 넘치면 다음 장.
- 시트 가로 = 페이지 크기, 세로 = 실제로 쓴 높이.
- 페이지 64~16384, 간격 0~64. 페이지보다 큰 프레임은 그 IMG 실패.

## 4. 코드 구조 (필터 `13. Packer`)

| 파일 | 역할 |
|---|---|
| `CSpritePacker` | 패킹만 (UI 모름). `Pack(SPRITE_PACK_DESC) → SPRITE_PACK_REPORT`. **Rabi 형식에 기대는 코드는 `.cpp`의 `Load_SheetLayout` / `Load_TrimOffsets` / `Load_Input`에만** 둔다 (Rabi 출력이 바뀌면 여기만). sprite.json 글자 모양은 `Make_SpriteJson` 한 곳 |
| `CPackTool` | 탭 (`CToolBase`). 창: 패킹 설정 / 결과. Scene은 쓰지 않는다. 결과 확인은 Animation 탭 [열기...] (미리보기를 두 곳에 두지 않는다) |

- PNG: DirectXTex WIC (`WIC_FLAGS_FORCE_RGB | WIC_FLAGS_IGNORE_SRGB`로 바이트 그대로 RGBA). 저장도 WIC PNG. 파일 크기는 외부 패커(stb)와 달라도 픽셀은 같다.
- json: 엔진이 공개하는 `nlohmann::ordered_json`. frames는 한 줄에 하나 (diff, 검토용, 외부 패커와 같은 모양).
- COM: 엔진, 툴 어디에도 `CoInitialize`가 없어 `CPackTool::Initialize`에서 `CoInitializeEx`(STA), `Free`에서 이 툴이 올린 몫만 내린다. 폴더 고르기 창(`IFileOpenDialog`)과 WIC가 쓴다.

## 5. 외부 패커와 다른 점

- 명령줄 → 폴더 고르기 창 (여러 개 선택).
- stb → DirectXTex (툴에 이미 링크, 새 외부 라이브러리 없음).
- `--anim`(anim.json 동작 순서로 줄을 나눠 시트를 동작별로 정리) **없음**. anim.json 형식이 정해진 뒤(Animation 6단계) 필요하면 넣는다. 읽는 결과는 같고 시트 모양만 다르다.

## 6. 남은 작업

| 항목 | 내용 |
|---|---|
| B 형식 확인 | Rabi "개별 PNG" 출력으로 패킹해 보고, 외부 패커 결과와 비교 |
| 설정 기억 | 입력, 출력 폴더, 피벗을 저장하지 않는다. 자주 쓰면 ini 등에 저장 |
| 비동기 패킹 | 지금은 동기라 큰 IMG가 많으면 화면이 멈춘다. 작업 스레드 + 진행 표시 |
| 상위 폴더 한 번에 추가 | NPK 폴더를 고르면 아래 IMG 폴더를 모두 추가 (지금은 여러 개 선택으로 대신) |
| `--anim` 정리 | 5절 |
| 공용 유틸 | UTF-16→UTF-8 변환이 `CAnimTool.cpp`, `CPackTool.cpp`, `CSpritePacker.cpp`에 각각 있다. `Copy_ToBuffer`(Anim) 중복과 함께 공용 툴 유틸 파일로 합칠 후보 (새 파일, vcxproj 승인) |
