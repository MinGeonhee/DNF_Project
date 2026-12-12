#include "pch.h"
#include "CPatternSelector.h"

NS_BEGIN(Shared)

bool CConditionRegistry::Register(const std::string& strName, CONDITION_FUNC pFunc)
{
	if (strName.empty() || pFunc == nullptr)
		return false;

	return m_umapTable.emplace(strName, pFunc).second;
}

CONDITION_FUNC CConditionRegistry::Find(const std::string& strName) const
{
	if (strName.empty())
		return nullptr;

	auto itr = m_umapTable.find(strName);
	if (itr == m_umapTable.end())
		return nullptr;

	return itr->second;
}

std::optional<CPatternSelector> CPatternSelector::Create(std::vector<PATTERN_ENTRY> vecEntries,
	const CConditionRegistry& registry,
	std::string* pOutError)
{
	if (vecEntries.empty())
	{
		if (pOutError)
			*pOutError = "CPatternSelector::Create Failed, vecEntries were empty";
		return std::nullopt;
	}

	CPatternSelector result;
	result.m_vecEntries = std::move(vecEntries);
	size_t iSize = result.m_vecEntries.size();
	result.m_vecBounds.resize(iSize);	
	for (size_t i = 0; i < iSize; ++i)
	{
		const auto& entry = result.m_vecEntries[i];
		if (entry.strPatternID.empty())
		{
			if (pOutError)
				*pOutError
				= "CPatternSelector::Create Failed, id of entry was invalid. index: "
				+ std::to_string(i);
			return std::nullopt;
		}

		// 가중치 0 랜덤범위 깨짐 방지
		if(entry.iWeight == 0)
		{
			if (pOutError)
				*pOutError
				= "CPatternSelector::Create Failed, weight of entry was invalid. id: "
				+ entry.strPatternID;
			return std::nullopt;
		}

		if (entry.eCategory == PATTERN_CATEGORY::END)
		{
			if (pOutError)
				*pOutError
				= "CPatternSelector::Create Failed, category of entry was invalid. id: "
				+ entry.strPatternID;
			return std::nullopt;
		}

		if (entry.trigger.has_value())
		{
			if (CONDITION_FUNC pFunc = registry.Find(entry.trigger->strName))
			{
				result.m_vecBounds[i].trigger.emplace(BOUND_CONDITION{ pFunc, entry.trigger->fParam });
			}
			else
			{
				if (pOutError)
					*pOutError
					= "CPatternSelector::Create Failed at filling the trigger, registry cant finded. id: "
					+ entry.strPatternID
					+ " // name: "
					+ entry.trigger->strName;
				return std::nullopt;
			}
		}

		result.m_vecBounds[i].vecRequires.resize(entry.vecRequires.size());
		for (size_t j = 0; j < entry.vecRequires.size(); ++j)
		{
			if (CONDITION_FUNC pFunc = registry.Find(entry.vecRequires[j].strName))
			{
				result.m_vecBounds[i].vecRequires[j].pFunc = pFunc;
				result.m_vecBounds[i].vecRequires[j].fParam = entry.vecRequires[j].fParam;
			}
			else
			{
				if (pOutError)
					*pOutError
					= "CPatternSelector::Create Failed at filling the requires, registry cant finded. id: "
					+ entry.strPatternID
					+ " // name: "
					+ entry.vecRequires[j].strName;

				return std::nullopt;
			}
		}
	}

	// 상태 버퍼 초기화
	result.m_vecUsedInRound.assign(iSize, false);
	result.m_vecOnceUsed.assign(iSize, false);
	return std::optional<CPatternSelector>(std::move(result));
}

std::optional<size_t> CPatternSelector::Select(const SELECT_CONTEXT& context, std::mt19937& rng)
{
	if (m_vecEntries.empty())
		return std::nullopt;

	// OnceInRound와 조건 검사
	Fill_Eligible(context);

	// 끼어들기 조건이 참인것 조사
	std::optional<size_t> result = Find_Trigger(context);
	if (result.has_value())
	{
		// 기록하기
		Record(result.value());
		return result;
	}

	// 필터링된 후보군을 m_vecRotation에 복사하고 각 State마다 도출되는 결과가 있는지 확인
	constexpr ROTATE_RULE arrRules[]{ ROTATE_RULE::Strict, ROTATE_RULE::IgnoreRound, ROTATE_RULE::IgnoreAll };
	for (ROTATE_RULE rule : arrRules)
	{
		Filter_Rotation(rule);
		if (m_vecRotation.empty())
			continue;

		// 난수로 뽑기
		const size_t iPick = Pick_Weighted(rng);
		Record(iPick);
		return iPick;
	}

	// 아무것도 안된다면 보스 재정빈
	return std::nullopt;
}

void CPatternSelector::Fill_Eligible(const SELECT_CONTEXT& context)
{
	// 후보 index 버퍼 초기화
	size_t iSize = m_vecEntries.size();
	m_vecCandidates.clear();
	m_vecCandidates.resize(iSize);
	for (size_t i = 0; i < iSize; ++i)
		m_vecCandidates[i] = i;

	std::erase_if(m_vecCandidates, [this, &context](const size_t value)->bool {
		// 이미 쓴 한번만! 패턴 제외
		if (m_vecEntries[value].isOnce && m_vecOnceUsed[value])
			return true;

		// 아니라면 조건이 하나라도 거짓이라면 제외
		for (const BOUND_CONDITION& tRequire : m_vecBounds[value].vecRequires)
		{
			if (tRequire.pFunc(context, tRequire.fParam) == false)
				return true;
		}

		return false;
		});
}

std::optional<size_t> CPatternSelector::Find_Trigger(const SELECT_CONTEXT& context) const
{
	if (m_vecCandidates.empty())
		return std::nullopt;

	std::optional<size_t> best{std::nullopt};
	for (const size_t i : m_vecCandidates)
	{
		const PATTERN_ENTRY& entry = m_vecEntries[i];
		const BOUND_ENTRY& bound = m_vecBounds[i];
		
		// 트리거 없으면
		if (bound.trigger.has_value() == false)
			continue;

		// best의 우선순위보다 낮다면
		if (best.has_value() && entry.iPriority <= m_vecEntries[best.value()].iPriority)
			continue;

		// 해당 trigger가 참이라면
		if (bound.trigger->pFunc(context, bound.trigger->fParam))
			best = i;
	}
	return best;
}

void CPatternSelector::Filter_Rotation(ROTATE_RULE eRule)
{
	m_vecRotation = m_vecCandidates;
		
	std::erase_if(m_vecRotation, [this, eRule](const size_t value)->bool {
		// 끼어들기 조건이 있던애들은 제외
		if (m_vecBounds[value].trigger.has_value())
			return true;

		// 직전 카테고리와 겹치는것 제외
		if (eRule != ROTATE_RULE::IgnoreAll && m_vecEntries[value].eCategory == m_eLastCategory)
			return true;

		// 이번 Round에 쓴것 제외
		if (eRule == ROTATE_RULE::Strict && m_vecUsedInRound[value])
			return true;

		return false;
		});
}

const size_t CPatternSelector::Pick_Weighted(std::mt19937& rng) const
{
	// 호출자 쪽에서 체크하지만 만약 순서가 바뀌게 될경우를 생각
	assert(m_vecRotation.empty() == false);

	uint32_t itotalWeight{ 0 };
	// 검출된 것 중 가중치 합
	for (const auto index : m_vecRotation)
		itotalWeight += m_vecEntries[index].iWeight;

	std::uniform_int_distribution<uint32_t> dist(0, itotalWeight - 1);
	uint32_t random = dist(rng);
	for (const auto index : m_vecRotation)
	{
		if (random < m_vecEntries[index].iWeight)
			return index;

		random -= m_vecEntries[index].iWeight;
	}

	assert(false && "CPatternSelector::Pick_Weighted, 가중치 합 계산 오류 발생");
	return m_vecRotation.back();
}

void CPatternSelector::Record(size_t iIndex)
{
	assert(m_vecEntries.size() > iIndex);

	if (m_vecEntries[iIndex].isOnce)
		m_vecOnceUsed[iIndex] = true;

	m_vecUsedInRound[iIndex] = true;
	m_eLastCategory = m_vecEntries[iIndex].eCategory;

	// 전수 검사
	// Once를 제외한 해당 카테고리의 반복되야하는 패턴들이 모두 사용됬다면 다시 초기화
	PATTERN_CATEGORY eCategory = m_vecEntries[iIndex].eCategory;
	for (size_t i = 0; i < m_vecEntries.size(); ++i)
	{
		// 카테고리 다른거 제외
		if (m_vecEntries[i].eCategory != eCategory)
			continue;

		// 끼어들기 제외
		if (m_vecEntries[i].trigger.has_value())
			continue;

		// 한번만 나와야하는 패턴이 이미 쓰기 까지했다면
		if (m_vecEntries[i].isOnce && m_vecOnceUsed[i])
			continue;

		// 위조건을 통과한 index가
		// m_vecUsedInRound가 모두 true라면
		if (m_vecUsedInRound[i] == false)
			return;
	}

	// 정리해준다.
	for(size_t i=0; i = m_vecEntries.size(); ++i)
	{
		if (eCategory == m_vecEntries[i].eCategory)
			m_vecUsedInRound[i] = false;
	}
}

NS_END