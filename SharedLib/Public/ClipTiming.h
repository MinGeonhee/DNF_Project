#pragma once
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>
#include "SharedLib_Macro.h"

// 보스 클립의 시간표 (<이름>.clip.json + <이름>.action.json, 툴 Animation 탭이 저장).
// 서버 패턴 시간(사라짐이 끝나는 때 등)과 클라 재생이 같은 표를 써서 클립 시간을 바꿔도 어긋나지 않게 한다.
//  - 형식은 Docs/FORMAT.md 4·5절 (엔진 CClipFile / CActionFile 과 같은 파일). SharedLib는 엔진을 include하지 않아 직접 읽는다
//  - Action 짝짓기는 툴 규칙과 같다: Action 이름 앞부분 = 클립 이름 (가장 길게 맞는 클립), 한 클립에 여럿이면 첫 Action
//  - 칸 시간 = Action 칸별 시간(칸 수가 같을 때) 아니면 클립 frameMs. 둘 다 Action 배속으로 나눔

NS_BEGIN(Shared)

struct CLIP_TIMING
{
	std::vector<uint32_t>	vecFrames;			// 칸마다 그림 프레임 번호
	std::vector<float>		vecEndMs;			// 칸 i 가 끝나는 시각 (누적 ms). 마지막 = 한 번 길이
	bool					isLoop{ false };
	uint32_t				iLoopFrom{ 0 };		// 반복 때 되돌아갈 칸

	float Get_LengthMs() const		{ return vecEndMs.empty() ? 0.f : vecEndMs.back(); }
	float Get_LoopStartMs() const	{ return (iLoopFrom == 0 || iLoopFrom > vecEndMs.size()) ? 0.f : vecEndMs[iLoopFrom - 1]; }
	// 시작부터 fMs 가 지났을 때의 칸 번호 (반복이면 iLoopFrom ~ 끝을 돎, 아니면 마지막 칸에 멈춤)
	size_t Get_StepAt(float fMs) const;
};

class CClipTiming
{
public:
	// pActionPath 파일이 없으면 Action 없이 (클립의 칸 시간만). 실패: 파일·형식 오류 (pOutError 영어)
	static std::optional<CClipTiming> Load(const std::filesystem::path& ClipPath, const std::filesystem::path& ActionPath, std::string* pOutError = nullptr);

	const CLIP_TIMING*		Find(const std::string& strClip) const;
	// 한 번 재생 길이 (ms). 없는 클립 = nullopt
	std::optional<float>	Get_LengthMs(const std::string& strClip) const;
	// 클립 시작부터 그 그림 프레임이 처음 보일 때까지 (ms). 클립이나 프레임이 없으면 nullopt
	std::optional<float>	Get_MsToFrame(const std::string& strClip, uint32_t iFrame) const;
	const std::unordered_map<std::string, CLIP_TIMING>& Get_All() const { return m_umapClips; }

private:
	std::unordered_map<std::string, CLIP_TIMING>	m_umapClips;
};

NS_END
