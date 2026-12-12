#include "CActionFile.h"

#include <fstream>

namespace
{
	using ordered_json = nlohmann::ordered_json;	/* 키 순서 유지 (사람이 diff, 검토하기 쉽게) */

	constexpr int32	FORMAT_VERSION = 1;

	bool Fail(string* pOutError, const string& strError)
	{
		if (nullptr != pOutError)
			*pOutError = strError;
		return false;
	}

	wstring To_Wide(const string& strUtf8)
	{
		const int32 iLength = MultiByteToWideChar(CP_UTF8, 0, strUtf8.data(), static_cast<int32>(strUtf8.size()), nullptr, 0);
		wstring wstrResult(static_cast<size_t>(iLength), L'\0');
		MultiByteToWideChar(CP_UTF8, 0, strUtf8.data(), static_cast<int32>(strUtf8.size()), wstrResult.data(), iLength);
		return wstrResult;
	}

	string To_Utf8(const wstring& wstrWide)
	{
		const int32 iLength = WideCharToMultiByte(CP_UTF8, 0, wstrWide.data(), static_cast<int32>(wstrWide.size()), nullptr, 0, nullptr, nullptr);
		string strResult(static_cast<size_t>(iLength), '\0');
		WideCharToMultiByte(CP_UTF8, 0, wstrWide.data(), static_cast<int32>(wstrWide.size()), strResult.data(), iLength, nullptr, nullptr);
		return strResult;
	}
}

bool CActionFile::Load(const wstring& wstrJsonPath, vector<ACTION_DATA>& vecOutActions, string* pOutError)
{
	std::ifstream tFile{ path(wstrJsonPath) };
	if (!tFile.is_open())
		return Fail(pOutError, "파일을 열 수 없습니다");

	vector<ACTION_DATA> vecActions;
	try
	{
		/* ordered_json 으로 읽음 : 파일에 적힌 순서 그대로 나오게 (Save 와 왕복해도 순서가 안 바뀜) */
		const ordered_json tRoot = ordered_json::parse(tFile);

		for (const auto& tItem : tRoot.at("actions").items())
		{
			const ordered_json& tAction = tItem.value();

			ACTION_DATA tData;
			tData.wstrName		= To_Wide(tItem.key());
			tData.fSpeedRate	= tAction.value("speedRate", 1.f);
			if (tAction.contains("frameMs"))
				tData.vecFrameMs = tAction.at("frameMs").get<vector<float>>();

			if (tData.fSpeedRate <= 0.f)
				return Fail(pOutError, "speedRate 는 0 보다 커야 합니다: " + tItem.key());
			for (float fFrameMs : tData.vecFrameMs)
			{
				if (fFrameMs <= 0.f)
					return Fail(pOutError, "frameMs 는 0 보다 커야 합니다: " + tItem.key());
			}

			vecActions.push_back(std::move(tData));
		}
	}
	catch (const nlohmann::json::exception& tException)
	{
		return Fail(pOutError, string("json 형식 오류: ") + tException.what());
	}

	vecOutActions = std::move(vecActions);
	return true;
}

bool CActionFile::Save(const wstring& wstrJsonPath, const vector<ACTION_DATA>& vecActions, string* pOutError)
{
	ordered_json tActions = ordered_json::object();
	for (const ACTION_DATA& tData : vecActions)
	{
		const string strName = To_Utf8(tData.wstrName);
		if (strName.empty())
			return Fail(pOutError, "이름이 빈 Action 이 있습니다");
		if (tActions.contains(strName))
			return Fail(pOutError, "이름이 겹칩니다: " + strName);

		ordered_json tAction;
		tAction["speedRate"] = tData.fSpeedRate;
		if (!tData.vecFrameMs.empty())
			tAction["frameMs"] = tData.vecFrameMs;

		tActions[strName] = tAction;
	}

	ordered_json tRoot;
	tRoot["version"] = FORMAT_VERSION;
	tRoot["actions"] = tActions;

	std::ofstream tOutFile(path(wstrJsonPath), std::ios::binary | std::ios::trunc);
	if (!tOutFile)
		return Fail(pOutError, "파일을 쓸 수 없습니다");

	tOutFile << tRoot.dump(1, '\t') << '\n';
	return tOutFile.good();
}
