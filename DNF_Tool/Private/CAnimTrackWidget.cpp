#include "pch.h"
#include "CAnimTrackWidget.h"

#include "CAnimEventType.h"

USING(Tool)

namespace
{
	constexpr ImU32			COLOR_NAME_BG		= IM_COL32(38, 40, 46, 255);
	constexpr ImU32			COLOR_GROUP_BG		= IM_COL32(48, 51, 58, 255);
	constexpr ImU32			COLOR_SELECTED_BG	= IM_COL32(70, 110, 170, 140);
	constexpr ImU32			COLOR_TRACK_BG		= IM_COL32(30, 32, 36, 255);
	constexpr ImU32			COLOR_ROW_LINE		= IM_COL32(58, 60, 68, 255);
	constexpr ImU32			COLOR_FRAME_CELL_A	= IM_COL32(54, 58, 66, 255);
	constexpr ImU32			COLOR_FRAME_CELL_B	= IM_COL32(46, 50, 58, 255);
	constexpr ImU32			COLOR_FRAME_PLAYING	= IM_COL32(70, 110, 170, 255);
	constexpr ImU32			COLOR_FRAME_GRID	= IM_COL32(255, 255, 255, 20);
	constexpr ImU32			COLOR_FRAME_SELECTED	= IM_COL32(255, 210, 80, 255);	// 선택 구간 테두리
	constexpr ImU32			COLOR_FRAME_SEL_BAND	= IM_COL32(255, 210, 80, 28);	// 선택 구간 세로 띠 (모든 줄)
	constexpr ImU32			COLOR_AFTER_END		= IM_COL32(0, 0, 0, 110);
	constexpr ImU32			COLOR_RULER_BG		= IM_COL32(36, 38, 44, 255);
	constexpr ImU32			COLOR_RULER_TICK	= IM_COL32(150, 150, 160, 255);
	constexpr ImU32			COLOR_RULER_MINOR	= IM_COL32(100, 100, 110, 255);
	constexpr ImU32			COLOR_LOOP			= IM_COL32(90, 190, 110, 230);
	constexpr ImU32			COLOR_PLAYHEAD		= IM_COL32(255, 140, 40, 255);
	constexpr ImU32			COLOR_SELECTED		= IM_COL32(255, 255, 255, 255);
	constexpr ImU32			COLOR_INVALID		= IM_COL32(255, 80, 80, 255);
	constexpr ImU32			COLOR_TEXT			= IM_COL32(235, 235, 235, 255);
	constexpr ImU32			COLOR_TEXT_DIM		= IM_COL32(150, 150, 155, 255);
	constexpr ImU32			COLOR_TEXT_SHADOW	= IM_COL32(0, 0, 0, 200);

	constexpr float			MIN_PIXELS_PER_MS	= 0.01f;
	constexpr float			MAX_PIXELS_PER_MS	= 20.f;
	constexpr float			ZOOM_STEP			= 1.25f;	// Ctrl+휠 한 칸 배율
	constexpr float			PAN_STEP_PX			= 80.f;		// Shift+휠 한 칸 이동량
	constexpr float			AUTO_SCROLL_PER_SEC	= 10.f;		// 끄는 중 자동 이동: 끝을 넘은 픽셀 수의 이 배수만큼 1초에 움직인다
	constexpr float			EDGE_GRAB_PX		= 4.f;		// 막대 끝을 잡는 범위 (길이 변경)
	constexpr float			MIN_TICK_SPACING_PX	= 60.f;		// 눈금 글자가 겹치지 않는 최소 간격
	constexpr float			MIN_GRID_SPACING_PX	= 6.f;		// 프레임 경계선을 그리는 최소 간격

	constexpr const char*	POPUP_EVENT			= "##TrackEventMenu";
	constexpr const char*	POPUP_ADD			= "##TrackAddMenu";

	// 시간 ↔ 화면 x 변환과 프레임 경계. 한 번의 그리기 동안 모든 줄이 같은 값을 쓴다
	struct TRACK_LAYOUT
	{
		float					fTimelineX{ 0.f };		// 타임라인 왼쪽 끝 (화면 좌표)
		float					fTimelineW{ 0.f };
		float					fPixelsPerMs{ 1.f };
		float					fScrollMs{ 0.f };
		std::vector<int32_t>	vecStartMs;				// 프레임 시작 시각, 길이 = 프레임 수 + 1 (마지막 = 전체 길이)
		int32_t					iFrameCount{ 0 };
		int32_t					iTotalMs{ 0 };

		float		To_X(float fMs) const { return fTimelineX + (fMs - fScrollMs) * fPixelsPerMs; }
		float		To_Ms(float fX) const { return fScrollMs + (fX - fTimelineX) / fPixelsPerMs; }
		float		Get_FrameX(int32_t iBoundary) const { return To_X(static_cast<float>(vecStartMs[static_cast<size_t>(iBoundary)])); }
		float		Get_TimelineRight() const { return fTimelineX + fTimelineW; }

		// fMs가 들어 있는 프레임 (범위 밖은 처음/끝)
		int32_t		Find_FrameAt(float fMs) const
		{
			const auto iter = std::upper_bound(vecStartMs.begin(), vecStartMs.begin() + iFrameCount, static_cast<int32_t>(std::floor(fMs)));
			return std::clamp(static_cast<int32_t>(iter - vecStartMs.begin()) - 1, 0, iFrameCount - 1);
		}

		// fMs에 가장 가까운 프레임 경계 (0 ~ 프레임 수)
		int32_t		Find_NearestBoundary(float fMs) const
		{
			const auto iter = std::lower_bound(vecStartMs.begin(), vecStartMs.end(), static_cast<int32_t>(std::lround(fMs)));
			const int32_t iUpper = std::clamp(static_cast<int32_t>(iter - vecStartMs.begin()), 0, iFrameCount);
			if (iUpper == 0)
				return 0;
			const float fToUpper = static_cast<float>(vecStartMs[static_cast<size_t>(iUpper)]) - fMs;
			const float fToLower = fMs - static_cast<float>(vecStartMs[static_cast<size_t>(iUpper - 1)]);
			return fToLower < fToUpper ? iUpper - 1 : iUpper;
		}
	};

	// 종류별로 묶은 이벤트 번호 (트랙의 그룹 줄 하나)
	struct TRACK_GROUP
	{
		std::string						strType;
		const ANIM_EVENT_TYPE_DESC*		pDesc{ nullptr };	// 표에 없는 종류면 nullptr
		std::vector<int32_t>			vecEvents;
	};

	// 한 줄 안에 그린 이벤트의 화면 범위 (클릭 판정용)
	struct EVENT_HIT
	{
		int32_t		iEvent{ -1 };
		float		fX0{ 0.f };
		float		fX1{ 0.f };
		bool		bSpan{ true };		// 길이를 바꿀 수 있는 막대인지
	};

	// 줄 하나에서 일어난 클릭 (메뉴 열기는 줄 밖에서 한다: 팝업 ID가 같은 위치에 있어야 해서)
	struct ROW_CLICK
	{
		bool		bOpenEventMenu{ false };
		bool		bOpenAddMenu{ false };
	};

	ImU32 With_Alpha(ImU32 iColor, uint32_t iAlpha)
	{
		return (iColor & ~IM_COL32_A_MASK) | (iAlpha << IM_COL32_A_SHIFT);
	}

	const char* Get_TypeLabel(const TRACK_GROUP& tGroup)
	{
		return nullptr != tGroup.pDesc ? tGroup.pDesc->pLabel : tGroup.strType.c_str();
	}

	bool Is_InvalidEvent(const ANIM_EVENT& tEvent, int32_t iFrameCount)
	{
		return tEvent.iFrame < 0 || tEvent.iLength < 1 || tEvent.Get_EndFrame() > iFrameCount;
	}

	// 어두운 그림자를 깔아 어떤 막대 색 위에서도 읽히게 한다
	void Draw_ShadowText(ImDrawList* pDraw, const ImVec2& vPos, ImU32 iColor, const char* pText)
	{
		pDraw->AddText(ImVec2(vPos.x + 1.f, vPos.y + 1.f), COLOR_TEXT_SHADOW, pText);
		pDraw->AddText(vPos, iColor, pText);
	}

	// 종류 표 순서로 묶고, 표에 없는 종류는 처음 나온 순서로 뒤에 붙인다. 이벤트가 없는 종류는 줄을 만들지 않는다
	std::vector<TRACK_GROUP> Build_Groups(const std::vector<ANIM_EVENT>& vecEvents)
	{
		const std::vector<ANIM_EVENT_TYPE_DESC>& vecTypes = Get_AnimEventTypes();

		std::vector<TRACK_GROUP> vecKnown(vecTypes.size());
		for (size_t i = 0; i < vecTypes.size(); ++i)
		{
			vecKnown[i].strType = vecTypes[i].pType;
			vecKnown[i].pDesc = &vecTypes[i];
		}

		std::vector<TRACK_GROUP> vecUnknown;
		for (int32_t i = 0; i < static_cast<int32_t>(vecEvents.size()); ++i)
		{
			const std::string& strType = vecEvents[static_cast<size_t>(i)].strType;
			const int32_t iTypeIndex = Find_AnimEventTypeIndex(strType);
			if (iTypeIndex >= 0)
			{
				vecKnown[static_cast<size_t>(iTypeIndex)].vecEvents.push_back(i);
				continue;
			}

			auto iter = std::find_if(vecUnknown.begin(), vecUnknown.end(),
				[&strType](const TRACK_GROUP& tGroup) { return tGroup.strType == strType; });
			if (iter == vecUnknown.end())
			{
				vecUnknown.push_back(TRACK_GROUP{ strType, nullptr, {} });
				iter = vecUnknown.end() - 1;
			}
			iter->vecEvents.push_back(i);
		}

		std::vector<TRACK_GROUP> vecGroups;
		for (TRACK_GROUP& tGroup : vecKnown)
		{
			if (!tGroup.vecEvents.empty())
				vecGroups.push_back(std::move(tGroup));
		}
		for (TRACK_GROUP& tGroup : vecUnknown)
			vecGroups.push_back(std::move(tGroup));
		return vecGroups;
	}

	// 눈금 간격: 글자가 겹치지 않는 가장 촘촘한 값
	int32_t Choose_TickStepMs(float fPixelsPerMs)
	{
		constexpr int32_t STEPS[] = { 1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000, 60000 };
		for (const int32_t iStep : STEPS)
		{
			if (static_cast<float>(iStep) * fPixelsPerMs >= MIN_TICK_SPACING_PX)
				return iStep;
		}
		return STEPS[std::size(STEPS) - 1];
	}

	// 줄 공통 배경: 이름 칸, 타임라인 바탕, 클립 끝 뒤 어둡게, 아래 구분선
	void Draw_RowBackground(ImDrawList* pDraw, const TRACK_LAYOUT& tLayout, float fRowX, float fY0, float fY1, ImU32 iNameBg, bool bGrid)
	{
		pDraw->AddRectFilled(ImVec2(fRowX, fY0), ImVec2(tLayout.fTimelineX, fY1), iNameBg);
		pDraw->AddRectFilled(ImVec2(tLayout.fTimelineX, fY0), ImVec2(tLayout.Get_TimelineRight(), fY1), COLOR_TRACK_BG);

		pDraw->PushClipRect(ImVec2(tLayout.fTimelineX, fY0), ImVec2(tLayout.Get_TimelineRight(), fY1), true);
		if (bGrid)
		{
			// 프레임 경계선: 너무 촘촘하면 생략
			float fPrevX = -FLT_MAX;
			for (int32_t i = 0; i <= tLayout.iFrameCount; ++i)
			{
				const float fX = tLayout.Get_FrameX(i);
				if (fX < tLayout.fTimelineX || fX > tLayout.Get_TimelineRight() || fX - fPrevX < MIN_GRID_SPACING_PX)
					continue;
				pDraw->AddLine(ImVec2(fX, fY0), ImVec2(fX, fY1), COLOR_FRAME_GRID);
				fPrevX = fX;
			}
		}
		const float fEndX = tLayout.Get_FrameX(tLayout.iFrameCount);
		if (fEndX < tLayout.Get_TimelineRight())
			pDraw->AddRectFilled(ImVec2((std::max)(fEndX, tLayout.fTimelineX), fY0), ImVec2(tLayout.Get_TimelineRight(), fY1), COLOR_AFTER_END);
		pDraw->PopClipRect();

		pDraw->AddLine(ImVec2(fRowX, fY1 - 1.f), ImVec2(tLayout.Get_TimelineRight(), fY1 - 1.f), COLOR_ROW_LINE);
	}

	// 이벤트 하나: 구간형은 막대 + 안쪽 이름, 시작 마커형은 마름모 + 오른쪽 이름. bSummary면 펼친 그룹 줄의 흐린 요약 (판정 없음)
	void Draw_Event(ImDrawList* pDraw, const TRACK_LAYOUT& tLayout, const ANIM_EVENT& tEvent, int32_t iEvent,
		float fY0, float fY1, bool bSelected, bool bSummary, std::vector<EVENT_HIT>* pOutHits)
	{
		const ANIM_EVENT_TYPE_DESC* pDesc = Find_AnimEventType(tEvent.strType);
		const ImU32 iBaseColor = nullptr != pDesc ? static_cast<ImU32>(pDesc->iColor) : static_cast<ImU32>(ANIM_UNKNOWN_EVENT_COLOR);
		const bool bSpan = nullptr == pDesc || ANIM_EVENT_SHAPE::SPAN == pDesc->eShape;	// 모르는 종류는 길이 그대로 막대로
		const bool bInvalid = Is_InvalidEvent(tEvent, tLayout.iFrameCount);

		// 범위를 벗어난 이벤트도 보이게 프레임 안으로 붙여 그리고 빨간 테두리로 표시한다
		const int32_t iBegin = std::clamp(tEvent.iFrame, 0, tLayout.iFrameCount);
		const int32_t iEnd = std::clamp(tEvent.Get_EndFrame(), iBegin, tLayout.iFrameCount);

		const float fPadY = bSummary ? (fY1 - fY0) * 0.32f : 3.f;
		const float fTop = fY0 + fPadY;
		const float fBottom = fY1 - fPadY - 1.f;
		const ImU32 iOutline = bInvalid ? COLOR_INVALID : (bSelected ? COLOR_SELECTED : With_Alpha(iBaseColor, 255));
		const float fOutlineThickness = (bSelected || bInvalid) ? 2.f : 1.f;

		const std::string strLabel = bSummary ? std::string() : Make_AnimEventLabel(tEvent);
		const float fTextY = (fTop + fBottom) * 0.5f - ImGui::GetFontSize() * 0.5f;

		if (bSpan)
		{
			const float fX0 = tLayout.Get_FrameX(iBegin);
			const float fX1 = (std::max)(tLayout.Get_FrameX(iEnd), fX0 + 3.f);
			pDraw->AddRectFilled(ImVec2(fX0, fTop), ImVec2(fX1, fBottom), With_Alpha(iBaseColor, bSummary ? 90 : 200), 3.f);
			if (!bSummary)
			{
				pDraw->AddRect(ImVec2(fX0, fTop), ImVec2(fX1, fBottom), iOutline, 3.f, 0, fOutlineThickness);

				// 이름은 막대 안쪽에만 (넘치면 잘린다)
				pDraw->PushClipRect(ImVec2(fX0 + 2.f, fTop), ImVec2(fX1 - 2.f, fBottom), true);
				Draw_ShadowText(pDraw, ImVec2((std::max)(fX0, tLayout.fTimelineX) + 5.f, fTextY), COLOR_TEXT, strLabel.c_str());
				pDraw->PopClipRect();
			}
			if (nullptr != pOutHits)
				pOutHits->push_back(EVENT_HIT{ iEvent, fX0, fX1, true });
		}
		else
		{
			const float fX = tLayout.Get_FrameX(iBegin);
			const float fRadius = (fBottom - fTop) * 0.5f;
			const float fCenterY = (fTop + fBottom) * 0.5f;
			const ImVec2 vTop(fX, fCenterY - fRadius), vRight(fX + fRadius, fCenterY), vBottom(fX, fCenterY + fRadius), vLeft(fX - fRadius, fCenterY);
			pDraw->AddQuadFilled(vTop, vRight, vBottom, vLeft, With_Alpha(iBaseColor, bSummary ? 110 : 230));
			if (!bSummary)
			{
				pDraw->AddQuad(vTop, vRight, vBottom, vLeft, iOutline, fOutlineThickness);
				Draw_ShadowText(pDraw, ImVec2(fX + fRadius + 4.f, fTextY), COLOR_TEXT, strLabel.c_str());
			}
			if (nullptr != pOutHits)
				pOutHits->push_back(EVENT_HIT{ iEvent, fX - fRadius, fX + fRadius, false });
		}
	}

	// 이름 칸 글자 (칸 밖으로 넘치면 자른다)
	void Draw_NameText(ImDrawList* pDraw, const TRACK_LAYOUT& tLayout, float fX, float fY0, float fY1, ImU32 iColor, const char* pText)
	{
		pDraw->PushClipRect(ImVec2(fX, fY0), ImVec2(tLayout.fTimelineX - 4.f, fY1), true);
		pDraw->AddText(ImVec2(fX, (fY0 + fY1) * 0.5f - ImGui::GetFontSize() * 0.5f), iColor, pText);
		pDraw->PopClipRect();
	}

	// 눈금자: ms 눈금 + 프레임 경계 짧은 눈금 + 반복 구간 띠 + 재생 위치 머리
	void Draw_Ruler(ImDrawList* pDraw, const TRACK_LAYOUT& tLayout, const ANIM_PLAY_SOURCE& tSource, float fPlayheadMs, float fY0, float fY1)
	{
		const ImVec2 vMin(tLayout.fTimelineX, fY0);
		const ImVec2 vMax(tLayout.Get_TimelineRight(), fY1);
		const float fHeight = fY1 - fY0;
		pDraw->AddRectFilled(vMin, vMax, COLOR_RULER_BG);
		pDraw->PushClipRect(vMin, vMax, true);

		// 프레임 경계 (짧은 눈금)
		float fPrevX = -FLT_MAX;
		for (int32_t i = 0; i <= tLayout.iFrameCount; ++i)
		{
			const float fX = tLayout.Get_FrameX(i);
			if (fX < vMin.x || fX > vMax.x || fX - fPrevX < MIN_GRID_SPACING_PX)
				continue;
			pDraw->AddLine(ImVec2(fX, fY1 - fHeight * 0.25f), ImVec2(fX, fY1), COLOR_RULER_MINOR);
			fPrevX = fX;
		}

		// 시간 눈금 + 숫자 (계산은 ms, 화면은 초)
		const int32_t iStep = Choose_TickStepMs(tLayout.fPixelsPerMs);
		const float fFirstMs = std::floor((std::max)(tLayout.fScrollMs, 0.f) / static_cast<float>(iStep)) * static_cast<float>(iStep);
		const float fLastMs = tLayout.To_Ms(vMax.x);
		char szText[32]{};
		for (float fMs = fFirstMs; fMs <= fLastMs; fMs += static_cast<float>(iStep))
		{
			const float fX = tLayout.To_X(fMs);
			pDraw->AddLine(ImVec2(fX, fY1 - fHeight * 0.5f), ImVec2(fX, fY1), COLOR_RULER_TICK);
			snprintf(szText, sizeof(szText), iStep >= 10 ? "%.2f초" : "%.3f초", fMs * 0.001f);	// 눈금이 10ms보다 촘촘하면 자릿수를 늘린다
			pDraw->AddText(ImVec2(fX + 3.f, fY0 + 1.f), COLOR_TEXT_DIM, szText);
		}

		// 반복 구간 (loopFrom ~ 끝)
		if (tSource.bLoop && tSource.iLoopFrom >= 0 && tSource.iLoopFrom < tLayout.iFrameCount)
		{
			const float fX0 = tLayout.Get_FrameX(tSource.iLoopFrom);
			const float fX1 = tLayout.Get_FrameX(tLayout.iFrameCount);
			pDraw->AddRectFilled(ImVec2(fX0, fY1 - 3.f), ImVec2(fX1, fY1), COLOR_LOOP);
		}

		// 재생 위치 머리 (아래를 향한 삼각형)
		const float fPlayX = tLayout.To_X(fPlayheadMs);
		const float fHalf = fHeight * 0.3f;
		pDraw->AddTriangleFilled(ImVec2(fPlayX - fHalf, fY0 + fHeight * 0.35f), ImVec2(fPlayX + fHalf, fY0 + fHeight * 0.35f), ImVec2(fPlayX, fY1), COLOR_PLAYHEAD);

		pDraw->PopClipRect();
	}

	// 프레임 줄: 프레임마다 ms 길이만큼의 칸, 안에 원작 스프라이트 번호 (클립 오류면 순서 번호)
	void Draw_FrameCells(ImDrawList* pDraw, const TRACK_LAYOUT& tLayout, const ANIM_TRACK_INPUT& tInput, float fY0, float fY1)
	{
		const ANIM_PLAY_SOURCE& tSource = *tInput.pSource;
		pDraw->PushClipRect(ImVec2(tLayout.fTimelineX, fY0), ImVec2(tLayout.Get_TimelineRight(), fY1), true);

		char szText[16]{};
		for (int32_t i = 0; i < tLayout.iFrameCount; ++i)
		{
			const float fX0 = tLayout.Get_FrameX(i);
			const float fX1 = tLayout.Get_FrameX(i + 1);
			if (fX1 < tLayout.fTimelineX || fX0 > tLayout.Get_TimelineRight())
				continue;

			const ImU32 iFill = (i == tInput.iPlayingFrame) ? COLOR_FRAME_PLAYING : ((i % 2) ? COLOR_FRAME_CELL_A : COLOR_FRAME_CELL_B);
			pDraw->AddRectFilled(ImVec2(fX0, fY0 + 2.f), ImVec2((std::max)(fX1 - 1.f, fX0 + 1.f), fY1 - 3.f), iFill);

			const bool bHasSprite = nullptr != tInput.pClip && i < tInput.pClip->Get_FrameCount();
			snprintf(szText, sizeof(szText), "%d", bHasSprite ? tInput.pClip->Get_SpriteIndex(i) : i);
			const ImVec2 vTextSize = ImGui::CalcTextSize(szText);
			if (vTextSize.x + 4.f <= fX1 - fX0)
			{
				pDraw->AddText(ImVec2((fX0 + fX1 - vTextSize.x) * 0.5f, (fY0 + fY1) * 0.5f - vTextSize.y * 0.5f - 0.5f),
					bHasSprite ? COLOR_TEXT : COLOR_TEXT_DIM, szText);
			}

			// 반복 시작 경계
			if (tSource.bLoop && i == tSource.iLoopFrom && i > 0)
				pDraw->AddLine(ImVec2(fX0, fY0), ImVec2(fX0, fY1), COLOR_LOOP, 2.f);
		}
		pDraw->PopClipRect();
	}

	// 타임라인 칸의 클릭·호버 처리. 바로 앞에 제출한 아이템(InvisibleButton)이 이 줄의 타임라인이어야 한다
	ROW_CLICK Handle_TimelineRowInput(const TRACK_LAYOUT& tLayout, const ANIM_PLAY_SOURCE& tSource,
		const std::vector<EVENT_HIT>& vecHits, ANIM_TRACK_STATE& tState)
	{
		ROW_CLICK tClick;
		if (!ImGui::IsItemHovered())
			return tClick;

		const float fMouseX = ImGui::GetIO().MousePos.x;

		// 나중에 그린 것(위에 보이는 것)부터 판정
		const EVENT_HIT* pHit = nullptr;
		ANIM_TRACK_DRAG eMode = ANIM_TRACK_DRAG::MOVE;
		for (auto iter = vecHits.rbegin(); iter != vecHits.rend(); ++iter)
		{
			if (fMouseX < iter->fX0 - EDGE_GRAB_PX || fMouseX > iter->fX1 + EDGE_GRAB_PX)
				continue;

			pHit = &(*iter);
			if (iter->bSpan)
			{
				// 좁은 막대는 안쪽을 이동용으로 남기고 바깥 가장자리만 길이 변경
				const bool bNarrow = iter->fX1 - iter->fX0 < EDGE_GRAB_PX * 3.f;
				if (bNarrow ? fMouseX < iter->fX0 : std::fabs(fMouseX - iter->fX0) <= EDGE_GRAB_PX)
					eMode = ANIM_TRACK_DRAG::RESIZE_BEGIN;
				else if (bNarrow ? fMouseX > iter->fX1 : std::fabs(fMouseX - iter->fX1) <= EDGE_GRAB_PX)
					eMode = ANIM_TRACK_DRAG::RESIZE_END;
			}
			break;
		}

		if (nullptr != pHit)
		{
			const ANIM_EVENT& tEvent = tSource.vecEvents[static_cast<size_t>(pHit->iEvent)];
			if (ANIM_TRACK_DRAG::MOVE != eMode)
				ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
			if (ANIM_TRACK_DRAG::NONE == tState.eDrag)
			{
				const ANIM_EVENT_TYPE_DESC* pDesc = Find_AnimEventType(tEvent.strType);
				ImGui::SetTooltip("%s\n프레임 %d ~ %d (%d프레임)%s%s", Make_AnimEventLabel(tEvent).c_str(),
					tEvent.iFrame, tEvent.Get_EndFrame() - 1, tEvent.iLength,
					nullptr == pDesc ? "\n(종류 표에 없는 종류)" : "",
					Is_InvalidEvent(tEvent, tLayout.iFrameCount) ? "\n(!) 클립 프레임 범위를 벗어남" : "");
			}
		}

		const float fMouseMs = tLayout.To_Ms(fMouseX);
		if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
		{
			if (nullptr != pHit)
			{
				const ANIM_EVENT& tEvent = tSource.vecEvents[static_cast<size_t>(pHit->iEvent)];
				tState.Select_Event(pHit->iEvent);
				tState.eDrag = eMode;
				tState.iDragEvent = pHit->iEvent;
				tState.iDragStartFrame = tEvent.iFrame;
				tState.iDragStartLength = tEvent.iLength;
				tState.iDragGrabOffset = tLayout.Find_FrameAt(fMouseMs) - tEvent.iFrame;
			}
			else
			{
				// 빈 곳: 선택 해제 + 재생 위치 이동
				tState.Clear_Selection();
				tState.eDrag = ANIM_TRACK_DRAG::SCRUB;
			}
		}
		else if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
		{
			if (nullptr != pHit)
			{
				tState.Select_Event(pHit->iEvent);
				tState.iMenuEvent = pHit->iEvent;
				tClick.bOpenEventMenu = true;
			}
			else
			{
				tState.iMenuFrame = tLayout.Find_FrameAt(fMouseMs);
				tClick.bOpenAddMenu = true;
			}
		}
		return tClick;
	}

	// 프레임 줄: 클릭 = 한 프레임 선택, 드래그 = 구간 선택, Shift+클릭 = 기준 프레임부터 구간 넓히기.
	// 고른 프레임으로 재생 위치도 옮겨 스프라이트를 바로 보이게 한다. 우클릭 = 그 프레임에 이벤트 추가
	ROW_CLICK Handle_FrameRowInput(const TRACK_LAYOUT& tLayout, const ANIM_TRACK_INPUT& tInput, ANIM_TRACK_STATE& tState, ANIM_TRACK_REQUEST& tRequest)
	{
		ROW_CLICK tClick;
		if (!ImGui::IsItemHovered())
			return tClick;

		const int32_t iFrame = tLayout.Find_FrameAt(tLayout.To_Ms(ImGui::GetIO().MousePos.x));
		if (ANIM_TRACK_DRAG::NONE == tState.eDrag)
		{
			const bool bHasSprite = nullptr != tInput.pClip && iFrame < tInput.pClip->Get_FrameCount();
			ImGui::SetTooltip("프레임 %d   스프라이트 %d   %.3f초\n클릭, 드래그: 구간 선택 / Shift+클릭: 구간 넓히기", iFrame,
				bHasSprite ? tInput.pClip->Get_SpriteIndex(iFrame) : -1, static_cast<float>(tInput.pSource->vecFrameMs[static_cast<size_t>(iFrame)]) * 0.001f);
		}

		if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
		{
			if (ImGui::GetIO().KeyShift && tState.Has_FrameSelection())
				tState.Select_Frames(tState.iFrameSelAnchor, iFrame);
			else
				tState.Select_Frames(iFrame, iFrame);
			tState.eDrag = ANIM_TRACK_DRAG::FRAME_SELECT;

			tRequest.bSeek = true;
			tRequest.fSeekMs = static_cast<float>(tLayout.vecStartMs[static_cast<size_t>(iFrame)]);
		}
		else if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
		{
			tState.iMenuFrame = iFrame;
			tClick.bOpenAddMenu = true;
		}
		return tClick;
	}

	// 드래그 진행: 마우스 위치를 프레임 경계에 붙여 요청으로 만든다. 버튼을 놓으면 끝
	void Update_Drag(const TRACK_LAYOUT& tLayout, const ANIM_PLAY_SOURCE& tSource, ANIM_TRACK_STATE& tState, ANIM_TRACK_REQUEST& tRequest)
	{
		if (ANIM_TRACK_DRAG::NONE == tState.eDrag)
			return;

		const bool bEventDrag = ANIM_TRACK_DRAG::SCRUB != tState.eDrag && ANIM_TRACK_DRAG::FRAME_SELECT != tState.eDrag;
		if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
		{
			tRequest.bEditEnded = bEventDrag;
			tState.eDrag = ANIM_TRACK_DRAG::NONE;
			tState.iDragEvent = -1;
			return;
		}

		const float fMouseMs = tLayout.To_Ms(ImGui::GetIO().MousePos.x);
		if (ANIM_TRACK_DRAG::SCRUB == tState.eDrag)
		{
			tRequest.bSeek = true;
			tRequest.fSeekMs = std::clamp(fMouseMs, 0.f, static_cast<float>(tLayout.iTotalMs));
			return;
		}
		if (ANIM_TRACK_DRAG::FRAME_SELECT == tState.eDrag)
		{
			const int32_t iFrame = tLayout.Find_FrameAt(fMouseMs);
			tState.Select_Frames(tState.iFrameSelAnchor, iFrame);
			tRequest.bSeek = true;
			tRequest.fSeekMs = static_cast<float>(tLayout.vecStartMs[static_cast<size_t>(iFrame)]);
			return;
		}

		if (tState.iDragEvent < 0 || tState.iDragEvent >= static_cast<int32_t>(tSource.vecEvents.size()))
		{
			tState.eDrag = ANIM_TRACK_DRAG::NONE;
			return;
		}

		const ANIM_EVENT& tEvent = tSource.vecEvents[static_cast<size_t>(tState.iDragEvent)];
		int32_t iFrame = tEvent.iFrame;
		int32_t iLength = tEvent.iLength;
		const int32_t iStartEnd = tState.iDragStartFrame + tState.iDragStartLength;

		switch (tState.eDrag)
		{
		case ANIM_TRACK_DRAG::MOVE:
			iLength = tState.iDragStartLength;
			iFrame = std::clamp(tLayout.Find_FrameAt(fMouseMs) - tState.iDragGrabOffset, 0, (std::max)(tLayout.iFrameCount - iLength, 0));
			break;
		case ANIM_TRACK_DRAG::RESIZE_BEGIN:
			iFrame = std::clamp(tLayout.Find_NearestBoundary(fMouseMs), 0, (std::max)(iStartEnd - 1, 0));
			iLength = iStartEnd - iFrame;
			ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
			break;
		case ANIM_TRACK_DRAG::RESIZE_END:
			iFrame = tState.iDragStartFrame;
			iLength = (std::max)(tLayout.Find_NearestBoundary(fMouseMs) - iFrame, 1);
			ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
			break;
		default:
			break;
		}

		if (iFrame != tEvent.iFrame || iLength != tEvent.iLength)
		{
			tRequest.bSpanChanged = true;
			tRequest.iSpanEvent = tState.iDragEvent;
			tRequest.iSpanFrame = iFrame;
			tRequest.iSpanLength = iLength;
		}
	}

	// 확대(Ctrl+휠, 마우스 위치 기준)·이동(Shift+휠, 가로 휠, 가운데 버튼 드래그)
	void Handle_ZoomPan(const TRACK_LAYOUT& tLayout, ANIM_TRACK_STATE& tState)
	{
		const ImGuiIO& tIO = ImGui::GetIO();
		const float fMouseX = tIO.MousePos.x;

		if (tIO.KeyCtrl && 0.f != tIO.MouseWheel)
		{
			const float fMouseMs = tLayout.To_Ms(fMouseX);
			tState.fPixelsPerMs = std::clamp(tState.fPixelsPerMs * std::pow(ZOOM_STEP, tIO.MouseWheel), MIN_PIXELS_PER_MS, MAX_PIXELS_PER_MS);
			tState.fScrollMs = fMouseMs - (fMouseX - tLayout.fTimelineX) / tState.fPixelsPerMs;	// 마우스 아래 시간이 그 자리에 남게
		}
		else if (tIO.KeyShift && 0.f != tIO.MouseWheel)
			tState.fScrollMs -= tIO.MouseWheel * PAN_STEP_PX / tState.fPixelsPerMs;
		else if (0.f != tIO.MouseWheelH)
			tState.fScrollMs -= tIO.MouseWheelH * PAN_STEP_PX / tState.fPixelsPerMs;

		if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0.f))
			tState.fScrollMs -= tIO.MouseDelta.x / tState.fPixelsPerMs;
	}

	// 재생 컨트롤: 재생/일시정지, 처음부터, 한 칸 이동, 미리보기 속도 (예전 "재생" 창)
	void Draw_TransportControls(const ANIM_TRACK_INPUT& tInput, ANIM_TRACK_REQUEST& tRequest)
	{
		ImGui::BeginDisabled(!tInput.bCanPlay);

		if (ImGui::Button(tInput.bPlaying ? "일시정지" : "재생", ImVec2(ImGui::GetFontSize() * 4.5f, 0.f)))
			tRequest.bTogglePlay = true;
		ImGui::SameLine();
		if (ImGui::Button("처음부터"))
			tRequest.bRestart = true;
		ImGui::SameLine();
		if (ImGui::Button("<"))
			tRequest.iStepFrames = -1;
		ImGui::SetItemTooltip("멈추고 한 프레임 뒤로");
		ImGui::SameLine();
		if (ImGui::Button(">"))
			tRequest.iStepFrames = 1;
		ImGui::SetItemTooltip("멈추고 한 프레임 앞으로");
		ImGui::SameLine();

		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.f);
		float fRate = tInput.fPlayRate;
		if (ImGui::SliderFloat("##PlayRate", &fRate, 0.1f, 4.f, "속도 %.2fx"))
		{
			tRequest.bPlayRateChanged = true;
			tRequest.fPlayRate = fRate;
		}
		ImGui::SetItemTooltip("툴 미리보기 전용 배율 (클립 배속과 곱해진다, 저장 안 됨). Ctrl+클릭으로 직접 입력");

		ImGui::EndDisabled();
	}

	// 종류 표 목록을 메뉴 항목으로. 고르면 요청에 넣는다 (도구 줄 버튼·빈 곳 우클릭 공용)
	void Draw_AddEventMenuItems(int32_t iFrame, ANIM_TRACK_REQUEST& tRequest)
	{
		ImGui::TextDisabled("프레임 %d에 추가", iFrame);
		ImGui::Separator();
		for (const ANIM_EVENT_TYPE_DESC& tDesc : Get_AnimEventTypes())
		{
			ImGui::ColorButton(tDesc.pType, ImGui::ColorConvertU32ToFloat4(static_cast<ImU32>(tDesc.iColor)),
				ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop, ImVec2(ImGui::GetFontSize(), ImGui::GetFontSize()));
			ImGui::SameLine();
			if (ImGui::MenuItem(tDesc.pLabel))
			{
				tRequest.strAddType = tDesc.pType;
				tRequest.iAddFrame = iFrame;
			}
			if (nullptr != tDesc.pHelp && '\0' != tDesc.pHelp[0])
				ImGui::SetItemTooltip("%s", tDesc.pHelp);
		}
	}

	// 이벤트 우클릭 메뉴: 삭제 (이름·값 편집은 인스펙터에서)
	void Draw_EventMenu(const ANIM_PLAY_SOURCE& tSource, const ANIM_TRACK_STATE& tState, ANIM_TRACK_REQUEST& tRequest)
	{
		if (!ImGui::BeginPopup(POPUP_EVENT))
			return;

		if (tState.iMenuEvent < 0 || tState.iMenuEvent >= static_cast<int32_t>(tSource.vecEvents.size()))
		{
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return;
		}

		const ANIM_EVENT& tEvent = tSource.vecEvents[static_cast<size_t>(tState.iMenuEvent)];
		ImGui::TextDisabled("%s   프레임 %d ~ %d", Make_AnimEventLabel(tEvent).c_str(), tEvent.iFrame, tEvent.Get_EndFrame() - 1);
		ImGui::Separator();
		if (ImGui::MenuItem("삭제", "Delete"))
			tRequest.iDeleteEvent = tState.iMenuEvent;

		ImGui::EndPopup();
	}
}

std::string Tool::Make_AnimEventLabel(const ANIM_EVENT& tEvent)
{
	const ANIM_EVENT_TYPE_DESC* pDesc = Find_AnimEventType(tEvent.strType);

	std::string strLabel = tEvent.strName;
	if (strLabel.empty())
		strLabel = nullptr != pDesc ? pDesc->pLabel : tEvent.strType;

	// 첫 번째 문자열 값(사운드 이름, 이펙트 이름 등)을 붙여 같은 종류끼리 구분되게 한다
	if (nullptr != pDesc)
	{
		for (const ANIM_PARAM_DESC& tParam : pDesc->vecParams)
		{
			if (ANIM_PARAM_KIND::STRING != tParam.eKind)
				continue;
			const std::string strValue = tEvent.Get_Str(tParam.pKey);
			if (!strValue.empty())
			{
				strLabel += " · ";
				strLabel += strValue;
			}
			break;
		}
	}
	return strLabel;
}

void Tool::Draw_AnimTrack(const ANIM_TRACK_INPUT& tInput, ANIM_TRACK_STATE& tState, ANIM_TRACK_REQUEST& tOutRequest)
{
	tOutRequest = ANIM_TRACK_REQUEST{};

	const ANIM_PLAY_SOURCE* pSource = tInput.pSource;
	if (nullptr == pSource || pSource->vecFrameMs.empty())
	{
		ImGui::TextDisabled("클립을 선택하세요 (프레임 나열이 한 번이라도 성공해야 트랙을 그립니다).");
		return;
	}

	const std::vector<ANIM_EVENT>& vecEvents = pSource->vecEvents;
	const int32_t iEventCount = static_cast<int32_t>(vecEvents.size());
	if (tState.iSelectedEvent >= iEventCount)
		tState.iSelectedEvent = -1;

	// ===== 시간 축 =====
	TRACK_LAYOUT tLayout;
	tLayout.iFrameCount = static_cast<int32_t>(pSource->vecFrameMs.size());
	// 프레임 수가 줄어 선택 구간이 범위를 벗어났으면 버린다
	if (tState.Has_FrameSelection() && tState.iFrameSelEnd >= tLayout.iFrameCount)
		tState.Clear_FrameSelection();
	tLayout.vecStartMs.resize(static_cast<size_t>(tLayout.iFrameCount) + 1, 0);
	for (int32_t i = 0; i < tLayout.iFrameCount; ++i)
		tLayout.vecStartMs[static_cast<size_t>(i) + 1] = tLayout.vecStartMs[static_cast<size_t>(i)] + pSource->vecFrameMs[static_cast<size_t>(i)];
	tLayout.iTotalMs = tLayout.vecStartMs.back();

	const float fFontSize = ImGui::GetFontSize();
	const float fNameW = fFontSize * 11.f;
	const float fRowH = ImGui::GetFrameHeight();
	const int32_t iAddFrame = std::clamp(tInput.iPlayingFrame, 0, tLayout.iFrameCount - 1);

	// ===== 도구 줄: 재생 컨트롤 | 이벤트 추가·맞춤 | 현재 위치 =====
	Draw_TransportControls(tInput, tOutRequest);
	ImGui::SameLine(0.f, fFontSize);

	bool bOpenAddMenu = false;
	if (ImGui::Button("+ 이벤트"))
	{
		tState.iMenuFrame = iAddFrame;
		bOpenAddMenu = true;
	}
	ImGui::SetItemTooltip("재생 위치(프레임 %d)에 이벤트 추가. 빈 곳 우클릭으로 그 자리에 추가할 수도 있다", iAddFrame);
	ImGui::SameLine();
	if (ImGui::Button("맞춤"))
		tState.bFitRequested = true;
	ImGui::SetItemTooltip("클립 전체가 보이게 확대 배율을 맞춘다");
	ImGui::SameLine();
	ImGui::TextDisabled("(?)");
	ImGui::SetItemTooltip(
		"막대 드래그: 이동 / 막대 양 끝 드래그: 길이\n"
		"프레임 줄 클릭·드래그: 프레임 구간 선택 (Shift+클릭: 넓히기)\n"
		"눈금자·빈 곳 클릭: 재생 위치 이동\n"
		"우클릭: 이벤트 메뉴(이름·삭제) / 빈 곳은 추가 메뉴\n"
		"Delete: 선택 이벤트 삭제\n"
		"Ctrl+휠: 확대 / Shift+휠, 가운데 버튼 드래그, 눈금자 위 스크롤바: 좌우 이동\n"
		"끄는 중에 마우스를 좌우 끝 밖으로 내밀면 그쪽으로 따라 움직인다");
	ImGui::SameLine(0.f, fFontSize);
	if (tInput.bCanPlay && nullptr != tInput.pClip)
	{
		const bool bHasSprite = tInput.iPlayingFrame >= 0 && tInput.iPlayingFrame < tInput.pClip->Get_FrameCount();
		ImGui::Text("프레임 %d / %d   스프라이트 %d   %.2f / %.2f초   반복 %d회%s",
			tInput.iPlayingFrame, tLayout.iFrameCount - 1, bHasSprite ? tInput.pClip->Get_SpriteIndex(tInput.iPlayingFrame) : -1,
			tInput.fPlayheadMs * 0.001f, static_cast<float>(tLayout.iTotalMs) * 0.001f, tInput.iLoopCount, tInput.bFinished ? "   (끝)" : "");
	}
	else
		ImGui::TextDisabled("클립 오류: 재생할 수 없습니다 (클립 속성의 오류 확인)");

	// 타임라인 폭: 아래 줄 영역은 세로 스크롤바를 항상 보이게 해 눈금자와 폭을 맞춘다
	ImVec2 vRulerMin = ImGui::GetCursorScreenPos();
	tLayout.fTimelineX = vRulerMin.x + fNameW;
	tLayout.fTimelineW = ImGui::GetContentRegionAvail().x - fNameW - ImGui::GetStyle().ScrollbarSize;
	if (tLayout.fTimelineW < fFontSize * 4.f)
	{
		ImGui::TextDisabled("창이 너무 좁습니다.");
		return;
	}

	if (tState.bFitRequested)
	{
		tState.fPixelsPerMs = tLayout.fTimelineW * 0.96f / static_cast<float>((std::max)(tLayout.iTotalMs, 1));
		tState.fScrollMs = 0.f;
		tState.bFitRequested = false;
	}
	tState.fPixelsPerMs = std::clamp(tState.fPixelsPerMs, MIN_PIXELS_PER_MS, MAX_PIXELS_PER_MS);
	const float fMaxScrollMs = (std::max)(static_cast<float>(tLayout.iTotalMs) - tLayout.fTimelineW / tState.fPixelsPerMs * 0.5f, 0.f);
	tState.fScrollMs = std::clamp(tState.fScrollMs, 0.f, fMaxScrollMs);

	// ===== 가로 스크롤바 (눈금자 위): 타임라인이 창보다 길 때 끌어서 좌우로 옮긴다. Shift+휠, 가운데 버튼 드래그와 같은 값 =====
	{
		const float fBarH = std::floor(fFontSize * 0.6f);
		const float fViewMs = tLayout.fTimelineW / tState.fPixelsPerMs;		// 한 화면에 보이는 길이
		const float fRangeMs = fMaxScrollMs + fViewMs;							// 스크롤로 볼 수 있는 전체 길이

		ImGui::SetCursorScreenPos(ImVec2(tLayout.fTimelineX, vRulerMin.y));
		ImGui::InvisibleButton("##HScroll", ImVec2(tLayout.fTimelineW, fBarH));
		const bool bBarActive = ImGui::IsItemActive();
		const bool bBarHovered = ImGui::IsItemHovered();
		if (bBarActive && fMaxScrollMs > 0.f)
		{
			// ponytail: 누른 자리가 보이는 구간의 가운데가 된다 (막대를 잡을 때 조금 튄다). 거슬리면 잡은 자리를 기억해 그만큼만 옮기기
			const float fRatio = (ImGui::GetIO().MousePos.x - tLayout.fTimelineX) / tLayout.fTimelineW;
			tState.fScrollMs = std::clamp(fRatio * fRangeMs - fViewMs * 0.5f, 0.f, fMaxScrollMs);
		}

		ImDrawList* pBarDraw = ImGui::GetWindowDrawList();
		const float fX0 = tLayout.fTimelineX + tState.fScrollMs / fRangeMs * tLayout.fTimelineW;
		const float fX1 = fX0 + fViewMs / fRangeMs * tLayout.fTimelineW;
		pBarDraw->AddRectFilled(ImVec2(tLayout.fTimelineX, vRulerMin.y), ImVec2(tLayout.fTimelineX + tLayout.fTimelineW, vRulerMin.y + fBarH),
			ImGui::GetColorU32(ImGuiCol_ScrollbarBg), fBarH * 0.5f);
		pBarDraw->AddRectFilled(ImVec2(fX0, vRulerMin.y), ImVec2(fX1, vRulerMin.y + fBarH),
			ImGui::GetColorU32(bBarActive ? ImGuiCol_ScrollbarGrabActive : (bBarHovered ? ImGuiCol_ScrollbarGrabHovered : ImGuiCol_ScrollbarGrab)), fBarH * 0.5f);

		vRulerMin.y += fBarH + 2.f;
	}

	tLayout.fPixelsPerMs = tState.fPixelsPerMs;
	tLayout.fScrollMs = tState.fScrollMs;

	// ===== 눈금자 =====
	ImDrawList* pDraw = ImGui::GetWindowDrawList();
	pDraw->AddRectFilled(vRulerMin, ImVec2(tLayout.fTimelineX, vRulerMin.y + fRowH), COLOR_NAME_BG);
	Draw_NameText(pDraw, tLayout, vRulerMin.x + 6.f, vRulerMin.y, vRulerMin.y + fRowH, COLOR_TEXT_DIM, pSource->strName.c_str());
	Draw_Ruler(pDraw, tLayout, *pSource, tInput.fPlayheadMs, vRulerMin.y, vRulerMin.y + fRowH);

	ImGui::SetCursorScreenPos(ImVec2(tLayout.fTimelineX, vRulerMin.y));
	ImGui::InvisibleButton("##Ruler", ImVec2(tLayout.fTimelineW, fRowH));
	bool bTrackHovered = ImGui::IsItemHovered();
	if (ImGui::IsItemActivated())
		tState.eDrag = ANIM_TRACK_DRAG::SCRUB;

	// ===== 줄 영역 (세로 스크롤) =====
	// Ctrl/Shift+휠은 확대·이동에 쓰므로 그동안 세로 스크롤을 끈다
	const ImGuiIO& tIO = ImGui::GetIO();
	ImGuiWindowFlags eChildFlags = ImGuiWindowFlags_AlwaysVerticalScrollbar;
	if (tIO.KeyCtrl || tIO.KeyShift)
		eChildFlags |= ImGuiWindowFlags_NoScrollWithMouse;

	ImGui::SetCursorScreenPos(ImVec2(vRulerMin.x, vRulerMin.y + fRowH));
	bool bOpenEventMenu = false;
	if (ImGui::BeginChild("##TrackRows", ImVec2(0.f, 0.f), ImGuiChildFlags_None, eChildFlags))
	{
		ImDrawList* pRowDraw = ImGui::GetWindowDrawList();
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.f));

		std::vector<EVENT_HIT> vecHits;
		auto Submit_Timeline = [&](const char* pID, float fY0)
		{
			ImGui::SetCursorScreenPos(ImVec2(tLayout.fTimelineX, fY0));
			ImGui::InvisibleButton(pID, ImVec2(tLayout.fTimelineW, fRowH));
			const ROW_CLICK tClick = Handle_TimelineRowInput(tLayout, *pSource, vecHits, tState);
			bOpenEventMenu |= tClick.bOpenEventMenu;
			bOpenAddMenu |= tClick.bOpenAddMenu;
		};

		// --- 프레임 줄 ---
		{
			const ImVec2 vRow = ImGui::GetCursorScreenPos();
			const float fY0 = vRow.y, fY1 = vRow.y + fRowH;
			Draw_RowBackground(pRowDraw, tLayout, vRow.x, fY0, fY1, COLOR_GROUP_BG, false);
			Draw_NameText(pRowDraw, tLayout, vRow.x + 6.f, fY0, fY1, COLOR_TEXT,
				nullptr != tInput.pClip ? "프레임 (스프라이트)" : "프레임 (나열 오류)");
			Draw_FrameCells(pRowDraw, tLayout, tInput, fY0, fY1);

			// 선택 구간 테두리
			if (tState.Has_FrameSelection())
			{
				pRowDraw->PushClipRect(ImVec2(tLayout.fTimelineX, fY0), ImVec2(tLayout.Get_TimelineRight(), fY1), true);
				pRowDraw->AddRect(ImVec2(tLayout.Get_FrameX(tState.iFrameSelBegin), fY0 + 1.f),
					ImVec2(tLayout.Get_FrameX(tState.iFrameSelEnd + 1), fY1 - 2.f), COLOR_FRAME_SELECTED, 2.f, 0, 2.f);
				pRowDraw->PopClipRect();
			}

			ImGui::SetCursorScreenPos(ImVec2(tLayout.fTimelineX, fY0));
			ImGui::InvisibleButton("##Frames", ImVec2(tLayout.fTimelineW, fRowH));
			bOpenAddMenu |= Handle_FrameRowInput(tLayout, tInput, tState, tOutRequest).bOpenAddMenu;
		}

		// --- 종류 그룹 줄 + 이벤트 줄 ---
		const std::vector<TRACK_GROUP> vecGroups = Build_Groups(vecEvents);
		if (vecGroups.empty())
			ImGui::TextDisabled("  이벤트가 없습니다. [+ 이벤트] 또는 빈 곳 우클릭으로 추가하세요.");

		for (const TRACK_GROUP& tGroup : vecGroups)
		{
			ImGui::PushID(tGroup.strType.c_str());
			const bool bCollapsed = tState.setCollapsedTypes.count(tGroup.strType) > 0;
			const ImU32 iTypeColor = nullptr != tGroup.pDesc ? static_cast<ImU32>(tGroup.pDesc->iColor) : static_cast<ImU32>(ANIM_UNKNOWN_EVENT_COLOR);

			// 그룹 줄: 접기 화살표 + 색 + 종류 이름 (개수). 접혀 있으면 이 줄에 모든 이벤트를 그린다
			{
				const ImVec2 vRow = ImGui::GetCursorScreenPos();
				const float fY0 = vRow.y, fY1 = vRow.y + fRowH;
				Draw_RowBackground(pRowDraw, tLayout, vRow.x, fY0, fY1, COLOR_GROUP_BG, true);

				const float fArrow = fFontSize * 0.3f;
				const ImVec2 vArrow(vRow.x + 10.f, (fY0 + fY1) * 0.5f);
				if (bCollapsed)
					pRowDraw->AddTriangleFilled(ImVec2(vArrow.x - fArrow * 0.6f, vArrow.y - fArrow), ImVec2(vArrow.x - fArrow * 0.6f, vArrow.y + fArrow), ImVec2(vArrow.x + fArrow, vArrow.y), COLOR_TEXT_DIM);
				else
					pRowDraw->AddTriangleFilled(ImVec2(vArrow.x - fArrow, vArrow.y - fArrow * 0.6f), ImVec2(vArrow.x + fArrow, vArrow.y - fArrow * 0.6f), ImVec2(vArrow.x, vArrow.y + fArrow), COLOR_TEXT_DIM);
				pRowDraw->AddRectFilled(ImVec2(vRow.x + 20.f, fY0 + fRowH * 0.3f), ImVec2(vRow.x + 20.f + fRowH * 0.4f, fY1 - fRowH * 0.3f), iTypeColor, 2.f);

				const std::string strTitle = std::string(Get_TypeLabel(tGroup)) + " (" + std::to_string(tGroup.vecEvents.size()) + ")";
				Draw_NameText(pRowDraw, tLayout, vRow.x + 26.f + fRowH * 0.4f, fY0, fY1, nullptr != tGroup.pDesc ? COLOR_TEXT : COLOR_TEXT_DIM, strTitle.c_str());

				ImGui::SetCursorScreenPos(vRow);
				if (ImGui::InvisibleButton("##Group", ImVec2(fNameW, fRowH)))
				{
					if (bCollapsed)
						tState.setCollapsedTypes.erase(tGroup.strType);
					else
						tState.setCollapsedTypes.insert(tGroup.strType);
				}
				if (nullptr == tGroup.pDesc)
					ImGui::SetItemTooltip("종류 표에 없는 종류 \"%s\" (값은 그대로 보존)", tGroup.strType.c_str());

				vecHits.clear();
				pRowDraw->PushClipRect(ImVec2(tLayout.fTimelineX, fY0), ImVec2(tLayout.Get_TimelineRight(), fY1), true);
				for (const int32_t iEvent : tGroup.vecEvents)
				{
					Draw_Event(pRowDraw, tLayout, vecEvents[static_cast<size_t>(iEvent)], iEvent, fY0, fY1,
						iEvent == tState.iSelectedEvent, !bCollapsed, bCollapsed ? &vecHits : nullptr);
				}
				pRowDraw->PopClipRect();
				Submit_Timeline("##GroupTimeline", fY0);
			}

			// 이벤트 줄 (펼쳤을 때): 줄 하나에 이벤트 하나
			if (!bCollapsed)
			{
				for (const int32_t iEvent : tGroup.vecEvents)
				{
					ImGui::PushID(iEvent);
					const ANIM_EVENT& tEvent = vecEvents[static_cast<size_t>(iEvent)];
					const bool bSelected = iEvent == tState.iSelectedEvent;

					const ImVec2 vRow = ImGui::GetCursorScreenPos();
					const float fY0 = vRow.y, fY1 = vRow.y + fRowH;
					Draw_RowBackground(pRowDraw, tLayout, vRow.x, fY0, fY1, bSelected ? COLOR_SELECTED_BG : COLOR_NAME_BG, true);

					std::string strName = Make_AnimEventLabel(tEvent);
					const bool bInvalid = Is_InvalidEvent(tEvent, tLayout.iFrameCount);
					if (bInvalid)
						strName = "(!) " + strName;
					Draw_NameText(pRowDraw, tLayout, vRow.x + 26.f, fY0, fY1, bInvalid ? COLOR_INVALID : COLOR_TEXT, strName.c_str());

					ImGui::SetCursorScreenPos(vRow);
					if (ImGui::InvisibleButton("##Name", ImVec2(fNameW, fRowH)))
						tState.Select_Event(iEvent);
					if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
					{
						tState.Select_Event(iEvent);
						tState.iMenuEvent = iEvent;
						bOpenEventMenu = true;
					}

					vecHits.clear();
					pRowDraw->PushClipRect(ImVec2(tLayout.fTimelineX, fY0), ImVec2(tLayout.Get_TimelineRight(), fY1), true);
					Draw_Event(pRowDraw, tLayout, tEvent, iEvent, fY0, fY1, bSelected, false, &vecHits);
					pRowDraw->PopClipRect();
					Submit_Timeline("##EventTimeline", fY0);
					ImGui::PopID();
				}
			}
			ImGui::PopID();
		}

		// 선택 구간 세로 띠 + 재생 위치 선: 보이는 줄 전체
		const ImVec2 vChildPos = ImGui::GetWindowPos();
		const ImVec2 vChildSize = ImGui::GetWindowSize();
		const float fPlayX = tLayout.To_X(tInput.fPlayheadMs);
		pRowDraw->PushClipRect(ImVec2(tLayout.fTimelineX, vChildPos.y), ImVec2(tLayout.Get_TimelineRight(), vChildPos.y + vChildSize.y), true);
		if (tState.Has_FrameSelection())
		{
			pRowDraw->AddRectFilled(ImVec2(tLayout.Get_FrameX(tState.iFrameSelBegin), vChildPos.y),
				ImVec2(tLayout.Get_FrameX(tState.iFrameSelEnd + 1), vChildPos.y + vChildSize.y), COLOR_FRAME_SEL_BAND);
		}
		pRowDraw->AddLine(ImVec2(fPlayX, vChildPos.y), ImVec2(fPlayX, vChildPos.y + vChildSize.y), COLOR_PLAYHEAD, 1.5f);
		pRowDraw->PopClipRect();

		bTrackHovered |= ImGui::IsWindowHovered();
		ImGui::PopStyleVar();
	}
	ImGui::EndChild();

	// ===== 줄 밖 공통 처리 =====
	Update_Drag(tLayout, *pSource, tState, tOutRequest);

	// 끄는 중에 마우스가 타임라인 좌우 끝을 넘으면 그쪽으로 흘려 보낸다 (화면 밖 칸까지 한 번에 끌 수 있게). 멀리 넘을수록 빠르다
	if (ANIM_TRACK_DRAG::NONE != tState.eDrag)
	{
		const float fRight = tLayout.fTimelineX + tLayout.fTimelineW;
		const float fOverPx = tIO.MousePos.x < tLayout.fTimelineX ? tIO.MousePos.x - tLayout.fTimelineX : (std::max)(tIO.MousePos.x - fRight, 0.f);
		tState.fScrollMs += fOverPx * AUTO_SCROLL_PER_SEC * tIO.DeltaTime / tState.fPixelsPerMs;
	}
	if (bTrackHovered)
		Handle_ZoomPan(tLayout, tState);

	// Delete: 트랙 창에 포커스가 있고 글자 입력 중이 아닐 때
	if (tState.iSelectedEvent >= 0 && !tIO.WantTextInput
		&& ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Delete, false))
	{
		tOutRequest.iDeleteEvent = tState.iSelectedEvent;
	}

	if (bOpenEventMenu)
		ImGui::OpenPopup(POPUP_EVENT);
	if (bOpenAddMenu)
		ImGui::OpenPopup(POPUP_ADD);

	Draw_EventMenu(*pSource, tState, tOutRequest);
	if (ImGui::BeginPopup(POPUP_ADD))
	{
		Draw_AddEventMenuItems(tState.iMenuFrame, tOutRequest);
		ImGui::EndPopup();
	}
}
