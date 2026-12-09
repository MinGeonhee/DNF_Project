#include "pch.h"
#include "CSpritePacker.h"

#include "DirectXTex.h"

#include <fstream>
#include <memory>
#include <optional>
#include <regex>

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

	// RGBA 8비트 이미지 (한 줄 = 가로 × 4바이트, 줄 사이 여백 없음)
	struct PACK_IMAGE
	{
		int32_t					iWidth{ 0 };
		int32_t					iHeight{ 0 };
		std::vector<uint8_t>	vecRGBA;
	};

	// PNG 읽기 (DirectXTex WIC). sRGB 변환 없이 바이트 그대로 RGBA로 받는다
	bool Load_Png(const path& tPath, PACK_IMAGE& tOutImage)
	{
		DirectX::ScratchImage tLoaded;
		if (FAILED(DirectX::LoadFromWICFile(tPath.c_str(), DirectX::WIC_FLAGS_FORCE_RGB | DirectX::WIC_FLAGS_IGNORE_SRGB, nullptr, tLoaded)))
			return false;

		const DirectX::Image* pImage = tLoaded.GetImage(0, 0, 0);
		DirectX::ScratchImage tConverted;
		if (DXGI_FORMAT_R8G8B8A8_UNORM != pImage->format)
		{
			// 팔레트, 회색조 PNG 등
			if (FAILED(DirectX::Convert(*pImage, DXGI_FORMAT_R8G8B8A8_UNORM, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, tConverted)))
				return false;
			pImage = tConverted.GetImage(0, 0, 0);
		}

		tOutImage.iWidth = static_cast<int32_t>(pImage->width);
		tOutImage.iHeight = static_cast<int32_t>(pImage->height);
		const size_t iRowBytes = pImage->width * 4;
		tOutImage.vecRGBA.resize(iRowBytes * pImage->height);
		for (size_t iRow = 0; iRow < pImage->height; ++iRow)
			memcpy(&tOutImage.vecRGBA[iRow * iRowBytes], pImage->pixels + iRow * pImage->rowPitch, iRowBytes);
		return true;
	}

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
	};

	// ===== Rabi 출력 해석 (Rabi 형식에 기대는 부분은 여기까지) =====

	// 줄 안의 "키=값"을 모두 뽑는다. 값에 공백이 없다고 가정
	std::map<std::string, std::string> Parse_KeyValues(const std::string& strLine)
	{
		std::map<std::string, std::string> mapResult;
		static const std::regex tPattern(R"(([^\s=]+)=([^\s]+))");
		for (auto iter = std::sregex_iterator(strLine.begin(), strLine.end(), tPattern); iter != std::sregex_iterator(); ++iter)
			mapResult[(*iter)[1].str()] = (*iter)[2].str();
		return mapResult;
	}

	// "33x97", "250,323" 같은 두 정수
	bool Parse_Pair(const std::string& strText, char chSeparator, int32_t& iOutA, int32_t& iOutB)
	{
		const size_t iPos = strText.find(chSeparator);
		if (std::string::npos == iPos)
			return false;
		try
		{
			iOutA = std::stoi(strText.substr(0, iPos));
			iOutB = std::stoi(strText.substr(iPos + 1));
		}
		catch (...)
		{
			return false;
		}
		return true;
	}

	std::optional<int32_t> Parse_FrameNumber(const std::string& strLine)
	{
		static const std::regex tPattern(R"(frame_(\d+))");
		std::smatch tMatch;
		if (std::regex_search(strLine, tMatch, tPattern))
			return std::stoi(tMatch[1].str());
		return std::nullopt;
	}

	// 캔버스 크기: "원본캔버스=500x500"처럼 키에 '캔버스' 또는 'canvas'가 들어간 값
	void Read_Canvas(const std::map<std::string, std::string>& mapValues, SOURCE_IMG& tImg)
	{
		for (const auto& [strKey, strValue] : mapValues)
		{
			if (std::string::npos == strKey.find("캔버스") && std::string::npos == strKey.find("canvas"))
				continue;
			int32_t iWidth = 0, iHeight = 0;
			if (Parse_Pair(strValue, 'x', iWidth, iHeight))
			{
				tImg.iCanvasWidth = iWidth;
				tImg.iCanvasHeight = iHeight;
			}
		}
	}

	void Add_Frame(SOURCE_IMG& tImg, const SOURCE_FRAME& tFrame)
	{
		tImg.mapFrames[tFrame.iIndex] = tFrame;
		tImg.iMaxIndex = (std::max)(tImg.iMaxIndex, tFrame.iIndex);
	}

	// A) sheet.png + sheet_layout.txt
	//    frame_000  x=0  y=0  size=33x97  left=231  top=226  원본캔버스=500x500
	bool Load_SheetLayout(const path& tDir, SOURCE_IMG& tImg, std::string& strError)
	{
		auto pSheet = std::make_shared<PACK_IMAGE>();
		if (!Load_Png(tDir / L"sheet.png", *pSheet))
		{
			strError = "sheet.png를 읽을 수 없음";
			return false;
		}

		std::ifstream tFile(tDir / L"sheet_layout.txt", std::ios::binary);
		std::string strLine;
		while (std::getline(tFile, strLine))
		{
			if (strLine.empty() || '#' == strLine[0])
				continue;
			const std::optional<int32_t> iIndex = Parse_FrameNumber(strLine);
			if (!iIndex)
				continue;
			std::map<std::string, std::string> mapValues = Parse_KeyValues(strLine);

			// 빈 프레임: Rabi가 자리(x, y, size)만 적고 left/top을 쓰지 않는다 ("(빈 프레임, 이미지 없음)").
			// 프레임으로 넣지 않고 번호만 센다 → sprite.json에서 null (FORMAT.md 1절), 읽는 쪽은 그 프레임을 그리지 않는다
			if (0 == mapValues.count("left") && 0 == mapValues.count("top"))
			{
				tImg.iMaxIndex = (std::max)(tImg.iMaxIndex, *iIndex);
				continue;
			}

			SOURCE_FRAME tFrame;
			tFrame.iIndex = *iIndex;
			tFrame.pSource = pSheet;
			try
			{
				tFrame.iSrcX = std::stoi(mapValues.at("x"));
				tFrame.iSrcY = std::stoi(mapValues.at("y"));
				tFrame.iLeft = std::stoi(mapValues.at("left"));
				tFrame.iTop = std::stoi(mapValues.at("top"));
			}
			catch (...)
			{
				strError = "sheet_layout.txt 형식을 알 수 없음: " + strLine;
				return false;
			}
			if (!Parse_Pair(mapValues["size"], 'x', tFrame.iWidth, tFrame.iHeight))
			{
				strError = "size 값 오류: " + strLine;
				return false;
			}
			if (tFrame.iSrcX < 0 || tFrame.iSrcY < 0 || tFrame.iSrcX + tFrame.iWidth > pSheet->iWidth || tFrame.iSrcY + tFrame.iHeight > pSheet->iHeight)
			{
				strError = "영역이 sheet.png 밖: " + strLine;
				return false;
			}

			Read_Canvas(mapValues, tImg);
			Add_Frame(tImg, tFrame);
		}
		return true;
	}

	// B) frame_NNN.png + trim_offsets.txt. 줄마다 frame 번호와 left=, top= (또는 x=, y=). 크기는 PNG에서 읽는다
	bool Load_TrimOffsets(const path& tDir, SOURCE_IMG& tImg, std::string& strError)
	{
		std::ifstream tFile(tDir / L"trim_offsets.txt", std::ios::binary);
		std::string strLine;
		while (std::getline(tFile, strLine))
		{
			if (strLine.empty() || '#' == strLine[0])
				continue;
			const std::optional<int32_t> iIndex = Parse_FrameNumber(strLine);
			if (!iIndex)
				continue;
			std::map<std::string, std::string> mapValues = Parse_KeyValues(strLine);

			SOURCE_FRAME tFrame;
			tFrame.iIndex = *iIndex;
			const char* pLeftKey = mapValues.count("left") ? "left" : (mapValues.count("x") ? "x" : nullptr);
			const char* pTopKey = mapValues.count("top") ? "top" : (mapValues.count("y") ? "y" : nullptr);
			if (nullptr == pLeftKey || nullptr == pTopKey)
			{
				strError = "trim_offsets.txt에서 left/top을 찾지 못함: " + strLine;
				return false;
			}
			try
			{
				tFrame.iLeft = std::stoi(mapValues[pLeftKey]);
				tFrame.iTop = std::stoi(mapValues[pTopKey]);
			}
			catch (...)
			{
				strError = "left/top 값 오류: " + strLine;
				return false;
			}

			char szName[32];
			std::snprintf(szName, sizeof(szName), "frame_%03d.png", tFrame.iIndex);
			tFrame.pSource = std::make_shared<PACK_IMAGE>();
			if (!Load_Png(tDir / szName, *tFrame.pSource))
			{
				strError = std::string(szName) + "를 읽을 수 없음";
				return false;
			}
			tFrame.iWidth = tFrame.pSource->iWidth;
			tFrame.iHeight = tFrame.pSource->iHeight;

			Read_Canvas(mapValues, tImg);
			Add_Frame(tImg, tFrame);
		}
		return true;
	}

	bool Load_Input(const path& tDir, SOURCE_IMG& tImg, std::string& strError)
	{
		wstring wstrName = tDir.filename().wstring();
		if (wstrName.size() > 4 && 0 == _wcsicmp(wstrName.c_str() + wstrName.size() - 4, L".img"))
			wstrName.resize(wstrName.size() - 4);
		tImg.strName = To_Utf8(wstrName);

		bool bLoaded = false;
		if (exists(tDir / L"sheet_layout.txt") && exists(tDir / L"sheet.png"))
			bLoaded = Load_SheetLayout(tDir, tImg, strError);
		else if (exists(tDir / L"trim_offsets.txt"))
			bLoaded = Load_TrimOffsets(tDir, tImg, strError);
		else
		{
			strError = "sheet_layout.txt(+sheet.png) 또는 trim_offsets.txt가 없음";
			return false;
		}

		if (bLoaded && tImg.mapFrames.empty())
		{
			strError = "프레임을 하나도 찾지 못함";
			return false;
		}
		return bLoaded;
	}

	// ===== 배치 =====

	struct PLACED_FRAME
	{
		int32_t		iIndex{ 0 };
		int32_t		iSheet{ 0 };
		int32_t		iX{ 0 };
		int32_t		iY{ 0 };
		int32_t		iWidth{ 0 };
		int32_t		iHeight{ 0 };
	};

	// 줄 배치 (shelf packing): 번호 순으로 왼쪽→오른쪽, 넘치면 다음 줄, 세로가 넘치면 다음 장.
	// vecOutUsedHeight: 장마다 실제로 쓴 높이 (시트 이미지 높이)
	bool Place_Frames(const SOURCE_IMG& tImg, int32_t iPageSize, int32_t iPadding,
		std::vector<PLACED_FRAME>& vecOutPlaced, std::vector<int32_t>& vecOutUsedHeight, std::string& strError)
	{
		int32_t iSheet = 0, iCursorX = iPadding, iCursorY = iPadding, iRowHeight = 0;
		vecOutUsedHeight.assign(1, 0);

		for (const auto& [iIndex, tFrame] : tImg.mapFrames)
		{
			if (tFrame.iWidth + 2 * iPadding > iPageSize || tFrame.iHeight + 2 * iPadding > iPageSize)
			{
				strError = "frame_" + std::to_string(iIndex) + "이(가) 시트 한 장(" + std::to_string(iPageSize) + ")보다 큼. 페이지 크기를 키우세요";
				return false;
			}
			if (iCursorX + tFrame.iWidth + iPadding > iPageSize)		// 가로 넘침 → 다음 줄
			{
				iCursorY += iRowHeight + iPadding;
				iCursorX = iPadding;
				iRowHeight = 0;
			}
			if (iCursorY + tFrame.iHeight + iPadding > iPageSize)		// 세로 넘침 → 다음 장
			{
				++iSheet;
				iCursorX = iPadding;
				iCursorY = iPadding;
				iRowHeight = 0;
				vecOutUsedHeight.push_back(0);
			}

			vecOutPlaced.push_back({ iIndex, iSheet, iCursorX, iCursorY, tFrame.iWidth, tFrame.iHeight });
			iCursorX += tFrame.iWidth + iPadding;
			iRowHeight = (std::max)(iRowHeight, tFrame.iHeight);
			vecOutUsedHeight[iSheet] = (std::max)(vecOutUsedHeight[iSheet], iCursorY + tFrame.iHeight + iPadding);
		}
		return true;
	}

	// ===== 출력 =====

	// sprite.json: 사람이 diff, 검토하기 쉽게 frames는 한 줄에 하나씩 (외부 AnimPacker와 같은 글자 모양)
	std::string Make_SpriteJson(const SOURCE_IMG& tImg, int32_t iPivotX, int32_t iPivotY,
		const std::vector<std::string>& vecSheetFiles, const std::vector<PACK_IMAGE>& vecSheets, const std::vector<PLACED_FRAME>& vecPlaced)
	{
		// 시트 픽셀 크기: 읽는 쪽이 PNG를 열지 않고 src → UV를 계산할 수 있게 같이 적는다
		ordered_json tSheetSizes = ordered_json::array();
		for (const PACK_IMAGE& tSheet : vecSheets)
			tSheetSizes.push_back({ tSheet.iWidth, tSheet.iHeight });

		std::vector<ordered_json> vecFrames(static_cast<size_t>(tImg.iMaxIndex + 1), nullptr);	// 빈 번호는 null
		for (const PLACED_FRAME& tPlaced : vecPlaced)
		{
			const SOURCE_FRAME& tFrame = tImg.mapFrames.at(tPlaced.iIndex);
			vecFrames[static_cast<size_t>(tPlaced.iIndex)] = {
				{ "sheet", tPlaced.iSheet },
				{ "src", { tPlaced.iX, tPlaced.iY, tPlaced.iWidth, tPlaced.iHeight } },
				{ "origin", { tFrame.iLeft, tFrame.iTop } } };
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

	// IMG 하나를 패킹해 저장한다. 성공하면 결과 요약을 strOutLine에
	bool Pack_One(const path& tInputDir, const SPRITE_PACK_DESC& tDesc, std::string& strOutLine)
	{
		SOURCE_IMG tImg;
		std::string strError;
		if (!Load_Input(tInputDir, tImg, strError))
		{
			strOutLine = "[실패] " + To_Utf8(tInputDir.wstring()) + ": " + strError;
			return false;
		}
		if (0 == tImg.iCanvasWidth)		// 캔버스 정보가 없으면 원작 캐릭터 기본값
		{
			tImg.iCanvasWidth = 500;
			tImg.iCanvasHeight = 500;
		}
		const int32_t iPivotX = tDesc.iPivotX >= 0 ? tDesc.iPivotX : tImg.iCanvasWidth / 2;
		const int32_t iPivotY = tDesc.iPivotY >= 0 ? tDesc.iPivotY : tImg.iCanvasHeight / 2;

		std::vector<PLACED_FRAME> vecPlaced;
		std::vector<int32_t> vecUsedHeight;
		if (!Place_Frames(tImg, tDesc.iPageSize, tDesc.iPadding, vecPlaced, vecUsedHeight, strError))
		{
			strOutLine = "[실패] " + tImg.strName + ": " + strError;
			return false;
		}

		// 시트 이미지: 높이는 실제로 쓴 만큼만
		std::vector<PACK_IMAGE> vecSheets(vecUsedHeight.size());
		for (size_t i = 0; i < vecSheets.size(); ++i)
		{
			vecSheets[i].iWidth = tDesc.iPageSize;
			vecSheets[i].iHeight = (std::max)(1, vecUsedHeight[i]);
			vecSheets[i].vecRGBA.assign(static_cast<size_t>(vecSheets[i].iWidth) * vecSheets[i].iHeight * 4, 0);
		}
		for (const PLACED_FRAME& tPlaced : vecPlaced)
		{
			const SOURCE_FRAME& tFrame = tImg.mapFrames.at(tPlaced.iIndex);
			PACK_IMAGE& tSheet = vecSheets[static_cast<size_t>(tPlaced.iSheet)];
			for (int32_t iRow = 0; iRow < tPlaced.iHeight; ++iRow)
			{
				memcpy(&tSheet.vecRGBA[(static_cast<size_t>(tPlaced.iY + iRow) * tSheet.iWidth + tPlaced.iX) * 4],
					&tFrame.pSource->vecRGBA[(static_cast<size_t>(tFrame.iSrcY + iRow) * tFrame.pSource->iWidth + tFrame.iSrcX) * 4],
					static_cast<size_t>(tPlaced.iWidth) * 4);
			}
		}

		// 파일 이름은 UTF-8 이름에서 만든다 (sprite.json 안의 sheets 글자와 같게)
		const path tOutDir(tDesc.wstrOutputDir);
		std::vector<std::string> vecSheetFiles;
		for (size_t i = 0; i < vecSheets.size(); ++i)
		{
			const std::string strFile = tImg.strName + "_" + std::to_string(i) + ".png";
			const path tFilePath = tOutDir / path(std::u8string(strFile.begin(), strFile.end()));
			if (!Save_Png(tFilePath, vecSheets[i]))
			{
				strOutLine = "[실패] " + tImg.strName + ": PNG 저장 실패 (" + strFile + ")";
				return false;
			}
			vecSheetFiles.push_back(strFile);
		}

		const std::string strJson = Make_SpriteJson(tImg, iPivotX, iPivotY, vecSheetFiles, vecSheets, vecPlaced);
		const std::string strJsonFile = tImg.strName + ".sprite.json";
		std::ofstream tOut(tOutDir / path(std::u8string(strJsonFile.begin(), strJsonFile.end())), std::ios::binary);
		tOut << strJson;
		if (!tOut)
		{
			strOutLine = "[실패] " + tImg.strName + ": sprite.json 저장 실패";
			return false;
		}

		strOutLine = "[완료] " + tImg.strName + ": 프레임 " + std::to_string(vecPlaced.size()) + "개 → 시트 " + std::to_string(vecSheets.size()) + "장 (";
		for (size_t i = 0; i < vecSheets.size(); ++i)
			strOutLine += (i ? ", " : "") + std::to_string(vecSheets[i].iWidth) + "x" + std::to_string(vecSheets[i].iHeight);
		strOutLine += ")";
		return true;
	}
}

SPRITE_PACK_REPORT CSpritePacker::Pack(const SPRITE_PACK_DESC& tDesc)
{
	SPRITE_PACK_REPORT tReport;

	if (tDesc.iPageSize < MIN_PAGE_SIZE || tDesc.iPageSize > MAX_PAGE_SIZE || tDesc.iPadding < 0 || tDesc.iPadding > MAX_PADDING)
	{
		tReport.vecLines.push_back("[실패] 페이지 크기(" + std::to_string(MIN_PAGE_SIZE) + "~" + std::to_string(MAX_PAGE_SIZE) +
			") 또는 간격(0~" + std::to_string(MAX_PADDING) + ")이 범위 밖");
		tReport.iFailed = static_cast<int32_t>(tDesc.vecInputDirs.size());
		return tReport;
	}

	std::error_code tError;
	create_directories(path(tDesc.wstrOutputDir), tError);
	if (tError || !is_directory(path(tDesc.wstrOutputDir)))
	{
		tReport.vecLines.push_back("[실패] 출력 폴더를 만들 수 없음: " + To_Utf8(tDesc.wstrOutputDir));
		tReport.iFailed = static_cast<int32_t>(tDesc.vecInputDirs.size());
		return tReport;
	}

	for (const wstring& wstrInput : tDesc.vecInputDirs)
	{
		std::string strLine;
		if (Pack_One(path(wstrInput), tDesc, strLine))
			++tReport.iSucceeded;
		else
			++tReport.iFailed;
		tReport.vecLines.push_back(std::move(strLine));
	}
	return tReport;
}

bool CSpritePacker::Find_FootPivot(const wstring& wstrInputDir, int32_t& iOutX, int32_t& iOutY, std::string& strOutError)
{
	// ponytail: 프레임 하나만 필요하지만 Load_Input으로 IMG 전체를 읽는다. 느리면 첫 프레임만 읽도록 나눈다
	SOURCE_IMG tImg;
	if (!Load_Input(path(wstrInputDir), tImg, strOutError))
		return false;

	constexpr uint8_t MIN_ALPHA = 32;	// 흐린 가장자리, 그림자는 발로 보지 않는다
	const SOURCE_FRAME& tFrame = tImg.mapFrames.begin()->second;
	for (int32_t iRow = tFrame.iHeight - 1; iRow >= 0; --iRow)
	{
		const uint8_t* pRow = &tFrame.pSource->vecRGBA[(static_cast<size_t>(tFrame.iSrcY + iRow) * tFrame.pSource->iWidth + tFrame.iSrcX) * 4];
		for (int32_t iCol = 0; iCol < tFrame.iWidth; ++iCol)
		{
			if (pRow[iCol * 4 + 3] <= MIN_ALPHA)
				continue;
			iOutX = (tImg.iCanvasWidth > 0 ? tImg.iCanvasWidth : 500) / 2;	// 캔버스 정보가 없으면 Pack_One과 같은 기본값
			iOutY = tFrame.iTop + iRow + 1;
			return true;
		}
	}

	strOutError = "가장 앞 프레임(frame_" + std::to_string(tFrame.iIndex) + ")이 비어 있음";
	return false;
}
