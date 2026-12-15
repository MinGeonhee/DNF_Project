#include "pch.h"
#include "CAnimDocument.h"
#include "CAnimEventType.h"

#include <algorithm>

USING(Tool)

namespace
{
	// 목록 안에서 겹치지 않는 이름 (겹치면 _1, _2 ...)
	template<typename T>
	std::string Make_UniqueName(const std::vector<T>& vecItems, const std::string& strBase)
	{
		auto Has = [&vecItems](const std::string& strName)
			{
				return std::any_of(vecItems.begin(), vecItems.end(), [&strName](const T& tItem) { return tItem.strName == strName; });
			};
		if (!Has(strBase))
			return strBase;
		for (int32_t i = 1; ; ++i)
		{
			const std::string strName = strBase + "_" + std::to_string(i);
			if (!Has(strName))
				return strName;
		}
	}

	template<typename T>
	int32_t Find_ByName(const std::vector<T>& vecItems, const std::string& strName)
	{
		for (size_t i = 0; i < vecItems.size(); ++i)
		{
			if (vecItems[i].strName == strName)
				return static_cast<int32_t>(i);
		}
		return -1;
	}
}

int32_t CAnimDocument::Find_Clip(const std::string& strName) const
{
	return Find_ByName(m_tData.vecClips, strName);
}

int32_t CAnimDocument::Find_Action(const std::string& strName) const
{
	return Find_ByName(m_tData.vecActions, strName);
}

int32_t CAnimDocument::Add_Clip(const std::string& strName)
{
	const ANIM_DOCUMENT_DATA tBefore = m_tData;

	ANIM_CLIP_SOURCE tSource;
	tSource.strName = Make_UniqueName(m_tData.vecClips, strName.empty() ? std::string("clip") : strName);
	tSource.strFrameText = "0";
	tSource.iFrameMs = DEFAULT_FRAME_MS;
	m_tData.vecClips.push_back(std::move(tSource));

	Commit("Clip 추가", tBefore, std::string());
	return Get_ClipCount() - 1;
}

int32_t CAnimDocument::Duplicate_Clip(int32_t iClip)
{
	if (!Is_ValidClip(iClip))
		return -1;

	const ANIM_DOCUMENT_DATA tBefore = m_tData;

	const std::string strOldName = Get_ClipSource(iClip).strName;
	ANIM_CLIP_SOURCE tCopy = Get_ClipSource(iClip);
	tCopy.strName = Make_UniqueName(m_tData.vecClips, tCopy.strName);

	// 이 Clip의 Action도 같이 복제한다 (툴에서는 Action이 Clip에 딸려 다닌다)
	const size_t iActionCount = m_tData.vecActions.size();
	for (size_t i = 0; i < iActionCount; ++i)
	{
		if (m_tData.vecActions[i].strPreviewClip != strOldName)
			continue;
		ANIM_ACTION_SOURCE tAction = m_tData.vecActions[i];
		tAction.strName = Make_UniqueName(m_tData.vecActions, tAction.strName);
		tAction.strPreviewClip = tCopy.strName;
		m_tData.vecActions.push_back(std::move(tAction));
	}
	m_tData.vecClips.insert(m_tData.vecClips.begin() + iClip + 1, std::move(tCopy));

	Commit("Clip 복제", tBefore, std::string());
	return iClip + 1;
}

bool CAnimDocument::Remove_Clip(int32_t iClip)
{
	if (!Is_ValidClip(iClip))
		return false;

	// 이 Clip의 Action도 같이 지운다 (툴에서는 Action이 Clip에 딸려 다닌다. Undo로 함께 돌아온다)
	const ANIM_DOCUMENT_DATA tBefore = m_tData;
	const std::string strName = Get_ClipSource(iClip).strName;
	std::erase_if(m_tData.vecActions, [&strName](const ANIM_ACTION_SOURCE& tAction) { return tAction.strPreviewClip == strName; });
	m_tData.vecClips.erase(m_tData.vecClips.begin() + iClip);

	Commit("Clip 삭제", tBefore, std::string());
	return true;
}

bool CAnimDocument::Rename_Clip(int32_t iClip, const std::string& strName, std::string* pOutError)
{
	if (!Is_ValidClip(iClip))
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
			*pOutError = "'" + strName + "' 이름의 Clip이 이미 있습니다";
		return false;
	}
	if (iFound == iClip)
		return true;

	const ANIM_DOCUMENT_DATA tBefore = m_tData;
	const std::string strOldName = Get_ClipSource(iClip).strName;
	m_tData.vecClips[static_cast<size_t>(iClip)].strName = strName;
	for (ANIM_ACTION_SOURCE& tAction : m_tData.vecActions)	// 딸린 Action이 끊기지 않게 같이 바꾼다
	{
		if (tAction.strPreviewClip != strOldName)
			continue;
		tAction.strPreviewClip = strName;
		// Action 이름 앞의 Clip 이름도 바꾼다 ("Walk_Fast" -> "Run_Fast"). 겹치면 뒤에 _1, _2
		if (0 == tAction.strName.compare(0, strOldName.size(), strOldName))
		{
			const std::string strNewName = strName + tAction.strName.substr(strOldName.size());
			tAction.strName.clear();	// 자기 자신과 겹친다고 보지 않게
			tAction.strName = Make_UniqueName(m_tData.vecActions, strNewName);
		}
	}

	Commit("Clip 이름", tBefore, std::string());
	return true;
}

void CAnimDocument::Set_FrameText(int32_t iClip, const std::string& strText, const std::string& strMergeKey)
{
	if (!Is_ValidClip(iClip) || Get_ClipSource(iClip).strFrameText == strText)
		return;

	const ANIM_DOCUMENT_DATA tBefore = m_tData;
	ANIM_CLIP_SOURCE& tSource = m_tData.vecClips[static_cast<size_t>(iClip)];
	tSource.strFrameText = strText;

	// 해석에 성공했을 때만 칸 수를 새로 적는다. 실패(입력 중)면 그대로 두고 오류만 보여 준다
	CAnimFrameList tList;
	if (tList.Parse(strText, nullptr))
	{
		const int32_t iCount = tList.Get_FrameCount();
		tSource.iFrameCount = iCount;
		tSource.iLoopFrom = std::clamp(tSource.iLoopFrom, 0, (std::max)(iCount - 1, 0));

		// 이 Clip의 Action도 칸 수를 따라간다 (앞에서부터 유지, 늘어난 칸은 마지막 값). 칸별 시간이 없는 Action(배속만)은 그대로.
		// 이벤트는 지우지 않는다: 범위를 벗어나면 오류로 보인다
		// ponytail: 입력 중 잠깐 짧아져도("0~15"를 고치다 "0~1") 뒤쪽 칸 시간이 잘린다. 되돌리기는 Undo. 불편하면 입력이 끝났을 때만 맞추기
		for (ANIM_ACTION_SOURCE& tAction : m_tData.vecActions)
		{
			if (tAction.strPreviewClip == tSource.strName && tAction.Get_Steps() > 0)
				tAction.vecFrameMs = CAnimClip::Resize_FrameMs(tAction.vecFrameMs, iCount, tSource.iFrameMs);
		}
	}

	Commit("프레임 나열", tBefore, strMergeKey.empty() ? std::string() : "clip" + std::to_string(iClip) + ":" + strMergeKey);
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
			const int32_t iValue = std::clamp(iLoopFrom, 0, (std::max)(tSource.iFrameCount - 1, 0));
			if (tSource.iLoopFrom == iValue)
				return false;
			tSource.iLoopFrom = iValue;
			return true;
		}, strMergeKey);
}

void CAnimDocument::Set_ClipFrameMs(int32_t iClip, int32_t iMs, const std::string& strMergeKey)
{
	if (!Is_ValidClip(iClip))
		return;

	const int32_t iValue = std::clamp(iMs, CAnimClip::MIN_FRAME_MS, CAnimClip::MAX_FRAME_MS);
	ANIM_CLIP_SOURCE& tSource = m_tData.vecClips[static_cast<size_t>(iClip)];
	if (tSource.iFrameMs == iValue)
		return;

	const ANIM_DOCUMENT_DATA tBefore = m_tData;
	const int32_t iOldMs = tSource.iFrameMs;
	tSource.iFrameMs = iValue;

	// 일괄 칸 시간과 Action의 칸별 시간이 같은 값을 보게 한다: 이 Clip의 Action에서 아직 일괄 값(iOldMs)인 칸만 새 값으로.
	// 구간 속도, 구간 ms로 고친 칸은 그대로 둔다 (우연히 일괄 값과 같은 칸은 같이 바뀐다)
	for (ANIM_ACTION_SOURCE& tAction : m_tData.vecActions)
	{
		if (tAction.strPreviewClip == tSource.strName)
			std::replace(tAction.vecFrameMs.begin(), tAction.vecFrameMs.end(), iOldMs, iValue);
	}

	Commit("칸 시간", tBefore, strMergeKey.empty() ? std::string() : "clip" + std::to_string(iClip) + ":" + strMergeKey);
}

int32_t CAnimDocument::Add_Action(const std::string& strName, int32_t iFromClip)
{
	const ANIM_DOCUMENT_DATA tBefore = m_tData;

	ANIM_ACTION_SOURCE tSource;
	tSource.strName = Make_UniqueName(m_tData.vecActions, strName.empty() ? std::string("action") : strName);
	if (Is_ValidClip(iFromClip))
	{
		const ANIM_CLIP_SOURCE& tClip = Get_ClipSource(iFromClip);
		tSource.vecFrameMs.assign(static_cast<size_t>(tClip.iFrameCount), tClip.iFrameMs);
		tSource.strPreviewClip = tClip.strName;
	}
	m_tData.vecActions.push_back(std::move(tSource));

	Commit("Action 추가", tBefore, std::string());
	return Get_ActionCount() - 1;
}

int32_t CAnimDocument::Duplicate_Action(int32_t iAction)
{
	if (!Is_ValidAction(iAction))
		return -1;

	const ANIM_DOCUMENT_DATA tBefore = m_tData;

	ANIM_ACTION_SOURCE tCopy = Get_ActionSource(iAction);
	tCopy.strName = Make_UniqueName(m_tData.vecActions, tCopy.strName);
	m_tData.vecActions.insert(m_tData.vecActions.begin() + iAction + 1, std::move(tCopy));

	Commit("Action 복제", tBefore, std::string());
	return iAction + 1;
}

bool CAnimDocument::Remove_Action(int32_t iAction)
{
	if (!Is_ValidAction(iAction))
		return false;

	const ANIM_DOCUMENT_DATA tBefore = m_tData;
	m_tData.vecActions.erase(m_tData.vecActions.begin() + iAction);

	Commit("Action 삭제", tBefore, std::string());
	return true;
}

bool CAnimDocument::Rename_Action(int32_t iAction, const std::string& strName, std::string* pOutError)
{
	if (!Is_ValidAction(iAction))
		return false;

	if (strName.empty())
	{
		if (nullptr != pOutError)
			*pOutError = "이름이 비었습니다";
		return false;
	}
	const int32_t iFound = Find_Action(strName);
	if (iFound >= 0 && iFound != iAction)
	{
		if (nullptr != pOutError)
			*pOutError = "'" + strName + "' 이름의 Action이 이미 있습니다";
		return false;
	}

	Modify_Action(iAction, "Action 이름", [&strName](ANIM_ACTION_SOURCE& tSource)
		{
			if (tSource.strName == strName)
				return false;
			tSource.strName = strName;
			return true;
		});
	return true;
}

void CAnimDocument::Set_PreviewClip(int32_t iAction, const std::string& strClipName)
{
	Modify_Action(iAction, "미리보기 Clip", [&strClipName](ANIM_ACTION_SOURCE& tSource)
		{
			if (tSource.strPreviewClip == strClipName)
				return false;
			tSource.strPreviewClip = strClipName;
			return true;
		});
}

void CAnimDocument::Set_Steps(int32_t iAction, int32_t iSteps)
{
	// 빈 칸은 딸린 Clip의 일괄 칸 시간으로 채운다 (고정 100ms로 채우면 일괄로 맞춘 속도가 풀린다)
	int32_t iFillMs = DEFAULT_FRAME_MS;
	if (Is_ValidAction(iAction))
	{
		const int32_t iClip = Find_Clip(Get_ActionSource(iAction).strPreviewClip);
		if (iClip >= 0)
			iFillMs = Get_ClipSource(iClip).iFrameMs;
	}

	Modify_Action(iAction, "기준 칸 수", [iSteps, iFillMs](ANIM_ACTION_SOURCE& tSource)
		{
			if (iSteps < 0 || iSteps == tSource.Get_Steps())
				return false;
			tSource.vecFrameMs = CAnimClip::Resize_FrameMs(tSource.vecFrameMs, iSteps, iFillMs);
			return true;
		});
}

void CAnimDocument::Set_Speed(int32_t iAction, float fSpeed, const std::string& strMergeKey)
{
	Modify_Action(iAction, "배속", [fSpeed](ANIM_ACTION_SOURCE& tSource)
		{
			const float fValue = std::clamp(fSpeed, CAnimClip::MIN_SPEED, CAnimClip::MAX_SPEED);
			if (tSource.fSpeed == fValue)
				return false;
			tSource.fSpeed = fValue;
			return true;
		}, strMergeKey);
}

void CAnimDocument::Set_FrameMs(int32_t iAction, int32_t iFrame, int32_t iMs, const std::string& strMergeKey)
{
	Modify_Action(iAction, "프레임 ms", [iFrame, iMs](ANIM_ACTION_SOURCE& tSource)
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

void CAnimDocument::Set_SegmentMs(int32_t iAction, int32_t iFrom, int32_t iTo, int32_t iMs)
{
	Modify_Action(iAction, "구간 ms", [iFrom, iTo, iMs](ANIM_ACTION_SOURCE& tSource)
		{
			const std::vector<int32_t> vecBefore = tSource.vecFrameMs;
			CAnimClip::Set_SegmentMs(tSource.vecFrameMs, iFrom, iTo, std::clamp(iMs, CAnimClip::MIN_FRAME_MS, CAnimClip::MAX_FRAME_MS));
			return vecBefore != tSource.vecFrameMs;
		});
}

void CAnimDocument::Apply_SegmentSpeed(int32_t iAction, int32_t iFrom, int32_t iTo, float fSpeed)
{
	Modify_Action(iAction, "구간 속도", [iFrom, iTo, fSpeed](ANIM_ACTION_SOURCE& tSource)
		{
			const std::vector<int32_t> vecBefore = tSource.vecFrameMs;
			CAnimClip::Apply_SegmentSpeed(tSource.vecFrameMs, iFrom, iTo, fSpeed);
			return vecBefore != tSource.vecFrameMs;
		});
}

int32_t CAnimDocument::Add_Event(int32_t iAction, const std::string& strType, int32_t iFrame)
{
	if (!Is_ValidAction(iAction))
		return -1;

	int32_t iAdded = -1;
	Modify_Action(iAction, "이벤트 추가", [&strType, iFrame, &iAdded](ANIM_ACTION_SOURCE& tSource)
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

bool CAnimDocument::Remove_Event(int32_t iAction, int32_t iEvent)
{
	bool bRemoved = false;
	Modify_Action(iAction, "이벤트 삭제", [iEvent, &bRemoved](ANIM_ACTION_SOURCE& tSource)
		{
			if (iEvent < 0 || iEvent >= static_cast<int32_t>(tSource.vecEvents.size()))
				return false;
			tSource.vecEvents.erase(tSource.vecEvents.begin() + iEvent);
			bRemoved = true;
			return true;
		});
	return bRemoved;
}

void CAnimDocument::Set_EventSpan(int32_t iAction, int32_t iEvent, int32_t iFrame, int32_t iLength, const std::string& strMergeKey)
{
	Modify_Action(iAction, "이벤트 위치", [iEvent, iFrame, iLength](ANIM_ACTION_SOURCE& tSource)
		{
			const int32_t iCount = static_cast<int32_t>(tSource.vecFrameMs.size());
			if (iEvent < 0 || iEvent >= static_cast<int32_t>(tSource.vecEvents.size()) || iCount <= 0)
				return false;

			ANIM_EVENT& tEvent = tSource.vecEvents[static_cast<size_t>(iEvent)];
			const ANIM_EVENT_TYPE_DESC* pType = Find_AnimEventType(tEvent.strType);
			const bool bInstant = nullptr != pType && ANIM_EVENT_SHAPE::INSTANT == pType->eShape;

			// 길이 먼저 정하고(1 ~ 칸 수), 시작은 끝이 칸 수를 넘지 않게 붙인다
			const int32_t iNewLength = bInstant ? 1 : std::clamp(iLength, 1, iCount);
			const int32_t iNewFrame = std::clamp(iFrame, 0, iCount - iNewLength);
			if (tEvent.iFrame == iNewFrame && tEvent.iLength == iNewLength)
				return false;

			tEvent.iFrame = iNewFrame;
			tEvent.iLength = iNewLength;
			return true;
		}, strMergeKey);
}

void CAnimDocument::Set_EventName(int32_t iAction, int32_t iEvent, const std::string& strName, const std::string& strMergeKey)
{
	Modify_Action(iAction, "이벤트 이름", [iEvent, &strName](ANIM_ACTION_SOURCE& tSource)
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

void CAnimDocument::Set_EventNum(int32_t iAction, int32_t iEvent, const std::string& strKey, float fValue, const std::string& strMergeKey)
{
	Modify_Action(iAction, "이벤트 값", [iEvent, &strKey, fValue](ANIM_ACTION_SOURCE& tSource)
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

void CAnimDocument::Set_EventStr(int32_t iAction, int32_t iEvent, const std::string& strKey, const std::string& strValue, const std::string& strMergeKey)
{
	Modify_Action(iAction, "이벤트 값", [iEvent, &strKey, &strValue](ANIM_ACTION_SOURCE& tSource)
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
	if (!Is_ValidClip(iClip))
		return;

	const ANIM_DOCUMENT_DATA tBefore = m_tData;
	if (!fnModify(m_tData.vecClips[static_cast<size_t>(iClip)]))
		return;

	// 병합 키에 종류와 번호를 붙인다: 다른 항목의 같은 입력칸과 합쳐지지 않게
	Commit(strLabel, tBefore, strMergeKey.empty() ? std::string() : "clip" + std::to_string(iClip) + ":" + strMergeKey);
}

void CAnimDocument::Modify_Action(int32_t iAction, const std::string& strLabel,
	const std::function<bool(ANIM_ACTION_SOURCE&)>& fnModify, const std::string& strMergeKey)
{
	if (!Is_ValidAction(iAction))
		return;

	const ANIM_DOCUMENT_DATA tBefore = m_tData;
	if (!fnModify(m_tData.vecActions[static_cast<size_t>(iAction)]))
		return;

	Commit(strLabel, tBefore, strMergeKey.empty() ? std::string() : "action" + std::to_string(iAction) + ":" + strMergeKey);
}

void CAnimDocument::Reset_Data(ANIM_DOCUMENT_DATA tData)
{
	m_tData = std::move(tData);
	m_tHistory.Clear();
	m_tHistory.Mark_Saved();
	++m_iRevision;
	Rebuild_All();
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
	Rebuild_All();
}

void CAnimDocument::Rebuild_All()
{
	// ponytail: 수정 하나마다 전부 다시 만든다 (Clip을 고치면 그 Clip을 쓰는 Action도 바뀌어야 해서). 수백 개가 넘어 느려지면 바뀐 것만
	m_vecClipPlays.assign(m_tData.vecClips.size(), ANIM_PLAY());
	for (size_t i = 0; i < m_tData.vecClips.size(); ++i)
		Build_Play(m_vecClipPlays[i], &m_tData.vecClips[i], nullptr);

	m_vecActionPlays.assign(m_tData.vecActions.size(), ANIM_PLAY());
	for (size_t i = 0; i < m_tData.vecActions.size(); ++i)
	{
		const ANIM_ACTION_SOURCE& tAction = m_tData.vecActions[i];
		const int32_t iClip = Find_Clip(tAction.strPreviewClip);
		Build_Play(m_vecActionPlays[i], iClip >= 0 ? &m_tData.vecClips[static_cast<size_t>(iClip)] : nullptr, &tAction);
	}
}

void CAnimDocument::Build_Play(ANIM_PLAY& tOut, const ANIM_CLIP_SOURCE* pClip, const ANIM_ACTION_SOURCE* pAction)
{
	ANIM_PLAY_SOURCE& tSource = tOut.tSource;
	tOut.bValid = false;

	// 오류여도 트랙이 그릴 수 있게 원본 값은 먼저 채운다
	if (nullptr != pAction)
	{
		tSource.strName = pAction->strName;
		tSource.vecFrameMs = pAction->vecFrameMs;
		tSource.vecEvents = pAction->vecEvents;
	}
	if (nullptr == pClip)
	{
		tOut.strError = "이 Action이 딸린 Clip이 없습니다";
		return;
	}

	tSource.bLoop = pClip->bLoop;
	tSource.iLoopFrom = pClip->iLoopFrom;
	if (nullptr == pAction)
		tSource.strName = pClip->strName;
	// 칸별 시간이 없으면(Clip만, 또는 배속만 있는 Action) Clip의 칸 시간을 쓴다
	if (tSource.vecFrameMs.empty())
		tSource.vecFrameMs.assign(static_cast<size_t>(pClip->iFrameCount), pClip->iFrameMs);

	ANIM_CLIP_DESC tDesc;
	std::string strError;
	if (!tDesc.tFrameList.Parse(pClip->strFrameText, &strError))
	{
		tOut.strError = "프레임 나열: " + strError;
		return;
	}
	if (nullptr != pAction && pAction->Get_Steps() > 0 && pAction->Get_Steps() != tDesc.tFrameList.Get_FrameCount())
	{
		tOut.strError = "칸 수가 맞지 않습니다 (Action " + std::to_string(pAction->Get_Steps()) + "칸, Clip '" + pClip->strName + "' "
			+ std::to_string(tDesc.tFrameList.Get_FrameCount()) + "칸)";
		return;
	}

	tDesc.strName = tSource.strName;
	tDesc.vecFrameMs = tSource.vecFrameMs;
	tDesc.bLoop = tSource.bLoop;
	tDesc.iLoopFrom = tSource.iLoopFrom;
	tDesc.fSpeed = nullptr != pAction ? pAction->fSpeed : 1.f;
	tDesc.vecEvents = tSource.vecEvents;

	tOut.bValid = tOut.tClip.Build(tDesc, &strError);
	tOut.strError = tOut.bValid ? std::string() : strError;
}
