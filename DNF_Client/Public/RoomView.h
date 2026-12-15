#pragma once
#include "SharedMath.h"
#include "FloorSpace.h"

NS_BEGIN(Client)

/* 엔진 좌표 <-> SharedLib(방) 좌표 (E2). 두 좌표를 오가는 계산은 여기서만 함 */
/*  - 엔진 월드 : x 오른쪽 +, y 위 +. 1 = 화면 1픽셀. 점프 높이는 Transform에 넣지 않고 그릴 때 y에 더함 (CMovement) */
/*  - SharedLib : x 오른쪽 +, y 깊이 = 화면 아래 +. 방 왼쪽 위가 (0, 0). 피우 방은 1200 × 350 (Make_PiuTestGrid) */
/*  - 방 가운데 (600, 175)를 엔진 원점에 맞춤 : 엔진 x = 방 x - 600, 엔진 y = 175 - 방 y */
/* 위치만 바꿈. 장판 크기, 판정 반지름은 정규화 바닥 공간 값 그대로 SharedLib에 넘김 (From_FloorSpace는 그릴 때만) */
namespace RoomView
{
	inline constexpr float	ORIGIN_X	= 600.f;
	inline constexpr float	ORIGIN_Y	= 175.f;
	inline constexpr float	ROOM_WIDTH	= 1200.f;
	inline constexpr float	ROOM_HEIGHT	= 350.f;

	inline Float2		To_Engine(const Shared::VEC2& vRoom)	{ return Float2(vRoom.fX - ORIGIN_X, ORIGIN_Y - vRoom.fY); }
	inline Shared::VEC2	To_Room(float fEngineX, float fEngineY)	{ return Shared::VEC2{ fEngineX + ORIGIN_X, ORIGIN_Y - fEngineY }; }

	/* 정규화 바닥 공간의 차이 벡터 -> 엔진 화면 차이 (깊이를 k배로 눌러 그림, y 방향 뒤집음) */
	inline Float2		Floor_To_Engine(const Shared::VEC2& vFloorDiff)
	{
		const Shared::VEC2 vWorld = Shared::From_FloorSpace(vFloorDiff);
		return Float2(vWorld.fX, -vWorld.fY);
	}

	/* 깊이 -> 그릴 때의 z. 화면 아래(앞)일수록 작은 z : 깊이 버퍼가 앞에 있는 캐릭터를 위에 그림 */
	/* 직교 카메라(near 0, far 100)라 z는 크기에 영향이 없음. 바닥 장판은 FLOOR_Z로 모든 캐릭터 뒤에 둠 */
	inline float		Depth_Z(float fRoomY)	{ return 10.f + (ROOM_HEIGHT - fRoomY) * 0.02f; }
	inline constexpr float	FLOOR_Z		= 50.f;
}

NS_END
