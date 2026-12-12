#include "pch.h"
#include <cassert>
#include "Conditions.h"

namespace
{
	USING(Shared)

	bool HpBelow(const SELECT_CONTEXT& tCtx, float fParam) { return tCtx.fHPRatio < fParam; }
	bool HpAbove(const SELECT_CONTEXT& tCtx, float fParam) { return tCtx.fHPRatio >= fParam; }
	bool Near(const SELECT_CONTEXT& tCtx, float fParam) { return tCtx.fNearestPlayerDist < fParam; }
	bool Far(const SELECT_CONTEXT& tCtx, float fParam) { return tCtx.fNearestPlayerDist >= fParam; }
}

NS_BEGIN(Shared)

void Register_DefaultConditions(CConditionRegistry& tRegistry)
{
	[[maybe_unused]] bool isOk{ true };
	isOk = tRegistry.Register("HpBelow", HpBelow);			assert(isOk && "HpBelow 중복 등록");
	isOk = tRegistry.Register("HpAbove", HpAbove);			assert(isOk && "HpAbove 중복 등록");
	isOk = tRegistry.Register("Near", Near);				assert(isOk && "Near 중복 등록");
	isOk = tRegistry.Register("Far", Far);					assert(isOk && "Far 중복 등록");
}

NS_END