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
}

void CTimelineRunner::Stop()
{
	m_iStartTick = 0;
	m_iCursor = 0;
	m_pPattern = nullptr;
}

void CTimelineRunner::Advance(uint32_t iNowTick, std::vector<const ACTION_DATA*>& vecOut)
{
	if (Is_Running() == false || iNowTick < m_iStartTick)
		return;

	size_t iSize = m_pPattern->vecActions.size();
	const uint32_t iElapsed{ iNowTick - m_iStartTick };
	for (size_t i = m_iCursor; i < iSize; ++i)
	{
		if (m_pPattern->vecActions[i].iTick <= iElapsed)
		{
			vecOut.push_back(&m_pPattern->vecActions[i].data);
			m_iCursor = i + 1;
		}
		else
			break;
	}
}

NS_END