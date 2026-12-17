#pragma once
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <variant>
#include <vector>
#include "PatternData.h"
#include "HazardData.h"

// 패턴 파일 (Data/Pattern/<보스>.pattern.json) 의 문서 모델. 툴 Boss 탭이 이 모델을 편집·저장하고,
// 서버·클라·툴 Simulation 은 Build_Pattern 으로 실행용 PATTERN_DATA 를 만든다. 형식은 Docs/FORMAT.md 7절.
//  - 시간은 숫자 대신 "참조"를 더하고 뺄 수 있다 : 클립 길이, 클립에서 그림까지, 장판 경고·활성 시간.
//    클립·프리셋 시간을 바꾸면 패턴 시간이 따라와서 서버 시간표와 클라 동작이 어긋나지 않는다
//  - 생성기 액션(ring, spiral, row, scatter, repeat, fill)은 프리셋 크기로 간격을 계산해 장판끼리 겹치지 않게 펼친다
//  - 패턴 길이는 액션 끝(장판은 경고 + 활성, 이동은 기간) 중 가장 늦은 때 + tail. 손으로 더하지 않는다

NS_BEGIN(Shared)

class CClipTiming;

// 시간 = iMs + vecAdd 합 - vecSub 합. 참조 문자열:
//   "clip:<클립>"            클립 한 번 길이
//   "clip:<클립>@<프레임>"   클립 시작부터 그 그림 프레임이 처음 보일 때까지
//   "warn:<프리셋>"          장판 경고 시간
//   "active:<프리셋>"        장판 활성 시간
struct TIME_SPEC
{
	int32_t						iMs{ 0 };
	std::vector<std::string>	vecAdd;
	std::vector<std::string>	vecSub;
};

struct DOC_LOG			{ std::string strText; };
struct DOC_TELEPORT		{ MOVE_TARGET tTarget; bool isIgnoreGrid{ false }; };
struct DOC_CHASE		{ float fSpeed{ 0.f }; float fStopDist{ 0.f }; TIME_SPEC tDuration; };				// 기간 0 = 패턴 끝까지
struct DOC_MOVE_TO		{ MOVE_TARGET tTarget; float fSpeed{ 0.f }; TIME_SPEC tDuration; bool isIgnoreGrid{ false }; };
struct DOC_STOP			{};
struct DOC_WAIT			{ uint32_t iMinMs{ 0 }; uint32_t iMaxMs{ 0 }; };											// 뒤 시간표 전체를 난수만큼 늦춤
struct DOC_SPAWN		{ SPAWN_HAZARD_ACTION tSpawn; };

// 맵 전체에 깔기 (보스 깊이 띠 제외). 간격 = 지름 + fGap. 띠 절반 = strBandPresetId 의 반폭(월드) + 이 원의 반지름(월드)
struct DOC_FILL			{ std::string strPresetId; float fGap{ 0.f }; std::string strBandPresetId; };
// tCenter 둘레에 iCount 개. 둘레 반지름 = 이웃 중심 거리(현)가 지름 + fGap 이 되게 계산
struct DOC_RING			{ std::string strPresetId; MOVE_TARGET tCenter; uint32_t iCount{ 8 }; float fStartDeg{ 0.f }; float fGap{ 0.f }; };
// tCenter 기준 바깥 fStartRadius(가로 반지름) 에서 안으로 나선. 이웃·바퀴 간격 = 지름 + fGap 이상. iStepMs 간격으로 차례로
//  fAspect    : 세로 반지름 / 가로 반지름 (정규화 바닥 공간). 1 = 원, 맵이 가로로 길면 1보다 작게 해 맵 전체를 덮는 타원
//  fEndRadius : 세로 반지름이 이보다 작아지면 멈춤 (가운데 보스 자리는 비움). 0 = 끝까지 가고 마지막에 가운데 하나
struct DOC_SPIRAL		{ std::string strPresetId; MOVE_TARGET tCenter; float fStartRadius{ 0.f }; float fGap{ 0.f }; uint32_t iStepMs{ 0 }; float fStartDeg{ -90.f };
						  float fAspect{ 1.f }; float fEndRadius{ 0.f }; };
// eAnchor 기준 (fStartX + fStepX × i, 0) 에 iCount 개, iStepMs 간격. iAltEvery 번째마다(0, n, 2n ...) strAltPresetId
//  iRandomLanes > 0 : 줄 하나의 깊이를 격자를 이만큼 나눈 줄 중 무작위 하나로 (한 줄 안은 같은 깊이, 바로 앞 줄과 다름)
//  iRepeat > 1     : 그 줄을 iRepeatMs 마다 다시 (무작위 줄이면 매번 새로 고름)
struct DOC_ROW			{ std::string strPresetId; std::string strAltPresetId; uint32_t iAltEvery{ 0 }; MOVE_ANCHOR eAnchor{ MOVE_ANCHOR::SelfTowardCenter };
						  float fStartX{ 0.f }; float fStepX{ 0.f }; uint32_t iCount{ 0 }; uint32_t iStepMs{ 0 };
						  uint32_t iRandomLanes{ 0 }; uint32_t iRepeat{ 1 }; uint32_t iRepeatMs{ 0 }; };
// 무작위 자리에 하나씩. 최근 자리와 지름 + fGap 떨어지게
//  eAnchor = SelfRandom : 보스 둘레 fAreaRadius(정규화) 안 / MapRandom : 맵 전체 (fAreaRadius = 격자 끝 여백, 월드)
//  간격 : vecGapsMs 가 있으면 그 목록대로 (개수 = 목록 길이), 없으면 iCount 개를 iStepMs 마다
struct DOC_SCATTER		{ std::string strPresetId; float fAreaRadius{ 0.f }; float fGap{ 0.f }; std::vector<uint32_t> vecGapsMs;
						  MOVE_ANCHOR eAnchor{ MOVE_ANCHOR::SelfRandom }; uint32_t iCount{ 0 }; uint32_t iStepMs{ 0 }; };
// tSpawn 을 iCount 번, iStepMs 간격. i 번째는 위치·출발점이 i × step 만큼 옮겨지고, 출발 높이는 vecSourceHeights 를 돌아가며
struct DOC_REPEAT		{ SPAWN_HAZARD_ACTION tSpawn; uint32_t iCount{ 1 }; uint32_t iStepMs{ 0 }; VEC2 vPosStep{}; VEC2 vSourceStep{}; std::vector<float> vecSourceHeights; };
// 기믹 신호 (SIGNAL_ACTION 하나)
struct DOC_SIGNAL		{ std::string strSignal; };

using DOC_ACTION_DATA = std::variant<
	DOC_LOG, DOC_TELEPORT, DOC_CHASE, DOC_MOVE_TO, DOC_STOP, DOC_WAIT, DOC_SPAWN,
	DOC_FILL, DOC_RING, DOC_SPIRAL, DOC_ROW, DOC_SCATTER, DOC_REPEAT, DOC_SIGNAL
>;

// 파일의 "type" 이름. DOC_ACTION_DATA 순서와 같다 (툴 콤보도 이 순서)
inline constexpr const char* DOC_ACTION_TYPE_NAMES[] = {
	"log", "teleport", "chase", "moveTo", "stop", "wait", "spawn",
	"fill", "ring", "spiral", "row", "scatter", "repeat", "signal",
};
static_assert(std::size(DOC_ACTION_TYPE_NAMES) == std::variant_size_v<DOC_ACTION_DATA>, "DOC_ACTION_TYPE_NAMES 가 DOC_ACTION_DATA 와 다르다");

struct DOC_ACTION
{
	TIME_SPEC		tTime;
	DOC_ACTION_DATA	data;
};

struct PATTERN_DOC
{
	std::string				strId;
	TIME_SPEC				tTail;			// 마지막 액션이 끝난 뒤 패턴이 끝날 때까지 (끝 동작 클립 등)
	std::vector<DOC_ACTION>	vecActions;
};

// Build 에 필요한 것 : 프리셋(크기·시간), 클립 시간표
struct PATTERN_BUILD_CONTEXT
{
	const std::vector<HAZARD_PRESET>*	pPresets{ nullptr };
	const CClipTiming*					pClips{ nullptr };
};

std::optional<std::vector<PATTERN_DOC>>	Load_PatternFile(const std::filesystem::path& Path, std::string* pOutError = nullptr);
bool									Save_PatternFile(const std::filesystem::path& Path, const std::vector<PATTERN_DOC>& vecPatterns, std::string* pOutError = nullptr);

// 참조를 풀어 ms. 실패 : 없는 클립·프레임·프리셋, 결과가 음수
std::optional<int32_t>					Resolve_Time(const TIME_SPEC& tTime, const PATTERN_BUILD_CONTEXT& tContext, std::string* pOutError = nullptr);
// 생성기를 펼치고 시간을 풀어 실행용 시간표로. 길이도 계산. 실패 : 참조·프리셋 오류, 값 범위
std::optional<PATTERN_DATA>				Build_Pattern(const PATTERN_DOC& tDoc, const PATTERN_BUILD_CONTEXT& tContext, std::string* pOutError = nullptr);

NS_END
