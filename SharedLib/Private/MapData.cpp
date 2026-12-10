#include "pch.h"
#include "MapData.h"
#include <fstream>
#include <iterator>

// 3단계: Parse_Map / 4단계: Serialize_Map, Load_Map 은 아직 빈 구현.
// json.hpp는 3단계(Parse_Map)에서 이 파일에만 include한다.
//
// 오류 문자열 규칙: 영어 + UTF-8. 경로도 UTF-8로 바꿔 붙인다 (Path_ToUtf8)

NS_BEGIN(Shared)

namespace
{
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

std::optional<MAP_DATA> Parse_Map(std::string_view strJson, std::string* pOutError)
{
	if (pOutError)
		*pOutError = "Parse_Map: not implemented";
	return std::nullopt;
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
