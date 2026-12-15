#include "CClipFile.h"

#include <fstream>

namespace
{
	constexpr float	DEFAULT_FRAME_MS = 100.f;

	bool Fail(string* pOutError, const string& strError)
	{
		if (nullptr != pOutError)
			*pOutError = strError;
		return false;
	}

	string To_Utf8(const wstring& wstrWide)
	{
		const int32 iLength = WideCharToMultiByte(CP_UTF8, 0, wstrWide.data(), static_cast<int32>(wstrWide.size()), nullptr, 0, nullptr, nullptr);
		string strResult(static_cast<size_t>(iLength), '\0');
		WideCharToMultiByte(CP_UTF8, 0, wstrWide.data(), static_cast<int32>(wstrWide.size()), strResult.data(), iLength, nullptr, nullptr);
		return strResult;
	}

	wstring To_Wide(const string& strUtf8)
	{
		const int32 iLength = MultiByteToWideChar(CP_UTF8, 0, strUtf8.data(), static_cast<int32>(strUtf8.size()), nullptr, 0);
		wstring wstrResult(static_cast<size_t>(iLength), L'\0');
		MultiByteToWideChar(CP_UTF8, 0, strUtf8.data(), static_cast<int32>(strUtf8.size()), wstrResult.data(), iLength);
		return wstrResult;
	}
}

bool CClipFile::Load(const wstring& wstrJsonPath, vector<CLIP_DATA>& vecOutClips, string* pOutError)
{
	std::ifstream tFile{ path(wstrJsonPath) };
	if (!tFile.is_open())
		return Fail(pOutError, "파일을 열 수 없습니다");

	vector<CLIP_DATA> vecClips;
	try
	{
		const json	tRoot			= json::parse(tFile);
		const float	fDefaultFrameMs	= tRoot.value("defaultFrameMs", DEFAULT_FRAME_MS);

		for (const auto& tItem : tRoot.at("clips").items())
		{
			const json& tClip = tItem.value();

			CLIP_DATA tData;
			tData.wstrName = To_Wide(tItem.key());

			if (tClip.contains("frames"))
				tData.vecFrames = tClip.at("frames").get<vector<uint32>>();
			else
			{
				const uint32 iStart	= tClip.at("start").get<uint32>();
				const uint32 iEnd	= tClip.at("end").get<uint32>();
				if (iEnd < iStart)
					return Fail(pOutError, "start 가 end 보다 큽니다: " + tItem.key());

				for (uint32 i = iStart; i <= iEnd; ++i)
					tData.vecFrames.push_back(i);
			}
			if (tData.vecFrames.empty())
				return Fail(pOutError, "프레임이 비어 있습니다: " + tItem.key());

			const float fFrameMs = tClip.value("frameMs", fDefaultFrameMs);
			if (fFrameMs <= 0.f)
				return Fail(pOutError, "frameMs 는 0 보다 커야 합니다: " + tItem.key());

			tData.fFPS		= 1000.f / fFrameMs;
			tData.isLoop	= tClip.value("loop", false);
			tData.iLoopFrom	= tClip.value("loopFrom", 0u);
			if (tData.iLoopFrom >= tData.vecFrames.size())
				return Fail(pOutError, "loopFrom 은 칸 수보다 작아야 합니다: " + tItem.key());

			vecClips.push_back(std::move(tData));
		}
	}
	catch (const json::exception& tException)
	{
		return Fail(pOutError, string("json 형식 오류: ") + tException.what());
	}

	vecOutClips = std::move(vecClips);
	return true;
}

bool CClipFile::Save(const wstring& wstrJsonPath, const vector<CLIP_DATA>& vecClips, string* pOutError)
{
	using ordered_json = nlohmann::ordered_json;	/* 키 순서 유지 (넘긴 순서대로, 사람이 diff 하기 쉽게) */

	ordered_json tClips = ordered_json::object();
	for (const CLIP_DATA& tData : vecClips)
	{
		const string strName = To_Utf8(tData.wstrName);
		if (strName.empty())
			return Fail(pOutError, "이름이 빈 Clip 이 있습니다");
		if (tClips.contains(strName))
			return Fail(pOutError, "이름이 겹칩니다: " + strName);
		if (tData.vecFrames.empty())
			return Fail(pOutError, "프레임이 비어 있습니다: " + strName);
		if (tData.fFPS <= 0.f)
			return Fail(pOutError, "FPS 는 0 보다 커야 합니다: " + strName);
		if (tData.iLoopFrom >= tData.vecFrames.size())
			return Fail(pOutError, "loopFrom 은 칸 수보다 작아야 합니다: " + strName);

		/* 1씩 느는 한 구간인지 (0, 1, 2, 3 -> start 0, end 3) */
		bool isRange = true;
		for (size_t i = 1; i < tData.vecFrames.size(); ++i)
		{
			if (tData.vecFrames[i] != tData.vecFrames[i - 1] + 1)
			{
				isRange = false;
				break;
			}
		}

		ordered_json tClip;
		if (isRange)
		{
			tClip["start"]	= tData.vecFrames.front();
			tClip["end"]	= tData.vecFrames.back();
		}
		else
			tClip["frames"] = tData.vecFrames;
		tClip["loop"]		= tData.isLoop;
		if (tData.isLoop && tData.iLoopFrom > 0)
			tClip["loopFrom"] = tData.iLoopFrom;
		tClip["frameMs"]	= static_cast<int32>(std::lround(1000.f / tData.fFPS));

		tClips[strName] = tClip;
	}

	ordered_json tRoot;
	tRoot["version"]	= 1;
	tRoot["clips"]		= tClips;

	std::ofstream tOutFile(path(wstrJsonPath), std::ios::binary | std::ios::trunc);
	if (!tOutFile)
		return Fail(pOutError, "파일을 쓸 수 없습니다");

	tOutFile << tRoot.dump(1, '\t') << '\n';
	return tOutFile.good();
}
