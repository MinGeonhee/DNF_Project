#pragma once
#include "CBase.h"
#include "CStateMachine.h"

NS_BEGIN(Engine)

/* 혹시 StateMachine을 가진 GameObject를 사용해야할 경우 pMyStateMachine->Get_Owner() 호출 */
class ENGINE_DLL CState abstract : public CBase
{
public:
	/* State 생성시 반드시 넘겨야 하는 정보. 파생 State 생성자에서 부모 생성자로 전달 */
	typedef struct Make_Desc
	{
		bool isCanChangeSameState{ false };		/* 같은 State로 다시 진입할 수 있는지 */
	}MAKE_DESC;
protected:
	explicit CState(const MAKE_DESC& tMakeDesc) : CBase(), m_isCanChangeSameState{ tMakeDesc.isCanChangeSameState } {}
	virtual ~CState() = default;

	/* 복사는 Clone() 으로만. 참조 카운트는 복사하지 않고 새로 시작 */
	CState(const CState& tCopy) : CBase(), m_isCanChangeSameState{ tCopy.m_isCanChangeSameState } {}
	CState& operator=(const CState& tCopy) = delete;
public:
	virtual HRESULT Enter(CStateMachine* pMyStateMachine)	PURE;	/* 해당 State 진입시 불릴 함수 */
	virtual HRESULT Exit(CStateMachine* pMyStateMachine)	PURE;	/* 해당 State 탈출시 불릴 함수 */

	virtual HRESULT	Pre_Update(CStateMachine* pMyStateMachine,	float DT)	{ return S_OK; }
	virtual HRESULT	Update(CStateMachine* pMyStateMachine,		float DT)	{ return S_OK; }
	virtual HRESULT	Late_Update(CStateMachine* pMyStateMachine,	float DT)	{ return S_OK; }
public:
	/* StateMachine 이 Clone 될 때 불림. 파생 State 는 자기 자신을 복사 생성해서 반환 */
	virtual CState*	Clone() PURE;
public:
	HRESULT			Request_ChangeState(CStateMachine* pMyStateMachine, const CStateMachine::CHANGE_DESC& tChangeDesc);
public:
	bool			Get_IsCanChangeSameState() const	{ return m_isCanChangeSameState; }
private:
	const bool		m_isCanChangeSameState;		/* 생성 이후 변경 불가 */
public:
	virtual	void	Free() override;
};

NS_END
