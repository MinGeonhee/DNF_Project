# 작업: tool-npk

- 브랜치: `bj/feature/tool-npk` (`bj/develop`에서)
- 목표: Packer 탭이 NPK 파일을 직접 열어 IMG를 고르고, 지금과 같은 `<이름>.sprite.json` + `<이름>_<장>.png`를 `Resource/Avatar/<클래스>/`에 바로 만든다. 외부 Rabi 단계를 없앤다.
- 관련 문서: `Docs/Tool/TOOL.md`, `Docs/Tool/Packer/PACKER_TOOL.md`, `Docs/Tool/TOOL_USAGE.md` 0절, 2절, 3절, `Docs/FORMAT.md` 1절
- 가져올 코드: `C:\Users\mgh11\Downloads\NpkViewer_v4\src` (NPK, IMG Ver2 / 4 / 5 / 6 해석. README에 읽는 순서 있음)
- 지금 동작은 `PACKER_TOOL.md`를 본다. 아래 "단계별 계획"은 처음 계획이라 결과와 다른 곳이 있다 (예: 폴더 입력은 4단계에서 뺐다).
- 따라 할 화면: Npk Extractor Rabi (IMG 체크 목록, 프레임 목록, 여백 제거, 세로 정렬, 시트 간격, 팔레트)

## 진행 상태

| 단계 | 내용 | 상태 |
|---|---|---|
| 0 | 브랜치, ooz 소스 배치, `.gitignore` | ooz 배치와 `.gitignore`만 완료 (2026-12-10). 브랜치는 만들지 않고 `Min_Branch`에서 진행 (커밋 안 된 Character 탭 작업과 갈리지 않게) |
| 1 | 해석 코드 옮기기 (빌드 통과) | 완료 (2026-12-10). Release, Debug, ooz 없는 상태 모두 빌드 통과. Inflate 자가 검사는 2단계로 미룸 |
| 2 | 패커 입력 분리: 폴더(Rabi) / NPK | 완료 (2026-12-10). `ik_body0000` 결과가 폴더 입력과 바이트 단위로 같음 (아래 2단계 결과) |
| 3 | Packer 화면: NPK 열기, IMG 체크 목록, 출력 폴더 | 코드와 빌드 완료 (2026-12-10). 화면은 사용자 확인 대기 (아래 3단계 결과) |
| 4 | 폴더 입력 제거, 캔버스 크기 내보내기, 미리보기, 끌어다 놓기 | 코드와 빌드 완료 (2026-12-10). 화면은 사용자 확인 대기 (아래 4단계 결과) |
| 5 | (선택) 프레임 목록, 원본 미리보기 | 미리보기는 4단계에서 넣음. 프레임 표는 없음 (필요해지면) |
| 6 | 문서 갱신 | 완료 (2026-12-18) |

단계마다 멈추고 보고한다 (CLAUDE.md 5절). 단계마다 코드 파일 5개 이하.

## 왜 하는가

- 기존 문제 1: NPK → Rabi(외부 exe) → IMG 폴더 → Packer 두 번의 수작업이 필요하다. Rabi 출력 폴더 이름을 손으로 지으면(`a`, `b`) 결과 이름도 그렇게 나와, 2026-12-10에 6개 시트 이름을 손으로 고쳤다.
- 기존 문제 2: 프레임 위치를 Rabi가 쓴 `sheet_layout.txt`에서 다시 읽는다. Rabi 출력 형식이 바뀌면 깨진다 (PACKER_TOOL.md 4절이 이 의존을 한 곳에 가둬 둔 이유).
- 바꾸는 방법: IMG 프레임 표에 원래 들어 있는 값(위치, 크기, 캔버스)을 바로 읽는다.
- 개선되는 것: 결과 이름이 원작 IMG 이름 그대로 나온다. 중간 파일이 없다. 팀원이 레포와 NPK만 있으면 된다.

## 가정, 범위

- 작성 권한: 이 작업에서 쓰는 코드는 DNF_Tool뿐이다.
- **출력 형식은 바꾸지 않는다.** `sprite.json`(FORMAT.md 1절), 시트 이름 규칙(`<이름>_0.png`), 배치 방식(shelf packing)은 그대로다. 바뀌는 것은 입력뿐이다.
- **기존 폴더 입력(Rabi A, B 형식)은 남긴다.** 이미 뽑아 둔 폴더를 다시 패킹할 수 있어야 하고, 아래 "같은 결과" 확인의 기준이 된다.
- 패커 안쪽은 `SOURCE_IMG` / `SOURCE_FRAME`(`CSpritePacker.cpp`)만 받는다. NPK 입력은 이 구조체를 채우는 새 경로 하나로 넣는다. `Place_Frames`, `Make_SpriteJson`, 시트 굽기는 고치지 않는다.
- 뷰어 코드 중 가져오는 것: `NpkFile`, `ImgFile`, `Inflate`, `Bc7Prep`, `Oodle`. 가져오지 않는 것: `main.cpp`(Win32 창), `Renderer`(DX11 그리기), `Export`(PNG, 격자 시트 내보내기).
- 가져온 코드는 원본 이름을 유지한다 (`ImgFile`, `m_frames`). 1,100줄을 프로젝트 규칙으로 고쳐 쓰다 버그를 만들지 않기 위해서다. 필터 `14. Npk` 아래에 두고 파일 머리에 "외부(NpkViewer_v4)에서 가져온 코드, 이름 규칙 예외"라고 적는다. 고치는 것은 아래 세 가지뿐이다.
  - 인코딩을 UTF-8(BOM)으로 (지금은 BOM 없음. 툴은 `/execution-charset:utf-8`이라 BOM이 없으면 한글 문자열이 깨진다)
  - 첫 줄에 `#include "pch.h"`
  - `ImgFile.h`의 `Palette()` 안 `static const std::vector<uint32_t> empty;`를 `.cpp`로 옮긴다 (CLAUDE.md 11절: 헤더 inline 함수 안 static 금지)
- 이번에 빼는 것: GIF / WebP 내보내기, 개별 PNG 내보내기, 닷지 제거(미결 질문 2), NPK 안의 ogg 등 IMG가 아닌 파일, IMG Ver1.

## Oodle (ooz)

- 결정 (2026-12-10 사용자): Oodle 해제는 ooz 소스로 한다. 별도 DLL을 요구하지 않는다. ooz는 GPL v3이므로 **저장소에 올리지 않고** 팀원끼리 따로 공유한다.
- 위치: `Library/ooz/` (`kraken.cpp`, `bitknit.cpp`, `lzna.cpp`, `stdafx.h`, `targetver.h`). `.gitignore`에 `Library/ooz/` 등록됨. 공유용 묶음은 `Library/ooz.zip` (`*.zip`도 무시됨).
- **ooz가 없어도 빌드되어야 한다.** 레포만 받은 사람의 빌드가 깨지면 안 된다.
  - ooz 파일을 `.vcxproj`에 등록하지 않는다. 툴의 `Oodle.cpp` 하나가 `__has_include("../../Library/ooz/kraken.cpp")`로 있을 때만 끌어온다.
  - 없으면 `OodleDecompress`가 false를 돌려주고, 그 IMG는 결과 창에 `[실패] 이름: Oodle 소스 없음 (Library/ooz)`로 나온다. 나머지 IMG는 계속한다.
- 확인 필요: 뷰어는 `kraken.cpp`만 include하고 `bitknit.cpp`, `lzna.cpp`는 따로 컴파일했다 (`build/`에 obj가 따로 있음). 툴에서는 모든 `.cpp`가 pch를 쓰므로 세 파일을 `Oodle.cpp` 한 곳에서 include해야 하는데, 한 번역 단위에 넣었을 때 이름이 겹치는지는 빌드해 봐야 안다. 겹치면 include만 하는 래퍼 `.cpp`를 파일마다 하나씩 둔다 (이 경우 vcxproj 등록 3개 추가, 승인 필요).
- 확인 필요: 툴은 `SDLCheck`가 켜져 있다. ooz에서 경고가 오류로 바뀌면 include 앞뒤를 `#pragma warning(push, 0)` / `pop`으로 감싼다.
- 배포 주의: ooz를 넣어 빌드한 `DNF_Tool.exe`를 팀 밖으로 내보내면 GPL 조건(소스 공개)이 붙는다. 팀 안에서만 쓴다.

## 단계별 계획

### 0단계: 준비

- `bj/develop`에서 `bj/feature/tool-npk` 브랜치.
- `Library/ooz/` 배치, `.gitignore` 규칙 (완료).
- 테스트용 NPK 하나를 로컬에 준비 (커밋 금지). 기준 IMG는 이미 결과가 있는 `ik_body0000`.

### 1단계: 해석 코드 옮기기

| 파일 (쌍 = 1개) | 내용 | 비고 |
|---|---|---|
| `NpkFile` | NPK 헤더, 파일 목록, 이름 XOR 복호화 | 그대로 |
| `ImgFile` | 프레임 표, 링크 프레임, 팔레트, 픽셀 풀기 | static 하나만 이동 |
| `Inflate` | zlib 해제 | 그대로 |
| `Bc7Prep` | Oodle BC7Prep → 표준 BC7 | 그대로 |
| `Oodle` | ooz 래퍼 | `__has_include` 가드로 새로 작성 |

- vcxproj / filters 등록 5쌍 (승인 필요, 필터 `14. Npk`).
- 끝나는 기준: Release, Debug 빌드 통과. ooz 폴더를 잠깐 다른 이름으로 바꾼 상태에서도 빌드 통과.
- 확인 하나: `Inflate`에 고정 입력을 풀어 기대 바이트와 비교하는 `assert` 자가 검사 (Debug에서 툴 시작 시 한 번).

### 2단계: 패커 입력 분리

| 파일 | 내용 |
|---|---|
| `CNpkSource` (신규) | NPK 하나를 열어 들고 있는다. IMG 목록(이름, 버전, 프레임 수), IMG 하나를 `RGBA 프레임들 + 위치`로 풀어 주기 |
| `CSpritePacker` | `SPRITE_PACK_DESC`에 NPK 입력(파일 경로 + 고른 IMG 번호들) 추가. `Load_Input` 옆에 `Load_NpkImg`를 두어 `SOURCE_IMG`를 채운다 |

값 대응 (지금 Rabi txt에서 읽는 것 → IMG에서 바로):

| `SOURCE_FRAME` | Rabi 입력 | NPK 입력 |
|---|---|---|
| `iLeft`, `iTop` | `left=`, `top=` | `ImgFrame::x`, `y` |
| `iWidth`, `iHeight` | `size=WxH` | `ImgFrame::width`, `height` |
| 캔버스 | `원본캔버스=` | `ImgFrame::canvasW`, `canvasH` |
| 픽셀 | `sheet.png`의 영역 | `ImgFile::GetFrameTexture` 결과 |
| 빈 번호 | `(빈 프레임)` | 크기 0, 또는 `ResolveLink`가 -1 |

주의할 것:

- 색 순서: 뷰어는 BGRA, 패커 `PACK_IMAGE`는 RGBA. 옮길 때 R과 B를 바꾼다.
- Ver5: `GetFrameTexture`가 BC 블록(DXT1 / 3 / 5, BC7)과 영역을 돌려준다. 뷰어는 GPU로 풀었지만 툴은 DirectXTex `Decompress`로 CPU에서 푼다 (이미 링크됨). DDS 한 장을 한 번만 풀어 `shared_ptr<PACK_IMAGE>`로 두고, 프레임은 `iSrcX`, `iSrcY`로 영역만 가리킨다 (`SOURCE_FRAME::pSource`가 이미 이 용도다).
- 링크 프레임: 원본과 같은 `pSource`, 같은 영역을 가리킨다. 위치(`x`, `y`)는 링크 프레임 자기 것을 쓰는지 원본 것을 쓰는지 뷰어 `Export.cpp`를 보고 맞춘다 (확인 필요).
- `GetFrameTexture`가 돌려주는 포인터는 다음 호출 전까지만 유효하다. 받자마자 복사한다.
- IMG 이름: NPK 안 경로(`sprite/character/.../ik_body0000.img`)의 파일 이름에서 `.img`를 뺀 것. 기존 `Load_Input`과 같은 규칙.

끝나는 기준 ("같은 결과" 확인): 같은 IMG(`ik_body0000`)를 Rabi 폴더 입력과 NPK 입력으로 각각 패킹해, 같은 피벗, 페이지, 간격에서 `sprite.json`이 바이트 단위로 같고 시트 PNG 픽셀이 같다. 다르면 어느 프레임이 다른지 로그로 남긴다. (Rabi를 "프레임마다 여백 제거"로 뽑은 것과 비교하므로, 4단계의 여백 제거 기본값도 이것과 같아야 한다)

### 3단계: Packer 화면

`CPackTool` 한 파일. 패킹 설정 창에 입력 종류를 고르는 줄을 추가한다.

| 항목 | 동작 |
|---|---|
| 입력 종류 | `IMG 폴더 (Rabi)` / `NPK 파일`. 기존 폴더 목록은 첫 번째일 때만 보인다 |
| [NPK 열기...] | 파일 고르기 (`FOS_NOCHANGEDIR`). 창에 끌어다 놓기는 이번에 뺀다 |
| IMG 목록 | 표: 체크, 이름, 버전, 프레임 수. 머리글 체크로 전체 선택. 이름 필터 입력칸 (NPK 하나에 IMG가 수백 개다) |
| 지원 여부 | Ver1, ooz 없는 Oodle IMG는 회색으로 두고 이유를 툴팁에 |
| 출력 폴더 | 기존 그대로. 비어 있으면 `Resource/Avatar/`를 기본으로 제안 (클래스 폴더는 사용자가 고른다) |
| [패킹] | 체크한 IMG만. 결과 창은 지금과 같다 |

끝나는 기준: NPK를 열어 IMG 두세 개를 체크하고 패킹하면 출력 폴더에 원작 이름으로 파일이 생기고, Animation 탭에서 열린다.

### 4단계: Rabi식 옵션

`CSpritePacker`, `CPackTool`, `CNpkSource`. 모두 `SPRITE_PACK_DESC`의 값으로 넣고, 기본값은 지금 결과와 같게 둔다 (2단계 확인이 깨지지 않게).

| 옵션 | Rabi | 툴에서 | 기본값 |
|---|---|---|---|
| 여백 제거 | 프레임마다 여백 제거 (용량 최소) 등 | `프레임마다 다시 자르기` / `IMG에 든 그대로`. 다시 자르면 투명 테두리를 깎고 `origin`을 깎은 만큼 옮긴다 | 프레임마다 다시 자르기 |
| 세로 정렬 | 아래쪽 등 | 한 줄 안에서 키가 다른 프레임을 위 / 아래로 맞춘다. `src`의 y만 달라지고 읽는 결과는 같다 (시트를 눈으로 볼 때 발이 한 줄로 선다) | 위 (지금 동작) |
| 시트 간격 | 시트 간격(px) | 이미 있는 `iPadding` | 2 |
| 팔레트 | 팔레트 콤보 | Ver6 IMG의 팔레트 번호. IMG 목록에서 고른 줄에 대해 표시 | 0 |
| 결과물 종류 | 개별 PNG / 가로 시트 / GIF / WebP | 넣지 않는다. 툴의 결과는 항상 시트 + `sprite.json` | |
| 닷지 제거 | 체크박스 | 넣지 않는다 (미결 질문 2) | |

- 여백 다시 자르기는 폴더 입력에는 적용하지 않는다 (Rabi가 이미 잘랐다). NPK 입력에만 보인다.
- 확인 하나: "다시 자르기"를 켠 결과와 끈 결과를 Animation 탭에서 같은 프레임으로 겹쳐 봤을 때 그림 위치가 같아야 한다 (`origin + 조각`이 캔버스에서 같은 자리).

### 5단계 (선택): 프레임 목록, 원본 미리보기

- Rabi처럼 고른 IMG의 프레임 표(번호, 크기, x, y)와 한 프레임 미리보기.
- 미결 질문 1 참고. 넣는다면 프레임 표만 먼저 넣고(파일 1개), 미리보기는 `CToolSpriteRenderer`를 셸 소유로 옮기는 작업(TOOL.md 2절)과 묶는다.

### 6단계: 문서

- `PACKER_TOOL.md`: 2절 입력에 NPK 추가, 4절 코드 구조에 `14. Npk`와 `CNpkSource`, 6절 남은 작업 갱신 ("상위 폴더 한 번에 추가"는 NPK 입력으로 대체).
- `TOOL_USAGE.md`: 0절 흐름에서 Rabi를 선택 단계로, 3절에 NPK 사용법. 1절의 "Release → Debug 순서" 문장은 이제 틀리므로 같이 고친다 (출력이 `Bin/<구성>`으로 나뉨).
- `Docs/CLAUDE.md` 6절: ooz(`Library/ooz/`)를 "커밋하지 않는 것"에 추가.

## 사용자 확인 목록

| 단계 | 조작 | 기대 결과 |
|---|---|---|
| 1 | Release, Debug 빌드. `Library/ooz` 이름을 바꾸고 다시 빌드 | 둘 다 통과 |
| 2 | `ik_body0000`을 폴더 입력, NPK 입력으로 각각 패킹 | `sprite.json` 내용이 같다. 결과 창에 `[완료] ik_body0000: 프레임 150개 → 시트 1장` |
| 3 | [NPK 열기...] → 이름 필터에 `hair` → 두 개 체크 → [패킹] | 출력 폴더에 `ik_hair0000a.sprite.json`, `ik_hair0000a_0.png` 같은 원작 이름 파일 |
| 3 | 패킹한 json을 Animation 탭 [레이어 추가...]로 열기 | 프레임 수, 피벗이 보이고 재생된다 |
| 4 | 세로 정렬을 아래로 바꿔 패킹하고 시트 PNG를 연다 | 한 줄 안에서 프레임 아래쪽이 맞춰져 있다 |
| 4 | Ver6 IMG에서 팔레트 번호를 바꿔 패킹 | 색이 바뀐 시트가 나온다 |
| 4 | ooz 없이 Oodle IMG를 체크해 패킹 | 그 IMG만 `[실패] ... Oodle 소스 없음`, 나머지는 완료 |

## 1단계 결과 (계획과 달라진 것)

- ooz 세 파일(`kraken.cpp`, `bitknit.cpp`, `lzna.cpp`)은 `Oodle.cpp` 한 번역 단위에 넣어도 이름이 겹치지 않았다. 래퍼 cpp 3개는 필요 없다.
- 대신 `Oodle.cpp`만 파일별 컴파일 설정을 따로 준다 (`DNF_Tool.vcxproj`의 `Oodle.cpp` 항목). 이 파일은 `pch.h`를 include하지 않는다.
  - 미리 컴파일된 헤더 사용 안 함: ooz가 전역에 `byte`, `uint32`, `uint64` 등을 typedef 해서 엔진의 같은 이름, `std::byte`와 겹친다 (C2872).
  - 준수 모드 끔, SDL 검사 끔: `kraken.cpp` 뒤쪽 명령줄 도구 코드가 문자열 상수를 `char*`에 넣고(C2440) `fopen`을 쓴다(C4996). `Library/` 아래는 고치지 않으므로 설정 쪽을 바꿨다.
- `OodleAvailable()`을 추가했다 (ooz 없이 빌드됐는지. 3단계 IMG 목록의 회색 표시용).
- Inflate 자가 검사(assert)는 넣지 않았다. 가져온 코드를 세 가지 외에는 고치지 않으려고, 2단계 `CNpkSource`에 넣는다.
- 실행 확인은 아직 없다. 가져온 코드를 부르는 곳이 2단계부터 생긴다.

## 2단계 결과

- `CNpkSource`(신규, 필터 `10. Anim\13. Packer`), `CSpritePacker` 수정. Release, Debug 빌드 통과.
- `SPRITE_PACK_DESC`에 `wstrNpkPath`, `vecNpkEntries` 추가. NPK 경로가 있으면 폴더 대신 그쪽을 패킹한다.
- 기존 `Pack_One`을 읽기(`Load_Input` / `Load_NpkImg`)와 패킹(`Pack_Loaded`)으로 나눴다. 배치, json, 시트 굽기는 그대로.
- `PACK_IMAGE`는 `NPK_IMAGE`의 별칭이 됐다 (같은 모양의 구조체를 두 개 두지 않으려고).
- 링크 프레임: 뷰어 `Export.cpp`(`FrameRect`)를 확인하니 위치, 크기 모두 원본 프레임 것을 쓴다. 같은 규칙으로 했다.
- 캔버스: 프레임마다 적힌 값 중 가장 큰 것.
- Inflate 자가 검사: Debug에서 `CNpkSource::Open` 때 `assert`.
- **"같은 결과" 확인 (임시 명령줄 실행으로, 확인 뒤 코드는 되돌림)**. NPK는 `C:\Program Files (x86)\DNF\ImagePacks2\sprite_character_imperialknight_equipment_avatar_*.NPK`.
  - `ik_body0000`: NPK 입력과 Rabi 폴더 입력(`Rabi_Resource/.../Skin/0000`)의 `sprite.json`(이름 줄 제외)과 시트 PNG가 바이트 단위로 같다. 피벗 250,380, 페이지 2048, 간격 2.
  - `ik_hair0000a`, `ik_pants0000a`, `ik_pants0000d`: 시트 PNG가 `Resource/Avatar/Imperialknight`의 기존 결과(`ik_hair0000a`, `ik_pants0000a`, `ik_pants0000b`)와 같다.
  - 그래서 4단계의 "여백 다시 자르기"는 이 IMG들에서는 할 일이 없다 (IMG 안 조각이 이미 Rabi가 자른 결과와 같다).
- 비교하다 찾은 것 (뷰어 원본에도 있는 문제):
  - **Ver4 IMG에도 Oodle 프레임이 있다.** 압축 방식 값은 zlib(6)인데 내용이 Oodle이다 (첫 바이트 0x8C / 0xCC). `ImgFile::DecodeV24`에 처리를 넣었다 (`[툴에서 추가]` 표시). 가져온 코드에서 고친 네 번째 자리다. → 미결 질문 3의 답: **ooz가 없으면 아바타 IMG 상당수가 실패한다** (`ik_hair0000b`, `ik_hair0000d`, `ik_shoes0000b` 등).
  - **빈 프레임은 1x1짜리로 채워져 있다** (위치 500,0. 데이터 길이 0이거나 풀리지 않는 4바이트). `CNpkSource`가 "1x1 이하인데 풀기에 실패한 프레임"을 빈 프레임으로 본다.
- 기존 리소스 이름 주의: `Resource/Avatar/Imperialknight`의 `ik_hair0000b`(그림 4프레임), `ik_hair0000d`(3프레임)는 NPK의 같은 이름 IMG(13프레임, 90프레임)와 내용이 다르다. 손으로 이름을 붙이며 다른 IMG가 들어간 것으로 보인다 (어느 IMG인지는 확인 필요). `ik_pants0000b`는 NPK의 `ik_pants0000d`와 같다.

## 3단계 결과

- 고친 파일: `CPackTool`(화면), `CNpkSource`(`Get_ImgInfo` 추가), `CSpritePacker`(NPK용 `Find_FootPivot` 추가). vcxproj 변경 없음. Release, Debug 빌드 통과, 툴 구동 확인.
- 패킹 설정 창 맨 위에 입력 종류(NPK 파일 / IMG 폴더 (Rabi))를 둔다. 기본은 NPK. 고른 쪽 목록만 보인다.
- NPK 입력: [NPK 열기...], 이름 필터, [보이는 것 체크], [보이는 것 해제], IMG 표(체크, 이름, 버전, 프레임 수). 풀 수 없는 IMG는 회색이고 체크할 수 없다 (이유는 툴팁).
- 버전, 프레임 수는 그 줄이 화면에 처음 보일 때 읽는다 (NPK 하나에 IMG가 수백 개라 열 때 한꺼번에 읽지 않는다).
- [발밑 자동 찾기]는 NPK에서도 된다: 클릭한 줄, 없으면 체크한 첫 IMG.
- 출력 폴더가 비어 있으면 NPK를 열 때 `Resource/Avatar`를 제안한다 (폴더가 있을 때만).
- ooz 없이 빌드된 경우 NPK 입력 아래에 빨간 안내가 뜬다.
- 계획과 다른 점: 팔레트 선택은 4단계 몫이라 넣지 않았다 (항상 0번).

### 사용자 확인 (3단계)

1. Packer 탭 → [NPK 열기...] → `ImagePacks2/sprite_character_imperialknight_equipment_avatar_hair.NPK` → 표에 IMG 이름, Ver4, 프레임 수가 보인다.
2. 필터에 `hair0000` 입력 → 3줄만 남는다 → [보이는 것 체크] → "3개 체크"로 바뀐다.
3. [출력 폴더...]로 빈 폴더 선택 → [패킹] → 결과 창에 초록 `[완료]` 3줄, 폴더에 `ik_hair0000a.sprite.json` 등이 생긴다.
4. Animation 탭 → 스프라이트 창 [레이어 추가...]로 그 json을 열어 그림이 맞는지 본다.
5. skin NPK에서 `ik_body0000.img` 줄을 클릭 → [발밑 자동 찾기] → 피벗 값과 "ik_body0000.img 기준 x,y"가 뜬다.
6. 입력 종류를 "IMG 폴더 (Rabi)"로 바꾸면 예전 폴더 목록 화면이 그대로 동작한다.

## 4단계 결과 (사용자 요청으로 내용이 바뀜, 2026-12-10)

사용자 결정: Rabi 폴더를 다시 패킹하는 기능은 뺀다. 툴이 Rabi처럼 NPK에서 바로 뽑는다.

- 고친 파일: `CSpritePacker`, `CPackTool`. vcxproj 변경 없음. Release, Debug 빌드 통과, 툴 구동 확인.
- **폴더 입력 제거**: `SPRITE_PACK_DESC::vecInputDirs`, Rabi 출력 해석(`sheet_layout.txt`, `trim_offsets.txt`), PNG 읽기, 폴더용 `Find_FootPivot`, 화면의 입력 종류 선택을 지웠다.
- **캔버스 크기로 내보내기** (`bKeepCanvas`, 기본 끔): 프레임마다 캔버스 크기(예: 500x500) 칸을 쓰고 조각을 칸 안 원래 위치에 놓는다. sprite.json은 `src` = 칸 전체, `origin` = 0,0이라 읽는 쪽은 그대로 동작한다. 조각이 캔버스 밖으로 나가는 IMG는 실패로 알린다.
- **미리보기 창**: 목록에서 클릭한 IMG의 프레임을 캔버스 위에 그린다 (프레임 슬라이더, 좌우 버튼, 배율, 캔버스 크기와 조각 위치 글자). 패킹 전 원본만 보여 준다.
- **끌어다 놓기**: 탐색기에서 NPK 파일을 툴 창에 놓으면 열린다. `CPackTool`이 창 프로시저를 감싸 `WM_DROPFILES`만 받는다 (`DNF_Tool.cpp`는 고치지 않음).
- 하지 않은 것: 여백 다시 자르기(IMG 조각이 이미 잘려 있다, 2단계 결과), 세로 정렬(줄 배치라 결과 json에 영향 없음), 팔레트 선택(항상 0번).
- 실행으로 확인하지 못한 것: 캔버스 크기 옵션의 출력, 미리보기 그림, 끌어다 놓기 (모두 화면 조작이 필요).

### 사용자 확인 (4단계)

1. 탐색기에서 `ImagePacks2` 폴더를 열고 `..._avatar_skin.NPK`를 툴 창에 끌어다 놓는다 → IMG 표가 채워진다. (툴을 관리자 권한으로 띄우면 안 된다)
2. `ik_body0000.img` 이름을 클릭 → 오른쪽 미리보기에 캔버스 네모와 몸체 그림, "캔버스 500x500"이 보인다. 슬라이더와 좌우 버튼으로 프레임이 바뀐다.
3. 체크 후 [패킹] → 기존과 같은 결과 (2048x737 시트 1장).
4. "캔버스 크기로 내보내기"를 켜고 다른 폴더에 [패킹] → 시트가 여러 장 생기고, 각 프레임이 500x500 칸 안에 놓여 있다. Animation 탭에서 열면 끈 것과 같은 위치에 보인다.
5. NPK가 아닌 파일을 끌어다 놓으면 빨간 글씨로 안내가 뜬다.

## 4단계 추가: 내보내기 방식 (사용자 요청, 2026-12-10)

Rabi의 옵션 구성을 따른다. 고친 파일: `CSpritePacker`, `CPackTool`. Release, Debug 빌드 통과.

- **여백 제거** (`PACK_TRIM`): 프레임 하나가 차지하는 "칸"을 정한다. 칸 밖으로 나가는 그림은 잘린다.
  - 안 함: 칸 = 캔버스 전체 (예: 500x500)
  - 프레임마다 (기본): 칸 = 그 프레임의 그림 조각. 게임 리소스용
  - 모든 프레임 공통 영역: 모든 프레임의 그림을 덮는 가장 작은 네모 하나를 같이 쓴다. 칸 크기가 같고 캐릭터 위치가 맞는다
  - 크기 직접 지정: 캔버스 가운데를 중심으로 한 (가로 x 세로). 가운데 기준은 툴이 정한 것이다 (Rabi가 어디를 기준으로 했는지는 확인 필요)
- **개별 PNG로 내보내기** (`bSeparatePng`): `<출력 폴더>/<IMG이름>/frame_번호.png`. sprite.json은 PNG 하나를 시트 한 장으로 적는다 (이 json을 Animation 탭에서 여는 것은 확인 필요).
- **세로 정렬** (`PACK_VALIGN`): 시트 한 줄 안에서 위 / 가운데 / 아래. 시트 PNG의 모양만 바뀐다.
- sprite.json은 어느 방식이든 `src` = 시트 안의 칸, `origin` = 칸의 캔버스 안 위치라 읽는 쪽은 그대로다. `bKeepCanvas`는 "안 함"으로 대체되어 없앴다.
- **미리보기**: 창 전체가 도화지이고 가운데에 "지금 옵션의 칸"이 밝은 네모로 뜬다. 그림은 칸 안 제자리에 그려지고 칸 밖은 잘려 보인다. 칸 계산은 패킹과 같은 함수(`CSpritePacker::Get_CellRect`)를 쓴다.
- 임시 명령줄 실행으로 확인 (`ik_body0000`, 확인 뒤 코드는 되돌림):
  - 프레임마다: 시트 PNG가 기존 리소스와 바이트 단위로 같다 (전과 같은 결과).
  - 안 함: 500x500 칸, 시트 10장. 공통 영역: 197x147 칸, 시트 2장. 직접 지정 200x150: 시트 2장.
  - 세로 정렬 아래: 첫 프레임의 시트 안 y가 2 → 11로 바뀐다.
  - 개별 PNG + 공통 영역: 197x147 PNG 150장. 한 장을 열어 그림이 맞는 것을 봤다.

### 사용자 확인 (내보내기 방식)

1. IMG를 클릭해 미리보기를 띄우고 "여백 제거"를 바꾼다 → 밝은 네모(칸) 크기가 바뀐다: 안 함은 500x500, 프레임마다는 그림에 딱 맞게, 공통 영역은 프레임을 넘겨도 크기가 그대로.
2. "크기 직접 지정"에서 가로, 세로를 작게 넣는다 → 그림이 칸 밖에서 잘려 보인다.
3. 공통 영역으로 두고 좌우 버튼으로 프레임을 넘긴다 → 칸은 가만히 있고 캐릭터만 움직인다.
4. "개별 PNG로 내보내기"를 켜고 [패킹] → `<출력 폴더>/<IMG이름>/frame_000.png` 등이 생긴다.
5. 세로 정렬을 아래로 하고 [패킹] → 시트 PNG에서 한 줄의 프레임들이 아래쪽에 맞춰져 있다.

## 미결 질문

1. (해결, 4단계) 패킹하기 전 원본만 보여 주는 미리보기를 둔다. 결과 확인은 그대로 Animation 탭. 당시 질문: Packer에 원본 미리보기를 둘 것인가. 지금 규칙은 "결과 확인은 Animation 탭, 미리보기를 두 곳에 두지 않는다"(PACKER_TOOL.md 4절)다. 다만 NPK 안 수백 개 IMG 중 무엇을 고를지는 이름만으로 판단해야 한다. 이름이 원작 규칙(`ik_hair0000a`)이라 대부분 충분할 것으로 보고 5단계를 선택으로 뒀다.
2. Rabi의 "닷지 제거"가 정확히 무엇을 하는지 확인하지 못했다 (가산 합성용 이미지를 알파로 바꾸는 처리로 추정). 이펙트 IMG를 다룰 때 다시 본다.
3. (해결, 2단계 결과) 본 아바타 IMG는 Ver4였지만 프레임 압축에 Oodle이 섞여 있어 ooz가 사실상 필수다. Ver5 IMG는 아직 실제 파일로 풀어 보지 못했다. → (2026-12-15 `tool-hazard` 1단계) Ver5, Oodle, BC7 IMG 21개를 NPK 입력으로 내보내 실패 0, 픽셀 깨짐 없음. ooz를 나중에 넣었으면 `Oodle.cpp`를 다시 빌드해야 한다 (`__has_include`).
4. 출력 폴더를 `Resource/Avatar/<클래스>/`로 자동으로 잡을 것인가. 이름 접두사(`ik_`)와 클래스 폴더(`Imperialknight`)를 잇는 표가 필요해서 지금은 사용자가 고르게 뒀다.

## 결정 기록

- 2026-12-10: 리소스 폴더는 `Resource/Avatar/<클래스>/`에서 끝내고 파일을 펼쳐 둔다. 파일 이름은 원작 IMG 이름 그대로 (`ik_pants0000a`). 레이어(`a`, `b`)를 시트 번호(`_0`, `_1`)로 합치지 않는다 (시트 번호는 "넘친 장"이라는 뜻으로 이미 쓰인다).
- 2026-12-10: Oodle은 ooz 소스, 저장소 제외, 팀 내 별도 공유. DLL 불필요.
