#include "pch.h"
#include "CAnimInspectorWidget.h"

#include "CAnimEventType.h"
#include "CAnimTrackWidget.h"	// Make_AnimEventLabel (트랙과 같은 표시 이름)

USING(Tool)

namespace
{
	constexpr ImU32		COLOR_ERROR_TEXT	= IM_COL32(255, 110, 110, 255);
	constexpr ImU32		COLOR_CURRENT_ROW	= IM_COL32(70, 110, 170, 140);
	constexpr size_t	STRING_BUFFER_SIZE	= 256;

	// 방금 그린 입력칸에서 손을 뗐으면 Undo 합치기를 끝내게 한다
	void Check_EditEnded(ANIM_INSPECTOR_REQUEST& tRequest)
	{
		if (ImGui::IsItemDeactivated())
			tRequest.bEditEnded = true;
	}

	void Copy_ToBuffer(char* pBuffer, size_t iBufferSize, const std::string& strText)
	{
		const size_t iLength = (std::min)(strText.size(), iBufferSize - 1);
		memcpy(pBuffer, strText.data(), iLength);
		pBuffer[iLength] = '\0';
	}

	// 스키마 파라미터 하나. 값 타입에 맞는 입력 위젯을 고른다.
	// 입력 중인 칸은 ImGui가 자체 버퍼를 쓰므로 매 프레임 문서 값으로 다시 채워도 타이핑이 끊기지 않는다
	void Draw_ParamInput(const ANIM_EVENT& tEvent, int32_t iEvent, const ANIM_PARAM_DESC& tParam, ANIM_INSPECTOR_REQUEST& tRequest)
	{
		ImGui::PushID(tParam.pKey);
		const std::string strMergeKey = std::string("event_param:") + std::to_string(iEvent) + ":" + tParam.pKey;
		const bool bHasRange = tParam.fMin < tParam.fMax;
		bool bChanged = false;
		float fNewValue = 0.f;

		switch (tParam.eKind)
		{
		case ANIM_PARAM_KIND::NUMBER:
		{
			fNewValue = tEvent.Get_Num(tParam.pKey, tParam.fDefault);
			bChanged = ImGui::DragFloat(tParam.pLabel, &fNewValue, tParam.fStep, tParam.fMin, tParam.fMax, "%.2f",
				bHasRange ? ImGuiSliderFlags_AlwaysClamp : ImGuiSliderFlags_None);
			break;
		}
		case ANIM_PARAM_KIND::INTEGER:
		{
			int32_t iValue = static_cast<int32_t>(std::lround(tEvent.Get_Num(tParam.pKey, tParam.fDefault)));
			bChanged = ImGui::DragInt(tParam.pLabel, &iValue, 1.f, static_cast<int32_t>(tParam.fMin), static_cast<int32_t>(tParam.fMax), "%d",
				bHasRange ? ImGuiSliderFlags_AlwaysClamp : ImGuiSliderFlags_None);
			fNewValue = static_cast<float>(iValue);
			break;
		}
		case ANIM_PARAM_KIND::BOOL:
		{
			bool bValue = 0.f != tEvent.Get_Num(tParam.pKey, tParam.fDefault);
			bChanged = ImGui::Checkbox(tParam.pLabel, &bValue);
			fNewValue = bValue ? 1.f : 0.f;
			break;
		}
		case ANIM_PARAM_KIND::STRING:
		{
			char szValue[STRING_BUFFER_SIZE]{};
			Copy_ToBuffer(szValue, sizeof(szValue), tEvent.Get_Str(tParam.pKey, tParam.pDefaultStr));
			if (ImGui::InputText(tParam.pLabel, szValue, sizeof(szValue)))
			{
				tRequest.iEvent = iEvent;
				tRequest.bStrChanged = true;
				tRequest.strKey = tParam.pKey;
				tRequest.strStr = szValue;
				tRequest.strMergeKey = strMergeKey;
			}
			break;
		}
		}

		if (bChanged)
		{
			tRequest.iEvent = iEvent;
			tRequest.bNumChanged = true;
			tRequest.strKey = tParam.pKey;
			tRequest.fNum = fNewValue;
			tRequest.strMergeKey = strMergeKey;
		}
		if (nullptr != tParam.pHelp && '\0' != tParam.pHelp[0])
			ImGui::SetItemTooltip("%s", tParam.pHelp);
		Check_EditEnded(tRequest);
		ImGui::PopID();
	}

	// 스키마에 없는 키 (표에서 지운 키, 오타 등): 읽기 전용으로 보여 주고 값은 보존한다
	void Draw_UnknownParams(const ANIM_EVENT& tEvent, const ANIM_EVENT_TYPE_DESC* pDesc)
	{
		std::vector<std::string> vecLines;
		for (const auto& [strKey, fValue] : tEvent.mapNums)
		{
			if (nullptr == pDesc || nullptr == pDesc->Find_Param(strKey))
				vecLines.push_back(strKey + " = " + std::to_string(fValue));
		}
		for (const auto& [strKey, strValue] : tEvent.mapStrs)
		{
			if (nullptr == pDesc || nullptr == pDesc->Find_Param(strKey))
				vecLines.push_back(strKey + " = \"" + strValue + "\"");
		}
		if (vecLines.empty())
			return;

		std::sort(vecLines.begin(), vecLines.end());	// unordered_map 순서는 매번 달라질 수 있어 정렬해서 보여 준다
		ImGui::SeparatorText("스키마에 없는 값 (보존)");
		for (const std::string& strLine : vecLines)
			ImGui::TextDisabled("%s", strLine.c_str());
	}

	// 이벤트 하나: 종류, 이름, 위치(읽기 전용), 스키마 값
	void Draw_EventInspector(const ANIM_PLAY_SOURCE& tSource, int32_t iEvent, ANIM_INSPECTOR_REQUEST& tRequest)
	{
		const ANIM_EVENT& tEvent = tSource.vecEvents[static_cast<size_t>(iEvent)];
		const ANIM_EVENT_TYPE_DESC* pDesc = Find_AnimEventType(tEvent.strType);
		const ImU32 iColor = nullptr != pDesc ? static_cast<ImU32>(pDesc->iColor) : static_cast<ImU32>(ANIM_UNKNOWN_EVENT_COLOR);

		// 종류
		ImGui::ColorButton("##TypeColor", ImGui::ColorConvertU32ToFloat4(iColor),
			ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop, ImVec2(ImGui::GetFontSize(), ImGui::GetFontSize()));
		ImGui::SameLine();
		if (nullptr != pDesc)
		{
			ImGui::Text("%s  (%s)", pDesc->pLabel, pDesc->pType);
			if (nullptr != pDesc->pHelp && '\0' != pDesc->pHelp[0])
				ImGui::TextDisabled("%s", pDesc->pHelp);
		}
		else
			ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "종류 표에 없는 종류 \"%s\" (값은 보존)", tEvent.strType.c_str());

		// 이름: 비우면 트랙에 종류 이름이 보인다
		char szName[STRING_BUFFER_SIZE]{};
		Copy_ToBuffer(szName, sizeof(szName), tEvent.strName);
		if (ImGui::InputTextWithHint("이름", nullptr != pDesc ? pDesc->pLabel : tEvent.strType.c_str(), szName, sizeof(szName)))
		{
			tRequest.iEvent = iEvent;
			tRequest.bNameChanged = true;
			tRequest.strName = szName;
			tRequest.strMergeKey = "event_name:" + std::to_string(iEvent);
		}
		ImGui::SetItemTooltip("같은 종류를 구분하는 이름 (예: hit_1). 비우면 종류 이름으로 표시");
		Check_EditEnded(tRequest);

		// 위치: 트랙 드래그로만 바꾼다 (한 기능은 한 창에만)
		const int32_t iFrameCount = static_cast<int32_t>(tSource.vecFrameMs.size());
		const bool bInvalid = tEvent.iFrame < 0 || tEvent.iLength < 1 || tEvent.Get_EndFrame() > iFrameCount;
		ImGui::TextDisabled("위치: 프레임 %d ~ %d (%d프레임)   트랙에서 드래그로 변경", tEvent.iFrame, tEvent.Get_EndFrame() - 1, tEvent.iLength);
		if (bInvalid)
			ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "(!) 클립 프레임 범위(0~%d)를 벗어났습니다", iFrameCount - 1);

		// 값
		if (nullptr != pDesc && !pDesc->vecParams.empty())
		{
			ImGui::SeparatorText("값");
			for (const ANIM_PARAM_DESC& tParam : pDesc->vecParams)
				Draw_ParamInput(tEvent, iEvent, tParam, tRequest);
		}
		Draw_UnknownParams(tEvent, pDesc);
	}

	// 프레임 구간: 일괄 ms, 구간 속도, 프레임별 ms 표
	void Draw_FrameInspector(const ANIM_INSPECTOR_INPUT& tInput, ANIM_INSPECTOR_STATE& tState, ANIM_INSPECTOR_REQUEST& tRequest)
	{
		const ANIM_PLAY_SOURCE& tSource = *tInput.pSource;
		const int32_t iBegin = tInput.iFrameSelBegin;
		const int32_t iEnd = tInput.iFrameSelEnd;

		int32_t iSumMs = 0;
		for (int32_t i = iBegin; i <= iEnd; ++i)
			iSumMs += tSource.vecFrameMs[static_cast<size_t>(i)];
		ImGui::Text("프레임 %d ~ %d   (%d프레임, %.3f초)", iBegin, iEnd, iEnd - iBegin + 1, static_cast<float>(iSumMs) * 0.001f);

		const float fInputW = ImGui::GetFontSize() * 7.f;

		// 구간 시간 일괄. 화면은 초, 데이터는 ms (0.1초 = 100ms)
		ImGui::SetNextItemWidth(fInputW);
		float fSegmentSec = static_cast<float>(tState.iSegmentMs) * 0.001f;
		if (ImGui::InputFloat("##SegmentSec", &fSegmentSec, 0.f, 0.f, "%.3f초"))
			tState.iSegmentMs = static_cast<int32_t>(std::lround(fSegmentSec * 1000.f));
		tState.iSegmentMs = std::clamp(tState.iSegmentMs, CAnimClip::MIN_FRAME_MS, CAnimClip::MAX_FRAME_MS);
		ImGui::SameLine();
		if (ImGui::Button("시간 일괄 적용"))
		{
			tRequest.bApplySegmentMs = true;
			tRequest.iSegmentMs = tState.iSegmentMs;
		}
		ImGui::SetItemTooltip("선택 구간의 칸 시간을 모두 이 값(초)으로");

		// 구간 속도
		ImGui::SetNextItemWidth(fInputW);
		ImGui::DragFloat("##SegmentSpeed", &tState.fSegmentSpeed, 0.01f, CAnimClip::MIN_SPEED, CAnimClip::MAX_SPEED, "x%.2f", ImGuiSliderFlags_AlwaysClamp);
		ImGui::SameLine();
		if (ImGui::Button("구간 속도 적용"))
		{
			tRequest.bApplySegmentSpeed = true;
			tRequest.fSegmentSpeed = tState.fSegmentSpeed;
		}
		ImGui::SetItemTooltip("선택 구간을 이 배율만큼 빠르게 (ms ÷ 배율, 반올림). 배율 자체는 저장하지 않는다. 되돌리기는 Ctrl+Z");

		// 프레임별 ms 표 (선택 구간만). 구간이 길 수 있어 보이는 줄만 그린다
		constexpr ImGuiTableFlags eTableFlags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY;
		if (ImGui::BeginTable("##FrameMs", 3, eTableFlags, ImVec2(0.f, ImGui::GetContentRegionAvail().y)))
		{
			ImGui::TableSetupScrollFreeze(0, 1);
			ImGui::TableSetupColumn("순서", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 3.f);
			ImGui::TableSetupColumn("스프라이트", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 5.f);
			ImGui::TableSetupColumn("시간 (초)", ImGuiTableColumnFlags_WidthStretch);
			ImGui::TableHeadersRow();

			ImGuiListClipper tClipper;
			tClipper.Begin(iEnd - iBegin + 1);
			while (tClipper.Step())
			{
				for (int32_t iRow = tClipper.DisplayStart; iRow < tClipper.DisplayEnd; ++iRow)
				{
					const int32_t i = iBegin + iRow;
					ImGui::TableNextRow();
					if (i == tInput.iPlayingFrame)
						ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg1, COLOR_CURRENT_ROW);

					ImGui::TableNextColumn();
					ImGui::Text("%d", i);
					if (tSource.bLoop && i == tSource.iLoopFrom && i > 0)
						ImGui::SetItemTooltip("반복 시작");

					ImGui::TableNextColumn();
					// 나열 입력 중 오류면 클립이 없어 번호를 알 수 없다
					if (nullptr != tInput.pClip && i < tInput.pClip->Get_FrameCount())
						ImGui::Text("%d", tInput.pClip->Get_SpriteIndex(i));
					else
						ImGui::TextDisabled("?");

					ImGui::TableNextColumn();
					ImGui::PushID(i);
					float fSec = static_cast<float>(tSource.vecFrameMs[static_cast<size_t>(i)]) * 0.001f;
					ImGui::SetNextItemWidth(-FLT_MIN);
					if (ImGui::DragFloat("##Sec", &fSec, 0.001f, CAnimClip::MIN_FRAME_MS * 0.001f, CAnimClip::MAX_FRAME_MS * 0.001f, "%.3f초", ImGuiSliderFlags_AlwaysClamp))
					{
						tRequest.bFrameMsChanged = true;
						tRequest.iFrame = i;
						tRequest.iFrameMs = static_cast<int32_t>(std::lround(fSec * 1000.f));
						tRequest.strMergeKey = "frame_ms:" + std::to_string(i);
					}
					Check_EditEnded(tRequest);
					ImGui::PopID();
				}
			}
			ImGui::EndTable();
		}
	}
}

void Tool::Draw_AnimInspector(const ANIM_INSPECTOR_INPUT& tInput, ANIM_INSPECTOR_STATE& tState, ANIM_INSPECTOR_REQUEST& tOutRequest)
{
	tOutRequest = ANIM_INSPECTOR_REQUEST{};

	const ANIM_PLAY_SOURCE* pSource = tInput.pSource;
	if (nullptr == pSource)
	{
		ImGui::TextDisabled("클립을 선택하세요.");
		return;
	}

	const int32_t iEventCount = static_cast<int32_t>(pSource->vecEvents.size());
	const int32_t iFrameCount = static_cast<int32_t>(pSource->vecFrameMs.size());

	if (tInput.iSelectedEvent >= 0 && tInput.iSelectedEvent < iEventCount)
	{
		Draw_EventInspector(*pSource, tInput.iSelectedEvent, tOutRequest);
		return;
	}

	if (tInput.iFrameSelBegin >= 0 && tInput.iFrameSelBegin <= tInput.iFrameSelEnd && tInput.iFrameSelEnd < iFrameCount)
	{
		Draw_FrameInspector(tInput, tState, tOutRequest);
		return;
	}

	ImGui::TextDisabled("트랙에서 이벤트나 프레임 구간을 선택하세요.");
	ImGui::TextDisabled("(프레임 줄 클릭·드래그 = 구간 선택)");
	ImGui::BeginDisabled(iFrameCount <= 0);
	if (ImGui::Button("전체 프레임 선택"))
		tOutRequest.bSelectAllFrames = true;
	ImGui::EndDisabled();
}
