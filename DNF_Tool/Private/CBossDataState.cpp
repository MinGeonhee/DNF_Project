#include "pch.h"
#include "CBossDataState.h"

#pragma push_macro("max")
#undef max
#include "HazardFile.h"
#include "CHazardTable.h"
#include "PickupData.h"
#include "PiuData.h"
#pragma pop_macro("max")

USING(Tool)

namespace
{
	std::string To_Utf8(const path& tPath)
	{
		const std::u8string strUtf8 = tPath.u8string();
		return std::string(strUtf8.begin(), strUtf8.end());
	}

	// 데이터 파일 안 상대 경로는 그 파일 기준 (SharedLib JsonCommon::Resolve_Path 와 같은 규칙)
	path Resolve(const path& tOwnerFile, const std::string& strRelative)
	{
		return (tOwnerFile.parent_path() / path(std::u8string(strRelative.begin(), strRelative.end()))).lexically_normal();
	}

	// 문서 안 모든 시간 (액션 시간, 이동 기간, 꼬리)
	template<typename FN>
	void For_EachTime(Shared::PATTERN_DOC& tDoc, FN&& fnVisit)
	{
		fnVisit(tDoc.tTail);
		for (Shared::DOC_ACTION& tAction : tDoc.vecActions)
		{
			fnVisit(tAction.tTime);
			if (auto* pChase = std::get_if<Shared::DOC_CHASE>(&tAction.data))		fnVisit(pChase->tDuration);
			if (auto* pMove = std::get_if<Shared::DOC_MOVE_TO>(&tAction.data))		fnVisit(pMove->tDuration);
		}
	}

	// 액션이 가리키는 장판 프리셋 ID 칸들 (종류가 늘면 컴파일 오류가 나게 visit)
	template<typename FN>
	void For_EachPresetRef(Shared::DOC_ACTION_DATA& tData, FN&& fnVisit)
	{
		std::visit([&fnVisit](auto& tAction)
		{
			using T = std::decay_t<decltype(tAction)>;
			if constexpr (std::is_same_v<T, Shared::DOC_SPAWN> || std::is_same_v<T, Shared::DOC_REPEAT>)
				fnVisit(tAction.tSpawn.strPresetId);
			else if constexpr (std::is_same_v<T, Shared::DOC_FILL>)
			{
				fnVisit(tAction.strPresetId);
				fnVisit(tAction.strBandPresetId);
			}
			else if constexpr (std::is_same_v<T, Shared::DOC_ROW>)
			{
				fnVisit(tAction.strPresetId);
				fnVisit(tAction.strAltPresetId);
			}
			else if constexpr (std::is_same_v<T, Shared::DOC_RING> || std::is_same_v<T, Shared::DOC_SPIRAL> || std::is_same_v<T, Shared::DOC_SCATTER>)
				fnVisit(tAction.strPresetId);
			else if constexpr (std::is_same_v<T, Shared::DOC_LOG> || std::is_same_v<T, Shared::DOC_TELEPORT> || std::is_same_v<T, Shared::DOC_CHASE>
							|| std::is_same_v<T, Shared::DOC_MOVE_TO> || std::is_same_v<T, Shared::DOC_STOP> || std::is_same_v<T, Shared::DOC_WAIT>
							|| std::is_same_v<T, Shared::DOC_SIGNAL>)
				return;
			else
				static_assert(sizeof(T) == 0, "처리하지 않은 문서 액션 종류");
		}, tData);
	}

	// "warn:<id>" / "active:<id>" 참조의 프리셋 부분을 바꿈. 바꾼 수
	size_t Rename_TimeRefs(Shared::TIME_SPEC& tTime, const std::string& strOld, const std::string* pNew)
	{
		size_t iCount = 0;
		for (std::vector<std::string>* pList : { &tTime.vecAdd, &tTime.vecSub })
		{
			for (std::string& strRef : *pList)
			{
				for (const char* pPrefix : { "warn:", "active:" })
				{
					if (strRef == std::string(pPrefix) + strOld)
					{
						if (pNew) strRef = std::string(pPrefix) + *pNew;
						++iCount;
					}
				}
			}
		}
		return iCount;
	}
}

bool CBossDataState::Load(const path& tRoomPath)
{
	std::string strError;
	std::optional<Shared::ROOM_BUNDLE> optBundle = Shared::Load_RoomBundle(tRoomPath, &strError, false);
	if (!optBundle)
	{
		m_strMessage = "읽기 실패: " + strError;
		return false;
	}
	m_tRoomPath = tRoomPath;
	m_optBundle = std::move(optBundle);
	m_bDirty = false;
	m_optBuilt = m_optBundle->tBoss;	// 읽기가 검사와 실행용 만들기까지 했다
	m_bValidated = true;
	m_strValidateError.clear();
	Refresh_ClipNames();
	m_strMessage = "읽었습니다: " + To_Utf8(tRoomPath.filename());
	return true;
}

bool CBossDataState::Reload()
{
	return !m_tRoomPath.empty() && Load(m_tRoomPath);
}

bool CBossDataState::Reload_Effects()
{
	if (!Is_Loaded() || m_optBundle->tBossFile.strEffectFile.empty())
		return false;
	std::string strError;
	std::optional<Shared::EFFECT_TABLE> optEffects = Shared::Load_EffectFile(Resolve(m_optBundle->BossPath, m_optBundle->tBossFile.strEffectFile), &strError);
	if (!optEffects)
	{
		m_strMessage = "이펙트 표 읽기 실패: " + strError;
		return false;
	}
	m_optBundle->optEffects = std::move(optEffects);
	m_optBuilt.reset();
	m_bValidated = false;
	m_strMessage = "이펙트 표를 다시 읽었습니다";
	return true;
}

bool CBossDataState::Reload_Clips()
{
	if (!Is_Loaded() || m_optBundle->tBossFile.strClipFile.empty())
		return false;
	const Shared::BOSS_FILE& f = m_optBundle->tBossFile;
	const path tActionPath = f.strActionFile.empty() ? path() : Resolve(m_optBundle->BossPath, f.strActionFile);
	std::string strError;
	std::optional<Shared::CClipTiming> optClips = Shared::CClipTiming::Load(Resolve(m_optBundle->BossPath, f.strClipFile), tActionPath, &strError);
	if (!optClips)
	{
		m_strMessage = "클립 읽기 실패: " + strError;
		return false;
	}
	m_optBundle->optClips = std::move(optClips);
	Refresh_ClipNames();
	m_optBuilt.reset();
	m_bValidated = false;
	m_strMessage = "클립을 다시 읽었습니다";
	return true;
}

bool CBossDataState::Validate()
{
	m_optBuilt.reset();
	m_strValidateError.clear();
	m_bValidated = false;
	if (!Is_Loaded())
		return false;

	if (!Shared::Validate_RoomBundle(*m_optBundle, &m_strValidateError))
		return false;
	m_optBuilt = Shared::Build_BossData(m_optBundle->tBossFile, m_optBundle->vecPatternDocs, Get_BuildContext(), &m_strValidateError);
	if (!m_optBuilt)
		return false;

	// 서버·클라가 만드는 표로도 확인 (크기·시간 범위는 표가 검사한다)
	if (!Shared::CHazardTable::Create(m_optBundle->vecHazards, Shared::PIU_TICK_MS, &m_strValidateError)
		|| !Shared::CPickupTable::Create(m_optBundle->tBossFile.vecPickups, Shared::PIU_TICK_MS, &m_strValidateError))
	{
		m_optBuilt.reset();
		return false;
	}
	m_bValidated = true;
	return true;
}

bool CBossDataState::Save()
{
	if (!Is_Loaded())
		return false;
	if (!Validate())
	{
		m_strMessage = "저장하지 않았습니다 (검사 실패, 서버·클라가 이 파일을 읽지 못함): " + m_strValidateError;
		return false;
	}

	const Shared::ROOM_BUNDLE& b = *m_optBundle;
	const Shared::BOSS_FILE& f = b.tBossFile;
	std::string strError;
	if (!Shared::Save_HazardFile(Resolve(b.BossPath, f.strHazardFile), b.vecHazards, &strError)
		|| !Shared::Save_PatternFile(Resolve(b.BossPath, f.strPatternFile), b.vecPatternDocs, &strError)
		|| !Shared::Save_BossFile(b.BossPath, f, &strError))
	{
		m_strMessage = "저장 실패: " + strError;
		return false;
	}

	// 저장한 파일을 같은 함수로 다시 읽어 본다 (쓰기·읽기가 어긋나면 여기서 드러남)
	std::optional<Shared::ROOM_BUNDLE> optCheck = Shared::Load_RoomBundle(m_tRoomPath, &strError, false);
	if (!optCheck)
	{
		m_strMessage = "저장은 했지만 다시 읽기 실패: " + strError;
		return false;
	}
	m_bDirty = false;
	m_strMessage = "저장했습니다 (장판·패턴·보스 파일)";
	return true;
}

std::optional<Shared::PATTERN_DATA> CBossDataState::Build_Pattern(size_t iIndex, std::string* pOutError) const
{
	if (!Is_Loaded() || iIndex >= m_optBundle->vecPatternDocs.size())
		return std::nullopt;
	return Shared::Build_Pattern(m_optBundle->vecPatternDocs[iIndex], Get_BuildContext(), pOutError);
}

std::optional<int32_t> CBossDataState::Resolve_Time(const Shared::TIME_SPEC& tTime, std::string* pOutError) const
{
	if (!Is_Loaded())
		return std::nullopt;
	return Shared::Resolve_Time(tTime, Get_BuildContext(), pOutError);
}

bool CBossDataState::Rename_Hazard(const std::string& strOld, const std::string& strNew)
{
	if (!Is_Loaded() || strNew.empty() || strOld == strNew)
		return false;
	Shared::ROOM_BUNDLE& b = *m_optBundle;
	if (std::any_of(b.vecHazards.begin(), b.vecHazards.end(), [&](const Shared::HAZARD_PRESET& h) { return h.strId == strNew; }))
		return false;

	for (Shared::HAZARD_PRESET& h : b.vecHazards)
		if (h.strId == strOld)
			h.strId = strNew;
	for (Shared::PATTERN_DOC& tDoc : b.vecPatternDocs)
	{
		For_EachTime(tDoc, [&](Shared::TIME_SPEC& tTime) { Rename_TimeRefs(tTime, strOld, &strNew); });
		for (Shared::DOC_ACTION& tAction : tDoc.vecActions)
			For_EachPresetRef(tAction.data, [&](std::string& strRef) { if (strRef == strOld) strRef = strNew; });
	}
	for (Shared::BOSS_PATTERN_LOOK& tLook : b.tBossFile.tLook.vecPatterns)
		if (tLook.strSyncHazard == strOld)
			tLook.strSyncHazard = strNew;
	Mark_Dirty();
	return true;
}

bool CBossDataState::Rename_Pattern(const std::string& strOld, const std::string& strNew)
{
	if (!Is_Loaded() || strNew.empty() || strOld == strNew)
		return false;
	Shared::ROOM_BUNDLE& b = *m_optBundle;
	if (std::any_of(b.vecPatternDocs.begin(), b.vecPatternDocs.end(), [&](const Shared::PATTERN_DOC& d) { return d.strId == strNew; }))
		return false;

	for (Shared::PATTERN_DOC& tDoc : b.vecPatternDocs)
		if (tDoc.strId == strOld)
			tDoc.strId = strNew;
	for (Shared::PATTERN_ENTRY& tEntry : b.tBossFile.vecEntries)
		if (tEntry.strPatternID == strOld)
			tEntry.strPatternID = strNew;
	for (Shared::BOSS_PATTERN_LOOK& tLook : b.tBossFile.tLook.vecPatterns)
		if (tLook.strPatternId == strOld)
			tLook.strPatternId = strNew;
	Mark_Dirty();
	return true;
}

bool CBossDataState::Rename_Pickup(const std::string& strOld, const std::string& strNew)
{
	if (!Is_Loaded() || strNew.empty() || strOld == strNew)
		return false;
	Shared::BOSS_FILE& f = m_optBundle->tBossFile;
	if (std::any_of(f.vecPickups.begin(), f.vecPickups.end(), [&](const Shared::PICKUP_PRESET& p) { return p.strId == strNew; }))
		return false;

	for (Shared::PICKUP_PRESET& p : f.vecPickups)
		if (p.strId == strOld)
			p.strId = strNew;
	if (f.optPainGimmick && f.optPainGimmick->strOrbPresetId == strOld)
		f.optPainGimmick->strOrbPresetId = strNew;
	if (f.optTetherTrial)
	{
		if (f.optTetherTrial->strPillarPickup == strOld)	f.optTetherTrial->strPillarPickup = strNew;
		if (f.optTetherTrial->strShieldPickup == strOld)	f.optTetherTrial->strShieldPickup = strNew;
	}
	Mark_Dirty();
	return true;
}

size_t CBossDataState::Count_HazardRefs(const std::string& strId) const
{
	if (!Is_Loaded())
		return 0;
	// 세는 함수도 바꾸는 함수와 같은 방문을 쓰려고 복사본에서 센다 (바꾸지 않음)
	std::vector<Shared::PATTERN_DOC> vecDocs = m_optBundle->vecPatternDocs;
	size_t iCount = 0;
	for (Shared::PATTERN_DOC& tDoc : vecDocs)
	{
		For_EachTime(tDoc, [&](Shared::TIME_SPEC& tTime) { iCount += Rename_TimeRefs(tTime, strId, nullptr); });
		for (Shared::DOC_ACTION& tAction : tDoc.vecActions)
			For_EachPresetRef(tAction.data, [&](std::string& strRef) { if (strRef == strId) ++iCount; });
	}
	for (const Shared::BOSS_PATTERN_LOOK& tLook : m_optBundle->tBossFile.tLook.vecPatterns)
		if (tLook.strSyncHazard == strId)
			++iCount;
	return iCount;
}

size_t CBossDataState::Count_PatternRefs(const std::string& strId) const
{
	if (!Is_Loaded())
		return 0;
	const Shared::BOSS_FILE& f = m_optBundle->tBossFile;
	size_t iCount = 0;
	for (const Shared::PATTERN_ENTRY& tEntry : f.vecEntries)
		if (tEntry.strPatternID == strId)
			++iCount;
	for (const Shared::BOSS_PATTERN_LOOK& tLook : f.tLook.vecPatterns)
		if (tLook.strPatternId == strId)
			++iCount;
	return iCount;
}

std::vector<std::string> CBossDataState::Get_EffectIds() const
{
	std::vector<std::string> vecIds;
	if (Is_Loaded() && m_optBundle->optEffects)
		for (const Shared::EFFECT_DESC& tDesc : m_optBundle->optEffects->vecEffects)
			vecIds.push_back(tDesc.strId);
	return vecIds;
}

Shared::PATTERN_BUILD_CONTEXT CBossDataState::Get_BuildContext() const
{
	return Shared::PATTERN_BUILD_CONTEXT{ &m_optBundle->vecHazards, m_optBundle->optClips ? &*m_optBundle->optClips : nullptr };
}

void CBossDataState::Refresh_ClipNames()
{
	m_vecClipNames.clear();
	if (Is_Loaded() && m_optBundle->optClips)
		for (const auto& [strName, tTiming] : m_optBundle->optClips->Get_All())
			m_vecClipNames.push_back(strName);
	std::sort(m_vecClipNames.begin(), m_vecClipNames.end());
}
