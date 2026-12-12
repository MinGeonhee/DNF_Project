#include "pch.h"
#include "CSpritePacker.h"
#include "CNpkSource.h"

#include "DirectXTex.h"

#include <fstream>
#include <memory>

USING(Tool)

namespace
{
	using ordered_json = nlohmann::ordered_json;	// 키 순서 유지 (사람이 diff, 검토하기 쉽게)

	// ===== 공용 =====

	std::string To_Utf8(const wstring& wstrText)
	{
		if (wstrText.empty())
			return std::string();
		const int32_t iLength = WideCharToMultiByte(CP_UTF8, 0, wstrText.data(), static_cast<int32_t>(wstrText.size()), nullptr, 0, nullptr, nullptr);
		std::string strResult(static_cast<size_t>(iLength), '\0');
		WideCharToMultiByte(CP_UTF8, 0, wstrText.data(), static_cast<int32_t>(wstrText.size()), strResult.data(), iLength, nullptr, nullptr);
		return strResult;
	}

	// RGBA 8비트 이미지 (한 줄 = 가로 × 4바이트, 줄 사이 여백 없음). CNpkSource가 주는 이미지를 그대로 쓴다
	using PACK_IMAGE = NPK_IMAGE;

	bool Save_Png(const path& tPath, PACK_IMAGE& tImage)
	{
		DirectX::Image tDesc{};
		tDesc.width = static_cast<size_t>(tImage.iWidth);
		tDesc.height = static_cast<size_t>(tImage.iHeight);
		tDesc.format = DXGI_FORMAT_R8G8B8A8_UNORM;
		tDesc.rowPitch = tDesc.width * 4;
		tDesc.slicePitch = tDesc.rowPitch * tDesc.height;
		tDesc.pixels = tImage.vecRGBA.data();
		return SUCCEEDED(DirectX::SaveToWICFile(tDesc, DirectX::WIC_FLAGS_NONE, DirectX::GetWICCodec(DirectX::WIC_CODEC_PNG), tPath.c_str()));
	}

	// 입력 프레임 하나: 픽셀은 원본 이미지의 (iSrcX, iSrcY, iWidth, iHeight) 영역
	struct SOURCE_FRAME
	{
		int32_t						iIndex{ -1 };
		std::shared_ptr<PACK_IMAGE>	pSource;
		int32_t						iSrcX{ 0 };
		int32_t						iSrcY{ 0 };
		int32_t						iWidth{ 0 };
		int32_t						iHeight{ 0 };
		int32_t						iLeft{ 0 };		// 여백 제거 전 캔버스에서의 위치 (sprite.json origin)
		int32_t						iTop{ 0 };
	};

	struct SOURCE_IMG
	{
		std::string						strName;			// UTF-8
		int32_t							iCanvasWidth{ 0 };
		int32_t							iCanvasHeight{ 0 };
		std::map<int32_t, SOURCE_FRAME>	mapFrames;			// 원작 번호 → 프레임 (번호 순)
		int32_t							iMaxIndex{ -1 };
		PACK_RECT						tCommon;			// 모든 프레임을 덮는 네모 (PACK_TRIM::COMMON)
	};

	void Add_Frame(SOURCE_IMG& tImg, const SOURCE_FRAME& tFrame)
	{
		tImg.mapFrames[tFrame.iIndex] = tFrame;
		tImg.iMaxIndex = (std::max)(tImg.iMaxIndex, tFrame.iIndex);
	}

	// ===== NPK 입력 (IMG 프레임 표의 값을 그대로 옮긴다. 형식 해석은 CNpkSource) =====

	bool Load_NpkImg(CNpkSource& tNpk, int32_t iEntry, SOURCE_IMG& tImg, std::string& strError)
	{
		NPK_IMG_DATA tData;
		if (!tNpk.Load_Img(iEntry, 0, tData, strError))
			return false;

		tImg.strName = tData.strName;
		tImg.iCanvasWidth = tData.iCanvasWidth;
		tImg.iCanvasHeight = tData.iCanvasHeight;
		tImg.iMaxIndex = tData.iFrameCount - 1;		// 빈 번호도 센다 → sprite.json에서 null
		for (const NPK_FRAME& tFrame : tData.vecFrames)
		{
			if (tFrame.iSrcX < 0 || tFrame.iSrcY < 0 || tFrame.iSrcX + tFrame.iWidth > tFrame.pSource->iWidth || tFrame.iSrcY + tFrame.iHeight > tFrame.pSource->iHeight)
			{
				strError = "frame_" + std::to_string(tFrame.iIndex) + " 영역이 원본 이미지 밖";
				return false;
			}
			Add_Frame(tImg, { tFrame.iIndex, tFrame.pSource, tFrame.iSrcX, tFrame.iSrcY, tFrame.iWidth, tFrame.iHeight, tFrame.iLeft, tFrame.iTop });
		}

		if (tImg.mapFrames.empty())
		{
			strError = "그림이 있는 프레임이 없음";
			return false;
		}
		tImg.tCommon = CSpritePacker::Get_CommonRect(tData);
		return true;
	}

	// ===== 배치 =====

	struct PLACED_FRAME
	{
		int32_t     iIndex{ 0 };
		int32_t     iSheet{ 0 };
		int32_t     iX{ 0 };
		int32_t     iY{ 0 };
		int32_t     iWidth{ 0 };
		int32_t     iHeight{ 0 };
	};

	// 줄 배치 (shelf packing): 번호 순으로 왼쪽→오른쪽, 넘치면 다음 줄, 세로가 넘치면 다음 장.
	// mapCells: 프레임 번호 → 칸 (크기만 쓴다). vecOutUsedHeight: 장마다 실제로 쓴 높이 (시트 이미지 높이)
	bool Place_Frames(const std::map<int32_t, PACK_RECT>& mapCells, int32_t iPageSize, int32_t iPadding, PACK_VALIGN eVAlign,
		std::vector<PLACED_FRAME>& vecOutPlaced, std::vector<int32_t>& vecOutUsedHeight, std::string& strError)
	{
		int32_t iSheet = 0, iCursorX = iPadding, iCursorY = iPadding, iRowHeight = 0;
		size_t iRowStart = 0;   // 지금 줄의 첫 칸 (vecOutPlaced 안 위치)
		vecOutUsedHeight.assign(1, 0);

		// 줄이 끝나면 그 줄의 칸들을 줄 높이 안에서 위 / 가운데 / 아래로 맞춘다
		auto Align_Row = [&]()
			{
				for (size_t i = iRowStart; i < vecOutPlaced.size(); ++i)
				{
					const int32_t iSpace = iRowHeight - vecOutPlaced[i].iHeight;
					if (PACK_VALIGN::BOTTOM == eVAlign)
						vecOutPlaced[i].iY += iSpace;
					else if (PACK_VALIGN::CENTER == eVAlign)
						vecOutPlaced[i].iY += iSpace / 2;
				}
				iRowStart = vecOutPlaced.size();
			};

		for (const auto& [iIndex, tCell] : mapCells)
		{
			if (tCell.iWidth + 2 * iPadding > iPageSize || tCell.iHeight + 2 * iPadding > iPageSize)
			{
				strError = "frame_" + std::to_string(iIndex) + "이(가) 시트 한 장(" + std::to_string(iPageSize) + ")보다 큼. 페이지 크기를 키우세요";
				return false;
			}
			if (iCursorX + tCell.iWidth + iPadding > iPageSize)     // 가로 넘침 → 다음 줄
			{
				Align_Row();
				iCursorY += iRowHeight + iPadding;
				iCursorX = iPadding;
				iRowHeight = 0;
			}
			if (iCursorY + tCell.iHeight + iPadding > iPageSize)    // 세로 넘침 → 다음 장
			{
				Align_Row();
				++iSheet;
				iCursorX = iPadding;
				iCursorY = iPadding;
				iRowHeight = 0;
				vecOutUsedHeight.push_back(0);
			}

			vecOutPlaced.push_back({ iIndex, iSheet, iCursorX, iCursorY, tCell.iWidth, tCell.iHeight });
			iCursorX += tCell.iWidth + iPadding;
			iRowHeight = (std::max)(iRowHeight, tCell.iHeight);
			vecOutUsedHeight[iSheet] = (std::max)(vecOutUsedHeight[iSheet], iCursorY + tCell.iHeight + iPadding);
		}
		Align_Row();
		return true;
	}

	// ===== 출력 =====

	// sprite.json: 사람이 diff, 검토하기 쉽게 frames는 한 줄에 하나씩 (외부 AnimPacker와 같은 글자 모양).
	// src = 시트 안의 칸, origin = 그 칸이 캔버스에서 놓이는 위치
	std::string Make_SpriteJson(const SOURCE_IMG& tImg, int32_t iPivotX, int32_t iPivotY, const std::vector<std::string>& vecSheetFiles,
		const std::vector<PACK_IMAGE>& vecSheets, const std::vector<PLACED_FRAME>& vecPlaced, const std::map<int32_t, PACK_RECT>& mapCells)
	{
		// 시트 픽셀 크기: 읽는 쪽이 PNG를 열지 않고 src → UV를 계산할 수 있게 같이 적는다
		ordered_json tSheetSizes = ordered_json::array();
		for (const PACK_IMAGE& tSheet : vecSheets)
			tSheetSizes.push_back({ tSheet.iWidth, tSheet.iHeight });

		std::vector<ordered_json> vecFrames(static_cast<size_t>(tImg.iMaxIndex + 1), nullptr);  // 빈 번호는 null
		for (const PLACED_FRAME& tPlaced : vecPlaced)
		{
			const PACK_RECT& tCell = mapCells.at(tPlaced.iIndex);
			vecFrames[static_cast<size_t>(tPlaced.iIndex)] = {
				{ "sheet", tPlaced.iSheet },
				{ "src", { tPlaced.iX, tPlaced.iY, tPlaced.iWidth, tPlaced.iHeight } },
				{ "origin", { tCell.iX, tCell.iY } } };
		}

		std::string strText = "{\n";
		strText += "\t\"version\": 1,\n";
		strText += "\t\"name\": " + ordered_json(tImg.strName).dump() + ",\n";
		strText += "\t\"canvas\": " + ordered_json({ tImg.iCanvasWidth, tImg.iCanvasHeight }).dump() + ",\n";
		strText += "\t\"pivot\": " + ordered_json({ iPivotX, iPivotY }).dump() + ",\n";
		strText += "\t\"sheets\": " + ordered_json(vecSheetFiles).dump() + ",\n";
		strText += "\t\"sheetSizes\": " + tSheetSizes.dump() + ",\n";
		strText += "\t\"frames\": [\n";
		for (size_t i = 0; i < vecFrames.size(); ++i)
			strText += "\t\t" + vecFrames[i].dump() + (i + 1 < vecFrames.size() ? ",\n" : "\n");
		strText += "\t]\n}\n";
		return strText;
	}

	// 읽어 둔 IMG 하나를 패킹해 저장한다. 성공하면 결과 요약을 strOutLine에
	bool Pack_Loaded(SOURCE_IMG& tImg, const SPRITE_PACK_DESC& tDesc, std::string& strOutLine)
	{
		std::string strError;
		if (0 == tImg.iCanvasWidth)     // 캔버스 정보가 없으면 원작 캐릭터 기본값
		{
			tImg.iCanvasWidth = 500;
			tImg.iCanvasHeight = 500;
		}
		const int32_t iPivotX = tDesc.iPivotX >= 0 ? tDesc.iPivotX : tImg.iCanvasWidth / 2;
		const int32_t iPivotY = tDesc.iPivotY >= 0 ? tDesc.iPivotY : tImg.iCanvasHeight / 2;

		// 프레임마다 칸을 정한다 (여백 제거 방식)
		std::map<int32_t, PACK_RECT> mapCells;
		for (const auto& [iIndex, tFrame] : tImg.mapFrames)
		{
			mapCells[iIndex] = CSpritePacker::Get_CellRect(tDesc, tImg.iCanvasWidth, tImg.iCanvasHeight, tImg.tCommon,
				{ tFrame.iLeft, tFrame.iTop, tFrame.iWidth, tFrame.iHeight });
		}

		// 칸을 이미지에 배치한다: 시트면 줄 배치, 개별 PNG면 칸 하나가 이미지 한 장
		std::vector<PLACED_FRAME> vecPlaced;
		std::vector<PACK_IMAGE> vecSheets;
		if (tDesc.bSeparatePng)
		{
			// ponytail: 모든 PNG를 메모리에 만든 뒤 저장한다 (500x500 150장 = 150MB). 모자라면 한 장씩 만들고 저장하도록 바꾼다
			for (const auto& [iIndex, tCell] : mapCells)
			{
				vecPlaced.push_back({ iIndex, static_cast<int32_t>(vecSheets.size()), 0, 0, tCell.iWidth, tCell.iHeight });
				vecSheets.push_back({ tCell.iWidth, tCell.iHeight, {} });
			}
		}
		else
		{
			std::vector<int32_t> vecUsedHeight;
			if (!Place_Frames(mapCells, tDesc.iPageSize, tDesc.iPadding, tDesc.eVAlign, vecPlaced, vecUsedHeight, strError))
			{
				strOutLine = "[실패] " + tImg.strName + ": " + strError;
				return false;
			}
			for (int32_t iUsedHeight : vecUsedHeight)   // 높이는 실제로 쓴 만큼만
				vecSheets.push_back({ tDesc.iPageSize, (std::max)(1, iUsedHeight), {} });
		}
		for (PACK_IMAGE& tSheet : vecSheets)
			tSheet.vecRGBA.assign(static_cast<size_t>(tSheet.iWidth) * tSheet.iHeight * 4, 0);

		// 그림 조각을 칸 안 제자리에 복사한다. 칸 밖으로 나가는 부분은 버린다 (조각과 칸이 겹치는 네모만 복사)
		for (const PLACED_FRAME& tPlaced : vecPlaced)
		{
			const SOURCE_FRAME& tFrame = tImg.mapFrames.at(tPlaced.iIndex);
			const PACK_RECT& tCell = mapCells.at(tPlaced.iIndex);
			PACK_IMAGE& tSheet = vecSheets[static_cast<size_t>(tPlaced.iSheet)];

			const int32_t iLeft = (std::max)(tFrame.iLeft, tCell.iX);
			const int32_t iTop = (std::max)(tFrame.iTop, tCell.iY);
			const int32_t iRight = (std::min)(tFrame.iLeft + tFrame.iWidth, tCell.iX + tCell.iWidth);
			const int32_t iBottom = (std::min)(tFrame.iTop + tFrame.iHeight, tCell.iY + tCell.iHeight);
			if (iRight <= iLeft)
				continue;
			for (int32_t iY = iTop; iY < iBottom; ++iY)
			{
				memcpy(&tSheet.vecRGBA[(static_cast<size_t>(tPlaced.iY + iY - tCell.iY) * tSheet.iWidth + tPlaced.iX + iLeft - tCell.iX) * 4],
					&tFrame.pSource->vecRGBA[(static_cast<size_t>(tFrame.iSrcY + iY - tFrame.iTop) * tFrame.pSource->iWidth + tFrame.iSrcX + iLeft - tFrame.iLeft) * 4],
					static_cast<size_t>(iRight - iLeft) * 4);
			}
		}

		// 파일 이름은 UTF-8 이름에서 만든다 (sprite.json 안의 sheets 글자와 같게).
		// 시트: <이름>_<장>.png / 개별 PNG: <이름>/frame_<원작 번호>.png
		const path tOutDir(tDesc.wstrOutputDir);
		if (tDesc.bSeparatePng)
		{
			std::error_code tError;
			create_directories(tOutDir / path(std::u8string(tImg.strName.begin(), tImg.strName.end())), tError);
		}
		std::vector<std::string> vecSheetFiles;
		for (size_t i = 0; i < vecSheets.size(); ++i)
		{
			std::string strFile = tImg.strName + "_" + std::to_string(i) + ".png";
			if (tDesc.bSeparatePng)
			{
				char szFrame[32];
				std::snprintf(szFrame, sizeof(szFrame), "/frame_%03d.png", vecPlaced[i].iIndex);
				strFile = tImg.strName + szFrame;
			}
			const path tFilePath = tOutDir / path(std::u8string(strFile.begin(), strFile.end()));
			if (!Save_Png(tFilePath, vecSheets[i]))
			{
				strOutLine = "[실패] " + tImg.strName + ": PNG 저장 실패 (" + strFile + ")";
				return false;
			}
			vecSheetFiles.push_back(strFile);
		}

		const std::string strJson = Make_SpriteJson(tImg, iPivotX, iPivotY, vecSheetFiles, vecSheets, vecPlaced, mapCells);
		const std::string strJsonFile = tImg.strName + ".sprite.json";
		std::ofstream tOut(tOutDir / path(std::u8string(strJsonFile.begin(), strJsonFile.end())), std::ios::binary);
		tOut << strJson;
		if (!tOut)
		{
			strOutLine = "[실패] " + tImg.strName + ": sprite.json 저장 실패";
			return false;
		}

		strOutLine = "[완료] " + tImg.strName + ": 프레임 " + std::to_string(vecPlaced.size()) + "개 → ";
		if (tDesc.bSeparatePng)
		{
			strOutLine += "개별 PNG " + std::to_string(vecSheets.size()) + "장";
			return true;
		}
		strOutLine += "시트 " + std::to_string(vecSheets.size()) + "장 (";
		for (size_t i = 0; i < vecSheets.size(); ++i)
			strOutLine += (i ? ", " : "") + std::to_string(vecSheets[i].iWidth) + "x" + std::to_string(vecSheets[i].iHeight);
		strOutLine += ")";
		return true;
	}
}

PACK_RECT CSpritePacker::Get_CellRect(const SPRITE_PACK_DESC& tDesc, int32_t iCanvasWidth, int32_t iCanvasHeight, const PACK_RECT& tCommon, const PACK_RECT& tFrame)
{
	switch (tDesc.eTrim)
	{
	case PACK_TRIM::CANVAS:
		return { 0, 0, iCanvasWidth, iCanvasHeight };
	case PACK_TRIM::COMMON:
		return tCommon;
	case PACK_TRIM::CUSTOM:
	{
		// 캔버스 가운데를 중심으로 잡는다
		const int32_t iWidth = (std::max)(1, tDesc.iCustomWidth);
		const int32_t iHeight = (std::max)(1, tDesc.iCustomHeight);
		return { (iCanvasWidth - iWidth) / 2, (iCanvasHeight - iHeight) / 2, iWidth, iHeight };
	}
	default:
		return tFrame;
	}
}

PACK_RECT CSpritePacker::Get_CommonRect(const NPK_IMG_DATA& tData)
{
	if (tData.vecFrames.empty())
		return {};

	int32_t iLeft = INT32_MAX, iTop = INT32_MAX, iRight = INT32_MIN, iBottom = INT32_MIN;
	for (const NPK_FRAME& tFrame : tData.vecFrames)
	{
		iLeft = (std::min)(iLeft, tFrame.iLeft);
		iTop = (std::min)(iTop, tFrame.iTop);
		iRight = (std::max)(iRight, tFrame.iLeft + tFrame.iWidth);
		iBottom = (std::max)(iBottom, tFrame.iTop + tFrame.iHeight);
	}
	return { iLeft, iTop, iRight - iLeft, iBottom - iTop };
}

SPRITE_PACK_REPORT CSpritePacker::Pack(const SPRITE_PACK_DESC& tDesc)
{
	SPRITE_PACK_REPORT tReport;

	if (tDesc.iPageSize < MIN_PAGE_SIZE || tDesc.iPageSize > MAX_PAGE_SIZE || tDesc.iPadding < 0 || tDesc.iPadding > MAX_PADDING)
	{
		tReport.vecLines.push_back("[실패] 페이지 크기(" + std::to_string(MIN_PAGE_SIZE) + "~" + std::to_string(MAX_PAGE_SIZE) +
			") 또는 간격(0~" + std::to_string(MAX_PADDING) + ")이 범위 밖");
		tReport.iFailed = static_cast<int32_t>(tDesc.vecNpkEntries.size());
		return tReport;
	}

	std::error_code tError;
	create_directories(path(tDesc.wstrOutputDir), tError);
	if (tError || !is_directory(path(tDesc.wstrOutputDir)))
	{
		tReport.vecLines.push_back("[실패] 출력 폴더를 만들 수 없음: " + To_Utf8(tDesc.wstrOutputDir));
		tReport.iFailed = static_cast<int32_t>(tDesc.vecNpkEntries.size());
		return tReport;
	}

	// 읽기에 성공한 IMG만 패킹으로 넘긴다. 한 IMG가 실패해도 나머지는 계속한다
	auto Pack_AndReport = [&tReport, &tDesc](bool bLoaded, SOURCE_IMG& tImg, const std::string& strInputName, const std::string& strLoadError)
		{
			std::string strLine = "[실패] " + strInputName + ": " + strLoadError;
			if (bLoaded && Pack_Loaded(tImg, tDesc, strLine))
				++tReport.iSucceeded;
			else
				++tReport.iFailed;
			tReport.vecLines.push_back(std::move(strLine));
		};

	CNpkSource tNpk;
	std::string strError;
	if (!tNpk.Open(tDesc.wstrNpkPath, strError))
	{
		tReport.vecLines.push_back("[실패] NPK를 열 수 없음: " + strError);
		tReport.iFailed = static_cast<int32_t>(tDesc.vecNpkEntries.size());
		return tReport;
	}
	for (int32_t iEntry : tDesc.vecNpkEntries)
	{
		SOURCE_IMG tImg;
		const bool bLoaded = Load_NpkImg(tNpk, iEntry, tImg, strError);
		const bool bValidEntry = iEntry >= 0 && iEntry < tNpk.Get_EntryCount();
		Pack_AndReport(bLoaded, tImg, bValidEntry ? tNpk.Get_EntryPath(iEntry) : std::to_string(iEntry), strError);
	}
	return tReport;
}

namespace
{
	// 가장 앞 번호 프레임의 맨 아래 불투명 픽셀 바로 아래(발끝)
	bool Measure_FootPivot(const SOURCE_IMG& tImg, int32_t& iOutX, int32_t& iOutY, std::string& strOutError)
	{
		constexpr uint8_t MIN_ALPHA = 32;	// 흐린 가장자리, 그림자는 발로 보지 않는다
		const SOURCE_FRAME& tFrame = tImg.mapFrames.begin()->second;
		for (int32_t iRow = tFrame.iHeight - 1; iRow >= 0; --iRow)
		{
			const uint8_t* pRow = &tFrame.pSource->vecRGBA[(static_cast<size_t>(tFrame.iSrcY + iRow) * tFrame.pSource->iWidth + tFrame.iSrcX) * 4];
			for (int32_t iCol = 0; iCol < tFrame.iWidth; ++iCol)
			{
				if (pRow[iCol * 4 + 3] <= MIN_ALPHA)
					continue;
				iOutX = (tImg.iCanvasWidth > 0 ? tImg.iCanvasWidth : 500) / 2;	// 캔버스 정보가 없으면 Pack_Loaded와 같은 기본값
				iOutY = tFrame.iTop + iRow + 1;
				return true;
			}
		}

		strOutError = "가장 앞 프레임(frame_" + std::to_string(tFrame.iIndex) + ")이 비어 있음";
		return false;
	}
}

bool CSpritePacker::Find_FootPivot(const wstring& wstrNpkPath, int32_t iNpkEntry, int32_t& iOutX, int32_t& iOutY, std::string& strOutError)
{
	// ponytail: 프레임 하나만 필요하지만 IMG 전체를 읽는다. 느리면 첫 프레임만 읽도록 나눈다
	CNpkSource tNpk;
	SOURCE_IMG tImg;
	return tNpk.Open(wstrNpkPath, strOutError) && Load_NpkImg(tNpk, iNpkEntry, tImg, strOutError) && Measure_FootPivot(tImg, iOutX, iOutY, strOutError);
}

bool CSpritePacker::Find_FootPivotInSprite(const wstring& wstrSpriteJsonPath, int32_t& iOutX, int32_t& iOutY, std::string& strOutError)
{
	const path tJsonPath(wstrSpriteJsonPath);
	std::ifstream tFile(tJsonPath);
	if (!tFile.is_open())
	{
		strOutError = "sprite.json을 열 수 없음";
		return false;
	}

	try
	{
		const ordered_json tRoot = ordered_json::parse(tFile);
		SOURCE_IMG tImg;
		tImg.iCanvasWidth = tRoot.at("canvas").at(0).get<int32_t>();
		tImg.iCanvasHeight = tRoot.at("canvas").at(1).get<int32_t>();

		// 그림이 있는 가장 앞 프레임 하나만 본다
		const ordered_json& tFrames = tRoot.at("frames");
		for (size_t i = 0; i < tFrames.size(); ++i)
		{
			const ordered_json& tFrame = tFrames[i];
			if (tFrame.is_null())
				continue;

			// 시트 PNG 읽기 (DirectXTex WIC). sRGB 변환 없이 RGBA 바이트 그대로
			const std::string strSheet = tRoot.at("sheets").at(tFrame.at("sheet").get<size_t>()).get<std::string>();
			DirectX::ScratchImage tLoaded;
			if (FAILED(DirectX::LoadFromWICFile((tJsonPath.parent_path() / path(std::u8string(strSheet.begin(), strSheet.end()))).c_str(),
				DirectX::WIC_FLAGS_FORCE_RGB | DirectX::WIC_FLAGS_IGNORE_SRGB, nullptr, tLoaded)))
			{
				strOutError = "시트 PNG를 읽을 수 없음: " + strSheet;
				return false;
			}
			const DirectX::Image* pImage = tLoaded.GetImage(0, 0, 0);
			DirectX::ScratchImage tConverted;
			if (DXGI_FORMAT_R8G8B8A8_UNORM != pImage->format)
			{
				if (FAILED(DirectX::Convert(*pImage, DXGI_FORMAT_R8G8B8A8_UNORM, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, tConverted)))
				{
					strOutError = "시트 PNG 형식을 바꿀 수 없음: " + strSheet;
					return false;
				}
				pImage = tConverted.GetImage(0, 0, 0);
			}
			auto pSheet = std::make_shared<PACK_IMAGE>();
			pSheet->iWidth = static_cast<int32_t>(pImage->width);
			pSheet->iHeight = static_cast<int32_t>(pImage->height);
			pSheet->vecRGBA.resize(pImage->width * pImage->height * 4);
			for (size_t iRow = 0; iRow < pImage->height; ++iRow)
				memcpy(&pSheet->vecRGBA[iRow * pImage->width * 4], pImage->pixels + iRow * pImage->rowPitch, pImage->width * 4);

			const ordered_json& tSrc = tFrame.at("src");
			SOURCE_FRAME tSource{ static_cast<int32_t>(i), pSheet, tSrc.at(0).get<int32_t>(), tSrc.at(1).get<int32_t>(), tSrc.at(2).get<int32_t>(), tSrc.at(3).get<int32_t>(),
				tFrame.at("origin").at(0).get<int32_t>(), tFrame.at("origin").at(1).get<int32_t>() };
			if (tSource.iSrcX < 0 || tSource.iSrcY < 0 || tSource.iSrcX + tSource.iWidth > pSheet->iWidth || tSource.iSrcY + tSource.iHeight > pSheet->iHeight)
			{
				strOutError = "프레임 영역이 시트 PNG 밖";
				return false;
			}
			Add_Frame(tImg, tSource);
			return Measure_FootPivot(tImg, iOutX, iOutY, strOutError);
		}
		strOutError = "그림이 있는 프레임이 없음";
	}
	catch (const std::exception& tException)
	{
		strOutError = std::string("sprite.json 형식 오류: ") + tException.what();
	}
	return false;
}
