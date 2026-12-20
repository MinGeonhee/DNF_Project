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
| `loopFrom` | 반복할 때 되돌아갈 칸 번호 (0부터). 기본 0 = 처음부터. 앞부분은 한 번만 재생된다. 칸 수보다 작아야 하고, `loop`가 `false`면 무시. `Save`는 반복이고 0보다 클 때만 적는다 |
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

---

# 보스 데이터 묶음 (6~10절)

보스 하나 = 파일 다섯 개. 서버·클라·툴은 모두 SharedLib `Load_RoomBundle`(`SharedLib/Public/RoomFile.h`) 한 함수로 읽고, 서로 가리키는 ID 가 맞는지(`Validate_RoomBundle`) 확인한 뒤 실행용 `BOSS_DATA` 를 만든다(`Build_BossData`). 하나라도 틀리면 서버·클라는 시작하지 않는다.

```
Data/Room/<보스>.room.json ──► Data/Map/<보스>.map.json      (맵, Map 탭)
          │
          └──► Data/Boss/<보스>.boss.json ──► Data/Hazard/<보스>.hazard.json   (장판 프리셋)
                                         ├──► Data/Pattern/<보스>.pattern.json (패턴 문서)
                                         ├──► Data/Effect/<보스>.effect.json   (이펙트 표, Effect 탭)
                                         ├──► Data/Clip/<보스>.clip.json       (클립, Animation 탭)
                                         └──► Data/Action/<보스>.action.json   (Action, Animation 탭)
```

- 모든 상대 경로는 **그 경로를 적은 파일이 있는 폴더 기준**이다 (맵 `editor.json` 과 같은 규칙).
- 장판·패턴·보스 파일은 툴 Simulation 탭 **보스 데이터** 창이 고치고 저장한다. 저장 전에 위 검사를 똑같이 돌리고, 실패하면 저장하지 않는다.
- enum 이름(종류, 채움, 앵커, 카테고리 …)은 `SharedLib/Public/DataNames.h` 의 이름표 하나만 쓴다. 이름을 바꾸면 기존 파일을 못 읽는다.
- 길이는 정규화 바닥 공간(판정 공간) 값, 시간은 ms 다. 틱으로 바꾸는 것은 표(`CHazardTable`, `Compile_Pattern`)가 한다.

## 6. `<보스>.room.json` : 방

```json
{
  "version": 1,
  "map": "../Map/Piu.map.json",
  "boss": "../Boss/Piu.boss.json",
  "spawns": { "boss": "piu_boss", "playerPrefix": "player_" },
  "player": { "radius": 20.0, "maxHp": 1000.0, "reviveSec": 2.0,
              "hit": { "front": 150.0, "back": 30.0, "depth": 30.0, "maxHeight": 80.0, "damage": 500 } }
}
```

| 키 | 내용 |
|---|---|
| `spawns.boss` | 맵 파일 스폰 ID. 보스 소환 자리 |
| `spawns.playerPrefix` | `<prefix>0`, `<prefix>1` … 슬롯별 시작 자리 (슬롯 수만큼 있어야 한다) |
| `player` | 플레이어 판정 수치 (`PLAYER_COMBAT_DATA`). 반지름, 최대 HP, 부활 초, 평타 범위(앞·뒤·깊이·최대 높이)와 대미지. 팀원 캐릭터 작업 전 임시 값 |

## 7. `<보스>.hazard.json` : 장판 프리셋

```json
{ "version": 1, "presets": [
  { "id": "piu_spike", "kind": "Circle", "radius": 90.0, "warnMs": 700, "damage": 50.0,
    "fill": "InsideOut", "visual": "circle", "impactEffect": "bottomboom" } ] }
```

| 키 | 내용 |
|---|---|
| `kind` | `Circle` `Ring` `Box` `Line` `Sector` |
| 크기 | 종류에 맞는 것만 : `radius`, `innerRadius`(Ring), `halfSize [x, y]`(Box), `halfWidth`(Line), `halfAngleDeg`(Sector) |
| `warnMs` `activeMs` `rehitMs` | 경고, 활성(0 = 한 틱 폭발), 재타격(0 = 한 번만) |
| `trackMs` | 0 = 고정. 그 시간 동안 대상(액션의 `track`)을 따라감. `warnMs` 이하 |
| `damage` `hitHeight` | 대미지, 이보다 높이 뜬 플레이어는 안 맞음 (없으면 무제한) |
| `fill` | 그리기 : `None` `InsideOut` `OutsideIn` `Sweep` `Steady` |
| `visual` | 경고 그림. `none` = 경고 없이 터짐 (이펙트만) |
| `spawnEffect` `impactEffect` | 생길 때·터질 때 이펙트 (8절 이펙트 표 ID) |
| `projectileEffect` | 패턴 `spawn` 의 `sourceHeight` > 0 일 때 출발점에서 날아오는 투사체 그림 (8절 ID). 그림의 `forwardDeg` 를 날아가는 쪽으로 돌려 반복 재생. 없으면 계산한 마름모 |

## 8. `<보스>.effect.json` : 이펙트 표 (툴 Effect 탭)

```json
{ "version": 1, "imageDir": "../../Resource/Monster/Piu/Effect/",
  "effects": [ { "id": "dashcrack", "normal": "dashcrack", "add": "dashcrack_d", "layer": "Floor",
                 "pivot": "Sheet", "fps": 20.0, "scale": 1.0, "loop": false, "flipWithBoss": true } ] }
```

| 키 | 내용 |
|---|---|
| `imageDir` | 그림 폴더 (이 파일 기준). 그림 이름은 `<imageDir>/<이름>.sprite.json` |
| `normal` `add` | 일반 섞기 그림, 더하기 섞기 그림(`_d`, 검은 바탕). 하나는 있어야 한다 |
| `layer` | `Floor` = 바닥에 붙음, `Object` = 캐릭터와 깊이로 앞뒤 |
| `pivot` | `Sheet` = sprite.json 피벗, `Bottom` = 모든 프레임 그림 아래 끝을 바닥 점에, `Left` = 모든 프레임 그림 왼쪽 끝·세로 가운데를 점에 (한쪽으로 뻗는 줄기. 돌리기·길이 맞추기 기준) |
| `fps` `scale` | 프레임 = 경과초 × fps. 크기 배율 |
| `loop` | 반복 (지우는 쪽이 따로 있음). 아니면 마지막 프레임 뒤에 사라짐 |
| `flipWithBoss` | 생길 때 보스가 왼쪽을 보면 좌우로 뒤집음 |
| `forwardDeg` | 투사체로 쓸 때 그림이 가리키는 쪽 (도. 0 = 오른쪽, 90 = 위, -90 = 아래). 없으면 0 |
| `parts[]` | 묶음 : 이 이펙트가 생길 때 같은 자리에서 함께 틀 다른 이펙트. `effect`(ID), `offset [x, y]`(화면 픽셀, y 위, 부모 크기·뒤집기를 따름), `delayMs`(0 = 동시), `scale`(부모에 곱함). 조각만 있고 그림이 없는 이펙트도 된다 |
| `next` | 이어 틀기 : 이 이펙트가 끝나면 같은 자리에서 틀 ID (반복·`hold` 이펙트는 끝나지 않아 쓰이지 않음) |
| `hold` | 반복이 아닐 때 마지막 프레임에 멈춰 남음 (솟은 기둥). 없으면 false |
| `stop` | 서버 상태로 켠 이펙트(아래)가 꺼질 때 : `Cut`(기본, 바로) / `Reverse`(지금 프레임에서 거꾸로 재생하고 사라짐) |
| `stopEffect` | 꺼질 때 같은 자리·각도·길이로 한 번 틀 ID (줄기가 끊겨 빨려 들어감) |

`parts`·`next`·`stopEffect` 가 표에 없는 ID 를 가리키거나 `parts`·`next` 가 자기 자신으로 돌아오면(고리) 읽기가 실패한다 (`Validate_EffectRefs`). 투사체(`projectileEffect`)는 자기 그림만 그리고 조각·이어 틀기는 쓰지 않는다.

**서버 상태로 켠 이펙트** (클라 `CPiuArena`, 키 = `EFFECT_ARGS::iKey`) : 떠 있는 줍기 물체(`visual`), 줄기 끊기의 보스 줄기·플레이어 줄기·쉴드, 그로기(`look.groggyEffect`). 묶음 조각·이어 틀 것까지 같은 키를 받아, 서버 이벤트가 오면 자리·각도·길이를 옮기고(`Set_EffectPose`) 끈다(`Stop_Effects` → `stop`·`stopEffect`). 길이를 받으면 그림 가로(모든 프레임 왼쪽 끝 ~ 오른쪽 끝)를 그 길이로 늘린다 (`pivot: Left` 와 같이 씀).

서버는 이 파일을 읽지 않는다 (그리기 전용).

## 9. `<보스>.pattern.json` : 패턴 문서

```json
{ "version": 1, "patterns": [
  { "id": "P6_Teleport", "tail": 300, "actions": [
    { "t": 0, "type": "log", "text": "P6 순간이동" },
    { "t": { "ms": 0, "add": ["clip:piu_vanish"] }, "type": "ring", "preset": "piu_ring_burst",
      "center": { "anchor": "NearestPlayer" }, "count": 8, "gap": 10.0 },
    { "t": { "ms": 200, "add": ["clip:piu_vanish", "warn:piu_ring_burst"] }, "type": "teleport",
      "target": { "anchor": "NearestPlayer", "offset": [140.0, 0.0] } } ] } ] }
```

**시간** (`t`, `tail`, `duration`) : 숫자(ms) 또는 `{ "ms", "add": [...], "sub": [...] }`. 값 = ms + add 합 − sub 합.

| 참조 | 값 |
|---|---|
| `clip:<클립>` | 클립 한 번 길이 (clip.json 칸 시간 + action.json `speedRate`·`frameMs`) |
| `clip:<클립>@<그림>` | 클립 시작부터 그 그림 프레임이 처음 보일 때까지 |
| `warn:<프리셋>` `active:<프리셋>` | 장판 경고·활성 시간 |

클립·프리셋 시간을 고치면 패턴 시간이 따라오므로, 서버 시간표와 클라 동작이 어긋나지 않는다.

**액션** (`type`) :

| type | 키 |
|---|---|
| `log` | `text` |
| `teleport` | `target {anchor, offset}`, `ignoreGrid` |
| `chase` | `speed`, `stopDist`, `duration`(0 = 패턴 끝까지) |
| `moveTo` | `target`, `speed`, `duration`, `ignoreGrid` |
| `stop` | - |
| `wait` | `minMs`, `maxMs` : 뒤 액션 전체를 난수만큼 늦춤 |
| `spawn` | `preset`, `pos`, `target`, `track`(`None` `Player` `Boss`), `source`, `sourceHeight`, `visibleMask` |
| `fill` | `preset`, `gap`, `bandPreset` : 맵 전체에 육각 배치, 보스 깊이 띠(그 프리셋 반폭)는 비움 |
| `ring` | `preset`, `center`, `count`, `startDeg`, `gap` : 이웃 거리가 지름 + gap 이 되는 둘레 |
| `spiral` | `preset`, `center`, `startRadius`(가로 반지름), `gap`, `stepMs`, `startDeg`, `aspect`(세로/가로, 기본 1), `endRadius`(가운데 비울 반지름, 0 = 마지막에 가운데 하나) : 바깥에서 안으로. 앞서 놓은 장판과 지름 + gap 이상 떨어진 곳에만 |
| `row` | `preset`, `altPreset`, `altEvery`, `anchor`, `startX`, `stepX`, `count`, `stepMs`, `randomLanes`(격자를 깊이로 N 줄로 나눠 줄마다 무작위 하나, 한 줄 안은 같은 깊이, 0 = 끔), `repeat`·`repeatMs`(줄을 다시, 무작위 줄이면 매번 새로) |
| `scatter` | `preset`, `anchor`(`SelfRandom` 보스 둘레 / `MapRandom` 맵 전체), `areaRadius`(SelfRandom 반지름 / MapRandom 격자 끝 여백), `gap`, `gapsMs [...]` 또는 `count`·`stepMs` : 무작위, 최근 자리와 지름(사각형은 긴 변) + gap 떨어짐 |
| `repeat` | `spawn {spawn 액션 키}`, `count`, `stepMs`, `posStep`, `sourceStep`, `sourceHeights` |
| `signal` | `signal` : 이 시각에 보스 기믹 부품들에게 이름을 알림 (`IBossGimmick::On_PatternSignal`). 예 : `tetherTrial.signal` 과 같으면 줄기 끊기 시작 |

생성기(`fill` ~ `repeat`)는 `Build_Pattern` 이 여러 장판 생성으로 펼친다. 패턴 길이는 손으로 적지 않는다 : 액션 끝(장판 경고 + 활성, 이동 기간) 중 가장 늦은 때 + `tail`.

## 10. `<보스>.boss.json` : 보스

| 키 | 내용 |
|---|---|
| `id` `maxHp` `walkSpeed` `approachDist` `footSize` | 수치 |
| `repositionMs [최소, 최대]` | 패턴 사이 걷기 시간 |
| `recoverMs` | 패턴이 끝나고 걷기 전까지 서 있는 시간 (끝 동작 클립 길이에 맞춤) |
| `files` | `hazard` `pattern` `effect` `clip` `action` (이 파일 기준) |
| `entries[]` | 선택 항목 : `pattern`, `category`(`Strong` `Medium` `Weak`), `weight`, `priority`, `once`, `requires [{name, param}]`, `trigger {name, param}` |
| `ambient[]` | 패턴과 상관없이 전투 중 주기적으로 생기는 장판 : `spawn {spawn 액션 키}`, `firstDelayMs`, `intervalMs`(숫자 또는 `[최소, 최대]` 무작위), `count`, `stepMs`(숫자 또는 `[최소, 최대]` 하나씩 무작위), `sourceStep`, `sourceHeights`. 패턴이 끊겨도 취소되지 않고, 그로기·사망 중에는 쉼. `onPattern {categories [...], chance, rerollMs}` 가 있으면 주기 대신 그 분류의 패턴이 시작될 때 확률로 `firstDelayMs` 뒤 한 무더기 (`intervalMs` 안 씀) |
| `painGimmick` | 흡수 기믹 : `firstDelayMs` `intervalMs`(숫자 또는 `[최소, 최대]` 무작위) `drainPercent` `orbPickup` `scatter [최소, 최대]` `maxGauge` `slowRatio` `debuffMs` `mashCount` |
| `tetherTrial` | 줄기 끊기 (피우 가혹한 고통). 아래 |
| `pickups[]` | 줍기 프리셋 : `id` `radius` `lifeMs` `effect`(`None` `HealPercent` `Barrier`) `value` `floatHeight` `visual`(떠 있는 동안 이펙트) `endEffect`(사라질 때 이펙트) `flight {ms, fromHeight, arc}`(몸에서 떨어질 자리까지 포물선, 이 동안 못 주움) `absorb {ms, toHeight, arc}`(못 주우면 보스에게 포물선, ms 0 = 그 자리에서 사라짐) |
| `look` | 클라 보스 동작 (서버는 읽기만). 아래 |

`look` :

| 키 | 내용 |
|---|---|
| `body` | 본체 sprite.json (확장자 없이, 이 파일 기준) |
| `idle` `appearFirst` `appear` `vanish` `walk` `groggy` | 클립 이름. `vanish` 가 끝나고 이어 틀 클립이 없으면 숨는다 |
| `groggyEffect` | 그로기 동안 보스 몸에 켜 두는 이펙트 ID (끝나면 끔). 없으면 안 씀 |
| `hover {clip, height, amplitude, hz}` | 이 클립 동안 그리는 위치를 띄우고 흔든다 |
| `patterns[]` | 패턴마다 : `pattern`, `start[]`, `teleport[]`(맵 안 순간이동 직후), `end[]`(비면 대기), `move`(움직이는 동안), `faceCenter`, `untargetable[]`(평타가 닿지 않는 클립), `sync {hazard, clips[], clip, frame}` (그 장판이 터지는 순간 `clip` 의 `frame` 그림이 보이게 `clips` 를 미리 틂) |

`tetherTrial` (줄기 끊기, `CTetherTrialGimmick`) :

```json
"tetherTrial": { "signal": "tether", "cycles": 3, "cycleMs": 14500, "judgeMs": 13000,
  "pillarPickup": "piu_pillar", "pillars": [[200.0, 500.0], [400.0, 650.0]], "shieldPickup": "piu_shield_orb",
  "origin": [0.0, 60.0], "lines": [{ "angleDeg": 150.0, "markDist": 260.0 }], "markRadius": 40.0,
  "anchors": [[-150.0, -50.0], [1494.0, -50.0]], "groggyMs": 15000,
  "visual": { "line": "boss_tentacle_start", "tether": "tether", "shield": "shield" } }
```

| 키 | 내용 |
|---|---|
| `signal` | 패턴 `signal` 액션이 이 이름을 보내면 시작 (이미 도는 중이면 무시) |
| `cycles` `cycleMs` `judgeMs` | 회차 수, 회차 시작 사이, 회차 시작에서 판정까지 (`judgeMs` < `cycleMs`) |
| `pillarPickup` `pillars [[x, y]...]` | 기둥 = 닿으면 깨지는 줍기 물체, 자리(방 좌표 바닥, 최대 32). 공유 |
| `shieldPickup` | 기둥을 다 깨면 마지막 기둥 자리에 생김. 누가 주워도 모두 쉴드 (판정까지) |
| `origin [x, 위]` | 보스 줄기 원점 : 시작할 때 보스 발밑에서 화면 픽셀 (y 는 위가 +) |
| `lines[]` | 보스 줄기 (최대 8) : `angleDeg`(화면, 0 = 오른쪽, 90 = 위), `markDist`(원점에서 X 까지), `length`(그릴 길이, 0 = 그림 그대로) |
| `markRadius` | X 반지름. 판정 순간 플레이어 줄기(고정점–플레이어 선분)가 이 안을 지나면 그 보스 줄기가 끊김 |
| `anchors [[x, y]...]` | 플레이어 줄기 고정점 (화면 평면 = 방 x, 방 y − 높이). 첫 회차는 난수, 그다음은 차례로 |
| `groggyMs` | 다 끊으면 그로기 길이 (패턴이 끊김). 회차가 끝날 때까지 못 끊으면 그로기 없이 패턴이 끝남 |
| `visual` | 클라만 : `line`(뻗기 → `next` 반복, 끊기면 `stopEffect`), `tether`(고정점에서 플레이어까지 늘림), `shield` (이펙트 ID, 비면 색 도형) |

판정 순간 쉴드가 없는 플레이어는 즉사한다 (`TETHER_JUDGED_EVENT.iKilledMask`, 반영은 그 플레이어의 클라). 즉사한 플레이어의 줄기는 끊지 못한다.
