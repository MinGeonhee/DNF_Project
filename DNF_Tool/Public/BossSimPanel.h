#pragma once

NS_BEGIN(Tool)
FD CBossSimState;

// Simulation 탭 "보스 검사" 창 (클라 역할: 상태를 읽어 그리고, 조작은 상태의 메서드로만 넘긴다).
// 1단계: 패턴 선택기 분포 (항목 편집 / 문맥·실행 / 결과)
void	Draw_BossSimWindow(const char* pWindowName, CBossSimState& rState);

// Simulation 탭 "보스 타임라인" 창. 2단계: 시간표 편집 → 변환 → 틱 진행
void	Draw_BossTimelineWindow(const char* pWindowName, CBossSimState& rState);

// Simulation 탭 "방 이벤트" 창. 3단계: 방 생성 → 슬롯 참가/퇴장·틱 진행 → 꺼낸 이벤트 목록
// 4단계: 보스 소환·상태·HP, 플레이어 위치
void	Draw_RoomEventWindow(const char* pWindowName, CBossSimState& rState);

NS_END
