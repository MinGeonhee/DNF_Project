# 애니메이션 데이터 형식

클라와 툴이 읽는 형식은 아래 네 가지다. 원작 NPK는 툴의 Packer 탭만 읽는다.

| 절 | 파일 | 내용 | 만드는 곳 | 읽고 쓰는 코드 |
|---|---|---|---|---|
| 1 | `<이름>.sprite.json` | IMG 하나의 시트 정보 | Packer 탭 | 쓰기 `CSpritePacker`, 읽기 클라 `CLoader`와 툴 `CAnimSpriteSet` (각자 구현) |
| 3 | `<캐릭터>.character.json` | 아바타 레이어, 피벗 | Character 탭 | 엔진 `CCharacterFile` |
| 4 | `<이름>.clip.json` | Clip (프레임 나열) | Animation 탭 | 엔진 `CClipFile` |
| 5 | `<이름>.action.json` | Action (재생 속도) | Animation 탭 | 엔진 `CActionFile` |

2절 anim.json은 쓰지 않는다 (4, 5절로 대체). 맵 파일(`.map.json`)은 서버도 읽으므로 `Shared/SHARED.md` 5절에 있다.

파일 자리: `Data/Character/<이름>.character.json`, `Data/Clip/<이름>.clip.json`, `Data/Action/<이름>.action.json`.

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
| `sheets` | 시트 PNG 파일 이름. 번호순 (`<이름>_0.png`, `<이름>_1.png` ...). 클라와 툴은 첫 이름이 `_0.png`로 끝나야 읽는다. Packer의 "개별 PNG로 내보내기" 결과(`<이름>/frame_000.png`)는 읽지 못한다 |
| `sheetSizes` | 각 시트의 픽셀 크기 `[w, h]`. `src`를 UV로 바꿀 때 쓴다 (PNG를 열지 않아도 됨). 없는 옛 파일은 다시 패킹한다 |
| `frames[i]` | **원작 프레임 번호 i** 의 정보. 빈 프레임은 `null` |
| `src` | 시트 안 영역 `[x, y, w, h]` |
| `origin` | 원래 캔버스에서의 왼쪽 위 위치 `[left, top]` |

그릴 위치 (좌우 반전 포함, 모든 파츠 공통):

```
dstX = flip ? posX - (origin.x - pivot.x) - w : posX + (origin.x - pivot.x)
dstY = (posY - posZ) + (origin.y - pivot.y)        // y: 깊이, z: 높이
```

## 2. `<캐릭터>.anim.json` (쓰지 않음)

> **읽는 코드가 없다.** 2026-12-12에 Clip(4절)과 Action(5절)으로 나눴다. 이유와 결정은 `Work/tool-action.md`.
> `character.json`의 `anim` 키와 Character 탭의 [anim.json...] 칸은 남아 있지만 경로를 적어 둘 뿐이다.
> 아래는 이벤트를 action.json에 넣을 때 참고하려고 남긴 옛 형식이다. 이벤트는 지금 어느 파일에도 저장되지 않는다.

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
- 나머지 키는 종류별 값. 런타임은 종류를 몰라도 숫자/문자열로 보관한다 (툴 `ANIM_EVENT`의 `mapNums`, `mapStrs`).

| type | 값 | 뜻 |
|---|---|---|
| `hitbox` | x y z w d h, damage, hitstunMs | 발밑 기준 3D AABB. 좌우 반전 시 x 만 뒤집음 |
| `effect` | sprite, x y z, additive | 시작 프레임에 이펙트 생성 |
| `sound` | name, volume | 시작 프레임에 재생 |
| `cancel` | into (`any` 또는 동작 이름, 쉼표 구분) | 이 구간에 다른 동작으로 끊을 수 있음 |
| `invincible` | — | 무적 구간 |
| `superarmor` | — | 경직 무시 구간 |
| `move` | vx, vz | 프레임마다 앞/위 이동량(px) |

새 종류는 툴의 `CAnimEventType.cpp` 표에 한 줄 추가하면 편집기 트랙, 상세 편집에 바로 나온다.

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
- `pivot` `[x, y]`: 캐릭터 피벗 (캔버스 좌표). 그릴 때 이 점이 캐릭터 위치(Pos)에 온다. 모든 레이어를 자기 sprite.json의 `pivot` 대신 이 값으로 그린다 (파츠마다 다른 피벗으로 패킹돼 있어도 맞는다). 엔진에서는 `CAvatar` 프로토타입이 이 값을 갖고, 그릴 때 레이어마다 `캐릭터 pivot + pivotOffset`을 `CSpriteSheet::Get_FrameWorld`의 `vPivot`으로 넘긴다 (시트의 `vOffset`은 sprite.json `origin` 그대로). 없으면 `[0, 0]` (스킨 등 레이어의 피벗을 받아 오지 않는다. Character 탭에서 맞춘다).
- `pivotOffset` `[x, y]`: 그 레이어의 피벗 보정 (캔버스 픽셀, y는 아래가 +). 이 레이어만 캐릭터 피벗을 이만큼 옮긴 것으로 본다 (그림은 반대쪽으로 움직인다). 없으면 `[0, 0]`.
- `anim`: 예전 anim.json 경로. 지금은 쓰는 곳이 없다 (2절). 없으면 빈 문자열.
- 경로는 이 파일이 있는 폴더 기준 상대 경로, 구분자는 `/`.

## 4. `<이름>.clip.json` : Clip 묶음 (툴이 저장, 직접 고쳐도 된다)

읽고 쓰는 곳은 엔진 `CClipFile` 한 군데다 (`Load` / `Save`). `Save`는 프레임이 1씩 느는 한 구간이면 `start`, `end`로, 아니면 `frames`로 적고 `frameMs`는 항상 적는다 (`defaultFrameMs`는 적지 않는다). 클라는 읽은 값으로 `CClip`을 만들어 ResourceManager에 올린다 (Tag = 클립 이름).

```json
{
  "version": 1,
  "defaultFrameMs": 100,
  "clips": {
    "ik_Idle": { "start": 0, "end": 3, "loop": true, "frameMs": 167 },
    "ik_Etc":  { "frames": [ 4, 5, 7 ] }
  }
}
```

| 키 | 내용 |
|---|---|
| `clips`의 키 | 클립 이름. 리소스 Tag로도 쓰므로 전체에서 겹치면 안 된다 (직업 접두사 `ik_` 등) |
| `start`, `end` | 프레임 범위 (양끝 포함). `frames`가 있으면 무시 |
| `frames` | 프레임 번호를 직접 나열 |
| `loop` | 기본 `false` |
| `frameMs` | 한 칸의 시간(ms). 없으면 `defaultFrameMs`, 그것도 없으면 100 |

Action은 이 파일에 넣지 않는다 (Clip과 Action은 분리). 반복 시작 칸(`loopFrom`)은 아직 없다.

## 5. `<이름>.action.json` : Action 묶음 (툴이 저장)

읽고 쓰는 곳은 엔진 `CActionFile` 한 군데다 (`Load` / `Save`). 읽은 값으로 `CAction`을 만들어 ResourceManager에 올리는 것은 부른 쪽이다.

```json
{
  "version": 1,
  "actions": {
    "ik_Walk_Fast": { "speedRate": 1.5 },
    "ik_Idle_Slow": { "speedRate": 1.0, "frameMs": [ 200, 200, 400, 200 ] }
  }
}
```

| 키 | 내용 |
|---|---|
| `actions`의 키 | Action 이름. 전체에서 겹치면 안 된다 |
| `speedRate` | 전체 속도 배율. 기본 1, 0보다 커야 한다 |
| `frameMs` | 칸별 시간(ms). 없으면 Clip의 속도를 쓴다. 개수는 짝지을 Clip의 칸 수와 같아야 한다 (재생할 때 확인) |

Action은 Clip을 모른다. Clip 이름과 Action 이름을 짝짓는 것은 쓰는 쪽(State, 스킬)이다. 지금은 클라 `PlayerClipTable`(`Get_PlayerClipPlays`)에 적혀 있다.

- 툴만의 규칙: 툴은 Action 이름의 앞부분과 같은 Clip 중 이름이 가장 긴 것에 그 Action을 묶어 보여 준다 (`ik_Idle_Action` → `ik_Idle`). 그래서 Action 이름은 Clip 이름으로 시작해야 한다. 엔진은 이 규칙을 모른다.
- 이벤트(히트박스, 캔슬 구간 등)는 아직 없다.
