#pragma once

#include "CPatternSelector.h"
#include <array>
#include <deque>
#include <functional>

NS_BEGIN(Tool)

// 패턴 선택기를 N회 돌린 결과 집계. 툴은 세기만 한다 (선택 규칙은 SharedLib CPatternSelector).
// "Reset 후 실행"·선택기 다시 만들기 때 지운다. "실행"은 이어서 쌓는다.
struct BOSS_SELECT_STATS
{
	static constexpr size_t		RECENT_MAX = 40;
	static constexpr size_t		CATEGORY_COUNT = static_cast<size_t>(Shared::PATTERN_CATEGORY::END);

	uint32								iTotalRuns{ 0 };
	uint32								iFailCount{ 0 };			// Select가 nullopt (재정비)
	uint32								iSameCategoryCount{ 0 };	// 직전 선택과 같은 카테고리가 나온 횟수
	std::vector<uint32>					vecEntryCounts;				// 선택기 항목 인덱스별 횟수
	std::array<uint32, CATEGORY_COUNT>	arrCategoryCounts{};
	std::deque<std::optional<size_t>>	deqRecent;					// 최근 RECENT_MAX회, 오래된 것부터 (nullopt = 실패)
	std::optional<Shared::PATTERN_CATEGORY>	optLastCategory;		// 직전 성공 선택의 카테고리
};

// Simulation 탭의 보스 로직 검사 상태 ("서버 역할"). SharedLib 보스 부품을 부르는 곳은 여기뿐이다.
// 충돌 검사 상태(CSimulationState)와 책임이 달라 따로 둔다.
// 지금은 1단계: 패턴 선택기 분포 (항목 편집 → 선택기 생성 → 고정 문맥으로 N회 선택 → 집계)
class CBossSimState final
{
public:
	// 테스트 조건 등록, 기본 항목, 선택기 생성
	void		Initialize();

	// ---- 항목 편집 ----
	// 편집본은 "다시 만들기" 전까지 선택기에 반영되지 않는다
	const std::vector<Shared::PATTERN_ENTRY>&	Get_EditEntries() const	{ return m_vecEditEntries; }
	void		Modify_EditEntries(const std::function<void(std::vector<Shared::PATTERN_ENTRY>&)>& fnModify);
	void		Restore_DefaultEntries();
	bool		Is_EditDirty() const		{ return m_bEditDirty; }

	// 편집본으로 CPatternSelector::Create. 성공하면 집계를 지우고 난수를 시드로 다시 만든다.
	// 실패하면 이전 선택기는 버리고 오류를 남긴다 (편집본과 다른 선택기로 실행되지 않게)
	bool		Rebuild_Selector();
	bool		Has_Selector() const		{ return m_optSelector.has_value(); }
	const std::string&	Get_BuildError() const	{ return m_strBuildError; }
	// 지금 선택기를 만든 항목 (결과 표시용. 인덱스가 선택기 인덱스와 같다)
	const std::vector<Shared::PATTERN_ENTRY>&	Get_BuiltEntries() const	{ return m_vecBuiltEntries; }

	// ---- 문맥·시드 (N회 동안 고정) ----
	const Shared::SELECT_CONTEXT&	Get_Context() const		{ return m_tContext; }
	void		Set_Context(const Shared::SELECT_CONTEXT& tContext)	{ m_tContext = tContext; }
	uint32		Get_Seed() const			{ return m_iSeed; }
	void		Set_Seed(uint32 iSeed)		{ m_iSeed = iSeed; }

	// ---- 실행 ----
	// 선택기·난수 상태를 이어서 iCount회 선택한다
	void		Run_Select(uint32 iCount);
	// 선택기를 처음 상태로, 난수를 시드로 되돌리고 집계를 지운 뒤 iCount회 (같은 시드 = 같은 결과)
	void		Reset_AndRun(uint32 iCount);

	const BOSS_SELECT_STATS&	Get_Stats() const	{ return m_tStats; }
	// "한 번만" 항목 중 2회 이상 나온 항목 수
	uint32		Count_OnceRepeated() const;

private:
	// 선택기를 처음 상태로: m_vecBuiltEntries로 다시 만든다.
	// CPatternSelector::Reset은 선언만 있고 정의가 없어 부를 수 없다 (정의되면 그것으로 바꾼다)
	bool		Recreate_Selector(const std::vector<Shared::PATTERN_ENTRY>& vecEntries);
	void		Clear_Stats();
	void		Record_Select(const std::optional<size_t>& optIndex);

private:
	Shared::CConditionRegistry				m_tRegistry;
	std::vector<Shared::PATTERN_ENTRY>		m_vecEditEntries;
	std::vector<Shared::PATTERN_ENTRY>		m_vecBuiltEntries;
	bool									m_bEditDirty{ false };
	std::optional<Shared::CPatternSelector>	m_optSelector;
	std::string								m_strBuildError;

	Shared::SELECT_CONTEXT					m_tContext{ 1.f, 0, 150.f };
	uint32									m_iSeed{ 12345 };
	std::mt19937							m_tRng;
	BOSS_SELECT_STATS						m_tStats;
};

NS_END
