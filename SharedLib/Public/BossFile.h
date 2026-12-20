#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <vector>
#include "BossData.h"
#include "PickupData.h"
#include "SharedMath.h"

// 보스 파일 (Data/Boss/<보스>.boss.json). 툴 Boss 탭이 저장하고 서버·클라·툴이 읽는다. 형식은 Docs/FORMAT.md 9절.
//  - 수치 (HP, 걷기, 패턴 사이 대기 …), 패턴 선택 항목, 기믹, 줍기 프리셋
//  - 같이 쓰는 파일 경로 (장판·패턴·이펙트·클립·Action). 이 파일 기준 상대 경로
//  - 보기 (look) : 클라가 패턴마다 틀 클립. 서버는 읽기만 하고 쓰지 않는다

NS_BEGIN(Shared)

// 패턴 하나의 보스 동작 (클라 CPiuArena 가 이벤트마다 클립을 고름)
struct BOSS_PATTERN_LOOK
{
	std::string					strPatternId;
	std::vector<std::string>	vecStart;				// 패턴 시작
	std::vector<std::string>	vecTeleport;			// 맵 안으로 순간이동 직후 (비면 바꾸지 않음)
	std::vector<std::string>	vecEnd;					// 패턴 끝 (비면 대기)
	std::string					strMoveClip;			// 움직이는 동안 (맵 밖으로 순간이동했을 때도 바로 이 클립)
	bool						isFaceCenter{ false };	// 멈춰 있을 때 맵 가운데를 봄
	std::vector<std::string>	vecUntargetableClips;	// 이 클립 동안 평타가 닿지 않음
	// 이 장판이 터지는 순간 strSyncClip 의 iSyncFrame 그림이 보이게 vecSyncClips 를 미리 틀기
	std::string					strSyncHazard;
	std::vector<std::string>	vecSyncClips;
	std::string					strSyncClip;
	uint32_t					iSyncFrame{ 0 };
};

struct BOSS_LOOK
{
	std::string					strBody;				// 본체 sprite.json (확장자 없이, 이 파일 기준 상대 경로)
	std::string					strIdle;
	std::string					strAppearFirst;			// 처음 나타날 때만
	std::string					strAppear;				// 그 뒤 맵 안으로 순간이동
	std::string					strVanish;				// 이 클립이 끝나고 이어 틀 것이 없으면 숨음 (그리지 않음)
	std::string					strWalk;				// 패턴 사이 걷기
	std::string					strGroggy;
	std::string					strGroggyEffect;		// 그로기 동안 보스 몸에 켜 두는 이펙트 (이펙트 표 ID, 끝나면 끔)
	std::string					strHover;				// 그리는 위치가 위아래로 흔들리는 클립
	float						fHoverHeight{ 0.f };
	float						fHoverAmplitude{ 0.f };
	float						fHoverHz{ 1.f };
	std::vector<BOSS_PATTERN_LOOK>	vecPatterns;

	const BOSS_PATTERN_LOOK* Find(const std::string& strPatternId) const
	{
		for (const BOSS_PATTERN_LOOK& tLook : vecPatterns)
			if (tLook.strPatternId == strPatternId)
				return &tLook;
		return nullptr;
	}
};

struct BOSS_FILE
{
	std::string						strId;
	float							fMaxHp{ 0.f };
	float							fWalkSpeed{ 0.f };
	float							fApproachDist{ 0.f };
	uint32_t						iRepositionMinMs{ 0 };
	uint32_t						iRepositionMaxMs{ 0 };
	uint32_t						iRecoverMs{ 0 };
	VEC2							vFootSize{};
	std::vector<PATTERN_ENTRY>		vecEntries;
	std::optional<PAIN_GIMMICK_DATA> optPainGimmick;
	std::vector<AMBIENT_SPAWN_DATA>	vecAmbientSpawns;		// 패턴과 상관없이 주기적으로 생기는 장판 (ambient)
	std::optional<TETHER_TRIAL_DATA> optTetherTrial;		// 줄기 끊기 (tetherTrial)
	std::vector<PICKUP_PRESET>		vecPickups;
	BOSS_LOOK						tLook;

	// 같이 쓰는 파일 (이 파일 기준 상대 경로)
	std::string						strHazardFile;
	std::string						strPatternFile;
	std::string						strEffectFile;
	std::string						strClipFile;
	std::string						strActionFile;
};

std::optional<BOSS_FILE>	Load_BossFile(const std::filesystem::path& Path, std::string* pOutError = nullptr);
bool						Save_BossFile(const std::filesystem::path& Path, const BOSS_FILE& tFile, std::string* pOutError = nullptr);

NS_END
