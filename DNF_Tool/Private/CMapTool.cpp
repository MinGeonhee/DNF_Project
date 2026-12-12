#include "pch.h"
#include "CMapTool.h"
#include "CToolViewport.h"
#include "DirectXTex.h"	// LoadFromWICFile (CSpritePacker와 같은 방식)

#include <commdlg.h>	// GetOpenFileNameW

// SharedLib 타입은 Shared::를 붙여 쓴다 (엔진에도 같은 이름 타입이 있어 USING(Shared)를 하지 않는다, SHARED.md 1절)

USING(Tool)

namespace
{
	// 창 이름은 툴마다 달라야 한다 (TOOL.md 6절)
	constexpr const char*	WINDOW_SCENE	= "Scene##Map";
	constexpr const char*	WINDOW_PANEL	= "맵##Map";

	// 화면 맞춤 시 백버퍼 가장자리에 남기는 여백 (게임 픽셀)
	constexpr float			VIEW_MARGIN			= 50.f;
	// 휠 한 칸에 바뀌는 배율
	constexpr float			ZOOM_STEP			= 1.15f;
	// 칸이 화면에서 이보다 작으면 칸 테두리를 그리지 않는다 (게임 픽셀. 선이 칸을 덮어 색이 안 보인다)
	constexpr float			MIN_CELL_FOR_LINES	= 4.f;
	// 붓 크기 한도 (작업서 3단계: 1·2·3칸)
	constexpr int32			MAX_BRUSH_SIZE		= 3;
	// 스폰 점 반지름, 클릭으로 고를 수 있는 거리 (화면 픽셀. 배율과 무관하게 같은 크기)
	constexpr float			SPAWN_DOT_RADIUS	= 6.f;
	constexpr float			SPAWN_PICK_RADIUS	= 10.f;
	// 스폰·origin을 끌 때 맞추는 단위 (월드 픽셀). 마우스 좌표의 자잘한 소수가 파일에 남지 않게
	constexpr float			DRAG_SNAP			= 1.f;

	// 색은 Simulation 탭과 같게 둔다 (tool-map.md 1단계)
	// 칸 채우기 색의 RGB. 알파는 보기 설정(m_fCellOpacity)으로 정한다 (배경이 비쳐 보이게)
	constexpr ImU32			COLOR_CELL_WALKABLE	= IM_COL32(70, 78, 92, 255);
	constexpr ImU32			COLOR_CELL_BLOCKED	= IM_COL32(150, 70, 60, 255);
	constexpr ImU32			COLOR_CELL_LINE		= IM_COL32(255, 255, 255, 28);
	constexpr ImU32			COLOR_CELL_HOVER	= IM_COL32(255, 230, 90, 160);
	constexpr ImU32			COLOR_AXIS_X		= IM_COL32(230, 90, 90, 255);
	constexpr ImU32			COLOR_AXIS_Y		= IM_COL32(90, 200, 90, 255);
	constexpr ImU32			COLOR_BACKGROUND_EDGE	= IM_COL32(255, 255, 255, 60);	// 배경 이미지 테두리
	constexpr ImU32			COLOR_SPAWN_OK		= IM_COL32(90, 220, 120, 255);
	constexpr ImU32			COLOR_SPAWN_BAD		= IM_COL32(255, 80, 80, 255);	// 막힌 칸·격자 밖·빈 ID (저장 실패 예정)
	constexpr ImU32			COLOR_SPAWN_SELECT	= IM_COL32(255, 255, 255, 255);
	constexpr ImU32			COLOR_SPAWN_OUTLINE	= IM_COL32(0, 0, 0, 200);
	constexpr ImU32			COLOR_ERROR_TEXT	= IM_COL32(255, 110, 110, 255);

	constexpr const wchar_t*	FILTER_IMAGE	= L"PNG (*.png)\0*.png\0모든 파일\0*.*\0";
	constexpr const wchar_t*	FILTER_MAP		= L"Map (*.map.json)\0*.map.json\0JSON (*.json)\0*.json\0";
	// 맵 파일 자리 (작업 폴더 DNF_Tool/Default 기준. Data/ 아래 기존 구조를 따름, tool-map.md "가정·범위")
	constexpr const wchar_t*	DEFAULT_MAP_DIR	= L"../../Data/Map";

	constexpr const char*	POPUP_DISCARD	= "저장하지 않은 변경##Map";

	// ImU32 색의 알파만 바꾼다 (0 ~ 1)
	ImU32 With_Alpha(ImU32 iColor, float fAlpha)
	{
		const ImU32 iAlpha = static_cast<ImU32>(std::clamp(fAlpha, 0.f, 1.f) * 255.f + 0.5f);
		return (iColor & ~IM_COL32_A_MASK) | (iAlpha << IM_COL32_A_SHIFT);
	}

	bool Is_PaintTool(MAP_EDIT_TOOL eTool)
	{
		return MAP_EDIT_TOOL::BRUSH == eTool || MAP_EDIT_TOOL::RECT == eTool || MAP_EDIT_TOOL::FILL == eTool;
	}

	Shared::VEC2 Snap_World(const Shared::VEC2& vPos)
	{
		return Shared::VEC2{ std::round(vPos.fX / DRAG_SNAP) * DRAG_SNAP, std::round(vPos.fY / DRAG_SNAP) * DRAG_SNAP };
	}

	// 화면 표시용 (ImGui는 UTF-8)
	std::string To_Utf8(const path& tPath)
	{
		const std::u8string strUtf8 = tPath.u8string();
		return std::string(strUtf8.begin(), strUtf8.end());
	}

	// 파일 고르기 창. 취소하면 false. bSave면 저장할 이름을 받는다 (덮어쓰기 확인 포함).
	// StartFolder가 비어 있으면 창의 기본 폴더. OFN_NOCHANGEDIR: 이 플래그가 없으면 작업 폴더가 바뀌어
	// 상대 경로(셰이더 "../Bin/..." 등)가 깨진다 (TOOL.md 6절)
	bool Pick_File(bool bSave, const wchar_t* pFilter, const wchar_t* pTitle, const path& StartFolder, path& OutPath)
	{
		wchar_t szFile[MAX_PATH]{};
		const wstring wstrStartFolder = StartFolder.wstring();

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

		OutPath = szFile;
		return true;
	}

	// 파일을 고를 때 처음 보여 줄 폴더: 이전 파일이 있으면 그 폴더, 없으면 Data/Map (없으면 Data)
	path Get_MapStartFolder(const path& PrevFile)
	{
		std::error_code tError;
		if (!PrevFile.empty())
			return PrevFile.parent_path();
		const path MapFolder = absolute(path(DEFAULT_MAP_DIR), tError).lexically_normal();
		if (!tError && exists(MapFolder, tError))
			return MapFolder;
		return absolute(MapFolder.parent_path(), tError);
	}

	// 고른 이름 끝을 .map.json으로 맞춘다 ("boss" → "boss.map.json", "boss.json" → "boss.map.json")
	path Ensure_MapExtension(path MapPath)
	{
		const std::wstring wstrName = MapPath.filename().wstring();
		constexpr std::wstring_view MAP_EXT = L".map.json";
		if (wstrName.size() >= MAP_EXT.size() && 0 == _wcsicmp(wstrName.c_str() + wstrName.size() - MAP_EXT.size(), MAP_EXT.data()))
			return MapPath;
		if (MapPath.extension() == L".json")
			MapPath.replace_extension();
		MapPath += MAP_EXT;
		return MapPath;
	}

	// PNG → GPU 텍스처 (RGBA8, sRGB 변환 없이 바이트 그대로. CSpritePacker·CPackTool과 같은 방식).
	// 성공하면 SRV와 이미지 크기를 채우고 true. 실패하면 strOutError에 이유
	bool Load_ImageTexture(ID3D11Device* pDevice, const path& ImagePath,
						   ComPtr<ID3D11ShaderResourceView>& pOutSRV, int32& iOutWidth, int32& iOutHeight, std::string& strOutError)
	{
		DirectX::ScratchImage tLoaded;
		if (FAILED(DirectX::LoadFromWICFile(ImagePath.c_str(), DirectX::WIC_FLAGS_FORCE_RGB | DirectX::WIC_FLAGS_IGNORE_SRGB, nullptr, tLoaded)))
		{
			strOutError = "이미지를 읽을 수 없음: " + To_Utf8(ImagePath);
			return false;
		}

		const DirectX::Image* pImage = tLoaded.GetImage(0, 0, 0);
		DirectX::ScratchImage tConverted;
		if (DXGI_FORMAT_R8G8B8A8_UNORM != pImage->format)
		{
			if (FAILED(DirectX::Convert(*pImage, DXGI_FORMAT_R8G8B8A8_UNORM, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, tConverted)))
			{
				strOutError = "이미지 형식을 바꿀 수 없음: " + To_Utf8(ImagePath);
				return false;
			}
			pImage = tConverted.GetImage(0, 0, 0);
		}

		// D3D11 2D 텍스처 한 변 최대 16384 (D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION)
		if (pImage->width > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION || pImage->height > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION)
		{
			strOutError = std::format("이미지가 너무 큼: {} × {} (한 변 최대 {})", pImage->width, pImage->height, D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION);
			return false;
		}

		D3D11_TEXTURE2D_DESC tDesc{};
		tDesc.Width = static_cast<UINT>(pImage->width);
		tDesc.Height = static_cast<UINT>(pImage->height);
		tDesc.MipLevels = 1;
		tDesc.ArraySize = 1;
		tDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		tDesc.SampleDesc.Count = 1;
		tDesc.Usage = D3D11_USAGE_IMMUTABLE;
		tDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

		D3D11_SUBRESOURCE_DATA tPixels{};
		tPixels.pSysMem = pImage->pixels;
		tPixels.SysMemPitch = static_cast<UINT>(pImage->rowPitch);

		ComPtr<ID3D11Texture2D> pTexture;
		ComPtr<ID3D11ShaderResourceView> pSRV;
		if (FAILED(pDevice->CreateTexture2D(&tDesc, &tPixels, pTexture.GetAddressOf())) ||
			FAILED(pDevice->CreateShaderResourceView(pTexture.Get(), nullptr, pSRV.GetAddressOf())))
		{
			strOutError = "텍스처를 만들 수 없음";
			return false;
		}

		pOutSRV = pSRV;
		iOutWidth = static_cast<int32>(pImage->width);
		iOutHeight = static_cast<int32>(pImage->height);
		return true;
	}
}

HRESULT CMapTool::Initialize(const CToolContext& tContext)
{
	// PNG 읽기(WIC)는 COM이 필요하다 (TOOL.md 6절: 엔진·툴 어디에도 COM 초기화가 없다).
	// 이미 다른 모드로 초기화돼 있으면(RPC_E_CHANGED_MODE) 그대로 쓰고, 이 툴이 올린 몫이 없으니 내리지 않는다 (CPackTool과 같음)
	const HRESULT hResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
	m_bComInitialized = SUCCEEDED(hResult);
	if (FAILED(hResult) && RPC_E_CHANGED_MODE != hResult)
		return E_FAIL;

	m_pViewport = tContext.pViewport;
	NULLPTR_RETURN_EFAIL(m_pViewport);
	m_pDevice = tContext.pDevice;
	NULLPTR_RETURN_EFAIL(m_pDevice);

	return S_OK;
}

void CMapTool::Free()
{
	__super::Free();

	m_pBackgroundSRV.Reset();
	if (m_bComInitialized)
		CoUninitialize();
}

void CMapTool::Open_Background()
{
	path ImagePath;
	const path& PrevImage = m_tState.Get_Background().Path;
	if (!Pick_File(false, FILTER_IMAGE, L"배경 이미지 열기", PrevImage.empty() ? path() : PrevImage.parent_path(), ImagePath))
		return;	// 취소

	ComPtr<ID3D11ShaderResourceView> pSRV;
	MAP_BACKGROUND tBackground = m_tState.Get_Background();	// 위치·불투명도는 이전 값을 이어 쓴다
	if (!Load_ImageTexture(m_pDevice.Get(), ImagePath, pSRV, tBackground.iWidth, tBackground.iHeight, m_strBackgroundError))
		return;

	// 처음 여는 배경은 격자 origin에 맞춰 놓는다 (보스방 이미지 왼쪽 위 = 격자 왼쪽 위로 시작)
	if (!tBackground.Has_Image())
		tBackground.vPos = m_tState.Get_Document().vOrigin;
	tBackground.Path = ImagePath;

	m_pBackgroundSRV = pSRV;
	m_strBackgroundError.clear();
	m_tState.Set_Background(tBackground);
}

void CMapTool::Reload_BackgroundTexture()
{
	m_pBackgroundSRV.Reset();
	m_strBackgroundError.clear();

	const MAP_BACKGROUND& tBackground = m_tState.Get_Background();
	if (!tBackground.Has_Image())
		return;

	// 실패해도 배경 정보(경로·위치)는 지우지 않는다: 다시 저장해도 배경 정보 파일이 그대로 남게. 그림만 안 보인다
	ComPtr<ID3D11ShaderResourceView> pSRV;
	int32 iWidth = 0, iHeight = 0;
	if (!Load_ImageTexture(m_pDevice.Get(), tBackground.Path, pSRV, iWidth, iHeight, m_strBackgroundError))
		return;

	m_pBackgroundSRV = pSRV;
	m_tState.Apply_BackgroundImageSize(iWidth, iHeight);
}

void CMapTool::Request_FileAction(MAP_FILE_ACTION eAction)
{
	if (m_tState.Has_UnsavedChanges())
		m_ePendingAction = eAction;		// Draw_FilePanel이 확인 창을 띄운다
	else
		Execute_FileAction(eAction);
}

void CMapTool::Execute_FileAction(MAP_FILE_ACTION eAction)
{
	m_tInput = MAP_EDIT_INPUT{};
	m_iSelectedSpawn = -1;

	switch (eAction)
	{
	case MAP_FILE_ACTION::NEW:
		m_tState.Create_NewMap(m_tNewMapDesc);
		Fit_ViewToGrid();
		Set_FileMessage(std::string(), false);
		break;

	case MAP_FILE_ACTION::OPEN:
	{
		path MapPath;
		if (!Pick_File(false, FILTER_MAP, L"맵 열기", Get_MapStartFolder(m_tState.Get_MapPath()), MapPath))
			return;

		std::string strError, strWarning;
		if (!m_tState.Open_Map(MapPath, strError, strWarning))
		{
			Set_FileMessage("열기 실패: " + strError, true);	// 지금 문서는 그대로
			return;
		}
		Reload_BackgroundTexture();
		Fit_ViewToGrid();
		Set_FileMessage(strWarning.empty() ? "열었음" : strWarning, !strWarning.empty());
		break;
	}

	case MAP_FILE_ACTION::NONE:
		break;
	}
}

bool CMapTool::Save_Map(bool bSaveAs)
{
	path MapPath = m_tState.Get_MapPath();
	if (bSaveAs || MapPath.empty())
	{
		if (!Pick_File(true, FILTER_MAP, L"맵 저장", Get_MapStartFolder(MapPath), MapPath))
			return false;
		// 이름 끝을 맞춘다. 바뀐 이름이 이미 있으면 창의 덮어쓰기 확인을 거치지 않았으므로 한 번 더 묻지 않고 실패로 둔다
		const path FixedPath = Ensure_MapExtension(MapPath);
		std::error_code tError;
		if (FixedPath != MapPath && exists(FixedPath, tError))
		{
			Set_FileMessage("같은 이름의 파일이 있음: " + To_Utf8(FixedPath.filename()) + " (그 파일을 직접 골라 덮어쓰기)", true);
			return false;
		}
		MapPath = FixedPath;
	}

	std::string strError, strWarning;
	if (!m_tState.Save_Map(MapPath, strError, strWarning))
	{
		Set_FileMessage("저장 실패: " + strError, true);
		return false;
	}
	Set_FileMessage(strWarning.empty() ? "저장됨: " + To_Utf8(MapPath.filename()) : strWarning, !strWarning.empty());
	return true;
}

void CMapTool::Set_FileMessage(const std::string& strMessage, bool bError)
{
	m_strFileMessage = strMessage;
	m_bFileMessageError = bError;
}

void CMapTool::Fit_ViewToGrid()
{
	m_tView = MAP_VIEW{};

	const std::optional<Shared::CTileGrid>& optGrid = m_tState.Get_PreviewGrid();
	if (!optGrid.has_value())
		return;

	// 격자 전체가 여백 안에 들어오는 가장 큰 배율로, 가운데 정렬한다
	const Shared::VEC2 vOrigin = optGrid->Get_Origin();
	const float fWorldWidth = optGrid->Get_Width() * optGrid->Get_TileSize();
	const float fWorldHeight = optGrid->Get_Height() * optGrid->Get_TileSize();
	const float fScaleX = (static_cast<float>(TOOL_WINCX) - VIEW_MARGIN * 2.f) / fWorldWidth;
	const float fScaleY = (static_cast<float>(TOOL_WINCY) - VIEW_MARGIN * 2.f) / fWorldHeight;
	m_tView.fScale = std::clamp((std::min)(fScaleX, fScaleY), MAP_VIEW::MIN_SCALE, MAP_VIEW::MAX_SCALE);
	m_tView.vOffset.x = floorf((static_cast<float>(TOOL_WINCX) - fWorldWidth * m_tView.fScale) * 0.5f) - vOrigin.fX * m_tView.fScale;
	m_tView.vOffset.y = floorf((static_cast<float>(TOOL_WINCY) - fWorldHeight * m_tView.fScale) * 0.5f) - vOrigin.fY * m_tView.fScale;
}

ImVec2 CMapTool::World_To_Screen(const Shared::VEC2& vWorld) const
{
	ImVec2 vScreen{};
	m_pViewport->Game_To_Screen(m_tView.World_To_Game(vWorld), &vScreen);
	return vScreen;
}

void CMapTool::Draw_Windows()
{
	Validate_Selection();	// 지난 프레임 뒤 되돌리기 등으로 스폰이 줄었을 수 있다
	Handle_Shortcuts();
	Validate_Selection();

	m_pViewport->Draw_Window(WINDOW_SCENE);

	// 마우스는 Scene 이미지 영역이 정해진 뒤(Draw_Window 다음)에 구한다.
	// 보기 조작으로 배율이 바뀌면 월드 좌표를 다시 구해야 하므로, 조작을 먼저 하고 월드 좌표는 그 뒤에 구한다
	MAP_MOUSE tMouse{};
	tMouse.bInScene = m_pViewport->Get_MouseInGame(&tMouse.vGame);

	Handle_ViewInput(tMouse);
	if (tMouse.bInScene)
		tMouse.vWorld = m_tView.Game_To_World(tMouse.vGame);
	Handle_EditInput(tMouse);	// 칸·스폰 위치는 월드 좌표로 구하므로 보기 조작 뒤

	Draw_SceneOverlay(tMouse);
	Draw_PanelWindow(tMouse);
}

void CMapTool::Validate_Selection()
{
	if (m_iSelectedSpawn >= static_cast<int32>(m_tState.Get_Document().vecSpawns.size()))
		m_iSelectedSpawn = -1;
	if (m_tInput.iSpawn >= static_cast<int32>(m_tState.Get_Document().vecSpawns.size()))
		m_tInput.iSpawn = -1;
}

int32 CMapTool::Pick_Spawn(const MAP_MOUSE& tMouse) const
{
	if (!tMouse.bInScene)
		return -1;

	ImVec2 vMouse{};
	if (!m_pViewport->Game_To_Screen(tMouse.vGame, &vMouse))
		return -1;

	// 겹쳐 있으면 나중에 그린(위에 보이는) 스폰을 고르도록 뒤에서부터, 가장 가까운 것
	const std::vector<Shared::SPAWN_POINT>& vecSpawns = m_tState.Get_Document().vecSpawns;
	int32 iPicked = -1;
	float fBestDistSq = SPAWN_PICK_RADIUS * SPAWN_PICK_RADIUS;
	for (int32 i = static_cast<int32>(vecSpawns.size()) - 1; i >= 0; --i)
	{
		const ImVec2 vSpawn = World_To_Screen(vecSpawns[static_cast<size_t>(i)].vPos);
		const float fDistSq = (vSpawn.x - vMouse.x) * (vSpawn.x - vMouse.x) + (vSpawn.y - vMouse.y) * (vSpawn.y - vMouse.y);
		if (fDistSq <= fBestDistSq)
		{
			fBestDistSq = fDistSq;
			iPicked = i;
		}
	}
	return iPicked;
}

void CMapTool::Handle_EditInput(const MAP_MOUSE& tMouse)
{
	const std::optional<Shared::CTileGrid>& optGrid = m_tState.Get_PreviewGrid();
	if (!optGrid.has_value())
	{
		m_tInput = MAP_EDIT_INPUT{};
		return;
	}

	// 시작: Scene 이미지 위에서 누를 때만 (패널에서 시작한 드래그가 넘어오지 않게). 팬 중이면 시작하지 않는다
	const bool bOverScene = m_pViewport->Is_Hovered() && tMouse.bInScene;
	if (!m_tInput.bActive && bOverScene && !m_bPanning)
	{
		if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
			Begin_EditInput(tMouse, ImGuiMouseButton_Left);
		else if (ImGui::IsMouseClicked(ImGuiMouseButton_Right) && Is_PaintTool(m_eTool))	// 오른쪽 버튼은 칠하기만
			Begin_EditInput(tMouse, ImGuiMouseButton_Right);
		return;
	}

	if (!m_tInput.bActive)
		return;

	// 진행: 이미지 밖으로 나가면 마지막 위치에서 멈춰 있다가 돌아오면 이어서 한다
	if (tMouse.bInScene)
	{
		switch (m_eTool)
		{
		case MAP_EDIT_TOOL::BRUSH:
		case MAP_EDIT_TOOL::RECT:
		case MAP_EDIT_TOOL::FILL:
		{
			const Shared::CELL_COORD tCell = optGrid->Get_Cell(tMouse.vWorld);
			const bool bMoved = tCell.iX != m_tInput.tLastCell.iX || tCell.iY != m_tInput.tLastCell.iY;
			if (bMoved && MAP_EDIT_TOOL::BRUSH == m_eTool)
				m_tState.Paint_Line(m_tInput.tLastCell, tCell, m_iBrushSize, m_tInput.bWalkable);	// 건너뛴 칸까지 잇는다
			m_tInput.tLastCell = tCell;
			break;
		}
		case MAP_EDIT_TOOL::SPAWN:
		case MAP_EDIT_TOOL::ORIGIN:
		{
			// 누른 곳에서 움직인 만큼 (끄는 동안 격자가 움직여도 마우스 월드 좌표는 보기 기준이라 흔들리지 않는다)
			const Shared::VEC2 vNew = Snap_World(Shared::VEC2{ m_tInput.vStartValue.fX + tMouse.vWorld.fX - m_tInput.vStartMouse.fX,
															   m_tInput.vStartValue.fY + tMouse.vWorld.fY - m_tInput.vStartMouse.fY });
			if (MAP_EDIT_TOOL::ORIGIN == m_eTool)
				m_tState.Set_Origin(vNew, true);
			else if (m_tInput.iSpawn >= 0)
				m_tState.Move_Spawn(m_tInput.iSpawn, vNew, true);
			break;
		}
		}
	}

	// 끝: 누른 버튼을 뗐다
	if (!ImGui::IsMouseDown(m_tInput.iButton))
	{
		if (MAP_EDIT_TOOL::RECT == m_eTool)
			m_tState.Fill_Rect(m_tInput.tStartCell, m_tInput.tLastCell, m_tInput.bWalkable);
		m_tState.End_Merge();		// 누름~뗌 = 되돌리기 한 단계
		m_tInput = MAP_EDIT_INPUT{};
	}
}

void CMapTool::Begin_EditInput(const MAP_MOUSE& tMouse, ImGuiMouseButton iButton)
{
	const Shared::CTileGrid& tGrid = *m_tState.Get_PreviewGrid();
	const Shared::CELL_COORD tCell = tGrid.Get_Cell(tMouse.vWorld);

	m_tInput = MAP_EDIT_INPUT{};
	m_tInput.bActive = true;
	m_tInput.iButton = iButton;
	m_tInput.bWalkable = ImGuiMouseButton_Right == iButton;	// 왼쪽 = 막힘, 오른쪽 = 이동 가능
	m_tInput.tStartCell = tCell;
	m_tInput.tLastCell = tCell;
	m_tInput.vStartMouse = tMouse.vWorld;

	switch (m_eTool)
	{
	case MAP_EDIT_TOOL::BRUSH:
		m_tState.Paint_Line(tCell, tCell, m_iBrushSize, m_tInput.bWalkable);
		break;
	case MAP_EDIT_TOOL::FILL:
		m_tState.Flood_Fill(tCell, m_tInput.bWalkable);
		break;
	case MAP_EDIT_TOOL::RECT:
		break;	// 뗄 때 채운다
	case MAP_EDIT_TOOL::SPAWN:
	{
		// 스폰 위를 눌렀으면 선택해 끌고, 빈 곳이면 그 자리에 추가한다 (추가한 것도 이어서 끌 수 있다)
		int32 iSpawn = Pick_Spawn(tMouse);
		if (iSpawn < 0)
			iSpawn = m_tState.Add_Spawn(Snap_World(tMouse.vWorld));
		m_iSelectedSpawn = iSpawn;
		m_tInput.iSpawn = iSpawn;
		if (iSpawn >= 0)
			m_tInput.vStartValue = m_tState.Get_Document().vecSpawns[static_cast<size_t>(iSpawn)].vPos;
		break;
	}
	case MAP_EDIT_TOOL::ORIGIN:
		m_tInput.vStartValue = m_tState.Get_Document().vOrigin;
		break;
	}
}

void CMapTool::Handle_Shortcuts()
{
	// 글자 입력 중이면 입력칸 자체의 Ctrl+Z(글자 되돌리기)·Delete를 쓰게 둔다 (TOOL.md 3절, CAnimTool과 같음)
	const ImGuiIO& tIO = ImGui::GetIO();
	if (tIO.WantTextInput)
		return;
	// 다른 창(셸 메뉴 등)에 포커스가 있으면 받지 않는다. 패널 버튼을 누른 뒤에도 되돌릴 수 있게 패널 포커스도 받는다
	if (!m_pViewport->Is_Focused() && !m_bPanelFocused)
		return;
	// 누른 채로 편집하는 도중에는 받지 않는다 (되돌리면 이어지는 수정이 새 단계로 쪼개진다)
	if (m_tInput.bActive)
		return;

	if (tIO.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z, false))
	{
		if (tIO.KeyShift)
			m_tState.Redo();
		else
			m_tState.Undo();
	}
	else if (tIO.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y, false))
		m_tState.Redo();
	else if (tIO.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S, false) && m_tState.Get_Document().Has_Map())
		Save_Map(false);	// 경로가 없으면 다른 이름으로 저장 창
	else if (m_iSelectedSpawn >= 0 && ImGui::IsKeyPressed(ImGuiKey_Delete, false))
	{
		m_tState.Remove_Spawn(m_iSelectedSpawn);
		m_iSelectedSpawn = -1;
	}
}
void CMapTool::Handle_ViewInput(const MAP_MOUSE& tMouse)
{
	const bool bOverScene = m_pViewport->Is_Hovered() && tMouse.bInScene;

	// 팬: 누르기 시작한 곳이 Scene 이미지 위일 때만 받는다 (패널에서 시작한 드래그가 넘어오지 않게)
	if (bOverScene && ImGui::IsMouseClicked(ImGuiMouseButton_Middle))
	{
		m_bPanning = true;
		m_vPanLastGame = tMouse.vGame;
	}
	if (m_bPanning)
	{
		if (!ImGui::IsMouseDown(ImGuiMouseButton_Middle))
		{
			m_bPanning = false;
		}
		else if (tMouse.bInScene)	// 드래그 중 이미지 밖으로 나가면 멈춰 있다가 돌아오면 이어서 민다
		{
			// 게임 픽셀은 보기와 무관한 화면 좌표라, 지난 프레임과의 차이만큼 그대로 민다
			m_tView.Pan(XMFLOAT2(tMouse.vGame.x - m_vPanLastGame.x, tMouse.vGame.y - m_vPanLastGame.y));
			m_vPanLastGame = tMouse.vGame;
		}
	}

	// 줌: 마우스 아래 지점을 기준으로
	const float fWheel = ImGui::GetIO().MouseWheel;
	if (bOverScene && 0.f != fWheel)
		m_tView.Zoom_At(tMouse.vGame, powf(ZOOM_STEP, fWheel));
}

void CMapTool::Draw_SceneOverlay(const MAP_MOUSE& tMouse) const
{
	// 같은 이름으로 Begin하면 ImGui는 이미 그린 창에 이어서 그린다
	if (ImGui::Begin(WINDOW_SCENE))
	{
		ImVec2 vImageMin{}, vImageMax{};
		if (m_pViewport->Game_To_Screen(XMFLOAT2(0.f, 0.f), &vImageMin)
			&& m_pViewport->Game_To_Screen(XMFLOAT2(static_cast<float>(TOOL_WINCX), static_cast<float>(TOOL_WINCY)), &vImageMax))
		{
			ImDrawList* pDrawList = ImGui::GetWindowDrawList();
			pDrawList->PushClipRect(vImageMin, vImageMax, true);	// 이미지 밖(레터박스)으로 나가지 않게
			Draw_Background(pDrawList);		// 격자 아래에 깐다
			Draw_Grid(pDrawList, tMouse);
			Draw_Spawns(pDrawList);			// 격자 위에
			pDrawList->PopClipRect();
		}
	}
	ImGui::End();
}

void CMapTool::Draw_Background(ImDrawList* pDrawList) const
{
	const MAP_BACKGROUND& tBackground = m_tState.Get_Background();
	if (!tBackground.Has_Image() || nullptr == m_pBackgroundSRV)
		return;

	// 이미지 1픽셀 = 월드 1픽셀. 네 모서리를 격자와 같은 변환(World_To_Screen)으로 놓아 팬·줌에 함께 움직인다
	const Shared::VEC2 vMax{ tBackground.vPos.fX + static_cast<float>(tBackground.iWidth),
							 tBackground.vPos.fY + static_cast<float>(tBackground.iHeight) };
	const ImVec2 vScreenMin = World_To_Screen(tBackground.vPos);
	const ImVec2 vScreenMax = World_To_Screen(vMax);
	pDrawList->AddImage(ImTextureRef(reinterpret_cast<ImTextureID>(m_pBackgroundSRV.Get())), vScreenMin, vScreenMax,
						ImVec2(0.f, 0.f), ImVec2(1.f, 1.f), With_Alpha(IM_COL32_WHITE, tBackground.fOpacity));
	pDrawList->AddRect(vScreenMin, vScreenMax, COLOR_BACKGROUND_EDGE);
}

void CMapTool::Draw_Grid(ImDrawList* pDrawList, const MAP_MOUSE& tMouse) const
{
	const std::optional<Shared::CTileGrid>& optGrid = m_tState.Get_PreviewGrid();
	if (!optGrid.has_value())
		return;

	// 칸: 막힘 여부·영역 모두 CTileGrid에 묻는다 (툴이 직접 계산하지 않는다)
	const bool bDrawLines = optGrid->Get_TileSize() * m_tView.fScale >= MIN_CELL_FOR_LINES;
	const ImU32 iWalkableColor = With_Alpha(COLOR_CELL_WALKABLE, m_fCellOpacity);
	const ImU32 iBlockedColor = With_Alpha(COLOR_CELL_BLOCKED, m_fCellOpacity);
	for (int32 y = 0; y < optGrid->Get_Height(); ++y)
	{
		for (int32 x = 0; x < optGrid->Get_Width(); ++x)
		{
			const Shared::CELL_COORD tCell{ x, y };
			const Shared::AABB2 tBox = optGrid->Get_CellBox(tCell);
			const ImVec2 vMin = World_To_Screen(tBox.vMin);
			const ImVec2 vMax = World_To_Screen(tBox.vMax);
			pDrawList->AddRectFilled(vMin, vMax, optGrid->Is_Blocked(tCell) ? iBlockedColor : iWalkableColor);
			if (bDrawLines)
				pDrawList->AddRect(vMin, vMax, COLOR_CELL_LINE);
		}
	}

	Draw_PaintPreview(pDrawList, tMouse);

	// 0번 칸(왼쪽 위)의 축: +x 오른쪽, +y 아래(깊이)
	const Shared::VEC2 vGridOrigin = optGrid->Get_Origin();
	const float fAxisLength = optGrid->Get_TileSize() * 2.f;
	const ImVec2 vOrigin = World_To_Screen(vGridOrigin);
	const ImVec2 vAxisX = World_To_Screen(Shared::VEC2{ vGridOrigin.fX + fAxisLength, vGridOrigin.fY });
	const ImVec2 vAxisY = World_To_Screen(Shared::VEC2{ vGridOrigin.fX, vGridOrigin.fY + fAxisLength });
	pDrawList->AddLine(vOrigin, vAxisX, COLOR_AXIS_X, 2.f);
	pDrawList->AddLine(vOrigin, vAxisY, COLOR_AXIS_Y, 2.f);
	pDrawList->AddText(ImVec2(vAxisX.x + 3.f, vAxisX.y - 7.f), COLOR_AXIS_X, "+x");
	pDrawList->AddText(ImVec2(vAxisY.x + 3.f, vAxisY.y), COLOR_AXIS_Y, "+y");
}

Shared::AABB2 CMapTool::Get_CellRangeBox(const Shared::CELL_COORD& tCornerA, const Shared::CELL_COORD& tCornerB) const
{
	const Shared::CTileGrid& tGrid = *m_tState.Get_PreviewGrid();
	const Shared::CELL_COORD tMin{ (std::min)(tCornerA.iX, tCornerB.iX), (std::min)(tCornerA.iY, tCornerB.iY) };
	const Shared::CELL_COORD tMax{ (std::max)(tCornerA.iX, tCornerB.iX), (std::max)(tCornerA.iY, tCornerB.iY) };
	return Shared::AABB2{ tGrid.Get_CellBox(tMin).vMin, tGrid.Get_CellBox(tMax).vMax };
}

void CMapTool::Draw_PaintPreview(ImDrawList* pDrawList, const MAP_MOUSE& tMouse) const
{
	const std::optional<Shared::CTileGrid>& optGrid = m_tState.Get_PreviewGrid();

	// 사각 드래그 중: 채울 영역 (격자 밖 부분도 그대로 보여 준다. 채울 때 상태가 격자 안으로 자른다)
	if (m_tInput.bActive && MAP_EDIT_TOOL::RECT == m_eTool)
	{
		const Shared::AABB2 tBox = Get_CellRangeBox(m_tInput.tStartCell, m_tInput.tLastCell);
		const ImVec2 vMin = World_To_Screen(tBox.vMin);
		const ImVec2 vMax = World_To_Screen(tBox.vMax);
		pDrawList->AddRectFilled(vMin, vMax, With_Alpha(m_tInput.bWalkable ? COLOR_CELL_WALKABLE : COLOR_CELL_BLOCKED, 0.8f));
		pDrawList->AddRect(vMin, vMax, COLOR_CELL_HOVER, 0.f, 0, 2.f);
		return;
	}

	// 스폰·origin 도구는 칸 단위로 고치지 않으므로 칸 테두리를 보여 주지 않는다
	if (!tMouse.bInScene || !Is_PaintTool(m_eTool))
		return;

	// 마우스 아래 칸 (격자 밖이어도 칸 테두리를 보여 준다). 붓이면 붓 크기만큼 (CMapState::Paint_Line과 같은 범위)
	const Shared::CELL_COORD tCell = optGrid->Get_Cell(tMouse.vWorld);
	Shared::CELL_COORD tStart = tCell;
	Shared::CELL_COORD tEnd = tCell;
	if (MAP_EDIT_TOOL::BRUSH == m_eTool)
	{
		tStart = Shared::CELL_COORD{ tCell.iX - (m_iBrushSize - 1) / 2, tCell.iY - (m_iBrushSize - 1) / 2 };
		tEnd = Shared::CELL_COORD{ tStart.iX + m_iBrushSize - 1, tStart.iY + m_iBrushSize - 1 };
	}
	const Shared::AABB2 tBox = Get_CellRangeBox(tStart, tEnd);
	pDrawList->AddRect(World_To_Screen(tBox.vMin), World_To_Screen(tBox.vMax), COLOR_CELL_HOVER, 0.f, 0, 2.f);
}

bool CMapTool::Is_SpawnValid(const Shared::SPAWN_POINT& tSpawn) const
{
	// Parse_Map의 스폰 검증과 같은 두 조건 (SHARED.md 5절). 최종 판정은 저장할 때 Parse_Map이 한다
	const std::optional<Shared::CTileGrid>& optGrid = m_tState.Get_PreviewGrid();
	return optGrid.has_value() && !tSpawn.strId.empty() && !optGrid->Is_BlockedAt(tSpawn.vPos);
}

void CMapTool::Draw_Spawns(ImDrawList* pDrawList) const
{
	const std::vector<Shared::SPAWN_POINT>& vecSpawns = m_tState.Get_Document().vecSpawns;
	for (size_t i = 0; i < vecSpawns.size(); ++i)
	{
		const Shared::SPAWN_POINT& tSpawn = vecSpawns[i];
		const ImVec2 vPos = World_To_Screen(tSpawn.vPos);
		const ImU32 iColor = Is_SpawnValid(tSpawn) ? COLOR_SPAWN_OK : COLOR_SPAWN_BAD;

		// 점 크기는 화면 픽셀 고정 (축소해도 보이게). 위치는 점의 중심
		if (static_cast<int32>(i) == m_iSelectedSpawn)
			pDrawList->AddCircle(vPos, SPAWN_DOT_RADIUS + 4.f, COLOR_SPAWN_SELECT, 0, 2.f);
		pDrawList->AddCircleFilled(vPos, SPAWN_DOT_RADIUS, iColor);
		pDrawList->AddCircle(vPos, SPAWN_DOT_RADIUS, COLOR_SPAWN_OUTLINE);

		const char* pLabel = tSpawn.strId.empty() ? "(ID 없음)" : tSpawn.strId.c_str();
		pDrawList->AddText(ImVec2(vPos.x + SPAWN_DOT_RADIUS + 3.f, vPos.y - 7.f), iColor, pLabel);
	}
}

void CMapTool::Draw_PanelWindow(const MAP_MOUSE& tMouse)
{
	m_bPanelFocused = false;
	if (ImGui::Begin(WINDOW_PANEL))
	{
		m_bPanelFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);

		Draw_FilePanel();
		Draw_NewMapPanel();
		Draw_GridInfoPanel(tMouse);
		Draw_ToolPanel();
		Draw_GridEditPanel();
		Draw_SpawnPanel();
		Draw_BackgroundPanel();
		Draw_ViewPanel();
	}
	ImGui::End();
}

void CMapTool::Draw_ToolPanel()
{
	ImGui::SeparatorText("도구");
	if (!m_tState.Get_PreviewGrid().has_value())
	{
		ImGui::TextDisabled("격자가 있어야 편집할 수 있습니다.");
		return;
	}

	int32 iTool = static_cast<int32>(m_eTool);
	ImGui::RadioButton("붓", &iTool, static_cast<int32>(MAP_EDIT_TOOL::BRUSH));
	ImGui::SameLine();
	ImGui::RadioButton("사각", &iTool, static_cast<int32>(MAP_EDIT_TOOL::RECT));
	ImGui::SameLine();
	ImGui::RadioButton("영역 채우기", &iTool, static_cast<int32>(MAP_EDIT_TOOL::FILL));
	ImGui::RadioButton("스폰", &iTool, static_cast<int32>(MAP_EDIT_TOOL::SPAWN));
	ImGui::SameLine();
	ImGui::RadioButton("origin 이동", &iTool, static_cast<int32>(MAP_EDIT_TOOL::ORIGIN));
	// 누른 채로 편집하는 도중에는 도구를 바꾸지 않는다 (사각이 뗄 때 채워야 하므로)
	if (!m_tInput.bActive)
		m_eTool = static_cast<MAP_EDIT_TOOL>(iTool);

	switch (m_eTool)
	{
	case MAP_EDIT_TOOL::BRUSH:
	case MAP_EDIT_TOOL::RECT:
	case MAP_EDIT_TOOL::FILL:
		ImGui::TextDisabled("Scene: 왼쪽 버튼 = 막힘, 오른쪽 버튼 = 이동 가능");
		break;
	case MAP_EDIT_TOOL::SPAWN:
		ImGui::TextDisabled("Scene: 빈 곳 클릭 = 추가, 스폰 클릭 = 선택, 드래그 = 이동, Delete = 삭제");
		break;
	case MAP_EDIT_TOOL::ORIGIN:
		ImGui::TextDisabled("Scene: 드래그 = 격자 전체 이동 (스폰·배경은 그대로)");
		break;
	}

	if (MAP_EDIT_TOOL::BRUSH == m_eTool)
	{
		ImGui::SliderInt("붓 크기 (칸)", &m_iBrushSize, 1, MAX_BRUSH_SIZE);
		m_iBrushSize = std::clamp(m_iBrushSize, 1, MAX_BRUSH_SIZE);	// Ctrl+클릭 직접 입력으로 범위를 넘을 수 있다
	}

	// 되돌리기 (단축키: Ctrl+Z / Ctrl+Y)
	ImGui::BeginDisabled(!m_tState.Can_Undo() || m_tInput.bActive);
	if (ImGui::Button("되돌리기"))
		m_tState.Undo();
	ImGui::EndDisabled();
	ImGui::SameLine();
	ImGui::BeginDisabled(!m_tState.Can_Redo() || m_tInput.bActive);
	if (ImGui::Button("다시 실행"))
		m_tState.Redo();
	ImGui::EndDisabled();
	ImGui::TextDisabled("%s", m_tState.Can_Undo() ? ("되돌리기: " + m_tState.Get_UndoLabel()).c_str() : "되돌릴 것 없음");
}

void CMapTool::Draw_GridEditPanel()
{
	const MAP_DOCUMENT& tDocument = m_tState.Get_Document();
	if (!m_tState.Get_PreviewGrid().has_value())
		return;

	ImGui::SeparatorText("격자 편집");

	// 행·열: 쪽마다 [+] [−]. 왼쪽·위는 기존 칸이 제자리에 있도록 origin이 함께 옮겨진다
	struct SIDE_ROW { const char* pName; MAP_GRID_SIDE eSide; };
	static constexpr SIDE_ROW arrRows[] = {
		{ "왼쪽 열", MAP_GRID_SIDE::LEFT }, { "오른쪽 열", MAP_GRID_SIDE::RIGHT },
		{ "위 행", MAP_GRID_SIDE::TOP }, { "아래 행", MAP_GRID_SIDE::BOTTOM },
	};
	const bool bBusy = m_tInput.bActive;
	ImGui::BeginDisabled(bBusy);
	for (const SIDE_ROW& tRow : arrRows)
	{
		ImGui::PushID(tRow.pName);
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(tRow.pName);
		ImGui::SameLine(90.f);
		if (ImGui::Button("+"))
			m_tState.Resize_Grid(tRow.eSide, true);
		ImGui::SameLine();
		if (ImGui::Button("-"))
			m_tState.Resize_Grid(tRow.eSide, false);
		ImGui::PopID();
	}
	ImGui::EndDisabled();
	ImGui::TextDisabled("%d × %d칸 (한 변 1 ~ %d)", tDocument.iWidth, tDocument.iHeight, MAP_MAX_GRID_CELLS);

	// origin 직접 입력: 끄는 동안은 한 단계로 합치고, 놓으면 끊는다
	Shared::VEC2 vOrigin = tDocument.vOrigin;
	ImGui::BeginDisabled(bBusy);
	if (ImGui::DragFloat2("origin (x, y)##Edit", &vOrigin.fX, 1.f, 0.f, 0.f, "%.1f"))
		m_tState.Set_Origin(vOrigin, true);
	if (ImGui::IsItemDeactivated())
		m_tState.End_Merge();
	ImGui::EndDisabled();
}

void CMapTool::Draw_SpawnPanel()
{
	if (!m_tState.Get_PreviewGrid().has_value())
		return;

	const std::vector<Shared::SPAWN_POINT>& vecSpawns = m_tState.Get_Document().vecSpawns;
	ImGui::SeparatorText(std::format("스폰 ({}개)", vecSpawns.size()).c_str());
	if (vecSpawns.empty())
	{
		ImGui::TextDisabled("\"스폰\" 도구로 Scene을 클릭해 추가합니다.");
		return;
	}

	// 목록: 빨강 = 저장하면 Parse_Map이 막을 스폰 (막힌 칸·격자 밖·빈 ID)
	const float fListHeight = ImGui::GetTextLineHeightWithSpacing() * static_cast<float>((std::min)(vecSpawns.size(), size_t(6))) + 4.f;
	if (ImGui::BeginChild("##SpawnList", ImVec2(0.f, fListHeight), ImGuiChildFlags_Borders))
	{
		for (int32 i = 0; i < static_cast<int32>(vecSpawns.size()); ++i)
		{
			const Shared::SPAWN_POINT& tSpawn = vecSpawns[static_cast<size_t>(i)];
			const bool bValid = Is_SpawnValid(tSpawn);
			const std::string strLine = std::format("{}  ({:.0f}, {:.0f}){}##Spawn{}",
				tSpawn.strId.empty() ? "(ID 없음)" : tSpawn.strId, tSpawn.vPos.fX, tSpawn.vPos.fY, bValid ? "" : "  막힘·ID 확인", i);
			if (!bValid)
				ImGui::PushStyleColor(ImGuiCol_Text, COLOR_SPAWN_BAD);
			if (ImGui::Selectable(strLine.c_str(), m_iSelectedSpawn == i))
				m_iSelectedSpawn = i;
			if (!bValid)
				ImGui::PopStyleColor();
		}
	}
	ImGui::EndChild();

	if (m_iSelectedSpawn < 0)
		return;

	// 선택한 스폰: 값은 복사본으로 받아 바뀌면 상태에 넘긴다. 타이핑·드래그는 한 단계로 합치고 놓으면 끊는다
	const Shared::SPAWN_POINT tSelected = vecSpawns[static_cast<size_t>(m_iSelectedSpawn)];
	ImGui::BeginDisabled(m_tInput.bActive);

	char szId[64]{};
	strncpy_s(szId, tSelected.strId.c_str(), _TRUNCATE);
	if (ImGui::InputText("ID", szId, sizeof(szId)))
		m_tState.Set_SpawnId(m_iSelectedSpawn, szId, true);
	if (ImGui::IsItemDeactivated())
		m_tState.End_Merge();

	Shared::VEC2 vPos = tSelected.vPos;
	if (ImGui::DragFloat2("위치 (월드)", &vPos.fX, 1.f, 0.f, 0.f, "%.1f"))
		m_tState.Move_Spawn(m_iSelectedSpawn, vPos, true);
	if (ImGui::IsItemDeactivated())
		m_tState.End_Merge();

	if (ImGui::Button("삭제 (Delete)"))
	{
		m_tState.Remove_Spawn(m_iSelectedSpawn);
		m_iSelectedSpawn = -1;
	}
	ImGui::EndDisabled();
}

void CMapTool::Draw_FilePanel()
{
	ImGui::SeparatorText("파일");

	ImGui::BeginDisabled(m_tInput.bActive);
	if (ImGui::Button("열기..."))
		Request_FileAction(MAP_FILE_ACTION::OPEN);
	ImGui::SameLine();
	ImGui::BeginDisabled(!m_tState.Get_Document().Has_Map());
	if (ImGui::Button("저장 (Ctrl+S)"))
		Save_Map(false);
	ImGui::SameLine();
	if (ImGui::Button("다른 이름으로..."))
		Save_Map(true);
	ImGui::EndDisabled();
	ImGui::EndDisabled();

	// 지금 파일과 저장 안 됨 표시 (*)
	const char* pDirty = m_tState.Has_UnsavedChanges() ? " *" : "";
	const path& MapPath = m_tState.Get_MapPath();
	if (MapPath.empty())
		ImGui::TextDisabled("%s%s", m_tState.Get_Document().Has_Map() ? "새 맵 (저장한 적 없음)" : "맵 없음", pDirty);
	else
	{
		ImGui::Text("%s%s", To_Utf8(MapPath.filename()).c_str(), pDirty);
		ImGui::SetItemTooltip("%s\n배경 정보: %s", To_Utf8(MapPath).c_str(), To_Utf8(CMapState::Get_EditorPath(MapPath).filename()).c_str());
	}

	if (!m_strFileMessage.empty())
	{
		ImGui::PushStyleColor(ImGuiCol_Text, m_bFileMessageError ? COLOR_ERROR_TEXT : ImGui::GetColorU32(ImGuiCol_TextDisabled));
		ImGui::TextWrapped("%s", m_strFileMessage.c_str());
		ImGui::PopStyleColor();
	}

	// 저장하지 않은 변경이 있을 때만 거친다 (CCharacterTool과 같은 방식)
	if (MAP_FILE_ACTION::NONE != m_ePendingAction && !ImGui::IsPopupOpen(POPUP_DISCARD))
		ImGui::OpenPopup(POPUP_DISCARD);
	if (ImGui::BeginPopupModal(POPUP_DISCARD, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		ImGui::TextUnformatted("저장하지 않은 변경이 있습니다 (맵 또는 배경). 버리고 계속할까요?");
		if (ImGui::Button("버리고 계속"))
		{
			const MAP_FILE_ACTION eAction = m_ePendingAction;
			m_ePendingAction = MAP_FILE_ACTION::NONE;
			ImGui::CloseCurrentPopup();
			Execute_FileAction(eAction);
		}
		ImGui::SameLine();
		if (ImGui::Button("취소"))
		{
			m_ePendingAction = MAP_FILE_ACTION::NONE;
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
}

void CMapTool::Draw_NewMapPanel()
{
	ImGui::SeparatorText("새 맵");

	// 입력값은 패널 상태다. "만들기"를 눌렀을 때만 상태(문서)에 넘긴다
	ImGui::DragInt("가로 칸 수", &m_tNewMapDesc.iWidth, 0.2f, 1, MAP_MAX_GRID_CELLS);
	ImGui::DragInt("세로 칸 수", &m_tNewMapDesc.iHeight, 0.2f, 1, MAP_MAX_GRID_CELLS);
	ImGui::DragFloat("칸 크기", &m_tNewMapDesc.fTileSize, 0.5f, 1.f, 1000.f, "%.1f");
	ImGui::DragFloat2("origin (x, y)", &m_tNewMapDesc.vOrigin.fX, 1.f, 0.f, 0.f, "%.1f");

	// Drag 위젯은 Ctrl+클릭 직접 입력으로 범위를 넘을 수 있어 넘기기 전에 자른다
	m_tNewMapDesc.iWidth = std::clamp(m_tNewMapDesc.iWidth, 1, MAP_MAX_GRID_CELLS);
	m_tNewMapDesc.iHeight = std::clamp(m_tNewMapDesc.iHeight, 1, MAP_MAX_GRID_CELLS);

	ImGui::BeginDisabled(m_tInput.bActive);
	if (ImGui::Button("만들기 (전부 이동 가능)"))
		Request_FileAction(MAP_FILE_ACTION::NEW);	// 저장 안 한 변경이 있으면 먼저 묻는다
	ImGui::EndDisabled();
}

void CMapTool::Draw_GridInfoPanel(const MAP_MOUSE& tMouse) const
{
	const MAP_DOCUMENT& tDocument = m_tState.Get_Document();
	const std::optional<Shared::CTileGrid>& optGrid = m_tState.Get_PreviewGrid();

	ImGui::SeparatorText("격자");
	if (!tDocument.Has_Map())
	{
		ImGui::TextDisabled("맵이 없습니다. 위에서 새 맵을 만드세요.");
		return;
	}
	if (!optGrid.has_value())
	{
		ImGui::PushStyleColor(ImGuiCol_Text, COLOR_ERROR_TEXT);
		ImGui::TextWrapped("격자 생성 실패: %s", m_tState.Get_GridError().c_str());
		ImGui::PopStyleColor();
		return;
	}

	ImGui::Text("%d × %d칸, 칸 한 변 %.1f", optGrid->Get_Width(), optGrid->Get_Height(), optGrid->Get_TileSize());
	ImGui::Text("origin(월드): %.1f, %.1f", optGrid->Get_Origin().fX, optGrid->Get_Origin().fY);

	ImGui::SeparatorText("마우스");
	if (!tMouse.bInScene)
	{
		ImGui::TextUnformatted("Scene 밖");
		return;
	}

	ImGui::Text("월드: %.1f, %.1f", tMouse.vWorld.fX, tMouse.vWorld.fY);
	const Shared::CELL_COORD tCell = optGrid->Get_Cell(tMouse.vWorld);
	const bool bOutside = tCell.iX < 0 || tCell.iX >= optGrid->Get_Width() || tCell.iY < 0 || tCell.iY >= optGrid->Get_Height();
	ImGui::Text("칸: (%d, %d)  %s", tCell.iX, tCell.iY,
				bOutside ? "격자 밖 (막힘)" : (optGrid->Is_Blocked(tCell) ? "막힘" : "이동 가능"));
}

void CMapTool::Draw_BackgroundPanel()
{
	ImGui::SeparatorText("배경 (맵 파일에 넣지 않음)");

	if (ImGui::Button("배경 열기 (PNG)"))
		Open_Background();

	const MAP_BACKGROUND& tCurrent = m_tState.Get_Background();
	if (tCurrent.Has_Image())
	{
		ImGui::SameLine();
		if (ImGui::Button("배경 지우기"))
		{
			m_pBackgroundSRV.Reset();
			m_tState.Clear_Background();
		}
	}

	if (!m_strBackgroundError.empty())
	{
		ImGui::PushStyleColor(ImGuiCol_Text, COLOR_ERROR_TEXT);
		ImGui::TextWrapped("%s", m_strBackgroundError.c_str());
		ImGui::PopStyleColor();
	}

	// 지우기를 눌렀으면 위에서 정보가 비었다. 다시 읽는다
	if (!m_tState.Get_Background().Has_Image())
	{
		ImGui::TextDisabled("배경 없음");
		return;
	}

	// 값은 복사본을 고친 뒤 상태에 넘긴다 (상태가 불투명도를 자른다)
	MAP_BACKGROUND tBackground = m_tState.Get_Background();
	ImGui::TextWrapped("%s", To_Utf8(tBackground.Path.filename()).c_str());
	ImGui::Text("크기: %d × %d (월드 픽셀, 배율 1)", tBackground.iWidth, tBackground.iHeight);

	bool bChanged = false;
	bChanged |= ImGui::DragFloat2("위치 (왼쪽 위, 월드)", &tBackground.vPos.fX, 1.f, 0.f, 0.f, "%.1f");
	bChanged |= ImGui::SliderFloat("불투명도", &tBackground.fOpacity, 0.f, 1.f, "%.2f");
	if (ImGui::Button("격자 origin에 맞춤"))
	{
		tBackground.vPos = m_tState.Get_Document().vOrigin;
		bChanged = true;
	}
	if (bChanged)
		m_tState.Set_Background(tBackground);
}

void CMapTool::Draw_ViewPanel()
{
	ImGui::SeparatorText("보기");
	ImGui::TextDisabled("Scene: 가운데 버튼 드래그 = 이동, 휠 = 확대·축소");
	ImGui::Text("배율: %.2f  원점(게임 픽셀): %.0f, %.0f", m_tView.fScale, m_tView.vOffset.x, m_tView.vOffset.y);
	ImGui::SliderFloat("칸 불투명도", &m_fCellOpacity, 0.f, 1.f, "%.2f");
	if (ImGui::Button("화면에 맞춤"))
		Fit_ViewToGrid();
}

void CMapTool::Build_DefaultLayout(ImGuiID iDockspaceID)
{
	// 왼쪽 75% Scene, 오른쪽 25% 패널
	ImGuiID iRightID = 0;
	ImGuiID iCenterID = 0;
	ImGui::DockBuilderSplitNode(iDockspaceID, ImGuiDir_Right, 0.25f, &iRightID, &iCenterID);
	ImGui::DockBuilderDockWindow(WINDOW_SCENE, iCenterID);
	ImGui::DockBuilderDockWindow(WINDOW_PANEL, iRightID);
}
