#pragma once

#include "CTileGrid.h"	// SharedLib
#include "Collision.h"	// SharedLib

NS_BEGIN(Tool)

// 충돌 질의 모드 (3단계). 이름 표는 CSimulationTool 패널에 있다
enum class SIMULATION_MODE
{
	RAY_BOX,		// 레이 대 박스 (Raycast_Box)
	SWEEP_BOX,		// 박스 스윕 (Sweep_Box)
	SWEEP_GRID,		// 격자 스윕 (Sweep_Grid)
	MOVE_SLIDE,		// 이동과 슬라이드 (Move_WithSlide)
	DUMMY,			// Dummy 연속 이동 (4단계): 매 틱 Move_WithSlide
	END
};

// Dummy (4단계). 키 입력 방향으로 매 틱 Move_WithSlide를 불러 움직인다.
// 엔진 Desc 구조체처럼 값만 담는 묶음이라 m_ 접두사를 붙이지 않는다
struct SIMULATION_DUMMY
{
	Shared::AABB2					tBox;						// 현재 발밑 박스
	Shared::VEC2					vMoveDir;					// 입력 방향 (길이 1 또는 0). 툴이 키 입력으로 채운다
	float							fSpeed{ 200.f };			// [임시] 월드 픽셀/초
	int32							iTickRate{ 30 };			// [임시] 초당 틱 수 (서버 틱레이트가 정해지면 맞춘다)
	float							fTickAccumulator{ 0.f };	// 아직 처리하지 않은 시간 (초)
	uint64							iTickCount{ 0 };			// 실제로 이동을 처리한 틱 수
	Shared::VEC2					vLastDelta;					// 마지막 틱에 요청한 이동량
	Shared::MOVE_RESULT				tLastMove;					// 마지막 틱 결과
	std::vector<Shared::VEC2>		vecTrail;					// 최근 중심 위치 (떨림·벽 침투 확인용, 최대 TRAIL_MAX)

	static constexpr size_t			TRAIL_MAX = 240;
	static constexpr Shared::VEC2	START_CENTER{ 100.f, 250.f };	// [임시] 시작 위치 (왼쪽 아래 빈 곳)
};

// 질의 입력. 모든 모드가 함께 쓴다 (모드를 바꿔도 위치가 유지된다).
// 박스는 화면에서 다루기 쉽게 중심 + 크기로 들고, SharedLib에 넘길 때 AABB2로 바꾼다
struct SIMULATION_QUERY_INPUT
{
	Shared::VEC2		vStart{ 120.f, 125.f };			// 레이 시작점 / 이동할 박스의 중심
	Shared::VEC2		vEnd{ 320.f, 125.f };			// 레이 끝점 / 이동 목표 (박스 중심)
	Shared::VEC2		vMoverSize{ 50.f, 25.f };		// [임시] 발밑 박스 w, d
	Shared::VEC2		vObstacleCenter{ 220.f, 125.f };	// 레이 대 박스·박스 스윕의 장애물
	Shared::VEC2		vObstacleSize{ 40.f, 80.f };
};

// 마지막 질의 결과. 그리기 쪽은 이것만 읽는다
struct SIMULATION_QUERY_RESULT
{
	bool								bRan{ false };		// 질의를 실행했는가 (격자가 필요한 모드인데 격자가 없으면 false)
	std::optional<Shared::RAY_HIT>		optHit;				// RAY_BOX, SWEEP_BOX, SWEEP_GRID (격자 스윕은 optGridHit->tHit와 같다)
	std::optional<Shared::GRID_HIT>		optGridHit;			// SWEEP_GRID: 닿은 칸
	std::optional<Shared::CELL_RANGE>	optCheckRange;		// SWEEP_GRID: 검사한 칸 범위 (Sweep_Grid와 같은 함수로 구한다)
	Shared::MOVE_RESULT					tMove;				// MOVE_SLIDE
};

// 중심 + 크기 → AABB2 (표현만 바꾼다. 충돌 계산 아님)
inline Shared::AABB2 Make_Box(const Shared::VEC2& vCenter, const Shared::VEC2& vSize)
{
	return Shared::AABB2{ { vCenter.fX - vSize.fX * 0.5f, vCenter.fY - vSize.fY * 0.5f },
						  { vCenter.fX + vSize.fX * 0.5f, vCenter.fY + vSize.fY * 0.5f } };
}

// Simulation 탭의 시뮬 상태 ("서버 역할"). SharedLib 호출은 이 타입에서만 한다.
// 그리기 쪽(CSimulationTool)은 이 타입을 const로 읽기만 한다 (Docs/Work/tool-simulation.md "구조").
// 입력이나 모드가 바뀌면 질의를 다시 실행해 결과를 갱신한다
class CSimulationState final
{
public:
	// [임시] 맵 파일이 없으므로 코드로 테스트 격자를 만든다. 실패하면 격자는 비고 오류 문자열이 남는다
	void										Build_TestGrid();

	void										Set_Mode(SIMULATION_MODE eMode);
	void										Set_Input(const SIMULATION_QUERY_INPUT& tInput);

	// Dummy (DUMMY 모드에서만 진행한다)
	void										Reset_Dummy(const Shared::VEC2& vCenter);		// 위치를 옮기고 기록을 지운다
	void										Set_DummyMoveDir(const Shared::VEC2& vDir);
	void										Set_DummySettings(float fSpeed, int32 iTickRate);
	// 경과 시간을 쌓아 고정 틱 단위로 이동한다 (한 번에 최대 MAX_TICKS_PER_UPDATE 틱)
	void										Advance_Dummy(float fTimeDelta);
	const SIMULATION_DUMMY&						Get_Dummy() const		{ return m_tDummy; }

	// 격자가 없으면(생성 실패) nullopt
	const std::optional<Shared::CTileGrid>&		Get_Grid() const		{ return m_optGrid; }
	const std::string&							Get_GridError() const	{ return m_strGridError; }
	SIMULATION_MODE								Get_Mode() const		{ return m_eMode; }
	const SIMULATION_QUERY_INPUT&				Get_Input() const		{ return m_tInput; }
	const SIMULATION_QUERY_RESULT&				Get_Result() const		{ return m_tResult; }

private:
	// 현재 모드·입력으로 SharedLib 함수를 호출해 m_tResult를 채운다
	void										Run_Query();
	// Dummy 한 틱: 입력 방향 * 속도 / 틱레이트만큼 Move_WithSlide
	void										Step_DummyTick();

private:
	std::optional<Shared::CTileGrid>			m_optGrid;
	std::string									m_strGridError;

	SIMULATION_MODE								m_eMode{ SIMULATION_MODE::RAY_BOX };
	SIMULATION_QUERY_INPUT						m_tInput;
	SIMULATION_QUERY_RESULT						m_tResult;

	SIMULATION_DUMMY							m_tDummy;
};

NS_END
