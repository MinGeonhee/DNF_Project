# 작업: tool-sheet-pivot (툴 쪽 따라가기)

- 원인: 엔진 `CSpriteSheet`에서 피벗 보정(`m_vPivotOffset`, `Set_PivotOffset`, `Get_PivotOffset`)을 뺐다 (2026-12-12, 사용자 결정). 시트는 같이 읽는 리소스라 캐릭터나 파츠마다 다른 값을 들면 안 되기 때문이다. 보정은 그리는 쪽(엔진은 `CAvatarParts`, 툴은 `CAnimSpriteSet`)이 들고 `Get_FrameWorld`에 넘긴다.
- 바뀐 엔진 API: `Float4x4 Get_FrameWorld(const SPRITE_FRAME& tFrame, const Float4x4& matWorld, const Float2& vPivot) const`
  - 조각은 `vOffset - vPivot` 위치에 그려진다. `vPivot`은 `vOffset`과 같은 좌표계(픽셀).
- 현재 상태: **반영 완료 (2026-12-12).** 아래 "고칠 곳" 표대로 `CAnimSpriteSet` 한 쌍을 고쳤고 Debug, Release 빌드가 통과한다. 화면 확인은 남았다. 고치기 전의 오류는 아래 두 줄이었다.
  - `CAnimSpriteSet.cpp(206)`: `'Set_PivotOffset': 'Engine::CSpriteSheet'의 멤버가 아닙니다`
  - `CAnimSpriteSet.cpp(225)`: `'Get_FrameWorld': 함수는 2개의 인수를 사용하지 않습니다`
- 2026-12-18 `done/`으로 옮김. 코드는 커밋 `2716eee`에 반영됨. 아래 확인 목록은 아직 사용자 확인 전이다.
- 관련 문서: `Docs/FORMAT.md` 3절 (`pivot`, `pivotOffset`)

## 고칠 곳 (최소, 동작은 지금과 같음)

| 파일 | 줄 | 지금 | 바꿀 것 |
|---|---|---|---|
| `DNF_Tool/Private/CAnimSpriteSet.cpp` | 205~206 | `if (nullptr != m_pSheet) m_pSheet->Set_PivotOffset(...)` | 두 줄 삭제. 값은 이미 `m_iPivotOffsetX/Y`에 저장된다 |
| `DNF_Tool/Private/CAnimSpriteSet.cpp` | 225 | `m_pSheet->Get_FrameWorld(*pFrame, matOwner)` | `m_pSheet->Get_FrameWorld(*pFrame, matOwner, Float2(static_cast<float>(m_iPivotOffsetX), static_cast<float>(m_iPivotOffsetY)))` |
| `DNF_Tool/Private/CAnimSpriteSet.cpp` | 180 | `Set_PivotOffset(...)  // 새 시트는 보정이 0이라 다시 넣는다` | 주석만 정리 (시트에 넣지 않으므로 다시 넣을 필요 없음). 줄은 남겨도 무해 |
| `DNF_Tool/Public/CAnimSpriteSet.h` | 37 | 주석 "엔진 CSpriteSheet::Set_PivotOffset에 넣는 값" | "그릴 때 Get_FrameWorld의 vPivot으로 넘기는 값"으로 |

왜 결과가 같은가: 툴은 시트를 만들 때 `vOffset = origin - sprite.json pivot`으로 굽고(`CAnimSpriteSet.cpp:162`), 보정값으로 `캐릭터 pivot - sprite.json pivot + pivotOffset`을 넣는다 (`CCharacterTool.cpp:590`, `CAnimTool.cpp:749`). 그 보정값을 `vPivot`으로 넘기면 `vOffset - vPivot = origin - (캐릭터 pivot + pivotOffset)`으로 엔진, 클라와 같은 위치가 된다.

## 건드리지 않는 것

| 파일 | 이유 |
|---|---|
| `CCharacterTool.cpp`, `CAnimTool.cpp` | `CAnimSpriteSet::Set_PivotOffset`(툴 자체 함수)만 부른다. 엔진 함수를 직접 부르지 않음 |
| `CToolSpriteRenderer.cpp` | `TOOL_SPRITE_DRAW::matWorld`를 그대로 쓴다 |

## 나중에 정리할 수 있는 것 (선택)

- 클라처럼 `vOffset`을 `origin` 그대로 두고 `vPivot = 캐릭터 pivot + pivotOffset`을 넘기면 `Get_FilePivotX/Y`를 쓰는 차이 계산이 없어진다. 동작이 같으므로 급하지 않다 (확인 필요: Animation 탭 단독 미리보기는 캐릭터 pivot이 없어 sprite.json pivot을 써야 함).

## 사용자 확인 목록

- [ ] 툴 수정 후 Character 탭: 레이어 피벗 드래그, 되돌리기 버튼이 전과 같이 움직이는지
- [ ] Animation 탭: 캐릭터를 불러왔을 때 레이어 위치가 전과 같은지
