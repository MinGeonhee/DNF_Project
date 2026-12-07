#include "pch.h"
#include "CAnimClip.h"

#include <algorithm>
#include <cmath>

using namespace Tool;

namespace
{
	void Set_Error(std::string* pOutError, const std::string& strError)
	{
		if (nullptr != pOutError)
			*pOutError = strError;
	}

	// [iFrom, iTo]를 오름차순으로 정리하고 배열 범위 안인지 확인한다
	bool Normalize_Segment(const std::vector<int32_t>& vecFrameMs, int32_t& iFrom, int32_t& iTo)
	{
		if (iFrom > iTo)
			std::swap(iFrom, iTo);

		return iFrom >= 0 && iTo < static_cast<int32_t>(vecFrameMs.size());
	}
}

bool CAnimClip::Build(const ANIM_CLIP_DESC& tDesc, std::string* pOutError)
{
	const std::vector<int32_t>& vecFrameMs = tDesc.vecFrameMs;
	const int32_t iLoopFrom = tDesc.iLoopFrom;
	const float fSpeed = tDesc.fSpeed;

	std::vector<int32_t> vecSpriteIndex = tDesc.tFrameList.Expand();
	const int32_t iCount = static_cast<int32_t>(vecSpriteIndex.size());

	if (0 == iCount)
	{
		Set_Error(pOutError, "프레임이 없습니다");
		return false;
	}
	if (static_cast<int32_t>(vecFrameMs.size()) != iCount)
	{
		Set_Error(pOutError, "프레임 수(" + std::to_string(iCount) + ")와 ms 개수(" + std::to_string(vecFrameMs.size()) + ")가 다릅니다");
		return false;
	}
	for (int32_t i = 0; i < iCount; ++i)
	{
		const int32_t iMs = vecFrameMs[static_cast<size_t>(i)];
		if (iMs < MIN_FRAME_MS || iMs > MAX_FRAME_MS)
		{
			Set_Error(pOutError, std::to_string(i) + "번째 프레임 ms(" + std::to_string(iMs) + ")가 범위("
				+ std::to_string(MIN_FRAME_MS) + "~" + std::to_string(MAX_FRAME_MS) + ")를 벗어났습니다");
			return false;
		}
	}
	if (iLoopFrom < 0 || iLoopFrom >= iCount)
	{
		Set_Error(pOutError, "반복 시작(" + std::to_string(iLoopFrom) + ")이 프레임 범위(0~" + std::to_string(iCount - 1) + ")를 벗어났습니다");
		return false;
	}
	if (!(fSpeed >= MIN_SPEED && fSpeed <= MAX_SPEED))	// NaN도 걸러진다
	{
		Set_Error(pOutError, "배속은 0.05~20 사이여야 합니다");
		return false;
	}

	// 이벤트 검증
	for (size_t i = 0; i < tDesc.vecEvents.size(); ++i)
	{
		const ANIM_EVENT& tEvent = tDesc.vecEvents[i];
		const std::string strWho = std::to_string(i) + "번 이벤트(" + tEvent.strType + ")";

		if (tEvent.iLength < 1)
		{
			Set_Error(pOutError, strWho + ": 길이는 1 이상이어야 합니다");
			return false;
		}
		if (tEvent.iFrame < 0 || tEvent.Get_EndFrame() > iCount)
		{
			Set_Error(pOutError, strWho + ": 프레임 " + std::to_string(tEvent.iFrame) + "~" + std::to_string(tEvent.Get_EndFrame() - 1)
				+ "이 클립 범위(0~" + std::to_string(iCount - 1) + ")를 벗어났습니다");
			return false;
		}
		// 도입부에서 시작해 반복부로 이어지는 이벤트는 두 번째 바퀴부터 End만 발행되어 짝이 깨진다
		if (tDesc.bLoop && iLoopFrom > 0 && tEvent.iFrame < iLoopFrom && tEvent.Get_EndFrame() > iLoopFrom)
		{
			Set_Error(pOutError, strWho + ": 반복 시작(" + std::to_string(iLoopFrom) + ") 경계를 가로지릅니다. 경계에서 나누세요");
			return false;
		}
	}

	// 누적 시작 시각: 시간 → 프레임 위치를 이진 탐색으로 찾기 위해 미리 만든다
	std::vector<int32_t> vecFrameStartMs(static_cast<size_t>(iCount));
	int32_t iAccMs = 0;
	for (int32_t i = 0; i < iCount; ++i)
	{
		vecFrameStartMs[static_cast<size_t>(i)] = iAccMs;
		iAccMs += vecFrameMs[static_cast<size_t>(i)];
	}

	// 이벤트를 Begin/End 키로 펼쳐 정렬한다.
	// 같은 프레임이면 End를 먼저 둔다: 한 이벤트가 끝나는 프레임에 다른 이벤트가 시작될 때 "끝 → 시작" 순서가 되게
	std::vector<ANIM_EVENT_KEY> vecKeys;
	vecKeys.reserve(tDesc.vecEvents.size() * 2);
	for (size_t i = 0; i < tDesc.vecEvents.size(); ++i)
	{
		const ANIM_EVENT& tEvent = tDesc.vecEvents[i];
		vecKeys.push_back(ANIM_EVENT_KEY{ tEvent.iFrame, static_cast<int32_t>(i), true });
		vecKeys.push_back(ANIM_EVENT_KEY{ tEvent.Get_EndFrame(), static_cast<int32_t>(i), false });
	}
	std::stable_sort(vecKeys.begin(), vecKeys.end(), [](const ANIM_EVENT_KEY& tA, const ANIM_EVENT_KEY& tB)
		{
			if (tA.iFrame != tB.iFrame)
				return tA.iFrame < tB.iFrame;
			return !tA.bBegin && tB.bBegin;	// End가 먼저
		});

	// 모두 통과했을 때만 반영한다
	m_strName = tDesc.strName;
	m_vecSpriteIndex = std::move(vecSpriteIndex);
	m_vecFrameMs = vecFrameMs;
	m_vecFrameStartMs = std::move(vecFrameStartMs);
	m_iTotalMs = iAccMs;
	m_bLoop = tDesc.bLoop;
	m_iLoopFrom = iLoopFrom;
	m_fSpeed = fSpeed;
	m_vecEvents = tDesc.vecEvents;
	m_vecEventKeys = std::move(vecKeys);

	return true;
}

void CAnimClip::Collect_ActiveEvents(int32_t iIndex, std::vector<int32_t>& vecOutEventIndices) const
{
	vecOutEventIndices.clear();
	for (int32_t i = 0; i < Get_EventCount(); ++i)
	{
		if (m_vecEvents[static_cast<size_t>(i)].Is_ActiveAt(iIndex))
			vecOutEventIndices.push_back(i);
	}
}

int32_t CAnimClip::Find_FrameAtMs(int32_t iMs) const
{
	if (m_vecFrameStartMs.empty() || iMs <= 0)
		return 0;
	if (iMs >= m_iTotalMs)
		return Get_FrameCount() - 1;

	// iMs보다 큰 첫 시작 시각의 바로 앞 칸 = iMs가 속한 프레임
	auto iter = std::upper_bound(m_vecFrameStartMs.begin(), m_vecFrameStartMs.end(), iMs);
	return static_cast<int32_t>(iter - m_vecFrameStartMs.begin()) - 1;
}

std::vector<int32_t> CAnimClip::Resize_FrameMs(const std::vector<int32_t>& vecFrameMs, int32_t iNewCount, int32_t iDefaultMs)
{
	if (iNewCount <= 0)
		return {};

	const int32_t iFill = vecFrameMs.empty() ? iDefaultMs : vecFrameMs.back();

	std::vector<int32_t> vecResult(static_cast<size_t>(iNewCount), std::clamp(iFill, MIN_FRAME_MS, MAX_FRAME_MS));
	// (std::min): Windows.h의 min 매크로를 피한다 (pch가 NOMINMAX 없이 Windows.h를 포함)
	const size_t iKeep = (std::min)(vecFrameMs.size(), vecResult.size());
	std::copy_n(vecFrameMs.begin(), iKeep, vecResult.begin());

	return vecResult;
}

bool CAnimClip::Apply_SegmentSpeed(std::vector<int32_t>& vecFrameMs, int32_t iFrom, int32_t iTo, float fSpeed)
{
	if (!Normalize_Segment(vecFrameMs, iFrom, iTo))
		return false;
	if (!(fSpeed >= MIN_SPEED && fSpeed <= MAX_SPEED))
		return false;

	for (int32_t i = iFrom; i <= iTo; ++i)
	{
		int32_t& iMs = vecFrameMs[static_cast<size_t>(i)];
		const int32_t iScaled = static_cast<int32_t>(std::lround(static_cast<double>(iMs) / fSpeed));
		iMs = std::clamp(iScaled, MIN_FRAME_MS, MAX_FRAME_MS);
	}

	return true;
}

bool CAnimClip::Set_SegmentMs(std::vector<int32_t>& vecFrameMs, int32_t iFrom, int32_t iTo, int32_t iMs)
{
	if (!Normalize_Segment(vecFrameMs, iFrom, iTo))
		return false;
	if (iMs < MIN_FRAME_MS || iMs > MAX_FRAME_MS)
		return false;

	std::fill(vecFrameMs.begin() + iFrom, vecFrameMs.begin() + iTo + 1, iMs);

	return true;
}
