#pragma once
#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>
#include "BossData.h"
#include "BossFile.h"
#include "ClipTiming.h"
#include "EffectData.h"
#include "HazardData.h"
#include "HazardFile.h"
#include "MapData.h"
#include "PatternDoc.h"
#include "PickupData.h"
#include "RoomTypes.h"

// 보스방 파일 (Data/Room/<방>.room.json) = 서버·클라·툴이 여는 단 하나의 입구. 형식은 Docs/FORMAT.md 10절.
//  - 맵 파일, 보스 파일, 스폰 ID, 플레이어 판정 수치를 가리키고, Load_RoomBundle 이 줄줄이 읽어 한 묶음으로 만든다
//  - 경로는 모두 "그 경로가 적힌 파일" 기준 상대 경로

NS_BEGIN(Shared)

// 플레이어 판정 수치 (클라가 판정, 툴 Dummy 도 같은 값)
struct PLAYER_COMBAT_DATA
{
	float		fRadius{ 20.f };		// 장판·줍기 판정 반지름 (정규화 바닥 공간)
	float		fMaxHp{ 1000.f };
	float		fReviveSec{ 2.f };
	// 평타가 보스 발밑에 닿는 범위 (방 좌표 픽셀). 바라보는 쪽 앞, 뒤, 깊이 차이, 이 높이보다 높으면 안 닿음
	float		fHitFront{ 150.f };
	float		fHitBack{ 30.f };
	float		fHitDepth{ 30.f };
	float		fHitMaxHeight{ 80.f };
	uint32_t	iHitDamage{ 500 };
};

struct ROOM_FILE
{
	std::string			strMapFile;
	std::string			strBossFile;
	std::string			strBossSpawn{ "boss" };
	std::string			strPlayerSpawnPrefix{ "player_" };	// + 슬롯 번호
	PLAYER_COMBAT_DATA	tPlayer;
};

std::optional<ROOM_FILE>	Load_RoomFile(const std::filesystem::path& Path, std::string* pOutError = nullptr);
bool						Save_RoomFile(const std::filesystem::path& Path, const ROOM_FILE& tFile, std::string* pOutError = nullptr);

// 방에 필요한 전부를 읽은 묶음
struct ROOM_BUNDLE
{
	std::filesystem::path			RoomPath;
	std::filesystem::path			MapPath;			// 맵 파일 (옆의 <이름>.editor.json 에 배경 그림 정보)
	std::filesystem::path			BossPath;
	ROOM_FILE						tRoom;
	BOSS_FILE						tBossFile;

	std::optional<MAP_DATA>			optMap;				// isNeedMap = false 로 읽으면 비어 있음 (CTileGrid 는 기본 생성 불가)
	VEC2							vBossSpawn{};
	std::array<VEC2, MAX_PLAYERS>	arrPlayerStart{};

	std::vector<HAZARD_PRESET>		vecHazards;
	std::vector<PATTERN_DOC>		vecPatternDocs;
	std::optional<EFFECT_TABLE>		optEffects;			// 보스 파일에 effect 가 없으면 비어 있음
	std::optional<CClipTiming>		optClips;			// 보스 파일에 clip 이 없으면 비어 있음 (패턴에 clip 참조가 있으면 실패)
	std::filesystem::path			BodySheetPath;		// 본체 sprite.json (확장자 없이)

	BOSS_DATA						tBoss;				// 위 데이터로 만든 실행용 (Build_BossData)
};

// 보스 파일 + 패턴 문서 → 실행용 BOSS_DATA. 실패 : 패턴 만들기 오류
std::optional<BOSS_DATA>	Build_BossData(const BOSS_FILE& tFile, const std::vector<PATTERN_DOC>& vecDocs, const PATTERN_BUILD_CONTEXT& tContext, std::string* pOutError = nullptr);

// 방 파일부터 맵·보스·장판·패턴·이펙트·클립을 읽고, 서로 가리키는 ID 가 맞는지 확인한다.
// isNeedMap = false 면 맵 파일을 읽지 않는다 (툴 Boss 탭처럼 데이터만 볼 때)
std::optional<ROOM_BUNDLE>	Load_RoomBundle(const std::filesystem::path& RoomPath, std::string* pOutError = nullptr, bool isNeedMap = true);

// 묶음 안 ID 들이 서로 맞는지 (보스 파일 항목 ↔ 패턴, 장판·줍기 → 이펙트, 보기 → 클립·장판). 툴 저장 전에도 부른다
bool						Validate_RoomBundle(const ROOM_BUNDLE& tBundle, std::string* pOutError = nullptr);

NS_END
