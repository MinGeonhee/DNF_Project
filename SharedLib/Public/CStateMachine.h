#pragma once
/* 범용 상태 머신 (보스, 나중에 클라 캐릭터도 사용 가능)
   - 엔진 CStateMachine / CState와 대응
	   Enter / Exit       = 엔진과 같은 의미
	   Step               = 엔진 Update에 대응 (시뮬레이션은 업데이트 단계 하나)
	   상태 ID            = enum. 클라는 같은 enum 값을 엔진 상태 키(uint32)로 사용
	   isCanChangeSameState = 엔진과 같은 의미
   - 엔진과 일부러 다른 점
	   전환 시점  : 다음 프레임이 아니라 같은 Step 안에서 즉시 (서버 결정성, 0ms 액션)
	   상태 데이터 : 상태 객체를 공유하지 않음. 머신마다 상태 객체를 따로 가지므로 상태에 데이터를 둬도 됨
   - 이 파일은 보스를 모름. 템플릿 매개변수 외의 게임 타입을 include하지 않는다 */
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <cassert>
#include <unordered_map>
#include "IState.h"
#include "SharedLib_Macro.h"

NS_BEGIN(Shared)

template<class TContext, class TStateId>
class CStateMachine
{
public:
	using STATE = IState<TContext, TStateId>;
	using CHANGE_LISTENER = std::function<void(TStateId ePrev, TStateId eNext, TContext& tContext)>;

	static constexpr uint32_t MAX_CHAIN_PER_STEP = 4;   // 한 Step 안의 연쇄 전환 상한 (핑퐁 방지)

	struct STATE_DESC
	{
		bool isCanChangeSameState{ false };
	};
private:
	struct STATE_SLOT
	{
		std::unique_ptr<STATE>  pState;
		STATE_DESC              tDesc;
	};

	std::unordered_map<TStateId, STATE_SLOT>    m_umapStates;
	std::optional<TStateId>                     m_Current;
	std::optional<TStateId>                     m_PendingRequest;
	CHANGE_LISTENER                             m_Listener;
public:
	bool    Add_State(TStateId eId, std::unique_ptr<STATE> pState, const STATE_DESC& tDesc = {});   // 중복 ID면 false
	void    Set_ChangeListener(CHANGE_LISTENER Listener) {	// 전환마다 호출 (보스가 STATE_CHANGED 이벤트를 냄)
		m_Listener = std::move(Listener);
	}

	bool    Start(TStateId eId, TContext& tContext);            // 처음 상태로 Enter
	void    Stop(TContext& tContext);                           // 현재 상태 Exit 후 비움 (상위 상태의 Exit에서 사용)

	void    Request_Change(TStateId eNext);                 // 상태 밖(보스)에서의 전환 요청: 다음 Step 맨 앞에서 처리
	void    Step(TContext& tContext);

	std::optional<TStateId> Get_Current() const	{             // Start 전이면 없음
		return m_Current;
	}

private:
	bool    Change(TStateId eNext, TContext& tContext);         // 유일한 전환 지점
};

template<class TContext, class TStateId>
inline bool CStateMachine<TContext, TStateId>::Add_State(TStateId eId, std::unique_ptr<STATE> pState, const STATE_DESC& tDesc)
{
	if (pState == nullptr)
		return false;

	auto itr = m_umapStates.find(eId);
	if (itr != m_umapStates.end())
		return false;

	m_umapStates.emplace(eId, STATE_SLOT{ std::move(pState), tDesc });
	return true;
}

template<class TContext, class TStateId>
inline bool CStateMachine<TContext, TStateId>::Start(TStateId eId, TContext& tContext)
{
	if (m_Current.has_value())
		return false;

	auto itr = m_umapStates.find(eId);
	if (itr == m_umapStates.end())
	{
		assert(false && "CStateMachine::Start Failed, eId was invalid");
		return false;
	}

	m_Current.emplace(eId);
	itr->second.pState->Enter(tContext);
	return true;
}

template<class TContext, class TStateId>
inline void CStateMachine<TContext, TStateId>::Stop(TContext& tContext)
{
	if (m_Current.has_value() == false)
		return;

	m_umapStates[*m_Current].pState->Exit(tContext);
	m_Current.reset();
	m_PendingRequest.reset();
}

template<class TContext, class TStateId>
inline void CStateMachine<TContext, TStateId>::Request_Change(TStateId eNext)
{
	m_PendingRequest.emplace(eNext);
}

template<class TContext, class TStateId>
inline void CStateMachine<TContext, TStateId>::Step(TContext& tContext)
{
	if (m_Current.has_value() == false)
		return;

	// 상태밖에서 온 요청을 우선순위로
	if (m_PendingRequest.has_value())
	{
		TStateId request = *m_PendingRequest;
		m_PendingRequest.reset();
		Change(request, tContext);
	}

	// 현재 상태 진행, 같은 틱 연쇄
	uint32_t count{ 0 };
	while (true)
	{
		std::optional<TStateId> next = m_umapStates[*m_Current].pState->Step(tContext);
		if (next.has_value() == false)
			break;
		if (++count > MAX_CHAIN_PER_STEP)
		{
			assert(false && "CStateMachine::Step Failed, counted over");
			break;
		}

		// 같은 상태 재진입이 막혀서 무시? 반복 탈출
		if (Change(*next, tContext) == false)
			break;
	}
}

template<class TContext, class TStateId>
inline bool CStateMachine<TContext, TStateId>::Change(TStateId eNext, TContext& tContext)
{
	auto itr = m_umapStates.find(eNext);
	if (itr == m_umapStates.end())
	{
		assert(false && "CStateMachine::Change Failed, next state was invalid");
		return false;
	}

	// 같은상태 재진입이 불가능 하다면 무시
	if (m_Current == eNext && itr->second.tDesc.isCanChangeSameState == false)
		return false;

	TStateId prev = *m_Current;
	m_umapStates[*m_Current].pState->Exit(tContext);
	m_Current = eNext;
	m_umapStates[*m_Current].pState->Enter(tContext);

	if (m_Listener != nullptr)
		m_Listener(prev, *m_Current, tContext);

	return true;
}

NS_END