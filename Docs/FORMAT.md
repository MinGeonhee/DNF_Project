# 애니메이션 데이터 형식 (v2)

엔진, 툴, 서버가 읽는 형식은 이 문서의 세 가지뿐이다. Rabi 같은 외부 툴의 출력은 패커만 읽는다.

```
[Rabi 출력] sheet.png + sheet_layout.txt  또는  frame_*.png + trim_offsets.txt
      │  (패커만 읽음)
      ▼
[AnimPacker] ──► <이름>_0.png, <이름>_1.png ...  +  <이름>.sprite.json
                         ▲ anim.json 을 넘기면 동작별로 한 줄씩 배치
      ▼
[엔진/툴] sprite.json + anim.json + character.json 만 읽음
```

## 1. `<이름>.sprite.json` — IMG 하나 (패커가 생성)

```json
{
  "version": 1,
  "name": "ac_body0000",
  "canvas": [500, 500],
  "pivot":  [250, 323],
  "sheets": ["ac_body0000_0.png"],
  "sheetSizes": [[2048, 512]],
  "frames": [
    { "sheet": 0, "src": [2, 2, 33, 97], "origin": [231, 226] },
    null
  ]
}
```

| 키 | 뜻 |
|---|---|
| `canvas` | 원작 캔버스 크기. 모든 파츠가 같은 캔버스를 쓴다 |
| `pivot` | 캔버스 안에서 캐릭터 발밑 위치. 그릴 때 이 점이 캐릭터 위치에 온다 |
| `sheets` | 시트 PNG 파일 이름. 번호순 (`<이름>_0.png`, `<이름>_1.png` ...) |
| `sheetSizes` | 각 시트의 픽셀 크기 `[w, h]`. `src`를 UV로 바꿀 때 쓴다 (PNG를 열지 않아도 됨). 없는 옛 파일은 다시 패킹한다 |
| `frames[i]` | **원작 프레임 번호 i** 의 정보. 빈 프레임은 `null` |
| `src` | 시트 안 영역 `[x, y, w, h]` |
| `origin` | 원래 캔버스에서의 왼쪽 위 위치 `[left, top]` |

그릴 위치 (좌우 반전 포함, 모든 파츠 공통):

```
dstX = flip ? posX - (origin.x - pivot.x) - w : posX + (origin.x - pivot.x)
dstY = (posY - posZ) + (origin.y - pivot.y)        // y: 깊이, z: 높이
```

## 2. `<캐릭터>.anim.json` — 동작 표 (직접 작성, 캐릭터당 1개)

파츠(몸체, 상의, 무기 …)는 프레임 구성이 같으므로 이 표 하나를 같이 쓴다.

```json
{
  "version": 1,
  "defaultFrameMs": 100,
  "anims": {
    "idle":    { "start": 0,  "end": 3,  "loop": true, "frameMs": 150 },
    "attack2": { "start": 44, "end": 49 },
    "attack3": { "start": 50, "end": 59 },
    "getup":   { "frames": [36], "frameMs": 300 },
    "skill_combo": {
      "sequence": [
        { "anim": "attack2" },
        { "anim": "attack3", "from": 1, "to": 5 },
        { "frames": [70, 71, 72] }
      ],
      "frameMs": [80, 80, 80, 80, 80, 80, 60, 60, 60, 60, 60, 120, 120, 120]
    }
  }
}
```

- 정의 방법은 `start/end`, `frames`, `sequence` 중 하나. 로더가 모두 **프레임 목록 하나로 펼친다.**
- `sequence` 항목은 `{ "start", "end" }`(연속 범위), `{ "frames": [...] }`, `{ "anim", "from", "to" }`(다른 동작 참조) 중 하나.
- `sequence` 의 `from/to` 는 가져온 동작을 펼친 목록 안의 순서(0부터, 양끝 포함).
- `frameMs` 는 숫자 하나(전체 공통) 또는 펼친 목록과 같은 길이의 배열.
- `loop` 기본값 false.
- 위에 없는 키(`key`, `skill`, `note` …)는 편집기가 읽고 그대로 다시 저장한다.

### 이벤트 (v2)

```json
"sk_mist_swarm": {
  "sequence": [ { "start": 130, "end": 131 }, { "start": 133, "end": 135 } ],
  "frameMs": [33, 67, 266, 300, 117],
  "events": [
    { "type": "hitbox", "frame": 2, "length": 3, "x": 10, "y": -15, "z": 20, "w": 60, "d": 30, "h": 50, "damage": 100, "hitstunMs": 300 },
    { "type": "sound",  "frame": 2, "length": 1, "name": "bow_shot" }
  ]
}
```

- `frame` = **펼친 목록 안의 순서**(원작 프레임 번호가 아님), `length` = 지속 프레임 수. 같은 원작 프레임을 쓰는 스킬도 판정을 따로 가질 수 있다.
- 나머지 키는 종류별 값. 런타임은 종류를 몰라도 숫자/문자열로 보관한다 (`AnimEvent::Num("w")`).

| type | 값 | 뜻 |
|---|---|---|
| `hitbox` | x y z w d h, damage, hitstunMs | 발밑 기준 3D AABB. 좌우 반전 시 x 만 뒤집음 |
| `effect` | sprite, x y z, additive | 시작 프레임에 이펙트 생성 |
| `sound` | name, volume | 시작 프레임에 재생 |
| `cancel` | into (`any` 또는 동작 이름, 쉼표 구분) | 이 구간에 다른 동작으로 끊을 수 있음 |
| `invincible` | — | 무적 구간 |
| `superarmor` | — | 경직 무시 구간 |
| `move` | vx, vz | 프레임마다 앞/위 이동량(px) |

새 종류는 `tools/AnimEditor/EventTypes.cpp` 표에 한 줄 추가하면 편집기 트랙, 상세 편집에 바로 나온다.

## 3. `<캐릭터>.character.json` — 레이어 구성

```json
{
  "version": 1,
  "name": "Imperialknight",
  "anim": "imperialknight.anim.json",
  "pivot": [250, 380],
  "avatar": {
    "Skin":  [ { "sprite": "Skin/ik_body0000.sprite.json", "z": 0, "pivotOffset": [0, 0] } ],
    "Pants": [ { "sprite": "Pants/0000/a.sprite.json",     "z": 1, "pivotOffset": [0, -2] },
               { "sprite": "Pants/0000/b.sprite.json",     "z": 5, "pivotOffset": [0, 0] } ]
  }
}
```

- 툴의 Character 탭이 만든다. 읽기와 쓰기 코드는 엔진 `CCharacterFile`(`DNF_Engine/Private/CCharacterFile.cpp`) 한 곳이고, 툴과 클라가 같이 쓴다. 부위 이름과 enum의 변환은 `EnumUtils::AVATAR_TYPE_String_To_Enum`, `AVATAR_TYPE_Enum_To_String`.
- `avatar`: 캐릭터가 기본으로 입는 레이어를 부위 이름으로 묶은 것. 키는 엔진 `AVATAR_TYPE`의 이름과 같은 글자 (Skin, Hair, Cap, Face, Neck, Coat, Pants, Belt, Shoes, Weapon)이고 값은 그 부위의 레이어 배열이다. 레이어가 없는 부위는 적지 않는다. 툴은 enum 순서로 적는다.
- `z` 가 작은 레이어부터 그린다. 부위를 통틀어 하나의 순서다 (같은 부위의 레이어가 다른 부위 앞뒤로 흩어질 수 있다). 툴은 [전체] 탭의 목록 순서대로 0, 1, 2 ...를 적는다. 보스는 레이어 1개.
- 부위는 키 이름으로만 정해진다 (sprite.json 파일 이름과 상관없다). 모르는 키는 읽을 때 건너뛴다. 예전 배열 형식은 읽지 않는다.
- `pivot` `[x, y]`: 캐릭터 피벗 (캔버스 좌표). 그릴 때 이 점이 캐릭터 위치(Pos)에 온다. 모든 레이어를 자기 sprite.json의 `pivot` 대신 이 값으로 그린다 (파츠마다 다른 피벗으로 패킹돼 있어도 맞는다). 엔진에는 레이어마다 `Set_PivotOffset(캐릭터 pivot - sprite.json pivot + pivotOffset)`을 넣는다. 없으면 `[0, 0]` (스킨 등 레이어의 피벗을 받아 오지 않는다. Character 탭에서 맞춘다).
- `pivotOffset` `[x, y]`: 그 레이어의 피벗 보정 (캔버스 픽셀, y는 아래가 +). 이 레이어만 캐릭터 피벗을 이만큼 옮긴 것으로 본다 (그림은 반대쪽으로 움직인다). 없으면 `[0, 0]`.
- `anim`은 없으면 빈 문자열.
- 경로는 이 파일이 있는 폴더 기준 상대 경로, 구분자는 `/`.
