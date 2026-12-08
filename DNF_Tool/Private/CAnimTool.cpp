#include "pch.h"
#include "CAnimTool.h"

#include "CToolViewport.h"

USING(Tool)

namespace
{
	// 창 이름: 화면 이름 + "##Animation" (다른 툴의 같은 이름 창과 섞이지 않게)
	constexpr const char*	WINDOW_SCENE	= "Scene##Animation";
	constexpr const char*	WINDOW_CLIPS	= "클립 목록##Animation";
	constexpr const char*	WINDOW_PROPERTY	= "클립 속성##Animation";
	constexpr const char*	WINDOW_PLAYBACK	= "재생##Animation";

	constexpr ImU32			COLOR_ERROR_TEXT	= IM_COL32(255, 110, 110, 255);
	constexpr ImU32			COLOR_CURRENT_ROW	= IM_COL32(70, 110, 170, 140);

	void Copy_ToBuffer(char* pBuffer, size_t iBufferSize, const std::string& strText)
	{
		const size_t iLength = (std::min)(strText.size(), iBufferSize - 1);
		memcpy(pBuffer, strText.data(), iLength);
		pBuffer[iLength] = '\0';
	}

	// ===== 패널 (TOOL.md 3절: 패널은 함수, 필요한 상태만 인자로) =====

	// 클립 목록. 선택이 바뀌면 true
	bool Draw_ClipListPanel(CAnimDocument& tDocument, int32_t& iSelected)
	{
		bool bChanged = false;

		if (ImGui::Button("추가"))
		{
			iSelected = tDocument.Add_Clip("clip");
			bChanged = true;
		}
		ImGui::SameLine();
		ImGui::BeginDisabled(!tDocument.Is_ValidIndex(iSelected));
		if (ImGui::Button("복제"))
		{
			iSelected = tDocument.Duplicate_Clip(iSelected);
			bChanged = true;
		}
		ImGui::SameLine();
		if (ImGui::Button("삭제"))
		{
			tDocument.Remove_Clip(iSelected);
			iSelected = (std::min)(iSelected, tDocument.Get_ClipCount() - 1);
			bChanged = true;
		}
		ImGui::EndDisabled();

		ImGui::Separator();

		if (ImGui::BeginChild("##ClipList"))
		{
			for (int32_t i = 0; i < tDocument.Get_ClipCount(); ++i)
			{
				const ANIM_CLIP_SOURCE& tSource = tDocument.Get_Source(i);
				const bool bError = nullptr == tDocument.Get_Clip(i);

				ImGui::PushID(i);
				if (bError)
					ImGui::PushStyleColor(ImGuiCol_Text, COLOR_ERROR_TEXT);
				// 오류가 있는 클립은 빨간 글씨 + 느낌표로 목록에서 바로 보이게
				const std::string strLabel = bError ? tSource.strName + " (!)" : tSource.strName;
				if (ImGui::Selectable(strLabel.c_str(), i == iSelected) && i != iSelected)
				{
					iSelected = i;
					bChanged = true;
				}
				if (bError)
				{
					ImGui::PopStyleColor();
					ImGui::SetItemTooltip("%s", tDocument.Get_BuildError(i).c_str());
				}
				ImGui::PopID();
			}
		}
		ImGui::EndChild();

		return bChanged;
	}

	// 클립 속성: 이름, 프레임 나열, 반복, 배속, 프레임별 ms
	void Draw_ClipPropertyPanel(CAnimDocument& tDocument, int32_t iClip, ANIM_CLIP_EDIT_UI& tEditUI, int32_t iPlayingFrame)
	{
		if (!tDocument.Is_ValidIndex(iClip))
		{
			ImGui::TextDisabled("클립을 선택하거나 추가하세요.");
			return;
		}

		const ANIM_CLIP_SOURCE& tSource = tDocument.Get_Source(iClip);
		const CAnimClip* pClip = tDocument.Get_Clip(iClip);

		// 이름: 입력이 끝났을 때 한 번 반영 (입력 중 글자마다 이름 중복 검사를 하지 않게)
		ImGui::InputText("이름", tEditUI.szName, sizeof(tEditUI.szName));
		if (ImGui::IsItemDeactivatedAfterEdit())
		{
			tEditUI.strNameError.clear();
			if (!tDocument.Rename_Clip(iClip, tEditUI.szName, &tEditUI.strNameError))
				Copy_ToBuffer(tEditUI.szName, sizeof(tEditUI.szName), tSource.strName);	// 실패하면 원래 이름으로
		}
		if (!tEditUI.strNameError.empty())
			ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "%s", tEditUI.strNameError.c_str());

		// 프레임 나열: 글자마다 반영해 결과를 바로 보여 준다. 입력 한 번(포커스~해제)이 Undo 한 단계
		if (ImGui::InputText("프레임 나열", tEditUI.szFrameText, sizeof(tEditUI.szFrameText)))
			tDocument.Set_FrameText(iClip, tEditUI.szFrameText, "frame_text");
		if (ImGui::IsItemDeactivated())
			tDocument.End_Merge();
		ImGui::SetItemTooltip("예: 0,1,2,7,12,210~216  (쉼표/공백 구분, 범위는 ~ 또는 -, 역순 가능)");

		if (!tDocument.Get_BuildError(iClip).empty())
			ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "%s", tDocument.Get_BuildError(iClip).c_str());
		else
			ImGui::TextDisabled("%d프레임, %dms (재생 %.3f초)", pClip->Get_FrameCount(), pClip->Get_TotalMs(), pClip->Get_PlaySeconds());

		ImGui::Separator();

		// 반복
		bool bLoop = tSource.bLoop;
		if (ImGui::Checkbox("반복", &bLoop))
			tDocument.Set_Loop(iClip, bLoop);

		const int32_t iFrameCount = static_cast<int32_t>(tSource.vecFrameMs.size());
		ImGui::BeginDisabled(!tSource.bLoop || iFrameCount <= 1);
		int32_t iLoopFrom = tSource.iLoopFrom;
		if (ImGui::SliderInt("반복 시작 프레임", &iLoopFrom, 0, (std::max)(iFrameCount - 1, 0)))
			tDocument.Set_LoopFrom(iClip, iLoopFrom, "loop_from");
		if (ImGui::IsItemDeactivated())
			tDocument.End_Merge();
		ImGui::SetItemTooltip("반복할 때 돌아갈 프레임. 앞쪽은 처음 한 번만 재생되는 도입부");
		ImGui::EndDisabled();

		// 배속
		float fSpeed = tSource.fSpeed;
		if (ImGui::DragFloat("배속", &fSpeed, 0.01f, CAnimClip::MIN_SPEED, CAnimClip::MAX_SPEED, "%.2fx", ImGuiSliderFlags_AlwaysClamp))
			tDocument.Set_Speed(iClip, fSpeed, "speed");
		if (ImGui::IsItemDeactivated())
			tDocument.End_Merge();
		ImGui::SetItemTooltip("클립 전체 재생 배율. 프레임 ms는 그대로 두고 재생만 빨라진다");

		ImGui::Separator();

		// 전체 ms 맞추기
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.f);
		ImGui::InputInt("##AllMs", &tEditUI.iAllMs, 0, 0);
		tEditUI.iAllMs = std::clamp(tEditUI.iAllMs, CAnimClip::MIN_FRAME_MS, CAnimClip::MAX_FRAME_MS);
		ImGui::SameLine();
		if (ImGui::Button("ms 전체 적용"))
			tDocument.Set_AllFrameMs(iClip, tEditUI.iAllMs);

		// 프레임별 ms 표. 프레임이 많을 수 있어(최대 4096) 보이는 줄만 그린다
		constexpr ImGuiTableFlags eTableFlags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY;
		if (ImGui::BeginTable("##FrameMs", 3, eTableFlags, ImVec2(0.f, ImGui::GetContentRegionAvail().y)))
		{
			ImGui::TableSetupScrollFreeze(0, 1);
			ImGui::TableSetupColumn("순서", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 3.f);
			ImGui::TableSetupColumn("스프라이트", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 5.f);
			ImGui::TableSetupColumn("ms", ImGuiTableColumnFlags_WidthStretch);
			ImGui::TableHeadersRow();

			ImGuiListClipper tClipper;
			tClipper.Begin(iFrameCount);
			while (tClipper.Step())
			{
				for (int32_t i = tClipper.DisplayStart; i < tClipper.DisplayEnd; ++i)
				{
					ImGui::TableNextRow();
					if (i == iPlayingFrame)
						ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg1, COLOR_CURRENT_ROW);

					ImGui::TableNextColumn();
					ImGui::Text("%d", i);
					if (tSource.bLoop && i == tSource.iLoopFrom && i > 0)
						ImGui::SetItemTooltip("반복 시작");

					ImGui::TableNextColumn();
					// 나열 입력 중 오류면 클립이 없어 번호를 알 수 없다
					if (nullptr != pClip && i < pClip->Get_FrameCount())
						ImGui::Text("%d", pClip->Get_SpriteIndex(i));
					else
						ImGui::TextDisabled("?");

					ImGui::TableNextColumn();
					ImGui::PushID(i);
					int32_t iMs = tSource.vecFrameMs[static_cast<size_t>(i)];
					ImGui::SetNextItemWidth(-FLT_MIN);
					if (ImGui::DragInt("##Ms", &iMs, 1.f, CAnimClip::MIN_FRAME_MS, CAnimClip::MAX_FRAME_MS, "%dms", ImGuiSliderFlags_AlwaysClamp))
						tDocument.Set_FrameMs(iClip, i, iMs, "frame_ms:" + std::to_string(i));
					if (ImGui::IsItemDeactivated())
						tDocument.End_Merge();
					ImGui::PopID();
				}
			}
			ImGui::EndTable();
		}
	}

	// 재생 컨트롤과 현재 위치
	void Draw_PlaybackPanel(CAnimPlayer& tPlayer, const CAnimClip* pClip, int32_t iLoopCount)
	{
		if (nullptr == pClip)
		{
			ImGui::TextDisabled("재생할 클립이 없습니다 (선택 안 됨 또는 클립 오류).");
			return;
		}

		const bool bPlaying = tPlayer.Is_Playing();
		if (ImGui::Button(bPlaying ? "일시정지" : "재생", ImVec2(ImGui::GetFontSize() * 5.f, 0.f)))
		{
			if (tPlayer.Is_Finished())
				tPlayer.Play(pClip, true);		// 끝난 클립은 처음부터
			else
				tPlayer.Set_Paused(bPlaying);
		}
		ImGui::SameLine();
		if (ImGui::Button("처음부터"))
			tPlayer.Play(pClip, true);
		ImGui::SameLine();
		if (ImGui::Button("< 한 칸"))
		{
			tPlayer.Set_Paused(true);
			tPlayer.Step(-1);
		}
		ImGui::SameLine();
		if (ImGui::Button("한 칸 >"))
		{
			tPlayer.Set_Paused(true);
			tPlayer.Step(1);
		}
		ImGui::SameLine();
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8.f);
		float fRate = tPlayer.Get_PlayRate();
		if (ImGui::SliderFloat("재생 속도", &fRate, 0.1f, 4.f, "%.2fx"))
			tPlayer.Set_PlayRate(fRate);
		ImGui::SetItemTooltip("툴 미리보기 전용 배율 (클립 배속과 곱해진다, 저장 안 됨). Ctrl+클릭으로 직접 입력");

		// 스크럽: 데이터 시간 기준. 끄는 동안은 멈춘다
		float fMs = tPlayer.Get_ClipMs();
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::SliderFloat("##Scrub", &fMs, 0.f, static_cast<float>(pClip->Get_TotalMs()), "%.0fms"))
		{
			tPlayer.Set_Paused(true);
			tPlayer.Seek_Ms(fMs);
		}

		ImGui::Text("프레임 %d / %d   스프라이트 %d   반복 %d회%s",
			tPlayer.Get_Frame(), pClip->Get_FrameCount() - 1, tPlayer.Get_SpriteIndex(), iLoopCount,
			tPlayer.Is_Finished() ? "   (끝)" : "");
	}
}

HRESULT CAnimTool::Initialize(const CToolContext& tContext)
{
	m_pViewport = tContext.pViewport;
	NULLPTR_RETURN_EFAIL(m_pViewport);

	return S_OK;
}

void CAnimTool::Update_World(float fTimeDelta)
{
	Sync_FromDocument();

	m_vecTickKeys.clear();
	const ANIM_TICK_REPORT tReport = m_tPlayer.Tick(fTimeDelta, m_vecTickKeys);
	m_iLoopCount += tReport.iLoopCount;
}

void CAnimTool::Draw_Windows()
{
	Handle_Shortcuts();
	Sync_FromDocument();

	m_pViewport->Draw_Window(WINDOW_SCENE);

	if (ImGui::Begin(WINDOW_CLIPS))
	{
		int32_t iSelected = m_iSelectedClip;
		if (Draw_ClipListPanel(m_tDocument, iSelected))
			Select_Clip(iSelected);
	}
	ImGui::End();

	// 목록에서 추가·삭제했으면 같은 프레임 안에서 바로 맞춘다 (속성 패널이 지운 클립을 읽지 않게)
	Sync_FromDocument();

	if (ImGui::Begin(WINDOW_PROPERTY))
		Draw_ClipPropertyPanel(m_tDocument, m_iSelectedClip, m_tEditUI, m_tPlayer.Get_Frame());
	ImGui::End();

	Sync_FromDocument();

	if (ImGui::Begin(WINDOW_PLAYBACK))
		Draw_PlaybackPanel(m_tPlayer, m_tDocument.Get_Clip(m_iSelectedClip), m_iLoopCount);
	ImGui::End();
}

void CAnimTool::Draw_Menu()
{
	if (ImGui::BeginMenu("편집"))
	{
		const std::string strUndo = m_tDocument.Can_Undo() ? "실행 취소: " + m_tDocument.Get_UndoLabel() : std::string("실행 취소");
		const std::string strRedo = m_tDocument.Can_Redo() ? "다시 실행: " + m_tDocument.Get_RedoLabel() : std::string("다시 실행");

		if (ImGui::MenuItem(strUndo.c_str(), "Ctrl+Z", false, m_tDocument.Can_Undo()))
			m_tDocument.Undo();
		if (ImGui::MenuItem(strRedo.c_str(), "Ctrl+Y", false, m_tDocument.Can_Redo()))
			m_tDocument.Redo();

		ImGui::EndMenu();
	}
}

void CAnimTool::Build_DefaultLayout(ImGuiID iDockspaceID)
{
	// 왼쪽 18% 클립 목록 | 가운데 Scene + 아래 재생 | 오른쪽 28% 클립 속성
	ImGuiID iLeftID = 0, iRestID = 0, iRightID = 0, iCenterID = 0, iBottomID = 0;
	ImGui::DockBuilderSplitNode(iDockspaceID, ImGuiDir_Left, 0.18f, &iLeftID, &iRestID);
	ImGui::DockBuilderSplitNode(iRestID, ImGuiDir_Right, 0.34f, &iRightID, &iCenterID);
	ImGui::DockBuilderSplitNode(iCenterID, ImGuiDir_Down, 0.22f, &iBottomID, &iCenterID);

	ImGui::DockBuilderDockWindow(WINDOW_CLIPS, iLeftID);
	ImGui::DockBuilderDockWindow(WINDOW_PROPERTY, iRightID);
	ImGui::DockBuilderDockWindow(WINDOW_SCENE, iCenterID);
	ImGui::DockBuilderDockWindow(WINDOW_PLAYBACK, iBottomID);
}

void CAnimTool::Sync_FromDocument()
{
	// 지우기·Undo로 선택 번호가 범위를 벗어났으면 붙인다
	if (m_iSelectedClip >= m_tDocument.Get_ClipCount())
		m_iSelectedClip = m_tDocument.Get_ClipCount() - 1;

	const bool bClipChanged = m_iSyncedClip != m_iSelectedClip;
	const bool bDocumentChanged = m_iSyncedRevision != m_tDocument.Get_Revision();
	if (!bClipChanged && !bDocumentChanged)
		return;

	const CAnimClip* pClip = m_tDocument.Get_Clip(m_iSelectedClip);
	if (bClipChanged)
	{
		// 다른 클립: 처음부터 재생
		m_tPlayer.Play(pClip, true);
		m_iLoopCount = 0;
		m_tEditUI.strNameError.clear();
	}
	else
	{
		// 같은 클립 편집: 재생 위치 유지 (클립 주소는 다시 만들어졌을 수 있다)
		m_tPlayer.Refresh_Clip(pClip);
	}

	// 입력칸을 문서 값으로. 입력 중인 칸은 ImGui가 자체 버퍼를 쓰므로 덮어써도 타이핑이 끊기지 않는다
	if (m_tDocument.Is_ValidIndex(m_iSelectedClip))
	{
		const ANIM_CLIP_SOURCE& tSource = m_tDocument.Get_Source(m_iSelectedClip);
		Copy_ToBuffer(m_tEditUI.szName, sizeof(m_tEditUI.szName), tSource.strName);
		Copy_ToBuffer(m_tEditUI.szFrameText, sizeof(m_tEditUI.szFrameText), tSource.strFrameText);
	}

	m_iSyncedClip = m_iSelectedClip;
	m_iSyncedRevision = m_tDocument.Get_Revision();
}

void CAnimTool::Select_Clip(int32_t iClip)
{
	m_iSelectedClip = m_tDocument.Is_ValidIndex(iClip) ? iClip : -1;
}

void CAnimTool::Handle_Shortcuts()
{
	// 글자 입력 중이면 입력칸 자체의 Ctrl+Z(글자 되돌리기)를 쓰게 둔다
	const ImGuiIO& tIO = ImGui::GetIO();
	if (tIO.WantTextInput)
		return;

	if (tIO.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z, false))
	{
		if (tIO.KeyShift)
			m_tDocument.Redo();
		else
			m_tDocument.Undo();
	}
	else if (tIO.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y, false))
		m_tDocument.Redo();
	// Space 재생 토글은 넣지 않는다: 키보드 내비가 켜져 있어 Space가 마지막으로 누른 버튼도 함께 누른다
}
