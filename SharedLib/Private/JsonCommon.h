#pragma once
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>
#include "json.hpp"
#include "SharedMath.h"
#include "DataNames.h"

// 데이터 파일(JSON) 읽기·쓰기 공용 도구. SharedLib Private 안에서만 include한다 (json이 밖으로 퍼지지 않게)
// 오류 문자열 규칙: 영어 + UTF-8, "<Who> Failed, <reason>. <key>: <value>"

NS_BEGIN(Shared)

namespace JsonCommon
{
	using JSON			= nlohmann::json;
	using ORDERED_JSON	= nlohmann::ordered_json;	// 넣은 순서대로 키를 씀 (사람이 diff 하기 쉽게)

	inline void Set_Error(std::string* pOutError, std::string strMessage)
	{
		if (pOutError)
			*pOutError = std::move(strMessage);
	}

	// path::string()은 CP949로 바꾸다 예외를 던질 수 있어 u8string을 씀
	inline std::string Path_ToUtf8(const std::filesystem::path& Path)
	{
		try
		{
			const std::u8string strU8 = Path.u8string();
			return std::string(strU8.begin(), strU8.end());
		}
		catch (const std::exception&)
		{
			return "<unprintable path>";
		}
	}

	// 데이터 파일 안의 상대 경로는 그 파일이 있는 폴더 기준 (맵 editor.json 과 같은 규칙)
	inline std::filesystem::path Resolve_Path(const std::filesystem::path& OwnerFile, const std::string& strRelative)
	{
		return (OwnerFile.parent_path() / std::filesystem::path(std::u8string(strRelative.begin(), strRelative.end()))).lexically_normal();
	}

	inline std::optional<JSON> Read_File(const std::filesystem::path& Path, const char* pWho, std::string* pOutError)
	{
		std::ifstream tFile(Path, std::ios::binary);
		if (!tFile.is_open())
		{
			Set_Error(pOutError, std::string(pWho) + " Failed, cannot open file. path: " + Path_ToUtf8(Path));
			return std::nullopt;
		}
		try
		{
			return JSON::parse(tFile);
		}
		catch (const JSON::exception& e)
		{
			Set_Error(pOutError, std::string(pWho) + " Failed, json parse. path: " + Path_ToUtf8(Path) + " // " + e.what());
			return std::nullopt;
		}
	}

	inline bool Write_File(const std::filesystem::path& Path, const ORDERED_JSON& tRoot, const char* pWho, std::string* pOutError)
	{
		std::error_code tError;
		std::filesystem::create_directories(Path.parent_path(), tError);
		std::ofstream tFile(Path, std::ios::binary | std::ios::trunc);
		if (!tFile.is_open())
		{
			Set_Error(pOutError, std::string(pWho) + " Failed, cannot write file. path: " + Path_ToUtf8(Path));
			return false;
		}
		tFile << tRoot.dump(1, '\t') << '\n';
		return tFile.good();
	}

	inline VEC2 Get_Vec2(const JSON& tObject, const char* pKey, VEC2 vDefault = {})
	{
		if (!tObject.contains(pKey))
			return vDefault;
		const JSON& tArray = tObject.at(pKey);
		return VEC2{ tArray.at(0).get<float>(), tArray.at(1).get<float>() };
	}

	inline ORDERED_JSON To_Json(VEC2 v)
	{
		return ORDERED_JSON::array({ v.fX, v.fY });
	}

	// 실패를 예외로 던져 한 곳(로더의 catch)에서 오류 문자열로 바꾼다
	struct DATA_ERROR
	{
		std::string strMessage;
	};

	template<typename ENUM, size_t N>
	ENUM Read_Enum(const JSON& tObject, const char* pKey, const ENUM_NAME<ENUM>(&arrTable)[N], ENUM eDefault)
	{
		if (!tObject.contains(pKey))
			return eDefault;
		const std::string strName = tObject.at(pKey).get<std::string>();
		const std::optional<ENUM> optValue = Enum_From_Name(arrTable, strName);
		if (!optValue)
			throw DATA_ERROR{ std::string("unknown ") + pKey + ". value: " + strName };
		return *optValue;
	}
}

NS_END
