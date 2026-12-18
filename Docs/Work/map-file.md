# 작업: map-file

- 브랜치: `bj/feature/map-file` (`bj/feature/shared`에서). 작업 폴더: `../DNF_Project_mapfile` (git worktree)
- 목표: SharedLib에 맵 파일(JSON) 읽기, 해석, 직렬화, 쓰기를 추가한다. 서버, 클라이언트, 툴이 같은 코드로 같은 맵 파일을 읽고, 이후 맵 편집기(`12. Map`)가 같은 코드로 저장한다.
- 관련 문서: `Docs/Shared/SHARED.md` 5절(이 작업의 확정 규칙), `Docs/FORMAT.md`(좌표 규약), `SharedLib/Public/CTileGrid.h`, `SharedLib/Public/SharedMath.h`, `Docs/Work/done/tool-simulation.md`
- 선행 조건 (사용자): `CTileGrid::Get_Flags(CELL_COORD) const` 추가 (아래 "사용자가 추가하는 것")

## 권한 (이 작업에 한한 예외)

CLAUDE.md 3절에서 SharedLib는 리뷰만 한다. 이 작업에 한해 아래만 작성할 수 있다.

- 새 파일 `SharedLib/Public/MapData.h`, `SharedLib/Private/MapData.cpp`
- 위 두 파일의 `SharedLib.vcxproj`/`.filters` 등록 (승인 필요, CLAUDE.md 5절)

그 외 SharedLib 파일(`CTileGrid`, `Collision`, `SharedMath`, `SharedLib_Macro`, pch)은 수정하지 않는다. 필요해 보이면 멈추고 보고한다.

## 진행 상태

| 단계 | 내용 | 상태 |
|---|---|---|
| 1 | `MapData.h` 인터페이스 작성 (아래 그대로) + 빈 구현으로 빌드 | 완료 — 등록(필터 `01. Utill\MapData`), MSBuild Release, Debug x64 경고, 오류 없음. 사용자 VS 빌드 확인 필요 |
| 2 | `Read_TextFile`, `Write_TextFile` | 완료 — MSBuild Release, Debug 통과, 임시 콘솔(프로젝트 밖)로 한글 경로, 바이트 왕복, 덮어쓰기, 빈 파일, 없는 파일/폴더 확인. 사용자 VS 빌드 확인 필요 |
| 3 | `Parse_Map` + 검증 규칙 | 완료 — MSBuild Release, Debug 통과, 임시 콘솔(프로젝트 밖) 35항목 통과 (확인 목록 1, 3~7 포함). 사용자 VS 빌드 확인 필요 |
| 4 | `Serialize_Map`, `Load_Map` | 완료 — MSBuild Release, Debug 통과, 임시 콘솔(프로젝트 밖) 22항목 통과 (확인 목록 2, 8 포함). 사용자 VS 빌드 확인 필요 |
| 5 | (선택, 승인 필요) 왕복 확인용 콘솔 프로젝트 `SharedLib_Test` | 하지 않음 (사용자 결정, 2026-12-10). 확인은 프로젝트 밖 임시 콘솔로 대신함 |

단계마다 멈추고 보고한다 (CLAUDE.md 5절).

## 인터페이스 (MapData.h)

```cpp
#pragma once
// [SharedLib] 엔진을 모른다. 표준 라이브러리만 쓴다. json.hpp는 이 헤더에서 include하지 않는다 (MapData.cpp에서만)
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "SharedMath.h"
#include "CTileGrid.h"

NS_BEGIN(Shared)
struct SPAWN_POINT
{
	std::string		strId;		// 스폰 대상 ID. 테이블 확인은 이 파일이 하지 않는다 (위쪽 단계)
	VEC2			vPos;		// 월드 픽셀, 바닥 평면 (x, y)
};

struct MAP_DATA
{
	int32_t						iVersion{ 0 };
	CTileGrid					Grid;		// 기본 생성 불가 → MAP_DATA도 격자를 만든 뒤 한 번에 조립한다
	std::vector<SPAWN_POINT>	vecSpawns;
};

inline constexpr int32_t	MAP_FORMAT_VERSION = 1;

// 파일 ↔ 문자열
std::optional<std::string>	Read_TextFile(const std::filesystem::path& Path, std::string* pOutError = nullptr);
bool						Write_TextFile(const std::filesystem::path& Path, std::string_view strText, std::string* pOutError = nullptr);

// 문자열 ↔ 맵 데이터 (파일 없이 테스트 가능)
std::optional<MAP_DATA>		Parse_Map(std::string_view strJson, std::string* pOutError = nullptr);
std::string					Serialize_Map(const MAP_DATA& tMap);

// Read_TextFile + Parse_Map
std::optional<MAP_DATA>		Load_Map(const std::filesystem::path& Path, std::string* pOutError = nullptr);
NS_END
```

## 파일 형식 (version 1)

```json
{
  "version": 1,
  "tileSize": 25.0,
  "origin": { "x": 0.0, "y": 0.0 },
  "tiles": [
    "111111111111",
    "111100111111"
  ],
  "spawns": [
    { "id": "boss_temp", "x": 225.0, "y": 37.5 }
  ]
}
```

- 좌표: FORMAT.md와 같다. x 좌우, y 깊이(화면 아래가 +), 단위 월드 픽셀. `origin` = 0번 칸의 왼쪽 위 꼭짓점.
- `tiles`: 한 줄 = 격자의 한 행. **첫 줄이 y = 0(화면 맨 위)**. 줄 길이 = 가로 칸 수, 줄 개수 = 세로 칸 수.
- 타일 한 글자 = **16진수 한 자리 = 칸 플래그 4비트**. `'1'` = `TILE_WALKABLE`, `'0'` = 막힘. 읽을 때 대소문자 모두 허용, 쓸 때 대문자. 비트 4~7은 쓰지 않는다 (플래그 값이 0x0F를 넘으면 직렬화하지 않고 보고).
- `spawns`: 없어도 된다(빈 목록).

## 검증 규칙 (Parse_Map)

오류로 거절하고 `pOutError`에 **어디가 잘못됐는지**(필드 이름, 행, 열, 스폰 번호)를 넣는다.

- 필수 필드(`version`, `tileSize`, `origin.x`, `origin.y`, `tiles`)가 없거나 타입이 다름
- `version`이 `MAP_FORMAT_VERSION`이 아님
- `tiles`가 비어 있음, 줄 길이가 서로 다름, 16진수가 아닌 문자
- `tileSize` 등 격자 생성 실패 → `CTileGrid::Create`의 오류 문자열을 그대로 이어 붙인다
- 스폰: `id`가 비어 있음, `x`/`y`가 없거나 숫자가 아님, **위치가 격자 밖이거나 막힌 칸 위** (`Is_BlockedAt`)

구현하면서 추가한 오류 (3단계, 위 규칙의 빈틈을 메운 것):
- 최상위가 객체가 아님(`root`), `origin`이 객체가 아님, `tiles`의 줄이 문자열이 아님
- `spawns`가 있는데 배열이 아님, 스폰 하나가 객체가 아님
- 숫자가 float 범위 밖 (`1e300` 등). double → float 변환이 정의되지 않은 동작이 되기 때문
- 스폰 위치 오류는 "격자 밖"과 "막힌 칸"을 나눠 칸 좌표와 함께 보고 (`Is_BlockedAt`만으로는 구분 안 됨)
- `version`은 정수만 (`1.0`은 오류)

검사 순서: JSON 문법 → `version`(가장 먼저: 다른 버전은 구조가 다를 수 있음) → `tileSize` → `origin` → `tiles` → 격자 생성 → `spawns`(격자가 있어야 위치 검사 가능). 첫 오류에서 멈춘다.

허용(무시)하는 것:
- **모르는 필드.** 나중에 필드를 추가해도 옛 코드가 깨지지 않게 하기 위함
- 파일 앞의 UTF-8 BOM (`Parse_Map`이 직접 지운다. nlohmann도 건너뛰지만 형식 규칙이라 라이브러리 동작에 기대지 않음)

## 구현 규칙

- **예외가 함수 밖으로 나가지 않는다.** nlohmann의 파싱, 타입 예외는 MapData.cpp 안에서 잡아 `pOutError`로 바꾼다 (프로젝트 규칙: API 밖으로 예외를 던지지 않음).
- `pOutError`가 nullptr이면 쓰지 않는다. 실패 경로는 한 곳(람다 등)으로 모은다.
- `json.hpp`는 `MapData.cpp`에서만 `#include "json.hpp"` (include 경로 `../../Library/nlohmann/`는 이미 설정됨).
- 쓰기(`Serialize_Map`)는 **항상 같은 출력**을 낸다: 키 순서 고정(`version`, `tileSize`, `origin`, `tiles`, `spawns`), 들여쓰기 2칸. 같은 맵을 두 번 저장해도 git diff가 생기지 않아야 한다.
- 파일 쓰기는 UTF-8(BOM 없음), 바이너리 모드. 실패하면 경로를 포함한 오류 문자열.
- `MAP_DATA`는 기본 생성이 안 된다. 파싱한 값을 지역 변수에 모은 뒤 `CTileGrid::Create`가 성공했을 때 마지막에 조립한다.

## 사용자가 추가하는 것 (선행)

- `CTileGrid::Get_Flags(CELL_COORD) const → uint8_t`: 칸의 플래그 원본. 격자 밖이면 0(막힘과 같은 뜻). `Serialize_Map`이 쓴다.

## 이번에 빼는 것

맵 편집기(`12. Map`), 툴이 맵 파일을 읽는 것(tool-simulation 쪽에서 머지 후), 스폰 ID의 CSV 테이블 확인, 배경 레이어, 방 연결(미궁).

## 사용자 확인 목록

| # | 시나리오 | 기대 결과 | 결과 |
|---|---|---|---|
| 1 | 위 예시 JSON을 `Parse_Map` | 가로 12, 세로 2, (4,1), (5,1) 막힘, 스폰 1개 | Claude 임시 콘솔 OK, 사용자 확인 필요 |
| 2 | `Serialize_Map` → `Parse_Map` → `Serialize_Map` | 두 문자열이 같다 (왕복) | Claude 임시 콘솔 OK, 사용자 확인 필요 |
| 3 | 줄 길이가 다른 파일 | nullopt, 오류에 몇 번째 줄인지 | Claude 임시 콘솔 OK, 사용자 확인 필요 |
| 4 | `'G'` 같은 문자 | nullopt, 오류에 행, 열 | Claude 임시 콘솔 OK (한글 글자는 byte 0xEA로 보고), 사용자 확인 필요 |
| 5 | 스폰이 막힌 칸 위 / 격자 밖 | nullopt, 오류에 스폰 번호와 위치 | Claude 임시 콘솔 OK, 사용자 확인 필요 |
| 6 | 모르는 필드 `"bgm": "x"` 추가 | 정상 해석 | Claude 임시 콘솔 OK, 사용자 확인 필요 |
| 7 | 깨진 JSON (쉼표 누락) | 크래시, 예외 없이 nullopt + 오류 | Claude 임시 콘솔 OK (줄, 열 포함), 사용자 확인 필요 |
| 8 | 한글이 들어간 경로에서 `Load_Map` | 정상 | Claude 임시 콘솔 OK, 사용자 확인 필요 |

## 결정 기록

| 날짜 | 결정 | 이유 | 옮긴 위치 |
|---|---|---|---|
| 2026-12-10 | json.hpp(3.12.0)를 `Library/nlohmann/`에 두고 SharedLib include 경로는 그 폴더만 | 엔진 폴더를 include 경로에 넣으면 엔진 헤더 전체가 열려 경계가 무너진다 | `SHARED.md` 1절 (JSON) |
| 2026-12-10 | 맵 읽기는 파일 입출력 / 해석 / 직렬화로 나누고, 쓰기도 SharedLib에 둔다 | 해석을 파일 없이 테스트, 읽기, 쓰기 형식이 어긋나지 않음 | 이 문서 |
| 2026-12-10 | 타일 문자 = 16진수 한 자리 = 플래그 4비트 | 칸 1바이트 플래그 결정과 맞음. 비트가 늘어도 형식 유지 | `SHARED.md` 5절 형식 |
| 2026-12-10 | 검증: 버전, 줄 길이, 문자, 스폰 위치는 오류, 모르는 필드는 무시 | 잘못된 맵이 서버까지 가지 않게. 필드 추가는 하위 호환 | `SHARED.md` 5절 읽기 검증 |
| 2026-12-10 | 스폰 ID의 테이블 확인은 맵 해석기가 하지 않는다 | 맵 하나 읽는 데 테이블이 필요해지지 않게 | `SHARED.md` 5절 형식 |
| 2026-12-10 | `pOutError` 오류 문자열은 영어로 쓴다 (주석은 한국어) | SharedLib에 `/utf-8`이 없어 한글 리터럴이 CP949로 바뀌고, UTF-8인 JSON 오류, 경로와 섞인다. 기존 `CTileGrid::Create`도 영어 | `SHARED.md` 5절 |
| 2026-12-10 | `Read_TextFile`은 BOM을 지우지 않고 바이트 그대로 돌려준다. BOM 허용은 `Parse_Map`이 맡는다 | 문자열만으로 `Parse_Map`을 테스트할 때도 같은 규칙이 적용된다 | `SHARED.md` 5절 표 |
| 2026-12-10 | `Write_TextFile`은 폴더를 만들지 않는다 (없으면 실패 보고) | 경로 오타로 엉뚱한 폴더가 생기지 않게. 필요하면 호출하는 쪽(편집기)이 만든다 | `SHARED.md` 5절 표 |
| 2026-12-10 | 오류 문자열의 경로는 `path::u8string()`으로 UTF-8 변환 | `path::string()`은 CP949 변환 중 예외를 던질 수 있다 | `SHARED.md` 5절 |
| 2026-12-10 | `Serialize_Map`은 쓸 수 없는 맵이면 빈 문자열 (플래그 > 0x0F, tileSize, origin, 스폰 위치가 inf/NaN, 스폰 ID가 깨진 UTF-8) | 시그니처에 오류 출력이 없다. 정상 출력은 비어 있을 수 없어 구분된다. 오류 이유가 필요해지면 `std::string* pOutError` 추가를 검토 | `SHARED.md` 5절, `MapData.h` 주석 |
| 2026-12-10 | `Serialize_Map`의 version은 `tMap.iVersion`이 아니라 `MAP_FORMAT_VERSION` | 직렬화기는 그 버전의 형식으로만 쓴다 | `SHARED.md` 5절 쓰기 규칙 |
| 2026-12-10 | float는 가장 짧은 10진 표현으로 쓴다 (`0.1f` → `0.1`) | 그냥 double로 넓히면 `0.10000000149011612`. 짧은 표현도 float로 다시 읽으면 같은 값이라 왕복 보장 | `SHARED.md` 5절 쓰기 규칙 |
| 2026-12-10 | 출력: `origin`, 스폰도 여러 줄로 펼친다(nlohmann `dump(2)` 그대로), `spawns`는 비어도 `[]`로 쓴다, 줄바꿈 LF, 끝에 줄바꿈 하나 | 출력 모양 고정. 위 "파일 형식" 예시는 한 줄 객체지만 읽기는 둘 다 된다 | `SHARED.md` 5절 쓰기 규칙 |
| 2026-12-10 | `Load_Map` 해석 오류는 `"Load_Map: <경로>: Parse_Map: ..."`, 읽기 오류는 `Read_TextFile` 문자열 그대로 | 어느 파일이 잘못됐는지 알 수 있게. 읽기 오류에는 이미 경로가 있다 | `SHARED.md` 5절 표 |
| 2026-12-10 | 구현은 Claude Code (MapData 두 파일 한정 예외), 구조, 검증 규칙은 사용자 | 기계적 구현은 위임, 설계는 직접 | 이 문서 "권한" |

## 메모

- 형식, 검증, 쓰기 규칙은 `Docs/Shared/SHARED.md` 5절로 옮겼다 (2026-12-12). 원래 FORMAT.md로 옮길 계획이었으나, 그사이 생긴 SHARED.md에 맵, 충돌 규칙이 모여 있어 그쪽으로 바꿨다.
- 테스트 프로젝트(`SharedLib_Test`)는 만들지 않는다 (사용자 결정). 확인 목록 1~8은 Claude가 프로젝트 밖 임시 콘솔(scratchpad, 커밋 안 함)로 확인했다. 나중에 테스트 프로젝트를 만들게 되면 확인 목록을 그대로 옮긴다.
