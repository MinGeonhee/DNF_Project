#include "pch.h"
#include "BossDataPanel.h"
#include "BossSimPanel.h"		// Edit_PatternEntryTable, Edit_MoveTargetField, Edit_SpawnHazardArgs

#pragma push_macro("max")
#undef max
#include "DataNames.h"
#pragma pop_macro("max")

USING(Tool)

namespace
{
	constexpr ImU32			COLOR_ERROR_TEXT	= IM_COL32(255, 110, 110, 255);
	constexpr ImU32			COLOR_WARN_TEXT		= IM_COL32(255, 200, 90, 255);
	constexpr ImU32			COLOR_OK_TEXT		= IM_COL32(120, 210, 120, 255);
	constexpr ImU32			COLOR_ADD_REF		= IM_COL32(90, 140, 90, 255);
	constexpr ImU32			COLOR_SUB_REF		= IM_COL32(150, 90, 90, 255);
	constexpr const char*	DEFAULT_ROOM_FILE	= "../../Data/Room/Piu.room.json";	// 툴 실행 위치(DNF_Tool/Default) 기준
	constexpr const char*	TIME_REF_KINDS[]	= { "clip", "clip@frame", "warn", "active" };

	// 창마다 남는 입력 상태 (ImGui 즉시 모드라 상태를 따로 둔다. 창은 하나라 정적 변수로 충분)
	struct PANEL_UI
	{
		std::string		strRoomPath{ DEFAULT_ROOM_FILE };
		bool			bTriedDefault{ false };
		size_t			iHazard{ 0 };
		size_t			iPattern{ 0 };
		// ID 입력칸 : 입력 중인 칸의 글자만 든다 (키 = ImGui ID). 바꾸기는 입력을 끝냈을 때 한 번
		std::unordered_map<ImGuiID, std::string>	umapIdEdit;
		// 시간 참조 넣기 팝업
		int32			iRefKind{ 0 };
		bool			bRefSub{ false };
		std::string		strRefName;
		int32			iRefFrame{ 0 };
		// 패턴 미리보기 (고른 패턴을 실행용으로 만든 결과)
		std::optional<Shared::PATTERN_DATA>	optPreview;
		std::string		strPreviewError;
		std::string		strSimMessage;
	};
	PANEL_UI g_tUI;

	std::string To_Utf8(const path& tPath)
	{
		const std::u8string strUtf8 = tPath.u8string();
		return std::string(strUtf8.begin(), strUtf8.end());
	}

	bool Input_String(const char* pLabel, std::string& strText, float fWidth)
	{
		char szBuffer[256]{};
		strncpy_s(szBuffer, strText.c_str(), _TRUNCATE);
		ImGui::SetNextItemWidth(fWidth);
		if (!ImGui::InputText(pLabel, szBuffer, sizeof(szBuffer)))
			return false;
		strText = szBuffer;
		return true;
	}

	// ID 칸 : 입력을 끝냈을 때 fnRename(새 이름) 을 부른다 (가리키는 곳까지 바꾸는 함수). 실패하면 원래 이름으로 되돌림
	template<typename FN>
	void Edit_IdField(const char* pLabel, const std::string& strCurrent, float fWidth, FN&& fnRename)
	{
		const ImGuiID iId = ImGui::GetID(pLabel);
		const auto iter = g_tUI.umapIdEdit.find(iId);
		std::string strBuffer = iter != g_tUI.umapIdEdit.end() ? iter->second : strCurrent;
		Input_String(pLabel, strBuffer, fWidth);
		if (ImGui::IsItemDeactivatedAfterEdit())
		{
			g_tUI.umapIdEdit.erase(iId);
			if (strBuffer != strCurrent)
				fnRename(strBuffer);	// 비었거나 겹치면 바꾸지 않음 (칸은 원래 이름으로 돌아감)
		}
		else if (ImGui::IsItemActive())
			g_tUI.umapIdEdit[iId] = strBuffer;
		else
			g_tUI.umapIdEdit.erase(iId);
		ImGui::SetItemTooltip("입력을 끝내면 바뀐다. 이 ID 를 가리키는 곳도 함께 바뀐다 (겹치거나 비면 되돌림)");
	}

	// SharedLib 이름표(DataNames.h) 콤보. 표 순서 = 콤보 순서
	template<typename ENUM, size_t N>
	bool Combo_Enum(const char* pLabel, ENUM& eValue, const Shared::ENUM_NAME<ENUM>(&arrTable)[N], float fWidth)
	{
		bool bChanged = false;
		ImGui::SetNextItemWidth(fWidth);
		if (ImGui::BeginCombo(pLabel, Shared::Enum_To_Name(arrTable, eValue)))
		{
			for (const Shared::ENUM_NAME<ENUM>& tEntry : arrTable)
			{
				if (ImGui::Selectable(tEntry.pName, tEntry.eValue == eValue))
				{
					eValue = tEntry.eValue;
					bChanged = true;
				}
			}
			ImGui::EndCombo();
		}
		return bChanged;
	}

	// 문자열 콤보. bAllowEmpty 면 맨 위에 "(없음)" = 빈 문자열
	bool Combo_String(const char* pLabel, std::string& strValue, const std::vector<std::string>& vecOptions, bool bAllowEmpty, float fWidth)
	{
		bool bChanged = false;
		ImGui::SetNextItemWidth(fWidth);
		const bool bMissing = !strValue.empty() && std::find(vecOptions.begin(), vecOptions.end(), strValue) == vecOptions.end();
		if (bMissing)
			ImGui::PushStyleColor(ImGuiCol_Text, COLOR_ERROR_TEXT);
		const bool bOpen = ImGui::BeginCombo(pLabel, strValue.empty() ? "(없음)" : strValue.c_str());
		if (bMissing)
			ImGui::PopStyleColor();
		if (bMissing)
			ImGui::SetItemTooltip("목록에 없는 이름 (저장 전 검사에서 실패)");
		if (bOpen)
		{
			if (bAllowEmpty && ImGui::Selectable("(없음)", strValue.empty()))
			{
				strValue.clear();
				bChanged = true;
			}
			for (const std::string& strOption : vecOptions)
			{
				if (ImGui::Selectable(strOption.c_str(), strOption == strValue))
				{
					strValue = strOption;
					bChanged = true;
				}
			}
			ImGui::EndCombo();
		}
		return bChanged;
	}

	// 클립 이름 목록 (차례로 틀 클립 등). 칸마다 콤보 + x, 끝에 +
	bool Edit_ClipList(const char* pLabel, std::vector<std::string>& vecClips, const std::vector<std::string>& vecOptions, float fFont)
	{
		bool bChanged = false;
		ImGui::PushID(pLabel);
		ImGui::TextUnformatted(pLabel);
		size_t iRemove = vecClips.size();
		for (size_t i = 0; i < vecClips.size(); ++i)
		{
			ImGui::SameLine();
			ImGui::PushID(static_cast<int32>(i));
			bChanged |= Combo_String("##Clip", vecClips[i], vecOptions, false, fFont * 7.f);
			ImGui::SameLine(0.f, 1.f);
			if (ImGui::SmallButton("x"))
				iRemove = i;
			ImGui::PopID();
		}
		if (iRemove < vecClips.size())
		{
			vecClips.erase(vecClips.begin() + static_cast<ptrdiff_t>(iRemove));
			bChanged = true;
		}
		ImGui::SameLine();
		if (ImGui::SmallButton("+"))
		{
			vecClips.push_back(vecOptions.empty() ? std::string() : vecOptions.front());
			bChanged = true;
		}
		ImGui::PopID();
		return bChanged;
	}

	std::vector<std::string> Get_HazardIds(const Shared::ROOM_BUNDLE& b)
	{
		std::vector<std::string> vecIds;
		for (const Shared::HAZARD_PRESET& h : b.vecHazards)
			vecIds.push_back(h.strId);
		return vecIds;
	}

	std::vector<std::string> Get_PatternIds(const Shared::ROOM_BUNDLE& b)
	{
		std::vector<std::string> vecIds;
		for (const Shared::PATTERN_DOC& d : b.vecPatternDocs)
			vecIds.push_back(d.strId);
		return vecIds;
	}

	// 숫자 목록 ("400, 300, 500") 입력. 바뀌고 모두 숫자면 true
	template<typename T>
	bool Edit_NumberList(const char* pLabel, std::vector<T>& vecValues, float fWidth)
	{
		std::ostringstream tOut;
		for (size_t i = 0; i < vecValues.size(); ++i)
			tOut << (i ? ", " : "") << vecValues[i];
		std::string strText = tOut.str();
		if (!Input_String(pLabel, strText, fWidth))
			return false;

		std::vector<T> vecParsed;
		std::stringstream tStream(strText);
		std::string strItem;
		while (std::getline(tStream, strItem, ','))
		{
			const size_t iBegin = strItem.find_first_not_of(" \t");
			if (iBegin == std::string::npos) continue;
			try
			{
				if constexpr (std::is_floating_point_v<T>)	vecParsed.push_back(static_cast<T>(std::stod(strItem.substr(iBegin))));
				else										vecParsed.push_back(static_cast<T>(std::stoul(strItem.substr(iBegin))));
			}
			catch (const std::exception&)
			{
				return false;	// 쓰는 중 (숫자가 아닌 글자) : 반영하지 않음
			}
		}
		vecValues = std::move(vecParsed);
		return true;
	}

	bool Drag_Ms(const char* pLabel, uint32& iMs, float fWidth)
	{
		int32 iValue = static_cast<int32>(iMs);
		ImGui::SetNextItemWidth(fWidth);
		if (!ImGui::DragInt(pLabel, &iValue, 5.f, 0, 600000))
			return false;
		iMs = static_cast<uint32>((std::max)(iValue, 0));
		return true;
	}

	bool Drag_Float(const char* pLabel, float& fValue, float fWidth, float fSpeed = 1.f, const char* pFormat = "%.0f")
	{
		ImGui::SetNextItemWidth(fWidth);
		return ImGui::DragFloat(pLabel, &fValue, fSpeed, 0.f, 0.f, pFormat);
	}

	bool Drag_Count(const char* pLabel, uint32& iValue, float fWidth)
	{
		int32 iEdit = static_cast<int32>(iValue);
		ImGui::SetNextItemWidth(fWidth);
		if (!ImGui::DragInt(pLabel, &iEdit, 0.1f, 0, 1000))
			return false;
		iValue = static_cast<uint32>((std::max)(iEdit, 0));
		return true;
	}

	// 시간 = ms + 참조 합 - 참조 합. 참조는 칩으로 보이고 누르면 빠진다. [+참조] 팝업으로 넣는다. 오른쪽에 푼 값
	bool Edit_Time(const char* pLabel, Shared::TIME_SPEC& tTime, const CBossDataState& rData, float fFont)
	{
		bool bChanged = false;
		ImGui::PushID(pLabel);
		ImGui::TextUnformatted(pLabel);
		ImGui::SameLine();
		ImGui::SetNextItemWidth(fFont * 4.f);
		bChanged |= ImGui::DragInt("##Ms", &tTime.iMs, 5.f, -600000, 600000, "%dms");

		auto fnChips = [&](std::vector<std::string>& vecRefs, const char* pSign, ImU32 iColor)
		{
			size_t iRemove = vecRefs.size();
			for (size_t i = 0; i < vecRefs.size(); ++i)
			{
				ImGui::SameLine();
				ImGui::PushID(static_cast<int32>(i));
				ImGui::PushStyleColor(ImGuiCol_Button, iColor);
				if (ImGui::SmallButton((std::string(pSign) + vecRefs[i]).c_str()))
					iRemove = i;
				ImGui::PopStyleColor();
				ImGui::SetItemTooltip("누르면 뺀다");
				ImGui::PopID();
			}
			if (iRemove < vecRefs.size())
			{
				vecRefs.erase(vecRefs.begin() + static_cast<ptrdiff_t>(iRemove));
				bChanged = true;
			}
		};
		ImGui::PushID("Add");
		fnChips(tTime.vecAdd, "+", COLOR_ADD_REF);
		ImGui::PopID();
		ImGui::PushID("Sub");
		fnChips(tTime.vecSub, "-", COLOR_SUB_REF);
		ImGui::PopID();

		ImGui::SameLine();
		if (ImGui::SmallButton("+참조"))
			ImGui::OpenPopup("##RefPopup");
		ImGui::SetItemTooltip("클립 길이, 클립에서 그림 프레임까지, 장판 경고·활성 시간을 더하거나 뺀다. 그 값이 바뀌면 이 시간도 따라온다");
		if (ImGui::BeginPopup("##RefPopup"))
		{
			if (ImGui::RadioButton("더하기", !g_tUI.bRefSub))
				g_tUI.bRefSub = false;
			ImGui::SameLine();
			if (ImGui::RadioButton("빼기", g_tUI.bRefSub))
				g_tUI.bRefSub = true;
			ImGui::SetNextItemWidth(fFont * 7.f);
			ImGui::Combo("종류", &g_tUI.iRefKind, TIME_REF_KINDS, IM_ARRAYSIZE(TIME_REF_KINDS));
			const bool bClip = g_tUI.iRefKind <= 1;
			const std::vector<std::string> vecNames = bClip ? rData.Get_ClipNames() : Get_HazardIds(rData.Get());
			Combo_String("이름", g_tUI.strRefName, vecNames, false, fFont * 10.f);
			if (g_tUI.iRefKind == 1)
			{
				ImGui::SetNextItemWidth(fFont * 5.f);
				ImGui::InputInt("그림 프레임", &g_tUI.iRefFrame);
			}
			if (ImGui::Button("넣기") && !g_tUI.strRefName.empty())
			{
				std::string strRef;
				switch (g_tUI.iRefKind)
				{
				case 0:		strRef = "clip:" + g_tUI.strRefName; break;
				case 1:		strRef = "clip:" + g_tUI.strRefName + "@" + std::to_string((std::max)(g_tUI.iRefFrame, 0)); break;
				case 2:		strRef = "warn:" + g_tUI.strRefName; break;
				default:	strRef = "active:" + g_tUI.strRefName; break;
				}
				(g_tUI.bRefSub ? tTime.vecSub : tTime.vecAdd).push_back(strRef);
				bChanged = true;
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}

		// 푼 값 (참조가 있을 때만)
		if (!tTime.vecAdd.empty() || !tTime.vecSub.empty())
		{
			std::string strError;
			const std::optional<int32_t> optMs = rData.Resolve_Time(tTime, &strError);
			ImGui::SameLine();
			if (optMs)
				ImGui::TextDisabled("= %dms", *optMs);
			else
			{
				ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "= ?");
				ImGui::SetItemTooltip("%s", strError.c_str());
			}
		}
		ImGui::PopID();
		return bChanged;
	}

	// ---- 보스 ----

	void Draw_BossTab(CBossDataState& rData)
	{
		Shared::ROOM_BUNDLE& b = rData.Edit();
		Shared::BOSS_FILE& f = b.tBossFile;
		const float fFont = ImGui::GetFontSize();
		bool bChanged = false;

		ImGui::SeparatorText("수치");
		bChanged |= Input_String("ID##Boss", f.strId, fFont * 8.f);
		bChanged |= Drag_Float("최대 HP", f.fMaxHp, fFont * 6.f, 100.f);
		ImGui::SameLine();
		bChanged |= Drag_Float("걷는 속도", f.fWalkSpeed, fFont * 4.f);
		ImGui::SameLine();
		bChanged |= Drag_Float("접근 거리", f.fApproachDist, fFont * 4.f);
		bChanged |= Drag_Ms("재정비 최소ms", f.iRepositionMinMs, fFont * 4.f);
		ImGui::SameLine();
		bChanged |= Drag_Ms("재정비 최대ms", f.iRepositionMaxMs, fFont * 4.f);
		ImGui::SameLine();
		bChanged |= Drag_Ms("끝 동작 대기ms", f.iRecoverMs, fFont * 4.f);
		ImGui::SetItemTooltip("패턴이 끝나고 걷기 전까지 서 있는 시간 (끝 동작 클립 길이에 맞춤)");
		ImGui::SetNextItemWidth(fFont * 8.f);
		bChanged |= ImGui::DragFloat2("발밑 크기", &f.vFootSize.fX, 1.f, 0.f, 0.f, "%.0f");

		ImGui::SeparatorText("패턴 선택 항목");
		ImGui::TextDisabled("조건 이름: HpBelow, HpAbove (값 = HP 비율), Near, Far (값 = 거리)");
		bChanged |= Edit_PatternEntryTable(f.vecEntries);
		if (ImGui::Button("항목 추가"))
		{
			Shared::PATTERN_ENTRY tEntry;
			tEntry.strPatternID = b.vecPatternDocs.empty() ? std::string() : b.vecPatternDocs.front().strId;
			tEntry.eCategory = Shared::PATTERN_CATEGORY::Medium;
			f.vecEntries.push_back(tEntry);
			bChanged = true;
		}
		// 항목 ID 는 패턴 문서 ID 와 같아야 한다 (없으면 검사에서 실패)
		for (const Shared::PATTERN_ENTRY& tEntry : f.vecEntries)
			if (std::none_of(b.vecPatternDocs.begin(), b.vecPatternDocs.end(), [&](const Shared::PATTERN_DOC& d) { return d.strId == tEntry.strPatternID; }))
				ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "패턴이 없는 항목: %s", tEntry.strPatternID.c_str());

		ImGui::SeparatorText("같이 쓰는 파일 (이 보스 파일 기준)");
		ImGui::TextDisabled("장판 %s / 패턴 %s / 이펙트 %s / 클립 %s / Action %s", f.strHazardFile.c_str(), f.strPatternFile.c_str(),
			f.strEffectFile.c_str(), f.strClipFile.c_str(), f.strActionFile.c_str());
		ImGui::TextDisabled("이펙트는 Effect 탭, 클립은 Animation 탭, 맵·스폰은 Map 탭에서 고친다");

		if (bChanged)
			rData.Mark_Dirty();
	}

	// ---- 장판 프리셋 ----

	bool Edit_HazardShape(Shared::HAZARD_PRESET& h, float fFont)
	{
		bool bChanged = false;
		bChanged |= Combo_Enum("종류", h.eKind, Shared::HAZARD_KIND_NAMES, fFont * 6.f);
		ImGui::SameLine();
		const float fWidth = fFont * 4.f;
		switch (h.eKind)
		{
		case Shared::HAZARD_KIND::Circle:	bChanged |= Drag_Float("반지름", h.fRadius, fWidth); break;
		case Shared::HAZARD_KIND::Ring:
			bChanged |= Drag_Float("안 반지름", h.fInnerRadius, fWidth);
			ImGui::SameLine();
			bChanged |= Drag_Float("바깥 반지름", h.fRadius, fWidth);
			break;
		case Shared::HAZARD_KIND::Box:
			bChanged |= Drag_Float("반길이", h.vHalfSize.fX, fWidth);
			ImGui::SameLine();
			bChanged |= Drag_Float("반폭", h.vHalfSize.fY, fWidth);
			break;
		case Shared::HAZARD_KIND::Line:		bChanged |= Drag_Float("반폭", h.fHalfWidth, fWidth); break;
		case Shared::HAZARD_KIND::Sector:
			bChanged |= Drag_Float("반지름", h.fRadius, fWidth);
			ImGui::SameLine();
			bChanged |= Drag_Float("반각", h.fHalfAngleDeg, fWidth);
			break;
		default: break;
		}
		ImGui::SameLine();
		ImGui::TextDisabled("(정규화 바닥 공간)");
		return bChanged;
	}

	void Draw_HazardTab(CBossDataState& rData)
	{
		Shared::ROOM_BUNDLE& b = rData.Edit();
		std::vector<Shared::HAZARD_PRESET>& vecHazards = b.vecHazards;
		const float fFont = ImGui::GetFontSize();
		bool bChanged = false;

		// 왼쪽 목록
		if (ImGui::BeginChild("##HazardList", ImVec2(fFont * 12.f, 0.f), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX))
		{
			if (ImGui::SmallButton("추가"))
			{
				Shared::HAZARD_PRESET h;
				h.strId = "hazard_" + std::to_string(vecHazards.size());
				h.fRadius = 90.f;
				h.iWarnMs = 1000;
				h.fDamage = 50.f;
				vecHazards.push_back(h);
				g_tUI.iHazard = vecHazards.size() - 1;
				bChanged = true;
			}
			ImGui::SameLine();
			if (ImGui::SmallButton("복제") && g_tUI.iHazard < vecHazards.size())
			{
				Shared::HAZARD_PRESET h = vecHazards[g_tUI.iHazard];
				h.strId += "_copy";
				vecHazards.insert(vecHazards.begin() + static_cast<ptrdiff_t>(g_tUI.iHazard) + 1, h);
				++g_tUI.iHazard;
				bChanged = true;
			}
			ImGui::SameLine();
			const size_t iRefs = g_tUI.iHazard < vecHazards.size() ? rData.Count_HazardRefs(vecHazards[g_tUI.iHazard].strId) : 0;
			ImGui::BeginDisabled(iRefs > 0 || g_tUI.iHazard >= vecHazards.size());
			if (ImGui::SmallButton("지우기"))
			{
				vecHazards.erase(vecHazards.begin() + static_cast<ptrdiff_t>(g_tUI.iHazard));
				g_tUI.iHazard = g_tUI.iHazard > 0 ? g_tUI.iHazard - 1 : 0;
				bChanged = true;
			}
			ImGui::EndDisabled();
			if (iRefs > 0)
				ImGui::SetItemTooltip("가리키는 곳 %zu 개 (패턴 액션·시간 참조·보기). 먼저 그쪽을 바꾼다", iRefs);

			for (size_t i = 0; i < vecHazards.size(); ++i)
				if (ImGui::Selectable((vecHazards[i].strId + "##" + std::to_string(i)).c_str(), i == g_tUI.iHazard))
					g_tUI.iHazard = i;
		}
		ImGui::EndChild();
		ImGui::SameLine();

		// 오른쪽 속성
		if (ImGui::BeginChild("##HazardProps", ImVec2(0.f, 0.f)) && g_tUI.iHazard < vecHazards.size())
		{
			Shared::HAZARD_PRESET& h = vecHazards[g_tUI.iHazard];
			Edit_IdField("ID##Hazard", h.strId, fFont * 10.f, [&](const std::string& strNew) { return rData.Rename_Hazard(h.strId, strNew); });

			ImGui::SeparatorText("모양");
			bChanged |= Edit_HazardShape(h, fFont);

			ImGui::SeparatorText("시간");
			bChanged |= Drag_Ms("경고ms", h.iWarnMs, fFont * 4.f);
			ImGui::SameLine();
			bChanged |= Drag_Ms("활성ms", h.iActiveMs, fFont * 4.f);
			ImGui::SetItemTooltip("0 = 한 틱 폭발");
			ImGui::SameLine();
			bChanged |= Drag_Ms("재타격ms", h.iRehitMs, fFont * 4.f);
			ImGui::SetItemTooltip("0 = 활성 동안 한 번만");
			ImGui::SameLine();
			bChanged |= Drag_Ms("추적ms", h.iTrackMs, fFont * 4.f);
			ImGui::SetItemTooltip("0 = 고정. 그 시간 동안 대상을 따라감 (경고 이하). 원·고리·사각형만");

			ImGui::SeparatorText("판정");
			bChanged |= Drag_Float("대미지", h.fDamage, fFont * 4.f);
			ImGui::SameLine();
			bool bUnlimited = h.fHitHeight >= Shared::HIT_HEIGHT_UNLIMITED;
			if (ImGui::Checkbox("높이 무제한", &bUnlimited))
			{
				h.fHitHeight = bUnlimited ? Shared::HIT_HEIGHT_UNLIMITED : 50.f;
				bChanged = true;
			}
			if (!bUnlimited)
			{
				ImGui::SameLine();
				bChanged |= Drag_Float("맞는 최대 높이", h.fHitHeight, fFont * 4.f);
			}

			ImGui::SeparatorText("그리기 (판정과 무관, 서버는 쓰지 않음)");
			bChanged |= Combo_Enum("채움", h.eFill, Shared::HAZARD_FILL_NAMES, fFont * 7.f);
			ImGui::SetItemTooltip("Steady = 경고 동안 일정한 빠르기로 참 (추적 장판의 두 단계 채움 대신)");
			ImGui::SameLine();
			bool bNoWarning = h.strVisualId == Shared::HAZARD_VISUAL_NONE;
			if (ImGui::Checkbox("경고 그리지 않음", &bNoWarning))
			{
				h.strVisualId = bNoWarning ? Shared::HAZARD_VISUAL_NONE : std::string();
				bChanged = true;
			}
			ImGui::SetItemTooltip("경고 범위 없이 터지는 장판 (이펙트만 보임)");
			if (!bNoWarning)
			{
				ImGui::SameLine();
				bChanged |= Input_String("경고 그림", h.strVisualId, fFont * 8.f);
				ImGui::SetItemTooltip("그림 이름표. 지금 클라는 none 만 구분하고, 경고 범위는 모양(종류)대로 그린다");
			}
			const std::vector<std::string> vecEffects = rData.Get_EffectIds();
			bChanged |= Combo_String("생길 때 이펙트", h.strSpawnEffectId, vecEffects, true, fFont * 9.f);
			ImGui::SameLine();
			bChanged |= Combo_String("터질 때 이펙트", h.strImpactEffectId, vecEffects, true, fFont * 9.f);
			bChanged |= Combo_String("날아오는 동안 이펙트", h.strProjectileEffectId, vecEffects, true, fFont * 9.f);
			ImGui::SetItemTooltip("패턴 spawn 의 출발 높이(sourceHeight)가 0보다 클 때, 출발점에서 장판까지 날아오는 투사체 그림.\n"
				"그림의 앞쪽(Effect 탭 forwardDeg)을 날아가는 쪽으로 돌려 반복 재생한다. 비면 계산한 분홍 마름모");

			ImGui::Spacing();
			ImGui::TextDisabled("가리키는 곳: %zu 개 (패턴 액션·시간 참조·보기)", rData.Count_HazardRefs(h.strId));
		}
		ImGui::EndChild();

		if (bChanged)
			rData.Mark_Dirty();
	}

	// ---- 패턴 ----

	Shared::DOC_ACTION_DATA Make_DefaultDocAction(size_t iTypeIndex, const std::string& strPreset)
	{
		switch (iTypeIndex)
		{
		case 1:		return Shared::DOC_TELEPORT{ Shared::MOVE_TARGET{ Shared::MOVE_ANCHOR::NearestPlayer, {} } };
		case 2:		return Shared::DOC_CHASE{ 300.f, 0.f, {} };
		case 3:		return Shared::DOC_MOVE_TO{ Shared::MOVE_TARGET{ Shared::MOVE_ANCHOR::NearestPlayer, {} }, 300.f, {} };
		case 4:		return Shared::DOC_STOP{};
		case 5:		return Shared::DOC_WAIT{ 500, 2000 };
		case 6:
		{
			Shared::DOC_SPAWN tSpawn;
			tSpawn.tSpawn.strPresetId = strPreset;
			tSpawn.tSpawn.tPos = Shared::MOVE_TARGET{ Shared::MOVE_ANCHOR::Self, {} };
			tSpawn.tSpawn.tTarget = Shared::MOVE_TARGET{ Shared::MOVE_ANCHOR::NearestPlayer, {} };
			tSpawn.tSpawn.tSource = Shared::MOVE_TARGET{ Shared::MOVE_ANCHOR::Self, {} };
			return tSpawn;
		}
		case 7:		return Shared::DOC_FILL{ strPreset, 10.f, {} };
		case 8:		return Shared::DOC_RING{ strPreset, Shared::MOVE_TARGET{ Shared::MOVE_ANCHOR::NearestPlayer, {} }, 8, 0.f, 10.f };
		case 9:		return Shared::DOC_SPIRAL{ strPreset, Shared::MOVE_TARGET{ Shared::MOVE_ANCHOR::NearestPlayer, {} }, 400.f, 10.f, 100, -90.f };
		case 10:	return Shared::DOC_ROW{ strPreset, {}, 0, Shared::MOVE_ANCHOR::SelfTowardCenter, 100.f, 100.f, 5, 100 };
		case 11:	return Shared::DOC_SCATTER{ strPreset, 300.f, 10.f, { 200, 200, 200 } };
		case 12:
		{
			Shared::DOC_REPEAT tRepeat;
			tRepeat.tSpawn.strPresetId = strPreset;
			tRepeat.tSpawn.tPos = Shared::MOVE_TARGET{ Shared::MOVE_ANCHOR::Self, {} };
			tRepeat.tSpawn.tTarget = Shared::MOVE_TARGET{ Shared::MOVE_ANCHOR::NearestPlayer, {} };
			tRepeat.tSpawn.tSource = Shared::MOVE_TARGET{ Shared::MOVE_ANCHOR::Self, {} };
			tRepeat.iCount = 3;
			tRepeat.iStepMs = 200;
			return tRepeat;
		}
		case 13:	return Shared::DOC_SIGNAL{ "tether" };
		default:	return Shared::DOC_LOG{ "새 액션" };
		}
	}

	bool Combo_Anchor(const char* pLabel, Shared::MOVE_ANCHOR& eAnchor, float fFont)
	{
		bool bChanged = false;
		ImGui::SetNextItemWidth(fFont * 8.f);
		if (ImGui::BeginCombo(pLabel, Get_MoveAnchorName(eAnchor)))
		{
			for (size_t i = 0; i < MOVE_ANCHOR_COUNT; ++i)
			{
				const Shared::MOVE_ANCHOR eOption = static_cast<Shared::MOVE_ANCHOR>(i);
				if (ImGui::Selectable(Get_MoveAnchorName(eOption), eOption == eAnchor))
				{
					eAnchor = eOption;
					bChanged = true;
				}
			}
			ImGui::EndCombo();
		}
		return bChanged;
	}

	// 문서 액션 종류별 칸. 종류가 늘면 컴파일 오류 (visit + static_assert)
	bool Edit_DocActionArgs(Shared::DOC_ACTION_DATA& tData, const CBossDataState& rData, float fFont)
	{
		const std::vector<Shared::HAZARD_PRESET>& vecPresets = rData.Get().vecHazards;
		const std::vector<std::string> vecHazardIds = Get_HazardIds(rData.Get());
		const float fNum = fFont * 4.f;
		return std::visit([&](auto& a) -> bool
		{
			using T = std::decay_t<decltype(a)>;
			bool bChanged = false;
			if constexpr (std::is_same_v<T, Shared::DOC_LOG>)
				bChanged |= Input_String("##Log", a.strText, fFont * 16.f);
			else if constexpr (std::is_same_v<T, Shared::DOC_TELEPORT>)
			{
				bChanged |= Edit_MoveTargetField(a.tTarget, fFont);
				ImGui::SameLine();
				bChanged |= ImGui::Checkbox("격자 무시", &a.isIgnoreGrid);
			}
			else if constexpr (std::is_same_v<T, Shared::DOC_CHASE>)
			{
				bChanged |= Drag_Float("속도", a.fSpeed, fNum);
				ImGui::SameLine();
				bChanged |= Drag_Float("멈춤 거리", a.fStopDist, fNum);
				bChanged |= Edit_Time("기간 (0 = 패턴 끝까지)", a.tDuration, rData, fFont);
			}
			else if constexpr (std::is_same_v<T, Shared::DOC_MOVE_TO>)
			{
				bChanged |= Edit_MoveTargetField(a.tTarget, fFont);
				ImGui::SameLine();
				bChanged |= Drag_Float("속도", a.fSpeed, fNum);
				ImGui::SameLine();
				bChanged |= ImGui::Checkbox("격자 무시", &a.isIgnoreGrid);
				bChanged |= Edit_Time("기간", a.tDuration, rData, fFont);
			}
			else if constexpr (std::is_same_v<T, Shared::DOC_STOP>)
				ImGui::TextDisabled("(인자 없음)");
			else if constexpr (std::is_same_v<T, Shared::DOC_WAIT>)
			{
				bChanged |= Drag_Ms("최소ms", a.iMinMs, fNum);
				ImGui::SameLine();
				bChanged |= Drag_Ms("최대ms", a.iMaxMs, fNum);
				ImGui::SameLine();
				ImGui::TextDisabled("(뒤 액션 전체를 이만큼 늦춤)");
			}
			else if constexpr (std::is_same_v<T, Shared::DOC_SPAWN>)
				bChanged |= Edit_SpawnHazardArgs(a.tSpawn, fFont, vecPresets);
			else if constexpr (std::is_same_v<T, Shared::DOC_FILL>)
			{
				bChanged |= Combo_String("프리셋", a.strPresetId, vecHazardIds, false, fFont * 8.f);
				ImGui::SameLine();
				bChanged |= Drag_Float("간격 여유", a.fGap, fNum);
				ImGui::SameLine();
				bChanged |= Combo_String("비울 띠 (그 장판 반폭)", a.strBandPresetId, vecHazardIds, true, fFont * 8.f);
			}
			else if constexpr (std::is_same_v<T, Shared::DOC_RING>)
			{
				bChanged |= Combo_String("프리셋", a.strPresetId, vecHazardIds, false, fFont * 8.f);
				ImGui::SameLine();
				ImGui::TextUnformatted("중심");
				ImGui::SameLine();
				bChanged |= Edit_MoveTargetField(a.tCenter, fFont);
				bChanged |= Drag_Count("개수", a.iCount, fNum);
				ImGui::SameLine();
				bChanged |= Drag_Float("시작 각도", a.fStartDeg, fNum);
				ImGui::SameLine();
				bChanged |= Drag_Float("간격 여유", a.fGap, fNum);
			}
			else if constexpr (std::is_same_v<T, Shared::DOC_SPIRAL>)
			{
				bChanged |= Combo_String("프리셋", a.strPresetId, vecHazardIds, false, fFont * 8.f);
				ImGui::SameLine();
				ImGui::TextUnformatted("중심");
				ImGui::SameLine();
				bChanged |= Edit_MoveTargetField(a.tCenter, fFont);
				bChanged |= Drag_Float("시작 반지름", a.fStartRadius, fNum);
				ImGui::SameLine();
				bChanged |= Drag_Float("간격 여유", a.fGap, fNum);
				ImGui::SameLine();
				bChanged |= Drag_Ms("한 칸ms", a.iStepMs, fNum);
				ImGui::SameLine();
				bChanged |= Drag_Float("시작 각도", a.fStartDeg, fNum);
				ImGui::SetNextItemWidth(fNum);
				bChanged |= ImGui::DragFloat("세로/가로 비", &a.fAspect, 0.01f, 0.05f, 1.f, "%.2f");
				ImGui::SetItemTooltip("1 = 원. 맵이 가로로 길면 줄여서 맵 전체를 덮는 타원으로 (정규화 바닥 공간)");
				ImGui::SameLine();
				bChanged |= Drag_Float("가운데 비울 반지름", a.fEndRadius, fNum);
				ImGui::SetItemTooltip("가운데에서 이 거리 안에는 놓지 않고 거기서 끝 (보스 자리). 0 = 끝까지 가고 마지막에 가운데 하나");
			}
			else if constexpr (std::is_same_v<T, Shared::DOC_ROW>)
			{
				bChanged |= Combo_String("프리셋", a.strPresetId, vecHazardIds, false, fFont * 8.f);
				ImGui::SameLine();
				bChanged |= Combo_String("번갈아 프리셋", a.strAltPresetId, vecHazardIds, true, fFont * 8.f);
				ImGui::SameLine();
				bChanged |= Drag_Count("몇 번째마다", a.iAltEvery, fNum);
				bChanged |= Combo_Anchor("기준", a.eAnchor, fFont);
				ImGui::SameLine();
				bChanged |= Drag_Float("시작 x", a.fStartX, fNum);
				ImGui::SameLine();
				bChanged |= Drag_Float("간격 x", a.fStepX, fNum);
				ImGui::SameLine();
				bChanged |= Drag_Count("개수", a.iCount, fNum);
				ImGui::SameLine();
				bChanged |= Drag_Ms("한 칸ms", a.iStepMs, fNum);
				bChanged |= Drag_Count("무작위 줄 수", a.iRandomLanes, fNum);
				ImGui::SetItemTooltip("0 = 기준 깊이 그대로. N = 격자를 깊이로 N 줄로 나눠 줄마다 무작위 하나 (한 줄 안은 같은 깊이)");
				ImGui::SameLine();
				bChanged |= Drag_Count("반복", a.iRepeat, fNum);
				ImGui::SameLine();
				bChanged |= Drag_Ms("반복 간격ms", a.iRepeatMs, fNum);
				a.iRepeat = (std::max)(a.iRepeat, 1u);
			}
			else if constexpr (std::is_same_v<T, Shared::DOC_SCATTER>)
			{
				bChanged |= Combo_String("프리셋", a.strPresetId, vecHazardIds, false, fFont * 8.f);
				ImGui::SameLine();
				bool bMap = a.eAnchor == Shared::MOVE_ANCHOR::MapRandom;
				if (ImGui::Checkbox("맵 전체", &bMap))
				{
					a.eAnchor = bMap ? Shared::MOVE_ANCHOR::MapRandom : Shared::MOVE_ANCHOR::SelfRandom;
					bChanged = true;
				}
				ImGui::SetItemTooltip("켜면 맵 전체에서 무작위 (MapRandom), 끄면 보스 둘레 (SelfRandom)");
				ImGui::SameLine();
				bChanged |= Drag_Float(bMap ? "격자 끝 여백" : "영역 반지름", a.fAreaRadius, fNum);
				ImGui::SameLine();
				bChanged |= Drag_Float("간격 여유", a.fGap, fNum);
				bChanged |= Edit_NumberList("간격ms 목록 (쉼표)", a.vecGapsMs, fFont * 16.f);
				ImGui::SetItemTooltip("하나씩 생기는 사이 시간. 개수 = 목록 길이. 비우면 아래 개수 × 간격");
				if (a.vecGapsMs.empty())
				{
					bChanged |= Drag_Count("개수", a.iCount, fNum);
					ImGui::SameLine();
					bChanged |= Drag_Ms("간격ms", a.iStepMs, fNum);
				}
			}
			else if constexpr (std::is_same_v<T, Shared::DOC_REPEAT>)
			{
				bChanged |= Edit_SpawnHazardArgs(a.tSpawn, fFont, vecPresets);
				bChanged |= Drag_Count("반복", a.iCount, fNum);
				ImGui::SameLine();
				bChanged |= Drag_Ms("간격ms", a.iStepMs, fNum);
				ImGui::SameLine();
				ImGui::SetNextItemWidth(fFont * 7.f);
				bChanged |= ImGui::DragFloat2("위치 한 칸", &a.vPosStep.fX, 1.f, 0.f, 0.f, "%.0f");
				ImGui::SameLine();
				ImGui::SetNextItemWidth(fFont * 7.f);
				bChanged |= ImGui::DragFloat2("출발 한 칸", &a.vSourceStep.fX, 1.f, 0.f, 0.f, "%.0f");
				bChanged |= Edit_NumberList("출발 높이 목록 (쉼표)", a.vecSourceHeights, fFont * 16.f);
			}
			else if constexpr (std::is_same_v<T, Shared::DOC_SIGNAL>)
			{
				bChanged |= Input_String("신호##Signal", a.strSignal, fFont * 8.f);
				ImGui::SetItemTooltip("이 시각에 보스 기믹에 알릴 이름. 줍기·기믹 탭 줄기 끊기의 시작 신호와 같아야 시작함");
			}
			else
				static_assert(sizeof(T) == 0, "처리하지 않은 문서 액션 종류");
			return bChanged;
		}, tData);
	}

	void Draw_PatternTab(CBossDataState& rData, CBossSimState& rSim)
	{
		Shared::ROOM_BUNDLE& b = rData.Edit();
		std::vector<Shared::PATTERN_DOC>& vecDocs = b.vecPatternDocs;
		const float fFont = ImGui::GetFontSize();
		bool bChanged = false;

		if (ImGui::BeginChild("##PatternList", ImVec2(fFont * 12.f, 0.f), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX))
		{
			if (ImGui::SmallButton("추가"))
			{
				Shared::PATTERN_DOC tDoc;
				tDoc.strId = "P" + std::to_string(vecDocs.size() + 1) + "_New";
				tDoc.vecActions.push_back(Shared::DOC_ACTION{ {}, Shared::DOC_LOG{ "start" } });
				vecDocs.push_back(tDoc);
				g_tUI.iPattern = vecDocs.size() - 1;
				bChanged = true;
			}
			ImGui::SameLine();
			if (ImGui::SmallButton("복제") && g_tUI.iPattern < vecDocs.size())
			{
				Shared::PATTERN_DOC tDoc = vecDocs[g_tUI.iPattern];
				tDoc.strId += "_copy";
				vecDocs.insert(vecDocs.begin() + static_cast<ptrdiff_t>(g_tUI.iPattern) + 1, tDoc);
				++g_tUI.iPattern;
				bChanged = true;
			}
			ImGui::SameLine();
			const size_t iRefs = g_tUI.iPattern < vecDocs.size() ? rData.Count_PatternRefs(vecDocs[g_tUI.iPattern].strId) : 0;
			ImGui::BeginDisabled(iRefs > 0 || g_tUI.iPattern >= vecDocs.size());
			if (ImGui::SmallButton("지우기"))
			{
				vecDocs.erase(vecDocs.begin() + static_cast<ptrdiff_t>(g_tUI.iPattern));
				g_tUI.iPattern = g_tUI.iPattern > 0 ? g_tUI.iPattern - 1 : 0;
				bChanged = true;
			}
			ImGui::EndDisabled();
			if (iRefs > 0)
				ImGui::SetItemTooltip("선택 항목·보기 %zu 곳이 가리킨다. 먼저 보스 탭 항목과 보기 탭에서 지운다", iRefs);

			for (size_t i = 0; i < vecDocs.size(); ++i)
				if (ImGui::Selectable((vecDocs[i].strId + "##" + std::to_string(i)).c_str(), i == g_tUI.iPattern))
				{
					g_tUI.iPattern = i;
					g_tUI.optPreview.reset();
					g_tUI.strPreviewError.clear();
				}
		}
		ImGui::EndChild();
		ImGui::SameLine();

		if (ImGui::BeginChild("##PatternDoc", ImVec2(0.f, 0.f)) && g_tUI.iPattern < vecDocs.size())
		{
			Shared::PATTERN_DOC& tDoc = vecDocs[g_tUI.iPattern];
			Edit_IdField("ID##Pattern", tDoc.strId, fFont * 10.f, [&](const std::string& strNew) { return rData.Rename_Pattern(tDoc.strId, strNew); });
			bChanged |= Edit_Time("꼬리 (마지막 액션 끝 뒤)", tDoc.tTail, rData, fFont);

			// 만들어 보기 : 편집할 때마다 (값싼 계산)
			{
				std::string strError;
				const std::optional<Shared::PATTERN_DATA> optBuilt = rData.Build_Pattern(g_tUI.iPattern, &strError);
				if (optBuilt)
					ImGui::TextColored(ImColor(COLOR_OK_TEXT), "만들기 성공 : 길이 %ums, 실행 액션 %zu 개", optBuilt->iLengthMs, optBuilt->vecActions.size());
				else
					ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "만들기 실패 : %s", strError.c_str());

				ImGui::BeginDisabled(!optBuilt);
				if (ImGui::Button("타임라인 창으로 보내기"))
				{
					rSim.Modify_EditTimeline([&optBuilt](Shared::PATTERN_DATA& tEdit) { tEdit = *optBuilt; });
					rSim.Compile_Timeline();
					g_tUI.strSimMessage = "보스 타임라인 창에 넣고 변환했습니다: " + optBuilt->strID;
				}
				ImGui::SetItemTooltip("실행용으로 펼친 시간표를 보스 타임라인 창 편집본으로 (그 창에서 틱 진행)");
				ImGui::SameLine();
				if (ImGui::Button("이 패턴만 소환"))
				{
					if (rData.Validate())
					{
						rSim.Apply_BossData(b.vecHazards, b.tBossFile.vecPickups, *rData.Get_Built());
						rSim.Modify_EditTimeline([&optBuilt](Shared::PATTERN_DATA& tEdit) { tEdit = *optBuilt; });
						rSim.Compile_Timeline();
						rSim.Set_SinglePatternMode(true);
						g_tUI.strSimMessage = rSim.Respawn_Boss() ? "이 패턴만 반복하는 보스를 소환했습니다 (방 이벤트 창에서 진행)" : "소환 실패: " + rSim.Get_BossError();
					}
					else
						g_tUI.strSimMessage = "검사 실패라 적용하지 않았습니다: " + rData.Get_ValidateError();
				}
				ImGui::SetItemTooltip("묶음 전체를 시뮬레이션에 적용하고, 단일 패턴 검사로 이 패턴만 반복 소환");
				ImGui::EndDisabled();
			}

			ImGui::SeparatorText("액션 (시간은 패턴 시작부터)");
			std::optional<size_t> optRemove, optUp, optDown, optCopy;
			const std::string strFirstPreset = b.vecHazards.empty() ? std::string() : b.vecHazards.front().strId;
			for (size_t i = 0; i < tDoc.vecActions.size(); ++i)
			{
				Shared::DOC_ACTION& tAction = tDoc.vecActions[i];
				ImGui::PushID(static_cast<int32>(i));
				ImGui::Separator();
				ImGui::Text("%zu", i);
				ImGui::SameLine();
				if (ImGui::ArrowButton("##Up", ImGuiDir_Up))		optUp = i;
				ImGui::SameLine();
				if (ImGui::ArrowButton("##Down", ImGuiDir_Down))	optDown = i;
				ImGui::SameLine();
				if (ImGui::SmallButton("복제"))						optCopy = i;
				ImGui::SameLine();
				if (ImGui::SmallButton("지우기"))					optRemove = i;
				ImGui::SameLine();
				int32 iType = static_cast<int32>(tAction.data.index());
				ImGui::SetNextItemWidth(fFont * 6.f);
				if (ImGui::Combo("##Type", &iType, Shared::DOC_ACTION_TYPE_NAMES, IM_ARRAYSIZE(Shared::DOC_ACTION_TYPE_NAMES)))
				{
					tAction.data = Make_DefaultDocAction(static_cast<size_t>(iType), strFirstPreset);
					bChanged = true;
				}
				ImGui::SameLine();
				bChanged |= Edit_Time("시간", tAction.tTime, rData, fFont);
				ImGui::Indent();
				bChanged |= Edit_DocActionArgs(tAction.data, rData, fFont);
				ImGui::Unindent();
				ImGui::PopID();
			}
			if (optUp && *optUp > 0)
			{
				std::swap(tDoc.vecActions[*optUp], tDoc.vecActions[*optUp - 1]);
				bChanged = true;
			}
			if (optDown && *optDown + 1 < tDoc.vecActions.size())
			{
				std::swap(tDoc.vecActions[*optDown], tDoc.vecActions[*optDown + 1]);
				bChanged = true;
			}
			if (optCopy)
			{
				tDoc.vecActions.insert(tDoc.vecActions.begin() + static_cast<ptrdiff_t>(*optCopy) + 1, tDoc.vecActions[*optCopy]);
				bChanged = true;
			}
			if (optRemove)
			{
				tDoc.vecActions.erase(tDoc.vecActions.begin() + static_cast<ptrdiff_t>(*optRemove));
				bChanged = true;
			}
			ImGui::Separator();
			if (ImGui::Button("액션 추가"))
			{
				tDoc.vecActions.push_back(Shared::DOC_ACTION{ {}, Shared::DOC_LOG{ "새 액션" } });
				bChanged = true;
			}
			ImGui::TextDisabled("ring·spiral·row·scatter·repeat·fill 은 실행할 때 여러 장판 생성으로 펼쳐진다 (간격 = 지름 + 여유)");
		}
		ImGui::EndChild();

		if (bChanged)
			rData.Mark_Dirty();
	}

	// ---- 보기 (클라 보스 동작) ----

	void Draw_LookTab(CBossDataState& rData)
	{
		Shared::ROOM_BUNDLE& b = rData.Edit();
		Shared::BOSS_LOOK& l = b.tBossFile.tLook;
		const std::vector<std::string>& vecClips = rData.Get_ClipNames();
		const float fFont = ImGui::GetFontSize();
		const float fCombo = fFont * 8.f;
		bool bChanged = false;

		ImGui::SeparatorText("본체");
		bChanged |= Input_String("본체 sprite (확장자 없이, 보스 파일 기준)", l.strBody, fFont * 18.f);
		bChanged |= Combo_String("대기", l.strIdle, vecClips, false, fCombo);
		ImGui::SameLine();
		bChanged |= Combo_String("첫 등장", l.strAppearFirst, vecClips, true, fCombo);
		ImGui::SameLine();
		bChanged |= Combo_String("나타남", l.strAppear, vecClips, true, fCombo);
		bChanged |= Combo_String("사라짐 (끝나면 숨음)", l.strVanish, vecClips, true, fCombo);
		ImGui::SameLine();
		bChanged |= Combo_String("걷기", l.strWalk, vecClips, true, fCombo);
		ImGui::SameLine();
		bChanged |= Combo_String("그로기", l.strGroggy, vecClips, true, fCombo);
		ImGui::SameLine();
		bChanged |= Combo_String("그로기 이펙트", l.strGroggyEffect, rData.Get_EffectIds(), true, fCombo);
		ImGui::SetItemTooltip("그로기 동안 보스 몸에 켜 두는 이펙트 (묶음 이펙트면 조각까지). 그로기가 끝나면 꺼짐");
		bChanged |= Combo_String("떠 있기", l.strHover, vecClips, true, fCombo);
		ImGui::SameLine();
		bChanged |= Drag_Float("높이", l.fHoverHeight, fFont * 3.f);
		ImGui::SameLine();
		bChanged |= Drag_Float("흔들림", l.fHoverAmplitude, fFont * 3.f);
		ImGui::SameLine();
		bChanged |= Drag_Float("Hz", l.fHoverHz, fFont * 3.f, 0.05f, "%.2f");

		ImGui::SeparatorText("패턴별 동작");
		// 보기가 없는 패턴 (기본 : 대기 클립 그대로)
		for (const Shared::PATTERN_DOC& tDoc : b.vecPatternDocs)
		{
			if (nullptr != l.Find(tDoc.strId)) continue;
			ImGui::PushID(tDoc.strId.c_str());
			if (ImGui::SmallButton(("보기 추가: " + tDoc.strId).c_str()))
			{
				Shared::BOSS_PATTERN_LOOK tLook;
				tLook.strPatternId = tDoc.strId;
				l.vecPatterns.push_back(tLook);
				bChanged = true;
			}
			ImGui::PopID();
			ImGui::SameLine();
		}
		ImGui::NewLine();

		if (ImGui::BeginTabBar("##LookPatterns", ImGuiTabBarFlags_FittingPolicyScroll))
		{
			std::optional<size_t> optRemove;
			for (size_t i = 0; i < l.vecPatterns.size(); ++i)
			{
				Shared::BOSS_PATTERN_LOOK& p = l.vecPatterns[i];
				if (!ImGui::BeginTabItem((p.strPatternId + "##Look" + std::to_string(i)).c_str()))
					continue;
				ImGui::PushID(static_cast<int32>(i));
				bChanged |= Combo_String("패턴", p.strPatternId, Get_PatternIds(b), false, fCombo);
				ImGui::SameLine();
				if (ImGui::SmallButton("이 보기 지우기"))
					optRemove = i;
				bChanged |= Edit_ClipList("시작", p.vecStart, vecClips, fFont);
				bChanged |= Edit_ClipList("맵 안 순간이동 뒤", p.vecTeleport, vecClips, fFont);
				bChanged |= Edit_ClipList("끝 (비면 대기)", p.vecEnd, vecClips, fFont);
				bChanged |= Combo_String("움직이는 동안", p.strMoveClip, vecClips, true, fCombo);
				ImGui::SameLine();
				bChanged |= ImGui::Checkbox("멈춰 있으면 맵 가운데를 봄", &p.isFaceCenter);
				bChanged |= Edit_ClipList("맞지 않는 클립", p.vecUntargetableClips, vecClips, fFont);
				ImGui::SeparatorText("장판에 맞춰 미리 틀기");
				bChanged |= Combo_String("이 장판이 터질 때", p.strSyncHazard, Get_HazardIds(b), true, fCombo);
				bChanged |= Edit_ClipList("틀 클립", p.vecSyncClips, vecClips, fFont);
				bChanged |= Combo_String("맞출 클립", p.strSyncClip, p.vecSyncClips, true, fCombo);
				ImGui::SameLine();
				int32 iFrame = static_cast<int32>(p.iSyncFrame);
				ImGui::SetNextItemWidth(fFont * 4.f);
				if (ImGui::InputInt("그림 프레임", &iFrame))
				{
					p.iSyncFrame = static_cast<uint32>((std::max)(iFrame, 0));
					bChanged = true;
				}
				ImGui::SetItemTooltip("맞출 클립의 이 그림이 보이는 순간 = 장판이 터지는 순간");
				ImGui::PopID();
				ImGui::EndTabItem();
			}
			if (optRemove)
			{
				l.vecPatterns.erase(l.vecPatterns.begin() + static_cast<ptrdiff_t>(*optRemove));
				bChanged = true;
			}
			ImGui::EndTabBar();
		}

		if (bChanged)
			rData.Mark_Dirty();
	}

	// ---- 줍기·기믹 ----

	void Draw_PickupTab(CBossDataState& rData)
	{
		Shared::BOSS_FILE& f = rData.Edit().tBossFile;
		const std::vector<std::string> vecEffects = rData.Get_EffectIds();
		const float fFont = ImGui::GetFontSize();
		bool bChanged = false;

		ImGui::SeparatorText("줍기 프리셋");
		std::optional<size_t> optRemove;
		for (size_t i = 0; i < f.vecPickups.size(); ++i)
		{
			Shared::PICKUP_PRESET& p = f.vecPickups[i];
			ImGui::PushID(static_cast<int32>(i));
			Edit_IdField("ID", p.strId, fFont * 7.f, [&](const std::string& strNew) { return rData.Rename_Pickup(p.strId, strNew); });
			ImGui::SameLine();
			bChanged |= Drag_Float("줍는 거리", p.fRadius, fFont * 3.f);
			ImGui::SameLine();
			bChanged |= Drag_Ms("수명ms", p.iLifeMs, fFont * 4.f);
			ImGui::SameLine();
			bChanged |= Combo_Enum("효과", p.eEffect, Shared::PICKUP_EFFECT_NAMES, fFont * 6.f);
			ImGui::SameLine();
			bChanged |= Drag_Float("값", p.fEffectValue, fFont * 3.f);
			bChanged |= Drag_Float("떠 있는 높이", p.fFloatHeight, fFont * 3.f);
			ImGui::SameLine();
			bChanged |= Combo_String("떠 있는 이펙트", p.strVisualId, vecEffects, true, fFont * 8.f);
			ImGui::SameLine();
			bChanged |= Combo_String("사라질 때 이펙트", p.strEndEffectId, vecEffects, true, fFont * 8.f);
			bChanged |= Drag_Ms("튀어나옴ms", p.iSpawnFlightMs, fFont * 4.f);
			ImGui::SetItemTooltip("플레이어 몸에서 떨어질 자리까지 포물선 (이 동안은 못 주움)");
			ImGui::SameLine();
			bChanged |= Drag_Float("출발 높이", p.fSpawnFromHeight, fFont * 3.f);
			ImGui::SameLine();
			bChanged |= Drag_Float("포물선", p.fSpawnArc, fFont * 3.f);
			ImGui::SameLine();
			bChanged |= Drag_Ms("흡수 비행ms", p.iAbsorbFlightMs, fFont * 4.f);
			ImGui::SetItemTooltip("아무도 못 주우면 보스에게 포물선으로 날아감. 0 = 그 자리에서 사라짐");
			ImGui::SameLine();
			bChanged |= Drag_Float("보스 몸 높이", p.fAbsorbToHeight, fFont * 3.f);
			ImGui::SameLine();
			bChanged |= Drag_Float("흡수 포물선", p.fAbsorbArc, fFont * 3.f);
			ImGui::SameLine();
			const bool bUsedByGimmick = (f.optPainGimmick && f.optPainGimmick->strOrbPresetId == p.strId)
				|| (f.optTetherTrial && (f.optTetherTrial->strPillarPickup == p.strId || f.optTetherTrial->strShieldPickup == p.strId));
			ImGui::BeginDisabled(bUsedByGimmick);
			if (ImGui::SmallButton("지우기"))
				optRemove = i;
			ImGui::EndDisabled();
			ImGui::PopID();
			ImGui::Separator();
		}
		if (optRemove)
		{
			f.vecPickups.erase(f.vecPickups.begin() + static_cast<ptrdiff_t>(*optRemove));
			bChanged = true;
		}
		if (ImGui::Button("줍기 추가"))
		{
			Shared::PICKUP_PRESET p;
			p.strId = "pickup_" + std::to_string(f.vecPickups.size());
			p.fRadius = 30.f;
			f.vecPickups.push_back(p);
			bChanged = true;
		}

		ImGui::SeparatorText("고통 기믹 (흡수 → 구슬)");
		bool bGimmick = f.optPainGimmick.has_value();
		if (ImGui::Checkbox("사용", &bGimmick))
		{
			if (bGimmick)
				f.optPainGimmick = Shared::PAIN_GIMMICK_DATA{ 1000, 6000, 0, 10.f, f.vecPickups.empty() ? std::string() : f.vecPickups.front().strId, 40.f, 90.f, 3, 0.5f, 5000, 20 };
			else
				f.optPainGimmick.reset();
			bChanged = true;
		}
		if (f.optPainGimmick)
		{
			Shared::PAIN_GIMMICK_DATA& g = *f.optPainGimmick;
			std::vector<std::string> vecPickupIds;
			for (const Shared::PICKUP_PRESET& p : f.vecPickups)
				vecPickupIds.push_back(p.strId);
			bChanged |= Drag_Ms("첫 흡수ms", g.iFirstDelayMs, fFont * 4.f);
			ImGui::SameLine();
			bChanged |= Drag_Ms("주기ms", g.iIntervalMs, fFont * 4.f);
			ImGui::SameLine();
			bChanged |= Drag_Ms("주기 최대ms", g.iIntervalMaxMs, fFont * 4.f);
			ImGui::SetItemTooltip("주기보다 크면 매번 [주기, 최대] 에서 무작위. 0 = 고정");
			ImGui::SameLine();
			bChanged |= Drag_Float("흡수 %", g.fDrainPercent, fFont * 3.f, 0.5f, "%.1f");
			bChanged |= Combo_String("구슬", g.strOrbPresetId, vecPickupIds, false, fFont * 8.f);
			ImGui::SameLine();
			bChanged |= Drag_Float("떨어질 거리 최소", g.fScatterMin, fFont * 3.f);
			ImGui::SameLine();
			bChanged |= Drag_Float("최대", g.fScatterMax, fFont * 3.f);
			bChanged |= Drag_Count("게이지 칸", g.iMaxGauge, fFont * 3.f);
			ImGui::SameLine();
			bChanged |= Drag_Float("느려짐 배율", g.fSlowRatio, fFont * 3.f, 0.01f, "%.2f");
			ImGui::SameLine();
			bChanged |= Drag_Ms("디버프ms", g.iDebuffMs, fFont * 4.f);
			ImGui::SameLine();
			bChanged |= Drag_Count("연타 횟수", g.iMashCount, fFont * 3.f);
		}

		// 패턴과 상관없이 주기적으로 생기는 장판 (마름모 등)
		ImGui::SeparatorText("주기 장판 (패턴과 상관없이)");
		std::optional<size_t> optRemoveAmbient;
		for (size_t i = 0; i < f.vecAmbientSpawns.size(); ++i)
		{
			Shared::AMBIENT_SPAWN_DATA& a = f.vecAmbientSpawns[i];
			ImGui::PushID(static_cast<int32>(1000 + i));
			bChanged |= Edit_SpawnHazardArgs(a.tSpawn, fFont, rData.Get().vecHazards);
			// 언제 나오나 : 분류를 하나라도 고르면 "그 분류 패턴이 시작될 때 확률로", 아니면 주기
			ImGui::TextUnformatted("패턴 연동");
			for (const Shared::ENUM_NAME<Shared::PATTERN_CATEGORY>& tCat : Shared::PATTERN_CATEGORY_NAMES)
			{
				ImGui::SameLine();
				auto iter = std::find(a.vecOnPatternCategories.begin(), a.vecOnPatternCategories.end(), tCat.eValue);
				bool bOn = iter != a.vecOnPatternCategories.end();
				if (ImGui::Checkbox(tCat.pName, &bOn))
				{
					if (bOn)	a.vecOnPatternCategories.push_back(tCat.eValue);
					else		a.vecOnPatternCategories.erase(iter);
					bChanged = true;
				}
			}
			ImGui::SetItemTooltip("고르면 그 분류의 패턴이 시작될 때 확률로 한 무더기 (첫 지연 뒤). 하나도 안 고르면 주기로");
			const bool bOnPattern = !a.vecOnPatternCategories.empty();
			if (bOnPattern)
			{
				ImGui::SameLine();
				ImGui::SetNextItemWidth(fFont * 4.f);
				bChanged |= ImGui::SliderFloat("확률", &a.fChance, 0.f, 1.f, "%.2f");
				ImGui::SameLine();
				bChanged |= Drag_Ms("다시 굴림ms", a.iRerollMs, fFont * 4.f);
				ImGui::SetItemTooltip("같은 패턴이 이만큼 더 이어질 때마다 확률을 다시 굴림 (긴 패턴). 0 = 시작할 때 한 번만");
			}
			bChanged |= Drag_Ms(bOnPattern ? "패턴 시작 뒤ms" : "첫 지연ms", a.iFirstDelayMs, fFont * 4.f);
			if (!bOnPattern)
			{
				ImGui::SameLine();
				bChanged |= Drag_Ms("주기 최소ms", a.iIntervalMinMs, fFont * 4.f);
				ImGui::SameLine();
				bChanged |= Drag_Ms("주기 최대ms", a.iIntervalMaxMs, fFont * 4.f);
			}
			ImGui::SameLine();
			bChanged |= Drag_Count("한 번에", a.iCount, fFont * 3.f);
			ImGui::SameLine();
			bChanged |= Drag_Ms("간격ms", a.iStepMs, fFont * 4.f);
			ImGui::SameLine();
			bChanged |= Drag_Ms("간격 최대ms", a.iStepMaxMs, fFont * 4.f);
			ImGui::SetItemTooltip("간격보다 크면 하나씩 [간격, 최대] 에서 무작위. 0 = 고정");
			ImGui::SetNextItemWidth(fFont * 7.f);
			bChanged |= ImGui::DragFloat2("출발 한 칸", &a.vSourceStep.fX, 1.f, 0.f, 0.f, "%.0f");
			ImGui::SameLine();
			bChanged |= Edit_NumberList("출발 높이 목록 (쉼표)", a.vecSourceHeights, fFont * 12.f);
			ImGui::SameLine();
			if (ImGui::SmallButton("지우기"))
				optRemoveAmbient = i;
			a.iIntervalMaxMs = (std::max)(a.iIntervalMaxMs, a.iIntervalMinMs);
			a.iCount = (std::max)(a.iCount, 1u);
			ImGui::PopID();
			ImGui::Separator();
		}
		if (optRemoveAmbient)
		{
			f.vecAmbientSpawns.erase(f.vecAmbientSpawns.begin() + static_cast<ptrdiff_t>(*optRemoveAmbient));
			bChanged = true;
		}
		if (ImGui::Button("주기 장판 추가") && !rData.Get().vecHazards.empty())
		{
			Shared::AMBIENT_SPAWN_DATA a;
			a.tSpawn.strPresetId = rData.Get().vecHazards.front().strId;
			a.tSpawn.tPos = Shared::MOVE_TARGET{ Shared::MOVE_ANCHOR::NearestPlayer, {} };
			a.tSpawn.tSource = Shared::MOVE_TARGET{ Shared::MOVE_ANCHOR::Self, {} };
			a.iFirstDelayMs = 3000;
			a.iIntervalMinMs = 4000;
			a.iIntervalMaxMs = 7000;
			f.vecAmbientSpawns.push_back(a);
			bChanged = true;
		}

		// 줄기 끊기 (피우 가혹한 고통). 규칙은 SharedLib TETHER_TRIAL_DATA 주석
		ImGui::SeparatorText("줄기 끊기 (패턴 신호로 시작)");
		bool bTether = f.optTetherTrial.has_value();
		if (ImGui::Checkbox("사용##Tether", &bTether))
		{
			if (bTether)
			{
				Shared::TETHER_TRIAL_DATA d{};
				d.strSignal = "tether";
				d.iCycles = 3; d.iCycleMs = 14500; d.iJudgeMs = 13000; d.iGroggyMs = 15000;
				d.strPillarPickup = d.strShieldPickup = f.vecPickups.empty() ? std::string() : f.vecPickups.front().strId;
				d.vecPillars = { Shared::VEC2{ 300.f, 550.f } };
				d.vOrigin = Shared::VEC2{ 0.f, 60.f };
				d.vecLines = { { 150.f, 260.f, 0.f }, { 30.f, 260.f, 0.f }, { 210.f, 260.f, 0.f }, { 330.f, 260.f, 0.f } };
				d.fMarkRadius = 40.f;
				d.vecAnchors = { Shared::VEC2{ -150.f, -50.f }, Shared::VEC2{ 1494.f, -50.f } };
				f.optTetherTrial = d;
			}
			else
				f.optTetherTrial.reset();
			bChanged = true;
		}
		if (f.optTetherTrial)
		{
			Shared::TETHER_TRIAL_DATA& d = *f.optTetherTrial;
			std::vector<std::string> vecPickupIds;
			for (const Shared::PICKUP_PRESET& p : f.vecPickups)
				vecPickupIds.push_back(p.strId);
			const std::vector<std::string> vecTetherEffects = rData.Get_EffectIds();

			bChanged |= Input_String("시작 신호", d.strSignal, fFont * 6.f);
			ImGui::SetItemTooltip("패턴 시간표의 '기믹 신호' 액션과 같은 이름");
			ImGui::SameLine();
			bChanged |= Drag_Count("회차", d.iCycles, fFont * 3.f);
			ImGui::SameLine();
			bChanged |= Drag_Ms("회차 간격ms", d.iCycleMs, fFont * 4.f);
			ImGui::SameLine();
			bChanged |= Drag_Ms("판정ms", d.iJudgeMs, fFont * 4.f);
			ImGui::SetItemTooltip("회차 시작(기둥 생성)에서 전멸기·끊기 판정까지. 회차 간격보다 작아야 함");
			ImGui::SameLine();
			bChanged |= Drag_Ms("그로기ms", d.iGroggyMs, fFont * 4.f);

			bChanged |= Combo_String("기둥", d.strPillarPickup, vecPickupIds, false, fFont * 8.f);
			ImGui::SetItemTooltip("닿으면 깨지는 줍기 물체 (줍기 판정 = 깨짐). 모두 공유");
			ImGui::SameLine();
			bChanged |= Combo_String("쉴드 구슬", d.strShieldPickup, vecPickupIds, false, fFont * 8.f);
			ImGui::SetItemTooltip("기둥을 다 깨면 마지막 기둥 자리에 생김. 누가 주워도 모두 쉴드");
			{
				std::vector<float> vecFlat;
				for (const Shared::VEC2& v : d.vecPillars) { vecFlat.push_back(v.fX); vecFlat.push_back(v.fY); }
				if (Edit_NumberList("기둥 자리 x,y,x,y… (방 좌표)", vecFlat, fFont * 24.f))
				{
					d.vecPillars.clear();
					for (size_t k = 0; k + 1 < vecFlat.size(); k += 2)
						d.vecPillars.push_back(Shared::VEC2{ vecFlat[k], vecFlat[k + 1] });
					bChanged = true;
				}
			}
			{
				std::vector<float> vecFlat;
				for (const Shared::VEC2& v : d.vecAnchors) { vecFlat.push_back(v.fX); vecFlat.push_back(v.fY); }
				if (Edit_NumberList("고정점 x,y,x,y… (화면 평면)", vecFlat, fFont * 16.f))
				{
					d.vecAnchors.clear();
					for (size_t k = 0; k + 1 < vecFlat.size(); k += 2)
						d.vecAnchors.push_back(Shared::VEC2{ vecFlat[k], vecFlat[k + 1] });
					bChanged = true;
				}
				ImGui::SetItemTooltip("플레이어 줄기가 이어지는 점 (방 x, 방 y − 높이). 첫 회차는 무작위, 그다음은 차례로");
			}
			ImGui::SetNextItemWidth(fFont * 7.f);
			bChanged |= ImGui::DragFloat2("줄기 원점 (보스 발밑에서 x, 위)", &d.vOrigin.fX, 1.f, 0.f, 0.f, "%.0f");
			ImGui::SameLine();
			bChanged |= Drag_Float("X 반지름", d.fMarkRadius, fFont * 3.f);
			std::optional<size_t> optRemoveLine;
			for (size_t i = 0; i < d.vecLines.size(); ++i)
			{
				Shared::TETHER_LINE& tLine = d.vecLines[i];
				ImGui::PushID(static_cast<int32>(2000 + i));
				ImGui::Text("줄기 %u", static_cast<uint32>(i));
				ImGui::SameLine();
				bChanged |= Drag_Float("각도", tLine.fAngleDeg, fFont * 3.f);
				ImGui::SetItemTooltip("0 = 오른쪽, 90 = 위 (화면)");
				ImGui::SameLine();
				bChanged |= Drag_Float("X 거리", tLine.fMarkDist, fFont * 3.f);
				ImGui::SameLine();
				bChanged |= Drag_Float("그릴 길이", tLine.fLength, fFont * 3.f);
				ImGui::SetItemTooltip("0 = 그림 길이 그대로");
				ImGui::SameLine();
				ImGui::BeginDisabled(d.vecLines.size() <= 1);
				if (ImGui::SmallButton("지우기"))
					optRemoveLine = i;
				ImGui::EndDisabled();
				ImGui::PopID();
			}
			if (optRemoveLine)
			{
				d.vecLines.erase(d.vecLines.begin() + static_cast<ptrdiff_t>(*optRemoveLine));
				bChanged = true;
			}
			ImGui::BeginDisabled(d.vecLines.size() >= Shared::TETHER_MAX_LINES);
			if (ImGui::Button("줄기 추가"))
			{
				d.vecLines.push_back(Shared::TETHER_LINE{ 90.f, 200.f, 0.f });
				bChanged = true;
			}
			ImGui::EndDisabled();

			bChanged |= Combo_String("보스 줄기 이펙트", d.strLineEffect, vecTetherEffects, true, fFont * 8.f);
			ImGui::SetItemTooltip("뻗기 → 반복(next), 끊기면 stopEffect. 피벗 Left 로 각도대로 돌림. 비우면 색 선");
			ImGui::SameLine();
			bChanged |= Combo_String("플레이어 줄기", d.strTetherEffect, vecTetherEffects, true, fFont * 8.f);
			ImGui::SetItemTooltip("고정점에서 플레이어까지 늘림 (피벗 Left). 비우면 색 선");
			ImGui::SameLine();
			bChanged |= Combo_String("쉴드", d.strShieldEffect, vecTetherEffects, true, fFont * 8.f);

			d.iCycles	= (std::max)(d.iCycles, 1u);
			d.iCycleMs	= (std::max)(d.iCycleMs, 1u);
			if (d.iJudgeMs >= d.iCycleMs)
				d.iJudgeMs = d.iCycleMs - 1;
		}

		if (bChanged)
			rData.Mark_Dirty();
	}

	void Draw_FileSection(CBossDataState& rData, CBossSimState& rSim)
	{
		const float fFont = ImGui::GetFontSize();
		if (!g_tUI.bTriedDefault)
		{
			g_tUI.bTriedDefault = true;
			rData.Load(path(g_tUI.strRoomPath));
		}

		Input_String("방 파일", g_tUI.strRoomPath, fFont * 18.f);
		ImGui::SetItemTooltip("툴 실행 위치(DNF_Tool/Default) 기준. 방 파일 → 보스 파일 → 장판·패턴·이펙트·클립 순서로 읽는다");
		ImGui::SameLine();
		if (ImGui::Button("읽기"))
			rData.Load(path(g_tUI.strRoomPath));
		if (!rData.Is_Loaded())
		{
			ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "%s", rData.Get_Message().c_str());
			return;
		}

		if (ImGui::Button("저장"))
			rData.Save();
		ImGui::SetItemTooltip("검사(서버·클라가 읽을 때와 같은 함수)를 통과하면 장판·패턴·보스 파일을 쓴다");
		ImGui::SameLine();
		if (ImGui::Button("검사"))
			rData.Validate();
		ImGui::SameLine();
		if (ImGui::Button("버리고 다시 읽기"))
			rData.Reload();
		ImGui::SameLine();
		if (ImGui::Button("이펙트 표 다시 읽기"))
			rData.Reload_Effects();
		ImGui::SameLine();
		if (ImGui::Button("클립 다시 읽기"))
			rData.Reload_Clips();
		ImGui::SameLine();
		if (ImGui::Button("시뮬레이션에 적용"))
		{
			if (rData.Validate())
			{
				rSim.Apply_BossData(rData.Get().vecHazards, rData.Get().tBossFile.vecPickups, *rData.Get_Built());
				rSim.Set_SinglePatternMode(false);
				g_tUI.strSimMessage = "적용했습니다: 장판·줍기 표, 선택 항목, 패턴 " + std::to_string(rSim.Get_DataPatternCount()) + " 개, 수치 (방 이벤트 창에서 소환)";
			}
			else
				g_tUI.strSimMessage = "검사 실패라 적용하지 않았습니다: " + rData.Get_ValidateError();
		}
		ImGui::SetItemTooltip("보스 검사·타임라인·방 이벤트·장판 창이 이 데이터로 돈다 (그 창들의 편집본을 덮어씀)");

		ImGui::Text("%s%s", To_Utf8(rData.Get_RoomPath().filename()).c_str(), rData.Is_Dirty() ? "  * 저장하지 않음" : "");
		ImGui::SameLine();
		ImGui::TextDisabled("%s", rData.Get_Message().c_str());
		if (rData.Is_Validated())
			ImGui::TextColored(ImColor(COLOR_OK_TEXT), "검사 통과 (패턴 %zu 개)", rData.Get_Built() ? rData.Get_Built()->vecPatterns.size() : 0);
		else if (!rData.Get_ValidateError().empty())
			ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "검사 실패: %s", rData.Get_ValidateError().c_str());
		else
			ImGui::TextColored(ImColor(COLOR_WARN_TEXT), "고친 뒤 검사하지 않음");
		if (!g_tUI.strSimMessage.empty())
			ImGui::TextDisabled("%s", g_tUI.strSimMessage.c_str());
	}
}

void Tool::Draw_BossDataWindow(const char* pWindowName, CBossDataState& rData, CBossSimState& rSim)
{
	if (ImGui::Begin(pWindowName))
	{
		Draw_FileSection(rData, rSim);
		if (rData.Is_Loaded() && ImGui::BeginTabBar("##BossDataTabs"))
		{
			if (ImGui::BeginTabItem("보스"))			{ Draw_BossTab(rData);			ImGui::EndTabItem(); }
			if (ImGui::BeginTabItem("장판 프리셋"))		{ Draw_HazardTab(rData);		ImGui::EndTabItem(); }
			if (ImGui::BeginTabItem("패턴"))			{ Draw_PatternTab(rData, rSim);	ImGui::EndTabItem(); }
			if (ImGui::BeginTabItem("보기 (클라 동작)")) { Draw_LookTab(rData);			ImGui::EndTabItem(); }
			if (ImGui::BeginTabItem("줍기·기믹"))		{ Draw_PickupTab(rData);		ImGui::EndTabItem(); }
			ImGui::EndTabBar();
		}
	}
	ImGui::End();
}
