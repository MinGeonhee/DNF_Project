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
	END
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
	std::optional<Shared::RAY_HIT>		optHit;				// RAY_BOX, SWEEP_BOX, SWEEP_GRID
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

	// 격자가 없으면(생성 실패) nullopt
	const std::optional<Shared::CTileGrid>&		Get_Grid() const		{ return m_optGrid; }
	const std::string&							Get_GridError() const	{ return m_strGridError; }
	SIMULATION_MODE								Get_Mode() const		{ return m_eMode; }
	const SIMULATION_QUERY_INPUT&				Get_Input() const		{ return m_tInput; }
	const SIMULATION_QUERY_RESULT&				Get_Result() const		{ return m_tResult; }

private:
	// 현재 모드·입력으로 SharedLib 함수를 호출해 m_tResult를 채운다
	void										Run_Query();

private:
	std::optional<Shared::CTileGrid>			m_optGrid;
	std::string									m_strGridError;

	SIMULATION_MODE								m_eMode{ SIMULATION_MODE::RAY_BOX };
	SIMULATION_QUERY_INPUT						m_tInput;
	SIMULATION_QUERY_RESULT						m_tResult;
};

NS_END
