#include "pch.h"
#include "MapData.h"

// [1단계] 빈 구현. 인터페이스가 빌드되는지만 확인한다.
// 2단계: Read_TextFile, Write_TextFile / 3단계: Parse_Map / 4단계: Serialize_Map, Load_Map
// json.hpp는 3단계(Parse_Map)에서 이 파일에만 include한다.

NS_BEGIN(Shared)

std::optional<std::string> Read_TextFile(const std::filesystem::path& Path, std::string* pOutError)
{
	if (pOutError)
		*pOutError = "Read_TextFile: not implemented";
	return std::nullopt;
}

bool Write_TextFile(const std::filesystem::path& Path, std::string_view strText, std::string* pOutError)
{
	if (pOutError)
		*pOutError = "Write_TextFile: not implemented";
	return false;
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