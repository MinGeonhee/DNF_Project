#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include <unordered_map>
#include <random>
#include <cassert>
#include <optional>
#include "SharedLib_Macro.h"

NS_BEGIN(Shared)

enum class PATTERN_CATEGORY : uint8_t
{
	Strong,
	Medium,
	Weak,
	END
};

struct CONDITION_REF
{
	std::string strName;
	float fParam{ 0.f };
};

struct PATTERN_ENTRY
{
	std::string strPatternID;
	PATTERN_CATEGORY eCategory{ PATTERN_CATEGORY::END };
	uint32_t iWeight{ 1 };
	// AND 검사 함수 추후 확장 가능성 고려
	std::vector<CONDITION_REF> vecRequires;
	std::optional<CONDITION_REF> trigger;
	// 우선순위
	int32_t iPriority{ 0 };
	bool isOnce{ false };
};

struct SELECT_CONTEXT
{
	float fHPRatio{ 1.f };
	uint32_t iTick{ 0 };
	float fNearestPlayerDist{ 0.f };
};

using CONDITION_FUNC = bool(*)(const SELECT_CONTEXT& context, float fParam);

class CConditionRegistry
{
private:
	std::unordered_map<std::string, CONDITION_FUNC> m_umapTable;
public:
	bool Register(const std::string& strName, CONDITION_FUNC pFunc);
	CONDITION_FUNC Find(const std::string& strName) const;
};

class CPatternSelector
{
private:
	// 규칙이 추가된다면 Select 내 arrRules 변경해야함
	enum class ROTATE_RULE : uint8_t
	{
		Strict = 0,
		IgnoreRound,
		IgnoreAll
	};
	struct BOUND_CONDITION
	{
		CONDITION_FUNC pFunc{ nullptr };
		float fParam{ 0.f };
	};
	struct BOUND_ENTRY
	{
		std::vector<BOUND_CONDITION> vecRequires;
		std::optional<BOUND_CONDITION> trigger;
	};
private:
	std::vector<PATTERN_ENTRY> m_vecEntries;
	std::vector<BOUND_ENTRY> m_vecBounds;
	std::vector<size_t> m_vecCandidates;
	std::vector<size_t> m_vecRotation;
	std::vector<bool> m_vecUsedInRound;
	std::vector<bool> m_vecOnceUsed;
	PATTERN_CATEGORY m_eLastCategory{ PATTERN_CATEGORY::END };
private:
	CPatternSelector() = default;
public:
	static std::optional<CPatternSelector> Create(std::vector<PATTERN_ENTRY> vecEntries,
												  const CConditionRegistry& registry,
												  std::string* pOutError = nullptr);
	std::optional<size_t> Select(const SELECT_CONTEXT& context, std::mt19937& rng);
	const PATTERN_ENTRY* Get_Entry(size_t iIndex) {
		if (iIndex >= m_vecEntries.size())
			return nullptr;
		return &m_vecEntries[iIndex];
	}
	void Reset();
private:
	// 자격 필터링
	void Fill_Eligible(const SELECT_CONTEXT& context);
	// 1단계 - 끼어들기 조건이 참인 항목이 있으면 우선순위가 가장 높은것을 고른다.
	// 동률이면 목록 순서로 정한다.
	std::optional<size_t> Find_Trigger(const SELECT_CONTEXT& context) const;
	void Filter_Rotation(ROTATE_RULE eRule);
	const size_t Pick_Weighted(std::mt19937& rng) const;
	// 기록
	void Record(size_t iIndex);
};

NS_END