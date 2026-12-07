#pragma once

// [AnimCore] 엔진을 모른다. 표준 라이브러리만 쓴다 (나중에 엔진으로 그대로 옮김).
// 이벤트 종류 표: 종류마다 이름·색·모양·파라미터 스키마(값 타입, 기본값, 범위)를 한 곳에 둔다.
// 트랙(줄·색), 인스펙터(입력 위젯), 새 이벤트 기본값, 로드 시 빠진 값 채우기가 모두 이 표만 본다.
// 새 종류 = CAnimEventType.cpp 표에 한 줄 (ANIM_TOOL.md 4절).

#include <cstdint>
#include <string>
#include <vector>

#include "CAnimEvent.h"

namespace Tool
{
	// 파라미터 값 타입. 저장은 ANIM_EVENT의 두 맵으로 한다:
	// NUMBER·INTEGER·BOOL → mapNums (BOOL은 0/1), STRING → mapStrs
	enum class ANIM_PARAM_KIND : uint8_t
	{
		NUMBER,		// 실수 (좌표, 배율)
		INTEGER,	// 정수 (데미지, ms). 입력 위젯만 정수용, 저장은 float
		BOOL,		// 켜기/끄기
		STRING,		// 이름 (스프라이트, 사운드, 동작)
	};

	// 트랙에 그리는 모양
	enum class ANIM_EVENT_SHAPE : uint8_t
	{
		SPAN,		// 구간 막대: 길이 동안 유지되는 이벤트 (판정, 무적 ...)
		INSTANT,	// 시작 마커: 시작 프레임에 한 번 일어나는 이벤트 (사운드, 이펙트). 길이는 1로 고정
	};

	struct ANIM_PARAM_DESC
	{
		const char*			pKey;				// 파일·맵 키 ("x", "damage")
		const char*			pLabel;				// 화면 표시
		ANIM_PARAM_KIND		eKind;
		float				fDefault{ 0.f };	// NUMBER·INTEGER·BOOL 기본값
		float				fMin{ 0.f };		// 입력 범위 (NUMBER·INTEGER)
		float				fMax{ 0.f };
		float				fStep{ 1.f };		// 드래그 단위
		const char*			pDefaultStr{ "" };	// STRING 기본값
		const char*			pHelp{ "" };		// 인스펙터 설명

		bool				Is_Number() const { return ANIM_PARAM_KIND::STRING != eKind; }
	};

	struct ANIM_EVENT_TYPE_DESC
	{
		const char*						pType;		// 파일에 저장되는 이름 ("hitbox")
		const char*						pLabel;		// 화면 표시 ("판정 박스")
		uint32_t						iColor;		// 0xAABBGGRR (ImU32와 같은 배치). 엔진을 몰라도 쓰도록 정수로 둔다
		ANIM_EVENT_SHAPE				eShape;
		std::vector<ANIM_PARAM_DESC>	vecParams;
		const char*						pHelp;

		const ANIM_PARAM_DESC*			Find_Param(const std::string& strKey) const;
	};

	// 표에 없는 종류(오타, 나중에 지운 종류)를 그릴 때 쓰는 색. 값은 지우지 않고 그대로 보존한다
	constexpr uint32_t		ANIM_UNKNOWN_EVENT_COLOR = 0xFF808080;

	// 종류 표 전체. 순서 = 트랙 줄 순서
	const std::vector<ANIM_EVENT_TYPE_DESC>&	Get_AnimEventTypes();

	// 이름으로 찾기. 없으면 nullptr
	const ANIM_EVENT_TYPE_DESC*					Find_AnimEventType(const std::string& strType);

	// 표 안의 순서 (트랙 줄 번호). 없으면 -1
	int32_t										Find_AnimEventTypeIndex(const std::string& strType);

	// 새 이벤트: 종류의 기본값을 모두 채운다. 모르는 종류면 이름·위치만 채운다
	ANIM_EVENT									Make_DefaultEvent(const std::string& strType, int32_t iFrame);

	// 로드 후: 스키마에 있는데 빠진 값을 기본값으로 채운다. 이미 있는 값·스키마에 없는 키는 건드리지 않는다.
	// 채운 개수를 돌려준다 (0이 아니면 "파일이 오래된 형식" 표시 등에 쓸 수 있음)
	int32_t										Fill_MissingParams(ANIM_EVENT& tEvent);
}
