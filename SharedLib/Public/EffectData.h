#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <vector>
#include "SharedLib_Macro.h"
#include "SharedMath.h"

// 이펙트 표 (Data/Effect/<보스>.effect.json). 툴 Effect 탭이 저장하고 클라·툴이 읽는다. 서버는 쓰지 않는다 (그리기 전용).
// 장판 프리셋(spawnEffect, impactEffect)·줍기 프리셋(visual)은 이 표의 ID 로 이펙트를 가리킨다. 형식은 Docs/FORMAT.md 8절

NS_BEGIN(Shared)

enum class EFFECT_LAYER : uint8_t
{
	Floor,		// 바닥에 붙음 (캐릭터 아래, 균열 등)
	Object,		// 캐릭터와 깊이(바닥 y)로 앞뒤를 정함 (폭발 기둥 등)
};

enum class EFFECT_PIVOT : uint8_t
{
	Sheet,		// sprite.json 피벗 그대로 (Packer 기본 = 캔버스 가운데)
	Bottom,		// 모든 프레임의 그림 아래 끝을 바닥 점에 (바닥에서 솟는 그림)
	Left,		// 모든 프레임의 그림 왼쪽 끝 · 세로 가운데를 점에 (한쪽으로 뻗는 줄기. 돌리기·늘리기의 기준이 뻗기 시작하는 끝)
};

// 이름(키)으로 켠 이펙트를 끌 때 (클라가 서버 이벤트를 받아 끔). 키 없이 틀었으면 쓰지 않음
enum class EFFECT_STOP : uint8_t
{
	Cut,		// 바로 사라짐
	Reverse,	// 지금 프레임에서 거꾸로 재생하고 사라짐 (솟은 기둥이 들어감)
};

// 묶음 이펙트의 한 조각 : 다른 이펙트를 이 자리에서 iDelayMs 뒤에 틂 (동시 = 0)
struct EFFECT_PART
{
	std::string		strEffectId;
	VEC2			vOffset{};				// 화면 픽셀 (x 오른쪽, y 위). 부모 크기·뒤집기를 따라감
	uint32_t		iDelayMs{ 0 };
	float			fScale{ 1.f };			// 부모 크기에 곱함
};

struct EFFECT_DESC
{
	std::string		strId;					// 장판·줍기 프리셋이 가리키는 이름
	std::string		strNormalImg;			// 일반 섞기 그림 (sprite.json 이름, 확장자 없이). 없으면 빈 문자열
	std::string		strAddImg;				// 더하기 섞기 그림 ("_d", 검은 바탕). 없으면 빈 문자열
	EFFECT_LAYER	eLayer{ EFFECT_LAYER::Object };
	EFFECT_PIVOT	ePivot{ EFFECT_PIVOT::Sheet };
	float			fFps{ 20.f };			// 1초에 넘기는 프레임 수
	float			fScale{ 1.f };
	bool			isLoop{ false };		// true = 계속 반복 (떠 있는 구슬 등. 지우는 쪽이 따로 있음)
	bool			isFlipWithBoss{ false };	// true = 생길 때 보스가 왼쪽을 보면 좌우 뒤집음 (찌르기 균열 등)
	std::vector<EFFECT_PART>	vecParts;		// 함께 틀 다른 이펙트 (자기 그림이 없어도 됨 = 묶음만)
	std::string		strNextId;				// 자기가 끝나면 같은 자리에서 이어 틀 이펙트 (반복이면 쓰지 않음)
	float			fForwardDeg{ 0.f };			// 투사체로 쓸 때 그림의 앞쪽 방향 (도. 0 = 오른쪽, 90 = 위, -90 = 아래). 이 방향이 날아가는 쪽을 보게 돌림
	bool			isHold{ false };			// true = 반복이 아닐 때 마지막 프레임에 멈춰 남음 (끄는 쪽이 따로 있음)
	EFFECT_STOP		eStop{ EFFECT_STOP::Cut };	// 꺼질 때 (키로 켠 이펙트만)
	std::string		strStopId;				// 꺼질 때 같은 자리·각도·길이로 틀 이펙트 (예: 줄기가 끊겨 빨려 들어감). 없으면 빈 문자열
};

struct EFFECT_TABLE
{
	std::string					strImageDir;	// 그림 폴더 (파일에 적힌 그대로, 이 파일 기준 상대 경로)
	std::filesystem::path		ImageDir;		// 읽을 때 풀어 둔 폴더 경로
	std::vector<EFFECT_DESC>	vecEffects;

	const EFFECT_DESC* Find(const std::string& strId) const
	{
		for (const EFFECT_DESC& tDesc : vecEffects)
			if (tDesc.strId == strId)
				return &tDesc;
		return nullptr;
	}
};

inline constexpr const char* EFFECT_LAYER_NAMES[] = { "Floor", "Object" };
inline constexpr const char* EFFECT_PIVOT_NAMES[] = { "Sheet", "Bottom", "Left" };
inline constexpr const char* EFFECT_STOP_NAMES[] = { "Cut", "Reverse" };

// 조각(parts)·이어 틀(next)·꺼질 때(stopEffect) ID 가 표에 있고 parts·next 고리가 없는지. Load 가 부르고, 툴은 저장 전에 부른다
bool						Validate_EffectRefs(const EFFECT_TABLE& tTable, std::string* pOutError = nullptr);
std::optional<EFFECT_TABLE>	Load_EffectFile(const std::filesystem::path& Path, std::string* pOutError = nullptr);
bool						Save_EffectFile(const std::filesystem::path& Path, const EFFECT_TABLE& tTable, std::string* pOutError = nullptr);

NS_END
