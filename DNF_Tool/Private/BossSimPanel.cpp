#include "pch.h"
#include "BossSimPanel.h"
#include "CBossSimState.h"

USING(Tool)

namespace
{
	constexpr const char*	CATEGORY_NAMES[]	= { "강", "중", "약" };
	constexpr ImU32			CATEGORY_COLORS[]	= {
		IM_COL32(220, 90, 80, 255),		// 강
		IM_COL32(230, 180, 60, 255),	// 중
		IM_COL32(110, 190, 110, 255),	// 약
	};
	static_assert(std::size(CATEGORY_NAMES) == BOSS_SELECT_STATS::CATEGORY_COUNT, "카테고리 이름 수가 PATTERN_CATEGORY와 다르다");
	static_assert(std::size(CATEGORY_COLORS) == BOSS_SELECT_STATS::CATEGORY_COUNT, "카테고리 색 수가 PATTERN_CATEGORY와 다르다");
	constexpr ImU32			COLOR_FAIL			= IM_COL32(110, 110, 110, 255);
	constexpr ImU32			COLOR_ERROR_TEXT	= IM_COL32(255, 110, 110, 255);
	constexpr ImU32			COLOR_WARN_TEXT		= IM_COL32(255, 200, 90, 255);

	constexpr uint32		RUN_COUNTS[]		= { 1, 100, 10000 };

	const char* Get_CategoryName(Shared::PATTERN_CATEGORY eCategory)
	{
		const size_t iIndex = static_cast<size_t>(eCategory);
		return iIndex < std::size(CATEGORY_NAMES) ? CATEGORY_NAMES[iIndex] : "?";
	}

	ImU32 Get_CategoryColor(Shared::PATTERN_CATEGORY eCategory)
	{
		const size_t iIndex = static_cast<size_t>(eCategory);
		return iIndex < std::size(CATEGORY_COLORS) ? CATEGORY_COLORS[iIndex] : COLOR_FAIL;
	}

	// ImGui 입력칸은 char 버퍼가 필요하다. 바뀌면 strText에 넣고 true
	// (CCharacterTool에도 같은 함수가 있다. 세 번째 사용처가 생기면 공용 위젯으로 뺀다)
	bool Input_String(const char* pLabel, std::string& strText, float fWidth)
	{
		char szBuffer[64]{};
		strncpy_s(szBuffer, strText.c_str(), _TRUNCATE);

		ImGui::SetNextItemWidth(fWidth);
		if (!ImGui::InputText(pLabel, szBuffer, sizeof(szBuffer)))
			return false;

		strText = szBuffer;
		return true;
	}

	// 조건 하나 (이름 + 값). 바뀌면 true
	bool Edit_Condition(Shared::CONDITION_REF& tCondition)
	{
		bool bChanged = Input_String("##Name", tCondition.strName, 70.f);
		ImGui::SameLine();
		ImGui::SetNextItemWidth(55.f);
		bChanged |= ImGui::DragFloat("##Param", &tCondition.fParam, 0.01f, 0.f, 0.f, "%.2f");
		return bChanged;
	}

	// 항목 한 줄. 바뀌면 true, 삭제를 누르면 bDelete = true
	bool Edit_EntryRow(Shared::PATTERN_ENTRY& tEntry, bool& bDelete)
	{
		bool bChanged = false;

		ImGui::TableNextColumn();
		bChanged |= Input_String("##ID", tEntry.strPatternID, -FLT_MIN);

		ImGui::TableNextColumn();
		int32 iCategory = static_cast<int32>(tEntry.eCategory);
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::Combo("##Category", &iCategory, CATEGORY_NAMES, static_cast<int32>(std::size(CATEGORY_NAMES))))
		{
			tEntry.eCategory = static_cast<Shared::PATTERN_CATEGORY>(iCategory);
			bChanged = true;
		}

		// 가중치 0도 넣을 수 있게 둔다 (Create의 오류 확인용)
		ImGui::TableNextColumn();
		int32 iWeight = static_cast<int32>(tEntry.iWeight);
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::DragInt("##Weight", &iWeight, 0.1f, 0, 100))
		{
			tEntry.iWeight = static_cast<uint32>((std::max)(iWeight, 0));
			bChanged = true;
		}

		ImGui::TableNextColumn();
		bChanged |= ImGui::Checkbox("##Once", &tEntry.isOnce);

		// 끼어들기: 체크하면 조건 하나
		ImGui::TableNextColumn();
		bool bTrigger = tEntry.trigger.has_value();
		if (ImGui::Checkbox("##HasTrigger", &bTrigger))
		{
			if (bTrigger)
				tEntry.trigger = Shared::CONDITION_REF{ "HpBelow", 0.5f };
			else
				tEntry.trigger.reset();
			bChanged = true;
		}
		if (tEntry.trigger.has_value())
		{
			ImGui::SameLine();
			ImGui::PushID("Trigger");
			bChanged |= Edit_Condition(*tEntry.trigger);
			ImGui::PopID();
		}

		// 자격 조건 목록 (AND)
		ImGui::TableNextColumn();
		size_t iRemove = tEntry.vecRequires.size();
		for (size_t i = 0; i < tEntry.vecRequires.size(); ++i)
		{
			ImGui::PushID(static_cast<int32>(i));
			bChanged |= Edit_Condition(tEntry.vecRequires[i]);
			ImGui::SameLine();
			if (ImGui::SmallButton("x"))
				iRemove = i;
			ImGui::PopID();
		}
		if (iRemove < tEntry.vecRequires.size())
		{
			tEntry.vecRequires.erase(tEntry.vecRequires.begin() + iRemove);
			bChanged = true;
		}
		if (ImGui::SmallButton("+ 조건"))
		{
			tEntry.vecRequires.push_back(Shared::CONDITION_REF{ "Near", 200.f });
			bChanged = true;
		}

		ImGui::TableNextColumn();
		ImGui::SetNextItemWidth(-FLT_MIN);
		bChanged |= ImGui::DragInt("##Priority", &tEntry.iPriority, 0.1f);

		ImGui::TableNextColumn();
		if (ImGui::SmallButton("삭제"))
			bDelete = true;

		return bChanged;
	}

	void Draw_EntrySection(CBossSimState& rState)
	{
		ImGui::SeparatorText("항목");
		ImGui::TextDisabled("조건 이름: HpBelow, HpAbove (값 = HP 비율), Near, Far (값 = 거리) [임시]");

		const std::vector<Shared::PATTERN_ENTRY>& vecEntries = rState.Get_EditEntries();
		std::optional<size_t> optDelete;

		constexpr ImGuiTableFlags eFlags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit;
		if (ImGui::BeginTable("##Entries", 8, eFlags))
		{
			ImGui::TableSetupColumn("ID", ImGuiTableColumnFlags_WidthFixed, 60.f);
			ImGui::TableSetupColumn("카테고리", ImGuiTableColumnFlags_WidthFixed, 55.f);
			ImGui::TableSetupColumn("가중치", ImGuiTableColumnFlags_WidthFixed, 45.f);
			ImGui::TableSetupColumn("한 번만");
			ImGui::TableSetupColumn("끼어들기 (이름, 값)");
			ImGui::TableSetupColumn("자격 조건 (모두 참)");
			ImGui::TableSetupColumn("우선순위", ImGuiTableColumnFlags_WidthFixed, 50.f);
			ImGui::TableSetupColumn("");
			ImGui::TableHeadersRow();

			for (size_t i = 0; i < vecEntries.size(); ++i)
			{
				ImGui::TableNextRow();
				ImGui::PushID(static_cast<int32>(i));

				// 사본을 편집하고, 바뀌었을 때만 상태의 메서드로 넘긴다
				Shared::PATTERN_ENTRY tRow = vecEntries[i];
				bool bDelete = false;
				if (Edit_EntryRow(tRow, bDelete))
					rState.Modify_EditEntries([i, &tRow](std::vector<Shared::PATTERN_ENTRY>& vecEdit) { vecEdit[i] = tRow; });
				if (bDelete)
					optDelete = i;

				ImGui::PopID();
			}
			ImGui::EndTable();
		}

		if (optDelete.has_value())
			rState.Modify_EditEntries([iIndex = *optDelete](std::vector<Shared::PATTERN_ENTRY>& vecEdit) { vecEdit.erase(vecEdit.begin() + iIndex); });

		if (ImGui::Button("항목 추가"))
		{
			rState.Modify_EditEntries([](std::vector<Shared::PATTERN_ENTRY>& vecEdit) {
				Shared::PATTERN_ENTRY tEntry;
				tEntry.strPatternID = "P" + std::to_string(vecEdit.size() + 1);
				tEntry.eCategory = Shared::PATTERN_CATEGORY::Medium;
				vecEdit.push_back(tEntry);
			});
		}
		ImGui::SameLine();
		if (ImGui::Button("기본 항목으로"))
			rState.Restore_DefaultEntries();
		ImGui::SameLine();
		if (ImGui::Button("선택기 다시 만들기"))
			rState.Rebuild_Selector();

		if (rState.Is_EditDirty())
		{
			ImGui::PushStyleColor(ImGuiCol_Text, COLOR_WARN_TEXT);
			ImGui::TextUnformatted("편집 내용이 선택기에 반영되지 않음 (다시 만들기)");
			ImGui::PopStyleColor();
		}
		if (!rState.Has_Selector())
		{
			ImGui::PushStyleColor(ImGuiCol_Text, COLOR_ERROR_TEXT);
			ImGui::TextWrapped("선택기 생성 실패: %s", rState.Get_BuildError().c_str());
			ImGui::PopStyleColor();
		}
	}

	void Draw_RunSection(CBossSimState& rState)
	{
		ImGui::SeparatorText("문맥·실행");

		// 문맥은 N회 동안 고정이다
		Shared::SELECT_CONTEXT tContext = rState.Get_Context();
		bool bContextChanged = false;
		ImGui::SetNextItemWidth(200.f);
		bContextChanged |= ImGui::SliderFloat("HP 비율", &tContext.fHPRatio, 0.f, 1.f, "%.2f");
		ImGui::SetNextItemWidth(200.f);
		bContextChanged |= ImGui::DragFloat("가장 가까운 거리", &tContext.fNearestPlayerDist, 1.f, 0.f, 5000.f, "%.0f");
		int32 iTick = static_cast<int32>(tContext.iTick);
		ImGui::SetNextItemWidth(200.f);
		if (ImGui::DragInt("틱", &iTick, 1.f, 0, INT32_MAX))
		{
			tContext.iTick = static_cast<uint32>((std::max)(iTick, 0));
			bContextChanged = true;
		}
		if (bContextChanged)
			rState.Set_Context(tContext);

		uint32 iSeed = rState.Get_Seed();
		ImGui::SetNextItemWidth(200.f);
		if (ImGui::InputScalar("시드", ImGuiDataType_U32, &iSeed))
			rState.Set_Seed(iSeed);

		// 횟수는 창마다 하나라 ImGui 상태 저장소에 둔다 (상태 타입에 넣을 정도의 값이 아니다)
		ImGuiStorage* pStorage = ImGui::GetStateStorage();
		const ImGuiID iCountKey = ImGui::GetID("RunCountIndex");
		int32 iCountIndex = pStorage->GetInt(iCountKey, 0);
		for (int32 i = 0; i < static_cast<int32>(std::size(RUN_COUNTS)); ++i)
		{
			if (i > 0)
				ImGui::SameLine();
			char szLabel[16]{};
			sprintf_s(szLabel, "%u회", RUN_COUNTS[i]);
			if (ImGui::RadioButton(szLabel, iCountIndex == i))
				pStorage->SetInt(iCountKey, i);
		}
		iCountIndex = std::clamp(pStorage->GetInt(iCountKey, 0), 0, static_cast<int32>(std::size(RUN_COUNTS)) - 1);
		const uint32 iCount = RUN_COUNTS[iCountIndex];

		ImGui::BeginDisabled(!rState.Has_Selector());
		if (ImGui::Button("실행"))
			rState.Run_Select(iCount);
		ImGui::SameLine();
		if (ImGui::Button("Reset 후 실행"))
			rState.Reset_AndRun(iCount);
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::TextDisabled("(Reset 후 실행: 선택기 처음 상태 + 시드로 난수 다시. 같은 시드 = 같은 결과)");
	}

	// 최근 선택을 카테고리 색 칸으로 한 줄에 (같은 카테고리 연속이 눈에 보이게)
	void Draw_RecentStrip(const CBossSimState& rState)
	{
		const BOSS_SELECT_STATS& tStats = rState.Get_Stats();
		const std::vector<Shared::PATTERN_ENTRY>& vecBuilt = rState.Get_BuiltEntries();

		constexpr float fCellWidth = 30.f;
		constexpr float fCellHeight = 22.f;
		const ImVec2 vStart = ImGui::GetCursorScreenPos();
		ImDrawList* pDrawList = ImGui::GetWindowDrawList();

		float fX = vStart.x;
		for (const std::optional<size_t>& optIndex : tStats.deqRecent)
		{
			const bool bValid = optIndex.has_value() && *optIndex < vecBuilt.size();
			const ImU32 iColor = bValid ? Get_CategoryColor(vecBuilt[*optIndex].eCategory) : COLOR_FAIL;
			const char* pText = bValid ? vecBuilt[*optIndex].strPatternID.c_str() : "-";

			const ImVec2 vMin{ fX, vStart.y };
			const ImVec2 vMax{ fX + fCellWidth - 2.f, vStart.y + fCellHeight };
			pDrawList->AddRectFilled(vMin, vMax, iColor);
			const ImVec2 vTextSize = ImGui::CalcTextSize(pText);
			pDrawList->AddText(ImVec2(vMin.x + (fCellWidth - 2.f - vTextSize.x) * 0.5f, vMin.y + (fCellHeight - vTextSize.y) * 0.5f),
							   IM_COL32(20, 20, 20, 255), pText);
			fX += fCellWidth;
		}
		ImGui::Dummy(ImVec2(fCellWidth * static_cast<float>(BOSS_SELECT_STATS::RECENT_MAX), fCellHeight));
	}

	void Draw_StatsSection(const CBossSimState& rState)
	{
		ImGui::SeparatorText("결과");

		const BOSS_SELECT_STATS& tStats = rState.Get_Stats();
		const std::vector<Shared::PATTERN_ENTRY>& vecBuilt = rState.Get_BuiltEntries();
		ImGui::Text("총 %u회", tStats.iTotalRuns);
		if (0 == tStats.iTotalRuns)
			return;

		const float fTotal = static_cast<float>(tStats.iTotalRuns);

		// 항목별 횟수·비율
		for (size_t i = 0; i < vecBuilt.size() && i < tStats.vecEntryCounts.size(); ++i)
		{
			const uint32 iCount = tStats.vecEntryCounts[i];
			const float fRatio = static_cast<float>(iCount) / fTotal;

			ImGui::PushStyleColor(ImGuiCol_Text, Get_CategoryColor(vecBuilt[i].eCategory));
			ImGui::Text("%-5s %s", vecBuilt[i].strPatternID.c_str(), Get_CategoryName(vecBuilt[i].eCategory));
			ImGui::PopStyleColor();
			ImGui::SameLine(110.f);

			char szOverlay[48]{};
			sprintf_s(szOverlay, "%u (%.1f%%)", iCount, fRatio * 100.f);
			ImGui::PushStyleColor(ImGuiCol_PlotHistogram, Get_CategoryColor(vecBuilt[i].eCategory));
			ImGui::ProgressBar(fRatio, ImVec2(260.f, 0.f), szOverlay);
			ImGui::PopStyleColor();
		}

		// 카테고리별
		for (size_t i = 0; i < BOSS_SELECT_STATS::CATEGORY_COUNT; ++i)
		{
			if (i > 0)
				ImGui::SameLine();
			ImGui::Text("%s %u", CATEGORY_NAMES[i], tStats.arrCategoryCounts[i]);
		}

		ImGui::Text("최근 %zu회 (왼쪽이 오래된 것)", tStats.deqRecent.size());
		Draw_RecentStrip(rState);

		// 자동 검사: 숫자만 보여 준다. 규칙 완화로 연속이 생길 수 있어 0이 아니어도 오류는 아니다
		ImGui::Text("같은 카테고리 연속: %u회", tStats.iSameCategoryCount);
		ImGui::Text("한 번만 패턴이 2회 이상: %u건", rState.Count_OnceRepeated());
		ImGui::Text("선택 실패 (nullopt): %u회", tStats.iFailCount);
		ImGui::TextDisabled("규칙 완화로 연속이 생길 수 있다. 0이 아니어도 오류는 아니다");
	}
}

void Tool::Draw_BossSimWindow(const char* pWindowName, CBossSimState& rState)
{
	if (ImGui::Begin(pWindowName))
	{
		Draw_EntrySection(rState);
		Draw_RunSection(rState);
		Draw_StatsSection(rState);
	}
	ImGui::End();
}
