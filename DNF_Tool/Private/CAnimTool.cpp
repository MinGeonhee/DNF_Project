#include "pch.h"
#include "CAnimTool.h"

#include "CToolViewport.h"
#include "CAnimSpriteSet.h"

#include <commdlg.h>	// GetOpenFileNameW (comdlg32.lib는 기본 라이브러리로 링크된다)

USING(Tool)

namespace
{
	// 창 이름: 화면 이름 + "##Animation" (다른 툴의 같은 이름 창과 섞이지 않게)
	constexpr const char*	WINDOW_SCENE	= "Scene##Animation";
	constexpr const char*	WINDOW_CLIPS	= "클립 목록##Animation";
	constexpr const char*	WINDOW_PROPERTY	= "클립 속성##Animation";
	constexpr const char*	WINDOW_PLAYBACK	= "재생##Animation";
	constexpr const char*	WINDOW_SPRITE	= "스프라이트##Animation";
	constexpr const char*	WINDOW_TRACK	= "트랙##Animation";

	constexpr ImU32			COLOR_ERROR_TEXT	= IM_COL32(255, 110, 110, 255);
	constexpr ImU32			COLOR_CURRENT_ROW	= IM_COL32(70, 110, 170, 140);
	constexpr ImU32			COLOR_PREVIEW_BG	= IM_COL32(40, 42, 48, 255);
	constexpr ImU32			COLOR_CANVAS_LINE	= IM_COL32(110, 110, 120, 255);
	constexpr ImU32			COLOR_PIVOT			= IM_COL32(255, 80, 80, 255);

	constexpr float			MIN_PREVIEW_ZOOM	= 0.25f;
	constexpr float			MAX_PREVIEW_ZOOM	= 8.f;

	void Copy_ToBuffer(char* pBuffer, size_t iBufferSize, const std::string& strText)
	{
		const size_t iLength = (std::min)(strText.size(), iBufferSize - 1);
		memcpy(pBuffer, strText.data(), iLength);
		pBuffer[iLength] = '\0';
	}

	// 화면 표시용 (ImGui는 UTF-8)
	std::string Wide_To_Utf8(const wstring& wstrText)
	{
		if (wstrText.empty())
			return std::string();
		const int32_t iLength = WideCharToMultiByte(CP_UTF8, 0, wstrText.data(), static_cast<int32_t>(wstrText.size()), nullptr, 0, nullptr, nullptr);
		std::string strResult(static_cast<size_t>(iLength), '\0');
		WideCharToMultiByte(CP_UTF8, 0, wstrText.data(), static_cast<int32_t>(wstrText.size()), strResult.data(), iLength, nullptr, nullptr);
		return strResult;
	}

	// 파일 찾아보기 창으로 sprite.json을 고른다. 취소하면 false.
	// OFN_NOCHANGEDIR: 이 플래그가 없으면 작업 폴더가 바뀌어 상대 경로(ImGui ini "../Bin/..." 등)가 깨진다
	bool Open_SpriteJsonDialog(const wstring& wstrStartPath, wstring& wstrOutPath)
	{
		wchar_t szFile[MAX_PATH]{};
		const wstring wstrStartFolder = wstrStartPath.empty() ? wstring() : path(wstrStartPath).parent_path().wstring();

		OPENFILENAMEW tOpen{};
		tOpen.lStructSize = sizeof(tOpen);
		tOpen.hwndOwner = g_hWnd;
		tOpen.lpstrFilter = L"Sprite (*.sprite.json)\0*.sprite.json\0JSON (*.json)\0*.json\0";
		tOpen.lpstrFile = szFile;
		tOpen.nMaxFile = MAX_PATH;
		tOpen.lpstrInitialDir = wstrStartFolder.empty() ? nullptr : wstrStartFolder.c_str();
		tOpen.lpstrTitle = L"sprite.json 열기";
		tOpen.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

		if (FALSE == GetOpenFileNameW(&tOpen))
			return false;

		wstrOutPath = szFile;
		return true;
	}

	// 스프라이트 미리보기: 불러오기 줄 + 캔버스(테두리·피벗) + 현재 프레임.
	// 그릴 위치는 FORMAT.md 1절 공식: 피벗이 캐릭터 위치, (origin - pivot)만큼 떨어진 곳에 src 크기로
	void Draw_SpritePreviewPanel(CAnimSpriteSet* pSpriteSet, int32_t iSpriteIndex, ANIM_SPRITE_VIEW_UI& tViewUI)
	{
		// 불러오기: 찾아보기 창으로 고른다 (시트 PNG는 json과 같은 폴더 기준, FORMAT.md 1절)
		wstring wstrPicked;
		if (ImGui::Button("열기...") && Open_SpriteJsonDialog(tViewUI.wstrJsonPath, wstrPicked))
		{
			tViewUI.strError.clear();
			if (pSpriteSet->Load(wstrPicked, &tViewUI.strError))
				tViewUI.wstrJsonPath = wstrPicked;
			else
				tViewUI.strError = "불러오기 실패: " + tViewUI.strError;
		}
		ImGui::SameLine();
		ImGui::BeginDisabled(tViewUI.wstrJsonPath.empty());
		if (ImGui::Button("다시 읽기"))	// 패커로 다시 뽑은 뒤 같은 파일을 새로 읽는다
		{
			tViewUI.strError.clear();
			if (!pSpriteSet->Load(tViewUI.wstrJsonPath, &tViewUI.strError))
				tViewUI.strError = "불러오기 실패: " + tViewUI.strError;
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (tViewUI.wstrJsonPath.empty())
			ImGui::TextDisabled("불러온 파일 없음");
		else
		{
			const std::string strPath = Wide_To_Utf8(tViewUI.wstrJsonPath);
			ImGui::TextDisabled("%s", Wide_To_Utf8(path(tViewUI.wstrJsonPath).filename().wstring()).c_str());	// C++20 u8string은 char8_t라 쓰지 않는다
			ImGui::SetItemTooltip("%s", strPath.c_str());
		}
		if (!tViewUI.strError.empty())
			ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "%s", tViewUI.strError.c_str());

		if (!pSpriteSet->Is_Loaded())
		{
			ImGui::TextDisabled("AnimPacker가 만든 <이름>.sprite.json을 불러오세요 (시트 PNG는 같은 폴더).");
			return;
		}

		ImGui::Text("%s  (%d프레임, 캔버스 %dx%d)", pSpriteSet->Get_Name().c_str(), pSpriteSet->Get_FrameCount(),
			pSpriteSet->Get_CanvasWidth(), pSpriteSet->Get_CanvasHeight());
		ImGui::SameLine();
		ImGui::Checkbox("반전", &tViewUI.bFlip);
		ImGui::SameLine();
		ImGui::Checkbox("캔버스", &tViewUI.bShowCanvas);
		ImGui::SameLine();
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.f);
		ImGui::SliderFloat("확대", &tViewUI.fZoom, MIN_PREVIEW_ZOOM, MAX_PREVIEW_ZOOM, "%.2fx", ImGuiSliderFlags_Logarithmic);

		// 그리기 영역: 보이지 않는 버튼으로 마우스 휠을 받는다
		const ImVec2 vAreaMin = ImGui::GetCursorScreenPos();
		const ImVec2 vAreaSize = ImGui::GetContentRegionAvail();
		if (vAreaSize.x < 1.f || vAreaSize.y < 1.f)
			return;
		ImGui::InvisibleButton("##SpriteArea", vAreaSize);
		if (ImGui::IsItemHovered() && 0.f != ImGui::GetIO().MouseWheel)
		{
			tViewUI.fZoom *= ImGui::GetIO().MouseWheel > 0.f ? 1.25f : 0.8f;
			tViewUI.fZoom = std::clamp(tViewUI.fZoom, MIN_PREVIEW_ZOOM, MAX_PREVIEW_ZOOM);
		}

		ImDrawList* pDrawList = ImGui::GetWindowDrawList();
		const ImVec2 vAreaMax(vAreaMin.x + vAreaSize.x, vAreaMin.y + vAreaSize.y);
		pDrawList->PushClipRect(vAreaMin, vAreaMax, true);
		pDrawList->AddRectFilled(vAreaMin, vAreaMax, COLOR_PREVIEW_BG);

		// 캔버스를 영역 가운데에 둔다 (정수 픽셀에 맞춰 흐려짐을 줄인다)
		const float fZoom = tViewUI.fZoom;
		const float fCanvasW = static_cast<float>(pSpriteSet->Get_CanvasWidth()) * fZoom;
		const float fCanvasH = static_cast<float>(pSpriteSet->Get_CanvasHeight()) * fZoom;
		const ImVec2 vCanvasMin(floorf(vAreaMin.x + (vAreaSize.x - fCanvasW) * 0.5f), floorf(vAreaMin.y + (vAreaSize.y - fCanvasH) * 0.5f));
		const ImVec2 vPivot(vCanvasMin.x + static_cast<float>(pSpriteSet->Get_PivotX()) * fZoom,
			vCanvasMin.y + static_cast<float>(pSpriteSet->Get_PivotY()) * fZoom);

		if (tViewUI.bShowCanvas)
			pDrawList->AddRect(vCanvasMin, ImVec2(vCanvasMin.x + fCanvasW, vCanvasMin.y + fCanvasH), COLOR_CANVAS_LINE);

		ANIM_SPRITE_FRAME tFrame;
		if (pSpriteSet->Get_Frame(iSpriteIndex, tFrame))
		{
			const float fOffsetX = static_cast<float>(tFrame.iOriginX - pSpriteSet->Get_PivotX());
			const float fOffsetY = static_cast<float>(tFrame.iOriginY - pSpriteSet->Get_PivotY());
			const float fWidth = static_cast<float>(tFrame.iWidth);
			const float fHeight = static_cast<float>(tFrame.iHeight);

			// 반전: 피벗 기준으로 좌우를 뒤집고 UV도 좌우를 바꾼다
			const float fDstX = tViewUI.bFlip ? vPivot.x - (fOffsetX + fWidth) * fZoom : vPivot.x + fOffsetX * fZoom;
			const float fDstY = vPivot.y + fOffsetY * fZoom;
			const ImVec2 vUV0(tViewUI.bFlip ? tFrame.fU1 : tFrame.fU0, tFrame.fV0);
			const ImVec2 vUV1(tViewUI.bFlip ? tFrame.fU0 : tFrame.fU1, tFrame.fV1);

			pDrawList->AddImage(static_cast<ImTextureID>(reinterpret_cast<intptr_t>(tFrame.pSRV)),
				ImVec2(fDstX, fDstY), ImVec2(fDstX + fWidth * fZoom, fDstY + fHeight * fZoom), vUV0, vUV1);
		}
		else
		{
			// 클립이 없거나(-1) 빈 프레임·시트 밖 번호면 이유를 글자로 보여 준다
			const std::string strReason = iSpriteIndex < 0 ? std::string("재생 중인 클립 없음")
				: std::to_string(iSpriteIndex) + (pSpriteSet->Is_EmptyFrame(iSpriteIndex) ? ": 빈 프레임" : ": 시트에 없는 번호");
			pDrawList->AddText(ImVec2(vAreaMin.x + 8.f, vAreaMin.y + 8.f), COLOR_ERROR_TEXT, strReason.c_str());
		}

		if (tViewUI.bShowCanvas)
		{
			// 피벗(발밑) 십자선
			constexpr float fCross = 8.f;
			pDrawList->AddLine(ImVec2(vPivot.x - fCross, vPivot.y), ImVec2(vPivot.x + fCross + 1.f, vPivot.y), COLOR_PIVOT);
			pDrawList->AddLine(ImVec2(vPivot.x, vPivot.y - fCross), ImVec2(vPivot.x, vPivot.y + fCross + 1.f), COLOR_PIVOT);
		}

		pDrawList->PopClipRect();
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

		// 원본은 수정해도 같은 자리라 참조를 들고 있어도 된다.
		// 만든 클립은 이 패널 안의 수정으로 "오류 ↔ 정상"이 바뀔 수 있어, 쓰기 직전에 다시 받는다 (미리 받아 두면 null이 남는다)
		const ANIM_CLIP_SOURCE& tSource = tDocument.Get_Source(iClip);
		const CAnimClip* pClip = nullptr;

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

		pClip = tDocument.Get_Clip(iClip);
		if (nullptr == pClip)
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

		pClip = tDocument.Get_Clip(iClip);	// 위의 반복·배속·ms 수정 결과 반영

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

	m_pSpriteSet = CAnimSpriteSet::Create(tContext.pDevice, tContext.pContext);
	NULLPTR_RETURN_EFAIL(m_pSpriteSet);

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

	if (ImGui::Begin(WINDOW_SPRITE))
		Draw_SpritePreviewPanel(m_pSpriteSet, m_tPlayer.Get_SpriteIndex(), m_tSpriteViewUI);
	ImGui::End();

	if (ImGui::Begin(WINDOW_TRACK))
	{
		ANIM_TRACK_INPUT tInput;
		if (m_tDocument.Is_ValidIndex(m_iSelectedClip))
		{
			tInput.pSource = &m_tDocument.Get_Source(m_iSelectedClip);
			tInput.pClip = m_tDocument.Get_Clip(m_iSelectedClip);
			if (nullptr != tInput.pClip)
			{
				tInput.fPlayheadMs = m_tPlayer.Get_ClipMs();
				tInput.iPlayingFrame = m_tPlayer.Get_Frame();
			}
		}

		ANIM_TRACK_REQUEST tRequest;
		Draw_AnimTrack(tInput, m_tTrackState, tRequest);
		Apply_TrackRequest(tRequest);
	}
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
	// 왼쪽 18% 클립 목록 | 가운데 Scene + 아래(재생 위, 트랙 아래) | 오른쪽 34% 클립 속성
	ImGuiID iLeftID = 0, iRestID = 0, iRightID = 0, iCenterID = 0, iBottomID = 0, iTrackID = 0;
	ImGui::DockBuilderSplitNode(iDockspaceID, ImGuiDir_Left, 0.18f, &iLeftID, &iRestID);
	ImGui::DockBuilderSplitNode(iRestID, ImGuiDir_Right, 0.34f, &iRightID, &iCenterID);
	ImGui::DockBuilderSplitNode(iCenterID, ImGuiDir_Down, 0.45f, &iBottomID, &iCenterID);
	ImGui::DockBuilderSplitNode(iBottomID, ImGuiDir_Down, 0.7f, &iTrackID, &iBottomID);

	ImGui::DockBuilderDockWindow(WINDOW_CLIPS, iLeftID);
	ImGui::DockBuilderDockWindow(WINDOW_PROPERTY, iRightID);
	ImGui::DockBuilderDockWindow(WINDOW_SCENE, iCenterID);
	ImGui::DockBuilderDockWindow(WINDOW_PLAYBACK, iBottomID);
	ImGui::DockBuilderDockWindow(WINDOW_SPRITE, iCenterID);	// Scene과 같은 칸에 탭으로
	ImGui::DockBuilderDockWindow(WINDOW_TRACK, iTrackID);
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

		// 트랙: 선택·드래그를 버리고 새 클립 길이에 맞춰 확대
		m_tTrackState.iSelectedEvent = -1;
		m_tTrackState.eDrag = ANIM_TRACK_DRAG::NONE;
		m_tTrackState.bFitRequested = true;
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

void CAnimTool::Apply_TrackRequest(const ANIM_TRACK_REQUEST& tRequest)
{
	if (!m_tDocument.Is_ValidIndex(m_iSelectedClip))
		return;

	// 드래그 중 매 프레임 바뀌는 위치·길이는 이벤트마다 Undo 한 단계로 합친다
	if (tRequest.bSpanChanged)
	{
		m_tDocument.Set_EventSpan(m_iSelectedClip, tRequest.iSpanEvent, tRequest.iSpanFrame, tRequest.iSpanLength,
			"event_span:" + std::to_string(tRequest.iSpanEvent));
	}
	if (tRequest.bEditEnded)
		m_tDocument.End_Merge();

	if (tRequest.iRenameEvent >= 0)
		m_tDocument.Set_EventName(m_iSelectedClip, tRequest.iRenameEvent, tRequest.strRename);

	if (tRequest.iDeleteEvent >= 0 && m_tDocument.Remove_Event(m_iSelectedClip, tRequest.iDeleteEvent))
		m_tTrackState.iSelectedEvent = -1;

	if (!tRequest.strAddType.empty())
	{
		const int32_t iEvent = m_tDocument.Add_Event(m_iSelectedClip, tRequest.strAddType, tRequest.iAddFrame);
		if (iEvent >= 0)
			m_tTrackState.iSelectedEvent = iEvent;
	}

	// 재생 위치 이동: 끄는 동안은 멈춘다 (클립 오류면 재생기에 클립이 없어 무시)
	if (tRequest.bSeek && nullptr != m_tPlayer.Get_Clip())
	{
		m_tPlayer.Set_Paused(true);
		m_tPlayer.Seek_Ms(tRequest.fSeekMs);
	}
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

void CAnimTool::Free()
{
	__super::Free();

	Safe_Release(m_pSpriteSet);
}
