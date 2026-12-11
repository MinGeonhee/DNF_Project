#include "pch.h"
#include "CAnimTool.h"

#include "CToolViewport.h"
#include "CAnimSpriteSet.h"
#include "CToolSpriteRenderer.h"
#include "CToolCharacter.h"
#include "CAnimSpriteComponent.h"
#include "CCharacterFile.h"	// 엔진: character.json 읽기
#include "EnumUtils.h"

#include <commdlg.h>	// GetOpenFileNameW (comdlg32.lib는 기본 라이브러리로 링크된다)

USING(Tool)

namespace
{
	// 창 이름: 화면 이름 + "##Animation" (다른 툴의 같은 이름 창과 섞이지 않게)
	constexpr const char*	WINDOW_SCENE	= "Scene##Animation";
	constexpr const char*	WINDOW_CLIPS	= "클립 목록##Animation";
	constexpr const char*	WINDOW_PROPERTY	= "클립 속성##Animation";
	constexpr const char*	WINDOW_SPRITE	= "스프라이트##Animation";
	constexpr const char*	WINDOW_TRACK	= "트랙##Animation";
	constexpr const char*	WINDOW_INSPECTOR	= "인스펙터##Animation";

	constexpr ImU32			COLOR_ERROR_TEXT	= IM_COL32(255, 110, 110, 255);
	// Scene 보조선 (렌더러 색은 0~1 실수)
	const Color				COLOR_CANVAS_LINE	= Color(0.43f, 0.43f, 0.47f, 1.f);
	const Color				COLOR_PIVOT			= Color(1.f, 0.31f, 0.31f, 1.f);
	constexpr float			PIVOT_CROSS_SIZE	= 24.f;		// 화면 픽셀 (가운데에서 한쪽 끝까지)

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

	constexpr const wchar_t*	FILTER_SPRITE		= L"Sprite (*.sprite.json)\0*.sprite.json\0JSON (*.json)\0*.json\0";
	constexpr const wchar_t*	FILTER_CHARACTER	= L"Character (*.character.json)\0*.character.json\0JSON (*.json)\0*.json\0";

	// 파일 찾아보기 창으로 json을 고른다. 취소하면 false.
	// OFN_NOCHANGEDIR: 이 플래그가 없으면 작업 폴더가 바뀌어 상대 경로(ImGui ini "../Bin/..." 등)가 깨진다
	bool Open_JsonDialog(const wchar_t* pFilter, const wchar_t* pTitle, const wstring& wstrStartPath, wstring& wstrOutPath)
	{
		wchar_t szFile[MAX_PATH]{};
		const wstring wstrStartFolder = wstrStartPath.empty() ? wstring() : path(wstrStartPath).parent_path().wstring();

		OPENFILENAMEW tOpen{};
		tOpen.lStructSize = sizeof(tOpen);
		tOpen.hwndOwner = g_hWnd;
		tOpen.lpstrFilter = pFilter;
		tOpen.lpstrFile = szFile;
		tOpen.nMaxFile = MAX_PATH;
		tOpen.lpstrInitialDir = wstrStartFolder.empty() ? nullptr : wstrStartFolder.c_str();
		tOpen.lpstrTitle = pTitle;
		tOpen.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

		if (FALSE == GetOpenFileNameW(&tOpen))
			return false;

		wstrOutPath = szFile;
		return true;
	}

	// 스프라이트 창: 파츠 레이어 목록(sprite.json 여러 개) + Scene 보기 옵션(반전, 캔버스, 확대).
	// 그림은 Scene 창에만 그린다 (CAnimTool::Render_World. 한 기능은 한 창에만, TOOL.md 3절)
	// 레이어 조작은 요청으로 돌려주고 반영은 툴이 한다. bFacingLeft: 캐릭터가 바라보는 방향 ([반전] 체크)
	ANIM_SPRITE_LAYER_REQUEST Draw_SpritePanel(const std::vector<ANIM_SPRITE_LAYER>& vecLayers, int32_t iSpriteIndex, ANIM_SPRITE_VIEW_UI& tViewUI, bool& bFacingLeft)
	{
		using KIND = ANIM_SPRITE_LAYER_REQUEST::KIND;
		ANIM_SPRITE_LAYER_REQUEST tRequest;

		// 불러오기: 찾아보기 창으로 고른다 (시트 PNG는 json과 같은 폴더 기준, FORMAT.md 1절)
		wstring wstrPicked;
		if (ImGui::Button("캐릭터 열기...") && Open_JsonDialog(FILTER_CHARACTER, L"character.json 열기",
			tViewUI.wstrCharacterPath.empty() ? tViewUI.wstrJsonPath : tViewUI.wstrCharacterPath, wstrPicked))
		{
			tRequest.eKind = KIND::OPEN_CHARACTER;
			tRequest.wstrJsonPath = wstrPicked;
		}
		ImGui::SetItemTooltip("Character 탭에서 만든 character.json의 아바타로 레이어를 통째로 바꾼다 (순서, 피벗 포함).\n"
			"Character 탭에서 고쳐 저장했으면 다시 연다");
		ImGui::SameLine();
		if (ImGui::Button("레이어 추가...") && Open_JsonDialog(FILTER_SPRITE, L"sprite.json 열기", tViewUI.wstrJsonPath, wstrPicked))
		{
			tRequest.eKind = KIND::ADD;
			tRequest.wstrJsonPath = wstrPicked;
		}
		ImGui::SetItemTooltip("sprite.json을 하나씩 추가한다 (몸체, 상의, 바지 ...). 같은 프레임 번호로 겹쳐 그린다");
		if (!tViewUI.strError.empty())
			ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "%s", tViewUI.strError.c_str());

		if (vecLayers.empty())
		{
			ImGui::TextDisabled("AnimPacker가 만든 <이름>.sprite.json을 추가하세요 (시트 PNG는 같은 폴더).");
			return tRequest;
		}

		// 레이어 목록: 위에서부터 그린다 = 아래 줄일수록 앞에 보인다. 0번이 캔버스, 피벗의 기준
		const CAnimSpriteSet* pBase = vecLayers.front().pSpriteSet;
		const int32_t iLayerCount = static_cast<int32_t>(vecLayers.size());
		for (int32_t i = 0; i < iLayerCount; ++i)
		{
			const ANIM_SPRITE_LAYER& tLayer = vecLayers[static_cast<size_t>(i)];
			const CAnimSpriteSet* pSet = tLayer.pSpriteSet;
			ImGui::PushID(i);

			bool bVisible = tLayer.bVisible;
			if (ImGui::Checkbox("##Visible", &bVisible))
				tRequest = { KIND::TOGGLE_VISIBLE, i };
			ImGui::SameLine();
			ImGui::BeginDisabled(0 == i);
			if (ImGui::SmallButton("위"))
				tRequest = { KIND::MOVE_UP, i };
			ImGui::EndDisabled();
			ImGui::SameLine();
			ImGui::BeginDisabled(i + 1 == iLayerCount);
			if (ImGui::SmallButton("아래"))
				tRequest = { KIND::MOVE_DOWN, i };
			ImGui::EndDisabled();
			ImGui::SameLine();
			if (ImGui::SmallButton("다시 읽기"))	// 패커로 다시 뽑았거나 json을 고친 뒤
				tRequest = { KIND::RELOAD, i };
			ImGui::SameLine();
			if (ImGui::SmallButton("삭제"))
				tRequest = { KIND::REMOVE, i };

			ImGui::SameLine();
			ImGui::Text("%s  (%d프레임, 피벗 %d,%d)", pSet->Get_Name().c_str(), pSet->Get_FrameCount(), pSet->Get_PivotX(), pSet->Get_PivotY());
			ImGui::SetItemTooltip("%s", Wide_To_Utf8(tLayer.wstrJsonPath).c_str());

			// 기준 레이어와 캔버스, 피벗이 다르면 그만큼 어긋나 보인다
			if (pSet->Get_CanvasWidth() != pBase->Get_CanvasWidth() || pSet->Get_CanvasHeight() != pBase->Get_CanvasHeight() ||
				pSet->Get_PivotX() != pBase->Get_PivotX() || pSet->Get_PivotY() != pBase->Get_PivotY())
			{
				ImGui::SameLine();
				ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "(!)");
				ImGui::SetItemTooltip("첫 레이어와 캔버스 또는 피벗이 다르다 (캔버스 %dx%d, 피벗 %d,%d)",
					pSet->Get_CanvasWidth(), pSet->Get_CanvasHeight(), pSet->Get_PivotX(), pSet->Get_PivotY());
			}
			// 지금 프레임을 이 레이어가 못 그리는 이유 (Scene에는 글자를 쓰지 않는다)
			if (iSpriteIndex >= 0 && tLayer.bVisible)
			{
				const char* pReason = pSet->Is_EmptyFrame(iSpriteIndex) ? "빈 프레임" : (iSpriteIndex >= pSet->Get_FrameCount() ? "없는 번호" : nullptr);
				if (nullptr != pReason)
				{
					ImGui::SameLine();
					ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "%s", pReason);
				}
			}

			ImGui::PopID();
		}
		ImGui::TextDisabled("위 줄부터 그린다 (아래 줄일수록 앞). 캔버스 %dx%d", pBase->Get_CanvasWidth(), pBase->Get_CanvasHeight());

		// Scene 보기 옵션 (저장하지 않는 미리보기 설정)
		ImGui::Checkbox("반전", &bFacingLeft);
		ImGui::SetItemTooltip("캐릭터가 왼쪽을 본다 (피벗 세로선 기준 좌우 반전)");
		ImGui::SameLine();
		ImGui::Checkbox("캔버스", &tViewUI.bShowCanvas);
		ImGui::SetItemTooltip("캔버스 테두리와 피벗(발밑) 십자선");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.f);
		ImGui::SliderFloat("확대", &tViewUI.fZoom, MIN_PREVIEW_ZOOM, MAX_PREVIEW_ZOOM, "%.2fx", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
		ImGui::SetItemTooltip("Scene 창 위에서 마우스 휠로도 바꿀 수 있다");

		if (iSpriteIndex < 0)
			ImGui::TextDisabled("재생 중인 클립 없음");
		else
			ImGui::TextDisabled("스프라이트 %d", iSpriteIndex);

		return tRequest;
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

	// 클립 속성: 클립 전체에 적용되는 값 (이름, 프레임 나열, 반복, 배속)
	void Draw_ClipPropertyPanel(CAnimDocument& tDocument, int32_t iClip, ANIM_CLIP_EDIT_UI& tEditUI)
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
		// 프레임별 ms, 구간 ms, 구간 속도는 트랙에서 프레임 구간을 골라 인스펙터에서 편집한다 (한 기능은 한 창에만)
		ImGui::TextDisabled("프레임별 ms: 트랙 프레임 줄에서 구간 선택 → 인스펙터");
	}
}

HRESULT CAnimTool::Initialize(const CToolContext& tContext)
{
	m_pViewport = tContext.pViewport;
	NULLPTR_RETURN_EFAIL(m_pViewport);

	m_pDevice = tContext.pDevice;
	m_pContext = tContext.pContext;

	m_pRenderer = CToolSpriteRenderer::Create(tContext.pDevice, tContext.pContext, tContext.pGameManager);
	NULLPTR_RETURN_EFAIL(m_pRenderer);

	// Scene 캐릭터: 원형 등록 → Clone (TOOL.md 4절)
	if (FAILED(CToolCharacter::Register_Prototypes(tContext.pDevice, tContext.pContext, tContext.pGameManager)))
		return E_FAIL;
	m_pCharacter = CToolCharacter::Spawn(tContext.pGameManager, L"Tool_Anim_Character");
	NULLPTR_RETURN_EFAIL(m_pCharacter);
	m_pAnimCom = m_pCharacter->Get_AnimCom();

	return S_OK;
}

void CAnimTool::Render_World()
{
	if (m_vecLayers.empty())
		return;

	// 피벗(캐릭터 위치)을 월드 원점에 두고, 캔버스 가운데가 화면 가운데에 오게 본다. 기준은 0번 레이어
	const CAnimSpriteSet* pBase = m_vecLayers.front().pSpriteSet;
	const float fPivotX = static_cast<float>(pBase->Get_PivotX());
	const float fPivotY = static_cast<float>(pBase->Get_PivotY());
	const float fCanvasW = static_cast<float>(pBase->Get_CanvasWidth());
	const float fCanvasH = static_cast<float>(pBase->Get_CanvasHeight());
	if (FAILED(m_pRenderer->Begin(fCanvasW * 0.5f - fPivotX, fCanvasH * 0.5f - fPivotY, m_tSpriteViewUI.fZoom)))
		return;

	if (m_tSpriteViewUI.bShowCanvas)
		m_pRenderer->Draw_Frame(-fPivotX, -fPivotY, fCanvasW, fCanvasH, COLOR_CANVAS_LINE);

	// 캐릭터는 월드 원점에 서 있다. 그릴 수 없는 프레임(클립 없음, 빈 프레임, 시트 밖)의 이유는 스프라이트 창이 글자로 보여 준다
	m_pCharacter->Render_Sprite(*m_pRenderer);

	if (m_tSpriteViewUI.bShowCanvas)
		m_pRenderer->Draw_Cross(0.f, 0.f, PIVOT_CROSS_SIZE, COLOR_PIVOT);
}

void CAnimTool::Update_World(float fTimeDelta)
{
	Sync_FromDocument();

	m_pCharacter->Update(fTimeDelta);
}

void CAnimTool::Draw_Windows()
{
	Handle_Shortcuts();
	Sync_FromDocument();

	m_pViewport->Draw_Window(WINDOW_SCENE);
	// Scene 위 마우스 휠 = 확대 (스프라이트 창 슬라이더와 같은 값)
	if (m_pViewport->Is_Hovered() && 0.f != ImGui::GetIO().MouseWheel)
	{
		m_tSpriteViewUI.fZoom *= ImGui::GetIO().MouseWheel > 0.f ? 1.25f : 0.8f;
		m_tSpriteViewUI.fZoom = std::clamp(m_tSpriteViewUI.fZoom, MIN_PREVIEW_ZOOM, MAX_PREVIEW_ZOOM);
	}

	if (ImGui::Begin(WINDOW_CLIPS))
	{
		int32_t iSelected = m_iSelectedClip;
		if (Draw_ClipListPanel(m_tDocument, iSelected))
			Select_Clip(iSelected);
	}
	ImGui::End();

	// 목록에서 추가, 삭제했으면 같은 프레임 안에서 바로 맞춘다 (속성 패널이 지운 클립을 읽지 않게)
	Sync_FromDocument();

	if (ImGui::Begin(WINDOW_PROPERTY))
		Draw_ClipPropertyPanel(m_tDocument, m_iSelectedClip, m_tEditUI);
	ImGui::End();

	Sync_FromDocument();

	if (ImGui::Begin(WINDOW_SPRITE))
	{
		bool bFacingLeft = m_pCharacter->Is_FacingLeft();
		const ANIM_SPRITE_LAYER_REQUEST tLayerRequest = Draw_SpritePanel(m_vecLayers, Get_Player().Get_SpriteIndex(), m_tSpriteViewUI, bFacingLeft);
		m_pCharacter->Set_FacingLeft(bFacingLeft);
		Apply_LayerRequest(tLayerRequest);
	}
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
				tInput.fPlayheadMs = Get_Player().Get_ClipMs();
				tInput.iPlayingFrame = Get_Player().Get_Frame();
				tInput.bCanPlay = true;
				tInput.bPlaying = Get_Player().Is_Playing();
				tInput.bFinished = Get_Player().Is_Finished();
				tInput.iLoopCount = m_pAnimCom->Get_LoopCount();
			}
		}
		tInput.fPlayRate = Get_Player().Get_PlayRate();

		ANIM_TRACK_REQUEST tRequest;
		Draw_AnimTrack(tInput, m_tTrackState, tRequest);
		Apply_TrackRequest(tRequest);
	}
	ImGui::End();

	// 트랙에서 바꾼 선택, 문서를 인스펙터가 같은 프레임에 보게 한다
	Sync_FromDocument();

	if (ImGui::Begin(WINDOW_INSPECTOR))
	{
		ANIM_INSPECTOR_INPUT tInput;
		if (m_tDocument.Is_ValidIndex(m_iSelectedClip))
		{
			tInput.pSource = &m_tDocument.Get_Source(m_iSelectedClip);
			tInput.pClip = m_tDocument.Get_Clip(m_iSelectedClip);
			tInput.iSelectedEvent = m_tTrackState.iSelectedEvent;
			tInput.iFrameSelBegin = m_tTrackState.iFrameSelBegin;
			tInput.iFrameSelEnd = m_tTrackState.iFrameSelEnd;
			tInput.iPlayingFrame = nullptr != tInput.pClip ? Get_Player().Get_Frame() : -1;
		}

		ANIM_INSPECTOR_REQUEST tRequest;
		Draw_AnimInspector(tInput, m_tInspectorState, tRequest);
		Apply_InspectorRequest(tRequest);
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
	// 왼쪽 18% 위 클립 목록, 아래 스프라이트 | 가운데 Scene + 아래 트랙(재생 컨트롤 포함) | 오른쪽 34% 위 클립 속성, 아래 인스펙터
	ImGuiID iLeftID = 0, iRestID = 0, iRightID = 0, iCenterID = 0, iTrackID = 0, iInspectorID = 0, iSpriteID = 0;
	ImGui::DockBuilderSplitNode(iDockspaceID, ImGuiDir_Left, 0.18f, &iLeftID, &iRestID);
	ImGui::DockBuilderSplitNode(iLeftID, ImGuiDir_Down, 0.35f, &iSpriteID, &iLeftID);
	ImGui::DockBuilderSplitNode(iRestID, ImGuiDir_Right, 0.34f, &iRightID, &iCenterID);
	ImGui::DockBuilderSplitNode(iCenterID, ImGuiDir_Down, 0.4f, &iTrackID, &iCenterID);
	ImGui::DockBuilderSplitNode(iRightID, ImGuiDir_Down, 0.6f, &iInspectorID, &iRightID);

	ImGui::DockBuilderDockWindow(WINDOW_CLIPS, iLeftID);
	ImGui::DockBuilderDockWindow(WINDOW_PROPERTY, iRightID);
	ImGui::DockBuilderDockWindow(WINDOW_INSPECTOR, iInspectorID);
	ImGui::DockBuilderDockWindow(WINDOW_SCENE, iCenterID);
	ImGui::DockBuilderDockWindow(WINDOW_SPRITE, iSpriteID);	// 그림은 Scene에 나오므로 Scene을 가리지 않는 칸에
	ImGui::DockBuilderDockWindow(WINDOW_TRACK, iTrackID);
}

void CAnimTool::Sync_FromDocument()
{
	// 지우기, Undo로 선택 번호가 범위를 벗어났으면 붙인다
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
		m_pAnimCom->Play_Clip(pClip, true);	// 반복 횟수도 다시 센다
		m_tEditUI.strNameError.clear();

		// 트랙: 선택, 드래그를 버리고 새 클립 길이에 맞춰 확대
		m_tTrackState.Clear_Selection();
		m_tTrackState.eDrag = ANIM_TRACK_DRAG::NONE;
		m_tTrackState.bFitRequested = true;
	}
	else
	{
		// 같은 클립 편집: 재생 위치 유지 (클립 주소는 다시 만들어졌을 수 있다)
		Get_Player().Refresh_Clip(pClip);
	}

	// 입력칸을 문서 값으로. 입력 중인 칸은 ImGui가 자체 버퍼를 쓰므로 덮어써도 타이핑이 끊기지 않는다
	int32_t iFrameCount = -1;
	if (m_tDocument.Is_ValidIndex(m_iSelectedClip))
	{
		const ANIM_CLIP_SOURCE& tSource = m_tDocument.Get_Source(m_iSelectedClip);
		Copy_ToBuffer(m_tEditUI.szName, sizeof(m_tEditUI.szName), tSource.strName);
		Copy_ToBuffer(m_tEditUI.szFrameText, sizeof(m_tEditUI.szFrameText), tSource.strFrameText);
		iFrameCount = static_cast<int32_t>(tSource.vecFrameMs.size());
	}

	// 같은 클립이라도 나열 편집, Undo로 프레임 수가 바뀌면 트랙을 다시 맞춘다 (늘어난 프레임이 화면 밖에 숨지 않게).
	// ms만 바뀐 경우(구간 ms, 속도)는 맞추지 않는다: 확대해서 편집하던 화면이 튀지 않게
	if (iFrameCount != m_iSyncedFrameCount)
		m_tTrackState.bFitRequested = true;
	m_iSyncedFrameCount = iFrameCount;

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

	// 드래그 중 매 프레임 바뀌는 위치, 길이는 이벤트마다 Undo 한 단계로 합친다
	if (tRequest.bSpanChanged)
	{
		m_tDocument.Set_EventSpan(m_iSelectedClip, tRequest.iSpanEvent, tRequest.iSpanFrame, tRequest.iSpanLength,
			"event_span:" + std::to_string(tRequest.iSpanEvent));
	}
	if (tRequest.bEditEnded)
		m_tDocument.End_Merge();

	if (tRequest.iDeleteEvent >= 0 && m_tDocument.Remove_Event(m_iSelectedClip, tRequest.iDeleteEvent))
		m_tTrackState.Clear_Selection();

	if (!tRequest.strAddType.empty())
	{
		const int32_t iEvent = m_tDocument.Add_Event(m_iSelectedClip, tRequest.strAddType, tRequest.iAddFrame);
		if (iEvent >= 0)
			m_tTrackState.Select_Event(iEvent);	// 추가하자마자 인스펙터에서 값을 넣을 수 있게
	}

	// ===== 재생 (클립 오류면 재생기에 클립이 없어 무시) =====
	if (tRequest.bPlayRateChanged)
		Get_Player().Set_PlayRate(tRequest.fPlayRate);

	const CAnimClip* pClip = Get_Player().Get_Clip();
	if (nullptr == pClip)
		return;

	if (tRequest.bTogglePlay)
	{
		if (Get_Player().Is_Finished())
			Get_Player().Play(pClip, true);		// 끝난 클립은 처음부터
		else
			Get_Player().Set_Paused(Get_Player().Is_Playing());
	}
	if (tRequest.bRestart)
		Get_Player().Play(pClip, true);
	if (0 != tRequest.iStepFrames)
	{
		Get_Player().Set_Paused(true);
		Get_Player().Step(tRequest.iStepFrames);
	}

	// 재생 위치 이동: 끄는 동안은 멈춘다
	if (tRequest.bSeek)
	{
		Get_Player().Set_Paused(true);
		Get_Player().Seek_Ms(tRequest.fSeekMs);
	}
}

void CAnimTool::Apply_InspectorRequest(const ANIM_INSPECTOR_REQUEST& tRequest)
{
	if (!m_tDocument.Is_ValidIndex(m_iSelectedClip))
		return;

	// 입력칸마다 병합 키가 달라, 칸 하나를 끄는 동안, 타이핑하는 동안의 수정이 Undo 한 단계가 된다
	if (tRequest.bNameChanged)
		m_tDocument.Set_EventName(m_iSelectedClip, tRequest.iEvent, tRequest.strName, tRequest.strMergeKey);
	if (tRequest.bNumChanged)
		m_tDocument.Set_EventNum(m_iSelectedClip, tRequest.iEvent, tRequest.strKey, tRequest.fNum, tRequest.strMergeKey);
	if (tRequest.bStrChanged)
		m_tDocument.Set_EventStr(m_iSelectedClip, tRequest.iEvent, tRequest.strKey, tRequest.strStr, tRequest.strMergeKey);
	if (tRequest.bFrameMsChanged)
		m_tDocument.Set_FrameMs(m_iSelectedClip, tRequest.iFrame, tRequest.iFrameMs, tRequest.strMergeKey);

	if (m_tTrackState.Has_FrameSelection())
	{
		if (tRequest.bApplySegmentMs)
			m_tDocument.Set_SegmentMs(m_iSelectedClip, m_tTrackState.iFrameSelBegin, m_tTrackState.iFrameSelEnd, tRequest.iSegmentMs);
		if (tRequest.bApplySegmentSpeed)
			m_tDocument.Apply_SegmentSpeed(m_iSelectedClip, m_tTrackState.iFrameSelBegin, m_tTrackState.iFrameSelEnd, tRequest.fSegmentSpeed);
	}

	if (tRequest.bEditEnded)
		m_tDocument.End_Merge();

	if (tRequest.bSelectAllFrames)
	{
		const int32_t iFrameCount = static_cast<int32_t>(m_tDocument.Get_Source(m_iSelectedClip).vecFrameMs.size());
		if (iFrameCount > 0)
			m_tTrackState.Select_Frames(0, iFrameCount - 1);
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

CAnimPlayer& CAnimTool::Get_Player()
{
	return m_pAnimCom->Get_Player();
}

void CAnimTool::Apply_LayerRequest(const ANIM_SPRITE_LAYER_REQUEST& tRequest)
{
	using KIND = ANIM_SPRITE_LAYER_REQUEST::KIND;
	if (KIND::NONE == tRequest.eKind)
		return;

	const size_t iLayer = static_cast<size_t>(tRequest.iLayer);
	if (KIND::ADD != tRequest.eKind && KIND::OPEN_CHARACTER != tRequest.eKind && iLayer >= m_vecLayers.size())
		return;

	m_tSpriteViewUI.strError.clear();
	switch (tRequest.eKind)
	{
	case KIND::OPEN_CHARACTER:
		Open_Character(tRequest.wstrJsonPath);
		break;
	case KIND::ADD:
	{
		CAnimSpriteSet* pSpriteSet = CAnimSpriteSet::Create(m_pDevice, m_pContext);
		if (nullptr != pSpriteSet && pSpriteSet->Load(tRequest.wstrJsonPath, &m_tSpriteViewUI.strError))
		{
			m_vecLayers.push_back({ pSpriteSet, tRequest.wstrJsonPath, true });
			m_tSpriteViewUI.wstrJsonPath = tRequest.wstrJsonPath;
		}
		else
		{
			Safe_Release(pSpriteSet);
			m_tSpriteViewUI.strError = "불러오기 실패: " + m_tSpriteViewUI.strError;
		}
		break;
	}
	case KIND::RELOAD:	// 실패하면 기존 내용이 그대로 남는다 (CAnimSpriteSet::Load)
		if (!m_vecLayers[iLayer].pSpriteSet->Load(m_vecLayers[iLayer].wstrJsonPath, &m_tSpriteViewUI.strError))
			m_tSpriteViewUI.strError = "불러오기 실패: " + m_tSpriteViewUI.strError;
		break;
	case KIND::REMOVE:
		Safe_Release(m_vecLayers[iLayer].pSpriteSet);
		m_vecLayers.erase(m_vecLayers.begin() + tRequest.iLayer);
		break;
	case KIND::MOVE_UP:
		if (iLayer > 0)
			std::swap(m_vecLayers[iLayer], m_vecLayers[iLayer - 1]);
		break;
	case KIND::MOVE_DOWN:
		if (iLayer + 1 < m_vecLayers.size())
			std::swap(m_vecLayers[iLayer], m_vecLayers[iLayer + 1]);
		break;
	case KIND::TOGGLE_VISIBLE:
		m_vecLayers[iLayer].bVisible = !m_vecLayers[iLayer].bVisible;
		break;
	default:
		break;
	}

	// 컴포넌트는 포인터를 빌려 쓰므로, 목록이 바뀔 때마다 보이는 레이어를 다시 넘긴다 (지운 레이어를 들고 있지 않게)
	std::vector<const CAnimSpriteSet*> vecVisible;
	for (const ANIM_SPRITE_LAYER& tLayer : m_vecLayers)
	{
		if (tLayer.bVisible)
			vecVisible.push_back(tLayer.pSpriteSet);
	}
	m_pAnimCom->Set_SpriteSets(std::move(vecVisible));
}

bool CAnimTool::Open_Character(const wstring& wstrJsonPath)
{
	Engine::CHARACTER_DATA tData;
	std::string strError;
	if (!Engine::CCharacterFile::Load(wstrJsonPath, tData, &strError))
	{
		m_tSpriteViewUI.strError = "캐릭터 열기 실패: " + strError;
		return false;
	}

	for (ANIM_SPRITE_LAYER& tLayer : m_vecLayers)
		Safe_Release(tLayer.pSpriteSet);
	m_vecLayers.clear();

	// 못 읽은 아바타는 건너뛰고 이유만 남긴다 (나머지는 그대로 본다)
	for (const Engine::CHARACTER_AVATAR& tAvatar : tData.vecAvatars)
	{
		CAnimSpriteSet* pSpriteSet = CAnimSpriteSet::Create(m_pDevice, m_pContext);
		if (nullptr == pSpriteSet || !pSpriteSet->Load(tAvatar.wstrSpritePath, &strError))
		{
			Safe_Release(pSpriteSet);
			m_tSpriteViewUI.strError += "불러오기 실패 (" + Engine::EnumUtils::AVATAR_TYPE_Enum_To_String(tAvatar.eType) + "): " + strError + "\n";
			continue;
		}

		// 모든 레이어를 캐릭터 피벗(+ 그 파츠의 보정)으로 그린다 (FORMAT.md 3절)
		pSpriteSet->Set_PivotOffset(
			tData.iPivotX - pSpriteSet->Get_FilePivotX() + tAvatar.iPivotOffsetX,
			tData.iPivotY - pSpriteSet->Get_FilePivotY() + tAvatar.iPivotOffsetY);
		m_vecLayers.push_back({ pSpriteSet, tAvatar.wstrSpritePath, true });
	}

	m_tSpriteViewUI.wstrCharacterPath = wstrJsonPath;
	return true;
}

void CAnimTool::Free()
{
	__super::Free();

	m_pAnimCom = nullptr;
	Safe_Release(m_pCharacter);
	Safe_Release(m_pRenderer);
	for (ANIM_SPRITE_LAYER& tLayer : m_vecLayers)
		Safe_Release(tLayer.pSpriteSet);
	m_vecLayers.clear();
}
