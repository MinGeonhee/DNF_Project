# SharedLib 규칙

엔진 없이 돌아가야 하는 게임 규칙을 담는 정적 라이브러리 `SharedLib`(namespace `Shared`)의 공통 규칙.
Server·Client·Tool이 같은 함수를 쓴다. 서버가 실행·판단하고, 툴·클라는 같은 결과를 보여 준다.

- 이 문서는 확정된 규칙만 둔다. 함수별 세부 약속은 헤더 주석이 원본이다 (`SharedLib/Public/*.h`).
- 보스·방 실행부(Room, Pattern, Timeline, StateMachine)의 세부는 헤더 주석이 원본이다. 데이터 파일 규칙은 6절.

## 1. 경계

- **엔진 헤더를 include하지 않는다.** 엔진을 include하는 순간 서버에서 못 쓰고 경계가 무너진다. 표준 라이브러리만 쓴다.
- 매크로는 엔진과 같은 이름으로 `SharedLib_Macro.h`에 두고 `#ifndef`로 감싼다 (코드 모양은 엔진 코드와 같다).
- 작성 권한: SharedLib는 사용자가 작성한다. Claude Code는 리뷰만 한다 (CLAUDE.md 3절).
- JSON: `Library/nlohmann/json.hpp`. include 경로는 SharedLib 프로젝트에만 걸려 있다. **`.cpp`에서만 include한다** (헤더에 넣으면 쓰는 쪽 모두에 퍼진다). nlohmann 예외는 `.cpp` 안에서 잡아 오류 문자열로 바꾼다.
- 엔진에도 `RAY_HIT` 같은 같은 이름 타입이 있다. 엔진을 쓰는 코드(툴·클라)에서는 `USING(Shared)`를 하지 않고 `Shared::`를 붙인다.

## 2. 좌표

- 기존 규칙과 같다 (FORMAT.md, ANIM_TOOL.md 5절): `x` 좌우, `y` 깊이(화면 아래가 +), `z` 높이.
- 단위는 월드 픽셀. 환산하지 않는다 (입력한 값이 그대로 월드 크기).
- 지금 맵 충돌은 바닥 평면(x, y)만 다룬다. 높이 z는 없다.
- 수학 타입은 `SharedMath.h`의 `VEC2`, `AABB2`. DirectXMath/SimpleMath는 쓰지 않는다 (DXGI·Windows 타입을 끌고 오고, 2D 몇 개 계산에 SIMD 이득이 없다).

## 3. 맵: 타일 격자 (`CTileGrid`)

- 이동 가능 영역은 **정사각형 타일 격자**. 칸 하나 = 1바이트 플래그 (`TILE_WALKABLE`).
  - 이유: 영역 검사가 배열 조회 한 번, 툴에서 칠하기 쉽고, 길찾기에 그대로 쓰인다.
- 칸 한 변 = 플레이어 발밑 박스의 d (임시 25).
- 0번 칸 = 왼쪽 안쪽 모서리(화면 왼쪽 위). `+x` 오른쪽, `+y` 앞쪽(화면 아래)으로 증가. 일렬 인덱스 = `y * 가로 + x` (맵 파일 첫 줄 = 화면 맨 위 줄).
- **격자 밖은 막힘.** 방 테두리에 벽 칸을 따로 칠하지 않아도 된다.
- 칸 경계: 왼쪽·위 경계는 그 칸, 오른쪽·아래 경계는 다음 칸에 속한다.
- 맵 파일 형식은 5절.

### 틈 폭 규칙 (기획)

- 발밑 박스와 크기가 같은 틈(d = 25, 틈 25)은 **만들지 않는다**. 지나가야 하는 틈은 발밑 d의 **1.5~2배 이상**으로 만든다. 테스트도 이 기준으로 한다.
- 이유: 크기가 딱 맞는 통로는 정렬·부동소수 오차에 결과가 갈린다 (아래 경계 판정 때문에 정렬이 정확할 때만 지나간다).

## 4. 맵 충돌 (`Collision.h`)

- 방식: **스윕(슬랩 테스트 + 민코프스키 합) + 슬라이딩 벡터.** 결과로 부딪힌 법선·접촉 위치를 돌려준다.
  - 이유: 빠른 이동이 벽을 건너뛰지 않고, 벽 앞에 틈이 남지 않으며, 보스 기믹(벽 충돌)에 법선이 필요하다.
- 함수 단계: `Compute_SlabInterval` → `Raycast_Box` → `Sweep_Box` → `Sweep_Grid` → `Move_WithSlide`.

| 규칙 | 값·동작 |
|---|---|
| 평행 판정 | 이동량 < `PARALLEL_EPSILON`(1e-6)이면 그 축은 나누지 않는다. **경계 위는 "밖"** (벽면에 닿은 채 나란히 움직이는 것은 충돌이 아니다. "안"으로 보면 여러 칸으로 이어진 벽을 따라갈 때 칸 경계에 걸린다) |
| 박스 안에서 출발 | 충돌 없음(nullopt). 끼었을 때 걸어서 빠져나올 수 있게. 밀어내기가 필요하면 별도 함수로 둔다 |
| 면 위에서 출발 | 박스 쪽으로 들어가면 t = 0에 닿음, 반대쪽으로 떠나면 충돌 없음 |
| 모서리 동률 | x, y 진입 t가 같으면 x축 면 (슬라이드는 y 방향으로 이어진다) |
| 격자 스윕 범위 | `Get_CellRange(Get_SweepBounds(...))`: 이동 전·후 박스를 모두 덮는 칸. 격자 안으로 자르지 않는다 (격자 밖 = 벽). 툴 표시도 같은 함수를 쓴다 |
| 격자 스윕 동률 | t가 같은 칸이 여럿이면 먼저 찾은 칸 유지 |
| 벽 앞 여유 | 닿은 지점에서 **법선 방향**으로 `SKIN_WIDTH`(0.01)만큼 띄운다 (이동 방향으로 덜 가는 방식은 비스듬히 닿을 때 간격이 줄어든다) |
| 슬라이드 | 남은 이동 = (1 − t) × 남은 이동, 이어서 법선 성분을 뺀다. 최대 `MAX_SLIDE_ITERATIONS`(3)회. 남은 이동 길이 제곱 < `MIN_MOVE_LENGTH_SQ`면 멈춘다. 다 쓰고 남은 이동은 버린다 (다음 틱에 다시 시도) |
| 결과 | `MOVE_RESULT`: 최종 박스, 부딪힌 횟수, 회차별 법선·닿은 순간의 중심. `vContacts`는 틱 **도중** 닿은 순간의 중심이라 최종 위치보다 뒤일 수 있다 |

- 확인 도구: DNF_Tool Simulation 탭 (`Docs/Tool/Simulation/SIMULATION_TOOL.md`).

## 5. 맵 파일 (`MapData.h`)

맵 하나(타일 격자 + 스폰)를 JSON으로 읽고 쓴다. 서버·클라·툴이 같은 함수로 읽고, 맵 편집기도 같은 함수로 저장한다.

- 함수는 세 층으로 나눈다. 해석·직렬화는 파일 없이 문자열만으로 테스트할 수 있다.

| 층 | 함수 | 약속 |
|---|---|---|
| 파일 ↔ 문자열 | `Read_TextFile`, `Write_TextFile` | 바이너리 모드로 바이트 그대로 (줄바꿈 변환 없음). 읽을 때 BOM을 지우지 않는다. 쓸 때 BOM 없음, 기존 파일 덮어씀, **폴더는 만들지 않는다** |
| 문자열 ↔ 맵 | `Parse_Map`, `Serialize_Map` | 아래 검증·출력 규칙 |
| 둘을 합침 | `Load_Map` | 해석 오류에 파일 경로를 붙인다 (`Load_Map: <경로>: Parse_Map: ...`) |

- 실패는 `std::optional`/`bool` + `pOutError`(nullptr이면 쓰지 않음). **예외는 함수 밖으로 나가지 않는다.**
- `Serialize_Map`은 오류 출력이 없다. 파일로 쓸 수 없는 맵이면 **빈 문자열**을 돌려준다 (정상 출력은 비어 있을 수 없다).
- 오류 문자열은 **영어 + UTF-8**. 경로도 UTF-8로 붙인다 (`path::u8string()`).
  - 이유: SharedLib는 `/utf-8` 옵션이 없어 한글 문자열 리터럴이 CP949로 바뀌고, UTF-8인 JSON 오류·경로와 섞인다. `path::string()`은 CP949 변환 중 예외를 던질 수 있다.

### 형식 (version 1)

```json
{
  "version": 1,
  "tileSize": 25.0,
  "origin": {
    "x": 0.0,
    "y": 0.0
  },
  "tiles": [
    "111111111111",
    "111100111111"
  ],
  "spawns": [
    {
      "id": "boss_temp",
      "x": 225.0,
      "y": 37.5
    }
  ]
}
```

- 좌표는 2절과 같다. `origin` = 0번 칸의 왼쪽 위 꼭짓점 (월드 픽셀).
- `tiles`: 한 줄 = 격자의 한 행, **첫 줄이 y = 0(화면 맨 위)**. 줄 길이 = 가로 칸 수, 줄 개수 = 세로 칸 수.
- 타일 한 글자 = **16진수 한 자리 = 칸 플래그 4비트**. `'1'` = `TILE_WALKABLE`, `'0'` = 막힘.
  - 이유: 칸 1바이트 플래그와 맞고, 플래그 비트가 늘어도(4비트까지) 형식이 그대로다.
- `spawns`: 없어도 된다. `id`는 스폰 대상 ID. **테이블에 있는 ID인지는 맵 해석기가 확인하지 않는다** (맵 하나 읽는 데 테이블이 필요해지지 않게).

### 읽기 검증 (`Parse_Map`)

잘못된 맵이 서버까지 가지 않게 첫 오류에서 거절하고, 오류에 **어디인지**(필드 이름, `tiles[행][열]`, 스폰 번호·위치·칸)를 넣는다.

- 검사 순서: JSON 문법 → `version` → `tileSize` → `origin` → `tiles` → 격자 생성 → `spawns`
  - `version`이 가장 먼저: 다른 버전은 구조가 다를 수 있다. `spawns`가 마지막: 격자가 있어야 위치를 검사할 수 있다.
- 오류로 거절하는 것
  - 필수 필드(`version`, `tileSize`, `origin.x`, `origin.y`, `tiles`)가 없거나 타입이 다름. 최상위·`origin`·스폰이 객체가 아님, `tiles`·`spawns`가 배열이 아님, `tiles`의 줄이 문자열이 아님
  - `version`이 정수가 아니거나(`1.0`도 오류) `MAP_FORMAT_VERSION`이 아님
  - `tiles`가 비어 있음, 줄 길이가 서로 다름, 16진수가 아닌 글자
  - 숫자가 float 범위 밖 (`1e300` 등. double → float 변환이 정의되지 않은 동작이 된다)
  - 격자 생성 실패 (`tileSize` 0 이하, 빈 줄 등) → `CTileGrid::Create`의 오류를 그대로 붙인다
  - 스폰: `id`가 없거나 비어 있음, `x`/`y`가 없거나 숫자가 아님, 위치가 **격자 밖** 또는 **막힌 칸** (둘을 나눠 보고)
- 허용하는 것
  - **모르는 필드는 무시한다.** 필드를 추가해도 옛 코드가 깨지지 않게 (하위 호환)
  - 파일 앞의 UTF-8 BOM, 16진수 대소문자

### 쓰기 규칙 (`Serialize_Map`)

**같은 맵은 항상 같은 글자로 저장한다** (두 번 저장해도 git diff가 없어야 한다).

- 키 순서 고정 `version`, `tileSize`, `origin`, `tiles`, `spawns`. 들여쓰기 2칸, 객체는 여러 줄로 펼친다 (위 예시 모양). 줄바꿈 LF, 끝에 줄바꿈 하나.
- 타일은 대문자 16진수. `spawns`는 비어도 `[]`로 쓴다.
- `version`은 항상 `MAP_FORMAT_VERSION` (`MAP_DATA::iVersion`이 아님. 그 버전의 형식으로만 쓴다).
- float는 가장 짧은 10진 표현으로 쓴다 (`0.1f` → `0.1`. 다시 읽으면 같은 float).
- 빈 문자열(쓸 수 없음): 칸 플래그 > 0x0F, `tileSize`·`origin`·스폰 위치가 inf/NaN (JSON에 없는 값), 스폰 ID가 올바른 UTF-8이 아님.

## 6. 보스 데이터 파일 (`RoomFile.h` 외)

- 보스 수치·패턴·장판·이펙트·클라 보스 동작은 **코드에 적지 않는다.** `Data/{Room,Boss,Hazard,Pattern,Effect}/<보스>.*.json` 에 두고, 서버·클라·툴이 `Load_RoomBundle` 한 함수로 읽는다. 형식은 FORMAT.md 6~10절.
- 파일별 읽기·쓰기는 한 곳 : `HazardFile`, `PatternDoc`, `EffectData`, `BossFile`, `RoomFile`, `ClipTiming`(clip·action 시간표, 엔진 `CClipFile`·`CActionFile` 과 같은 규칙을 엔진 없이). JSON 도구는 `Private/JsonCommon.h` (헤더 밖으로 json 이 퍼지지 않게).
- 오류 문자열 : 영어, `"<함수> Failed, <이유>. <키>: <값>"`. 서버·클라는 이 문자열을 그대로 디버그 출력에 쓴다.
- `Validate_RoomBundle` : 항목 → 패턴, 장판·줍기 → 이펙트, 기믹 → 줍기, 보기 → 클립·장판·프레임. 툴은 저장 전에 같은 함수를 부르고 실패하면 저장하지 않는다.
- 패턴 시간은 참조(`clip:` `warn:` `active:`)로 적어 클립·프리셋을 고쳐도 서버 시간표와 클라 동작이 같이 움직인다. 패턴 길이는 `Build_Pattern` 이 계산한다.
- `PiuData.h` 에는 틱 길이(`PIU_TICK_MS`)와 방 파일 경로(`PIU_ROOM_PATH`)만 남는다.

## 7. 기믹 부품 (`BossGimmicks.h`, `IBossGimmick`)

- 보스마다 상속하지 않고, 데이터에 있는 부품만 `CBoss::Create` 가 만든다 : `CPainGimmick`(painGimmick), `CAmbientSpawner`(ambient), `CTetherTrialGimmick`(tetherTrial).
- `CBoss::Step` 순서 : 상태 Step → 이번 Step 의 `PATTERN_ENDED`·`PATTERN_STARTED` 알림 → 시간표 신호(`SIGNAL_ACTION` → `On_PatternSignal`) → 기믹 Step → 기믹의 그로기 요청 처리.
- 기믹은 물체를 방에 요청만 하고(장판·줍기, `PICKUP_CANCEL_REQUEST` 로 표시 범위 치우기), 결과는 `BOSS_STEP_INPUT::pNotices` 로 받는다. 표시(`iTag`)로 자기 물체를 고른다 : 고통 = 1, 줄기 끊기 = 0x100~0x1FF.
- 그로기 : 기믹이 `BOSS_RUNTIME::iGroggyRequestTicks` 를 채우면 `CBoss` 가 전투 중일 때만 `Request_Change(Groggy)`. `CGroggyState` 는 그 길이 뒤 전투로 (패턴은 상태가 바뀌며 끊기고 그 패턴 장판은 취소, `PATTERN_ENDED` 는 없음).
- 줄기 끊기 판정은 "화면 평면"(방 x, 방 y − 높이)에서 한다 (`Is_TetherTouchingMark`). 줄기가 공중에 그려지므로 바닥 판정(정규화 공간)이 아니다. 서버 판정과 클라 안내 표시가 같은 함수를 쓴다.
