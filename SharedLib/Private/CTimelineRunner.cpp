#include "pch.h"
#include "CTimelineRunner.h"

NS_BEGIN(Shared)

void CTimelineRunner::Start(const COMPILED_PATTERN* pPattern, uint32_t iNowTick)
{
	if (pPattern == nullptr)
		return;

	m_pPattern = pPattern;
	m_iCursor = 0;
	m_iStartTick = iNowTick;
	m_iDelayTicks = 0;
}

void CTimelineRunner::Stop()
{
	m_iStartTick = 0;
	m_iDelayTicks = 0;
	m_iCursor = 0;
	m_pPattern = nullptr;
}

void CTimelineRunner::Advance(uint32_t iNowTick, std::vector<const ACTION_DATA*>& vecOut)
{
	if (Is_Running() == false || iNowTick < m_iStartTick + m_iDelayTicks)
		return;

	size_t iSize = m_pPattern->vecActions.size();
	const uint32_t iElapsed{ iNowTick - m_iStartTick - m_iDelayTicks };
	for (size_t i = m_iCursor; i < iSize; ++i)
	{
		if (m_pPattern->vecActions[i].iTick <= iElapsed)
		{
			vecOut.push_back(&m_pPattern->vecActions[i].data);
			m_iCursor = i + 1;
			// 대기는 늦출 양을 실행기가 정하므로, 같은 틱의 뒤 액션은 늦춘 뒤에 다시 본다
			if (std::holds_alternative<WAIT_RANDOM_ACTION>(m_pPattern->vecActions[i].data))
				break;
		}
		else
			break;
	}
}

NS_END