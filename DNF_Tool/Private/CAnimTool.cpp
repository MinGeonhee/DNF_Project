#include "pch.h"
#include "CAnimTool.h"

#include "CToolViewport.h"
#include "CAnimSpriteSet.h"
#include "CToolSpriteRenderer.h"
#include "CToolCharacter.h"
#include "CAnimSpriteComponent.h"
#include "CCharacterFile.h"	// 엔진: character.json 읽기
#include "CClipFile.h"		// 엔진: clip.json 읽기, 쓰기
#include "CActionFile.h"	// 엔진: action.json 읽기, 쓰기
#include "EnumUtils.h"

#include <commdlg.h>	// GetOpenFileNameW (comdlg32.lib는 기본 라이브러리로 링크된다)

USING(Tool)

namespace
{
	// 창 이름: 화면 이름 + "##Animation" (다른 툴의 같은 이름 창과 섞이지 않게)
	constexpr const char*	WINDOW_SCENE	= "Scene##Animation";
	// 창 제목은 "###" 뒤가 ID다: 제목만 바꾸고 ID는 예전 그대로 둬서 저장된 창 배치(imgui.ini)가 유지된다
	constexpr const char*	WINDOW_CLIPS	= "Clip, Action 목록###클립 목록##Animation";
	constexpr const char*	WINDOW_PROPERTY	= "속성###클립 속성##Animation";
	constexpr const char*	WINDOW_SPRITE	= "스프라이트##Animation";
	constexpr const char*	WINDOW_TRACK	= "트랙##Animation";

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

	// ===== 문서 원본 <-> 파일 값 (엔진 CLIP_DATA, ACTION_DATA). 파일 형식 자체는 엔진 CClipFile, CActionFile만 안다 =====

	// 펼친 프레임 번호 -> 나열 텍스트. 1씩 늘거나 주는 구간은 "a~b"로 묶는다 ("0,1,2,7" -> "0~2, 7")
	std::string Make_FrameText(const std::vector<int32_t>& vecFrames)
	{
		std::vector<ANIM_FRAME_BLOCK> vecBlocks;
		for (size_t i = 0; i < vecFrames.size(); )
		{
			size_t iEnd = i;
			if (i + 1 < vecFrames.size() && 1 == std::abs(vecFrames[i + 1] - vecFrames[i]))
			{
				const int32_t iStep = vecFrames[i + 1] - vecFrames[i];
				while (iEnd + 1 < vecFrames.size() && vecFrames[iEnd + 1] - vecFrames[iEnd] == iStep)
					++iEnd;
			}
			vecBlocks.push_back({ i == iEnd ? ANIM_FRAME_BLOCK::TYPE::SINGLE : ANIM_FRAME_BLOCK::TYPE::RANGE, vecFrames[i], vecFrames[iEnd] });
			i = iEnd + 1;
		}

		CAnimFrameList tList;
		return tList.Set_Blocks(vecBlocks) ? tList.To_Text() : std::string();
	}

	// 이름: 엔진 파일 값은 wstring, 툴 문서는 UTF-8
	std::string To_Utf8(const wstring& wstrText)
	{
		const std::u8string strUtf8 = path(wstrText).u8string();
		return std::string(strUtf8.begin(), strUtf8.end());
	}
	wstring To_Wide(const std::string& strUtf8)
	{
		return path(std::u8string(strUtf8.begin(), strUtf8.end())).wstring();
	}

	// [툴 전용 규칙] Action이 딸린 Clip = 이름이 그 Action 이름의 앞부분인 Clip 중 가장 긴 것 ("ik_Walk_Fast" -> "ik_Walk").
	// 엔진의 action.json에는 Clip 이름이 없어서(서로 모른다) 툴이 이름으로 묶는다. 없으면 빈 문자열
	std::string Find_OwnerClip(const std::vector<ANIM_CLIP_SOURCE>& vecClips, const std::string& strActionName)
	{
		std::string strOwner;
		for (const ANIM_CLIP_SOURCE& tClip : vecClips)
		{
			if (tClip.strName.size() > strOwner.size() && 0 == strActionName.compare(0, tClip.strName.size(), tClip.strName))
				strOwner = tClip.strName;
		}
		return strOwner;
	}

	ANIM_DOCUMENT_DATA From_FileData(const std::vector<Engine::CLIP_DATA>& vecClips, const std::vector<Engine::ACTION_DATA>& vecActions)
	{
		ANIM_DOCUMENT_DATA tData;
		for (const Engine::CLIP_DATA& tClip : vecClips)
		{
			ANIM_CLIP_SOURCE tSource;
			tSource.strName = To_Utf8(tClip.wstrName);
			tSource.strFrameText = Make_FrameText(std::vector<int32_t>(tClip.vecFrames.begin(), tClip.vecFrames.end()));
			tSource.iFrameCount = static_cast<int32_t>(tClip.vecFrames.size());
			tSource.bLoop = tClip.isLoop;
			tSource.iFrameMs = tClip.fFPS > 0.f ? static_cast<int32_t>(std::lround(1000.f / tClip.fFPS)) : CAnimDocument::DEFAULT_FRAME_MS;
			tData.vecClips.push_back(std::move(tSource));
		}
		for (const Engine::ACTION_DATA& tAction : vecActions)
		{
			ANIM_ACTION_SOURCE tSource;
			tSource.strName = To_Utf8(tAction.wstrName);
			tSource.strPreviewClip = Find_OwnerClip(tData.vecClips, tSource.strName);
			for (float fMs : tAction.vecFrameMs)
				tSource.vecFrameMs.push_back(static_cast<int32_t>(std::lround(fMs)));
			tSource.fSpeed = tAction.fSpeedRate;
			tData.vecActions.push_back(std::move(tSource));
		}
		return tData;
	}

	// 나열을 해석할 수 없는 Clip이 있으면 false (펼친 번호를 적을 수 없다)
	bool To_ClipFileData(const ANIM_DOCUMENT_DATA& tData, std::vector<Engine::CLIP_DATA>& vecOutClips, std::string& strOutError)
	{
		for (const ANIM_CLIP_SOURCE& tSource : tData.vecClips)
		{
			CAnimFrameList tList;
			std::string strError;
			if (!tList.Parse(tSource.strFrameText, &strError))
			{
				strOutError = "Clip '" + tSource.strName + "'의 프레임 나열: " + strError;
				return false;
			}

			const std::vector<int32_t> vecFrames = tList.Expand();
			Engine::CLIP_DATA tClip;
			tClip.wstrName = To_Wide(tSource.strName);
			tClip.vecFrames.assign(vecFrames.begin(), vecFrames.end());
			tClip.fFPS = 1000.f / static_cast<float>(tSource.iFrameMs);
			tClip.isLoop = tSource.bLoop;
			vecOutClips.push_back(std::move(tClip));
		}
		return true;
	}

	// 다시 열었을 때 다른 Clip에 묶일 이름의 Action이 있으면 false (이름으로 묶기 때문에 저장 전에 막는다)
	bool To_ActionFileData(const ANIM_DOCUMENT_DATA& tData, std::vector<Engine::ACTION_DATA>& vecOutActions, std::string& strOutError)
	{
		for (const ANIM_ACTION_SOURCE& tSource : tData.vecActions)
		{
			if (Find_OwnerClip(tData.vecClips, tSource.strName) != tSource.strPreviewClip)
			{
				strOutError = "Action '" + tSource.strName + "'의 이름은 딸린 Clip 이름 '" + tSource.strPreviewClip
					+ "'(으)로 시작해야 합니다 (다시 열 때 이름으로 Clip을 찾습니다. 더 긴 이름의 다른 Clip과도 겹치면 안 됩니다)";
				return false;
			}

			Engine::ACTION_DATA tAction;
			tAction.wstrName = To_Wide(tSource.strName);
			tAction.fSpeedRate = tSource.fSpeed;
			tAction.vecFrameMs.assign(tSource.vecFrameMs.begin(), tSource.vecFrameMs.end());
			vecOutActions.push_back(std::move(tAction));
		}
		return true;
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
		if (!tViewUI.strAnimMessage.empty())	// clip.json, action.json 읽기, 저장 결과
			ImGui::TextWrapped("%s", tViewUI.strAnimMessage.c_str());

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

	// 목록 한 줄. 오류가 있으면 빨간 글씨 + (!) + 이유 툴팁으로 목록에서 바로 보이게. 눌렀으면 true
	bool Draw_ListRow(const std::string& strName, const std::string& strError, bool bSelected)
	{
		const bool bError = !strError.empty();
		if (bError)
			ImGui::PushStyleColor(ImGuiCol_Text, COLOR_ERROR_TEXT);
		const std::string strLabel = bError ? strName + " (!)" : strName;
		const bool bClicked = ImGui::Selectable(strLabel.c_str(), bSelected);
		if (bError)
		{
			ImGui::PopStyleColor();
			ImGui::SetItemTooltip("%s", strError.c_str());
		}
		return bClicked;
	}

	// Clip 목록(위)과 Action 목록(아래). 선택이 바뀌면 true.
	// iSelectedAction이 있으면 그 Action을 편집 중이고, iSelectedClip은 그 Action을 얹어 보는 Clip이다
	bool Draw_ListPanel(CAnimDocument& tDocument, int32_t& iSelectedClip, int32_t& iSelectedAction)
	{
		bool bChanged = false;

		// Clip에 딸린 첫 Action. 없으면 -1 (Clip만 재생)
		auto Find_FirstAction = [&tDocument](int32_t iClip)
			{
				if (!tDocument.Is_ValidClip(iClip))
					return -1;
				const std::string& strClipName = tDocument.Get_ClipSource(iClip).strName;
				for (int32_t i = 0; i < tDocument.Get_ActionCount(); ++i)
				{
					if (tDocument.Get_ActionSource(i).strPreviewClip == strClipName)
						return i;
				}
				return -1;
			};

		// ===== Clip =====
		ImGui::PushID("Clip");
		ImGui::SeparatorText("Clip");
		if (ImGui::Button("추가"))
		{
			iSelectedClip = tDocument.Add_Clip("clip");
			iSelectedAction = -1;
			bChanged = true;
		}
		ImGui::SameLine();
		ImGui::BeginDisabled(!tDocument.Is_ValidClip(iSelectedClip));
		if (ImGui::Button("복제"))
		{
			iSelectedClip = tDocument.Duplicate_Clip(iSelectedClip);
			iSelectedAction = Find_FirstAction(iSelectedClip);
			bChanged = true;
		}
		ImGui::SameLine();
		if (ImGui::Button("삭제"))
		{
			tDocument.Remove_Clip(iSelectedClip);
			iSelectedClip = (std::min)(iSelectedClip, tDocument.Get_ClipCount() - 1);
			iSelectedAction = Find_FirstAction(iSelectedClip);
			bChanged = true;
		}
		ImGui::EndDisabled();

		if (ImGui::BeginChild("##List", ImVec2(0.f, ImGui::GetContentRegionAvail().y * 0.5f)))
		{
			for (int32_t i = 0; i < tDocument.Get_ClipCount(); ++i)
			{
				ImGui::PushID(i);
				// Clip을 고르면 그 Clip의 Action 목록이 아래에 뜨고, 첫 Action이 바로 편집 대상이 된다
				if (Draw_ListRow(tDocument.Get_ClipSource(i).strName, tDocument.Get_ClipPlay(i).strError, i == iSelectedClip) && i != iSelectedClip)
				{
					iSelectedClip = i;
					iSelectedAction = Find_FirstAction(i);
					bChanged = true;
				}
				ImGui::PopID();
			}
		}
		ImGui::EndChild();
		ImGui::PopID();

		// ===== 고른 Clip의 Action =====
		// 툴에서는 Action이 Clip에 딸린 것처럼 다룬다. 엔진에서는 서로 모른다 (CAnimDocument.h)
		const bool bHasClip = tDocument.Is_ValidClip(iSelectedClip);
		const std::string strClipName = bHasClip ? tDocument.Get_ClipSource(iSelectedClip).strName : std::string();

		ImGui::PushID("Action");
		ImGui::SeparatorText(bHasClip ? (strClipName + "의 Action").c_str() : "Action");
		ImGui::BeginDisabled(!bHasClip);
		if (ImGui::Button("추가"))
		{
			iSelectedAction = tDocument.Add_Action(strClipName + "_Action", iSelectedClip);
			bChanged = true;
		}
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("고른 Clip에 Action을 하나 더 만든다 (같은 그림을 다른 속도, 판정으로 쓸 때).\n트랙에서 칸 시간이나 이벤트를 고치면 첫 Action은 저절로 만들어진다");
		ImGui::SameLine();
		ImGui::BeginDisabled(!tDocument.Is_ValidAction(iSelectedAction));
		if (ImGui::Button("복제"))
		{
			iSelectedAction = tDocument.Duplicate_Action(iSelectedAction);
			bChanged = true;
		}
		ImGui::SameLine();
		if (ImGui::Button("삭제"))
		{
			tDocument.Remove_Action(iSelectedAction);
			iSelectedAction = Find_FirstAction(iSelectedClip);
			bChanged = true;
		}
		ImGui::EndDisabled();

		if (ImGui::BeginChild("##List"))
		{
			if (bHasClip)
			{
				// Action 없이 Clip만 재생해 보기 (Idle처럼 설정이 필요 없는 동작)
				if (ImGui::Selectable("(Clip만 재생)", iSelectedAction < 0) && iSelectedAction >= 0)
				{
					iSelectedAction = -1;
					bChanged = true;
				}
				for (int32_t i = 0; i < tDocument.Get_ActionCount(); ++i)
				{
					if (tDocument.Get_ActionSource(i).strPreviewClip != strClipName)
						continue;
					ImGui::PushID(i);
					if (Draw_ListRow(tDocument.Get_ActionSource(i).strName, tDocument.Get_ActionPlay(i).strError, i == iSelectedAction)
						&& i != iSelectedAction)
					{
						iSelectedAction = i;
						bChanged = true;
					}
					ImGui::PopID();
				}
			}
		}
		ImGui::EndChild();
		ImGui::PopID();

		return bChanged;
	}

	// 재생 결과 한 줄: 오류면 이유, 아니면 길이
	void Draw_PlaySummary(const ANIM_PLAY& tPlay)
	{
		const CAnimClip* pClip = tPlay.Get_Clip();
		if (nullptr == pClip)
			ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "%s", tPlay.strError.c_str());
		else
			ImGui::TextDisabled("%d칸, 재생 %.3f초", pClip->Get_FrameCount(), pClip->Get_PlaySeconds());
	}

	// Clip 속성: 무엇을 보여 줄지 (이름, 프레임 나열, 반복, 기본 칸 시간)
	void Draw_ClipPropertyPanel(CAnimDocument& tDocument, int32_t iClip, ANIM_CLIP_EDIT_UI& tEditUI)
	{
		// 원본은 값을 고쳐도 같은 자리라 참조를 들고 있어도 된다 (자리가 바뀌는 건 추가, 삭제, Undo뿐).
		// 재생 결과(Get_ClipPlay)는 고칠 때마다 다시 만들어지므로 쓰기 직전에 받는다
		const ANIM_CLIP_SOURCE& tSource = tDocument.Get_ClipSource(iClip);

		ImGui::SeparatorText("Clip");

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

		Draw_PlaySummary(tDocument.Get_ClipPlay(iClip));

		ImGui::Separator();

		// 반복
		bool bLoop = tSource.bLoop;
		if (ImGui::Checkbox("반복", &bLoop))
			tDocument.Set_Loop(iClip, bLoop);

		ImGui::BeginDisabled(!tSource.bLoop || tSource.iFrameCount <= 1);
		int32_t iLoopFrom = tSource.iLoopFrom;
		if (ImGui::SliderInt("반복 시작 칸", &iLoopFrom, 0, (std::max)(tSource.iFrameCount - 1, 0)))
			tDocument.Set_LoopFrom(iClip, iLoopFrom, "loop_from");
		if (ImGui::IsItemDeactivated())
			tDocument.End_Merge();
		ImGui::SetItemTooltip("반복할 때 돌아갈 칸. 앞쪽은 처음 한 번만 재생되는 도입부");
		ImGui::EndDisabled();

		// 기본 칸 시간
		// 화면은 초, 데이터는 ms (0.1초 = 100ms)
		float fFrameSec = static_cast<float>(tSource.iFrameMs) * 0.001f;
		if (ImGui::DragFloat("칸 시간", &fFrameSec, 0.001f, CAnimClip::MIN_FRAME_MS * 0.001f, CAnimClip::MAX_FRAME_MS * 0.001f, "%.3f초", ImGuiSliderFlags_AlwaysClamp))
			tDocument.Set_ClipFrameMs(iClip, static_cast<int32_t>(std::lround(fFrameSec * 1000.f)), "frame_ms");
		if (ImGui::IsItemDeactivated())
			tDocument.End_Merge();
		ImGui::SetItemTooltip("Action 없이 재생할 때 한 칸의 시간 (모든 칸이 같다). 0.1초면 1초에 10칸");

		ImGui::Separator();
		ImGui::TextDisabled("칸별 시간, 이벤트: 트랙에서 골라 아래에서 고치면 이 Clip의 Action에 들어간다");
	}

	// Action 속성: 어떻게 재생할지 (이름, 기준 칸 수, 배속). 칸별 시간과 이벤트는 트랙, 인스펙터에서
	void Draw_ActionPropertyPanel(CAnimDocument& tDocument, int32_t iAction, ANIM_CLIP_EDIT_UI& tEditUI)
	{
		const ANIM_ACTION_SOURCE& tSource = tDocument.Get_ActionSource(iAction);

		ImGui::SeparatorText("Action");

		ImGui::InputText("이름", tEditUI.szActionName, sizeof(tEditUI.szActionName));
		if (ImGui::IsItemDeactivatedAfterEdit())
		{
			tEditUI.strNameError.clear();
			if (!tDocument.Rename_Action(iAction, tEditUI.szActionName, &tEditUI.strNameError))
				Copy_ToBuffer(tEditUI.szActionName, sizeof(tEditUI.szActionName), tSource.strName);
		}
		if (!tEditUI.strNameError.empty())
			ImGui::TextColored(ImColor(COLOR_ERROR_TEXT), "%s", tEditUI.strNameError.c_str());

		Draw_PlaySummary(tDocument.Get_ActionPlay(iAction));

		ImGui::Separator();

		// 기준 칸 수: 칸별 시간, 이벤트가 몇 칸짜리 Clip을 기준으로 만들어졌는지
		const int32_t iSteps = tSource.Get_Steps();
		const int32_t iPreviewClip = tDocument.Find_Clip(tSource.strPreviewClip);
		const int32_t iClipSteps = iPreviewClip >= 0 ? tDocument.Get_ClipSource(iPreviewClip).iFrameCount : 0;
		if (iSteps > 0)
			ImGui::Text("기준 칸 수: %d", iSteps);
		else
			ImGui::Text("기준 칸 수: 없음 (배속만, 어느 Clip에나 붙는다)");

		ImGui::BeginDisabled(iClipSteps <= 0 || iClipSteps == iSteps);
		if (ImGui::Button("Clip 칸 수에 맞추기"))
			tDocument.Set_Steps(iAction, iClipSteps);
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("칸별 시간을 Clip의 칸 수만큼 만든다. 한 번 만들면 Clip의 나열을 고칠 때 저절로 따라간다");
		ImGui::SameLine();
		ImGui::BeginDisabled(iSteps <= 0);
		if (ImGui::Button("칸별 시간 지우기"))
			tDocument.Set_Steps(iAction, 0);
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("칸 수와 무관한 Action으로 만든다 (시간은 Clip의 칸 시간을 쓴다). 이벤트는 지우지 않는다");

		// 배속
		float fSpeed = tSource.fSpeed;
		if (ImGui::DragFloat("배속", &fSpeed, 0.01f, CAnimClip::MIN_SPEED, CAnimClip::MAX_SPEED, "%.2fx", ImGuiSliderFlags_AlwaysClamp))
			tDocument.Set_Speed(iAction, fSpeed, "speed");
		if (ImGui::IsItemDeactivated())
			tDocument.End_Merge();
		ImGui::SetItemTooltip("재생 배율. 칸별 시간은 그대로 두고 재생만 빨라진다");

		ImGui::Separator();
		// 칸별 ms, 구간 ms, 구간 속도, 이벤트는 트랙에서 골라 인스펙터에서 편집한다 (한 기능은 한 창에만)
		ImGui::TextDisabled("칸별 시간: 트랙 프레임 줄에서 구간을 고르면 아래에 나온다");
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
		Draw_ListPanel(m_tDocument, m_iSelectedClip, m_iSelectedAction);
	}
	ImGui::End();

	// 목록에서 추가, 삭제했으면 같은 프레임 안에서 바로 맞춘다 (속성 패널이 지운 클립을 읽지 않게)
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
		if (const ANIM_PLAY* pPlay = Get_CurrentPlay())
		{
			tInput.pSource = &pPlay->tSource;
			tInput.pClip = pPlay->Get_Clip();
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

	// 트랙에서 바꾼 선택, 문서를 속성 창이 같은 프레임에 보게 한다
	Sync_FromDocument();

	// 속성 창 하나에 Clip, Action, 트랙에서 고른 칸과 이벤트를 차례로 (예전 인스펙터 창을 합침: 한 기능은 한 창에)
	if (ImGui::Begin(WINDOW_PROPERTY))
	{
		// Clip 속성은 늘 위에, 고른 Action의 속성은 그 아래에 (같은 "이름" 칸이 둘이라 ID를 나눈다)
		if (m_tDocument.Is_ValidClip(m_iSelectedClip))
		{
			ImGui::PushID("Clip");
			Draw_ClipPropertyPanel(m_tDocument, m_iSelectedClip, m_tEditUI);
			ImGui::PopID();
		}
		else
			ImGui::TextDisabled("Clip을 선택하거나 추가하세요.");
		if (m_tDocument.Is_ValidAction(m_iSelectedAction))
		{
			ImGui::PushID("Action");
			Draw_ActionPropertyPanel(m_tDocument, m_iSelectedAction, m_tEditUI);
			ImGui::PopID();
		}

		// 위에서 나열, 칸 수를 고쳤으면 트랙 선택이 범위를 벗어날 수 있다: 아래를 그리기 전에 맞춘다
		Sync_FromDocument();

		ImGui::SeparatorText("선택한 칸, 이벤트");
		ANIM_INSPECTOR_INPUT tInput;
		if (const ANIM_PLAY* pPlay = Get_CurrentPlay())
		{
			tInput.pSource = &pPlay->tSource;
			tInput.pClip = pPlay->Get_Clip();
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
	// 왼쪽 18% 위 클립 목록, 아래 스프라이트 | 가운데 Scene + 아래 트랙(재생 컨트롤 포함) | 오른쪽 34% 속성
	ImGuiID iLeftID = 0, iRestID = 0, iRightID = 0, iCenterID = 0, iTrackID = 0, iSpriteID = 0;
	ImGui::DockBuilderSplitNode(iDockspaceID, ImGuiDir_Left, 0.18f, &iLeftID, &iRestID);
	ImGui::DockBuilderSplitNode(iLeftID, ImGuiDir_Down, 0.35f, &iSpriteID, &iLeftID);
	ImGui::DockBuilderSplitNode(iRestID, ImGuiDir_Right, 0.34f, &iRightID, &iCenterID);
	ImGui::DockBuilderSplitNode(iCenterID, ImGuiDir_Down, 0.4f, &iTrackID, &iCenterID);

	ImGui::DockBuilderDockWindow(WINDOW_CLIPS, iLeftID);
	ImGui::DockBuilderDockWindow(WINDOW_PROPERTY, iRightID);
	ImGui::DockBuilderDockWindow(WINDOW_SCENE, iCenterID);
	ImGui::DockBuilderDockWindow(WINDOW_SPRITE, iSpriteID);	// 그림은 Scene에 나오므로 Scene을 가리지 않는 칸에
	ImGui::DockBuilderDockWindow(WINDOW_TRACK, iTrackID);
}

void CAnimTool::Sync_FromDocument()
{
	// 지우기, Undo로 선택 번호가 범위를 벗어났으면 붙인다
	if (m_iSelectedClip >= m_tDocument.Get_ClipCount())
		m_iSelectedClip = m_tDocument.Get_ClipCount() - 1;
	if (m_iSelectedAction >= m_tDocument.Get_ActionCount())
		m_iSelectedAction = m_tDocument.Get_ActionCount() - 1;

	// Action을 골랐으면 Clip 선택은 그 Action이 딸린 Clip을 따라간다 (Undo로 다른 Clip의 Action이 골라졌을 때)
	if (m_tDocument.Is_ValidAction(m_iSelectedAction))
	{
		const int32_t iPreviewClip = m_tDocument.Find_Clip(m_tDocument.Get_ActionSource(m_iSelectedAction).strPreviewClip);
		if (iPreviewClip >= 0)
			m_iSelectedClip = iPreviewClip;
	}

	const bool bTargetChanged = m_iSyncedClip != m_iSelectedClip || m_iSyncedAction != m_iSelectedAction;
	const bool bDocumentChanged = m_iSyncedRevision != m_tDocument.Get_Revision();
	if (!bTargetChanged && !bDocumentChanged)
		return;

	const ANIM_PLAY* pPlay = Get_CurrentPlay();
	const CAnimClip* pClip = nullptr != pPlay ? pPlay->Get_Clip() : nullptr;
	if (bTargetChanged)
	{
		// 다른 대상: 처음부터 재생
		m_pAnimCom->Play_Clip(pClip, true);	// 반복 횟수도 다시 센다
		m_tEditUI.strNameError.clear();

		// 트랙: 선택, 드래그를 버리고 새 길이에 맞춰 확대
		m_tTrackState.Clear_Selection();
		m_tTrackState.eDrag = ANIM_TRACK_DRAG::NONE;
		m_tTrackState.bFitRequested = true;
	}
	else
	{
		// 같은 대상 편집: 재생 위치 유지 (클립 주소는 다시 만들어졌다)
		Get_Player().Refresh_Clip(pClip);
	}

	// 입력칸을 문서 값으로. 입력 중인 칸은 ImGui가 자체 버퍼를 쓰므로 덮어써도 타이핑이 끊기지 않는다
	if (m_tDocument.Is_ValidClip(m_iSelectedClip))
	{
		const ANIM_CLIP_SOURCE& tSource = m_tDocument.Get_ClipSource(m_iSelectedClip);
		Copy_ToBuffer(m_tEditUI.szName, sizeof(m_tEditUI.szName), tSource.strName);
		Copy_ToBuffer(m_tEditUI.szFrameText, sizeof(m_tEditUI.szFrameText), tSource.strFrameText);
	}
	if (m_tDocument.Is_ValidAction(m_iSelectedAction))
		Copy_ToBuffer(m_tEditUI.szActionName, sizeof(m_tEditUI.szActionName), m_tDocument.Get_ActionSource(m_iSelectedAction).strName);

	// 같은 대상이라도 나열 편집, Undo로 칸 수가 바뀌면 트랙을 다시 맞춘다 (늘어난 칸이 화면 밖에 숨지 않게).
	// ms만 바뀐 경우(구간 ms, 속도)는 맞추지 않는다: 확대해서 편집하던 화면이 튀지 않게
	const int32_t iFrameCount = nullptr != pPlay ? static_cast<int32_t>(pPlay->tSource.vecFrameMs.size()) : -1;
	if (iFrameCount != m_iSyncedFrameCount)
		m_tTrackState.bFitRequested = true;
	m_iSyncedFrameCount = iFrameCount;

	m_iSyncedClip = m_iSelectedClip;
	m_iSyncedAction = m_iSelectedAction;
	m_iSyncedRevision = m_tDocument.Get_Revision();
}

void CAnimTool::Ensure_Action()
{
	if (!m_tDocument.Is_ValidClip(m_iSelectedClip))
		return;

	const ANIM_CLIP_SOURCE& tClip = m_tDocument.Get_ClipSource(m_iSelectedClip);
	if (!m_tDocument.Is_ValidAction(m_iSelectedAction))
		m_iSelectedAction = m_tDocument.Add_Action(tClip.strName + "_Action", m_iSelectedClip);	// 이름 앞부분 = 딸린 Clip (파일에서 이 이름으로 묶는다)
	else if (m_tDocument.Get_ActionSource(m_iSelectedAction).Get_Steps() <= 0)
		m_tDocument.Set_Steps(m_iSelectedAction, tClip.iFrameCount);

	// 같은 그림을 계속 보고 있으므로 "대상이 바뀜"으로 치지 않는다 (재생 위치, 트랙의 선택 구간 유지)
	m_iSyncedAction = m_iSelectedAction;
}

const ANIM_PLAY* CAnimTool::Get_CurrentPlay() const
{
	if (m_tDocument.Is_ValidAction(m_iSelectedAction))
		return &m_tDocument.Get_ActionPlay(m_iSelectedAction);
	if (m_tDocument.Is_ValidClip(m_iSelectedClip))
		return &m_tDocument.Get_ClipPlay(m_iSelectedClip);
	return nullptr;
}

void CAnimTool::Apply_TrackRequest(const ANIM_TRACK_REQUEST& tRequest)
{
	// 이벤트, 칸별 시간은 Action의 값이다
	if (nullptr == Get_CurrentPlay())
		return;

	if (!tRequest.strAddType.empty())
		Ensure_Action();

	// 드래그 중 매 프레임 바뀌는 위치, 길이는 이벤트마다 Undo 한 단계로 합친다
	if (tRequest.bSpanChanged)
	{
		m_tDocument.Set_EventSpan(m_iSelectedAction, tRequest.iSpanEvent, tRequest.iSpanFrame, tRequest.iSpanLength,
			"event_span:" + std::to_string(tRequest.iSpanEvent));
	}
	if (tRequest.bEditEnded)
		m_tDocument.End_Merge();

	if (tRequest.iDeleteEvent >= 0 && m_tDocument.Remove_Event(m_iSelectedAction, tRequest.iDeleteEvent))
		m_tTrackState.Clear_Selection();

	if (!tRequest.strAddType.empty())
	{
		const int32_t iEvent = m_tDocument.Add_Event(m_iSelectedAction, tRequest.strAddType, tRequest.iAddFrame);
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
	// 이벤트, 칸별 시간은 Action의 값이다
	if (nullptr == Get_CurrentPlay())
		return;

	if (tRequest.bFrameMsChanged || tRequest.bApplySegmentMs || tRequest.bApplySegmentSpeed)
		Ensure_Action();

	// 입력칸마다 병합 키가 달라, 칸 하나를 끄는 동안, 타이핑하는 동안의 수정이 Undo 한 단계가 된다
	if (tRequest.bNameChanged)
		m_tDocument.Set_EventName(m_iSelectedAction, tRequest.iEvent, tRequest.strName, tRequest.strMergeKey);
	if (tRequest.bNumChanged)
		m_tDocument.Set_EventNum(m_iSelectedAction, tRequest.iEvent, tRequest.strKey, tRequest.fNum, tRequest.strMergeKey);
	if (tRequest.bStrChanged)
		m_tDocument.Set_EventStr(m_iSelectedAction, tRequest.iEvent, tRequest.strKey, tRequest.strStr, tRequest.strMergeKey);
	if (tRequest.bFrameMsChanged)
		m_tDocument.Set_FrameMs(m_iSelectedAction, tRequest.iFrame, tRequest.iFrameMs, tRequest.strMergeKey);

	if (m_tTrackState.Has_FrameSelection())
	{
		if (tRequest.bApplySegmentMs)
			m_tDocument.Set_SegmentMs(m_iSelectedAction, m_tTrackState.iFrameSelBegin, m_tTrackState.iFrameSelEnd, tRequest.iSegmentMs);
		if (tRequest.bApplySegmentSpeed)
			m_tDocument.Apply_SegmentSpeed(m_iSelectedAction, m_tTrackState.iFrameSelBegin, m_tTrackState.iFrameSelEnd, tRequest.fSegmentSpeed);
	}

	if (tRequest.bEditEnded)
		m_tDocument.End_Merge();

	if (tRequest.bSelectAllFrames)
	{
		const int32_t iFrameCount = static_cast<int32_t>(Get_CurrentPlay()->tSource.vecFrameMs.size());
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

	// ===== 이 캐릭터의 Clip, Action =====
	// [툴 전용 규칙] 파일 자리는 character.json 기준으로 정한다: Data/Character/<이름>.character.json
	// -> Data/Clip/<이름>.clip.json, Data/Action/<이름>.action.json (클라 CLoader가 읽는 자리와 같다)
	const path tCharacterPath(wstrJsonPath);
	const path tDataDir = tCharacterPath.parent_path().parent_path();
	const wstring wstrStem = tCharacterPath.stem().stem().wstring();
	const wstring wstrClipPath = (tDataDir / L"Clip" / (wstrStem + L".clip.json")).wstring();
	const wstring wstrActionPath = (tDataDir / L"Action" / (wstrStem + L".action.json")).wstring();

	ANIM_SPRITE_VIEW_UI& tUI = m_tSpriteViewUI;
	if (m_tDocument.Is_Dirty())
	{
		// 읽으면 지금 편집 중인 내용이 사라지고, 저장할 곳만 바꾸면 그 파일을 덮어쓰게 된다: 둘 다 하지 않는다
		tUI.strAnimMessage = "저장하지 않은 Clip, Action이 있어 이 캐릭터의 Clip, Action은 읽지 않았습니다. 저장하거나 되돌린 뒤 다시 여세요";
		return true;
	}

	// 읽기, 쓰기는 엔진 CClipFile, CActionFile. 파일이 없으면 빈 목록으로 시작한다 (action.json은 저장하면 만들어진다)
	std::vector<Engine::CLIP_DATA> vecClips;
	std::vector<Engine::ACTION_DATA> vecActions;
	tUI.strAnimMessage.clear();
	if (exists(path(wstrClipPath)) && !Engine::CClipFile::Load(wstrClipPath, vecClips, &strError))
		tUI.strAnimMessage += "clip.json 읽기 실패: " + strError + "\n";
	if (exists(path(wstrActionPath)) && !Engine::CActionFile::Load(wstrActionPath, vecActions, &strError))
		tUI.strAnimMessage += "action.json 읽기 실패: " + strError + "\n";

	m_tDocument.Reset_Data(From_FileData(vecClips, vecActions));
	m_iSelectedClip = m_tDocument.Get_ClipCount() > 0 ? 0 : -1;
	m_iSelectedAction = -1;
	m_iSyncedClip = -2;		// 번호가 같아도 다른 Clip이다: 다음 Sync에서 처음부터 다시 맞춘다
	tUI.wstrClipPath = wstrClipPath;
	tUI.wstrActionPath = wstrActionPath;
	tUI.strAnimMessage += "Clip " + std::to_string(m_tDocument.Get_ClipCount()) + "개, Action " + std::to_string(m_tDocument.Get_ActionCount()) + "개를 읽었습니다";
	return true;
}

HRESULT CAnimTool::Save()
{
	ANIM_SPRITE_VIEW_UI& tUI = m_tSpriteViewUI;
	if (tUI.wstrActionPath.empty())
	{
		tUI.strAnimMessage = "저장 실패: 캐릭터를 먼저 여세요 (스프라이트 창 [캐릭터 열기...]). Clip, Action은 그 캐릭터의 clip.json, action.json에 저장됩니다";
		return E_FAIL;
	}

	const ANIM_DOCUMENT_DATA& tData = m_tDocument.Get_Data();
	std::vector<Engine::CLIP_DATA> vecClips;
	std::vector<Engine::ACTION_DATA> vecActions;
	std::string strError;
	// 둘 다 바꿀 수 있는지 먼저 확인한다 (한쪽만 저장된 상태를 만들지 않게)
	if (!To_ClipFileData(tData, vecClips, strError) || !To_ActionFileData(tData, vecActions, strError))
	{
		tUI.strAnimMessage = "저장 실패: " + strError;
		return E_FAIL;
	}

	std::error_code tDirError;
	create_directories(path(tUI.wstrClipPath).parent_path(), tDirError);	// Data/Clip, Data/Action이 아직 없을 수 있다
	create_directories(path(tUI.wstrActionPath).parent_path(), tDirError);
	if (!Engine::CClipFile::Save(tUI.wstrClipPath, vecClips, &strError) || !Engine::CActionFile::Save(tUI.wstrActionPath, vecActions, &strError))
	{
		tUI.strAnimMessage = "저장 실패: " + strError;
		return E_FAIL;
	}
	m_tDocument.Mark_Saved();

	// 엔진 파일 함수가 아직 받지 못하는 값은 저장되지 않는다: 조용히 잃지 않게 알린다
	size_t iEventCount = 0;
	bool bHasLoopFrom = false;
	for (const ANIM_ACTION_SOURCE& tAction : tData.vecActions)
		iEventCount += tAction.vecEvents.size();
	for (const ANIM_CLIP_SOURCE& tClip : tData.vecClips)
		bHasLoopFrom |= tClip.bLoop && tClip.iLoopFrom > 0;

	tUI.strAnimMessage = "Clip " + std::to_string(vecClips.size()) + "개, Action " + std::to_string(vecActions.size()) + "개를 저장했습니다";
	if (bHasLoopFrom)
		tUI.strAnimMessage += "\n반복 시작 칸은 저장되지 않았습니다 (엔진 Clip에 아직 없다)";
	if (iEventCount > 0)
		tUI.strAnimMessage += "\n이벤트 " + std::to_string(iEventCount) + "개는 저장되지 않았습니다 (엔진 Action에 아직 없다)";
	return S_OK;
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
