#pragma once

namespace Client
{
	enum class SCENEID					{ LOADING, TITLE, END };
	enum class COLLIDER_GROUP_ID		{ Player, Monster, END };
	

	enum class CHARACTER_TYPE			{ Player, Monster, NPC,  END };	/* 캐릭터 타입 */
	enum class PLAYER_CLASS				{ Imperialknight, END };		/* 플레이어 클래스 */
	enum class PLAYER_JOB				{ Breaker, END };				/* 플레이어 직업 */

	enum class CHARACTER_AVATAR_TYPE	{ Skin , Pants , END };					/* Character에서 사용하는 아바타 Type */
}
