#pragma once
#include <optional>
#include <vector>
#include "BossData.h"
#include "HazardData.h"
#include "PickupData.h"
#include "CTileGrid.h"
#include "MapData.h"
#include "RoomTypes.h"
#include <array>
#include <filesystem>

NS_BEGIN(Shared)

// 저주받은 피우 데이터 (E0). 서버·클라·툴이 같은 함수를 불러 같은 값을 쓴다 (데이터 불일치 방지)
//  - [임시] JSON 보스 데이터가 생기면 이 함수 내용을 JSON으로 옮기고 함수는 로더로 바꾼다
//  - 영상용 패턴: P1 원기옥(추적 마름모), P6 순간이동(플레이어 둘레 원 + 추적 원), P7 돌진(발밑 원 반복), P9 회오리(중앙 나선)
//  - 수치는 감으로 잡은 값. 툴에서 보며 고친다

inline constexpr uint32_t PIU_TICK_MS = 33;     // 30틱

std::vector<HAZARD_PRESET>  Make_PiuHazardPresets();
std::vector<PICKUP_PRESET>  Make_PiuPickupPresets();
BOSS_DATA                   Make_PiuBossData();

// 보스방 = 맵 파일 (Data/Map/Piu.map.json, 툴 Map 탭으로 만듦). 서버·클라가 같은 파일을 읽는다
//  - 월드 좌표 = 배경 그림(room.png) 픽셀. 격자 52 × 12칸, 칸 25, origin (22, 420)
//  - 스폰 ID : PIU_SPAWN_BOSS, PIU_SPAWN_PLAYER_PREFIX + 슬롯 번호 ("player_0", "player_1")
inline constexpr const char*	PIU_MAP_PATH			= "../../Data/Map/Piu.map.json";		// 실행 위치 <프로젝트>/Default 기준
inline constexpr const char*	PIU_SPAWN_BOSS			= "piu_boss";
inline constexpr const char*	PIU_SPAWN_PLAYER_PREFIX	= "player_";

struct PIU_ROOM
{
	MAP_DATA						tMap;
	VEC2							vBossSpawn;
	std::array<VEC2, MAX_PLAYERS>	arrPlayerStart;
};

// 맵에서 피우 방에 필요한 스폰을 찾아 묶는다. 실패: 스폰 ID가 없음 (pOutError에 영어로 이유)
std::optional<PIU_ROOM>		Make_PiuRoom(MAP_DATA tMap, std::string* pOutError = nullptr);
// Load_Map + Make_PiuRoom
std::optional<PIU_ROOM>		Load_PiuRoom(const std::filesystem::path& Path, std::string* pOutError = nullptr);

// [테스트 전용] 맵 파일 없이 쓰는 격자 (g++ 테스트, 툴 시뮬레이션). 48 × 14칸, 칸 25 → 월드 1200 × 350, 전부 이동 가능
std::optional<CTileGrid>    Make_PiuTestGrid();
VEC2                        Get_PiuSpawnPos();          // 테스트 격자의 보스 시작 위치 (격자 가운데)
VEC2                        Get_PiuPlayerStartPos(uint8_t iSlot);

NS_END
