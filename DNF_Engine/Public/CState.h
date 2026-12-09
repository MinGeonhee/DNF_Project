#pragma once
#include "CBase.h"
#include "CStateMachine.h"

NS_BEGIN(Engine)

/* 혹시 StateMachine을 가진 GameObject를 사용해야할 경우 pStateMachine->Owner() 호출 */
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

	/* 복사 방지 */
	CState(const CState& tCopy) = delete;
	CState& operator=(const CState& tCopy) = delete;
public:
	virtual HRESULT Enter(CStateMachine* pMyStateMachine)	PURE;	/* 해당 State 진입시 불릴 함수 */
	virtual HRESULT Exit(CStateMachine* pMyStateMachine)	PURE;	/* 해당 State 탈출시 불릴 함수 */

	virtual HRESULT	Pre_Update(CStateMachine* pMyStateMachine,	float DT)	{ return S_OK; }
	virtual HRESULT	Update(CStateMachine* pMyStateMachine,		float DT)	{ return S_OK; }
	virtual HRESULT	Late_Update(CStateMachine* pMyStateMachine,	float DT)	{ return S_OK; }
public:
	HRESULT			Request_ChangeState(CStateMachine* pMyStateMachine, const CStateMachine::CHANGE_DESC& tChangeDesc);
public:
	bool			Get_IsCanChangeSameState() const	{ return m_isCanChangeSameState; }
private:
	const bool		m_isCanChangeSameState;		/* State는 공유되므로 생성 이후 변경 불가 */
public:
	virtual	void	Free() override;
};

NS_END
