#include "pch.h"
#include "CAnimDocument.h"
#include "CAnimEventType.h"

#include <algorithm>

USING(Tool)

const CAnimClip* CAnimDocument::Get_Clip(int32_t iClip) const
{
	if (!Is_ValidIndex(iClip))
		return nullptr;

	const CLIP_BUILD& tBuild = m_vecBuilds[static_cast<size_t>(iClip)];
	return tBuild.bValid ? &tBuild.tClip : nullptr;
}

int32_t CAnimDocument::Find_Clip(const std::string& strName) const
{
	for (int32_t i = 0; i < Get_ClipCount(); ++i)
	{
		if (Get_Source(i).strName == strName)
			return i;
	}
	return -1;
}

int32_t CAnimDocument::Add_Clip(const std::string& strName)
{
	const ANIM_DOCUMENT_DATA tBefore = m_tData;

	ANIM_CLIP_SOURCE tSource;
	tSource.strName = Make_UniqueName(strName.empty() ? std::string("clip") : strName);
	tSource.strFrameText = "0";
	tSource.vecFrameMs = { DEFAULT_FRAME_MS };
	m_tData.vecClips.push_back(std::move(tSource));

	Commit("클립 추가", tBefore, std::string());
	Rebuild_All();
	return Get_ClipCount() - 1;
}

int32_t CAnimDocument::Duplicate_Clip(int32_t iClip)
{
	if (!Is_ValidIndex(iClip))
		return -1;

	const ANIM_DOCUMENT_DATA tBefore = m_tData;

	ANIM_CLIP_SOURCE tCopy = Get_Source(iClip);
	tCopy.strName = Make_UniqueName(tCopy.strName);
	m_tData.vecClips.insert(m_tData.vecClips.begin() + iClip + 1, std::move(tCopy));

	Commit("클립 복제", tBefore, std::string());
	Rebuild_All();
	return iClip + 1;
}

bool CAnimDocument::Remove_Clip(int32_t iClip)
{
	if (!Is_ValidIndex(iClip))
		return false;

	const ANIM_DOCUMENT_DATA tBefore = m_tData;
	m_tData.vecClips.erase(m_tData.vecClips.begin() + iClip);

	Commit("클립 삭제", tBefore, std::string());
	Rebuild_All();
	return true;
}

bool CAnimDocument::Rename_Clip(int32_t iClip, const std::string& strName, std::string* pOutError)
{
	if (!Is_ValidIndex(iClip))
		return false;

	if (strName.empty())
	{
		if (nullptr != pOutError)
			*pOutError = "이름이 비었습니다";
		return false;
	}
	const int32_t iFound = Find_Clip(strName);
	if (iFound >= 0 && iFound != iClip)
	{
		if (nullptr != pOutError)
			*pOutError = "'" + strName + "' 이름의 클립이 이미 있습니다";
		return false;
	}

	Modify_Clip(iClip, "클립 이름", [&strName](ANIM_CLIP_SOURCE& tSource)
		{
			if (tSource.strName == strName)
				return false;
			tSource.strName = strName;
			return true;
		});
	return true;
}

void CAnimDocument::Set_FrameText(int32_t iClip, const std::string& strText, const std::string& strMergeKey)
{
	Modify_Clip(iClip, "프레임 나열", [&strText](ANIM_CLIP_SOURCE& tSource)
		{
			if (tSource.strFrameText == strText)
				return false;
			tSource.strFrameText = strText;

			// 해석에 성공했을 때만 ms 개수를 맞춘다. 실패(입력 중)면 ms는 그대로 두고 오류만 보여 준다
			CAnimFrameList tList;
			if (tList.Parse(strText, nullptr))
			{
				const int32_t iCount = tList.Get_FrameCount();
				tSource.vecFrameMs = CAnimClip::Resize_FrameMs(tSource.vecFrameMs, iCount, DEFAULT_FRAME_MS);
				tSource.iLoopFrom = std::clamp(tSource.iLoopFrom, 0, iCount - 1);
			}
			return true;
		}, strMergeKey);
}

void CAnimDocument::Set_Loop(int32_t iClip, bool bLoop)
{
	Modify_Clip(iClip, bLoop ? "반복 켜기" : "반복 끄기", [bLoop](ANIM_CLIP_SOURCE& tSource)
		{
			if (tSource.bLoop == bLoop)
				return false;
			tSource.bLoop = bLoop;
			return true;
		});
}

void CAnimDocument::Set_LoopFrom(int32_t iClip, int32_t iLoopFrom, const std::string& strMergeKey)
{
	Modify_Clip(iClip, "반복 시작", [iLoopFrom](ANIM_CLIP_SOURCE& tSource)
		{
			const int32_t iMax = (std::max)(static_cast<int32_t>(tSource.vecFrameMs.size()) - 1, 0);
			const int32_t iValue = std::clamp(iLoopFrom, 0, iMax);
			if (tSource.iLoopFrom == iValue)
				return false;
			tSource.iLoopFrom = iValue;
			return true;
		}, strMergeKey);
}

void CAnimDocument::Set_Speed(int32_t iClip, float fSpeed, const std::string& strMergeKey)
{
	Modify_Clip(iClip, "배속", [fSpeed](ANIM_CLIP_SOURCE& tSource)
		{
			const float fValue = std::clamp(fSpeed, CAnimClip::MIN_SPEED, CAnimClip::MAX_SPEED);
			if (tSource.fSpeed == fValue)
				return false;
			tSource.fSpeed = fValue;
			return true;
		}, strMergeKey);
}

void CAnimDocument::Set_FrameMs(int32_t iClip, int32_t iFrame, int32_t iMs, const std::string& strMergeKey)
{
	Modify_Clip(iClip, "프레임 ms", [iFrame, iMs](ANIM_CLIP_SOURCE& tSource)
		{
			if (iFrame < 0 || iFrame >= static_cast<int32_t>(tSource.vecFrameMs.size()))
				return false;

			int32_t& iTarget = tSource.vecFrameMs[static_cast<size_t>(iFrame)];
			const int32_t iValue = std::clamp(iMs, CAnimClip::MIN_FRAME_MS, CAnimClip::MAX_FRAME_MS);
			if (iTarget == iValue)
				return false;
			iTarget = iValue;
			return true;
		}, strMergeKey);
}

void CAnimDocument::Set_SegmentMs(int32_t iClip, int32_t iFrom, int32_t iTo, int32_t iMs)
{
	Modify_Clip(iClip, "구간 ms", [iFrom, iTo, iMs](ANIM_CLIP_SOURCE& tSource)
		{
			const std::vector<int32_t> vecBefore = tSource.vecFrameMs;
			CAnimClip::Set_SegmentMs(tSource.vecFrameMs, iFrom, iTo, std::clamp(iMs, CAnimClip::MIN_FRAME_MS, CAnimClip::MAX_FRAME_MS));
			return vecBefore != tSource.vecFrameMs;
		});
}

void CAnimDocument::Apply_SegmentSpeed(int32_t iClip, int32_t iFrom, int32_t iTo, float fSpeed)
{
	Modify_Clip(iClip, "구간 속도", [iFrom, iTo, fSpeed](ANIM_CLIP_SOURCE& tSource)
		{
			const std::vector<int32_t> vecBefore = tSource.vecFrameMs;
			CAnimClip::Apply_SegmentSpeed(tSource.vecFrameMs, iFrom, iTo, fSpeed);
			return vecBefore != tSource.vecFrameMs;
		});
}

int32_t CAnimDocument::Add_Event(int32_t iClip, const std::string& strType, int32_t iFrame)
{
	if (!Is_ValidIndex(iClip))
		return -1;

	int32_t iAdded = -1;
	Modify_Clip(iClip, "이벤트 추가", [&strType, iFrame, &iAdded](ANIM_CLIP_SOURCE& tSource)
		{
			const int32_t iCount = static_cast<int32_t>(tSource.vecFrameMs.size());
			if (iCount <= 0)
				return false;

			tSource.vecEvents.push_back(Make_DefaultEvent(strType, std::clamp(iFrame, 0, iCount - 1)));
			iAdded = static_cast<int32_t>(tSource.vecEvents.size()) - 1;
			return true;
		});
	return iAdded;
}

bool CAnimDocument::Remove_Event(int32_t iClip, int32_t iEvent)
{
	bool bRemoved = false;
	Modify_Clip(iClip, "이벤트 삭제", [iEvent, &bRemoved](ANIM_CLIP_SOURCE& tSource)
		{
			if (iEvent < 0 || iEvent >= static_cast<int32_t>(tSource.vecEvents.size()))
				return false;
			tSource.vecEvents.erase(tSource.vecEvents.begin() + iEvent);
			bRemoved = true;
			return true;
		});
	return bRemoved;
}

void CAnimDocument::Set_EventSpan(int32_t iClip, int32_t iEvent, int32_t iFrame, int32_t iLength, const std::string& strMergeKey)
{
	Modify_Clip(iClip, "이벤트 위치", [iEvent, iFrame, iLength](ANIM_CLIP_SOURCE& tSource)
		{
			const int32_t iCount = static_cast<int32_t>(tSource.vecFrameMs.size());
			if (iEvent < 0 || iEvent >= static_cast<int32_t>(tSource.vecEvents.size()) || iCount <= 0)
				return false;

			ANIM_EVENT& tEvent = tSource.vecEvents[static_cast<size_t>(iEvent)];
			const ANIM_EVENT_TYPE_DESC* pType = Find_AnimEventType(tEvent.strType);
			const bool bInstant = nullptr != pType && ANIM_EVENT_SHAPE::INSTANT == pType->eShape;

			// 길이 먼저 정하고(1 ~ 프레임 수), 시작은 끝이 클립을 넘지 않게 붙인다
			const int32_t iNewLength = bInstant ? 1 : std::clamp(iLength, 1, iCount);
			const int32_t iNewFrame = std::clamp(iFrame, 0, iCount - iNewLength);
			if (tEvent.iFrame == iNewFrame && tEvent.iLength == iNewLength)
				return false;

			tEvent.iFrame = iNewFrame;
			tEvent.iLength = iNewLength;
			return true;
		}, strMergeKey);
}

void CAnimDocument::Set_EventName(int32_t iClip, int32_t iEvent, const std::string& strName, const std::string& strMergeKey)
{
	Modify_Clip(iClip, "이벤트 이름", [iEvent, &strName](ANIM_CLIP_SOURCE& tSource)
		{
			if (iEvent < 0 || iEvent >= static_cast<int32_t>(tSource.vecEvents.size()))
				return false;
			std::string& strTarget = tSource.vecEvents[static_cast<size_t>(iEvent)].strName;
			if (strTarget == strName)
				return false;
			strTarget = strName;
			return true;
		}, strMergeKey);
}

void CAnimDocument::Set_EventNum(int32_t iClip, int32_t iEvent, const std::string& strKey, float fValue, const std::string& strMergeKey)
{
	Modify_Clip(iClip, "이벤트 값", [iEvent, &strKey, fValue](ANIM_CLIP_SOURCE& tSource)
		{
			if (iEvent < 0 || iEvent >= static_cast<int32_t>(tSource.vecEvents.size()) || strKey.empty())
				return false;

			ANIM_EVENT& tEvent = tSource.vecEvents[static_cast<size_t>(iEvent)];
			float fNewValue = fValue;

			// 스키마가 있으면 값 타입·범위를 맞춘다. 없는 키(표에 없는 종류·키)는 받은 값 그대로
			const ANIM_EVENT_TYPE_DESC* pType = Find_AnimEventType(tEvent.strType);
			const ANIM_PARAM_DESC* pParam = nullptr != pType ? pType->Find_Param(strKey) : nullptr;
			if (nullptr != pParam)
			{
				if (!pParam->Is_Number())
					return false;
				if (ANIM_PARAM_KIND::BOOL == pParam->eKind)
					fNewValue = 0.f != fNewValue ? 1.f : 0.f;
				else
				{
					if (ANIM_PARAM_KIND::INTEGER == pParam->eKind)
						fNewValue = std::round(fNewValue);
					if (pParam->fMin < pParam->fMax)
						fNewValue = std::clamp(fNewValue, pParam->fMin, pParam->fMax);
				}
			}

			auto iter = tEvent.mapNums.find(strKey);
			if (iter != tEvent.mapNums.end() && iter->second == fNewValue)
				return false;
			tEvent.mapNums[strKey] = fNewValue;
			return true;
		}, strMergeKey);
}

void CAnimDocument::Set_EventStr(int32_t iClip, int32_t iEvent, const std::string& strKey, const std::string& strValue, const std::string& strMergeKey)
{
	Modify_Clip(iClip, "이벤트 값", [iEvent, &strKey, &strValue](ANIM_CLIP_SOURCE& tSource)
		{
			if (iEvent < 0 || iEvent >= static_cast<int32_t>(tSource.vecEvents.size()) || strKey.empty())
				return false;

			ANIM_EVENT& tEvent = tSource.vecEvents[static_cast<size_t>(iEvent)];
			const ANIM_EVENT_TYPE_DESC* pType = Find_AnimEventType(tEvent.strType);
			const ANIM_PARAM_DESC* pParam = nullptr != pType ? pType->Find_Param(strKey) : nullptr;
			if (nullptr != pParam && pParam->Is_Number())
				return false;

			auto iter = tEvent.mapStrs.find(strKey);
			if (iter != tEvent.mapStrs.end() && iter->second == strValue)
				return false;
			tEvent.mapStrs[strKey] = strValue;
			return true;
		}, strMergeKey);
}

void CAnimDocument::Modify_Clip(int32_t iClip, const std::string& strLabel,
	const std::function<bool(ANIM_CLIP_SOURCE&)>& fnModify, const std::string& strMergeKey)
{
	if (!Is_ValidIndex(iClip))
		return;

	const ANIM_DOCUMENT_DATA tBefore = m_tData;
	if (!fnModify(m_tData.vecClips[static_cast<size_t>(iClip)]))
		return;

	// 병합 키에 클립 번호를 붙인다: 다른 클립의 같은 입력칸과 합쳐지지 않게
	const std::string strKey = strMergeKey.empty() ? std::string() : std::to_string(iClip) + ":" + strMergeKey;
	Commit(strLabel, tBefore, strKey);
	Rebuild_Clip(iClip);
}

bool CAnimDocument::Undo()
{
	ANIM_DOCUMENT_DATA tData;
	if (!m_tHistory.Undo(tData))
		return false;

	m_tData = std::move(tData);
	++m_iRevision;
	Rebuild_All();
	return true;
}

bool CAnimDocument::Redo()
{
	ANIM_DOCUMENT_DATA tData;
	if (!m_tHistory.Redo(tData))
		return false;

	m_tData = std::move(tData);
	++m_iRevision;
	Rebuild_All();
	return true;
}

void CAnimDocument::Commit(const std::string& strLabel, const ANIM_DOCUMENT_DATA& tBefore, const std::string& strMergeKey)
{
	m_tHistory.Push(strLabel, tBefore, m_tData, strMergeKey);
	++m_iRevision;
}

void CAnimDocument::Rebuild_Clip(int32_t iClip)
{
	const ANIM_CLIP_SOURCE& tSource = Get_Source(iClip);
	CLIP_BUILD& tBuild = m_vecBuilds[static_cast<size_t>(iClip)];

	ANIM_CLIP_DESC tDesc;
	std::string strError;
	if (!tDesc.tFrameList.Parse(tSource.strFrameText, &strError))
	{
		tBuild.bValid = false;
		tBuild.strError = "프레임 나열: " + strError;
		return;
	}

	tDesc.strName = tSource.strName;
	tDesc.vecFrameMs = tSource.vecFrameMs;
	tDesc.bLoop = tSource.bLoop;
	tDesc.iLoopFrom = tSource.iLoopFrom;
	tDesc.fSpeed = tSource.fSpeed;
	tDesc.vecEvents = tSource.vecEvents;

	// Build는 실패하면 기존 클립을 바꾸지 않는다. 오류 상태에서는 클립을 쓰지 않으므로 그대로 둬도 된다
	tBuild.bValid = tBuild.tClip.Build(tDesc, &strError);
	tBuild.strError = tBuild.bValid ? std::string() : strError;
}

void CAnimDocument::Rebuild_All()
{
	m_vecBuilds.clear();
	m_vecBuilds.resize(m_tData.vecClips.size());
	for (int32_t i = 0; i < Get_ClipCount(); ++i)
		Rebuild_Clip(i);
}

std::string CAnimDocument::Make_UniqueName(const std::string& strBase) const
{
	if (Find_Clip(strBase) < 0)
		return strBase;

	for (int32_t i = 1; ; ++i)
	{
		const std::string strName = strBase + "_" + std::to_string(i);
		if (Find_Clip(strName) < 0)
			return strName;
	}
}
