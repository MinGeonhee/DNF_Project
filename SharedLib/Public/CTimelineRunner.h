#pragma once
#include "PatternData.h"

NS_BEGIN(Shared)

class CTimelineRunner
{
private:
	const COMPILED_PATTERN* m_pPattern{ nullptr };
	uint32_t m_iStartTick{ 0 };
	uint32_t m_iDelayTicks{ 0 };	// WAIT_RANDOM_ACTION으로 늦춘 만큼. 뒤의 액션과 패턴 끝이 모두 밀림
	size_t m_iCursor{ 0 };
public:
	void Start(const COMPILED_PATTERN* pPattern, uint32_t iNowTick);
	void Stop();

	// 시각이 지난 액션을 vecOut에 담음(호출자가 비워서 넘김). WAIT_RANDOM_ACTION을 담으면 거기서 멈춤 (늦춘 뒤 다음 틱부터 이어서)
	void Advance(uint32_t iNowTick, std::vector<const ACTION_DATA*>& vecOut);
	void Add_Delay(uint32_t iTicks) { m_iDelayTicks += iTicks; }

	bool Is_Running() const { return m_pPattern != nullptr; }
	bool Is_Finished(uint32_t iNowTick) const {
		return m_pPattern == nullptr ||
			((m_iStartTick + m_iDelayTicks + m_pPattern->iLengthTicks) <= iNowTick && m_iCursor >= m_pPattern->vecActions.size());
	}
	const COMPILED_PATTERN* Get_Pattern() const { return m_pPattern; }
};

NS_END