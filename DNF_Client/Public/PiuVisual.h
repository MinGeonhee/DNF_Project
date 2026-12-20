#pragma once
#include <filesystem>
#include <string>

NS_BEGIN(Client)

/* 피우 그림 시트 이름 규칙 (CLoader 가 올리고 CPiuArena 가 찾음). 어떤 그림을 쓸지는 데이터가 정함 : */
/*  - 본체 : 보스 파일 look.body (Data/Boss/Piu.boss.json)                                            */
/*  - 이펙트 : 이펙트 표 (Data/Effect/Piu.effect.json, 툴 Effect 탭)                                    */
namespace PiuVisual
{
	/* 시트 경로 = sprite.json 경로에서 ".sprite.json" 을 뺀 것. 리소스 Tag 는 정규화한 그 경로 (이름이 같은 다른 폴더 그림과 겹치지 않게) */
	inline wstring	Sheet_Tag(const std::filesystem::path& SheetPath)	{ return L"SpriteSheet_" + SheetPath.lexically_normal().wstring(); }
	inline std::filesystem::path	Sheet_File(const std::filesystem::path& SheetPath)	{ return std::filesystem::path(SheetPath).concat(L".sprite.json"); }

	/* 데이터 파일의 문자열(UTF-8) -> 경로·Tag 에 쓰는 wstring */
	inline wstring	To_Wide(const std::string& strUtf8)
	{
		return std::filesystem::path(std::u8string(strUtf8.begin(), strUtf8.end())).wstring();
	}
}

NS_END
