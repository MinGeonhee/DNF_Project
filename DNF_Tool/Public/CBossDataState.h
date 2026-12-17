#pragma once

// [임시] SharedLib 헤더는 max 매크로와 충돌해 감싼다 (CBossSimState.h 와 같은 이유)
#pragma push_macro("max")
#undef max
#include "RoomFile.h"
#pragma pop_macro("max")

NS_BEGIN(Tool)

// Simulation 탭 "보스 데이터" 창의 상태 : 보스 데이터 파일 묶음을 편집·검사·저장한다 (Docs/FORMAT.md 6~10절).
//  - 방 파일(Data/Room/<보스>.room.json)에서 시작해 보스·장판·패턴·이펙트·클립 파일을 SharedLib Load_RoomBundle 로 읽는다 (맵은 읽지 않음)
//  - 고치는 파일 : 장판(hazard), 패턴(pattern), 보스(boss). 이펙트는 Effect 탭, 클립은 Animation 탭, 맵·스폰은 Map 탭이 고친다
//  - 저장 전에 서버·클라가 읽을 때와 같은 검사(Validate_RoomBundle + Build_BossData)를 하고, 실패하면 저장하지 않는다
//  - ID 를 바꾸면 그 ID 를 가리키는 곳(패턴 액션·시간 참조·보기·선택 항목)을 함께 바꾼다
class CBossDataState final
{
public:
	bool		Load(const path& tRoomPath);
	bool		Reload();									// 같은 방 파일을 다시 읽음 (편집 내용은 버림)
	bool		Reload_Effects();							// Effect 탭에서 이펙트 표를 고친 뒤 (편집 내용 유지)
	bool		Reload_Clips();								// Animation 탭에서 클립을 고친 뒤 (편집 내용 유지)
	bool		Save();

	bool		Is_Loaded() const					{ return m_optBundle.has_value(); }
	const Shared::ROOM_BUNDLE&	Get() const			{ return *m_optBundle; }
	// 고친 뒤 반드시 Mark_Dirty (검사 결과를 지운다)
	Shared::ROOM_BUNDLE&		Edit()				{ return *m_optBundle; }
	void		Mark_Dirty()						{ m_bDirty = true; m_optBuilt.reset(); m_strValidateError.clear(); m_bValidated = false; }
	bool		Is_Dirty() const					{ return m_bDirty; }
	const path&	Get_RoomPath() const				{ return m_tRoomPath; }

	// 서버·클라가 읽을 때와 같은 검사. 성공하면 실행용 보스 데이터를 만든다
	bool		Validate();
	bool		Is_Validated() const				{ return m_bValidated; }
	const std::string&	Get_ValidateError() const	{ return m_strValidateError; }
	const std::optional<Shared::BOSS_DATA>&	Get_Built() const	{ return m_optBuilt; }

	// 패턴 하나만 실행용으로 (미리보기·타임라인 창으로 보내기)
	std::optional<Shared::PATTERN_DATA>	Build_Pattern(size_t iIndex, std::string* pOutError) const;
	// 시간 참조 하나를 ms 로 (표시용)
	std::optional<int32_t>	Resolve_Time(const Shared::TIME_SPEC& tTime, std::string* pOutError) const;

	// ID 바꾸기 : 겹치면 실패. 가리키는 곳을 함께 바꾼다
	bool		Rename_Hazard(const std::string& strOld, const std::string& strNew);
	bool		Rename_Pattern(const std::string& strOld, const std::string& strNew);
	bool		Rename_Pickup(const std::string& strOld, const std::string& strNew);
	// 그 ID 를 가리키는 곳 수 (지우기 전에 알림)
	size_t		Count_HazardRefs(const std::string& strId) const;
	size_t		Count_PatternRefs(const std::string& strId) const;

	// 클립 이름 목록 (콤보용, 이름순)
	const std::vector<std::string>&	Get_ClipNames() const	{ return m_vecClipNames; }
	std::vector<std::string>		Get_EffectIds() const;

	const std::string&	Get_Message() const			{ return m_strMessage; }

private:
	Shared::PATTERN_BUILD_CONTEXT	Get_BuildContext() const;
	void		Refresh_ClipNames();

private:
	path								m_tRoomPath;
	std::optional<Shared::ROOM_BUNDLE>	m_optBundle;
	bool								m_bDirty{ false };
	bool								m_bValidated{ false };
	std::string							m_strValidateError;
	std::optional<Shared::BOSS_DATA>	m_optBuilt;
	std::vector<std::string>			m_vecClipNames;
	std::string							m_strMessage;		// 읽기·저장 결과 한 줄 (UTF-8)
};

NS_END
