# 작업: tool-action

- 브랜치: `Min_Branch` (작업별 커밋)
- 목표: 동작 데이터를 **Clip**(프레임 나열)과 **Action**(재생 방법)으로 나눠 편집, 저장한다. 그 뒤 Character 탭에 스킬(Clip + Action 짝의 목록) 편집을 더한다.
- 관련 문서: `Docs/FORMAT.md` 2절, `Docs/Tool/Anim/ANIM_TOOL.md` 7절, 11절, `Docs/Tool/TOOL.md` 3절, `Docs/Engine/STATE.md`
- 이 문서는 계획서다. Tool 코드는 Tool 탭 세션에서 고친다.
- 지금 동작은 `ANIM_TOOL.md` 7절, 형식은 `FORMAT.md` 4, 5절을 본다. 아래 "형식 가안"과 "설계"는 처음 계획이라 결과와 다른 곳이 있다.

## 진행 상태

| 단계 | 내용 | 상태 |
|---|---|---|
| 0 | 미결 질문 정하기 | 2, 4번은 제안대로 두고 진행함 (사용자 확인 대기). 1, 3, 5번은 형식을 정할 때 |
| 1 | `FORMAT.md` 2절을 새 형식으로 갱신 | 완료. anim.json 대신 clip.json(4절), action.json(5절)으로 나눔. 이벤트와 반복 시작의 형식은 미정 |
| 2 | 문서 모델 분리 (Clip 목록 + Action 목록) | 완료 (2026-12-12, 빌드 통과, 화면 확인 대기) |
| 3 | 화면: 목록 창 분리, Action 편집 시 미리보기 Clip 고르기 | 완료 (2026-12-12, 빌드 통과, 화면 확인 대기) |
| 4 | 직렬화, 저장 확인 | 읽기, 쓰기 완료 (2026-12-12, 엔진 `CClipFile`, `CActionFile`). 남은 것: 이벤트와 반복 시작 저장, 창 닫을 때 저장 확인 |
| 5 | Packer가 anim.json을 읽는 부분 맞추기 | 할 일 없음 (Packer는 anim.json을 읽지 않는다. 코드 전체에 anim.json을 읽는 곳이 없다) |
| 6 | Character 탭 스킬 편집 | 대기, 선행 조건 있음 |
| 7 | 문서 갱신 | 4단계까지 완료 (2026-12-18) |

단계마다 멈추고 보고한다 (CLAUDE.md 5절).

## 2, 3단계 결과 (2026-12-12)

고친 파일: `CAnimDocument`, `CAnimTool`, `CAnimInspectorWidget`, `CAnimTrackWidget` (위젯 둘은 자료형 이름만).

| | 내용 |
|---|---|
| 원본 | `ANIM_CLIP_SOURCE`(이름, 나열, 칸 수, 반복, 반복 시작, 칸 시간) / `ANIM_ACTION_SOURCE`(이름, 칸별 시간, 배속, 이벤트, 미리보기 Clip 이름) |
| 기준 칸 수 | 따로 두지 않고 칸별 시간 배열의 길이로 쓴다. 비어 있으면 칸 수와 무관한 Action(배속만) |
| 합치기 | `CAnimDocument::Build_Play`가 Clip 하나, 또는 Clip + Action을 `ANIM_PLAY`(재생용 `CAnimClip` + 트랙이 볼 값)로 만든다. `CAnimClip::Build`는 그대로다 (받는 `ANIM_CLIP_DESC`도 그대로) |
| 다시 만들기 | 수정 하나마다 전부 다시 만든다. Clip을 고치면 그 Clip을 쓰는 Action도 바뀌어야 해서다. 개수가 많아져 느려지면 바뀐 것만 |
| 트랙, 인스펙터 | Clip인지 Action인지 모른다. 합친 값(`ANIM_PLAY_SOURCE`)만 받는다. 수정 요청은 `CAnimTool`이 고른 Action에 넣는다 |
| 화면 | 목록 창 하나에 Clip 구역(위)과 Action 구역(아래). 속성 창은 고른 대상에 따라 Clip 속성 또는 Action 속성 |
| 선택 | Action을 고르면 그 Action 편집, Clip 선택은 미리보기 Clip을 따라간다. Clip을 누르면 Clip 편집으로 돌아간다 |
| Clip만 골랐을 때 | 이벤트, 칸별 시간 입력은 반영되지 않는다 (인스펙터 위에 빨간 안내). Clip은 칸 시간 하나만 가진다 |
| Clip 이름 변경 | 그 Clip을 미리보기로 쓰던 Action의 미리보기 이름도 같이 바뀐다 (Undo 한 단계) |
| Clip 삭제 | Action은 그대로 두고 "미리보기 Clip을 고르세요" 오류로 보인다 |
| 창 ID | 제목만 바꾸고 ID는 `###`로 예전 값을 유지했다 (저장된 창 배치가 깨지지 않게) |

### 화면 방식 변경 (2026-12-12 사용자)

툴에서는 Action을 **Clip에 딸린 것처럼** 다룬다. 엔진에서는 지금처럼 서로 모른다 (짝은 쓰는 쪽이 정한다). 위 표에서 아래 내용이 바뀌었다.

| | 내용 |
|---|---|
| 딸린 Clip | Action의 `strPreviewClip`(편집기 전용)이 "이 Action이 딸린 Clip"이다. 미리보기 Clip을 고르는 칸은 없앴다 |
| 목록 | Clip을 고르면 아래에 그 Clip의 Action만 뜬다. 맨 위 `(Clip만 재생)` 줄로 Action 없이 볼 수 있다. Clip을 누르면 첫 Action이 바로 골라진다 |
| 속성 창 | Clip 속성(이름, 나열, 반복, 칸 시간)이 늘 위에, 고른 Action의 속성이 그 아래에 |
| 바로 편집 | Action이 없는 Clip에서 트랙으로 이벤트를 넣거나 인스펙터에서 칸 시간을 고치면, Clip과 같은 이름의 Action이 저절로 생겨 거기에 들어간다 |
| 칸 수 따라가기 | Clip의 나열을 고치면 딸린 Action의 칸별 시간 길이가 같이 바뀐다 (늘어난 칸은 마지막 값). 이벤트는 지우지 않는다. 배속만 있는 Action은 그대로 |
| 복제, 삭제 | Clip을 복제, 삭제하면 딸린 Action도 같이 한다 (Undo 한 단계) |

남은 문제: 나열을 입력하는 도중 잠깐 짧아지면(`0~15`를 고치다 `0~1`) 뒤쪽 칸 시간이 잘린다. Undo로 돌아온다. 불편하면 입력이 끝났을 때만 맞추게 바꾼다.

형식에 미치는 것: 딸린 Clip 이름을 파일에 적어야 다시 열었을 때 목록이 유지된다 (미결 1번이 "적는다"로 사실상 정해짐. 키 이름은 1단계에서).

### 파일 읽기, 저장 (2026-12-12 사용자: 엔진의 Save, Load를 쓴다)

anim.json 한 파일 방식(4단계 가안)은 쓰지 않는다. 엔진에 이미 있는 `CClipFile`(clip.json, 읽기만)과 `CActionFile`(action.json, 읽기와 쓰기)을 툴이 그대로 쓴다 (FORMAT.md 4, 5절).

| | 내용 |
|---|---|
| 열기 | Animation 탭 [캐릭터 열기...]에서 레이어와 함께 Clip, Action을 읽어 목록을 채운다 |
| 파일 자리 (툴 전용 규칙) | `Data/Character/<이름>.character.json` → `Data/Clip/<이름>.clip.json`, `Data/Action/<이름>.action.json` |
| 딸린 Clip (툴 전용 규칙) | action.json에는 Clip 이름이 없다. Action 이름의 앞부분과 같은 Clip 중 가장 긴 것에 묶는다 (`ik_Walk_Fast` → `ik_Walk`). 새 Action 이름은 `<Clip>_Action` |
| 저장 | 파일 메뉴 [저장] 또는 Ctrl+S (모든 탭 공통, `CToolShell`) → `CClipFile::Save`, `CActionFile::Save`. 이름이 딸린 Clip으로 시작하지 않는 Action이 있으면 저장을 막는다 |
| 화면 단위 | 시간은 초로 보여 주고 입력받는다. 데이터와 파일은 ms 그대로 |
| 창 구성 | 인스펙터 창을 속성 창에 합쳤다 (2026-12-12 사용자). 속성 창 하나에 Clip, Action, 트랙에서 고른 칸과 이벤트가 차례로 나온다. 위젯 코드(`CAnimInspectorWidget`)는 그대로 |
| 구간 속도 | 입력칸 기본값 1 (전에는 2였다) |

저장되지 않는 것 (엔진 파일 함수에 자리가 없다. 저장할 때 툴이 알린다):

| 값 | 이유 |
|---|---|
| 반복 시작 칸 | `CLIP_DATA`에 없다 |
| 이벤트 | `ACTION_DATA`, `CAction`에 이벤트가 아직 없다 |

엔진 `CAnimFile`(이 작업 중 Claude가 만든 것)은 `CClipFile`, `CActionFile`과 겹쳐 지웠다 (2026-12-12 승인, 엔진 vcxproj와 filters 등록도 뺌).

제안대로 두고 진행한 것 (바꾸려면 말해 주면 된다): 미결 2번(반복 시작은 Clip), 4번(Clip이 칸 시간 하나를 가진다). 미리보기 Clip 이름은 메모리에 들고 있고, 파일에 적을지는 미결 1번 그대로다.

계획과 달라진 것: `CCharacterData`는 없어졌다 (엔진 `CCharacterFile`로 옮김). 아래 "건드리는 것" 표의 5단계 줄은 할 일이 없다.

## 정해진 것 (2026-12-12 사용자)

| | 내용 |
|---|---|
| Clip | 프레임 번호 나열. "무엇을 보여 줄지"만 가진다. 엔진 `CClip` (리소스, 이미 있음) |
| Action | 재생 방법. 배속, 칸별 시간, 이벤트(판정, 캔슬 구간 등). 엔진 `CAction` (리소스. 배속, 칸별 시간까지 있고 이벤트는 아직 없음) |
| 둘의 관계 | **분리**. Action은 Clip을 소유하지도 가리키지도 않는다. 짝은 쓰는 쪽(스킬, State)이 Clip 이름과 Action 이름을 따로 들고 정한다 |
| Action은 선택 | Idle처럼 설정이 필요 없는 동작은 Clip만 재생한다 |
| 스킬 | (Clip 이름, Action 이름) 짝의 목록 + 입력 규칙 + 쿨타임, MP |
| 툴 역할 | Clip, Action은 Animation 탭. 스킬은 Character 탭. Character 탭으로 합치지 않는다 (한 기능은 한 창에만, TOOL.md 3절) |

- 엔진 재생: `CCharacter::Play_Clip(Clip 이름, Action 이름 = 없음)` (반영됨).
- 안 맞는 짝(칸 수가 다른 Clip과 Action)은 구조가 막지 않는다. Action이 "몇 칸 기준으로 만들었는지"를 갖고, 재생할 때 Clip의 칸 수와 비교해 걸러 낸다. 배속만 있는 Action은 칸 수와 무관하게 어느 Clip에나 붙는다.

## 왜 하는가

- 기존 문제: 지금 형식은 동작 하나에 프레임 나열, 칸별 시간, 이벤트가 한 덩어리다 (`FORMAT.md` 2절). 같은 프레임 나열을 속도나 판정만 바꿔 다른 스킬로 쓰려면 나열을 통째로 복제해야 하고, 원본 나열을 고치면 복제본을 일일이 따라 고쳐야 한다.
- 바꾸는 방법: 나열(Clip)과 재생 방법(Action)을 따로 저장하고, 쓰는 쪽이 짝을 짓는다.
- 개선되는 것: Clip 하나에 Action을 여러 개 붙여 쓸 수 있다. Clip을 고치면 그 Clip을 쓰는 모든 곳에 반영된다. 설정이 필요 없는 동작은 Action을 만들지 않아도 된다.

## 형식 가안 (anim.json)

`FORMAT.md` 2절을 대체한다. 1단계에서 확정한다.

> **2026-12-12 추가 결정 (아래 가안에 아직 반영 안 됨)**: Clip과 Action은 캐릭터에 묶이지 않는 전역 리소스다. 이름이 곧 Key이고 게임 전체에서 유일하다 (공용 `Player_Idle`, 전용 `ik_Idle`). 그래서 "캐릭터당 anim.json 1개"라는 단위는 없어진다. Clip, Action을 담는 파일은 보관용 묶음일 뿐이고 어떤 캐릭터가 무엇을 쓰는지는 `character.json`의 State 표와 스킬이 이름으로 정한다. `character.json`의 `anim` 키는 빠진다. 1단계에서 정할 것: 묶음 파일을 어떻게 나눌지(파일 이름, Clip과 Action을 한 파일에 둘지). Packer는 anim.json을 읽지 않아 영향이 없다 (확인함). Character 탭의 `anim` 경로 입력란은 같이 뺀다 (`CCharacterTool.cpp`).

```json
{
  "version": 3,
  "defaultFrameMs": 100,
  "clips": {
    "Idle":  { "start": 0, "end": 3, "loop": true, "frameMs": 160 },
    "Slash": { "sequence": [ { "start": 20, "end": 23 } ] }
  },
  "actions": {
    "SlashNormal": {
      "steps": 4,
      "frameMs": [80, 80, 80, 120],
      "events": [
        { "type": "hitbox", "frame": 2, "length": 1, "x": 10, "y": -15, "z": 20, "w": 60, "d": 30, "h": 50, "damage": 100, "hitstunMs": 300 },
        { "type": "cancel", "frame": 3, "length": 1, "into": "any" }
      ]
    },
    "SlashFast": { "steps": 4, "frameMs": [40, 40, 40, 60] },
    "Fast2x":    { "speed": 2.0 }
  }
}
```

| 키 | 위치 | 뜻 |
|---|---|---|
| `clips` | 최상위 | Clip 이름 → 프레임 나열. 나열 방법(`start/end`, `frames`, `sequence`)은 지금 형식 그대로 |
| `loop` | Clip | 끝나면 처음으로. 기본값 false |
| `frameMs` | Clip | Action 없이 재생할 때의 속도. 숫자 하나. 없으면 `defaultFrameMs` |
| `actions` | 최상위 | Action 이름 → 재생 방법 |
| `steps` | Action | 이 Action이 기준으로 삼은 칸 수. 칸별 값(`frameMs` 배열, `events`)이 있으면 반드시 적는다. 없으면 칸 수와 무관한 Action |
| `frameMs` | Action | 칸별 시간 배열 (길이 = `steps`). 없으면 Clip의 값 |
| `speed` | Action | 배속. 기본값 1 |
| `events` | Action | 지금 형식의 이벤트 그대로. `frame`은 칸 순서 |

- Clip 이름과 Action 이름은 각자의 목록 안에서 유일하다. 서로는 겹쳐도 된다 (부르는 곳에서 자리가 다르다).
- `sequence`의 `{ "anim": ... }`(다른 동작 참조)는 `{ "clip": ... }`으로 이름만 바뀐다.
- 지금 형식(`anims`)으로 저장된 파일을 읽어 줄지는 미결 질문 3.

## 건드리는 것, 건드리지 않는 것

파일 이름은 `ANIM_TOOL.md` 11절 기준이다. 실제 수정 범위는 각 단계 시작 때 코드를 보고 다시 적는다 (확인 필요).

| | 파일 | 단계 |
|---|---|---|
| 고침 | `CAnimDocument` (편집 원본을 Clip 목록과 Action 목록으로) | 2 |
| 고침 | `CAnimTool` (목록 창, 선택 상태) | 3 |
| 고침 | `CAnimInspectorWidget`, `CAnimTrackWidget` (Action을 편집 대상으로) | 3 |
| 새로 만듦 | anim.json 직렬화 파일 1쌍 (이름은 4단계에서) | 4 |
| 없음 | Packer는 anim.json을 읽지 않는다 (확인함) | 5 |
| 고침 | `CCharacterTool`, 엔진 `CCharacterFile` | 6 |
| 등록 (승인 필요) | `DNF_Tool.vcxproj`, `.filters`에 직렬화 파일 1쌍 | 4 |
| **건드리지 않음** | `CAnimFrameList`, `CAnimEvent`, `CAnimEventType`, `CAnimPlayer`, `CToolSpriteRenderer`, `CToolShell` | |

- `CAnimClip`(AnimCore의 재생용 클립)은 "Clip 원본 + Action 원본 → 재생 가능한 한 덩어리"를 만드는 자리로 그대로 둔다. 그러면 재생기(`CAnimPlayer`)와 트랙은 지금처럼 한 덩어리를 받는다. Build가 받는 `ANIM_CLIP_DESC`는 그대로 두고, 문서가 Clip 원본과 Action 원본을 합쳐 그 값을 채운다 (2단계에서 확인, 반영).
- 한 단계의 코드 파일이 5개를 넘으면 시작 전에 승인받는다 (CLAUDE.md 5절). 3단계가 넘을 수 있다.

## 설계

### 문서 모델 (2단계)

- 지금: 편집 원본(`ANIM_CLIP_SOURCE`) 목록 하나.
- 바뀜: Clip 원본 목록과 Action 원본 목록 둘.

| 원본 | 가진 것 |
|---|---|
| Clip | 이름, 프레임 나열 텍스트, 반복, 기본 칸 시간 |
| Action | 이름, 기준 칸 수, 칸별 시간, 배속, 이벤트 목록 |

- 지금 원본에 있는 값 중 어디로 갈지 정해야 하는 것: 반복 시작(`loopFrom`). 미결 질문 2.
- Undo, Redo는 지금 방식(`CEditHistory`)을 그대로 쓴다. 기록 단위가 "Clip 수정"과 "Action 수정" 두 종류로 늘 뿐이다.
- Clip의 칸 수가 바뀌어도 Action을 자동으로 고치지 않는다 (지금 "이벤트를 자동으로 지우지 않는다"와 같은 방침, `ANIM_TOOL.md` 7절). 대신 3단계의 표시로 알린다.

### 화면 (3단계)

- 목록 창을 둘로 나눈다: Clip 목록, Action 목록. 한 창 안의 두 구역이어도 된다.
- **Action은 혼자서는 볼 수 없다.** 프레임이 있어야 판정 위치를 잡으므로, Action을 고르면 "어느 Clip에 얹어 볼지"(미리보기 Clip)를 같이 고른다.
  - 미리보기 Clip을 파일에 기억할지는 미결 질문 1.
- 선택에 따른 편집 대상:

| 선택 | Scene | 속성, 트랙, 인스펙터 |
|---|---|---|
| Clip만 | 그 Clip을 기본 속도로 재생 | Clip 값 (나열, 반복, 기본 칸 시간) |
| Action + 미리보기 Clip | 그 짝으로 재생 | Action 값 (칸별 시간, 배속, 이벤트) |

- 짝이 안 맞을 때(Action의 기준 칸 수 ≠ Clip의 칸 수): 지금 Build 실패와 같은 표시(빨간 글씨 + `(!)`)를 쓰고 재생하지 않는다.
- Clip에서 Action 만들기: Clip을 고른 상태에서 [Action 추가]를 누르면 기준 칸 수가 그 Clip의 칸 수로 채워진 Action이 생기고, 미리보기 Clip이 그 Clip으로 잡힌다.

### 직렬화 (4단계)

- `ANIM_TOOL.md` 11절 남은 작업 1번(6단계 직렬화)을 새 형식으로 한다. 읽기, 쓰기는 파일 하나에 모은다.
- `Has_Unsaved` / `Save`(`CToolBase`), 창 닫을 때 저장 확인은 Character 탭(`CCharacterTool`)의 방식을 따른다.
- 모르는 키는 읽고 그대로 다시 저장한다 (지금 방침 유지).
- 엔진과 같이 쓸 읽기 코드의 자리는 "엔진 요청" 참고. 엔진 쪽이 먼저 생기면 툴은 그것을 쓰고 직렬화 파일을 따로 만들지 않는다 (`CCharacterFile`과 같은 방식).

### Packer (5단계)

- 할 일 없음. Tool의 Packer는 anim.json을 읽지 않는다 (`PACKER_TOOL.md` 5절: `--anim` 없음). `FORMAT.md` 첫머리 그림의 "anim.json을 넘기면 동작별로 한 줄씩 배치"는 외부 `AnimPacker.exe`의 기능이고 Tool로 옮길 때 뺐다. 1단계에서 그 그림의 문구를 고친다.

### Character 탭 스킬 편집 (6단계)

- 선행 조건: 엔진에 `CAction`과 스킬을 실행하는 State가 있고, 스킬 데이터의 모양이 정해져 있을 것. 그 전에는 시작하지 않는다.
- 편집 내용 (가안): 스킬 이름, 단계 목록(각 단계 = Clip 이름 + Action 이름. Action은 비워도 됨), 입력이 있어야 다음 단계로 가는지, 쿨타임, MP.
- Clip, Action 이름은 캐릭터의 anim.json에서 읽어 목록으로 고르게 한다 (직접 타이핑하지 않는다).
- 저장 위치: `character.json`에 `skills` 키 (가안). 읽기, 쓰기는 엔진 `CCharacterFile`.

## 엔진 요청

Tool이 아니라 엔진 쪽 작업이다. 형식과 서로 맞아야 하므로 여기에 적어 둔다.

| # | 내용 | 상태 |
|---|---|---|
| 1 | `CAction` 리소스: 배속, 칸별 시간, 기준 칸 수, 이벤트 목록 | 배속, 칸별 시간은 반영됨 (기준 칸 수 = 칸별 시간의 개수). **이벤트 목록은 아직** |
| 2 | `CSpriteAnimation::Play_Clip`이 Action 이름을 받음. 칸 수가 안 맞으면 실패 | 반영됨. Action을 찾는 일은 `CCharacter::Play_Clip`이 하고 재생기는 숫자만 받는다 (`Set_PlaySpeed`) |
| 3 | anim.json 읽기 코드. 컴포넌트나 로더 안이 아니라 `CCharacterFile`처럼 별도 파일 (가칭 `CAnimFile`). 툴과 클라가 같이 씀 | 반영됨 (`CClipFile`, `CActionFile`) |
| 4 | 재생기가 이벤트를 알려 주는 방법: "이번 프레임에 걸린 이벤트 목록"(순간)과 "지금 그 구간 안인가"(구간) 조회 | 아직. 스킬 실행 State를 만들 때 |

## 미결 질문

| # | 질문 | 제안 |
|---|---|---|
| 1 | Action의 미리보기 Clip을 파일에 기억할까 | 기억한다. Action에 `previewClip` 키 (편집기 전용, 엔진은 무시). 파일을 다시 열 때마다 짝을 새로 고르지 않아도 된다 |
| 2 | 반복 시작(`loopFrom`)은 Clip과 Action 중 어디에 | Clip. 반복은 나열의 성질이고 `loop`가 Clip에 있다 |
| 3 | 옛 형식(`anims`) 파일을 읽어 줄까 | 읽지 않는다. 툴에 저장 기능이 아직 없어 옛 형식으로 저장된 파일이 손으로 쓴 것뿐이다 (확인함: `Data`, `Resource` 아래에 `*.anim.json`은 하나도 없다) |
| 4 | Action이 없는 Clip의 속도를 Clip이 직접 가질까 (`frameMs` 숫자 하나) | 가진다. 엔진 `CClip`이 이미 FPS를 갖고 있다 |
| 5 | `ANIM_TOOL.md` 11절에 있던 미결: 이벤트 이름 키(`sound`의 `name`과 충돌), `speed`를 형식에 반영, 클립 순서, sprite.json 경로를 어디에 기억할지 | 1단계에서 같이 정한다 |

## 사용자 확인 목록

화면 확인이 필요한 단계가 끝날 때 채운다.

| # | 조작 | 기대 결과 | 확인 |
|---|---|---|---|
| 1 | Clip을 추가하고 나열을 입력한다 | Scene에서 기본 속도로 재생된다 | |
| 2 | 그 Clip에서 [Action 추가] | 기준 칸 수가 Clip 칸 수와 같은 Action이 생기고, 그 짝으로 재생된다 | |
| 3 | Action의 칸별 시간을 바꾼다 | 그 Action으로 볼 때만 속도가 바뀐다. Clip만 고르면 기본 속도 그대로다 | |
| 4 | 같은 Clip에 Action을 하나 더 만들어 배속을 2로 둔다 | 두 Action을 번갈아 고르면 같은 그림이 다른 속도로 재생된다 | |
| 5 | Action의 미리보기 Clip을 칸 수가 다른 Clip으로 바꾼다 | 빨간 글씨 + `(!)`, 재생하지 않는다 | |
| 6 | Clip의 나열을 고쳐 칸 수를 바꾼다 | 그 Clip을 미리보기로 쓰던 Action에 5번과 같은 표시가 뜬다. Action 값은 지워지지 않는다 | |
| 7 | 저장하고 다시 연다 | Clip, Action, 미리보기 짝이 그대로다 | |
| 8 | 저장하지 않고 탭을 닫는다 | 저장 확인 창이 뜬다 | |
| 9 | Clip, Action 각각 추가, 수정, 삭제 후 Undo, Redo | 한 단계씩 되돌아가고 다시 적용된다 | |
