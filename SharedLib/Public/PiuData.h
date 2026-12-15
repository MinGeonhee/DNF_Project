#pragma once
#include <optional>
#include <vector>
#include "BossData.h"
#include "HazardData.h"
#include "PickupData.h"
#include "CTileGrid.h"

NS_BEGIN(Shared)

// 저주받은 피우 데이터 (E0). 서버·클라·툴이 같은 함수를 불러 같은 값을 쓴다 (데이터 불일치 방지)
//  - [임시] JSON 보스 데이터가 생기면 이 함수 내용을 JSON으로 옮기고 함수는 로더로 바꾼다
//  - 영상용 패턴: P1 원기옥(추적 마름모), P6 순간이동(플레이어 둘레 원 + 추적 원), P7 돌진(발밑 원 반복), P9 회오리(중앙 나선)
//  - 수치는 감으로 잡은 값. 툴에서 보며 고친다

inline constexpr uint32_t PIU_TICK_MS = 33;     // 30틱

std::vector<HAZARD_PRESET>  Make_PiuHazardPresets();
std::vector<PICKUP_PRESET>  Make_PiuPickupPresets();
BOSS_DATA                   Make_PiuBossData();

// [임시] 보스방 격자 (맵 파일이 생기면 Load_Map으로 바꾼다). 48 × 14칸, 칸 25 → 월드 1200 × 350, 전부 이동 가능
std::optional<CTileGrid>    Make_PiuTestGrid();
VEC2                        Get_PiuSpawnPos();          // 보스 시작 위치 (격자 가운데)
VEC2                        Get_PiuPlayerStartPos(uint8_t iSlot);

NS_END
