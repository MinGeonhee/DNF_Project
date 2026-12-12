#include "pch.h"
#include "CPackTool.h"

#include "Oodle.h"		// OodleAvailable (ooz 없이 빌드됐는지 알림)

#include <shobjidl.h>	// IFileOpenDialog (파일, 폴더 고르기)
#include <shellapi.h>	// ShellExecuteW (출력 폴더 열기), DragAcceptFiles (탐색기에서 끌어다 놓기)

USING(Tool)

namespace
{
	constexpr const char*	WINDOW_SETTING	= "패킹 설정##Packer";
	constexpr const char*	WINDOW_PREVIEW	= "미리보기##Packer";
	constexpr const char*	WINDOW_RESULT	= "결과##Packer";

	constexpr ImU32			COLOR_ERROR_TEXT	= IM_COL32(255, 110, 110, 255);
	constexpr ImU32			COLOR_DONE_TEXT		= IM_COL32(140, 220, 140, 255);

	// 출력 폴더가 비어 있을 때 제안하는 곳 (작업 폴더 DNF_Tool/Default 기준). 클래스 폴더는 사용자가 고른다
	constexpr const wchar_t*	DEFAULT_OUTPUT_DIR	= L"../../Resource/Avatar";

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

	// ===== 탐색기에서 끌어다 놓기 =====
	// 창 프로시저(DNF_Tool.cpp)를 고치지 않고 이 툴이 WM_DROPFILES만 가로챈다. 받은 경로는 다음 Draw_Windows가 꺼내 쓴다.
	// 헤더가 아니라 이 .cpp 안의 변수라 exe에 하나만 있다
	WNDPROC					s_pPrevWndProc = nullptr;
	std::vector<wstring>	s_vecDroppedPaths;

	LRESULT CALLBACK Drop_WndProc(HWND hWnd, UINT iMessage, WPARAM wParam, LPARAM lParam)
	{
		if (WM_DROPFILES == iMessage)
		{
			const HDROP hDrop = reinterpret_cast<HDROP>(wParam);
			const UINT iCount = DragQueryFileW(hDrop, 0xFFFFFFFF, nullptr, 0);
			for (UINT i = 0; i < iCount; ++i)
			{
				wchar_t szPath[MAX_PATH]{};
				if (DragQueryFileW(hDrop, i, szPath, MAX_PATH) > 0)
					s_vecDroppedPaths.emplace_back(szPath);
			}
			DragFinish(hDrop);
			return 0;
		}
		return CallWindowProcW(s_pPrevWndProc, hWnd, iMessage, wParam, lParam);
	}

	std::string To_Lower(std::string strText)
	{
		for (char& chText : strText)
			chText = static_cast<char>(tolower(static_cast<unsigned char>(chText)));
		return strText;
	}

	// 고르기 창 (Windows 기본). 취소하면 false.
	// bPickFolders: 폴더를 고른다 (false면 NPK 파일). bMultiSelect면 여러 개를 고를 수 있다
	bool Pick_Paths(bool bPickFolders, bool bMultiSelect, const wstring& wstrStartDir, std::vector<wstring>& vecOutPaths)
	{
		ComPtr<IFileOpenDialog> pDialog;
		if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pDialog))))
			return false;

		DWORD iOptions = 0;
		pDialog->GetOptions(&iOptions);
		iOptions |= FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR;	// NOCHANGEDIR: 작업 폴더가 바뀌면 상대 경로가 깨진다
		if (bPickFolders)
			iOptions |= FOS_PICKFOLDERS;
		else
		{
			iOptions |= FOS_FILEMUSTEXIST;
			static const COMDLG_FILTERSPEC arrFilters[] = { { L"NPK (*.npk)", L"*.npk" }, { L"모든 파일", L"*.*" } };
			pDialog->SetFileTypes(ARRAYSIZE(arrFilters), arrFilters);
		}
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
				vecOutPaths.emplace_back(pPath);
				CoTaskMemFree(pPath);
			}
		}
		return !vecOutPaths.empty();
	}

	// ===== 패널 (TOOL.md 3절: 패널은 함수, 필요한 상태만 인자로) =====

	// NPK 입력: [NPK 열기...], 이름 필터, IMG 체크 목록. NPK를 새로 골랐으면 그 경로를 wstrOutPicked에 넣고 true (여는 것은 툴이 한다)
	bool Draw_NpkPanel(PACK_NPK_UI& tUI, wstring& wstrOutPicked)
	{
		bool bPicked = false;
		ImGui::SeparatorText("입력 (NPK 파일)");
		ImGui::TextDisabled("탐색기에서 NPK 파일을 이 창으로 끌어다 놓아도 열린다");

		if (ImGui::Button("NPK 열기..."))
		{
			std::vector<wstring> vecPicked;
			const wstring wstrStart = tUI.wstrPath.empty() ? wstring() : path(tUI.wstrPath).parent_path().wstring();
			if (Pick_Paths(false, false, wstrStart, vecPicked))
			{
				wstrOutPicked = vecPicked.front();
				bPicked = true;
			}
		}
		ImGui::SetItemTooltip("원작 ImagePacks2 폴더의 NPK 하나를 연다 (예: sprite_character_..._avatar_skin.NPK)");
		ImGui::SameLine();
		if (tUI.wstrPath.empty())
			ImGui::TextDisabled("열지 않음");
		else
		{
			ImGui::TextUnformatted(Wide_To_Utf8(path(tUI.wstrPath).filename().wstring()).c_str());
			ImGui::SetItemTooltip("%s", Wide_To_Utf8(tUI.wstrPath).c_str());
		}
		if (!tUI.strError.empty())
			ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "%s", tUI.strError.c_str());
		if (!OodleAvailable())
		{
			ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "ooz 없이 빌드됨: Oodle로 압축된 IMG는 패킹에 실패한다");
			ImGui::SetItemTooltip("Library/ooz 폴더에 ooz 소스를 넣고 다시 빌드한다 (팀 안에서 따로 받는다)");
		}
		if (tUI.wstrPath.empty())
			return bPicked;

		// 이름 필터에 걸린 줄만 보여 준다. 체크 버튼들도 보이는 줄에만 적용한다
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.f);
		ImGui::InputTextWithHint("##Filter", "이름 필터 (예: hair0000)", tUI.szFilter, sizeof(tUI.szFilter));
		const std::string strFilter = To_Lower(tUI.szFilter);
		std::vector<int32_t> vecVisible;
		int32_t iCheckedCount = 0;
		for (int32_t i = 0; i < static_cast<int32_t>(tUI.vecRows.size()); ++i)
		{
			iCheckedCount += tUI.vecRows[i].bChecked ? 1 : 0;
			if (strFilter.empty() || std::string::npos != tUI.vecRows[i].strLowerPath.find(strFilter))
				vecVisible.push_back(i);
		}

		ImGui::SameLine();
		if (ImGui::Button("보이는 것 체크"))
		{
			for (int32_t iRow : vecVisible)
				tUI.vecRows[iRow].bChecked = true;
		}
		ImGui::SameLine();
		if (ImGui::Button("보이는 것 해제"))
		{
			for (int32_t iRow : vecVisible)
				tUI.vecRows[iRow].bChecked = false;
		}
		ImGui::SameLine();
		ImGui::TextDisabled("IMG %d개 중 %d개 보임, %d개 체크", static_cast<int32_t>(tUI.vecRows.size()), static_cast<int32_t>(vecVisible.size()), iCheckedCount);

		const float fListHeight = ImGui::GetTextLineHeightWithSpacing() * 14.f;
		if (ImGui::BeginTable("##ImgList", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingFixedFit, ImVec2(0.f, fListHeight)))
		{
			ImGui::TableSetupScrollFreeze(0, 1);
			ImGui::TableSetupColumn("##Check");
			ImGui::TableSetupColumn("이름", ImGuiTableColumnFlags_WidthStretch);
			ImGui::TableSetupColumn("버전");
			ImGui::TableSetupColumn("프레임");
			ImGui::TableHeadersRow();

			// 보이는 줄만 그린다. IMG 요약(버전, 프레임 수)도 그때 처음 읽는다
			ImGuiListClipper tClipper;
			tClipper.Begin(static_cast<int32_t>(vecVisible.size()));
			while (tClipper.Step())
			{
				for (int32_t i = tClipper.DisplayStart; i < tClipper.DisplayEnd; ++i)
				{
					const int32_t iRow = vecVisible[static_cast<size_t>(i)];
					PACK_NPK_UI::ROW& tRow = tUI.vecRows[static_cast<size_t>(iRow)];
					if (!tRow.bInfoLoaded)
					{
						tRow.tInfo = tUI.tSource.Get_ImgInfo(tRow.iEntry);
						tRow.bInfoLoaded = true;
					}

					ImGui::PushID(tRow.iEntry);
					ImGui::TableNextRow();

					// 풀 수 없는 IMG(Ver1 등)는 체크할 수 없게 회색으로 두고 이유를 툴팁에
					ImGui::BeginDisabled(!tRow.tInfo.bSupported);
					ImGui::TableNextColumn();
					ImGui::Checkbox("##Checked", &tRow.bChecked);
					ImGui::TableNextColumn();
					if (ImGui::Selectable(tRow.strName.c_str(), iRow == tUI.iSelectedRow))
						tUI.iSelectedRow = iRow;
					ImGui::EndDisabled();
					ImGui::SetItemTooltip("%s%s%s", tUI.tSource.Get_EntryPath(tRow.iEntry).c_str(),
						tRow.tInfo.bSupported ? "" : "\n", tRow.tInfo.strReason.c_str());

					ImGui::TableNextColumn();
					if (tRow.tInfo.bSupported)
						ImGui::Text("Ver%d", tRow.tInfo.iVersion);
					else
						ImGui::TextDisabled("-");
					ImGui::TableNextColumn();
					if (tRow.tInfo.bSupported)
						ImGui::Text("%d", tRow.tInfo.iFrameCount);

					ImGui::PopID();
				}
			}
			ImGui::EndTable();
		}
		if (!tUI.vecRows.empty() && vecVisible.empty())
			ImGui::TextDisabled("필터에 맞는 IMG가 없습니다.");
		return bPicked;
	}

	// 출력 폴더와 패킹 옵션. bCanFindPivot: [발밑 자동 찾기]가 잴 IMG가 있는지. 그 버튼을 눌렀으면 true (재는 것은 툴이 한다)
	bool Draw_OptionPanel(SPRITE_PACK_DESC& tDesc, bool bCanFindPivot, const std::string& strPivotMessage)
	{
		bool bFindPivot = false;
		ImGui::SeparatorText("출력");

		if (ImGui::Button("출력 폴더..."))
		{
			std::vector<wstring> vecPicked;
			if (Pick_Paths(true, false, tDesc.wstrOutputDir, vecPicked))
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
		ImGui::SetItemTooltip("캔버스 안 발밑 위치 (아처 몸체 250,323). 음수면 캔버스 가운데.\n"
			"한 캐릭터의 파츠는 모두 몸체와 같은 값으로 패킹한다");

		ImGui::SameLine();
		ImGui::BeginDisabled(!bCanFindPivot);
		if (ImGui::Button("발밑 자동 찾기"))
			bFindPivot = true;
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("목록에서 클릭한 줄(없으면 체크한 첫 IMG)의 가장 앞 프레임에서 발끝을 잰다. 가로는 캔버스 가운데.\n"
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

		ImGui::SeparatorText("내보내기 방식");

		int32_t iTrim = static_cast<int32_t>(tDesc.eTrim);
		ImGui::SetNextItemWidth(fFieldWidth * 2.f);
		if (ImGui::Combo("여백 제거", &iTrim, "안 함 (캔버스 그대로)\0프레임마다 (용량 최소)\0모든 프레임 공통 영역 (정렬 유지)\0크기 직접 지정\0"))
			tDesc.eTrim = static_cast<PACK_TRIM>(iTrim);
		ImGui::SetItemTooltip("프레임 하나가 차지하는 칸을 어떻게 잡을지. 오른쪽 미리보기의 밝은 네모가 그 칸이다.\n"
			"안 함: 칸 = 캔버스 전체 (예: 500x500)\n"
			"프레임마다: 칸 = 그 프레임의 그림에 딱 맞게. 게임에 넣을 리소스는 이것\n"
			"공통 영역: 모든 프레임의 그림을 다 덮는 가장 작은 네모 하나를 모든 프레임이 같이 쓴다.\n"
			"    칸 크기가 모두 같고 캐릭터가 칸 안 같은 자리에 있어, 다른 프로그램에서 같은 간격으로 자르면 바로 애니메이션이 된다\n"
			"직접 지정: 캔버스 가운데를 중심으로 한 (가로 x 세로). 칸 밖으로 나가는 그림은 잘린다");
		if (PACK_TRIM::CUSTOM == tDesc.eTrim)
		{
			int32_t arrSize[2] = { tDesc.iCustomWidth, tDesc.iCustomHeight };
			ImGui::SetNextItemWidth(fFieldWidth);
			if (ImGui::InputInt2("가로 x 세로", arrSize))
			{
				tDesc.iCustomWidth = std::clamp(arrSize[0], 1, CSpritePacker::MAX_PAGE_SIZE);
				tDesc.iCustomHeight = std::clamp(arrSize[1], 1, CSpritePacker::MAX_PAGE_SIZE);
			}
		}

		ImGui::Checkbox("개별 PNG로 내보내기", &tDesc.bSeparatePng);
		ImGui::SetItemTooltip("끔(기본): 시트 PNG로 묶는다.\n"
			"켬: <출력 폴더>/<IMG이름>/frame_번호.png로 칸마다 한 장씩. 페이지 크기, 간격, 세로 정렬은 쓰지 않는다");

		ImGui::BeginDisabled(tDesc.bSeparatePng);
		int32_t iVAlign = static_cast<int32_t>(tDesc.eVAlign);
		ImGui::SetNextItemWidth(fFieldWidth);
		if (ImGui::Combo("세로 정렬", &iVAlign, "위\0가운데\0아래\0"))
			tDesc.eVAlign = static_cast<PACK_VALIGN>(iVAlign);
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("시트의 한 줄 안에서 높이가 다른 칸을 어디에 맞출지 (시트 PNG의 모양만 바뀐다)");
		return bFindPivot;
	}

	// 클릭한 IMG의 프레임 하나를 "지금 옵션으로 내보내면 그 프레임이 차지할 칸" 위에 그린다.
	// 창 전체 = 큰 도화지(어두움), 그 가운데에 칸(밝은 네모), 칸 안 제자리에 그림. 칸 밖으로 나가는 그림은 내보낼 때처럼 잘려 보인다
	void Draw_PreviewPanel(PACK_PREVIEW_UI& tUI, const SPRITE_PACK_DESC& tDesc)
	{
		if (tUI.iEntry < 0)
		{
			ImGui::TextDisabled("왼쪽 목록에서 IMG 이름을 클릭하면 여기에 그림이 뜹니다.");
			return;
		}
		if (!tUI.strError.empty())
		{
			ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "미리보기 실패: %s", tUI.strError.c_str());
			return;
		}

		const NPK_IMG_DATA& tData = tUI.tData;
		const int32_t iFrameCount = static_cast<int32_t>(tData.vecFrames.size());
		ImGui::Text("%s  Ver%d  캔버스 %dx%d  프레임 %d개 (그림 %d개)", tData.strName.c_str(), tData.iVersion,
			tData.iCanvasWidth, tData.iCanvasHeight, tData.iFrameCount, iFrameCount);
		if (0 == iFrameCount)
			return;

		tUI.iFrame = std::clamp(tUI.iFrame, 0, iFrameCount - 1);
		const NPK_FRAME& tFrame = tData.vecFrames[static_cast<size_t>(tUI.iFrame)];
		const PACK_RECT tCell = CSpritePacker::Get_CellRect(tDesc, tData.iCanvasWidth, tData.iCanvasHeight, tUI.tCommon,
			{ tFrame.iLeft, tFrame.iTop, tFrame.iWidth, tFrame.iHeight });

		// 빈 번호는 건너뛴다 (슬라이더는 그림이 있는 프레임 순번, 글자는 원작 번호)
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14.f);
		char szLabel[32];
		std::snprintf(szLabel, sizeof(szLabel), "frame_%d", tFrame.iIndex);
		ImGui::SliderInt("##Frame", &tUI.iFrame, 0, iFrameCount - 1, szLabel);
		ImGui::SameLine();
		if (ImGui::ArrowButton("##Prev", ImGuiDir_Left))
			tUI.iFrame = (tUI.iFrame + iFrameCount - 1) % iFrameCount;
		ImGui::SameLine();
		if (ImGui::ArrowButton("##Next", ImGuiDir_Right))
			tUI.iFrame = (tUI.iFrame + 1) % iFrameCount;
		ImGui::SameLine();
		if (ImGui::Button(tUI.bPlaying ? "정지" : "재생"))
		{
			tUI.bPlaying = !tUI.bPlaying;
			tUI.fPlayTime = 0.f;
		}
		ImGui::SameLine();
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 5.f);
		if (ImGui::InputInt("fps", &tUI.iPlayFps, 0))
			tUI.iPlayFps = std::clamp(tUI.iPlayFps, 1, 60);
		ImGui::SetItemTooltip("미리보기 재생 속도. 저장되지 않고 내보내는 결과와도 무관하다");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.f);
		ImGui::SliderFloat("배율", &tUI.fZoom, 0.5f, 4.f, "%.1f");
		ImGui::Text("내보낼 칸 %dx%d (캔버스 안 위치 %d,%d)  /  그림 조각 %dx%d", tCell.iWidth, tCell.iHeight, tCell.iX, tCell.iY, tFrame.iWidth, tFrame.iHeight);

		if (ImGui::BeginChild("##Paper", ImVec2(0.f, 0.f), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar))
		{
			// 도화지: 창 전체. 칸이 창보다 크면 칸 크기만큼 늘어나 스크롤된다
			const ImVec2 vAvail = ImGui::GetContentRegionAvail();
			const ImVec2 vCellSize(tCell.iWidth * tUI.fZoom, tCell.iHeight * tUI.fZoom);
			const ImVec2 vPaperSize((std::max)(vAvail.x, vCellSize.x), (std::max)(vAvail.y, vCellSize.y));
			const ImVec2 vPaperMin = ImGui::GetCursorScreenPos();
			const ImVec2 vPaperMax(vPaperMin.x + vPaperSize.x, vPaperMin.y + vPaperSize.y);
			// 칸: 도화지 가운데
			const ImVec2 vCellMin(floorf(vPaperMin.x + (vPaperSize.x - vCellSize.x) * 0.5f), floorf(vPaperMin.y + (vPaperSize.y - vCellSize.y) * 0.5f));
			const ImVec2 vCellMax(vCellMin.x + vCellSize.x, vCellMin.y + vCellSize.y);

			ImDrawList* pDrawList = ImGui::GetWindowDrawList();
			pDrawList->AddRectFilled(vPaperMin, vPaperMax, IM_COL32(24, 24, 28, 255));
			pDrawList->AddRectFilled(vCellMin, vCellMax, IM_COL32(58, 58, 66, 255));
			if (tUI.pFrameSRV && tUI.iTextureFrame == tUI.iFrame)
			{
				// 그림 조각은 칸의 왼쪽 위에서 (조각 위치 - 칸 위치)만큼 떨어진 곳
				const ImVec2 vMin(vCellMin.x + (tFrame.iLeft - tCell.iX) * tUI.fZoom, vCellMin.y + (tFrame.iTop - tCell.iY) * tUI.fZoom);
				const ImVec2 vMax(vMin.x + tFrame.iWidth * tUI.fZoom, vMin.y + tFrame.iHeight * tUI.fZoom);
				pDrawList->PushClipRect(vCellMin, vCellMax, true);
				pDrawList->AddImage(ImTextureRef(reinterpret_cast<ImTextureID>(tUI.pFrameSRV.Get())), vMin, vMax);
				pDrawList->PopClipRect();
			}
			pDrawList->AddRect(vCellMin, vCellMax, IM_COL32(150, 150, 165, 255));
			ImGui::Dummy(vPaperSize);   // 스크롤 영역 확보
		}
		ImGui::EndChild();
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
		ImGui::TextDisabled("확인: Animation 탭 → 스프라이트 창 [레이어 추가...]로 만든 sprite.json을 연다");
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
	// 고르기 창(IFileOpenDialog)과 PNG 쓰기(WIC)는 COM이 필요하다.
	// 이미 다른 모드로 초기화돼 있으면(RPC_E_CHANGED_MODE) 그대로 쓰고, 이 툴이 올린 몫이 없으니 내리지 않는다
	const HRESULT hResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
	m_bComInitialized = SUCCEEDED(hResult);
	if (FAILED(hResult) && RPC_E_CHANGED_MODE != hResult)
		return E_FAIL;

	m_pDevice = tContext.pDevice;

	// 끌어다 놓기 받기 (Free에서 되돌린다). 툴을 관리자 권한으로 띄우면 탐색기에서 놓을 수 없다 (Windows 제약)
	if (nullptr == s_pPrevWndProc)
	{
		s_pPrevWndProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(g_hWnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(Drop_WndProc)));
		DragAcceptFiles(g_hWnd, TRUE);
	}

	return S_OK;
}

void CPackTool::Draw_Windows()
{
	// 끌어다 놓은 파일: 처음 나오는 NPK 하나를 연다
	if (!s_vecDroppedPaths.empty())
	{
		const auto iter = std::find_if(s_vecDroppedPaths.begin(), s_vecDroppedPaths.end(),
			[](const wstring& wstrPath) { return 0 == _wcsicmp(path(wstrPath).extension().c_str(), L".npk"); });
		if (s_vecDroppedPaths.end() != iter)
			Open_Npk(*iter);
		else
			m_tNpkUI.strError = "끌어다 놓은 것이 NPK 파일이 아닙니다.";
		s_vecDroppedPaths.clear();
	}

	if (ImGui::Begin(WINDOW_SETTING))
	{
		wstring wstrPicked;
		if (Draw_NpkPanel(m_tNpkUI, wstrPicked))
			Open_Npk(wstrPicked);

		bool bHasChecked = false;
		for (const PACK_NPK_UI::ROW& tRow : m_tNpkUI.vecRows)
			bHasChecked = bHasChecked || tRow.bChecked;

		if (Draw_OptionPanel(m_tDesc, bHasChecked || m_tNpkUI.iSelectedRow >= 0, m_strPivotMessage))
			Find_Pivot();

		ImGui::Separator();
		const bool bCanPack = bHasChecked && !m_tDesc.wstrOutputDir.empty();
		ImGui::BeginDisabled(!bCanPack);
		if (ImGui::Button("패킹", ImVec2(ImGui::GetFontSize() * 8.f, 0.f)))
		{
			SPRITE_PACK_DESC tRunDesc = m_tDesc;
			tRunDesc.wstrNpkPath = m_tNpkUI.wstrPath;
			for (const PACK_NPK_UI::ROW& tRow : m_tNpkUI.vecRows)
			{
				if (tRow.bChecked)
					tRunDesc.vecNpkEntries.push_back(tRow.iEntry);
			}

			// 동기 실행: 큰 시트는 몇 초 걸릴 수 있다 (그동안 화면이 멈춘다)
			m_tResultUI.tReport = CSpritePacker::Pack(tRunDesc);
			m_tResultUI.bHasResult = true;
		}
		ImGui::EndDisabled();
		if (!bCanPack)
		{
			ImGui::SameLine();
			ImGui::TextDisabled("IMG를 체크하고 출력 폴더를 고르세요");
		}
	}
	ImGui::End();

	Update_Preview();
	if (ImGui::Begin(WINDOW_PREVIEW))
		Draw_PreviewPanel(m_tPreviewUI, m_tDesc);
	ImGui::End();

	if (ImGui::Begin(WINDOW_RESULT))
		Draw_ResultPanel(m_tResultUI, m_tDesc.wstrOutputDir);
	ImGui::End();
}

void CPackTool::Build_DefaultLayout(ImGuiID iDockspaceID)
{
	// 왼쪽 45% 패킹 설정 | 오른쪽 위 미리보기, 아래 결과
	ImGuiID iLeftID = 0, iRightID = 0, iPreviewID = 0, iResultID = 0;
	ImGui::DockBuilderSplitNode(iDockspaceID, ImGuiDir_Left, 0.45f, &iLeftID, &iRightID);
	ImGui::DockBuilderSplitNode(iRightID, ImGuiDir_Up, 0.7f, &iPreviewID, &iResultID);
	ImGui::DockBuilderDockWindow(WINDOW_SETTING, iLeftID);
	ImGui::DockBuilderDockWindow(WINDOW_PREVIEW, iPreviewID);
	ImGui::DockBuilderDockWindow(WINDOW_RESULT, iResultID);
}

void CPackTool::Open_Npk(const wstring& wstrNpkPath)
{
	// 실패하면 이전에 열어 둔 NPK와 목록을 그대로 둔다 (CNpkSource::Open이 성공했을 때만 바꾼다)
	m_tNpkUI.strError.clear();
	if (!m_tNpkUI.tSource.Open(wstrNpkPath, m_tNpkUI.strError))
	{
		m_tNpkUI.strError = "열기 실패: " + m_tNpkUI.strError;
		return;
	}

	m_tNpkUI.wstrPath = wstrNpkPath;
	m_tNpkUI.iSelectedRow = -1;
	m_tPreviewUI = PACK_PREVIEW_UI{};	// 이전 NPK의 그림을 내린다
	m_tNpkUI.vecRows.clear();
	for (int32_t i = 0; i < m_tNpkUI.tSource.Get_EntryCount(); ++i)
	{
		if (!m_tNpkUI.tSource.Is_Img(i))	// ogg 등은 목록에 넣지 않는다
			continue;

		const std::string& strPath = m_tNpkUI.tSource.Get_EntryPath(i);
		const size_t iSlash = strPath.find_last_of("/\\");

		PACK_NPK_UI::ROW tRow;
		tRow.iEntry = i;
		tRow.strName = std::string::npos == iSlash ? strPath : strPath.substr(iSlash + 1);
		tRow.strLowerPath = To_Lower(strPath);
		m_tNpkUI.vecRows.push_back(std::move(tRow));
	}

	// 출력 폴더를 아직 안 골랐으면 리소스 폴더를 제안한다 (클래스 폴더는 [출력 폴더...]로 고른다)
	if (m_tDesc.wstrOutputDir.empty())
	{
		std::error_code tError;
		const path tDefault = std::filesystem::absolute(DEFAULT_OUTPUT_DIR, tError).lexically_normal();
		if (!tError && is_directory(tDefault, tError))
			m_tDesc.wstrOutputDir = tDefault.wstring();
	}
}

void CPackTool::Find_Pivot()
{
	// 클릭한 줄, 없으면 체크한 첫 IMG
	int32_t iRow = m_tNpkUI.iSelectedRow;
	for (int32_t i = 0; iRow < 0 && i < static_cast<int32_t>(m_tNpkUI.vecRows.size()); ++i)
	{
		if (m_tNpkUI.vecRows[i].bChecked)
			iRow = i;
	}
	if (iRow < 0 || iRow >= static_cast<int32_t>(m_tNpkUI.vecRows.size()))
		return;

	int32_t iPivotX = 0, iPivotY = 0;
	std::string strError;
	if (CSpritePacker::Find_FootPivot(m_tNpkUI.wstrPath, m_tNpkUI.vecRows[iRow].iEntry, iPivotX, iPivotY, strError))
	{
		m_tDesc.iPivotX = iPivotX;
		m_tDesc.iPivotY = iPivotY;
		m_strPivotMessage = m_tNpkUI.vecRows[iRow].strName + " 기준 " + std::to_string(iPivotX) + "," + std::to_string(iPivotY);
	}
	else
		m_strPivotMessage = "실패: " + strError;
}

void CPackTool::Update_Preview()
{
	const bool bHasSelection = m_tNpkUI.iSelectedRow >= 0 && m_tNpkUI.iSelectedRow < static_cast<int32_t>(m_tNpkUI.vecRows.size());
	const int32_t iEntry = bHasSelection ? m_tNpkUI.vecRows[static_cast<size_t>(m_tNpkUI.iSelectedRow)].iEntry : -1;

	// 다른 IMG를 클릭했으면 그 IMG를 푼다 (동기. 큰 IMG는 잠깐 멈춘다)
	if (iEntry != m_tPreviewUI.iEntry)
	{
		// 배율과 재생 상태는 IMG를 바꿔도 유지한다
		const float fZoom = m_tPreviewUI.fZoom;
		const bool bPlaying = m_tPreviewUI.bPlaying;
		const int32_t iPlayFps = m_tPreviewUI.iPlayFps;
		m_tPreviewUI = PACK_PREVIEW_UI{};
		m_tPreviewUI.fZoom = fZoom;
		m_tPreviewUI.bPlaying = bPlaying;
		m_tPreviewUI.iPlayFps = iPlayFps;
		m_tPreviewUI.iEntry = iEntry;
		if (iEntry >= 0)
		{
			m_tNpkUI.tSource.Load_Img(iEntry, 0, m_tPreviewUI.tData, m_tPreviewUI.strError);
			m_tPreviewUI.tCommon = CSpritePacker::Get_CommonRect(m_tPreviewUI.tData);
		}
	}

	const int32_t iFrameCount = static_cast<int32_t>(m_tPreviewUI.tData.vecFrames.size());
	if (m_tPreviewUI.iEntry < 0 || !m_tPreviewUI.strError.empty() || 0 == iFrameCount)
		return;
	// 재생: 텍스처를 만들기 전에 여기서 프레임을 넘긴다 (패널에서 넘기면 한 프레임 동안 그림이 비어 깜빡인다)
	if (m_tPreviewUI.bPlaying)
	{
		m_tPreviewUI.fPlayTime += ImGui::GetIO().DeltaTime;
		const float fFrameTime = 1.f / static_cast<float>(m_tPreviewUI.iPlayFps);
		while (m_tPreviewUI.fPlayTime >= fFrameTime)
		{
			m_tPreviewUI.fPlayTime -= fFrameTime;
			m_tPreviewUI.iFrame = (m_tPreviewUI.iFrame + 1) % iFrameCount;
		}
	}
	m_tPreviewUI.iFrame = std::clamp(m_tPreviewUI.iFrame, 0, iFrameCount - 1);
	if (m_tPreviewUI.iTextureFrame == m_tPreviewUI.iFrame)
		return;

	// 보여 줄 프레임이 바뀌었다: 그 조각만 텍스처로 올린다.
	// 원본 이미지의 일부를 복사 없이 넘긴다 (시작 주소 = 조각의 왼쪽 위, 줄 간격 = 원본 이미지의 한 줄)
	const NPK_FRAME& tFrame = m_tPreviewUI.tData.vecFrames[static_cast<size_t>(m_tPreviewUI.iFrame)];
	m_tPreviewUI.iTextureFrame = m_tPreviewUI.iFrame;
	m_tPreviewUI.pFrameSRV.Reset();

	D3D11_TEXTURE2D_DESC tDesc{};
	tDesc.Width = static_cast<UINT>(tFrame.iWidth);
	tDesc.Height = static_cast<UINT>(tFrame.iHeight);
	tDesc.MipLevels = 1;
	tDesc.ArraySize = 1;
	tDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	tDesc.SampleDesc.Count = 1;
	tDesc.Usage = D3D11_USAGE_IMMUTABLE;
	tDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

	D3D11_SUBRESOURCE_DATA tPixels{};
	tPixels.pSysMem = &tFrame.pSource->vecRGBA[(static_cast<size_t>(tFrame.iSrcY) * tFrame.pSource->iWidth + tFrame.iSrcX) * 4];
	tPixels.SysMemPitch = static_cast<UINT>(tFrame.pSource->iWidth) * 4;

	ComPtr<ID3D11Texture2D> pTexture;
	if (FAILED(m_pDevice->CreateTexture2D(&tDesc, &tPixels, pTexture.GetAddressOf())) ||
		FAILED(m_pDevice->CreateShaderResourceView(pTexture.Get(), nullptr, m_tPreviewUI.pFrameSRV.GetAddressOf())))
		m_tPreviewUI.strError = "텍스처를 만들 수 없음";
}

void CPackTool::Free()
{
	__super::Free();

	// 창 프로시저를 원래대로 (이 툴이 바꿨을 때만)
	if (nullptr != s_pPrevWndProc && IsWindow(g_hWnd))
	{
		DragAcceptFiles(g_hWnd, FALSE);
		SetWindowLongPtrW(g_hWnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(s_pPrevWndProc));
	}
	s_pPrevWndProc = nullptr;

	if (m_bComInitialized)
		CoUninitialize();
}
