# DNF_Engine 구조

> 이 문서는 코드를 근거로 쓴다. 코드로 확인하지 못한 내용은 `(확인 필요)` 로 표시한다.
> 엔진 구조를 바꾸는 작업은 같은 작업 안에서 이 문서도 고친다.
> 마지막 검수: (날짜 / 검수자)

## 1. 한눈에 보기

- 엔진은 DLL이고, 외부(Client/Tool)에는 `CGameManager` 싱글톤이 유일한 창구다.
- (프레임 흐름 한 줄 요약: Pre_Update → Update → Late_Update → Add_RenderGroup → Draw → EndFrame … 확인 후 작성)

```
(소유 관계 그림: CGameManager → 각 매니저 → 그 매니저가 가진 객체)
```

## 2. 초기화와 프레임 흐름

### 초기화 (`CGameManager::Initialize_Engine`)
| 순서 | 생성하는 것 | 필요한 입력 (`Engine_Desc` 필드) | 비고 |
|---|---|---|---|
| 1 | | | |

### 한 프레임
| 단계 | 함수 | 하는 일 |
|---|---|---|
| | `Pre_Update_Engine` | |
| | `Update_Engine` | |
| | `Late_Update_Engine` | |
| | `Add_RenderGroup` | |
| | `Draw` | |
| | `EndFrame` | |

### 종료 (`Release_Manager`)
- 해제 순서와 이유:

## 3. 매니저

매니저마다 아래 형식으로 쓴다.

```
### CXxxManager
- 역할: 한 줄
- 소유: 무엇을 가지고 있나 (컨테이너와 키)
- 생성/해제 시점:
- 외부 API: CGameManager 의 어떤 함수로 노출되나
- 의존: 다른 매니저 중 무엇을 쓰나
- 주의: 스레드, 호출 순서, 알려진 제약
```

대상 (CGameManager 가 가진 것):
- 시간: `CTimeManger`
- 그래픽: `CGraphicDevice`, `CPipeLine`, `CRenderManager`, `CRenderTargetManager`, `CRenderStateManager`, `CScreenShotManager`
- 리소스: `CResourceManager`, `CPrototypeManager`, `CFontManager`
- 씬, 객체: `CSceneManager`, `CGameObjectManager`, `CPlayerManager`, `CUIManager`
- 카메라, 조명: `CCameraManager`, `CLightManager`
- 입력, 충돌, 이동: `CInputManager`, `CCollisionManager`, `CCellManager`
- 기타: `CNetworkManager`, `CSoundManager`, `CEventBus`, `CImGuiManager`(_DEBUG 전용)

## 4. 객체와 컴포넌트

관련 문서:
- `Docs/Engine/STATE.md` : State 패턴 (`CState`, `CStateMachine`, `CCharacterState`) 구조와 쓰는 법
- `Docs/FORMAT.md` : 아래 파일 읽기 클래스가 다루는 json 형식
- `Docs/Engine/NAMING.md` : 클래스 안 Desc 구조체 네이밍 규칙 (`Proto_Desc` / `Clone_Desc` / `Make_Desc`)

### 기반
- `CBase` — 참조 카운트, `Create()/Free()` 규칙:
- `CGameObject`, `CContainerObject`, `CPartObject`, `CLayer`, `CScene` — 관계와 생명주기:
- `CComponent` — 붙이는 방법, 업데이트 순서:

### 컴포넌트, 리소스
| 분류 | 클래스 | 역할 |
|---|---|---|
| 변환 | `CTransform`, `CUITransform` | |
| 렌더 | `CShader`, `CMaterial`, `CTexture`, `CModel`, `CMesh`, `CBone`, `CAnimation`, `CChannel` | |
| 버퍼 | `CVIBuffer` 와 파생(Rect, Terrain, Cell, Mesh, Particle, ColliderBox) | |
| 렌더 상태 | `CBlendState`, `CDepthstencilState`, `CRasterizerState`, `CSamplerState`, `CInputLayout`, `CRenderTarget` | |
| 충돌 | `CCollider`(Box, Sphere), `CBounding`(AABB, OBB, Sphere) | |
| 카메라, 조명 | `CCameraComponent`, `CCameraObjectBase`, `CDefaultCameraObject`, `CUICameraObject`, `CLight` | |
| 이동 | `CNavigation`, `CCell` | |
| UI | `CUIObject`, `CUILayer`, `CUIComponent`, `CUI_Image`, `CUI_Quad`, `CUI_Text`, `CUI_Animation`, `CCanvas`, `CScreenFadeUI` | |
| 2D 스프라이트 | `CSpriteSheet`, `CClip`, `CAction` (리소스), `CSpriteAnimation` (컴포넌트) | 시트 = 프레임 번호 → 그릴 영역, Clip = 프레임 나열, Action = 재생 속도. 재생기는 지금 그릴 프레임 번호만 알려 주고 그리지 않는다 |
| 캐릭터 | `CCharacter` (객체), `CAvatar`, `CMovement` (컴포넌트), `CAvatarParts` | 캐릭터가 아바타의 파츠를 깊이 순서로 그린다. `CMovement`는 바닥 위 속도와 높이, 중력. 자세한 내용은 `STATE.md` 3-1절 |
| 파일 읽기, 쓰기 | `CCharacterFile`, `CClipFile`, `CActionFile` | json 형식을 아는 곳은 여기뿐이다. 값만 돌려주고 리소스 등록은 부른 쪽이 한다 |
| 상태 | `CStateMachine`, `CState`, `CCharacterState` | 상태 머신. 자세한 내용은 `STATE.md` |
| 유틸 | `CFile`, `CFileFunction`, `CJsonFunction`, `CFloder`, `CCalulator`, `DebugDraw`, `EnumUtils` | |
| 디버그 UI | `CImGuiFuntion`, `CImGuiWindow`, `Button`, `Slider_Float`, `EnumRadioButton`, `*InfoWindow` | |

## 5. 렌더링

- 디퍼드 경로: 렌더 그룹 종류, 각 그룹이 그리는 순서, 사용하는 렌더 타깃:
- 셰이더: `.hlsl` 위치, 빌드 방식(FxCompile → `.cso`), `CShader` 로 패스, 변수 바인딩하는 법:
- 2D 쿼드 하나를 화면에 그리기까지 거치는 클래스와 호출:

## 6. 외부(Client/Tool)에서 쓰는 법

- 초기화 최소 코드:
- 씬 등록과 전환:
- 리소스/프로토타입 등록과 복제:
- 엔진 헤더를 고친 뒤 반영 순서 (엔진 빌드 → `UpdateLib.bat` → Client/Tool 빌드):

## 7. 알려진 문제와 개선 후보

- 빌드: `Engine_Define.h`(json, DirectXTK, Fx11, STL 전부)를 PCH로 쓴다 (`/MP` 켜짐). 이 헤더를 고치면 엔진 전체를 다시 빌드한다.
- C++ 표준: Debug는 C++20, **Release는 아직 C++17**이다 (`DNF_Engine.vcxproj`). 규약(CLAUDE.md 9절)은 C++20.
- 인코딩: 소스 다수가 아직 UTF-8이 아니다 (예: `CState.h`, `CStateMachine.h`, `CSpriteAnimation.h`). 고치기 전에 CLAUDE.md 7절을 따른다.
- `CGameManager.h` 를 40여 개 파일이 include → 매니저 헤더 수정 시 재컴파일 범위가 큼.
- `CGraphicDevice`, `CRenderTarget` 비공개 → 툴이 엔진 렌더 경로를 쓰려면 파사드 추가 필요.
- `Initialize_Engine` 이 모든 매니저를 한꺼번에 생성 → 툴처럼 일부만 필요한 경우 선택 불가.
