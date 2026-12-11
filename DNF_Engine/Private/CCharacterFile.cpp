#include "CCharacterFile.h"
#include "EnumUtils.h"

#include <fstream>

namespace
{
	using ordered_json = nlohmann::ordered_json;	/* 키 순서 유지 (사람이 diff, 검토하기 쉽게) */

	constexpr int32	FORMAT_VERSION = 1;

	/* 파일에 적을 경로 : json 폴더 기준 상대 경로, 구분자는 '/'. 다른 드라이브라 상대 경로가 안 되면 전체 경로 */
	string To_FilePath(const wstring& wstrFullPath, const path& tJsonDir)
	{
		if (wstrFullPath.empty())
			return string();

		std::error_code tError;
		path tRelative = std::filesystem::relative(path(wstrFullPath), tJsonDir, tError);
		if (tError || tRelative.empty())
			tRelative = path(wstrFullPath);

		/* UTF-8 로 적음. u8string 은 C++20 부터라 (엔진 Release 는 C++17) Win32 변환을 씀 */
		const wstring wstrPath = tRelative.generic_wstring();
		const int32 iLength = WideCharToMultiByte(CP_UTF8, 0, wstrPath.data(), static_cast<int32>(wstrPath.size()), nullptr, 0, nullptr, nullptr);
		string strUtf8(static_cast<size_t>(iLength), '\0');
		WideCharToMultiByte(CP_UTF8, 0, wstrPath.data(), static_cast<int32>(wstrPath.size()), strUtf8.data(), iLength, nullptr, nullptr);
		return strUtf8;
	}

	/* 파일에서 읽은 경로 -> 전체 경로 */
	wstring To_FullPath(const string& strFilePath, const path& tJsonDir)
	{
		if (strFilePath.empty())
			return wstring();

		const int32 iLength = MultiByteToWideChar(CP_UTF8, 0, strFilePath.data(), static_cast<int32>(strFilePath.size()), nullptr, 0);
		wstring wstrPath(static_cast<size_t>(iLength), L'\0');
		MultiByteToWideChar(CP_UTF8, 0, strFilePath.data(), static_cast<int32>(strFilePath.size()), wstrPath.data(), iLength);
		const path tPath(wstrPath);
		return (tPath.is_absolute() ? tPath : tJsonDir / tPath).lexically_normal().wstring();
	}

	bool Fail(string* pOutError, const string& strError)
	{
		if (nullptr != pOutError)
			*pOutError = strError;
		return false;
	}
}

bool CCharacterFile::Load(const wstring& wstrJsonPath, CHARACTER_DATA& tOutData, string* pOutError)
{
	const path tJsonPath(wstrJsonPath);
	std::ifstream tFile(tJsonPath);
	if (!tFile.is_open())
		return Fail(pOutError, "파일을 열 수 없습니다");

	CHARACTER_DATA tData;
	try
	{
		const json tRoot = json::parse(tFile);
		const path tJsonDir = tJsonPath.parent_path();

		tData.strName = tRoot.value("name", string());
		tData.wstrAnimPath = To_FullPath(tRoot.value("anim", string()), tJsonDir);

		if (tRoot.contains("pivot"))	/* 없으면 0, 0 */
		{
			tData.iPivotX = tRoot.at("pivot").at(0).get<int32>();
			tData.iPivotY = tRoot.at("pivot").at(1).get<int32>();
		}

		if (!Read_Avatars(tRoot.at("avatar"), tJsonDir.wstring(), tData.vecAvatars, pOutError))
			return false;
	}
	catch (const json::exception& tException)
	{
		return Fail(pOutError, string("json 형식 오류: ") + tException.what());
	}

	tOutData = std::move(tData);
	return true;
}

bool CCharacterFile::Save(const wstring& wstrJsonPath, const CHARACTER_DATA& tData, string* pOutError)
{
	const path tJsonPath(wstrJsonPath);
	const path tJsonDir = tJsonPath.parent_path();

	ordered_json tAvatars;
	if (!Write_Avatars(tAvatars, tData.vecAvatars, tJsonDir.wstring(), pOutError))
		return false;

	ordered_json tRoot;
	tRoot["version"] = FORMAT_VERSION;
	tRoot["name"] = tData.strName;
	tRoot["anim"] = To_FilePath(tData.wstrAnimPath, tJsonDir);
	tRoot["pivot"] = { tData.iPivotX, tData.iPivotY };
	tRoot["avatar"] = tAvatars;

	std::ofstream tOutFile(tJsonPath, std::ios::binary | std::ios::trunc);
	if (!tOutFile)
		return Fail(pOutError, "파일을 쓸 수 없습니다");

	tOutFile << tRoot.dump(1, '\t') << '\n';
	return tOutFile.good();
}

bool CCharacterFile::Read_Avatars(const nlohmann::json& tAvatarJson, const wstring& wstrJsonDir, vector<CHARACTER_AVATAR>& vecOutAvatars, string* pOutError)
{
	const path tJsonDir(wstrJsonDir);
	vector<CHARACTER_AVATAR> vecAvatars;
	try
	{
		/* 부위는 키 이름으로만 정해짐 (sprite.json 파일 이름과 상관없음). 모르는 키는 건너뜀 */
		vector<int32> vecZ;
		for (const auto& [strType, tLayers] : tAvatarJson.items())
		{
			const AVATAR_TYPE eType = EnumUtils::AVATAR_TYPE_String_To_Enum(strType);
			if (AVATAR_TYPE::END == eType)
				continue;

			for (const json& tLayer : tLayers)
			{
				CHARACTER_AVATAR tAvatar;
				tAvatar.eType = eType;
				tAvatar.wstrSpritePath = To_FullPath(tLayer.at("sprite").get<string>(), tJsonDir);
				if (tLayer.contains("pivotOffset"))	/* 없으면 0, 0 */
				{
					tAvatar.iPivotOffsetX = tLayer.at("pivotOffset").at(0).get<int32>();
					tAvatar.iPivotOffsetY = tLayer.at("pivotOffset").at(1).get<int32>();
				}
				vecZ.push_back(tLayer.value("z", 0));
				vecAvatars.push_back(tAvatar);
			}
		}

		/* z 가 작은 것부터 (같으면 파일에 적힌 순서). 손으로 고친 파일도 받음 */
		vector<size_t> vecOrder(vecZ.size());
		for (size_t i = 0; i < vecOrder.size(); ++i)
			vecOrder[i] = i;
		std::stable_sort(vecOrder.begin(), vecOrder.end(), [&vecZ](size_t iLeft, size_t iRight) { return vecZ[iLeft] < vecZ[iRight]; });
		vector<CHARACTER_AVATAR> vecSorted;
		for (size_t iIndex : vecOrder)
			vecSorted.push_back(vecAvatars[iIndex]);
		vecAvatars = std::move(vecSorted);
	}
	catch (const json::exception& tException)
	{
		return Fail(pOutError, string("avatar 형식 오류: ") + tException.what());
	}

	vecOutAvatars = std::move(vecAvatars);
	return true;
}

bool CCharacterFile::Write_Avatars(nlohmann::ordered_json& tOutAvatarJson, const vector<CHARACTER_AVATAR>& vecAvatars, const wstring& wstrJsonDir, string* pOutError)
{
	const path tJsonDir(wstrJsonDir);

	for (size_t i = 0; i < vecAvatars.size(); ++i)
	{
		if (AVATAR_TYPE::END == vecAvatars[i].eType)	/* 부위가 없는 레이어는 묶을 키가 없음 */
			return Fail(pOutError, std::to_string(i + 1) + "번째 레이어의 부위를 고르지 않았습니다.");
	}

	/* 부위 이름을 키로 묶어 적음 (enum 순서, 레이어가 없는 부위는 적지 않음). 같은 부위 안에서는 그리는 순서 */
	/* 그리는 순서는 모든 부위를 통틀어 z (vecAvatars 에서의 순번) 하나로 정해짐 */
	tOutAvatarJson = ordered_json::object();
	for (int32 iType = 0; iType < static_cast<int32>(AVATAR_TYPE::END); ++iType)
	{
		ordered_json tLayers = ordered_json::array();
		for (size_t i = 0; i < vecAvatars.size(); ++i)
		{
			const CHARACTER_AVATAR& tAvatar = vecAvatars[i];
			if (static_cast<int32>(tAvatar.eType) != iType)
				continue;
			tLayers.push_back({
				{ "sprite", To_FilePath(tAvatar.wstrSpritePath, tJsonDir) },
				{ "z", static_cast<int32>(i) },
				{ "pivotOffset", { tAvatar.iPivotOffsetX, tAvatar.iPivotOffsetY } } });
		}
		if (!tLayers.empty())
			tOutAvatarJson[EnumUtils::AVATAR_TYPE_Enum_To_String(static_cast<AVATAR_TYPE>(iType))] = std::move(tLayers);
	}
	return true;
}
