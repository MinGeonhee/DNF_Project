#include "pch.h"
#include "CPackTool.h"

#include <shobjidl.h>	// IFileOpenDialog (폴더 고르기)
#include <shellapi.h>	// ShellExecuteW (출력 폴더 열기)

USING(Tool)

namespace
{
	constexpr const char*	WINDOW_SETTING	= "패킹 설정##Packer";
	constexpr const char*	WINDOW_RESULT	= "결과##Packer";

	constexpr ImU32			COLOR_ERROR_TEXT	= IM_COL32(255, 110, 110, 255);
	constexpr ImU32			COLOR_DONE_TEXT		= IM_COL32(140, 220, 140, 255);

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

	// 폴더 고르기 창 (Windows 기본). 취소하면 false. bMultiSelect면 여러 개를 고를 수 있다
	bool Pick_Folders(bool bMultiSelect, const wstring& wstrStartDir, std::vector<wstring>& vecOutDirs)
	{
		ComPtr<IFileOpenDialog> pDialog;
		if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pDialog))))
			return false;

		DWORD iOptions = 0;
		pDialog->GetOptions(&iOptions);
		iOptions |= FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR;	// NOCHANGEDIR: 작업 폴더가 바뀌면 상대 경로가 깨진다
		if (bMultiSelect)
			iOptions |= FOS_ALLOWMULTISELECT;
		pDialog->SetOptions(iOptions);

		if (!wstrStartDir.empty())
		{
			ComPtr<IShellItem> pStartFolder;
			if (SUCCEEDED(SHCreateItemFromParsingName(wstrStartDir.c_str(), nullptr, IID_PPV_ARGS(&pStartFolder))))
				pDialog->SetFolder(pStartFolder.Get());
		}

		if (FAILED(pDialog->Show(g_hWnd)))		// 취소도 실패로 온다
			return false;

		ComPtr<IShellItemArray> pItems;
		if (FAILED(pDialog->GetResults(&pItems)))
			return false;

		DWORD iCount = 0;
		pItems->GetCount(&iCount);
		for (DWORD i = 0; i < iCount; ++i)
		{
			ComPtr<IShellItem> pItem;
			PWSTR pPath = nullptr;
			if (SUCCEEDED(pItems->GetItemAt(i, &pItem)) && SUCCEEDED(pItem->GetDisplayName(SIGDN_FILESYSPATH, &pPath)))
			{
				vecOutDirs.emplace_back(pPath);
				CoTaskMemFree(pPath);
			}
		}
		return !vecOutDirs.empty();
	}

	// ===== 패널 (TOOL.md 3절: 패널은 함수, 필요한 상태만 인자로) =====

	// 입력 폴더 목록: 추가(여러 개), 선택 삭제, 모두 지우기
	void Draw_InputListPanel(std::vector<wstring>& vecInputDirs, int32_t& iSelected)
	{
		ImGui::SeparatorText("입력 (Rabi 출력 IMG 폴더)");

		if (ImGui::Button("폴더 추가..."))
		{
			std::vector<wstring> vecPicked;
			const wstring wstrStart = vecInputDirs.empty() ? wstring() : path(vecInputDirs.back()).parent_path().wstring();
			if (Pick_Folders(true, wstrStart, vecPicked))
			{
				for (const wstring& wstrDir : vecPicked)
				{
					if (vecInputDirs.end() == std::find(vecInputDirs.begin(), vecInputDirs.end(), wstrDir))	// 같은 폴더는 한 번만
						vecInputDirs.push_back(wstrDir);
				}
			}
		}
		ImGui::SetItemTooltip("IMG 하나 = 폴더 하나 (sheet.png + sheet_layout.txt 또는 frame_*.png + trim_offsets.txt). Ctrl, Shift로 여러 개");
		ImGui::SameLine();
		ImGui::BeginDisabled(iSelected < 0 || iSelected >= static_cast<int32_t>(vecInputDirs.size()));
		if (ImGui::Button("선택 삭제"))
		{
			vecInputDirs.erase(vecInputDirs.begin() + iSelected);
			iSelected = (std::min)(iSelected, static_cast<int32_t>(vecInputDirs.size()) - 1);
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::BeginDisabled(vecInputDirs.empty());
		if (ImGui::Button("모두 지우기"))
		{
			vecInputDirs.clear();
			iSelected = -1;
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::TextDisabled("%d개", static_cast<int32_t>(vecInputDirs.size()));

		const float fListHeight = ImGui::GetTextLineHeightWithSpacing() * 8.f;
		if (ImGui::BeginChild("##InputList", ImVec2(0.f, fListHeight), ImGuiChildFlags_Borders))
		{
			if (vecInputDirs.empty())
				ImGui::TextDisabled("[폴더 추가...]로 IMG 폴더를 고르세요.");
			for (int32_t i = 0; i < static_cast<int32_t>(vecInputDirs.size()); ++i)
			{
				ImGui::PushID(i);
				// 목록에는 폴더 이름만, 전체 경로는 툴팁으로
				if (ImGui::Selectable(Wide_To_Utf8(path(vecInputDirs[i]).filename().wstring()).c_str(), i == iSelected))
					iSelected = i;
				ImGui::SetItemTooltip("%s", Wide_To_Utf8(vecInputDirs[i]).c_str());
				ImGui::PopID();
			}
		}
		ImGui::EndChild();
	}

	// 출력 폴더와 패킹 옵션
	// wstrPivotSourceDir: [발밑 자동 찾기]가 잴 폴더 (없으면 빈 문자열). strPivotMessage: 그 결과 한 줄
	void Draw_OptionPanel(SPRITE_PACK_DESC& tDesc, const wstring& wstrPivotSourceDir, std::string& strPivotMessage)
	{
		ImGui::SeparatorText("출력");

		if (ImGui::Button("출력 폴더..."))
		{
			std::vector<wstring> vecPicked;
			if (Pick_Folders(false, tDesc.wstrOutputDir, vecPicked))
				tDesc.wstrOutputDir = vecPicked.front();
		}
		ImGui::SameLine();
		if (tDesc.wstrOutputDir.empty())
			ImGui::TextDisabled("고르지 않음");
		else
			ImGui::TextUnformatted(Wide_To_Utf8(tDesc.wstrOutputDir).c_str());
		ImGui::TextDisabled("<IMG이름>.sprite.json + <IMG이름>_<장>.png가 이 폴더에 같이 생긴다 (같은 이름은 덮어씀)");

		ImGui::SeparatorText("옵션");
		const float fFieldWidth = ImGui::GetFontSize() * 10.f;

		int32_t arrPivot[2] = { tDesc.iPivotX, tDesc.iPivotY };
		ImGui::SetNextItemWidth(fFieldWidth);
		if (ImGui::InputInt2("피벗", arrPivot))
		{
			tDesc.iPivotX = arrPivot[0];
			tDesc.iPivotY = arrPivot[1];
		}
		ImGui::SetItemTooltip("캔버스 안 발밑 위치 (아처 몸체 250,323). 음수면 캔버스 가운데");

		ImGui::SameLine();
		ImGui::BeginDisabled(wstrPivotSourceDir.empty());
		if (ImGui::Button("발밑 자동 찾기"))
		{
			int32_t iPivotX = 0, iPivotY = 0;
			std::string strError;
			if (CSpritePacker::Find_FootPivot(wstrPivotSourceDir, iPivotX, iPivotY, strError))
			{
				tDesc.iPivotX = iPivotX;
				tDesc.iPivotY = iPivotY;
				strPivotMessage = Wide_To_Utf8(path(wstrPivotSourceDir).filename().wstring()) + " 기준 " + std::to_string(iPivotX) + "," + std::to_string(iPivotY);
			}
			else
				strPivotMessage = "실패: " + strError;
		}
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("목록에서 고른 폴더(없으면 첫 폴더)의 가장 앞 프레임에서 발끝을 잰다. 가로는 캔버스 가운데.\n"
			"몸체 IMG로만 잰다 (상의, 무기는 맨 아래가 발이 아님). 발끝 기준이라 지면은 보통 2~3픽셀 위");
		if (!strPivotMessage.empty())
		{
			ImGui::SameLine();
			ImGui::TextDisabled("%s", strPivotMessage.c_str());
		}

		ImGui::SetNextItemWidth(fFieldWidth);
		if (ImGui::InputInt("페이지 크기", &tDesc.iPageSize, 256, 1024))
			tDesc.iPageSize = std::clamp(tDesc.iPageSize, CSpritePacker::MIN_PAGE_SIZE, CSpritePacker::MAX_PAGE_SIZE);
		ImGui::SetItemTooltip("시트 한 장의 최대 가로, 세로. 넘치면 시트가 여러 장으로 나뉜다 (불러오기는 그대로 동작)");

		ImGui::SetNextItemWidth(fFieldWidth);
		if (ImGui::InputInt("간격", &tDesc.iPadding, 1, 1))
			tDesc.iPadding = std::clamp(tDesc.iPadding, 0, CSpritePacker::MAX_PADDING);
		ImGui::SetItemTooltip("프레임 사이 빈 픽셀 (옆 프레임이 번져 보이지 않게)");
	}

	// 결과 로그. 성공 줄은 초록, 실패 줄은 빨강
	void Draw_ResultPanel(const PACK_RESULT_UI& tResultUI, const wstring& wstrOutputDir)
	{
		if (!tResultUI.bHasResult)
		{
			ImGui::TextDisabled("아직 패킹하지 않았습니다.");
			return;
		}

		const SPRITE_PACK_REPORT& tReport = tResultUI.tReport;
		ImGui::Text("성공 %d, 실패 %d", tReport.iSucceeded, tReport.iFailed);
		ImGui::SameLine();
		ImGui::BeginDisabled(wstrOutputDir.empty());
		if (ImGui::SmallButton("출력 폴더 열기"))
			ShellExecuteW(g_hWnd, L"open", wstrOutputDir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
		ImGui::EndDisabled();
		ImGui::TextDisabled("확인: Animation 탭 → 스프라이트 창 [열기...]로 만든 sprite.json을 연다");
		ImGui::Separator();

		if (ImGui::BeginChild("##ResultLog"))
		{
			for (const std::string& strLine : tReport.vecLines)
			{
				const bool bFailed = 0 == strLine.rfind("[실패]", 0);
				ImGui::PushStyleColor(ImGuiCol_Text, bFailed ? COLOR_ERROR_TEXT : COLOR_DONE_TEXT);
				ImGui::TextWrapped("%s", strLine.c_str());
				ImGui::PopStyleColor();
			}
		}
		ImGui::EndChild();
	}
}

HRESULT CPackTool::Initialize(const CToolContext& tContext)
{
	// 폴더 고르기 창(IFileOpenDialog)과 PNG 읽기, 쓰기(WIC)는 COM이 필요하다.
	// 이미 다른 모드로 초기화돼 있으면(RPC_E_CHANGED_MODE) 그대로 쓰고, 이 툴이 올린 몫이 없으니 내리지 않는다
	const HRESULT hResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
	m_bComInitialized = SUCCEEDED(hResult);
	if (FAILED(hResult) && RPC_E_CHANGED_MODE != hResult)
		return E_FAIL;

	return S_OK;
}

void CPackTool::Draw_Windows()
{
	if (ImGui::Begin(WINDOW_SETTING))
	{
		Draw_InputListPanel(m_tDesc.vecInputDirs, m_iSelectedInput);
		// 발밑을 잴 폴더: 목록에서 고른 줄, 없으면 첫 줄
		const bool bHasSelection = m_iSelectedInput >= 0 && m_iSelectedInput < static_cast<int32_t>(m_tDesc.vecInputDirs.size());
		const wstring wstrPivotSourceDir = m_tDesc.vecInputDirs.empty() ? wstring() : m_tDesc.vecInputDirs[bHasSelection ? m_iSelectedInput : 0];
		Draw_OptionPanel(m_tDesc, wstrPivotSourceDir, m_strPivotMessage);

		ImGui::Separator();
		const bool bCanPack = !m_tDesc.vecInputDirs.empty() && !m_tDesc.wstrOutputDir.empty();
		ImGui::BeginDisabled(!bCanPack);
		if (ImGui::Button("패킹", ImVec2(ImGui::GetFontSize() * 8.f, 0.f)))
		{
			// 동기 실행: 큰 시트는 몇 초 걸릴 수 있다 (그동안 화면이 멈춘다)
			m_tResultUI.tReport = CSpritePacker::Pack(m_tDesc);
			m_tResultUI.bHasResult = true;
		}
		ImGui::EndDisabled();
		if (!bCanPack)
		{
			ImGui::SameLine();
			ImGui::TextDisabled("입력 폴더와 출력 폴더를 고르세요");
		}
	}
	ImGui::End();

	if (ImGui::Begin(WINDOW_RESULT))
		Draw_ResultPanel(m_tResultUI, m_tDesc.wstrOutputDir);
	ImGui::End();
}

void CPackTool::Build_DefaultLayout(ImGuiID iDockspaceID)
{
	// 왼쪽 55% 패킹 설정 | 오른쪽 결과
	ImGuiID iLeftID = 0, iRightID = 0;
	ImGui::DockBuilderSplitNode(iDockspaceID, ImGuiDir_Left, 0.55f, &iLeftID, &iRightID);
	ImGui::DockBuilderDockWindow(WINDOW_SETTING, iLeftID);
	ImGui::DockBuilderDockWindow(WINDOW_RESULT, iRightID);
}

void CPackTool::Free()
{
	__super::Free();

	if (m_bComInitialized)
		CoUninitialize();
}
