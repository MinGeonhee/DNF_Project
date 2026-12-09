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
- `Docs/Engine/STATE.md` : State 패턴 (`CState`, `CStateMachine`) 구조와 쓰는 법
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
| 2D 스프라이트 | `CSpriteAnimation` (AnimCore 로 교체 예정) | |
| 상태 | `CStateMachine`, `CState` | 상태 머신. 자세한 내용은 `STATE.md` |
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

- 빌드: 모든 `.cpp` 가 `Engine_Define.h`(json, DirectXTK, Fx11, STL 전부)를 include, PCH, `/MP` 없음.
- `CGameManager.h` 를 40개 파일이 include → 매니저 헤더 수정 시 재컴파일 범위가 큼.
- `CGraphicDevice`, `CRenderTarget` 비공개 → 툴이 엔진 렌더 경로를 쓰려면 파사드 추가 필요.
- `Initialize_Engine` 이 모든 매니저를 한꺼번에 생성 → 툴처럼 일부만 필요한 경우 선택 불가.
