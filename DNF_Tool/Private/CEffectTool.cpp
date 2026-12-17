#include "pch.h"
#include "CEffectTool.h"

#include "CAnimSpriteSet.h"
#include "imgui_impl_dx11.h"	// 그리기 콜백의 ImGui_ImplDX11_RenderState

#pragma push_macro("max")
#undef max
#include "HazardFile.h"
#include "BossFile.h"
#pragma pop_macro("max")

#include <commdlg.h>	// GetOpenFileNameW, GetSaveFileNameW
#include <fstream>
#include "json.hpp"

USING(Tool)

namespace
{
	constexpr const char*	WINDOW_TABLE	= "이펙트 표##Effect";
	constexpr const char*	WINDOW_PREVIEW	= "미리보기##Effect";
	constexpr const char*	POPUP_DISCARD	= "저장하지 않은 변경##Effect";

	constexpr const wchar_t*	FILTER_EFFECT	= L"Effect (*.effect.json)\0*.effect.json\0JSON (*.json)\0*.json\0";
	constexpr const wchar_t*	FILTER_SPRITE	= L"Sprite (*.sprite.json)\0*.sprite.json\0";
	constexpr const wchar_t*	EXT_EFFECT		= L".effect.json";
	constexpr const wchar_t*	EXT_SPRITE		= L".sprite.json";
	// 툴 실행 위치(DNF_Tool/Default) 기준. 처음 탭을 열 때 이 파일이 있으면 연다
	constexpr const wchar_t*	DEFAULT_EFFECT_FILE	= L"../../Data/Effect/Piu.effect.json";

	constexpr ImU32			COLOR_ERROR_TEXT	= IM_COL32(255, 110, 110, 255);
	// 이름에 COLOR_ 를 붙이지 않는다 : Windows 헤더(winuser.h)가 COLOR_BACKGROUND 같은 매크로를 정의한다
	constexpr ImU32			PREVIEW_BACKGROUND	= IM_COL32(40, 42, 48, 255);
	constexpr ImU32			PREVIEW_GROUND		= IM_COL32(120, 120, 130, 255);
	constexpr ImU32			PREVIEW_PIVOT		= IM_COL32(255, 80, 80, 255);
	constexpr ImU32			PREVIEW_FORWARD		= IM_COL32(255, 220, 60, 255);
	constexpr float			PIVOT_CROSS_SIZE	= 10.f;
	constexpr float			MIN_ZOOM			= 0.25f;
	constexpr float			MAX_ZOOM			= 4.f;

	std::string To_Utf8(const path& tPath)
	{
		const std::u8string strUtf8 = tPath.u8string();
		return std::string(strUtf8.begin(), strUtf8.end());
	}

	path From_Utf8(const std::string& strUtf8)
	{
		return path(std::u8string(strUtf8.begin(), strUtf8.end()));
	}

	// 파일 고르기 창 (CCharacterTool 과 같은 규칙. OFN_NOCHANGEDIR 이 없으면 작업 폴더가 바뀌어 상대 경로가 깨진다)
	bool Pick_File(bool bSave, const wchar_t* pFilter, const wchar_t* pTitle, const path& tStartFolder, wstring& wstrOutPath)
	{
		wchar_t szFile[MAX_PATH]{};
		const wstring wstrStartFolder = tStartFolder.empty() ? wstring() : std::filesystem::absolute(tStartFolder).wstring();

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

	bool Ends_With(const wstring& wstrText, const wchar_t* pSuffix)
	{
		const size_t iLen = wcslen(pSuffix);
		return wstrText.size() >= iLen && 0 == _wcsicmp(wstrText.c_str() + wstrText.size() - iLen, pSuffix);
	}

	// 가산 블렌드 (CSimulationTool 과 같은 콜백). ImGui DX11 백엔드의 렌더 상태에서 장치 문맥을 꺼낸다
	void Set_ImGuiBlendState(const ImDrawList*, const ImDrawCmd* pCmd)
	{
		const ImGui_ImplDX11_RenderState* pRenderState = static_cast<const ImGui_ImplDX11_RenderState*>(ImGui::GetPlatformIO().Renderer_RenderState);
		if (nullptr == pRenderState)
			return;
		const float arrBlendFactor[4]{};
		pRenderState->DeviceContext->OMSetBlendState(static_cast<ID3D11BlendState*>(pCmd->UserCallbackData), arrBlendFactor, 0xffffffff);
	}

	// sprite.json 의 모든 프레임 그림 아래 끝 (캔버스 y). 클라 CPiuArena::Ready_PiuVisual 의 Bottom 피벗과 같은 값
	float Read_BottomY(const path& tSpriteJson)
	{
		std::ifstream tFile(tSpriteJson);
		float fBottom = 0.f;
		try
		{
			const nlohmann::json tRoot = nlohmann::json::parse(tFile);
			for (const nlohmann::json& tFrame : tRoot.at("frames"))
			{
				if (tFrame.is_null()) continue;
				fBottom = (std::max)(fBottom, tFrame.at("origin").at(1).get<float>() + tFrame.at("src").at(3).get<float>());
			}
		}
		catch (const std::exception&)
		{
			return 0.f;
		}
		return fBottom;
	}
}

HRESULT CEffectTool::Initialize(const CToolContext& tContext)
{
	m_pDevice = tContext.pDevice;
	m_pContext = tContext.pContext;

	D3D11_BLEND_DESC tBlendDesc{};
	tBlendDesc.RenderTarget[0].BlendEnable = TRUE;
	tBlendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
	tBlendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
	tBlendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
	tBlendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO;
	tBlendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
	tBlendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
	tBlendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	if (FAILED(m_pDevice->CreateBlendState(&tBlendDesc, m_pAdditiveBlend.GetAddressOf())))
		return E_FAIL;

	m_tNormal.pSet = CAnimSpriteSet::Create(m_pDevice, m_pContext);
	m_tAdd.pSet = CAnimSpriteSet::Create(m_pDevice, m_pContext);
	NULLPTR_RETURN_EFAIL(m_tNormal.pSet);
	NULLPTR_RETURN_EFAIL(m_tAdd.pSet);

	// 기본 파일이 있으면 바로 연다 (없으면 빈 표에서 시작)
	std::error_code tError;
	if (std::filesystem::exists(DEFAULT_EFFECT_FILE, tError))
		Open_File(DEFAULT_EFFECT_FILE);

	return S_OK;
}

void CEffectTool::Update_World(float fTimeDelta)
{
	if (m_bPlaying)
		m_fAge += fTimeDelta;
}

void CEffectTool::Draw_Windows()
{
	if (ImGui::Begin(WINDOW_TABLE))
	{
		Draw_FilePanel();
		Draw_ListPanel();
		Draw_PropertyPanel();
		Draw_UsagePanel();
	}
	ImGui::End();

	Draw_PreviewWindow();
}

void CEffectTool::Build_DefaultLayout(ImGuiID iDockspaceID)
{
	// 왼쪽 60% 미리보기 | 오른쪽 이펙트 표
	ImGuiID iLeftID = 0, iRightID = 0;
	ImGui::DockBuilderSplitNode(iDockspaceID, ImGuiDir_Left, 0.6f, &iLeftID, &iRightID);
	ImGui::DockBuilderDockWindow(WINDOW_PREVIEW, iLeftID);
	ImGui::DockBuilderDockWindow(WINDOW_TABLE, iRightID);
}

HRESULT CEffectTool::Save()
{
	if (m_tFilePath.empty())
		return Save_As() ? S_OK : E_FAIL;

	std::string strError;
	if (!Shared::Save_EffectFile(m_tFilePath, m_tTable, &strError))
	{
		m_strMessage = "저장 실패: " + strError;
		return E_FAIL;
	}

	m_bDirty = false;
	m_strMessage = "저장했습니다";
	return S_OK;
}

bool CEffectTool::Save_As()
{
	wstring wstrPicked;
	if (!Pick_File(true, FILTER_EFFECT, L"effect.json 저장", m_tFilePath.parent_path(), wstrPicked))
		return false;

	// 이름만 적어도 <이름>.effect.json 이 되게 한다
	if (!Ends_With(wstrPicked, EXT_EFFECT))
	{
		path tPath(wstrPicked);
		if (0 == _wcsicmp(tPath.extension().c_str(), L".json"))
			tPath.replace_extension();
		wstrPicked = tPath.wstring() + EXT_EFFECT;
	}

	// 이미지 폴더는 파일 기준 상대 경로라, 위치가 바뀌면 풀어 둔 폴더가 그대로인 새 상대 경로로 다시 적는다
	const path tNewPath(wstrPicked);
	if (!m_tTable.ImageDir.empty())
	{
		std::error_code tError;
		const path tRelative = std::filesystem::relative(m_tTable.ImageDir, tNewPath.parent_path(), tError);
		if (!tError && !tRelative.empty())
			m_tTable.strImageDir = To_Utf8(tRelative.generic_wstring() + L"/");
	}

	const path tPrevPath = m_tFilePath;
	m_tFilePath = tNewPath;
	if (FAILED(Save()))
	{
		m_tFilePath = tPrevPath;
		return false;
	}
	return true;
}

void CEffectTool::Request(PENDING ePending)
{
	if (m_bDirty)
		m_ePending = ePending;
	else
		Execute(ePending);
}

void CEffectTool::Execute(PENDING ePending)
{
	if (PENDING::OPEN == ePending)
	{
		wstring wstrPicked;
		if (Pick_File(false, FILTER_EFFECT, L"effect.json 열기", m_tFilePath.empty() ? path(DEFAULT_EFFECT_FILE).parent_path() : m_tFilePath.parent_path(), wstrPicked))
			Open_File(wstrPicked);
	}
	else if (PENDING::RELOAD == ePending && !m_tFilePath.empty())
		Open_File(m_tFilePath);
}

bool CEffectTool::Open_File(const path& tPath)
{
	std::string strError;
	std::optional<Shared::EFFECT_TABLE> optTable = Shared::Load_EffectFile(tPath, &strError);
	if (!optTable)
	{
		m_strMessage = "열기 실패: " + strError;
		return false;
	}

	m_tTable = std::move(*optTable);
	m_tFilePath = tPath;
	m_bDirty = false;
	m_strMessage.clear();
	m_iSelected = 0;
	m_iIdEditOf = SIZE_MAX;
	m_iPreviewOf = SIZE_MAX;
	Scan_Usage();
	return true;
}

void CEffectTool::Draw_FilePanel()
{
	if (ImGui::Button("열기..."))
		Request(PENDING::OPEN);
	ImGui::SameLine();
	if (ImGui::Button("다시 읽기"))
		Request(PENDING::RELOAD);
	ImGui::SameLine();
	if (ImGui::Button("저장"))
		Save();
	ImGui::SameLine();
	if (ImGui::Button("다른 이름으로..."))
		Save_As();

	if (m_tFilePath.empty())
		ImGui::TextDisabled("새 표 (저장한 적 없음)%s", m_bDirty ? " *" : "");
	else
	{
		ImGui::Text("%s%s", To_Utf8(m_tFilePath.filename()).c_str(), m_bDirty ? " *" : "");
		ImGui::SetItemTooltip("%s", To_Utf8(m_tFilePath).c_str());
	}
	if (!m_strMessage.empty())
		ImGui::TextDisabled("%s", m_strMessage.c_str());

	// 이미지 폴더 : 그림 이름은 이 폴더 안의 <이름>.sprite.json
	std::string strImageDir = m_tTable.strImageDir;
	if (Input_String("이미지 폴더", strImageDir, ImGui::GetFontSize() * 18.f))
	{
		m_tTable.strImageDir = strImageDir;
		m_tTable.ImageDir = (m_tFilePath.parent_path() / From_Utf8(strImageDir)).lexically_normal();
		m_iPreviewOf = SIZE_MAX;	// 그림을 다시 읽게
		Mark_Dirty();
	}
	ImGui::SetItemTooltip("이 표 파일 기준 상대 경로. 지금: %s", To_Utf8(m_tTable.ImageDir).c_str());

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

void CEffectTool::Draw_ListPanel()
{
	ImGui::SeparatorText("이펙트");

	std::vector<Shared::EFFECT_DESC>& vecEffects = m_tTable.vecEffects;
	if (ImGui::Button("추가"))
	{
		Shared::EFFECT_DESC tNew;
		uint32 iNumber = static_cast<uint32>(vecEffects.size());
		do { tNew.strId = "effect_" + std::to_string(iNumber++); } while (!Is_IdUnique(tNew.strId, SIZE_MAX));
		vecEffects.push_back(tNew);
		m_iSelected = vecEffects.size() - 1;
		Mark_Dirty();
	}
	ImGui::SameLine();
	ImGui::BeginDisabled(m_iSelected >= vecEffects.size());
	if (ImGui::Button("복제"))
	{
		Shared::EFFECT_DESC tCopy = vecEffects[m_iSelected];
		uint32 iNumber = 2;
		const std::string strBase = tCopy.strId;
		do { tCopy.strId = strBase + "_" + std::to_string(iNumber++); } while (!Is_IdUnique(tCopy.strId, SIZE_MAX));
		vecEffects.insert(vecEffects.begin() + static_cast<ptrdiff_t>(m_iSelected) + 1, tCopy);
		++m_iSelected;
		Mark_Dirty();
	}
	ImGui::SameLine();
	if (ImGui::Button("지우기"))
	{
		vecEffects.erase(vecEffects.begin() + static_cast<ptrdiff_t>(m_iSelected));
		if (m_iSelected > 0 && m_iSelected >= vecEffects.size())
			--m_iSelected;
		m_iPreviewOf = SIZE_MAX;
		Mark_Dirty();
	}
	ImGui::EndDisabled();
	ImGui::SameLine();
	ImGui::TextDisabled("(사용처가 있는 ID 를 지우면 데이터 묶음 검사에서 실패)");

	if (ImGui::BeginChild("##EffectList", ImVec2(0.f, ImGui::GetTextLineHeightWithSpacing() * 8.f), ImGuiChildFlags_Borders))
	{
		for (size_t i = 0; i < vecEffects.size(); ++i)
		{
			const Shared::EFFECT_DESC& tDesc = vecEffects[i];
			const bool bUsed = std::any_of(m_vecUsage.begin(), m_vecUsage.end(), [&](const auto& tPair) { return tPair.first == tDesc.strId; });
			const std::string strLabel = tDesc.strId + (bUsed ? "" : "  (사용처 없음)") + "##" + std::to_string(i);
			if (ImGui::Selectable(strLabel.c_str(), i == m_iSelected))
				m_iSelected = i;
		}
	}
	ImGui::EndChild();
}

void CEffectTool::Draw_PropertyPanel()
{
	ImGui::SeparatorText("속성");
	if (m_iSelected >= m_tTable.vecEffects.size())
	{
		ImGui::TextDisabled("고른 이펙트 없음");
		return;
	}
	Shared::EFFECT_DESC& tDesc = m_tTable.vecEffects[m_iSelected];
	const float fWidth = ImGui::GetFontSize() * 14.f;

	// ID : 겹치거나 비면 반영하지 않고 알림
	if (m_iIdEditOf != m_iSelected)
	{
		m_strIdEdit = tDesc.strId;
		m_iIdEditOf = m_iSelected;
	}
	Input_String("ID", m_strIdEdit, fWidth);
	if (ImGui::IsItemDeactivatedAfterEdit() && m_strIdEdit != tDesc.strId)
	{
		if (m_strIdEdit.empty() || !Is_IdUnique(m_strIdEdit, m_iSelected))
			m_strMessage = "ID 를 바꾸지 않았습니다 (비었거나 겹침): " + m_strIdEdit;
		else
		{
			m_strMessage = "ID 를 바꿨습니다. 장판·보스 파일의 사용처는 직접 고쳐야 합니다: " + tDesc.strId + " -> " + m_strIdEdit;
			tDesc.strId = m_strIdEdit;
			Mark_Dirty();
		}
		m_strIdEdit = tDesc.strId;
	}
	ImGui::SetItemTooltip("장판 프리셋 spawnEffect / impactEffect, 줍기 프리셋 visual / endEffect 가 이 이름으로 가리킨다");

	// 그림 두 장 : 이름 입력 또는 [찾기]
	auto fnImageRow = [&](const char* pLabel, std::string& strImg, const char* pTooltip)
	{
		ImGui::PushID(pLabel);
		std::string strEdit = strImg;
		if (Input_String(pLabel, strEdit, fWidth))
		{
			strImg = strEdit;
			Mark_Dirty();
		}
		ImGui::SetItemTooltip("%s", pTooltip);
		ImGui::SameLine();
		if (ImGui::SmallButton("찾기"))
		{
			std::string strPicked;
			if (Pick_Image(strPicked))
			{
				strImg = strPicked;
				Mark_Dirty();
			}
		}
		ImGui::SameLine();
		if (ImGui::SmallButton("비우기"))
		{
			strImg.clear();
			Mark_Dirty();
		}
		ImGui::PopID();
	};
	fnImageRow("일반 그림", tDesc.strNormalImg, "이미지 폴더 안 sprite.json 이름 (확장자 없이). 보통 섞기");
	fnImageRow("더하기 그림", tDesc.strAddImg, "검은 바탕 \"_d\" 그림. 더하기 섞기 (검정은 아무것도 더하지 않음)");
	if (tDesc.strNormalImg.empty() && tDesc.strAddImg.empty())
		ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(COLOR_ERROR_TEXT), "그림이 하나도 없으면 저장한 파일을 읽을 때 실패합니다");

	int32 iLayer = static_cast<int32>(tDesc.eLayer);
	ImGui::SetNextItemWidth(fWidth);
	if (ImGui::Combo("층", &iLayer, Shared::EFFECT_LAYER_NAMES, IM_ARRAYSIZE(Shared::EFFECT_LAYER_NAMES)))
	{
		tDesc.eLayer = static_cast<Shared::EFFECT_LAYER>(iLayer);
		Mark_Dirty();
	}
	ImGui::SetItemTooltip("Floor = 바닥에 붙음 (캐릭터 아래). Object = 캐릭터와 바닥 깊이로 앞뒤를 정함");

	int32 iPivot = static_cast<int32>(tDesc.ePivot);
	ImGui::SetNextItemWidth(fWidth);
	if (ImGui::Combo("피벗 기준", &iPivot, Shared::EFFECT_PIVOT_NAMES, IM_ARRAYSIZE(Shared::EFFECT_PIVOT_NAMES)))
	{
		tDesc.ePivot = static_cast<Shared::EFFECT_PIVOT>(iPivot);
		m_iPreviewOf = SIZE_MAX;
		Mark_Dirty();
	}
	ImGui::SetItemTooltip("Sheet = sprite.json 피벗 그대로. Bottom = 모든 프레임 그림 아래 끝을 바닥 점에 (바닥에서 솟는 그림)");

	ImGui::SetNextItemWidth(fWidth);
	if (ImGui::DragFloat("fps", &tDesc.fFps, 0.2f, 1.f, 120.f, "%.1f"))
	{
		tDesc.fFps = (std::max)(tDesc.fFps, 1.f);
		Mark_Dirty();
	}
	ImGui::SetNextItemWidth(fWidth);
	if (ImGui::DragFloat("크기", &tDesc.fScale, 0.01f, 0.1f, 8.f, "%.2f"))
	{
		tDesc.fScale = (std::max)(tDesc.fScale, 0.01f);
		Mark_Dirty();
	}
	if (ImGui::Checkbox("반복", &tDesc.isLoop))
		Mark_Dirty();
	ImGui::SetItemTooltip("켜면 지우는 쪽(구슬 줍기 등)이 따로 있어야 사라진다. 끄면 마지막 프레임 뒤에 사라진다");
	ImGui::SameLine();
	if (ImGui::Checkbox("보스 방향 따라 뒤집기", &tDesc.isFlipWithBoss))
		Mark_Dirty();
	ImGui::SetItemTooltip("생길 때 보스가 왼쪽을 보면 좌우로 뒤집는다 (찌르기 균열 등). 원본 그림은 오른쪽 기준");

	ImGui::SetNextItemWidth(fWidth);
	if (ImGui::DragFloat("앞쪽 방향(도)", &tDesc.fForwardDeg, 1.f, -180.f, 180.f, "%.0f"))
		Mark_Dirty();
	ImGui::SetItemTooltip("투사체(장판 projectileEffect)로 쓸 때만 : 그림이 가리키는 쪽. 0 = 오른쪽, 90 = 위, -90 = 아래.\n"
		"클라는 이 방향이 날아가는 쪽을 보게 돌린다. 미리보기의 노란 화살표가 이 방향");

	const int32 iFrameCnt = Get_PreviewFrameCount();
	if (iFrameCnt > 0)
		ImGui::TextDisabled("프레임 %d, 길이 %.2f초", iFrameCnt, static_cast<float>(iFrameCnt) / tDesc.fFps);
}

void CEffectTool::Draw_UsagePanel()
{
	ImGui::SeparatorText("사용처");
	if (ImGui::SmallButton("다시 찾기"))
		Scan_Usage();
	ImGui::SameLine();
	ImGui::TextDisabled("이 표를 가리키는 보스 파일(Data/Boss)과 그 장판 파일");
	if (!m_strUsageError.empty())
		ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(COLOR_ERROR_TEXT), "%s", m_strUsageError.c_str());

	if (m_iSelected >= m_tTable.vecEffects.size())
		return;
	const std::string& strId = m_tTable.vecEffects[m_iSelected].strId;
	bool bAny = false;
	for (const auto& [strEffect, strWhere] : m_vecUsage)
	{
		if (strEffect != strId) continue;
		ImGui::BulletText("%s", strWhere.c_str());
		bAny = true;
	}
	if (!bAny)
		ImGui::TextDisabled("쓰는 곳 없음");

	// 표에 없는 ID 를 가리키는 곳 (데이터 묶음 검사에서 실패할 곳)
	for (const auto& [strEffect, strWhere] : m_vecUsage)
		if (nullptr == m_tTable.Find(strEffect))
			ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(COLOR_ERROR_TEXT), "표에 없음: %s <- %s", strEffect.c_str(), strWhere.c_str());
}

void CEffectTool::Draw_PreviewWindow()
{
	if (!ImGui::Begin(WINDOW_PREVIEW))
	{
		ImGui::End();
		return;
	}

	Refresh_PreviewSheets();
	const Shared::EFFECT_DESC* pDesc = m_iSelected < m_tTable.vecEffects.size() ? &m_tTable.vecEffects[m_iSelected] : nullptr;
	const int32 iFrameCnt = Get_PreviewFrameCount();

	// 조작
	if (ImGui::Button(m_bPlaying ? "멈춤" : "재생"))
		m_bPlaying = !m_bPlaying;
	ImGui::SameLine();
	if (ImGui::Button("처음부터"))
		m_fAge = 0.f;
	ImGui::SameLine();
	ImGui::Checkbox("보스가 왼쪽을 봄", &m_bBossFacingLeft);
	ImGui::SameLine();
	ImGui::Checkbox("일반", &m_bShowNormal);
	ImGui::SameLine();
	ImGui::Checkbox("더하기", &m_bShowAdd);
	ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8.f);
	ImGui::SliderFloat("확대", &m_fZoom, MIN_ZOOM, MAX_ZOOM, "%.2f");
	ImGui::SameLine();
	ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8.f);
	ImGui::SliderFloat("반복 쉼(초)", &m_fLoopRestSec, 0.f, 2.f, "%.1f");
	ImGui::SetItemTooltip("반복이 아닌 이펙트는 끝난 뒤 이만큼 비우고 다시 튼다 (미리보기만)");

	// 지금 프레임 : 클라 CPiuArena::Get_EffectFrame 과 같은 규칙 (age × fps, 반복이면 나머지)
	int32 iFrame = -1;
	if (nullptr != pDesc && iFrameCnt > 0)
	{
		const float fLengthSec = static_cast<float>(iFrameCnt) / pDesc->fFps;
		if (pDesc->isLoop)
			iFrame = static_cast<int32>(m_fAge * pDesc->fFps) % iFrameCnt;
		else
		{
			const float fCycle = fLengthSec + m_fLoopRestSec;
			const float fLocal = fmodf(m_fAge, (std::max)(fCycle, 0.001f));
			iFrame = fLocal < fLengthSec ? (std::min)(static_cast<int32>(fLocal * pDesc->fFps), iFrameCnt - 1) : -1;
		}

		int32 iShown = (std::max)(iFrame, 0);
		ImGui::SetNextItemWidth(-1.f);
		if (ImGui::SliderInt("##Frame", &iShown, 0, iFrameCnt - 1, "프레임 %d"))
		{
			m_bPlaying = false;
			m_fAge = (static_cast<float>(iShown) + 0.5f) / pDesc->fFps;
			iFrame = iShown;
		}
	}

	for (const PREVIEW_SHEET* pSheet : { &m_tNormal, &m_tAdd })
		if (!pSheet->strError.empty())
			ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(COLOR_ERROR_TEXT), "%s", pSheet->strError.c_str());

	// 그림판 : 가운데 아래쪽이 바닥 점 (이펙트가 생기는 자리). 월드 y 는 아래가 + (CAnimSpriteSet 규칙)
	const ImVec2 vMin = ImGui::GetCursorScreenPos();
	const ImVec2 vSize = ImVec2((std::max)(ImGui::GetContentRegionAvail().x, 64.f), (std::max)(ImGui::GetContentRegionAvail().y, 64.f));
	const ImVec2 vMax = ImVec2(vMin.x + vSize.x, vMin.y + vSize.y);
	ImGui::InvisibleButton("##Canvas", vSize);
	if (ImGui::IsItemHovered() && ImGui::GetIO().MouseWheel != 0.f)
		m_fZoom = std::clamp(m_fZoom * (ImGui::GetIO().MouseWheel > 0.f ? 1.1f : 1.f / 1.1f), MIN_ZOOM, MAX_ZOOM);

	ImDrawList* pDrawList = ImGui::GetWindowDrawList();
	pDrawList->PushClipRect(vMin, vMax, true);
	pDrawList->AddRectFilled(vMin, vMax, PREVIEW_BACKGROUND);
	const ImVec2 vOrigin = ImVec2(vMin.x + vSize.x * 0.5f, vMin.y + vSize.y * 0.7f);
	pDrawList->AddLine(ImVec2(vMin.x, vOrigin.y), ImVec2(vMax.x, vOrigin.y), PREVIEW_GROUND);

	if (nullptr != pDesc && iFrame >= 0)
	{
		const bool bFlip = pDesc->isFlipWithBoss && m_bBossFacingLeft;
		const float fScale = pDesc->fScale * m_fZoom;
		auto fnDraw = [&](const PREVIEW_SHEET& tSheet, bool bAdditive)
		{
			TOOL_SPRITE_DRAW tDraw;
			if (!tSheet.pSet->Is_Loaded() || !tSheet.pSet->Build_DrawCmd(iFrame, 0.f, 0.f, bFlip, tDraw))
				return;
			// 1x1 사각형의 네 모서리 (위쪽 정점 y = +0.5 가 v0. CToolSpriteRenderer 와 같은 규칙)
			const XMMATRIX matWorld = XMLoadFloat4x4(&tDraw.matWorld) * XMMatrixScaling(fScale, fScale, 1.f);
			const XMFLOAT2 arrLocal[4] = { { -0.5f, 0.5f }, { 0.5f, 0.5f }, { 0.5f, -0.5f }, { -0.5f, -0.5f } };
			const ImVec2 arrUV[4] = {
				ImVec2(tDraw.vUVRect.x, tDraw.vUVRect.y), ImVec2(tDraw.vUVRect.z, tDraw.vUVRect.y),
				ImVec2(tDraw.vUVRect.z, tDraw.vUVRect.w), ImVec2(tDraw.vUVRect.x, tDraw.vUVRect.w) };
			ImVec2 arrScreen[4]{};
			for (size_t i = 0; i < 4; ++i)
			{
				XMFLOAT3 vWorld{};
				XMStoreFloat3(&vWorld, XMVector3TransformCoord(XMVectorSet(arrLocal[i].x, arrLocal[i].y, 0.f, 1.f), matWorld));
				arrScreen[i] = ImVec2(vOrigin.x + vWorld.x, vOrigin.y + vWorld.y);
			}
			if (bAdditive)
				pDrawList->AddCallback(Set_ImGuiBlendState, m_pAdditiveBlend.Get());
			pDrawList->AddImageQuad(ImTextureRef(reinterpret_cast<ImTextureID>(tDraw.pSRV)),
				arrScreen[0], arrScreen[1], arrScreen[2], arrScreen[3], arrUV[0], arrUV[1], arrUV[2], arrUV[3]);
			if (bAdditive)
				pDrawList->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
		};
		if (m_bShowNormal)	fnDraw(m_tNormal, false);
		if (m_bShowAdd)		fnDraw(m_tAdd, true);
	}

	// 앞쪽 방향 화살표 (투사체로 쓸 때 날아가는 쪽이 됨). 화면은 y 아래가 + 라 위(+90)는 -y
	if (nullptr != pDesc)
	{
		const float	fRad	= pDesc->fForwardDeg * 3.14159265f / 180.f;
		const ImVec2	vTip	= ImVec2(vOrigin.x + cosf(fRad) * 60.f * m_fZoom, vOrigin.y - sinf(fRad) * 60.f * m_fZoom);
		pDrawList->AddLine(vOrigin, vTip, PREVIEW_FORWARD, 2.f);
		pDrawList->AddCircleFilled(vTip, 4.f, PREVIEW_FORWARD);
	}

	// 바닥 점 (보스 발밑, 장판 중심)
	pDrawList->AddLine(ImVec2(vOrigin.x - PIVOT_CROSS_SIZE, vOrigin.y), ImVec2(vOrigin.x + PIVOT_CROSS_SIZE, vOrigin.y), PREVIEW_PIVOT, 2.f);
	pDrawList->AddLine(ImVec2(vOrigin.x, vOrigin.y - PIVOT_CROSS_SIZE), ImVec2(vOrigin.x, vOrigin.y + PIVOT_CROSS_SIZE), PREVIEW_PIVOT, 2.f);
	pDrawList->PopClipRect();

	ImGui::End();
}

void CEffectTool::Refresh_PreviewSheets()
{
	const Shared::EFFECT_DESC* pDesc = m_iSelected < m_tTable.vecEffects.size() ? &m_tTable.vecEffects[m_iSelected] : nullptr;
	const bool bChanged = m_iPreviewOf != m_iSelected || m_tPreviewImageDir != m_tTable.ImageDir
		|| (nullptr != pDesc && (pDesc->strNormalImg != m_tNormal.strLoadedImg || pDesc->strAddImg != m_tAdd.strLoadedImg));
	if (!bChanged)
		return;

	m_iPreviewOf = m_iSelected;
	m_tPreviewImageDir = m_tTable.ImageDir;
	m_fAge = 0.f;
	Load_PreviewSheet(m_tNormal, pDesc ? pDesc->strNormalImg : std::string());
	Load_PreviewSheet(m_tAdd, pDesc ? pDesc->strAddImg : std::string());

	// 피벗 기준 Bottom : 두 그림의 아래 끝 중 큰 값을 바닥 점에 (클라는 그림마다 따로 맞춤. 보통 두 그림의 캔버스가 같아 결과가 같다)
	for (PREVIEW_SHEET* pSheet : { &m_tNormal, &m_tAdd })
	{
		if (!pSheet->pSet->Is_Loaded()) continue;
		const bool bBottom = nullptr != pDesc && pDesc->ePivot == Shared::EFFECT_PIVOT::Bottom && pSheet->fBottomY > 0.f;
		pSheet->pSet->Set_PivotOffset(0, bBottom ? static_cast<int32_t>(pSheet->fBottomY) - pSheet->pSet->Get_FilePivotY() : 0);
	}
}

void CEffectTool::Load_PreviewSheet(PREVIEW_SHEET& tSheet, const std::string& strImg)
{
	tSheet.strLoadedImg = strImg;
	tSheet.strError.clear();
	tSheet.fBottomY = 0.f;
	tSheet.pSet->Unload();
	if (strImg.empty())
		return;

	const path tJson = (m_tTable.ImageDir / From_Utf8(strImg)).concat(EXT_SPRITE);
	std::string strError;
	if (!tSheet.pSet->Load(tJson.wstring(), &strError))
	{
		tSheet.strError = "그림을 못 읽음: " + strImg + " // " + strError;
		return;
	}
	tSheet.fBottomY = Read_BottomY(tJson);
}

bool CEffectTool::Pick_Image(std::string& strOutImg)
{
	wstring wstrPicked;
	if (!Pick_File(false, FILTER_SPRITE, L"sprite.json 고르기", m_tTable.ImageDir, wstrPicked))
		return false;
	if (!Ends_With(wstrPicked, EXT_SPRITE))
	{
		m_strMessage = "sprite.json 이 아닙니다";
		return false;
	}

	// 이미지 폴더 기준 상대 이름 (확장자 없이). 폴더 밖이면 상대 경로(../)로 적는다
	const wstring wstrNoExt = wstrPicked.substr(0, wstrPicked.size() - wcslen(EXT_SPRITE));
	std::error_code tError;
	const path tRelative = std::filesystem::relative(path(wstrNoExt), std::filesystem::absolute(m_tTable.ImageDir, tError), tError);
	if (tError || tRelative.empty())
	{
		m_strMessage = "이미지 폴더 기준 경로를 만들지 못했습니다";
		return false;
	}
	strOutImg = To_Utf8(tRelative.generic_wstring());
	return true;
}

void CEffectTool::Scan_Usage()
{
	m_vecUsage.clear();
	m_strUsageError.clear();
	if (m_tFilePath.empty())
		return;

	// 보스 파일은 이 표 파일의 옆 폴더 ../Boss 에 있다 (Data/{Boss,Effect,Hazard} 묶음 규칙)
	const path tBossDir = (m_tFilePath.parent_path() / L"../Boss").lexically_normal();
	std::error_code tError;
	if (!std::filesystem::is_directory(tBossDir, tError))
		return;

	const path tMyPath = std::filesystem::weakly_canonical(m_tFilePath, tError);
	for (const auto& tEntry : std::filesystem::directory_iterator(tBossDir, tError))
	{
		if (!Ends_With(tEntry.path().wstring(), L".boss.json")) continue;

		std::string strError;
		const std::optional<Shared::BOSS_FILE> optBoss = Shared::Load_BossFile(tEntry.path(), &strError);
		if (!optBoss)
		{
			m_strUsageError = strError;
			continue;
		}
		const path tEffectPath = std::filesystem::weakly_canonical(tEntry.path().parent_path() / From_Utf8(optBoss->strEffectFile), tError);
		if (tEffectPath != tMyPath) continue;

		const std::string strBossName = To_Utf8(tEntry.path().filename());
		for (const Shared::PICKUP_PRESET& tPickup : optBoss->vecPickups)
		{
			if (!tPickup.strVisualId.empty())		m_vecUsage.emplace_back(tPickup.strVisualId, strBossName + " 줍기 " + tPickup.strId + " (visual)");
			if (!tPickup.strEndEffectId.empty())	m_vecUsage.emplace_back(tPickup.strEndEffectId, strBossName + " 줍기 " + tPickup.strId + " (endEffect)");
		}

		const path tHazardPath = (tEntry.path().parent_path() / From_Utf8(optBoss->strHazardFile)).lexically_normal();
		const std::optional<std::vector<Shared::HAZARD_PRESET>> optHazards = Shared::Load_HazardFile(tHazardPath, &strError);
		if (!optHazards)
		{
			m_strUsageError = strError;
			continue;
		}
		const std::string strHazardName = To_Utf8(tHazardPath.filename());
		for (const Shared::HAZARD_PRESET& tPreset : *optHazards)
		{
			if (!tPreset.strSpawnEffectId.empty())	m_vecUsage.emplace_back(tPreset.strSpawnEffectId, strHazardName + " 장판 " + tPreset.strId + " (spawnEffect)");
			if (!tPreset.strImpactEffectId.empty())	m_vecUsage.emplace_back(tPreset.strImpactEffectId, strHazardName + " 장판 " + tPreset.strId + " (impactEffect)");
			if (!tPreset.strProjectileEffectId.empty())	m_vecUsage.emplace_back(tPreset.strProjectileEffectId, strHazardName + " 장판 " + tPreset.strId + " (projectileEffect)");
		}
	}
}

bool CEffectTool::Is_IdUnique(const std::string& strId, size_t iExcept) const
{
	for (size_t i = 0; i < m_tTable.vecEffects.size(); ++i)
		if (i != iExcept && m_tTable.vecEffects[i].strId == strId)
			return false;
	return true;
}

int32_t CEffectTool::Get_PreviewFrameCount() const
{
	int32_t iCount = 0;
	if (m_tNormal.pSet && m_tNormal.pSet->Is_Loaded())	iCount = (std::max)(iCount, m_tNormal.pSet->Get_FrameCount());
	if (m_tAdd.pSet && m_tAdd.pSet->Is_Loaded())		iCount = (std::max)(iCount, m_tAdd.pSet->Get_FrameCount());
	return iCount;
}

void CEffectTool::Free()
{
	__super::Free();

	Safe_Release(m_tNormal.pSet);
	Safe_Release(m_tAdd.pSet);
}
