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

	// 항목 표 (보스 검사 창·보스 데이터 창 공용). 표 안에서 고치고 지운다. 바뀌면 true
	bool Edit_EntryTable(std::vector<Shared::PATTERN_ENTRY>& vecEntries)
	{
		bool bChanged = false;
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
				bool bDelete = false;
				bChanged |= Edit_EntryRow(vecEntries[i], bDelete);
				if (bDelete)
					optDelete = i;
				ImGui::PopID();
			}
			ImGui::EndTable();
		}

		if (optDelete.has_value())
		{
			vecEntries.erase(vecEntries.begin() + static_cast<ptrdiff_t>(*optDelete));
			bChanged = true;
		}
		return bChanged;
	}

	void Draw_EntrySection(CBossSimState& rState)
	{
		ImGui::SeparatorText("항목");
		ImGui::TextDisabled("조건 이름: HpBelow, HpAbove (값 = HP 비율), Near, Far (값 = 거리) [임시]");

		// 사본을 편집하고, 바뀌었을 때만 상태의 메서드로 넘긴다
		std::vector<Shared::PATTERN_ENTRY> vecCopy = rState.Get_EditEntries();
		if (Edit_EntryTable(vecCopy))
			rState.Modify_EditEntries([&vecCopy](std::vector<Shared::PATTERN_ENTRY>& vecEdit) { vecEdit = std::move(vecCopy); });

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

	// ---- 2단계: 타임라인 ----

	constexpr ImU32			COLOR_TL_BAR		= IM_COL32(55, 60, 70, 255);
	constexpr ImU32			COLOR_TL_TICK		= IM_COL32(110, 115, 125, 255);
	constexpr ImU32			COLOR_TL_POPPED		= IM_COL32(110, 190, 110, 255);	// 꺼낸 액션
	constexpr ImU32			COLOR_TL_PENDING	= IM_COL32(150, 150, 150, 255);	// 아직 안 꺼낸 액션
	constexpr ImU32			COLOR_TL_CURSOR		= IM_COL32(230, 80, 70, 255);	// 지금 경과 틱

	// 액션 종류 이름 (ACTION_DATA의 variant 순서)
	constexpr const char*	ACTION_TYPE_NAMES[]	= { "로그", "순간이동", "추적", "지점 이동", "이동 정지", "장판 생성", "난수 대기", "장판 채우기", "기믹 신호" };
	static_assert(std::size(ACTION_TYPE_NAMES) == std::variant_size_v<Shared::ACTION_DATA>, "액션 종류 이름 수가 ACTION_DATA와 다르다");

	// 종류를 바꾸면 그 종류의 기본값으로 바꾼다 (속도 0은 변환에서 거부되므로 쓸 수 있는 값으로)
	Shared::ACTION_DATA Make_DefaultAction(size_t iTypeIndex)
	{
		switch (iTypeIndex)
		{
		case 1:		return Shared::TELEPORT_ACTION{};
		case 2:		return Shared::CHASE_ACTION{ 300.f, 0.f, 0 };
		case 3:		return Shared::MOVE_TO_ACTION{ Shared::MOVE_TARGET{}, 200.f, 0 };
		case 4:		return Shared::STOP_MOVE_ACTION{};
		case 5:
		{
			Shared::SPAWN_HAZARD_ACTION tSpawn{};
			tSpawn.strPresetId = "circle";
			tSpawn.tPos = Shared::MOVE_TARGET{ Shared::MOVE_ANCHOR::Self, {} };
			tSpawn.tTarget = Shared::MOVE_TARGET{ Shared::MOVE_ANCHOR::NearestPlayer, {} };
			tSpawn.tSource = Shared::MOVE_TARGET{ Shared::MOVE_ANCHOR::Self, {} };
			return tSpawn;
		}
		case 6:		return Shared::WAIT_RANDOM_ACTION{ 500, 2000 };
		case 7:		return Shared::FILL_HAZARD_ACTION{ "circle", 200.f, 100.f };
		case 8:		return Shared::SIGNAL_ACTION{ "tether" };
		default:	return Shared::LOG_ACTION{ "새 액션" };
		}
	}

	// 이동 목표 (앵커 콤보 + 오프셋). 바뀌면 true
	bool Edit_MoveTarget(Shared::MOVE_TARGET& tTarget, float fFont)
	{
		bool bChanged = false;
		int32 iAnchor = static_cast<int32>(tTarget.eAnchor);
		ImGui::SetNextItemWidth(fFont * 8.f);
		if (ImGui::BeginCombo("##Anchor", Get_MoveAnchorName(tTarget.eAnchor)))
		{
			for (int32 i = 0; i < static_cast<int32>(MOVE_ANCHOR_COUNT); ++i)
			{
				if (ImGui::Selectable(Get_MoveAnchorName(static_cast<Shared::MOVE_ANCHOR>(i)), i == iAnchor))
				{
					tTarget.eAnchor = static_cast<Shared::MOVE_ANCHOR>(i);
					bChanged = true;
				}
			}
			ImGui::EndCombo();
		}
		ImGui::SameLine();
		ImGui::SetNextItemWidth(fFont * 8.f);
		bChanged |= ImGui::InputFloat2("##Offset", &tTarget.vOffset.fX, "%.0f");
		return bChanged;
	}

	bool Edit_Speed(const char* pLabel, float& fValue, float fFont)
	{
		ImGui::SetNextItemWidth(fFont * 4.f);
		return ImGui::DragFloat(pLabel, &fValue, 1.f, 0.f, 0.f, "%.0f");
	}

	bool Edit_DurationMs(uint32& iDurationMs, float fFont)
	{
		int32 iValue = static_cast<int32>(iDurationMs);
		ImGui::SetNextItemWidth(fFont * 4.f);
		if (!ImGui::DragInt("기간ms##Duration", &iValue, 1.f, 0, 600000))
			return false;
		iDurationMs = static_cast<uint32>((std::max)(iValue, 0));
		return true;
	}

	// 액션 종류별 인자. 나머지를 전부 받는 람다를 두지 않는다 (종류가 늘면 컴파일 오류로 알 수 있게)
	// vecPresets: 장판 생성 액션의 프리셋 콤보 (편집본의 ID)
	bool Edit_ActionArgs(Shared::ACTION_DATA& tData, float fFont, const std::vector<Shared::HAZARD_PRESET>& vecPresets)
	{
		return std::visit([fFont, &vecPresets](auto& tAction) -> bool
		{
			using T = std::decay_t<decltype(tAction)>;
			if constexpr (std::is_same_v<T, Shared::LOG_ACTION>)
				return Input_String("##Log", tAction.strText, fFont * 14.f);
			else if constexpr (std::is_same_v<T, Shared::TELEPORT_ACTION>)
			{
				bool bChanged = Edit_MoveTarget(tAction.tTarget, fFont);
				ImGui::SameLine();
				bChanged |= ImGui::Checkbox("격자 무시##Teleport", &tAction.isIgnoreGrid);
				return bChanged;
			}
			else if constexpr (std::is_same_v<T, Shared::CHASE_ACTION>)
			{
				bool bChanged = Edit_Speed("속도##Chase", tAction.fSpeed, fFont);
				ImGui::SameLine();
				bChanged |= Edit_Speed("멈춤##Chase", tAction.fStopDist, fFont);
				ImGui::SameLine();
				bChanged |= Edit_DurationMs(tAction.iDurationMs, fFont);
				return bChanged;
			}
			else if constexpr (std::is_same_v<T, Shared::MOVE_TO_ACTION>)
			{
				bool bChanged = Edit_MoveTarget(tAction.tTarget, fFont);
				ImGui::SameLine();
				bChanged |= Edit_Speed("속도##MoveTo", tAction.fSpeed, fFont);
				ImGui::SameLine();
				bChanged |= Edit_DurationMs(tAction.iDurationMs, fFont);
				ImGui::SameLine();
				bChanged |= ImGui::Checkbox("격자 무시##MoveTo", &tAction.isIgnoreGrid);
				return bChanged;
			}
			else if constexpr (std::is_same_v<T, Shared::STOP_MOVE_ACTION>)
			{
				ImGui::TextDisabled("(인자 없음)");
				return false;
			}
			else if constexpr (std::is_same_v<T, Shared::SPAWN_HAZARD_ACTION>)
			{
				bool bChanged = false;
				ImGui::SetNextItemWidth(fFont * 6.f);
				if (ImGui::BeginCombo("##Preset", tAction.strPresetId.c_str()))
				{
					for (const Shared::HAZARD_PRESET& tPreset : vecPresets)
					{
						if (ImGui::Selectable(tPreset.strId.c_str(), tPreset.strId == tAction.strPresetId))
						{
							tAction.strPresetId = tPreset.strId;
							bChanged = true;
						}
					}
					ImGui::EndCombo();
				}
				// 위치·목표가 같은 위젯이라 ID를 나눈다
				ImGui::SameLine();
				ImGui::TextUnformatted("위치");
				ImGui::SameLine();
				ImGui::PushID("Pos");
				bChanged |= Edit_MoveTarget(tAction.tPos, fFont);
				ImGui::PopID();
				ImGui::SameLine();
				ImGui::TextUnformatted("목표");
				ImGui::SameLine();
				ImGui::PushID("Target");
				bChanged |= Edit_MoveTarget(tAction.tTarget, fFont);
				ImGui::PopID();

				// 5단계 추적: 추적이면 위치 대신 대상 위치에서 시작한다. 출발점·높이는 마름모 연출 (높이 0 = 없음)
				constexpr const char* TRACK_NAMES[] = { "고정", "플레이어", "보스" };
				int32 iTrack = static_cast<int32>(tAction.eTrack);
				ImGui::SetNextItemWidth(fFont * 5.f);
				if (ImGui::Combo("추적##Track", &iTrack, TRACK_NAMES, static_cast<int32>(std::size(TRACK_NAMES))))
				{
					tAction.eTrack = static_cast<Shared::HAZARD_TRACK>(iTrack);
					bChanged = true;
				}
				ImGui::SameLine();
				ImGui::TextUnformatted("출발");
				ImGui::SameLine();
				ImGui::PushID("Source");
				bChanged |= Edit_MoveTarget(tAction.tSource, fFont);
				ImGui::PopID();
				ImGui::SameLine();
				bChanged |= Edit_Speed("높이##Source", tAction.fSourceHeight, fFont);
				return bChanged;
			}
			else if constexpr (std::is_same_v<T, Shared::FILL_HAZARD_ACTION>)
			{
				bool bChanged = false;
				ImGui::SetNextItemWidth(fFont * 6.f);
				if (ImGui::BeginCombo("##FillPreset", tAction.strPresetId.c_str()))
				{
					for (const Shared::HAZARD_PRESET& tPreset : vecPresets)
					{
						if (ImGui::Selectable(tPreset.strId.c_str(), tPreset.strId == tAction.strPresetId))
						{
							tAction.strPresetId = tPreset.strId;
							bChanged = true;
						}
					}
					ImGui::EndCombo();
				}
				ImGui::SameLine();
				bChanged |= Edit_Speed("간격##Fill", tAction.fSpacing, fFont);
				ImGui::SameLine();
				bChanged |= Edit_Speed("띠 절반##Fill", tAction.fGapHalfDepth, fFont);
				return bChanged;
			}
			else if constexpr (std::is_same_v<T, Shared::WAIT_RANDOM_ACTION>)
			{
				bool bChanged = Edit_DurationMs(tAction.iMinMs, fFont);
				ImGui::SameLine();
				ImGui::TextUnformatted("~");
				ImGui::SameLine();
				ImGui::PushID("Max");
				bChanged |= Edit_DurationMs(tAction.iMaxMs, fFont);
				ImGui::PopID();
				return bChanged;
			}
			else if constexpr (std::is_same_v<T, Shared::SIGNAL_ACTION>)
				return Input_String("신호##Signal", tAction.strSignal, fFont * 8.f);
			else
				static_assert(sizeof(T) == 0, "처리하지 않은 액션 종류");
		}, tData);
	}

	void Draw_TimelineEditSection(CBossSimState& rState)
	{
		ImGui::SeparatorText("시간표");
		const float fFont = ImGui::GetFontSize();

		const Shared::PATTERN_DATA& tEdit = rState.Get_EditTimeline();
		Shared::PATTERN_DATA tCopy = tEdit;
		bool bChanged = false;

		ImGui::TextUnformatted("패턴 ID");
		ImGui::SameLine();
		bChanged |= Input_String("##TimelineID", tCopy.strID, fFont * 6.f);
		ImGui::SameLine();
		int32 iLengthMs = static_cast<int32>(tCopy.iLengthMs);
		ImGui::SetNextItemWidth(fFont * 6.f);
		if (ImGui::DragInt("길이(ms)", &iLengthMs, 1.f, 0, 600000))
		{
			tCopy.iLengthMs = static_cast<uint32>((std::max)(iLengthMs, 0));
			bChanged = true;
		}
		ImGui::SameLine();
		uint32 iTickMs = rState.Get_TickMs();
		ImGui::SetNextItemWidth(fFont * 5.f);
		if (ImGui::InputScalar("틱 길이(ms)", ImGuiDataType_U32, &iTickMs))
			rState.Set_TickMs(iTickMs);

		// 액션 표: 입력 순서 그대로 (정렬은 Compile_Pattern이 한다)
		int32 iDeleteIndex = -1;
		const ImGuiTableFlags eFlags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit;
		if (ImGui::BeginTable("##TimelineActions", 5, eFlags))
		{
			ImGui::TableSetupColumn("#");
			ImGui::TableSetupColumn("시각(ms)", ImGuiTableColumnFlags_WidthFixed, fFont * 6.f);
			ImGui::TableSetupColumn("종류", ImGuiTableColumnFlags_WidthFixed, fFont * 6.f);
			ImGui::TableSetupColumn("인자");
			ImGui::TableSetupColumn("");
			ImGui::TableHeadersRow();

			for (size_t i = 0; i < tCopy.vecActions.size(); ++i)
			{
				Shared::TIMELINE_ACTION& tAction = tCopy.vecActions[i];
				ImGui::PushID(static_cast<int32>(i));
				ImGui::TableNextRow();

				ImGui::TableNextColumn();
				ImGui::Text("%zu", i);

				ImGui::TableNextColumn();
				int32 iTimeMs = static_cast<int32>(tAction.iTimeMs);
				ImGui::SetNextItemWidth(-FLT_MIN);
				if (ImGui::DragInt("##Time", &iTimeMs, 1.f, 0, 600000))
				{
					tAction.iTimeMs = static_cast<uint32>((std::max)(iTimeMs, 0));
					bChanged = true;
				}

				ImGui::TableNextColumn();
				const size_t iType = tAction.data.index();
				ImGui::SetNextItemWidth(-FLT_MIN);
				if (ImGui::BeginCombo("##Type", ACTION_TYPE_NAMES[iType]))
				{
					for (size_t iNew = 0; iNew < std::size(ACTION_TYPE_NAMES); ++iNew)
					{
						if (ImGui::Selectable(ACTION_TYPE_NAMES[iNew], iNew == iType) && iNew != iType)
						{
							tAction.data = Make_DefaultAction(iNew);
							bChanged = true;
						}
					}
					ImGui::EndCombo();
				}

				ImGui::TableNextColumn();
				bChanged |= Edit_ActionArgs(tAction.data, fFont, rState.Get_HazardPresets());

				ImGui::TableNextColumn();
				if (ImGui::SmallButton("삭제"))
					iDeleteIndex = static_cast<int32>(i);

				ImGui::PopID();
			}
			ImGui::EndTable();
		}

		if (iDeleteIndex >= 0)
		{
			tCopy.vecActions.erase(tCopy.vecActions.begin() + iDeleteIndex);
			bChanged = true;
		}
		if (ImGui::Button("액션 추가"))
		{
			tCopy.vecActions.push_back({ 0, Shared::LOG_ACTION{ "새 액션" } });
			bChanged = true;
		}

		if (bChanged)
			rState.Modify_EditTimeline([&tCopy](Shared::PATTERN_DATA& tData) { tData = std::move(tCopy); });

		ImGui::SameLine();
		if (ImGui::Button("기본 시간표로"))
			rState.Restore_DefaultTimeline();
		ImGui::SameLine();
		ImGui::SetNextItemWidth(fFont * 8.f);
		if (ImGui::BeginCombo("##TimelineExample", "예시 불러오기"))
		{
			for (size_t i = 0; i < CBossSimState::Get_TimelineExampleCount(); ++i)
			{
				if (ImGui::Selectable(CBossSimState::Get_TimelineExampleName(i)))
					rState.Load_TimelineExample(i);
			}
			ImGui::EndCombo();
		}
		ImGui::SameLine();
		if (ImGui::Button("변환"))
			rState.Compile_Timeline();

		if (rState.Is_TimelineDirty())
		{
			ImGui::PushStyleColor(ImGuiCol_Text, COLOR_WARN_TEXT);
			ImGui::TextUnformatted("편집 내용이 변환 결과에 반영되지 않음 (변환)");
			ImGui::PopStyleColor();
		}
		if (!rState.Get_Compiled().has_value())
		{
			ImGui::PushStyleColor(ImGuiCol_Text, COLOR_ERROR_TEXT);
			ImGui::TextWrapped("변환 실패: %s", rState.Get_CompileError().c_str());
			ImGui::PopStyleColor();
		}
	}

	void Draw_TimelineControlSection(CBossSimState& rState)
	{
		ImGui::SeparatorText("진행");

		ImGui::BeginDisabled(!rState.Get_Compiled().has_value());
		if (ImGui::Button("시작"))
			rState.Start_Timeline();
		ImGui::SameLine();
		ImGui::BeginDisabled(!rState.Is_TimelineRunning());
		if (ImGui::Button("한 틱"))
			rState.Step_Timeline();
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (ImGui::Button(rState.Is_TimelinePlaying() ? "정지" : "재생"))
			rState.Set_TimelinePlaying(!rState.Is_TimelinePlaying());
		ImGui::SameLine();
		if (ImGui::Button("처음으로"))
			rState.Rewind_Timeline();
		ImGui::EndDisabled();

		if (!rState.Is_TimelineRunning())
		{
			ImGui::TextDisabled("시작 전 (시작 = 경과 0틱 액션을 바로 꺼낸다, 한 틱 = 1틱 진행 후 꺼낸다)");
			return;
		}

		const Shared::COMPILED_PATTERN& tCompiled = *rState.Get_Compiled();
		ImGui::Text("지금 틱 %u  경과 %u / 길이 %u틱", rState.Get_TimelineNowTick(), rState.Get_TimelineElapsed(), tCompiled.iLengthTicks);
		ImGui::SameLine();
		const bool bFinished = rState.Is_TimelineFinished();
		ImGui::PushStyleColor(ImGuiCol_Text, bFinished ? COLOR_TL_POPPED : COLOR_TL_PENDING);
		ImGui::Text("Is_Finished = %s", bFinished ? "true" : "false");
		ImGui::PopStyleColor();
	}

	// 틱 눈금 막대 + 액션 점(꺼낸 것/아직) + 지금 경과 틱 세로선
	void Draw_TimelineBar(const CBossSimState& rState)
	{
		const Shared::COMPILED_PATTERN& tCompiled = *rState.Get_Compiled();
		const float fFont = ImGui::GetFontSize();
		const float fWidth = (std::max)(ImGui::GetContentRegionAvail().x - fFont, fFont * 10.f);
		const float fBarHeight = fFont * 0.6f;
		const float fDotRadius = fFont * 0.3f;

		// 같은 틱 액션은 위로 쌓으므로 가장 많이 겹친 수만큼 높이를 잡는다
		size_t iMaxStack = 1;
		for (size_t i = 0; i < tCompiled.vecActions.size();)
		{
			size_t j = i;
			while (j < tCompiled.vecActions.size() && tCompiled.vecActions[j].iTick == tCompiled.vecActions[i].iTick)
				++j;
			iMaxStack = (std::max)(iMaxStack, j - i);
			i = j;
		}
		const float fDotArea = fDotRadius * 2.5f * static_cast<float>(iMaxStack);

		const ImVec2 vStart = ImGui::GetCursorScreenPos();
		const float fLeft = vStart.x + fFont * 0.5f;
		const float fBarTop = vStart.y + fDotArea;
		const uint32 iLength = (std::max)(tCompiled.iLengthTicks, 1u);
		auto Tick_To_X = [&](uint32 iTick) { return fLeft + fWidth * static_cast<float>((std::min)(iTick, iLength)) / static_cast<float>(iLength); };

		ImDrawList* pDrawList = ImGui::GetWindowDrawList();
		pDrawList->AddRectFilled(ImVec2(fLeft, fBarTop), ImVec2(fLeft + fWidth, fBarTop + fBarHeight), COLOR_TL_BAR);

		// 눈금: 매 틱 짧게, 5틱마다 길게 + 숫자
		for (uint32 iTick = 0; iTick <= iLength; ++iTick)
		{
			const float fX = Tick_To_X(iTick);
			const bool bMajor = (0 == iTick % 5) || iTick == iLength;
			pDrawList->AddLine(ImVec2(fX, fBarTop + fBarHeight), ImVec2(fX, fBarTop + fBarHeight + (bMajor ? fFont * 0.5f : fFont * 0.25f)), COLOR_TL_TICK);
			if (bMajor)
			{
				char szTick[16]{};
				sprintf_s(szTick, "%u", iTick);
				pDrawList->AddText(ImVec2(fX - ImGui::CalcTextSize(szTick).x * 0.5f, fBarTop + fBarHeight + fFont * 0.5f), COLOR_TL_TICK, szTick);
			}
		}

		// 액션 점. 정렬된 순서라 앞에서부터 꺼낸 개수만큼이 꺼낸 것
		const size_t iPopped = rState.Get_TimelinePoppedCount();
		size_t iStack = 0;
		for (size_t i = 0; i < tCompiled.vecActions.size(); ++i)
		{
			iStack = (i > 0 && tCompiled.vecActions[i].iTick == tCompiled.vecActions[i - 1].iTick) ? iStack + 1 : 0;
			const float fX = Tick_To_X(tCompiled.vecActions[i].iTick);
			const float fY = fBarTop - fDotRadius * 1.2f - fDotRadius * 2.5f * static_cast<float>(iStack);
			pDrawList->AddCircleFilled(ImVec2(fX, fY), fDotRadius, i < iPopped ? COLOR_TL_POPPED : COLOR_TL_PENDING);
		}

		// 지금 경과 틱
		if (rState.Is_TimelineRunning())
		{
			const float fX = Tick_To_X(rState.Get_TimelineElapsed());
			pDrawList->AddLine(ImVec2(fX, vStart.y), ImVec2(fX, fBarTop + fBarHeight + fFont * 0.5f), COLOR_TL_CURSOR, 2.f);
		}

		ImGui::Dummy(ImVec2(fWidth + fFont, fDotArea + fBarHeight + fFont * 1.6f));
	}

	void Draw_TimelineResultSection(const CBossSimState& rState)
	{
		ImGui::SeparatorText("변환 결과");
		if (!rState.Get_Compiled().has_value())
		{
			ImGui::TextDisabled("변환된 시간표 없음");
			return;
		}

		const Shared::COMPILED_PATTERN& tCompiled = *rState.Get_Compiled();
		ImGui::Text("%s  길이 %u틱 (틱 %ums)", tCompiled.strID.c_str(), tCompiled.iLengthTicks, rState.Get_TickMs());
		Draw_TimelineBar(rState);

		// 정렬된 액션 목록. 꺼낸 것은 초록
		const size_t iPopped = rState.Get_TimelinePoppedCount();
		const ImGuiTableFlags eFlags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit;
		if (ImGui::BeginTable("##CompiledActions", 3, eFlags))
		{
			ImGui::TableSetupColumn("순서");
			ImGui::TableSetupColumn("틱");
			ImGui::TableSetupColumn("액션");
			ImGui::TableHeadersRow();
			for (size_t i = 0; i < tCompiled.vecActions.size(); ++i)
			{
				const Shared::TIMED_ACTION& tAction = tCompiled.vecActions[i];
				ImGui::TableNextRow();
				ImGui::PushStyleColor(ImGuiCol_Text, i < iPopped ? COLOR_TL_POPPED : IM_COL32(220, 220, 220, 255));
				ImGui::TableNextColumn();
				ImGui::Text("%zu", i);
				ImGui::TableNextColumn();
				ImGui::Text("%u", tAction.iTick);
				ImGui::TableNextColumn();
				ImGui::TextUnformatted(Describe_TimelineAction(tAction.data).c_str());
				ImGui::PopStyleColor();
			}
			ImGui::EndTable();
		}
	}

	void Draw_TimelineLogSection(const CBossSimState& rState)
	{
		ImGui::SeparatorText("꺼낸 액션");
		if (!rState.Is_TimelineRunning())
			return;

		const std::vector<BOSS_TIMELINE_LOG>& vecLog = rState.Get_TimelineLog();
		const uint32 iElapsed = rState.Get_TimelineElapsed();

		// 이번 틱에 꺼낸 것
		ImGui::Text("이번 틱(경과 %u):", iElapsed);
		bool bAny = false;
		for (const BOSS_TIMELINE_LOG& tLog : vecLog)
		{
			if (tLog.iElapsedTick != iElapsed)
				continue;
			ImGui::SameLine();
			ImGui::TextColored(ImColor(COLOR_TL_POPPED), "[%s]", tLog.strText.c_str());
			bAny = true;
		}
		if (!bAny)
		{
			ImGui::SameLine();
			ImGui::TextDisabled("없음");
		}

		// 전체 기록 (최근 것이 위)
		for (auto itr = vecLog.rbegin(); itr != vecLog.rend(); ++itr)
			ImGui::Text("경과 %3u  %s", itr->iElapsedTick, itr->strText.c_str());
	}

	// ---- 3단계: 방 이벤트 ----

	void Draw_RoomCreateSection(CBossSimState& rState)
	{
		ImGui::SeparatorText("방");
		const float fFont = ImGui::GetFontSize();

		uint32 iTickMs = rState.Get_RoomTickMs();
		ImGui::SetNextItemWidth(fFont * 5.f);
		if (ImGui::InputScalar("틱 길이(ms)##Room", ImGuiDataType_U32, &iTickMs))
			rState.Set_RoomTickMs(iTickMs);
		ImGui::SameLine();
		uint32 iSeed = rState.Get_RoomSeed();
		ImGui::SetNextItemWidth(fFont * 7.f);
		if (ImGui::InputScalar("시드##Room", ImGuiDataType_U32, &iSeed))
			rState.Set_RoomSeed(iSeed);
		ImGui::SameLine();
		if (ImGui::Button("방 만들기"))
			rState.Create_Room();

		if (!rState.Has_Room())
		{
			ImGui::PushStyleColor(ImGuiCol_Text, COLOR_ERROR_TEXT);
			ImGui::TextWrapped("방 생성 실패: %s", rState.Get_RoomError().c_str());
			ImGui::PopStyleColor();
		}
		else
			ImGui::TextDisabled("(틱 길이·시드는 방 만들기에서 반영. 격자는 충돌 검사의 테스트 격자)");
	}

	void Draw_RoomControlSection(CBossSimState& rState)
	{
		ImGui::SeparatorText("진행");
		if (!rState.Has_Room())
			return;

		const float fFont = ImGui::GetFontSize();
		const Shared::CBoss* pBoss = rState.Get_Boss();
		for (uint8 iSlot = 0; iSlot < Shared::MAX_PLAYERS; ++iSlot)
		{
			ImGui::PushID(iSlot);
			const bool bJoined = rState.Is_SlotJoined(iSlot);
			ImGui::Text("슬롯 %u: %s", static_cast<uint32>(iSlot), bJoined ? "참가 중  " : "비어 있음");
			ImGui::SameLine();
			if (ImGui::SmallButton("참가"))
				rState.Join_RoomPlayer(iSlot);
			ImGui::SameLine();
			if (ImGui::SmallButton("퇴장"))
				rState.Leave_RoomPlayer(iSlot);

			// 바닥 위치 (보스 선택 문맥의 "가장 가까운 플레이어 거리"에 쓰인다)
			ImGui::SameLine();
			Shared::VEC2 vPos = rState.Get_PlayerPos(iSlot);
			float arrPos[2]{ vPos.fX, vPos.fY };
			ImGui::SetNextItemWidth(fFont * 9.f);
			if (ImGui::DragFloat2("위치", arrPos, 1.f, 0.f, 0.f, "%.0f"))
				rState.Set_PlayerPos(iSlot, Shared::VEC2{ arrPos[0], arrPos[1] });
			if (pBoss)
			{
				// 표시용 거리 (선택 판정은 보스가 한다)
				const Shared::VEC2 vDiff = rState.Get_PlayerPos(iSlot) - pBoss->Get_Pos();
				ImGui::SameLine();
				ImGui::TextDisabled("보스까지 %.0f", std::sqrt(vDiff.fX * vDiff.fX + vDiff.fY * vDiff.fY));
			}
			ImGui::PopID();
		}

		bool bFollow = rState.Is_Slot0FollowsDummy();
		if (ImGui::Checkbox("슬롯 0 = Simulation 더미", &bFollow))
			rState.Set_Slot0FollowsDummy(bFollow);
		ImGui::SetItemTooltip("켜면 슬롯 0 위치가 더미(DUMMY 모드 클릭·WASD)를 따라간다. 추적 장판 대상과 HIT 판정 대상이 같아진다");

		if (ImGui::Button("한 틱##Room"))
			rState.Step_Room();
		ImGui::SameLine();
		if (ImGui::Button(rState.Is_RoomPlaying() ? "정지##Room" : "재생##Room"))
			rState.Set_RoomPlaying(!rState.Is_RoomPlaying());
		ImGui::SameLine();
		ImGui::Text("방 틱 %u", rState.Get_RoomTick());
	}

	void Draw_RoomBossSection(CBossSimState& rState)
	{
		ImGui::SeparatorText("보스");
		if (!rState.Has_Room())
			return;
		const float fFont = ImGui::GetFontSize();

		// 소환 입력 (다음 소환에서 반영). 항목은 보스 검사 창의 선택기, 시간표는 타임라인 창에서 변환한 것
		BOSS_SPAWN_DESC tDesc = rState.Get_BossDesc();
		bool bDescChanged = false;
		ImGui::SetNextItemWidth(fFont * 5.f);
		bDescChanged |= ImGui::DragFloat("최대 HP", &tDesc.fMaxHp, 10.f, 1.f, 1000000.f, "%.0f");
		ImGui::SameLine();
		int32 arrWait[2]{ static_cast<int32>(tDesc.iRepositionMinMs), static_cast<int32>(tDesc.iRepositionMaxMs) };
		ImGui::SetNextItemWidth(fFont * 9.f);
		if (ImGui::DragInt2("재정비 대기 최소/최대(ms)", arrWait, 10.f, 0, 600000))
		{
			tDesc.iRepositionMinMs = static_cast<uint32>((std::max)(arrWait[0], 0));
			tDesc.iRepositionMaxMs = static_cast<uint32>((std::max)(arrWait[1], 0));
			bDescChanged = true;
		}
		float arrSpawn[2]{ tDesc.vSpawnPos.fX, tDesc.vSpawnPos.fY };
		ImGui::SetNextItemWidth(fFont * 9.f);
		if (ImGui::DragFloat2("소환 위치", arrSpawn, 1.f, 0.f, 0.f, "%.0f"))
		{
			tDesc.vSpawnPos = Shared::VEC2{ arrSpawn[0], arrSpawn[1] };
			bDescChanged = true;
		}
		// 이동 값: 입력 제한을 두지 않는다 (0·음수로 생성 실패를 볼 수 있게)
		ImGui::SetNextItemWidth(fFont * 4.f);
		bDescChanged |= ImGui::DragFloat("걷는 속도", &tDesc.fWalkSpeed, 1.f, 0.f, 0.f, "%.0f");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(fFont * 4.f);
		bDescChanged |= ImGui::DragFloat("접근 거리", &tDesc.fApproachDist, 1.f, 0.f, 0.f, "%.0f");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(fFont * 8.f);
		bDescChanged |= ImGui::DragFloat2("발밑 크기", &tDesc.vFootSize.fX, 1.f, 0.f, 0.f, "%.0f");
		ImGui::SameLine();
		int32 iRecover = static_cast<int32>(tDesc.iRecoverMs);
		ImGui::SetNextItemWidth(fFont * 4.f);
		if (ImGui::DragInt("끝 동작 대기(ms)", &iRecover, 10.f, 0, 600000))
		{
			tDesc.iRecoverMs = static_cast<uint32>((std::max)(iRecover, 0));
			bDescChanged = true;
		}
		ImGui::SetItemTooltip("패턴이 끝나고 걷기 전까지 서 있는 시간 (보스 파일 recoverMs)");
		if (bDescChanged)
			rState.Set_BossDesc(tDesc);

		bool bSingle = rState.Is_SinglePatternMode();
		if (ImGui::Checkbox("단일 패턴 검사", &bSingle))
			rState.Set_SinglePatternMode(bSingle);
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("다음 소환부터: 보스 타임라인 창에서 마지막으로 변환한 시간표 하나만 반복한다");

		ImGui::SameLine();
		ImGui::BeginDisabled(rState.Has_Boss());
		if (ImGui::Button("보스 소환"))
			rState.Spawn_Boss();
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (ImGui::Button("방 다시 만들고 소환"))
			rState.Respawn_Boss();

		if (!rState.Get_BossError().empty())
		{
			ImGui::PushStyleColor(ImGuiCol_Text, COLOR_ERROR_TEXT);
			ImGui::TextWrapped("보스 소환 실패: %s", rState.Get_BossError().c_str());
			ImGui::PopStyleColor();
		}

		const Shared::CBoss* pBoss = rState.Get_Boss();
		if (!pBoss)
		{
			ImGui::TextDisabled("보스 없음");
			return;
		}

		if (!rState.Get_PlaceholderIDs().empty())
		{
			std::string strIDs;
			for (const std::string& strID : rState.Get_PlaceholderIDs())
				strIDs += strID + " ";
			ImGui::TextDisabled("[임시] 시간표 (1000ms, 0ms 시작·500ms 타격): %s", strIDs.c_str());
		}

		// 상태
		const std::optional<Shared::BOSS_STATE> optState = pBoss->Get_State();
		const std::optional<Shared::COMBAT_STATE> optCombat = pBoss->Get_CombatState();
		ImGui::Text("상태 %s / %s", optState ? Get_BossStateName(*optState) : "(시작 전)", optCombat ? Get_CombatStateName(*optCombat) : "-");
		ImGui::SameLine();
		const Shared::VEC2 vBossPos = pBoss->Get_Pos();
		ImGui::Text("  위치 (%.2f, %.2f)", vBossPos.fX, vBossPos.fY);	// 재현성 비교용으로 소수 둘째 자리

		// 진행 (꺼낸 이벤트로 툴이 기록한 것)
		if (rState.Get_CurrentPatternID().has_value())
			ImGui::Text("패턴 %s 실행 중, 경과 %u틱", rState.Get_CurrentPatternID()->c_str(), rState.Get_PatternElapsed());
		else
			ImGui::Text("패턴 없음, 재정비 경과 %u틱", rState.Get_RepositionElapsed());

		// HP: 슬라이더를 움직일 때만 보스에 넣는다 (매 프레임 덮어쓰지 않게)
		float fHpRatio = pBoss->Get_HpRatio();
		ImGui::SetNextItemWidth(fFont * 12.f);
		if (ImGui::SliderFloat("HP 비율##Boss", &fHpRatio, 0.f, 1.f, "%.2f"))
			rState.Set_BossHpRatio(fHpRatio);
	}

	// tool-hazard 6단계: 피우 기믹 입력(다음 소환에서 반영), 더미 자동 줍기, 슬롯별 HP·게이지·둔화 표시
	void Draw_RoomPainSection(CBossSimState& rState)
	{
		ImGui::SeparatorText("줍기 물체 · 피우 기믹");
		const float fFont = ImGui::GetFontSize();

		if (!rState.Get_PickupTableError().empty())
			ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "줍기 표 생성 실패: %s", rState.Get_PickupTableError().c_str());
		else
			ImGui::TextDisabled("줍기 표 [임시]: blood_orb (반지름 20, 수명 3000ms, 회복 10%%, 높이 40)");

		bool bAuto = rState.Is_AutoPickup();
		if (ImGui::Checkbox("더미 자동 줍기", &bAuto))
			rState.Set_AutoPickup(bAuto);
		ImGui::SetItemTooltip("켜면 매 틱 참가 슬롯 위치와 겹친 첫 구슬을 줍기 신청에 넣는다 (반지름 = 장판 창 판정 더미 반지름). 끄면 피하기 확인용");
		ImGui::SameLine();
		const size_t iRoomCount = rState.Get_RoomPickupCount();
		const size_t iToolCount = rState.Get_ToolPickups().size();
		ImGui::Text("방 목록 %zu / 툴 목록 %zu", iRoomCount, iToolCount);

		bool bPain = rState.Is_PainGimmickOn();
		if (ImGui::Checkbox("피우 기믹 (다음 소환부터)", &bPain))
			rState.Set_PainGimmickOn(bPain);
		if (bPain)
		{
			Shared::PAIN_GIMMICK_DATA tData = rState.Get_PainGimmick();
			bool bChanged = false;
			auto fnMs = [fFont](const char* pLabel, uint32& iMs)
			{
				int32 iValue = static_cast<int32>(iMs);
				ImGui::SetNextItemWidth(fFont * 4.f);
				if (!ImGui::DragInt(pLabel, &iValue, 10.f, 0, 600000))
					return false;
				iMs = static_cast<uint32>((std::max)(iValue, 0));
				return true;
			};
			auto fnFloat = [fFont](const char* pLabel, float& fValue, const char* pFormat)
			{
				ImGui::SetNextItemWidth(fFont * 4.f);
				return ImGui::DragFloat(pLabel, &fValue, 0.5f, 0.f, 0.f, pFormat);
			};
			ImGui::Indent(fFont);
			bChanged |= fnMs("첫ms", tData.iFirstDelayMs);
			ImGui::SameLine();
			bChanged |= fnMs("주기ms", tData.iIntervalMs);
			ImGui::SameLine();
			bChanged |= fnFloat("흡수%", tData.fDrainPercent, "%.0f");
			ImGui::SameLine();
			bChanged |= Input_String("##Orb", tData.strOrbPresetId, fFont * 6.f);
			bChanged |= fnFloat("흩어짐 최소", tData.fScatterMin, "%.0f");
			ImGui::SameLine();
			bChanged |= fnFloat("최대", tData.fScatterMax, "%.0f");
			ImGui::SameLine();
			int32 iGauge = static_cast<int32>(tData.iMaxGauge);
			ImGui::SetNextItemWidth(fFont * 3.f);
			if (ImGui::DragInt("게이지", &iGauge, 0.1f, 0, 100))
			{
				tData.iMaxGauge = static_cast<uint32>((std::max)(iGauge, 0));
				bChanged = true;
			}
			bChanged |= fnFloat("둔화", tData.fSlowRatio, "%.2f");
			ImGui::SameLine();
			bChanged |= fnMs("둔화ms", tData.iDebuffMs);
			ImGui::SameLine();
			int32 iMash = static_cast<int32>(tData.iMashCount);
			ImGui::SetNextItemWidth(fFont * 3.f);
			if (ImGui::DragInt("연타", &iMash, 0.1f, 0, 1000))
			{
				tData.iMashCount = static_cast<uint32>((std::max)(iMash, 0));
				bChanged = true;
			}
			ImGui::Unindent(fFont);
			if (bChanged)
				rState.Set_PainGimmick(tData);
		}

		// 표시 (툴 가상값. 실제 반영은 플레이어 쪽 = 팀원 영역)
		const uint32 iNowTick = rState.Get_RoomTick();
		for (uint8 iSlot = 0; iSlot < Shared::MAX_PLAYERS; ++iSlot)
		{
			if (!rState.Is_SlotJoined(iSlot))
				continue;
			const TOOL_SLOT_STATUS& tStatus = rState.Get_SlotStatus(iSlot);
			ImGui::Text("슬롯 %u HP %.0f%%", static_cast<uint32>(iSlot), tStatus.fHpPercent);
			if (tStatus.iDebuffEndTick > iNowTick)
			{
				ImGui::SameLine();
				ImGui::TextColored(ImColor(COLOR_WARN_TEXT), "둔화 x%.2f 남은 %u틱 (연타 %u)", tStatus.fSlowRatio,
					tStatus.iDebuffEndTick - iNowTick, tStatus.iMashCount);
			}
		}
		if (rState.Get_PainGaugeMax() > 0)
			ImGui::Text("스며드는 고통 %u / %u", rState.Get_PainGauge(), rState.Get_PainGaugeMax());
	}

	void Draw_RoomLogSection(CBossSimState& rState)
	{
		ImGui::SeparatorText("이벤트 (최근 것이 위)");
		const std::vector<BOSS_ROOM_LOG>& vecLog = rState.Get_RoomLog();
		ImGui::Text("%zu개", vecLog.size());
		ImGui::SameLine();
		if (ImGui::SmallButton("지우기"))
			rState.Clear_RoomLog();

		const ImGuiTableFlags eFlags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_ScrollY;
		const float fFont = ImGui::GetFontSize();
		if (ImGui::BeginTable("##RoomLog", 2, eFlags, ImVec2(fFont * 24.f, (std::max)(ImGui::GetContentRegionAvail().y, fFont * 6.f))))
		{
			ImGui::TableSetupScrollFreeze(0, 1);
			ImGui::TableSetupColumn("틱", ImGuiTableColumnFlags_WidthFixed, fFont * 4.f);
			ImGui::TableSetupColumn("이벤트", ImGuiTableColumnFlags_WidthStretch);
			ImGui::TableHeadersRow();
			for (auto itr = vecLog.rbegin(); itr != vecLog.rend(); ++itr)
			{
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				ImGui::Text("%u", itr->iTick);
				ImGui::TableNextColumn();
				ImGui::TextUnformatted(itr->strText.c_str());
			}
			ImGui::EndTable();
		}
	}
}

namespace
{
	// ---- tool-hazard 2단계: 장판 ----

	bool Drag_Ms(const char* pLabel, uint32& iMs, float fWidth)
	{
		int32 iValue = static_cast<int32>(iMs);
		ImGui::SetNextItemWidth(fWidth);
		if (!ImGui::DragInt(pLabel, &iValue, 1.f, 0, 600000))
			return false;
		iMs = static_cast<uint32>((std::max)(iValue, 0));
		return true;
	}

	// 프리셋 한 줄의 크기 칸 (종류에 맞는 것만). 바뀌면 true. 값 검사는 표(CHazardTable::Create)가 한다
	bool Edit_HazardSize(Shared::HAZARD_PRESET& tPreset, float fFont)
	{
		auto fnDrag = [fFont](const char* pLabel, float& fValue)
		{
			ImGui::SetNextItemWidth(fFont * 3.5f);
			return ImGui::DragFloat(pLabel, &fValue, 1.f, 0.f, 0.f, "%.0f");
		};

		bool bChanged = false;
		switch (tPreset.eKind)
		{
		case Shared::HAZARD_KIND::Circle:
			bChanged |= fnDrag("반지름", tPreset.fRadius);
			break;
		case Shared::HAZARD_KIND::Ring:
			bChanged |= fnDrag("안", tPreset.fInnerRadius);
			ImGui::SameLine();
			bChanged |= fnDrag("바깥", tPreset.fRadius);
			break;
		case Shared::HAZARD_KIND::Box:
			bChanged |= fnDrag("반길이", tPreset.vHalfSize.fX);
			ImGui::SameLine();
			bChanged |= fnDrag("반폭", tPreset.vHalfSize.fY);
			break;
		case Shared::HAZARD_KIND::Line:
			bChanged |= fnDrag("반폭", tPreset.fHalfWidth);
			break;
		case Shared::HAZARD_KIND::Sector:
			bChanged |= fnDrag("반지름", tPreset.fRadius);
			ImGui::SameLine();
			bChanged |= fnDrag("반각", tPreset.fHalfAngleDeg);
			break;
		default:
			break;
		}
		return bChanged;
	}

	void Draw_HazardPresetSection(CBossSimState& rState)
	{
		ImGui::SeparatorText("프리셋 (장판 표)");
		const float fFont = ImGui::GetFontSize();

		std::vector<Shared::HAZARD_PRESET> vecCopy = rState.Get_HazardPresets();
		bool bChanged = false;
		const ImGuiTableFlags eFlags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit;
		if (ImGui::BeginTable("##HazardPresets", 7, eFlags))
		{
			ImGui::TableSetupColumn("보기");
			ImGui::TableSetupColumn("ID", ImGuiTableColumnFlags_WidthFixed, fFont * 6.f);
			ImGui::TableSetupColumn("종류");
			ImGui::TableSetupColumn("크기 (정규화 공간)");
			ImGui::TableSetupColumn("경고ms", ImGuiTableColumnFlags_WidthFixed, fFont * 4.f);
			ImGui::TableSetupColumn("활성ms", ImGuiTableColumnFlags_WidthFixed, fFont * 4.f);
			ImGui::TableSetupColumn("추적ms", ImGuiTableColumnFlags_WidthFixed, fFont * 4.f);
			ImGui::TableHeadersRow();

			for (size_t i = 0; i < vecCopy.size(); ++i)
			{
				Shared::HAZARD_PRESET& tPreset = vecCopy[i];
				ImGui::PushID(static_cast<int32>(i));
				ImGui::TableNextRow();

				ImGui::TableNextColumn();
				if (ImGui::RadioButton("##Pick", rState.Get_HazardPresetIndex() == i))
					rState.Select_HazardPreset(i);

				ImGui::TableNextColumn();
				bChanged |= Input_String("##ID", tPreset.strId, -FLT_MIN);

				ImGui::TableNextColumn();
				ImGui::TextUnformatted(Get_HazardKindName(tPreset.eKind));	// 종류마다 하나씩이라 종류는 고정

				ImGui::TableNextColumn();
				bChanged |= Edit_HazardSize(tPreset, fFont);

				ImGui::TableNextColumn();
				bChanged |= Drag_Ms("##Warn", tPreset.iWarnMs, -FLT_MIN);
				ImGui::TableNextColumn();
				bChanged |= Drag_Ms("##Active", tPreset.iActiveMs, -FLT_MIN);
				// 추적은 원·고리·사각형만 (값 검사는 표가 한다: 경고 이하)
				ImGui::TableNextColumn();
				if (Shared::HAZARD_KIND::Line == tPreset.eKind || Shared::HAZARD_KIND::Sector == tPreset.eKind)
					ImGui::TextDisabled("-");
				else
					bChanged |= Drag_Ms("##Track", tPreset.iTrackMs, -FLT_MIN);

				ImGui::PopID();
			}
			ImGui::EndTable();
		}
		if (bChanged)
			rState.Modify_HazardPresets([&vecCopy](std::vector<Shared::HAZARD_PRESET>& vecPresets) { vecPresets = std::move(vecCopy); });

		if (ImGui::Button("표 다시 만들기"))
			rState.Rebuild_HazardTable();
		ImGui::SameLine();
		if (ImGui::Button("기본값"))
			rState.Restore_DefaultHazardPresets();
		ImGui::SameLine();
		ImGui::TextDisabled("(방도 다시 만든다: 참가·보스가 사라진다)");

		if (rState.Is_HazardPresetsDirty())
			ImGui::TextColored(ImColor(COLOR_WARN_TEXT), "편집 내용이 표에 반영되지 않음 (표 다시 만들기)");
		if (!rState.Get_HazardTableError().empty())
			ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "표 생성 실패: %s", rState.Get_HazardTableError().c_str());
		else if (nullptr != rState.Get_HazardTable())
			ImGui::Text("표: 프리셋 %zu개, 틱 길이 %ums (방과 같은 값)", rState.Get_HazardPresets().size(), rState.Get_HazardTableTickMs());
	}

	void Draw_HazardPlaceSection(CBossSimState& rState, HAZARD_DRAW_UI& tUI)
	{
		ImGui::SeparatorText("배치");
		ImGui::Checkbox("장면 클릭으로 배치", &tUI.bPlaceByClick);
		ImGui::SameLine();
		ImGui::TextDisabled("(왼쪽 = 위치, Shift+왼쪽 = 목표. 켜 있는 동안 장면의 다른 클릭 조작은 쉰다)");

		const float fFont = ImGui::GetFontSize();
		Shared::VEC2 vPos = rState.Get_HazardPos();
		ImGui::SetNextItemWidth(fFont * 10.f);
		if (ImGui::DragFloat2("위치", &vPos.fX, 1.f, 0.f, 0.f, "%.1f"))
			rState.Set_HazardPos(vPos);
		Shared::VEC2 vTarget = rState.Get_HazardTarget();
		ImGui::SetNextItemWidth(fFont * 10.f);
		if (ImGui::DragFloat2("목표 (직선 끝점·부채꼴 방향)", &vTarget.fX, 1.f, 0.f, 0.f, "%.1f"))
			rState.Set_HazardTarget(vTarget);

		const std::optional<Shared::HAZARD_GEOMETRY>& optGeometry = rState.Get_HazardGeometry();
		if (!optGeometry.has_value())
		{
			ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "모양 없음: %s", rState.Get_HazardGeometryError().c_str());
			return;
		}
		const Shared::HAZARD_GEOMETRY& tGeometry = *optGeometry;
		ImGui::Text("중심 (%.1f, %.1f)  축 (%.3f, %.3f)  반지름 %.1f / 안 %.1f  반크기 (%.1f, %.1f)  반각 %.1f도",
			tGeometry.vCenter.fX, tGeometry.vCenter.fY, tGeometry.vAxis.fX, tGeometry.vAxis.fY,
			tGeometry.fRadius, tGeometry.fInnerRadius, tGeometry.vHalfSize.fX, tGeometry.vHalfSize.fY,
			tGeometry.fHalfAngleRad * 180.f / Shared::PI);
	}

	void Draw_HazardProgressSection(CBossSimState& rState)
	{
		ImGui::SeparatorText("진행");
		const Shared::COMPILED_HAZARD* pHazard = rState.Find_SelectedHazard();

		if (ImGui::Button("처음으로"))
			rState.Restart_HazardPreview();
		ImGui::SameLine();
		if (ImGui::Button("한 틱"))
			rState.Step_HazardPreview();
		ImGui::SameLine();
		if (ImGui::Button(rState.Is_HazardPlaying() ? "정지" : "재생"))
		{
			// 끝난 뒤 재생을 누르면 처음부터
			if (!rState.Is_HazardPlaying() && pHazard
				&& Shared::HAZARD_PHASE::Finished == Shared::Get_HazardPhase(*pHazard, rState.Get_HazardElapsed()))
				rState.Restart_HazardPreview();
			rState.Set_HazardPlaying(!rState.Is_HazardPlaying());
		}

		if (nullptr == pHazard)
		{
			ImGui::TextDisabled("표에 없는 프리셋 (표 다시 만들기)");
			return;
		}
		const uint32 iElapsed = rState.Get_HazardElapsed();
		ImGui::Text("경과 %u틱  단계 %s  (경고 %u틱 + 활성 %u틱, 재타격 %u틱)", iElapsed,
			Get_HazardPhaseName(Shared::Get_HazardPhase(*pHazard, iElapsed)),
			pHazard->iWarnTicks, pHazard->iActiveTicks, pHazard->iRehitTicks);
	}

	// 3·4단계: 판정 대상(더미)과 방 장판 목록
	void Draw_HazardJudgeSection(CBossSimState& rState)
	{
		ImGui::SeparatorText("판정 (더미)");
		const float fFont = ImGui::GetFontSize();
		const Shared::HAZARD_TARGET& tDummy = rState.Get_HazardDummy();
		float fRadius = tDummy.fRadius;
		float fHeight = tDummy.fHeight;
		bool bChanged = false;
		ImGui::SetNextItemWidth(fFont * 4.f);
		bChanged |= ImGui::DragFloat("반지름 (정규화)", &fRadius, 0.5f, 0.f, 500.f, "%.1f");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(fFont * 4.f);
		bChanged |= ImGui::DragFloat("높이", &fHeight, 0.5f, 0.f, 500.f, "%.1f");
		if (bChanged)
			rState.Set_HazardDummyShape(fRadius, fHeight);
		ImGui::TextDisabled("위치 = Simulation 더미 (DUMMY 모드에서 클릭·WASD). 테두리: 겹침 빨강 / 아님 초록");

		const Shared::COMPILED_HAZARD* pHazard = rState.Find_SelectedHazard();
		const std::optional<Shared::HAZARD_GEOMETRY>& optGeometry = rState.Get_HazardGeometry();
		if (nullptr != pHazard && optGeometry.has_value())
		{
			const bool bOverlap = Shared::Is_OverlapHazard(*optGeometry, tDummy.vFloorPos, tDummy.fRadius);
			ImGui::Text("미리보기: 겹침 %s, HIT %u회", bOverlap ? "예" : "아니오", rState.Get_PreviewHitCount());
			if (rState.Get_PreviewHitCount() > 0)
			{
				ImGui::SameLine();
				ImGui::TextColored(ImColor(COLOR_WARN_TEXT), "(마지막 %u틱)", rState.Get_PreviewLastHitTick());
			}
		}

		ImGui::SeparatorText("방 장판 (이벤트로 만든 툴 목록)");
		const size_t iRoomCount = rState.Get_RoomHazardCount();
		const size_t iToolCount = rState.Get_ToolHazardLiveCount();
		ImGui::Text("방 목록 %zu / 툴 목록 %zu, HIT %u회 (방 이벤트 창에 기록)", iRoomCount, iToolCount, rState.Get_RoomHitCount());
		if (iRoomCount != iToolCount)
			ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "두 목록 수가 다르다");
		for (const TOOL_HAZARD& tHazard : rState.Get_ToolHazards())
		{
			const uint32 iElapsed = rState.Get_ToolHazardElapsed(tHazard);
			ImGui::BulletText("#%u %s  경과 %u틱  %s%s", tHazard.iId, tHazard.pHazard->tData.strId.c_str(), iElapsed,
				Get_HazardPhaseName(Shared::Get_HazardPhase(*tHazard.pHazard, iElapsed)), tHazard.fCancelFade >= 0.f ? " (취소됨)" : "");
			if (Shared::HAZARD_TRACK::None != tHazard.eTrack)
			{
				ImGui::SameLine();
				ImGui::TextDisabled("추적 %s%s", Shared::HAZARD_TRACK::Player == tHazard.eTrack ? "플레이어 " : "보스",
					Shared::HAZARD_TRACK::Player == tHazard.eTrack ? std::to_string(tHazard.iTrackSlot).c_str() : "");
				ImGui::SameLine();
				ImGui::TextDisabled(tHazard.tTrackState.vLockedCenter.has_value() ? "(고정)" : "(따라가는 중)");
			}
		}
	}

	void Draw_HazardVisualRow(const char* pLabel, HAZARD_VISUAL_UI& tVisual, bool bBack, float fFont)
	{
		ImGui::PushID(pLabel);
		ImGui::TextUnformatted(pLabel);
		ImGui::SameLine(fFont * 3.f);
		Input_String("##Img", tVisual.strImg, fFont * 10.f);
		ImGui::SameLine();
		if (ImGui::Button("다시 읽기"))
			tVisual.bReload = true;
		ImGui::SameLine();
		if (tVisual.strImg.empty())
			ImGui::TextDisabled("(그리지 않음)");
		else if (!tVisual.strError.empty())
			ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "%s", tVisual.strError.c_str());
		else
			ImGui::Text("프레임 %d, 그림 영역 %.0f x %.0f", tVisual.iFrameCount,
				tVisual.vAreaMax.fX - tVisual.vAreaMin.fX, tVisual.vAreaMax.fY - tVisual.vAreaMin.fY);

		ImGui::Indent(fFont * 3.f);
		ImGui::SetNextItemWidth(fFont * 8.f);
		ImGui::DragFloat2("텍스처 반크기(px)", &tVisual.vTexHalf.fX, 0.5f, 0.f, 0.f, "%.1f");
		ImGui::SetItemTooltip("원·고리·부채꼴: x = 반지름만 쓴다.\n사각형·직선: (축 방향 반길이, 반폭). 그림 회전을 적용한 뒤의 크기");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(fFont * 4.f);
		ImGui::DragFloat("회전(도)", &tVisual.fTexRotDeg, 1.f, -360.f, 360.f, "%.0f");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(fFont * 8.f);
		ImGui::DragFloat2("중심 보정(px)", &tVisual.vTexOffset.fX, 0.5f, 0.f, 0.f, "%.1f");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(fFont * 4.f);
		ImGui::DragFloat("그림 누름", &tVisual.fTexDepthScale, 0.005f, 0.05f, 1.f, "%.3f");
		ImGui::SetItemTooltip("그림이 이미 세로로 눌려 있으면 그 비율 (warningfloor = 약 0.3). 1 = 안 눌림");
		ImGui::SameLine();
		ImGui::Checkbox("가산", &tVisual.bAdditive);
		ImGui::SetItemTooltip("배경이 검정인 add 그림은 가산 블렌드로 그려야 검정이 사라진다");
		if (bBack)
		{
			ImGui::SameLine();
			ImGui::SetNextItemWidth(fFont * 4.f);
			ImGui::DragInt("프레임 (-1 = 마지막)", &tVisual.iFixedFrame, 0.2f, -1, (std::max)(tVisual.iFrameCount - 1, -1));
		}
		ImGui::Unindent(fFont * 3.f);
		ImGui::PopID();
	}

	void Draw_HazardDrawSection(const CBossSimState& rState, HAZARD_DRAW_UI& tUI)
	{
		ImGui::SeparatorText("그리기 [임시]");
		const float fFont = ImGui::GetFontSize();

		ImGui::SetNextItemWidth(fFont * 10.f);
		ImGui::SliderFloat("그리기 k (세로 누름)", &tUI.fDrawDepthScale, 0.1f, 1.f, "%.3f");
		ImGui::SameLine();
		if (ImGui::Button("상수로"))
			tUI.fDrawDepthScale = Shared::FLOOR_DEPTH_SCALE;
		if (fabsf(tUI.fDrawDepthScale - Shared::FLOOR_DEPTH_SCALE) > 0.0005f)
			ImGui::TextColored(ImColor(COLOR_WARN_TEXT), "그리기 k ≠ 판정 k (%.3f): 그림과 외곽선이 일부러 어긋난다", Shared::FLOOR_DEPTH_SCALE);

		ImGui::Checkbox("바탕", &tUI.bShowBack);
		ImGui::SameLine();
		ImGui::Checkbox("채움", &tUI.bShowFill);
		ImGui::SameLine();
		ImGui::Checkbox("진행 채움", &tUI.bShowProgress);
		ImGui::SetItemTooltip("사각형·직선: 가운데 선에서 폭이 퍼짐 / 원: 중심에서 바깥으로 / 고리: 안쪽 원에서 바깥으로 / 부채꼴: 중심에서 끝까지");
		ImGui::SameLine();
		ImGui::Checkbox("판정 외곽선", &tUI.bShowOutline);
		ImGui::SameLine();
		ImGui::Checkbox("미리보기 장판", &tUI.bShowPreview);

		// 고른 프리셋 종류의 그림만 보여 준다
		const size_t iPreset = rState.Get_HazardPresetIndex();
		const std::vector<Shared::HAZARD_PRESET>& vecPresets = rState.Get_HazardPresets();
		if (iPreset >= vecPresets.size())
			return;
		const size_t iKind = static_cast<size_t>(vecPresets[iPreset].eKind);
		if (iKind >= tUI.arrKinds.size())
			return;

		ImGui::Text("%s 그림 (Resource/Effect/Hazard/<이름>.sprite.json)", Get_HazardKindName(vecPresets[iPreset].eKind));
		Draw_HazardVisualRow("바탕", tUI.arrKinds[iKind].tBack, true, fFont);
		Draw_HazardVisualRow("채움", tUI.arrKinds[iKind].tFill, false, fFont);
		ImGui::TextDisabled("진행도 = 경과 / 경고 틱 (Active면 1). 진행 채움은 이만큼 자라고, 채움 그림은 이 비율로 프레임을 넘긴다");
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

void Tool::Draw_BossTimelineWindow(const char* pWindowName, CBossSimState& rState)
{
	if (ImGui::Begin(pWindowName))
	{
		Draw_TimelineEditSection(rState);
		Draw_TimelineControlSection(rState);
		Draw_TimelineResultSection(rState);
		Draw_TimelineLogSection(rState);
	}
	ImGui::End();
}

void Tool::Draw_RoomEventWindow(const char* pWindowName, CBossSimState& rState)
{
	if (ImGui::Begin(pWindowName))
	{
		Draw_RoomCreateSection(rState);
		Draw_RoomControlSection(rState);
		Draw_RoomBossSection(rState);
		Draw_RoomPainSection(rState);
		Draw_RoomLogSection(rState);
	}
	ImGui::End();
}

void Tool::Draw_HazardWindow(const char* pWindowName, CBossSimState& rState, HAZARD_DRAW_UI& tUI)
{
	if (ImGui::Begin(pWindowName))
	{
		Draw_HazardPresetSection(rState);
		Draw_HazardPlaceSection(rState, tUI);
		Draw_HazardProgressSection(rState);
		Draw_HazardJudgeSection(rState);
		Draw_HazardDrawSection(rState, tUI);
	}
	ImGui::End();
}

bool Tool::Edit_PatternEntryTable(std::vector<Shared::PATTERN_ENTRY>& vecEntries)
{
	return Edit_EntryTable(vecEntries);
}

bool Tool::Edit_MoveTargetField(Shared::MOVE_TARGET& tTarget, float fFont)
{
	return Edit_MoveTarget(tTarget, fFont);
}

bool Tool::Edit_SpawnHazardArgs(Shared::SPAWN_HAZARD_ACTION& tSpawn, float fFont, const std::vector<Shared::HAZARD_PRESET>& vecPresets)
{
	// 시간표 창의 장판 생성 칸을 그대로 쓴다 (같은 위젯, 같은 기본값)
	Shared::ACTION_DATA tData = tSpawn;
	if (!Edit_ActionArgs(tData, fFont, vecPresets))
		return false;
	tSpawn = std::get<Shared::SPAWN_HAZARD_ACTION>(tData);
	return true;
}
