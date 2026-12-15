#pragma once

NS_BEGIN(Client)

/* 피우 그림 파일 위치와 이름 (E2). CLoader(읽기)와 CPiuArena(그리기)가 같이 씀 */
/*  - 그림은 Packer로 뽑은 원작 리소스라 커밋하지 않음 (Resource/Monster/). 없으면 CPiuArena가 색 도형으로 대신 그림 */
/*  - 시트 리소스 Tag = "SpriteSheet_" + img 이름 (아바타 시트와 같은 규칙) */
namespace PiuVisual
{
	inline constexpr const wchar_t*	BODY_DIR	= L"../../Resource/Monster/Piu/";			/* 실행 위치 DNF_Client/Default 기준 */
	inline constexpr const wchar_t*	EFFECT_DIR	= L"../../Resource/Monster/Piu/Effect/";
	inline constexpr const wchar_t*	BODY_IMG	= L"cursedpius";							/* 본체 한 장 (93프레임, 피벗 548, 648) */
	inline constexpr const wchar_t*	CLIP_PATH	= L"../../Data/Clip/Piu.clip.json";			/* 본체 클립 (툴 Animation 탭) */
	inline constexpr const wchar_t*	ACTION_PATH	= L"../../Data/Action/Piu.action.json";		/* 칸별 시간, 배속 (툴 Animation 탭 Action). 없으면 클립의 일괄 칸 시간 */

	/* 쓰는 이펙트 img. "_n" = 일반 섞기, "_d" = 더하기 섞기 (검은 바탕) */
	inline constexpr const wchar_t*	EFFECT_IMGS[] = {
		L"bottomboom_n", L"bottomboom_d",			/* P1 마름모 충돌 */
		L"bloodball_loop_n", L"bloodball_loop_d",	/* 생명구슬 (떠 있는 동안 반복) */
		L"bloodball_end",							/* 생명구슬 사라짐 (주움, 흡수) */
		L"dashcrack",								/* P7 돌진 발밑 균열 */
	};

	inline wstring	Sheet_Tag(const wstring& wstrImg)	{ return L"SpriteSheet_" + wstrImg; }
}

NS_END
