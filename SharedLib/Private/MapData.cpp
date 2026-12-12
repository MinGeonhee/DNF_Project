#include "pch.h"
#include "MapData.h"
#include <cmath>
#include <format>
#include <fstream>
#include <iterator>
#include <limits>
#include "json.hpp"		// 이 파일에서만 include한다 (MapData.h를 쓰는 쪽에 json이 퍼지지 않게)

// 4단계: Serialize_Map, Load_Map 은 아직 빈 구현.
//
// 오류 문자열 규칙: 영어 + UTF-8. 경로도 UTF-8로 바꿔 붙인다 (Path_ToUtf8)

NS_BEGIN(Shared)

namespace
{
	using JSON = nlohmann::json;
	// 실패 경로를 한 곳으로 모은다. pOutError가 nullptr이면 쓰지 않는다
	void Set_Error(std::string* pOutError, std::string strMessage)
	{
		if (pOutError)
			*pOutError = std::move(strMessage);
	}

	// 오류 문자열에 넣을 경로. path::string()은 시스템 코드페이지(CP949)로 바꾸다가
	// 표현할 수 없는 글자에서 예외를 던질 수 있으므로 u8string()을 쓴다.
	// u8string()도 깨진 UTF-16 경로에서는 예외를 던질 수 있어 잡아서 대체 문자열을 쓴다
	std::string Path_ToUtf8(const std::filesystem::path& Path)
	{
		try
		{
			const std::u8string strU8 = Path.u8string();
			return std::string(strU8.begin(), strU8.end());
		}
		catch (const std::exception&)
		{
			return "<unprintable path>";
		}
	}

	// 16진수 한 글자 → 0~15. 16진수가 아니면 -1. 대소문자 모두 허용
	int32_t Hex_ToNibble(char ch)
	{
		if (ch >= '0' && ch <= '9')	return ch - '0';
		if (ch >= 'a' && ch <= 'f')	return ch - 'a' + 10;
		if (ch >= 'A' && ch <= 'F')	return ch - 'A' + 10;
		return -1;
	}

	// 오류 문자열에 넣을 글자. 출력 가능한 ASCII가 아니면 바이트 값으로 쓴다
	// (한글 같은 여러 바이트 글자의 첫 바이트만 그대로 넣으면 오류 문자열이 깨진 UTF-8이 된다)
	std::string Char_ToPrintable(char ch)
	{
		const unsigned char byte = static_cast<unsigned char>(ch);
		if (byte >= 0x20 && byte < 0x7F)
			return std::format("'{}'", ch);
		return std::format("byte 0x{:02X}", byte);
	}

	// 객체의 숫자 필드를 float로 읽는다. 실패하면 false, strOutError에 "<strName>: <이유>"를 넣는다.
	//  - strName: 오류에 쓸 전체 이름 ("origin.x", "spawns[2].x")
	//  - double → float 변환 전에 범위를 검사한다. float 범위 밖 값의 변환은 정의되지 않은 동작이고,
	//    1e400 같은 값은 nlohmann가 inf로 읽는다
	bool Read_Float(const JSON& Obj, const char* pKey, std::string_view strName, float& fOut, std::string& strOutError)
	{
		const auto iter = Obj.find(pKey);
		if (iter == Obj.end())
		{
			strOutError = std::format("{}: missing", strName);
			return false;
		}
		if (!iter->is_number())
		{
			strOutError = std::format("{}: not a number", strName);
			return false;
		}

		const double dValue = iter->get<double>();
		if (!(std::abs(dValue) <= static_cast<double>(std::numeric_limits<float>::max())))
		{
			strOutError = std::format("{}: out of float range", strName);
			return false;
		}

		fOut = static_cast<float>(dValue);
		return true;
	}
}

// 파일 전체를 바이트 그대로 읽는다 (바이너리 모드: 줄바꿈 변환 없음).
// UTF-8 BOM은 여기서 지우지 않는다. BOM 허용은 Parse_Map이 맡는다 (문자열만으로 테스트할 때도 같은 규칙)
std::optional<std::string> Read_TextFile(const std::filesystem::path& Path, std::string* pOutError)
{
	std::ifstream File(Path, std::ios::binary);
	if (!File.is_open())
	{
		Set_Error(pOutError, "Read_TextFile: cannot open file: " + Path_ToUtf8(Path));
		return std::nullopt;
	}

	std::string strText{ std::istreambuf_iterator<char>(File), std::istreambuf_iterator<char>() };
	if (File.bad())
	{
		Set_Error(pOutError, "Read_TextFile: read error: " + Path_ToUtf8(Path));
		return std::nullopt;
	}

	return strText;
}

// 문자열을 바이트 그대로 쓴다. 기존 파일은 덮어쓴다.
//  - 바이너리 모드: "\n"이 "\r\n"으로 바뀌지 않아 어느 PC에서 저장해도 같은 파일이 된다
//  - BOM을 붙이지 않는다 (UTF-8, BOM 없음)
//  - 폴더는 만들지 않는다. 없는 폴더면 열기 실패로 보고한다
bool Write_TextFile(const std::filesystem::path& Path, std::string_view strText, std::string* pOutError)
{
	std::ofstream File(Path, std::ios::binary | std::ios::trunc);
	if (!File.is_open())
	{
		Set_Error(pOutError, "Write_TextFile: cannot open file: " + Path_ToUtf8(Path));
		return false;
	}

	File.write(strText.data(), static_cast<std::streamsize>(strText.size()));
	File.close();	// close에서 버퍼를 비우다 실패하는 경우도 잡기 위해 직접 닫고 검사한다
	if (File.fail())
	{
		Set_Error(pOutError, "Write_TextFile: write error: " + Path_ToUtf8(Path));
		return false;
	}

	return true;
}

// 검증 규칙은 작업 문서(Docs/Work/map-file.md) "검증 규칙" 절. 첫 번째 오류에서 멈춘다.
// 읽은 값은 지역 변수에 모으고, CTileGrid::Create가 성공한 뒤 마지막에 MAP_DATA를 조립한다 (MAP_DATA는 기본 생성 불가)
std::optional<MAP_DATA> Parse_Map(std::string_view strJson, std::string* pOutError)
{
	// 실패 경로는 이 람다 하나 ("Parse_Map: " 접두사도 여기서만 붙인다)
	auto Fail = [pOutError](std::string_view strMessage) -> std::optional<MAP_DATA>
	{
		Set_Error(pOutError, std::format("Parse_Map: {}", strMessage));
		return std::nullopt;
	};

	// 아래 검사들은 타입을 먼저 확인하므로 nlohmann가 예외를 던지지 않지만,
	// 놓친 경로가 있어도 예외가 함수 밖으로 나가지 않도록 전체를 감싼다 (파싱 오류도 여기서 잡는다)
	try
	{
		// 1. UTF-8 BOM 허용. nlohmann도 BOM을 건너뛰지만, 형식 규칙이므로 라이브러리 동작에 기대지 않는다
		constexpr std::string_view strBom = "\xEF\xBB\xBF";
		if (strJson.starts_with(strBom))
			strJson.remove_prefix(strBom.size());

		// 2. JSON 문법. 잘못되면 parse_error가 던져지고 아래 catch에서 줄·열이 담긴 메시지로 바뀐다
		const JSON Root = JSON::parse(strJson);
		if (!Root.is_object())
			return Fail("root: not an object");

		std::string strError;

		// 3. version. 다른 버전은 구조가 다를 수 있으므로 가장 먼저 검사한다
		const auto iterVersion = Root.find("version");
		if (iterVersion == Root.end())
			return Fail("version: missing");
		if (!iterVersion->is_number_integer())
			return Fail("version: not an integer");
		const int64_t iVersion = iterVersion->get<int64_t>();
		if (iVersion != MAP_FORMAT_VERSION)
			return Fail(std::format("version: {} is not supported (expected {})", iVersion, MAP_FORMAT_VERSION));

		// 4. tileSize, origin. 값의 범위(0 이하 등)는 CTileGrid::Create가 검사한다
		float fTileSize = 0.f;
		if (!Read_Float(Root, "tileSize", "tileSize", fTileSize, strError))
			return Fail(strError);

		const auto iterOrigin = Root.find("origin");
		if (iterOrigin == Root.end())
			return Fail("origin: missing");
		if (!iterOrigin->is_object())
			return Fail("origin: not an object");
		VEC2 vOrigin;
		if (!Read_Float(*iterOrigin, "x", "origin.x", vOrigin.fX, strError) ||
			!Read_Float(*iterOrigin, "y", "origin.y", vOrigin.fY, strError))
			return Fail(strError);

		// 5. tiles. 한 줄 = 한 행, 첫 줄이 y = 0. 한 글자 = 16진수 한 자리 = 칸 플래그
		const auto iterTiles = Root.find("tiles");
		if (iterTiles == Root.end())
			return Fail("tiles: missing");
		if (!iterTiles->is_array())
			return Fail("tiles: not an array");
		if (iterTiles->empty())
			return Fail("tiles: empty");

		const size_t iRowCount = iterTiles->size();
		size_t iRowLength = 0;
		std::vector<uint8_t> vecFlags;

		for (size_t iY = 0; iY < iRowCount; ++iY)
		{
			const JSON& Row = (*iterTiles)[iY];
			if (!Row.is_string())
				return Fail(std::format("tiles[{}]: not a string", iY));

			const std::string& strRow = Row.get_ref<const std::string&>();
			if (iY == 0)
			{
				iRowLength = strRow.size();
				vecFlags.reserve(iRowLength * iRowCount);
			}
			else if (strRow.size() != iRowLength)
				return Fail(std::format("tiles[{}]: length {} differs from tiles[0] length {}", iY, strRow.size(), iRowLength));

			for (size_t iX = 0; iX < strRow.size(); ++iX)
			{
				const int32_t iNibble = Hex_ToNibble(strRow[iX]);
				if (iNibble < 0)
					return Fail(std::format("tiles[{}][{}] (x={}, y={}): {} is not a hex digit", iY, iX, iX, iY, Char_ToPrintable(strRow[iX])));
				vecFlags.push_back(static_cast<uint8_t>(iNibble));
			}
		}

		// int32_t로 넘길 크기 검사 (CTileGrid::Create가 int32_t를 받는다)
		if (iRowLength > static_cast<size_t>(std::numeric_limits<int32_t>::max()) ||
			iRowCount > static_cast<size_t>(std::numeric_limits<int32_t>::max()))
			return Fail("tiles: too large");

		// 6. 격자 생성. 실패 이유(tileSize 0 이하, 빈 줄 등)는 Create의 오류 문자열을 그대로 붙인다
		std::optional<CTileGrid> oGrid = CTileGrid::Create(vOrigin, fTileSize,
														   static_cast<int32_t>(iRowLength), static_cast<int32_t>(iRowCount),
														   std::move(vecFlags), &strError);
		if (!oGrid)
			return Fail(std::format("grid: {}", strError));

		// 7. spawns (없어도 된다). 위치는 격자가 있어야 검사할 수 있어 격자 생성 뒤에 읽는다
		std::vector<SPAWN_POINT> vecSpawns;
		const auto iterSpawns = Root.find("spawns");
		if (iterSpawns != Root.end())
		{
			if (!iterSpawns->is_array())
				return Fail("spawns: not an array");

			vecSpawns.reserve(iterSpawns->size());
			for (size_t i = 0; i < iterSpawns->size(); ++i)
			{
				const JSON& Spawn = (*iterSpawns)[i];
				if (!Spawn.is_object())
					return Fail(std::format("spawns[{}]: not an object", i));

				const auto iterId = Spawn.find("id");
				if (iterId == Spawn.end() || !iterId->is_string())
					return Fail(std::format("spawns[{}].id: missing or not a string", i));
				const std::string& strId = iterId->get_ref<const std::string&>();
				if (strId.empty())
					return Fail(std::format("spawns[{}].id: empty", i));

				VEC2 vPos;
				if (!Read_Float(Spawn, "x", std::format("spawns[{}].x", i), vPos.fX, strError) ||
					!Read_Float(Spawn, "y", std::format("spawns[{}].y", i), vPos.fY, strError))
					return Fail(strError);

				// 격자 밖과 막힌 칸을 나눠 보고한다 (Is_BlockedAt은 둘 다 true라 구분이 안 된다)
				const CELL_COORD tCell = oGrid->Get_Cell(vPos);
				const bool bOutside = tCell.iX < 0 || tCell.iX >= oGrid->Get_Width() ||
									  tCell.iY < 0 || tCell.iY >= oGrid->Get_Height();
				if (bOutside || oGrid->Is_BlockedAt(vPos))
					return Fail(std::format("spawns[{}] ('{}', x={}, y={}): {} cell ({}, {})",
											i, strId, vPos.fX, vPos.fY,
											bOutside ? "outside the grid," : "on blocked", tCell.iX, tCell.iY));

				vecSpawns.push_back(SPAWN_POINT{ strId, vPos });
			}
		}

		// 8. 조립
		return MAP_DATA{ static_cast<int32_t>(iVersion), std::move(*oGrid), std::move(vecSpawns) };
	}
	catch (const JSON::exception& e)
	{
		// e.what() 예: "[json.exception.parse_error.101] parse error at line 3, column 5: ..."
		return Fail(std::format("json: {}", e.what()));
	}
}

std::string Serialize_Map(const MAP_DATA& tMap)
{
	return {};
}

std::optional<MAP_DATA> Load_Map(const std::filesystem::path& Path, std::string* pOutError)
{
	if (pOutError)
		*pOutError = "Load_Map: not implemented";
	return std::nullopt;
}

NS_END
