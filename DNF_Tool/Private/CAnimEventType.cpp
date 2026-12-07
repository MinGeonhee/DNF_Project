#include "pch.h"
#include "CAnimEventType.h"

using namespace Tool;

namespace
{
	// 표를 한 줄씩 읽기 쉽게 하는 도우미 (값 타입별로 필요한 항목만 받는다)
	ANIM_PARAM_DESC Param_Number(const char* pKey, const char* pLabel, float fDefault, float fMin, float fMax, float fStep, const char* pHelp = "")
	{
		return ANIM_PARAM_DESC{ pKey, pLabel, ANIM_PARAM_KIND::NUMBER, fDefault, fMin, fMax, fStep, "", pHelp };
	}

	ANIM_PARAM_DESC Param_Integer(const char* pKey, const char* pLabel, float fDefault, float fMin, float fMax, const char* pHelp = "")
	{
		return ANIM_PARAM_DESC{ pKey, pLabel, ANIM_PARAM_KIND::INTEGER, fDefault, fMin, fMax, 1.f, "", pHelp };
	}

	ANIM_PARAM_DESC Param_Bool(const char* pKey, const char* pLabel, bool bDefault, const char* pHelp = "")
	{
		return ANIM_PARAM_DESC{ pKey, pLabel, ANIM_PARAM_KIND::BOOL, bDefault ? 1.f : 0.f, 0.f, 1.f, 1.f, "", pHelp };
	}

	ANIM_PARAM_DESC Param_String(const char* pKey, const char* pLabel, const char* pDefault, const char* pHelp = "")
	{
		return ANIM_PARAM_DESC{ pKey, pLabel, ANIM_PARAM_KIND::STRING, 0.f, 0.f, 0.f, 1.f, pDefault, pHelp };
	}

	// 좌표 규칙 (ANIM_TOOL.md 5절): 발밑이 원점, x 앞(오른쪽 볼 때 +), y 깊이(화면 아래 +), z 높이(위 +)
	constexpr float MAX_POS_RANGE = 1000.f;
	constexpr float MAX_BOX_SIZE = 1000.f;

	std::vector<ANIM_EVENT_TYPE_DESC> Make_EventTypeTable()
	{
		return {
			{ "hitbox", "판정 박스", 0xFF4646E6, ANIM_EVENT_SHAPE::SPAN,
				{
					Param_Number("x", "x (앞)", 10.f, -MAX_POS_RANGE, MAX_POS_RANGE, 1.f, "박스 최소 모서리. 좌우 반전 시 x만 뒤집힘"),
					Param_Number("y", "y (깊이)", -15.f, -MAX_POS_RANGE, MAX_POS_RANGE, 1.f),
					Param_Number("z", "z (높이)", 20.f, -MAX_POS_RANGE, MAX_POS_RANGE, 1.f),
					Param_Number("w", "너비", 60.f, 1.f, MAX_BOX_SIZE, 1.f),
					Param_Number("d", "깊이", 30.f, 1.f, MAX_BOX_SIZE, 1.f),
					Param_Number("h", "높이", 50.f, 1.f, MAX_BOX_SIZE, 1.f),
					Param_Integer("damage", "데미지", 100.f, 0.f, 999999.f),
					Param_Integer("hitstunMs", "경직(ms)", 300.f, 0.f, 10000.f),
				},
				"발밑 기준 3D AABB. 구간 동안 공격 판정" },

			{ "effect", "이펙트", 0xFF3CA0F0, ANIM_EVENT_SHAPE::INSTANT,
				{
					Param_String("sprite", "스프라이트", "", "sprite.json 이름"),
					Param_Number("x", "x (앞)", 0.f, -MAX_POS_RANGE, MAX_POS_RANGE, 1.f),
					Param_Number("y", "y (깊이)", 0.f, -MAX_POS_RANGE, MAX_POS_RANGE, 1.f),
					Param_Number("z", "z (높이)", 0.f, -MAX_POS_RANGE, MAX_POS_RANGE, 1.f),
					Param_Bool("additive", "가산 혼합", true),
				},
				"시작 프레임에 이펙트를 한 번 생성" },

			{ "sound", "사운드", 0xFF3CC8E6, ANIM_EVENT_SHAPE::INSTANT,
				{
					Param_String("name", "이름", ""),
					Param_Number("volume", "볼륨", 1.f, 0.f, 1.f, 0.05f),
				},
				"시작 프레임에 한 번 재생" },

			{ "cancel", "캔슬 구간", 0xFF6EC85A, ANIM_EVENT_SHAPE::SPAN,
				{
					Param_String("into", "대상 동작", "any", "any 또는 동작 이름 (쉼표 구분)"),
				},
				"구간 동안 다른 동작으로 끊을 수 있음" },

			{ "invincible", "무적", 0xFFF0BE6E, ANIM_EVENT_SHAPE::SPAN,
				{},
				"구간 동안 피격 판정 없음" },

			{ "superarmor", "슈퍼아머", 0xFFDC6EB4, ANIM_EVENT_SHAPE::SPAN,
				{},
				"구간 동안 맞아도 경직 없음" },

			{ "move", "이동", 0xFFBEC83C, ANIM_EVENT_SHAPE::SPAN,
				{
					Param_Number("vx", "앞 이동(px)", 0.f, -100.f, 100.f, 0.5f, "프레임마다 앞(+)으로"),
					Param_Number("vz", "위 이동(px)", 0.f, -100.f, 100.f, 0.5f, "프레임마다 위(+)로"),
				},
				"구간 동안 프레임마다 이동" },
		};
	}

	void Fill_Param(ANIM_EVENT& tEvent, const ANIM_PARAM_DESC& tParam)
	{
		if (tParam.Is_Number())
			tEvent.mapNums[tParam.pKey] = tParam.fDefault;
		else
			tEvent.mapStrs[tParam.pKey] = tParam.pDefaultStr;
	}
}

const ANIM_PARAM_DESC* ANIM_EVENT_TYPE_DESC::Find_Param(const std::string& strKey) const
{
	for (const ANIM_PARAM_DESC& tParam : vecParams)
	{
		if (strKey == tParam.pKey)
			return &tParam;
	}
	return nullptr;
}

const std::vector<ANIM_EVENT_TYPE_DESC>& Tool::Get_AnimEventTypes()
{
	// .cpp 안의 함수 static이라 복사본이 하나뿐이다 (헤더 inline static 금지 규칙과 무관, CLAUDE.md 11절)
	static const std::vector<ANIM_EVENT_TYPE_DESC> s_vecTypes = Make_EventTypeTable();
	return s_vecTypes;
}

const ANIM_EVENT_TYPE_DESC* Tool::Find_AnimEventType(const std::string& strType)
{
	const int32_t iIndex = Find_AnimEventTypeIndex(strType);
	return iIndex < 0 ? nullptr : &Get_AnimEventTypes()[static_cast<size_t>(iIndex)];
}

int32_t Tool::Find_AnimEventTypeIndex(const std::string& strType)
{
	const std::vector<ANIM_EVENT_TYPE_DESC>& vecTypes = Get_AnimEventTypes();
	for (size_t i = 0; i < vecTypes.size(); ++i)
	{
		if (strType == vecTypes[i].pType)
			return static_cast<int32_t>(i);
	}
	return -1;
}

ANIM_EVENT Tool::Make_DefaultEvent(const std::string& strType, int32_t iFrame)
{
	ANIM_EVENT tEvent;
	tEvent.strType = strType;
	tEvent.iFrame = iFrame;
	tEvent.iLength = 1;

	if (const ANIM_EVENT_TYPE_DESC* pType = Find_AnimEventType(strType))
	{
		for (const ANIM_PARAM_DESC& tParam : pType->vecParams)
			Fill_Param(tEvent, tParam);
	}

	return tEvent;
}

int32_t Tool::Fill_MissingParams(ANIM_EVENT& tEvent)
{
	const ANIM_EVENT_TYPE_DESC* pType = Find_AnimEventType(tEvent.strType);
	if (nullptr == pType)
		return 0;

	int32_t iFilled = 0;
	for (const ANIM_PARAM_DESC& tParam : pType->vecParams)
	{
		const bool bHas = tParam.Is_Number()
			? tEvent.mapNums.contains(tParam.pKey)
			: tEvent.mapStrs.contains(tParam.pKey);
		if (bHas)
			continue;

		Fill_Param(tEvent, tParam);
		++iFilled;
	}

	return iFilled;
}
