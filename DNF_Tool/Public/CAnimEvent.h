#pragma once

// [AnimCore] 엔진을 모른다. 표준 라이브러리만 쓴다 (나중에 엔진으로 그대로 옮김).
// 애니메이션 이벤트 데이터와, 재생기가 발행하는 이벤트 키.

#include <cstdint>
#include <string>
#include <unordered_map>

NS_BEGIN(Tool)
// 이벤트 하나 (FORMAT.md 이벤트 v2). 종류별 값은 이름 → 숫자/문자열로 보관한다.
// 런타임은 종류를 몰라도 읽고 쓸 수 있다. 종류별 의미·기본값은 이벤트 종류 표(3-3)가 정한다
struct ANIM_EVENT
{
	std::string									strType;		// "hitbox", "sound" ...
	std::string									strName;		// 선택. 같은 종류를 구분하는 이름 ("hit_1"). 비면 화면에 종류 이름을 쓴다
	int32_t										iFrame{ 0 };	// 펼친 목록 안의 시작 순서
	int32_t										iLength{ 1 };	// 지속 프레임 수 (iFrame ~ iFrame + iLength - 1)

	std::unordered_map<std::string, float>			mapNums;
	std::unordered_map<std::string, std::string>	mapStrs;

	int32_t		Get_EndFrame() const { return iFrame + iLength; }	// 끝난 직후 프레임 (End 키 위치)
	bool		Is_ActiveAt(int32_t iIndex) const { return iIndex >= iFrame && iIndex < iFrame + iLength; }

	float		Get_Num(const std::string& strKey, float fDefault = 0.f) const
	{
		auto iter = mapNums.find(strKey);
		return iter == mapNums.end() ? fDefault : iter->second;
	}
	// 값으로 돌려준다. 빈 문자열을 참조로 돌려주려면 static 변수가 필요한데,
	// 헤더 inline 함수의 static은 exe/dll이 각자 복사본을 갖게 되므로 쓰지 않는다 (CLAUDE.md 11절)
	std::string	Get_Str(const std::string& strKey, const std::string& strDefault = std::string()) const
	{
		auto iter = mapStrs.find(strKey);
		return iter == mapStrs.end() ? strDefault : iter->second;
	}
};

// 재생기가 발행하는 키. 길이가 있는 이벤트는 Begin(iFrame)과 End(iFrame + iLength) 두 키로 펼친다.
// 위치를 시간이 아니라 프레임 번호로 두어 배속·ms 반올림과 무관하게 한다
struct ANIM_EVENT_KEY
{
	int32_t		iFrame{ 0 };		// 이 프레임에 "들어갈 때" 발행. 끝 키는 프레임 수(=클립 끝)일 수 있다
	int32_t		iEventIndex{ 0 };	// CAnimClip::Get_Event(i)
	bool		bBegin{ true };		// true = 시작, false = 끝
};
NS_END
