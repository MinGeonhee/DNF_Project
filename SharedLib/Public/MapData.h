#pragma once
// [SharedLib] 엔진을 모른다. 표준 라이브러리만 쓴다. json.hpp는 이 헤더에서 include하지 않는다 (MapData.cpp에서만)
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "SharedMath.h"
#include "CTileGrid.h"

NS_BEGIN(Shared)
struct SPAWN_POINT
{
	std::string		strId;		// 스폰 대상 ID. 테이블 확인은 이 파일이 하지 않는다 (위쪽 단계)
	VEC2			vPos;		// 월드 픽셀, 바닥 평면 (x, y)
};

struct MAP_DATA
{
	int32_t						iVersion{ 0 };
	CTileGrid					Grid;		// 기본 생성 불가 → MAP_DATA도 격자를 만든 뒤 한 번에 조립한다
	std::vector<SPAWN_POINT>	vecSpawns;
};

inline constexpr int32_t	MAP_FORMAT_VERSION = 1;

// 파일 ↔ 문자열
std::optional<std::string>	Read_TextFile(const std::filesystem::path& Path, std::string* pOutError = nullptr);
bool						Write_TextFile(const std::filesystem::path& Path, std::string_view strText, std::string* pOutError = nullptr);

// 문자열 ↔ 맵 데이터 (파일 없이 테스트 가능)
std::optional<MAP_DATA>		Parse_Map(std::string_view strJson, std::string* pOutError = nullptr);
std::string					Serialize_Map(const MAP_DATA& tMap);	// 파일로 쓸 수 없는 맵(플래그 > 0x0F 등)이면 빈 문자열

// Read_TextFile + Parse_Map
std::optional<MAP_DATA>		Load_Map(const std::filesystem::path& Path, std::string* pOutError = nullptr);

// ID로 스폰 위치 찾기. 같은 ID가 여럿이면 첫 번째. 없으면 nullopt
inline std::optional<VEC2>	Find_Spawn(const MAP_DATA& tMap, std::string_view strId)
{
	for (const SPAWN_POINT& tSpawn : tMap.vecSpawns)
		if (tSpawn.strId == strId)
			return tSpawn.vPos;
	return std::nullopt;
}
NS_END
