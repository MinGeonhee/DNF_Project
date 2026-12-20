#pragma once
#include "SharedMath.h"
#include "FloorSpace.h"
#include "CTileGrid.h"

NS_BEGIN(Client)

/* 엔진 좌표 <-> SharedLib(방) 좌표 (E2). 두 좌표를 오가는 계산은 여기서만 함 */
/*  - 엔진 월드 : x 오른쪽 +, y 위 +. 1 = 화면 1픽셀. 점프 높이는 Transform에 넣지 않고 그릴 때 y에 더함 (CMovement) */
/*  - SharedLib : x 오른쪽 +, y 깊이 = 화면 아래 +. 피우 방은 맵 파일(Data/Map/Piu.map.json)의 월드 = 배경 그림 room.png 픽셀 */
/*  - 격자 가운데를 엔진 원점에 맞춤 : 엔진 x = 방 x - 가운데 x, 엔진 y = 가운데 y - 방 y */
/* 위치만 바꿈. 장판 크기, 판정 반지름은 정규화 바닥 공간 값 그대로 SharedLib에 넘김 (From_FloorSpace는 그릴 때만) */
namespace RoomView
{
	/* 지금 방의 격자 범위 (방 좌표). CPiuArena가 맵을 읽은 뒤 Set_Room으로 정함. 기본값 = 피우 맵 파일 값 */
	struct ROOM_FRAME
	{
		float	fLeft{ 22.f };
		float	fTop{ 420.f };
		float	fRight{ 1322.f };
		float	fBottom{ 720.f };
		float	Get_CenterX() const	{ return (fLeft + fRight) * 0.5f; }
		float	Get_CenterY() const	{ return (fTop + fBottom) * 0.5f; }
	};
	inline ROOM_FRAME	g_tFrame{};

	inline void			Set_Room(const Shared::CTileGrid& tGrid)
	{
		const Shared::VEC2 vOrigin = tGrid.Get_Origin();
		g_tFrame = ROOM_FRAME{ vOrigin.fX, vOrigin.fY,
			vOrigin.fX + tGrid.Get_Width() * tGrid.Get_TileSize(), vOrigin.fY + tGrid.Get_Height() * tGrid.Get_TileSize() };
	}

	inline Float2		To_Engine(const Shared::VEC2& vRoom)	{ return Float2(vRoom.fX - g_tFrame.Get_CenterX(), g_tFrame.Get_CenterY() - vRoom.fY); }
	inline Shared::VEC2	To_Room(float fEngineX, float fEngineY)	{ return Shared::VEC2{ fEngineX + g_tFrame.Get_CenterX(), g_tFrame.Get_CenterY() - fEngineY }; }

	/* 정규화 바닥 공간의 차이 벡터 -> 엔진 화면 차이 (깊이를 k배로 눌러 그림, y 방향 뒤집음) */
	inline Float2		Floor_To_Engine(const Shared::VEC2& vFloorDiff)
	{
		const Shared::VEC2 vWorld = Shared::From_FloorSpace(vFloorDiff);
		return Float2(vWorld.fX, -vWorld.fY);
	}

	/* 깊이 -> 그릴 때의 z. 화면 아래(앞)일수록 작은 z : 깊이 버퍼가 앞에 있는 캐릭터를 위에 그림 */
	/* 직교 카메라(near 0, far 100)라 z는 크기에 영향이 없음. 바닥 장판은 FLOOR_Z, 배경 그림은 BACKGROUND_Z로 모든 캐릭터 뒤 */
	inline float		Depth_Z(float fRoomY)	{ return 10.f + (g_tFrame.fBottom - fRoomY) * 0.02f; }
	inline constexpr float	FLOOR_Z			= 50.f;
	inline constexpr float	BACKGROUND_Z	= 60.f;
}

NS_END
