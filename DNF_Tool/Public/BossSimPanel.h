#pragma once

NS_BEGIN(Tool)
FD CBossSimState;

// Simulation 탭 "보스 검사" 창 (클라 역할: 상태를 읽어 그리고, 조작은 상태의 메서드로만 넘긴다).
// 1단계: 패턴 선택기 분포 (항목 편집 / 문맥·실행 / 결과)
void	Draw_BossSimWindow(const char* pWindowName, CBossSimState& rState);

NS_END
