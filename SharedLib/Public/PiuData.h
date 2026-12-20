#pragma once
#include <cstdint>
#include "SharedLib_Macro.h"

NS_BEGIN(Shared)

// 저주받은 피우 보스방의 입구. 데이터(맵·보스·장판·패턴·이펙트·클립)는 전부 Data/ 아래 JSON 이고
// 방 파일 하나에서 줄줄이 읽는다 (RoomFile.h Load_RoomBundle). 툴 Boss·Effect·Animation·Map 탭이 그 파일들을 편집한다

inline constexpr uint32_t		PIU_TICK_MS		= 33;										// 방 고정 틱 (30틱). 서버·클라·툴이 같은 값
inline constexpr const char*	PIU_ROOM_PATH	= "../../Data/Room/Piu.room.json";			// 실행 위치 <프로젝트>/Default 기준

NS_END
