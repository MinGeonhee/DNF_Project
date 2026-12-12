#include "pch.h"
#include "CCharacterTool.h"
#include "EnumUtils.h"		// AVATAR_TYPE 이름
#include "CSpritePacker.h"	// Find_FootPivotInSprite

#include "CToolViewport.h"
#include "CToolSpriteRenderer.h"
#include "CAnimSpriteSet.h"

#include <commdlg.h>	// GetOpenFileNameW, GetSaveFileNameW

USING(Tool)

namespace
{
	constexpr const char*	WINDOW_SCENE		= "Scene##Character";
	constexpr const char*	WINDOW_CHARACTER	= "캐릭터##Character";
	constexpr const char*	POPUP_DISCARD		= "저장하지 않은 변경##Character";

	constexpr const wchar_t*	FILTER_CHARACTER	= L"Character (*.character.json)\0*.character.json\0JSON (*.json)\0*.json\0";
	constexpr const wchar_t*	FILTER_SPRITE		= L"Sprite (*.sprite.json)\0*.sprite.json\0JSON (*.json)\0*.json\0";
	constexpr const wchar_t*	FILTER_ANIM			= L"Anim (*.anim.json)\0*.anim.json\0JSON (*.json)\0*.json\0";
	constexpr const wchar_t*	EXT_CHARACTER		= L".character.json";

	constexpr ImU32			COLOR_ERROR_TEXT	= IM_COL32(255, 110, 110, 255);
	const Color				COLOR_CANVAS_LINE	= Color(0.43f, 0.43f, 0.47f, 1.f);
	const Color				COLOR_PIVOT			= Color(1.f, 0.31f, 0.31f, 1.f);
	constexpr float			PIVOT_CROSS_SIZE	= 24.f;		// 화면 픽셀
	constexpr float			MIN_ZOOM			= 0.25f;
	constexpr float			MAX_ZOOM			= 8.f;

	// 화면 표시용 (ImGui는 UTF-8)
	std::string To_Utf8(const path& tPath)
	{
		const std::u8string strUtf8 = tPath.u8string();
		return std::string(strUtf8.begin(), strUtf8.end());
	}

	// 파일 고르기 창. 취소하면 false. bSave면 저장할 이름을 받는다 (덮어쓰기 확인 포함).
	// OFN_NOCHANGEDIR: 이 플래그가 없으면 작업 폴더가 바뀌어 상대 경로(셰이더 "../Bin/..." 등)가 깨진다
	bool Pick_File(bool bSave, const wchar_t* pFilter, const wchar_t* pTitle, const wstring& wstrStartPath, wstring& wstrOutPath)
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
		tOpen.Flags = OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | (bSave ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);

		if (FALSE == (bSave ? GetSaveFileNameW(&tOpen) : GetOpenFileNameW(&tOpen)))
			return false;

		wstrOutPath = szFile;
		return true;
	}

	// ImGui 입력칸은 char 버퍼가 필요하다. 바뀌면 strText에 넣고 true
	bool Input_String(const char* pLabel, std::string& strText, float fWidth)
	{
		char szBuffer[128]{};
		strncpy_s(szBuffer, strText.c_str(), _TRUNCATE);

		ImGui::SetNextItemWidth(fWidth);
		if (!ImGui::InputText(pLabel, szBuffer, sizeof(szBuffer)))
			return false;

		strText = szBuffer;
		return true;
	}
}

HRESULT CCharacterTool::Initialize(const CToolContext& tContext)
{
	m_pViewport = tContext.pViewport;
	NULLPTR_RETURN_EFAIL(m_pViewport);
	m_pDevice = tContext.pDevice;
	m_pContext = tContext.pContext;

	m_pRenderer = CToolSpriteRenderer::Create(tContext.pDevice, tContext.pContext, tContext.pGameManager);
	NULLPTR_RETURN_EFAIL(m_pRenderer);

	return S_OK;
}

void CCharacterTool::Render_World()
{
	// 캔버스 크기는 읽힌 첫 레이어, 피벗은 캐릭터 피벗 (모든 레이어가 이 피벗으로 그려진다)
	const CAnimSpriteSet* pBase = nullptr;
	for (const CAnimSpriteSet* pSet : m_vecSpriteSets)
	{
		if (pSet->Is_Loaded())
		{
			pBase = pSet;
			break;
		}
	}
	if (nullptr == pBase)
		return;

	const float fPivotX = static_cast<float>(m_tData.iPivotX);
	const float fPivotY = static_cast<float>(m_tData.iPivotY);
	const float fCanvasW = static_cast<float>(pBase->Get_CanvasWidth());
	const float fCanvasH = static_cast<float>(pBase->Get_CanvasHeight());
	if (FAILED(m_pRenderer->Begin(fCanvasW * 0.5f - fPivotX, fCanvasH * 0.5f - fPivotY, m_fZoom)))
		return;

	m_pRenderer->Draw_Frame(-fPivotX, -fPivotY, fCanvasW, fCanvasH, COLOR_CANVAS_LINE);

	// 목록 위에서부터 그린다 (아래 줄일수록 앞에 보인다)
	for (const CAnimSpriteSet* pSet : m_vecSpriteSets)
	{
		TOOL_SPRITE_DRAW tDraw;
		if (pSet->Build_DrawCmd(m_iPreviewFrame, 0.f, 0.f, false, tDraw))
			m_pRenderer->Draw_Sprite(tDraw);
	}

	m_pRenderer->Draw_Cross(0.f, 0.f, PIVOT_CROSS_SIZE, COLOR_PIVOT);
}

void CCharacterTool::Draw_Windows()
{
	m_pViewport->Draw_Window(WINDOW_SCENE);

	if (ImGui::Begin(WINDOW_CHARACTER))
	{
		Draw_FilePanel();
		Draw_InfoPanel();
		Draw_AvatarPanel();
	}
	ImGui::End();
}

void CCharacterTool::Build_DefaultLayout(ImGuiID iDockspaceID)
{
	// 왼쪽 60% Scene | 오른쪽 캐릭터
	ImGuiID iLeftID = 0, iRightID = 0;
	ImGui::DockBuilderSplitNode(iDockspaceID, ImGuiDir_Left, 0.6f, &iLeftID, &iRightID);
	ImGui::DockBuilderDockWindow(WINDOW_SCENE, iLeftID);
	ImGui::DockBuilderDockWindow(WINDOW_CHARACTER, iRightID);
}

HRESULT CCharacterTool::Save()
{
	if (m_wstrJsonPath.empty())
		return Save_As() ? S_OK : E_FAIL;

	std::string strError;
	if (!CCharacterFile::Save(m_wstrJsonPath, m_tData, &strError))
	{
		m_strMessage = "저장 실패: " + strError;
		return E_FAIL;
	}

	m_bDirty = false;
	m_strMessage = "저장했습니다";
	return S_OK;
}

bool CCharacterTool::Save_As()
{
	wstring wstrPicked;
	if (!Pick_File(true, FILTER_CHARACTER, L"character.json 저장", m_wstrJsonPath, wstrPicked))
		return false;

	// 이름만 적어도 <이름>.character.json이 되게 한다
	const wstring wstrExt = EXT_CHARACTER;
	if (wstrPicked.size() < wstrExt.size() || 0 != _wcsicmp(wstrPicked.c_str() + wstrPicked.size() - wstrExt.size(), wstrExt.c_str()))
	{
		path tPath(wstrPicked);
		if (0 == _wcsicmp(tPath.extension().c_str(), L".json"))
			tPath.replace_extension();
		wstrPicked = tPath.wstring() + wstrExt;
	}

	const wstring wstrPrevPath = m_wstrJsonPath;
	m_wstrJsonPath = wstrPicked;
	if (FAILED(Save()))
	{
		m_wstrJsonPath = wstrPrevPath;
		return false;
	}
	return true;
}

void CCharacterTool::Request(PENDING ePending)
{
	if (m_bDirty)
		m_ePending = ePending;	// Draw_FilePanel이 확인 창을 띄운다
	else
		Execute(ePending);
}

void CCharacterTool::Execute(PENDING ePending)
{
	if (PENDING::NEW == ePending)
	{
		Clear_SpriteSets();
		m_tData = CHARACTER_DATA();
		m_wstrJsonPath.clear();
		m_bDirty = false;
		m_strMessage.clear();
	}
	else if (PENDING::OPEN == ePending)
	{
		wstring wstrPicked;
		if (!Pick_File(false, FILTER_CHARACTER, L"character.json 열기", m_wstrJsonPath, wstrPicked))
			return;

		CHARACTER_DATA tLoaded;
		std::string strError;
		if (!CCharacterFile::Load(wstrPicked, tLoaded, &strError))
		{
			m_strMessage = "열기 실패: " + strError;
			return;
		}

		Clear_SpriteSets();
		m_tData = std::move(tLoaded);
		m_wstrJsonPath = wstrPicked;
		m_bDirty = false;
		m_strMessage.clear();

		for (size_t i = 0; i < m_tData.vecAvatars.size(); ++i)
		{
			m_vecSpriteSets.push_back(CAnimSpriteSet::Create(m_pDevice, m_pContext));
			m_vecLoadErrors.emplace_back();
			Reload_SpriteSet(i);
		}
		Apply_AllPivotOffsets();
	}
}

void CCharacterTool::Draw_FilePanel()
{
	if (ImGui::Button("새로 만들기"))
		Request(PENDING::NEW);
	ImGui::SameLine();
	if (ImGui::Button("열기..."))
		Request(PENDING::OPEN);
	ImGui::SameLine();
	if (ImGui::Button("저장"))
		Save();
	ImGui::SameLine();
	if (ImGui::Button("다른 이름으로..."))
		Save_As();

	if (m_wstrJsonPath.empty())
		ImGui::TextDisabled("새 캐릭터 (저장한 적 없음)%s", m_bDirty ? " *" : "");
	else
	{
		ImGui::Text("%s%s", To_Utf8(path(m_wstrJsonPath).filename()).c_str(), m_bDirty ? " *" : "");
		ImGui::SetItemTooltip("%s", To_Utf8(path(m_wstrJsonPath)).c_str());
	}
	if (!m_strMessage.empty())
		ImGui::TextDisabled("%s", m_strMessage.c_str());

	// 저장하지 않은 변경이 있을 때만 거친다
	if (PENDING::NONE != m_ePending && !ImGui::IsPopupOpen(POPUP_DISCARD))
		ImGui::OpenPopup(POPUP_DISCARD);
	if (ImGui::BeginPopupModal(POPUP_DISCARD, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		ImGui::TextUnformatted("저장하지 않은 변경이 있습니다. 버리고 계속할까요?");
		if (ImGui::Button("버리고 계속"))
		{
			const PENDING ePending = m_ePending;
			m_ePending = PENDING::NONE;
			m_bDirty = false;
			ImGui::CloseCurrentPopup();
			Execute(ePending);
		}
		ImGui::SameLine();
		if (ImGui::Button("취소"))
		{
			m_ePending = PENDING::NONE;
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
}

void CCharacterTool::Draw_InfoPanel()
{
	ImGui::SeparatorText("기본 정보");

	if (Input_String("이름", m_tData.strName, ImGui::GetFontSize() * 14.f))
		m_bDirty = true;
	ImGui::SetItemTooltip("캐릭터(직업) 이름. 예: Imperialknight");

	if (ImGui::Button("anim.json..."))
	{
		wstring wstrPicked;
		if (Pick_File(false, FILTER_ANIM, L"anim.json 고르기", m_tData.wstrAnimPath.empty() ? m_wstrJsonPath : m_tData.wstrAnimPath, wstrPicked))
		{
			m_tData.wstrAnimPath = wstrPicked;
			m_bDirty = true;
		}
	}
	ImGui::SetItemTooltip("이 캐릭터가 쓰는 클립 파일. 클립 편집은 Animation 탭에서 한다");
	ImGui::SameLine();
	if (m_tData.wstrAnimPath.empty())
		ImGui::TextDisabled("고르지 않음");
	else
	{
		ImGui::TextUnformatted(To_Utf8(path(m_tData.wstrAnimPath).filename()).c_str());
		ImGui::SetItemTooltip("%s", To_Utf8(path(m_tData.wstrAnimPath)).c_str());
		ImGui::SameLine();
		if (ImGui::SmallButton("지우기##Anim"))
		{
			m_tData.wstrAnimPath.clear();
			m_bDirty = true;
		}
	}
}

void CCharacterTool::Draw_AvatarPanel()
{
	ImGui::SeparatorText("기본 아바타");

	// 부위별 탭: [전체]는 그리는 순서대로 모두, 부위 탭은 그 부위의 레이어만 보여 준다.
	// 부위 탭에서 추가하면 그 부위로 들어가므로 부위를 따로 고를 필요가 없다
	if (ImGui::BeginTabBar("##TypeTabs"))
	{
		if (ImGui::BeginTabItem("전체"))
		{
			m_eTypeTab = Engine::AVATAR_TYPE::END;
			ImGui::EndTabItem();
		}
		for (int32_t iType = 0; iType < static_cast<int32_t>(Engine::AVATAR_TYPE::END); ++iType)
		{
			const Engine::AVATAR_TYPE eType = static_cast<Engine::AVATAR_TYPE>(iType);
			const auto iCount = std::count_if(m_tData.vecAvatars.begin(), m_tData.vecAvatars.end(),
				[eType](const CHARACTER_AVATAR& tAvatar) { return tAvatar.eType == eType; });
			// ### 뒤가 탭의 ID라 개수가 바뀌어도 같은 탭으로 남는다
			const std::string strTypeName = Engine::EnumUtils::AVATAR_TYPE_Enum_To_String(eType);
			const std::string strLabel = strTypeName + " (" + std::to_string(iCount) + ")###" + strTypeName;
			if (ImGui::BeginTabItem(strLabel.c_str()))
			{
				m_eTypeTab = eType;
				ImGui::EndTabItem();
			}
		}
		ImGui::EndTabBar();
	}
	const bool bAllTab = Engine::AVATAR_TYPE::END == m_eTypeTab;

	// [전체] 탭에서는 부위를 먼저 고르고, 부위 탭에서는 바로 sprite.json을 고른다
	Engine::AVATAR_TYPE eAddType = Engine::AVATAR_TYPE::END;
	if (ImGui::Button("레이어 추가..."))
	{
		if (bAllTab)
			ImGui::OpenPopup("##AddAvatar");
		else
			eAddType = m_eTypeTab;
	}
	ImGui::SetItemTooltip("패커가 만든 sprite.json을 레이어로 더한다. 부위 탭에서는 그 부위로, [전체] 탭에서는 부위를 고른 뒤 더한다.\n"
		"한 부위가 여러 레이어면 같은 부위로 여러 번 추가한다");
	if (ImGui::BeginPopup("##AddAvatar"))
	{
		for (int32_t iType = 0; iType < static_cast<int32_t>(Engine::AVATAR_TYPE::END); ++iType)
		{
			if (ImGui::MenuItem(Engine::EnumUtils::AVATAR_TYPE_Enum_To_String(static_cast<Engine::AVATAR_TYPE>(iType)).c_str()))
				eAddType = static_cast<Engine::AVATAR_TYPE>(iType);
		}
		ImGui::EndPopup();
	}
	if (Engine::AVATAR_TYPE::END != eAddType)
	{
		const wstring wstrStart = m_tData.vecAvatars.empty() ? m_wstrJsonPath : m_tData.vecAvatars.back().wstrSpritePath;
		wstring wstrPicked;
		if (Pick_File(false, FILTER_SPRITE, L"sprite.json 고르기", wstrStart, wstrPicked))
			Add_Avatar(eAddType, wstrPicked);
	}
	ImGui::SameLine();
	ImGui::TextDisabled(bAllTab ? "위 줄부터 그린다 (아래 줄일수록 앞)" : "그리는 순서는 [전체] 탭에서 바꾼다");

	int32_t arrPivot[2] = { m_tData.iPivotX, m_tData.iPivotY };
	ImGui::SetNextItemWidth(ImGui::GetFontSize() * 10.f);
	if (ImGui::InputInt2("캐릭터 피벗", arrPivot))
	{
		m_tData.iPivotX = arrPivot[0];
		m_tData.iPivotY = arrPivot[1];
		Apply_AllPivotOffsets();
		m_bDirty = true;
	}
	ImGui::SetItemTooltip("캔버스 좌표. 이 점이 캐릭터 위치(Pos)에 온다. 모든 레이어를 자기 sprite.json의 피벗 대신 이 값으로 그린다.\n"
		"기본은 0,0. 발밑(지면에 닿는 점)이 되도록 직접 맞춘다");

	// 스킨 레이어(몸체)의 가장 앞 프레임에서 발끝을 재서 캐릭터 피벗으로 넣는다. 스킨이 여러 줄이면 맨 윗줄
	const auto iterSkin = std::find_if(m_tData.vecAvatars.begin(), m_tData.vecAvatars.end(),
		[](const CHARACTER_AVATAR& tAvatar) { return Engine::AVATAR_TYPE::Skin == tAvatar.eType; });
	ImGui::SameLine();
	ImGui::BeginDisabled(m_tData.vecAvatars.end() == iterSkin);
	if (ImGui::Button("스킨에서 자동 찾기"))
	{
		int32_t iPivotX = 0, iPivotY = 0;
		std::string strError;
		if (CSpritePacker::Find_FootPivotInSprite(iterSkin->wstrSpritePath, iPivotX, iPivotY, strError))
		{
			m_tData.iPivotX = iPivotX;
			m_tData.iPivotY = iPivotY;
			Apply_AllPivotOffsets();
			m_bDirty = true;
			m_strPivotMessage = To_Utf8(path(iterSkin->wstrSpritePath).filename()) + " 기준 " + std::to_string(iPivotX) + "," + std::to_string(iPivotY);
		}
		else
			m_strPivotMessage = "실패: " + strError;
	}
	ImGui::EndDisabled();
	ImGui::SetItemTooltip("Skin 부위 레이어의 가장 앞 프레임에서 맨 아래 불투명 픽셀 바로 아래(발끝)를 잰다. 가로는 캔버스 가운데.\n"
		"Skin 레이어가 있어야 한다. 발끝 기준이라 지면은 보통 2~3픽셀 위이니 필요하면 손으로 다듬는다");
	if (!m_strPivotMessage.empty())
	{
		ImGui::SameLine();
		ImGui::TextDisabled("%s", m_strPivotMessage.c_str());
	}

	int32_t iMaxFrameCount = 0;
	size_t iRemove = SIZE_MAX;
	size_t iMoveUp = SIZE_MAX;		// 이 줄을 바로 윗줄과 바꾼다
	if (!m_tData.vecAvatars.empty() && ImGui::BeginTable("##Avatars", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingFixedFit))
	{
		ImGui::TableSetupColumn("부위");
		ImGui::TableSetupColumn("순서");
		ImGui::TableSetupColumn("피벗");
		ImGui::TableSetupColumn("sprite.json", ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn("##Action");
		ImGui::TableHeadersRow();

		for (size_t i = 0; i < m_tData.vecAvatars.size(); ++i)
		{
			CHARACTER_AVATAR& tAvatar = m_tData.vecAvatars[i];
			const CAnimSpriteSet* pSet = m_vecSpriteSets[i];
			iMaxFrameCount = (std::max)(iMaxFrameCount, pSet->Get_FrameCount());
			if (!bAllTab && tAvatar.eType != m_eTypeTab)    // 부위 탭: 다른 부위는 줄만 숨긴다 (미리보기에는 그대로 그려진다)
				continue;

			ImGui::PushID(static_cast<int32_t>(i));
			ImGui::TableNextRow();

			ImGui::TableNextColumn();
			ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.f);
			if (ImGui::BeginCombo("##Type", Engine::EnumUtils::AVATAR_TYPE_Enum_To_String(tAvatar.eType).c_str()))
			{
				for (int32_t iType = 0; iType < static_cast<int32_t>(Engine::AVATAR_TYPE::END); ++iType)
				{
					const Engine::AVATAR_TYPE eType = static_cast<Engine::AVATAR_TYPE>(iType);
					if (ImGui::Selectable(Engine::EnumUtils::AVATAR_TYPE_Enum_To_String(eType).c_str(), eType == tAvatar.eType) && eType != tAvatar.eType)
					{
						tAvatar.eType = eType;
						m_bDirty = true;
					}
				}
				ImGui::EndCombo();
			}
			ImGui::SetItemTooltip("엔진 AVATAR_TYPE. 파일에는 이 이름 글자로 저장된다");

			ImGui::TableNextColumn();
			// 순서는 모든 부위가 섞인 한 줄 세우기라, 다른 부위가 안 보이는 부위 탭에서는 바꾸지 못하게 한다
			ImGui::BeginDisabled(!bAllTab || 0 == i);
			if (ImGui::SmallButton("위"))
				iMoveUp = i;
			ImGui::EndDisabled();
			ImGui::SameLine();
			ImGui::BeginDisabled(!bAllTab || i + 1 == m_tData.vecAvatars.size());
			if (ImGui::SmallButton("아래"))
				iMoveUp = i + 1;
			ImGui::EndDisabled();

			ImGui::TableNextColumn();
			// 화면에는 이 파츠가 쓰는 피벗(캐릭터 피벗 + 보정)을 보여 주고, 저장은 보정으로 한다.
			// 그래서 손대지 않은 파츠는 캐릭터 피벗을 따라가고, 고친 파츠만 그만큼 다르게 쓴다
			int32_t arrPartPivot[2] = { m_tData.iPivotX + tAvatar.iPivotOffsetX, m_tData.iPivotY + tAvatar.iPivotOffsetY };
			ImGui::SetNextItemWidth(ImGui::GetFontSize() * 7.f);
			if (ImGui::DragInt2("##PartPivot", arrPartPivot, 0.2f))
			{
				tAvatar.iPivotOffsetX = arrPartPivot[0] - m_tData.iPivotX;
				tAvatar.iPivotOffsetY = arrPartPivot[1] - m_tData.iPivotY;
				Apply_PivotOffset(i);
				m_bDirty = true;
			}
			ImGui::SetItemTooltip("이 파츠가 쓰는 피벗 (캔버스 픽셀). 기본은 캐릭터 피벗과 같다.\n"
				"드래그 또는 Ctrl+클릭으로 직접 입력. 바꾸면 캐릭터 피벗과의 차이가 저장된다");
			if (0 != tAvatar.iPivotOffsetX || 0 != tAvatar.iPivotOffsetY)
			{
				ImGui::SameLine();
				if (ImGui::SmallButton("기본"))
				{
					tAvatar.iPivotOffsetX = tAvatar.iPivotOffsetY = 0;
					Apply_PivotOffset(i);
					m_bDirty = true;
				}
				ImGui::SetItemTooltip("캐릭터 피벗으로 되돌린다 (지금 차이 %d, %d)", tAvatar.iPivotOffsetX, tAvatar.iPivotOffsetY);
			}

			ImGui::TableNextColumn();
			ImGui::TextUnformatted(To_Utf8(path(tAvatar.wstrSpritePath).filename()).c_str());
			ImGui::SetItemTooltip("%s", To_Utf8(path(tAvatar.wstrSpritePath)).c_str());
			// 이 레이어가 지금 못 그려지는 이유 (Scene에는 글자를 쓰지 않는다)
			if (!pSet->Is_Loaded())
				ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "읽지 못함: %s", m_vecLoadErrors[i].c_str());
			else if (pSet->Is_EmptyFrame(m_iPreviewFrame))
				ImGui::TextDisabled("%d프레임 (지금 번호는 빈 프레임)", pSet->Get_FrameCount());
			else if (m_iPreviewFrame >= pSet->Get_FrameCount())
				ImGui::TextDisabled("%d프레임 (지금 번호는 없음)", pSet->Get_FrameCount());
			else
				ImGui::TextDisabled("%d프레임", pSet->Get_FrameCount());
			// 패킹할 때 넣은 피벗이 캐릭터 피벗과 다르다 (그릴 때는 캐릭터 피벗으로 맞춰진다)
			if (pSet->Is_Loaded() && (pSet->Get_FilePivotX() != m_tData.iPivotX || pSet->Get_FilePivotY() != m_tData.iPivotY))
			{
				ImGui::SameLine();
				ImGui::TextDisabled("(파일 피벗 %d,%d)", pSet->Get_FilePivotX(), pSet->Get_FilePivotY());
			}

			ImGui::TableNextColumn();
			if (ImGui::SmallButton("다시 읽기"))	// 패커로 다시 뽑은 뒤
				Reload_SpriteSet(i);
			ImGui::SameLine();
			if (ImGui::SmallButton("삭제"))
				iRemove = i;

			ImGui::PopID();
		}
		ImGui::EndTable();
	}
	if (SIZE_MAX != iMoveUp)
		Swap_Avatars(iMoveUp - 1, iMoveUp);
	else if (SIZE_MAX != iRemove)
		Remove_Avatar(iRemove);

	// 미리보기 옵션 (저장하지 않는다)
	ImGui::SeparatorText("미리보기");
	m_iPreviewFrame = std::clamp(m_iPreviewFrame, 0, (std::max)(iMaxFrameCount - 1, 0));
	ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14.f);
	ImGui::SliderInt("프레임 번호", &m_iPreviewFrame, 0, (std::max)(iMaxFrameCount - 1, 0), "%d", ImGuiSliderFlags_AlwaysClamp);
	ImGui::SetItemTooltip("원작 프레임 번호. 모든 레이어를 같은 번호로 겹쳐 그린다");
	ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14.f);
	ImGui::SliderFloat("확대", &m_fZoom, MIN_ZOOM, MAX_ZOOM, "%.2fx", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
}

void CCharacterTool::Add_Avatar(Engine::AVATAR_TYPE eType, const wstring& wstrSpritePath)
{
	CHARACTER_AVATAR tAvatar;
	tAvatar.eType = eType;
	tAvatar.wstrSpritePath = wstrSpritePath;

	m_tData.vecAvatars.push_back(tAvatar);
	m_vecSpriteSets.push_back(CAnimSpriteSet::Create(m_pDevice, m_pContext));
	m_vecLoadErrors.emplace_back();
	Reload_SpriteSet(m_tData.vecAvatars.size() - 1);
	Apply_AllPivotOffsets();
	m_bDirty = true;
}

void CCharacterTool::Swap_Avatars(size_t iLeft, size_t iRight)
{
	std::swap(m_tData.vecAvatars[iLeft], m_tData.vecAvatars[iRight]);
	std::swap(m_vecSpriteSets[iLeft], m_vecSpriteSets[iRight]);
	std::swap(m_vecLoadErrors[iLeft], m_vecLoadErrors[iRight]);
	m_bDirty = true;
}

void CCharacterTool::Remove_Avatar(size_t iIndex)
{
	Safe_Release(m_vecSpriteSets[iIndex]);
	m_vecSpriteSets.erase(m_vecSpriteSets.begin() + iIndex);
	m_vecLoadErrors.erase(m_vecLoadErrors.begin() + iIndex);
	m_tData.vecAvatars.erase(m_tData.vecAvatars.begin() + iIndex);
	m_bDirty = true;
}

void CCharacterTool::Reload_SpriteSet(size_t iIndex)
{
	// 실패하면 기존 내용이 그대로 남는다 (CAnimSpriteSet::Load)
	m_vecLoadErrors[iIndex].clear();
	m_vecSpriteSets[iIndex]->Load(m_tData.vecAvatars[iIndex].wstrSpritePath, &m_vecLoadErrors[iIndex]);
	Apply_PivotOffset(iIndex);	// 새로 읽은 시트는 보정이 0이다
}

void CCharacterTool::Apply_PivotOffset(size_t iIndex)
{
	// 엔진은 (sprite.json 피벗 + 넘긴 값)을 피벗으로 본다. 그 합이 (캐릭터 피벗 + 레이어 보정)이 되게 넘긴다
	const CHARACTER_AVATAR& tAvatar = m_tData.vecAvatars[iIndex];
	CAnimSpriteSet* pSet = m_vecSpriteSets[iIndex];
	pSet->Set_PivotOffset(
		m_tData.iPivotX - pSet->Get_FilePivotX() + tAvatar.iPivotOffsetX,
		m_tData.iPivotY - pSet->Get_FilePivotY() + tAvatar.iPivotOffsetY);
}

void CCharacterTool::Apply_AllPivotOffsets()
{
	for (size_t i = 0; i < m_vecSpriteSets.size(); ++i)
		Apply_PivotOffset(i);
}

void CCharacterTool::Clear_SpriteSets()
{
	for (CAnimSpriteSet*& pSet : m_vecSpriteSets)
		Safe_Release(pSet);
	m_vecSpriteSets.clear();
	m_vecLoadErrors.clear();
}

void CCharacterTool::Free()
{
	__super::Free();

	Clear_SpriteSets();
	Safe_Release(m_pRenderer);
}
