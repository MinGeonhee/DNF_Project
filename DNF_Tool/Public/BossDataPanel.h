#pragma once
#include "CBossDataState.h"
#include "CBossSimState.h"

NS_BEGIN(Tool)

// Simulation 탭 "보스 데이터" 창 : 보스 데이터 파일 묶음(보스·장판 프리셋·패턴·보기·줍기)을 편집하고 저장한다.
// [시뮬레이션에 적용] 하면 같은 데이터로 보스 검사·타임라인·방 이벤트·장판 창을 돌려 볼 수 있다 (서버·클라와 같은 SharedLib 함수)
void	Draw_BossDataWindow(const char* pWindowName, CBossDataState& rData, CBossSimState& rSim);

NS_END
