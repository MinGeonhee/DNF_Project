#pragma once
#include <optional>
#include "SharedLib_Macro.h"

NS_BEGIN(Shared)

template<class TContext, class TStateId>
class IState
{
public:
	virtual ~IState() = default;

	virtual void                    Enter(TContext& tContext) = 0;

	// 전환이 필요하면 다음 상태 ID (요청만, 직접 바꾸지 않음)
	virtual std::optional<TStateId> Step(TContext& tContext) = 0;
	virtual void                    Exit(TContext& tContext) = 0;
};

NS_END