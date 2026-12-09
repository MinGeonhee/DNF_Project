# State 패턴 (CState, CStateMachine)

> 이 문서는 코드를 근거로 쓴다. 코드로 확인하지 못한 내용은 `(확인 필요)` 로 표시한다.
> State 구조를 바꾸는 작업은 같은 작업 안에서 이 문서도 고친다.
> 근거 파일: `DNF_Engine/Public/CState.h`, `CStateMachine.h`, `DNF_Engine/Private/CState.cpp`, `CStateMachine.cpp`
> 마지막 검수: 2026-12-09

## 1. 한눈에 보기

- 캐릭터, 보스처럼 "지금 무슨 행동 중인가"에 따라 로직이 갈리는 객체가 공용으로 쓰는 상태 머신이다.
- 클래스는 둘이다. `CStateMachine`(컴포넌트)이 현재 상태 번호와 전환을 맡고, `CState`가 상태 하나의 로직을 맡는다.
- **State 객체는 프로토타입이 만든 것 하나를 모든 클론이 공유한다.** 그래서 State는 자기 멤버에 캐릭터별 값을 둘 수 없고, 호출될 때마다 머신을 인자로 받는다.

```
프로토타입 CStateMachine ── m_umapState ──► CState_Idle, CState_Walk ... (객체 하나씩)
        │ Clone                                      ▲           ▲
        ├─► 클론 A (m_iCurState = Idle) ─────────────┘           │
        └─► 클론 B (m_iCurState = Walk) ─────────────────────────┘
```

| | 어디에 있나 | 공유 여부 |
|---|---|---|
| 상태 로직 (`CState` 파생) | 프로토타입이 받은 객체 하나 | 모든 클론이 공유 |
| 현재 상태 번호, 전환 요청 큐 | `CStateMachine` 클론 | 클론마다 따로 |
| 콤보 카운트, 타이머 등 개인 값 | 소유 객체(캐릭터) 또는 머신 클론 | 클론마다 따로 |

## 2. CState

상태 하나. `CBase`를 상속하고 복사는 금지되어 있다.

| 함수 | 불리는 시점 | 비고 |
|---|---|---|
| `Enter(pMachine)` | 이 상태로 전환된 직후 한 번 | 순수 가상 |
| `Exit(pMachine)` | 다른 상태로 나가기 직전 한 번 | 순수 가상 |
| `Pre_Update(pMachine, DT)` | 머신의 `Pre_Update` | 기본 구현은 아무것도 안 함 |
| `Update(pMachine, DT)` | 머신의 `Update` | 기본 구현은 아무것도 안 함 |
| `Late_Update(pMachine, DT)` | 머신의 `Late_Update` | 기본 구현은 아무것도 안 함 |
| `Request_ChangeState(pMachine, tChangeDesc)` | 상태 안에서 전환을 요청할 때 | 머신의 `Request_ChangeState`를 대신 불러 준다 |

- 모든 함수가 `CStateMachine*`을 받는 이유: 상태 객체가 공유되므로, 받은 인자 말고는 "방금 나를 부른 게 누구인지" 알 방법이 없다.
- 소유 객체가 필요하면 `pMachine->Get_Owner()`로 얻는다. 반환형이 `CBase*`이므로 쓰는 쪽에서 캐스팅한다.
- `Enter` / `Exit` / `Update` 계열은 `HRESULT`를 반환하지만 머신은 이 값을 확인하지 않는다.

### 생성 인자 (`CState::MAKE_DESC`)

| 필드 | 뜻 |
|---|---|
| `isCanChangeSameState` | 지금 상태와 같은 상태로 다시 전환하는 것을 허용할지. 기본 `false` |

- `CState`에는 기본 생성자가 없다. 파생 상태는 생성자에서 `CState(MAKE_DESC{ ... })`를 넘겨야 컴파일된다.
- 이 값은 `const` 멤버라 생성 후에는 바꿀 수 없다. 상태가 공유되므로 중간에 바꾸면 그 상태를 쓰는 모든 객체에 한꺼번에 적용되기 때문이다.

## 3. CStateMachine

`CComponent`. 프로토타입에 State를 모아 두고, 클론은 그것을 공유하면서 자기 현재 상태만 따로 가진다.

### Desc

| Desc | 필드 | 뜻 |
|---|---|---|
| `PROTO_DESC` | `vector<pair<CState*, uint32>> vecStateData` | 이 머신이 쓸 State와 키 목록 |
| `CLONE_DESC` | `uint32 iStartState` | 시작 상태 키 |
| `CHANGE_DESC` | `uint32 iChangState` | 전환할 상태 키 |

- 상태 키는 `uint32`다. 엔진은 Client의 enum을 모르므로, Client가 자기 enum을 `uint32`로 바꿔서 넘긴다.
- `NONE_STATE`(`UINT32_MAX`)는 "현재 상태 없음"을 뜻하는 내부 값이다. 상태 키로 쓰지 않는다.

### 소유권과 해제

| 시점 | 동작 |
|---|---|
| `Proto_Initialize` | `vecStateData`의 State를 맵에 넣는다. `AddRef`를 하지 않는다. **넘긴 쪽의 참조를 머신이 넘겨받는다** (넘긴 뒤 따로 `Release`하지 않는다) |
| 복사 생성자 (Clone) | 맵을 그대로 복사하고 State마다 `AddRef` |
| `Free` | 맵의 State를 전부 `Release` |

- `Proto_Initialize`는 인자가 `nullptr`이면 `E_FAIL`이다. `Create`의 기본 인자가 `nullptr`이지만 Desc 없이 만들 수는 없다.
- 같은 키가 두 번 들어오면 메시지 박스를 띄우고 `E_FAIL`이다. 이때 아직 맵에 못 들어간 State(실패한 것과 그 뒤 순서)는 해제되지 않는다 (7절).
- `Clone_Initialize`도 인자가 `nullptr`이면 `E_FAIL`이다.

## 4. 상태 전환

전환은 즉시 일어나지 않는다. 요청을 쌓아 두고 다음 `Pre_Update` 맨 앞에서 처리한다.

```
Request_ChangeState(tDesc)          // 어디서든 호출. 큐에 넣기만 함
        │
        ▼  (다음 Pre_Update 시작)
Process_Change_State_Request()
   1. 큐가 비었으면 끝
   2. 마지막 요청 하나만 꺼내고 큐를 비움
   3. 등록되지 않은 키면 메시지 박스 + E_FAIL
   4. 지금 상태와 같은 키인데 isCanChangeSameState 가 false 면 메시지 박스 + E_FAIL
   5. 현재 상태가 있으면 Exit(this)
   6. m_iCurState 교체
   7. 새 상태 Enter(this)
```

- **순서는 Exit → 번호 교체 → Enter다.** 반대로 하면 새 상태가 `Enter`에서 세팅한 것을 이전 상태의 `Exit`가 뒷정리하면서 지운다. 번호를 `Enter` 전에 바꾸므로 `Enter` 안에서 본 현재 상태는 이미 새 상태다.
- 요청을 미루는 이유: `Enter`나 `Exit` 안에서 다시 전환을 요청해도 그 자리에서 재진입하지 않고 다음 프레임으로 넘어간다.
- 한 프레임에 여러 번 요청하면 **마지막 요청만** 적용된다. 우선순위가 필요해지면 이 부분을 바꿀 예정이다.
- `Update`나 `Late_Update`에서 요청한 전환은 다음 프레임 `Pre_Update`에 적용된다 (한 프레임 지연).
- 전환 처리가 `E_FAIL`이면 그 프레임의 `Pre_Update`는 현재 상태의 `Pre_Update`를 부르지 않고 끝난다.
- 시작 상태도 같은 경로를 탄다. `Clone_Initialize`가 `iStartState`를 요청으로 넣어 두고, 첫 `Pre_Update`에서 `Enter`가 불린다. 그 전까지 현재 상태는 `NONE_STATE`다.

## 5. 한 프레임

| 머신 함수 | 하는 일 |
|---|---|
| `Pre_Update(DT)` | 전환 요청 처리 → 현재 상태의 `Pre_Update(this, DT)` |
| `Update(DT)` | 현재 상태의 `Update(this, DT)` |
| `Late_Update(DT)` | 현재 상태의 `Late_Update(this, DT)` |

- 현재 상태가 `NONE_STATE`이면 아무것도 부르지 않는다.
- **머신은 자동으로 갱신되지 않는다.** `CGameObject`의 `Pre_Update / Update / Late_Update`는 컴포넌트를 돌리지 않으므로, 머신을 가진 객체가 자기 세 함수에서 머신의 세 함수를 직접 불러야 한다.

권장하는 역할 분담 (강제는 아니다):

| 상태 함수 | 넣을 것 |
|---|---|
| `Pre_Update` | 입력 / AI 판단, 전환 요청 |
| `Update` | 이동, 공격 판정 등 실제 로직 |
| `Late_Update` | 충돌 결과를 보고 반응 |

## 6. 쓰는 법

현재 코드에는 구체 State와 머신 프로토타입 등록이 아직 없다. 아래는 지금 인터페이스 기준의 사용 순서이고, 클래스 이름과 프로토타입 키는 예시다.

1. 상태 키 enum을 Client에 만든다.

```cpp
enum class CHARACTER_STATE { Idle, Walk, END };
```

2. `CState`를 상속해 상태를 만든다. 멤버 변수에 캐릭터별 값을 두지 않는다.

```cpp
class CState_Idle final : public CState
{
private:
	CState_Idle() : CState(MAKE_DESC{ false }) {}
	virtual ~CState_Idle() = default;
public:
	virtual HRESULT Enter(CStateMachine* pMyStateMachine) override;
	virtual HRESULT Exit(CStateMachine* pMyStateMachine) override;
	virtual HRESULT Pre_Update(CStateMachine* pMyStateMachine, float DT) override;
public:
	static CState_Idle* Create() { return new CState_Idle(); }
	virtual void Free() override { __super::Free(); }
};

HRESULT CState_Idle::Pre_Update(CStateMachine* pMyStateMachine, float DT)
{
	CCharacter* pOwner = static_cast<CCharacter*>(pMyStateMachine->Get_Owner());

	if (/* 이동 입력 */)
		Request_ChangeState(pMyStateMachine, { Cast_Uint(CHARACTER_STATE::Walk) });

	return S_OK;
}
```

3. 프로토타입을 만들 때 State를 모아서 넘긴다. 넘긴 State는 머신이 소유한다.

```cpp
CStateMachine::PROTO_DESC tDesc{};
tDesc.vecStateData = {
	{ CState_Idle::Create(), Cast_Uint(CHARACTER_STATE::Idle) },
	{ CState_Walk::Create(), Cast_Uint(CHARACTER_STATE::Walk) },
};
CStateMachine* pProto = CStateMachine::Create(pDevice, pContext, &tDesc);
/* PrototypeManager 에 COMPONENT 로 등록 */
```

4. 객체에서 컴포넌트로 붙이고, 시작 상태를 넘긴다.

```cpp
CStateMachine::CLONE_DESC tDesc{ Cast_Uint(CHARACTER_STATE::Idle) };
Add_Component<CStateMachine>(GLOBAL, L"Proto_Component_StateMachine_Character", L"Com_StateMachine", &tDesc);
```

5. 객체의 `Pre_Update / Update / Late_Update`에서 머신의 같은 함수를 부른다.

플레이어와 보스처럼 "누가 전환을 결정하느냐"가 다른 경우는 상태 클래스를 나눠서 처리한다 (입력을 읽는 `Idle`과 AI가 판단하는 `Idle`). 결정 주체가 없는 상태(피격, 사망)는 같은 클래스를 양쪽 머신 프로토타입에 넣어 재사용한다. 이동처럼 게임 규칙이 들어가는 함수는 엔진의 `CState`가 아니라 소유 객체(캐릭터)에 두고, 상태는 그것을 부르기만 한다.

## 7. 알려진 제약과 개선 후보

- `Proto_Initialize`에서 키 중복으로 실패하면 맵에 못 들어간 State가 해제되지 않는다. 코드 실수일 때만 생기는 에러 경로다.
- 전환 요청은 마지막 하나만 적용된다 (우선순위 없음).
- `Enter`로 데이터를 넘길 방법이 없다. `CHANGE_DESC`에는 상태 키만 있고 `Enter`는 머신만 받는다. 피격 방향처럼 전환 시 넘길 값이 생기면 확장이 필요하다.
- 직전 상태 번호, 상태 진입 후 경과 시간은 머신이 기록하지 않는다.
- State가 반환하는 `HRESULT`를 머신이 확인하지 않는다.
- `CState.h`의 주석은 소유 객체를 `pStateMachine->Owner()`로 얻는다고 쓰여 있으나 실제 함수는 `CComponent::Get_Owner()`다.
