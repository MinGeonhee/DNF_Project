#pragma once

#include "CTileGrid.h"	// SharedLib

NS_BEGIN(Tool)

// Simulation 탭의 시뮬 상태 ("서버 역할"). SharedLib 호출은 이 타입에서만 한다.
// 그리기 쪽(CSimulationTool)은 이 타입을 const로 읽기만 한다 (Docs/Work/tool-simulation.md "구조").
// 지금: 테스트 격자. 3·4단계에서 Dummy 박스, 모드, 마지막 질의 결과가 여기에 붙는다
class CSimulationState final
{
public:
	// [임시] 맵 파일이 없으므로 코드로 테스트 격자를 만든다. 실패하면 격자는 비고 오류 문자열이 남는다
	void										Build_TestGrid();

	// 격자가 없으면(생성 실패) nullopt
	const std::optional<Shared::CTileGrid>&		Get_Grid() const		{ return m_optGrid; }
	const std::string&							Get_GridError() const	{ return m_strGridError; }

private:
	std::optional<Shared::CTileGrid>			m_optGrid;
	std::string									m_strGridError;
};

NS_END
