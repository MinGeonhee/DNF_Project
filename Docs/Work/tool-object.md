# 작업: tool-object

- 브랜치: `bj/feature/tool-object` (`bj/develop`에서)
- 목표: Tool 공용 객체 `CToolObject`를 만들고, Character 탭만 이것을 쓰게 한다. 객체는 빈 껍데기이고, 탭이 필요한 컴포넌트를 붙여 쓴다 (상속으로 탭별 객체를 늘리지 않는다).
- 관련 문서: `Docs/Tool/TOOL.md` 2절, 4절, `Docs/Engine/ENGINE.md`, `DNF_Engine/Public/CGameObject.h`
- **범위 제한 (2026-12-10 사용자)**: 캐릭터 쪽만 한다. 다른 탭과 그쪽 코드는 건드리지 않는다.

## 진행 상태

| 단계 | 내용 | 상태 |
|---|---|---|
| 1 | `CToolObject` 추가 (빌드 통과) | 대기 |
| 2 | Character 탭이 `CToolObject` 하나를 만들어 들고 있음 (화면 변화 없음) | 대기 |
| 3 | 엔진 `CAvatar`로 그리기 교체 | 대기. 선행 조건 4개 중 3개 반영됨 (아래 표, 2026-12-18 확인) |
| 4 | 문서 갱신 | 대기 |

단계마다 멈추고 보고한다 (CLAUDE.md 5절).

## 왜 하는가

- 기존 문제: 같은 일(아바타 레이어를 순서대로 겹쳐 그리기)을 게임과 Tool이 따로 구현하고 있다. 게임은 엔진 `CAvatar` + `CCharacter::Render`, Tool Character 탭은 `CAnimSpriteSet` 목록 + `CCharacterTool::Render_World`. 게임 쪽 그리기가 바뀌면 Tool 화면이 조용히 달라진다.
- 바꾸는 방법: Tool이 게임과 같은 컴포넌트를 붙여 쓴다. 그 컴포넌트를 붙일 주인으로 `CToolObject` 하나를 둔다.
- 개선되는 것: Tool에서 보이는 것이 게임에서 보이는 것과 같다. 탭이 늘어도 객체 클래스가 늘지 않는다.

## 건드리는 것, 건드리지 않는 것

| | 파일 |
|---|---|
| 새로 만듦 | `CToolObject.h/.cpp` |
| 고침 | `CCharacterTool.h/.cpp` |
| 등록 (승인 필요) | `DNF_Tool.vcxproj`, `DNF_Tool.vcxproj.filters`에 1쌍 |
| **건드리지 않음** | `CAnimTool`, `CPackTool`, `CToolCharacter`, `CAnimSpriteComponent`, `CAnimSpriteSet`, `CToolSpriteRenderer`, `CToolShell`, 그 밖의 탭 |

- `CAnimSpriteSet`은 Animation 탭도 쓴다. Character 탭이 더 이상 안 쓰게 되더라도 클래스는 고치거나 지우지 않는다.
- `CToolCharacter`(Animation 탭 전용)는 그대로 둔다. 한동안 `CToolObject`와 `CToolCharacter`가 서로 모르는 채로 같이 있다.

## 설계

### CToolObject

- `Engine::CGameObject` 상속. 이름과 Transform은 `CGameObject`가 이미 준다. 자기 데이터는 없다.
- `CGameObject`가 추상이라 채워야 하는 것: `Clone`(PURE), `Add_ColliderGroup`(PURE, 빈 구현), `Create`, `Free`.
- 공개 함수 하나: 컴포넌트 붙이기.
  - 이유: 엔진 `CGameObject::Add_Component`가 `protected`다 (`CGameObject.h` 91번 줄 근처). 탭이 밖에서 붙이려면 창구가 필요하다.
  - 모양: `template <typename T> HRESULT Attach_Component(uint32 iFindSceneID, const wstring& wstrProtoName, const wstring& wstrComName, void* pArg)`가 안에서 `Add_Component<T>`를 부른다. (확인 필요: `Add_Component`가 템플릿인지, 인자 순서. `CToolCharacter.cpp` 45번 줄의 호출 `Add_Component<CAnimSpriteComponent>(GLOBAL, 키, 이름, nullptr)`을 그대로 따른다)
  - 꺼내기는 `CGameObject::Get_Component<T>()`가 이미 `public`이라 추가하지 않는다.
- 원형 등록과 생성: `CToolCharacter`의 `Register_Prototypes` / `Spawn`과 같은 모양으로 둔다.
  - 원형 키: `Tool_Proto_GameObject_Object`. `PrototypeManager`는 전역이고 해제 API가 없어 기존 `Tool_Anim_...` 키와 겹치면 안 된다 (TOOL.md 4절).
  - 이미 등록돼 있으면 엔진이 받지 않고 넘긴 원형을 해제하지 않는다 → 툴이 해제한다 (TOOL.md 6절, `CToolCharacter.cpp`의 `Add_GlobalPrototype` 참고). 나중에 다른 탭도 쓰게 되면 두 번 등록될 수 있으므로, "이미 있으면 성공으로 본다"로 처리한다.
- 그리기: `CToolObject`는 그리지 않는다. 그리기는 붙인 컴포넌트가 맡는다 (3단계).
- 소유: `Spawn` 반환값은 부른 탭이 소유하고 `Free`에서 `Safe_Release`. 엔진 씬 / 레이어에 넣지 않는다 (`CToolCharacter`와 같은 방식, TOOL.md 4절 임시 구조).

### Character 탭

- 2단계: `Initialize`에서 원형 등록 후 `CToolObject` 하나를 만든다. `Free`에서 해제. 그리기(`Render_World`)는 지금 코드 그대로 둔다.
- 3단계: `Add_Avatar` / `Remove_Avatar` / `Swap_Avatars` / `Apply_PivotOffset`이 `m_vecSpriteSets` 대신 객체에 붙인 엔진 `CAvatar`를 고친다. `Render_World`는 캔버스 테두리, 십자만 그리고 레이어 그리기는 컴포넌트에 맡긴다.

## 단계별

### 1단계: CToolObject 추가

- 파일: `CToolObject.h/.cpp` (필터는 `CToolCharacter`가 있는 곳과 같은 자리. 공용이므로 Anim 전용 필터가 아니라 툴 공용 필터에 둔다. 확인 필요: 기존 필터 이름)
- vcxproj / filters 등록 1쌍 (승인 필요).
- 끝나는 기준: Release, Debug 빌드 통과. 아직 아무도 쓰지 않는다.

### 2단계: Character 탭에 연결

- 파일: `CCharacterTool.h/.cpp`.
- 끝나는 기준: 빌드 통과, Character 탭이 전과 똑같이 보인다. Animation, Packer 탭도 전과 같다. 툴을 끌 때 누수 보고가 없다 (Debug 출력 창).

### 3단계: 엔진 CAvatar로 그리기 교체

선행 조건 (엔진, Client. 사용자가 반영하거나 별도 승인):

| 항목 | 상태 | 내용 |
|---|---|---|
| `CAvatar`를 엔진으로 | 반영됨 | `DNF_Engine/Public/CAvatar.h` |
| 부위 enum을 엔진으로 | 반영됨 | `Engine_Enum.h`의 `AVATAR_TYPE` (부위 10개) |
| 그리기를 컴포넌트로 | **아직** | 지금 그리는 반복문이 `CCharacter::Render`에 있다. `CAvatar`(또는 그리기 전용 컴포넌트)가 "프레임 번호 + 월드 행렬"을 받아 그리게 한다. 이게 없으면 Tool이 같은 반복문을 또 써야 한다 |
| 레이어별 피벗 보정 | 반영됨 | `CAvatarParts`가 보정 값을 갖고, 그릴 때 `CSpriteSheet::Get_FrameWorld`의 `vPivot`으로 넘긴다 |

Tool 쪽 작업:

- 부위 이름 ↔ enum 변환은 엔진 `EnumUtils::AVATAR_TYPE_String_To_Enum`, `AVATAR_TYPE_Enum_To_String`을 쓴다.
- 시트 원형 이름: `sprite.json` 파일 이름을 그대로 키로 쓴다 (`ik_pants0000a`). 리소스 키는 전역이라 `Tool_Character_` 접두사를 붙인다.
- Tool 화면은 백버퍼를 텍스처로 복사해 보여 준다 (TOOL.md 5절). 엔진 컴포넌트가 엔진 셰이더로 그려도 Scene 창에 나온다. 다만 지금 Character 탭은 `CToolSpriteRenderer`의 확대, 이동(`Begin(오프셋, 줌)`)을 쓰고 있어, 엔진 쪽 그리기에 같은 뷰 변환을 어떻게 줄지 정해야 한다 (미결 질문 1).

### 4단계: 문서

- `TOOL.md` 2절(공용 구조)에 `CToolObject` 추가, 4절 임시 구조 설명 갱신.
- 엔진 요청이 반영되면 `TOOL.md` 7절 표 갱신.

## 사용자 확인 목록

| 단계 | 조작 | 기대 결과 |
|---|---|---|
| 1 | Release, Debug 빌드 | 통과 |
| 2 | Character 탭에서 `Imperialknight.character.json` 열기 | 전과 같은 모습으로 겹쳐 보인다 |
| 2 | Animation, Packer 탭을 차례로 열어 평소 하던 조작 | 전과 같다 |
| 2 | 툴 종료 | Debug 출력 창에 누수 보고 없음 |
| 3 | Character 탭에서 레이어 순서를 위 / 아래로 바꾸기 | 겹치는 순서가 바로 바뀐다 |
| 3 | 한 레이어의 피벗 칸을 드래그 | 그 레이어만 움직인다 |
| 3 | 같은 `character.json`을 Client에서 띄운 화면과 비교 | 같은 모습 |

## 미결 질문

1. 3단계에서 Character 탭의 확대, 이동을 엔진 그리기에 어떻게 전달할 것인가. 후보: (가) `CToolObject`의 Transform에 크기와 위치로 넣는다, (나) 캔버스 행렬(`Set_GPU_Canvas`)을 탭이 바꾼다. 점 샘플링(확대 시 선명)은 지금 툴 셰이더만 지원한다.
2. `CToolObject`의 필터 위치. Anim 전용이 아니라 공용 자리에 둔다.
3. Animation 탭을 `CToolObject`로 옮기는 시점. 재생기가 둘(엔진 `CSpriteAnimation`, Tool `CAnimPlayer`)이라 `anim.json` 형식이 정해진 뒤로 미룬다 (CLAUDE.md 13절). 이 작업 범위가 아니다.

## 결정 기록

- 2026-12-10: Tool 객체는 `CToolObject` 하나 + 컴포넌트 조합으로 간다. 탭별 객체를 상속으로 늘리지 않는다. 탭 고유 동작이 필요한 객체가 생기면 그때 `CToolObject`를 상속한다.
- 2026-12-10: `CCharacter`는 Client에 둔다 (플레이 전용 필드: 직업, 렌더 그룹, 콜라이더). 엔진으로 올리는 것은 `CAvatar`와 `CHARACTER_AVATAR_TYPE`. → 2026-12-11 커밋 `621dd3c`에서 `CCharacter`도 엔진으로 올라가 이 결정은 지난 것이다. 3단계를 시작하기 전에 `CToolObject`가 여전히 필요한지 다시 본다 (Tool이 `CCharacter`를 직접 쓸 수 있는지 확인 필요).
- 2026-12-10: DNF_Engine은 던파 전용 엔진으로 본다. 올리는 기준은 "Tool도 필요한가".
