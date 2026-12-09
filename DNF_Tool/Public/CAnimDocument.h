#pragma once

// 애니메이션 툴의 문서: 편집 원본(사용자가 쓴 그대로)을 들고, 바뀔 때마다 AnimCore 클립(CAnimClip)을 다시 만든다.
// 수정은 이 클래스의 메서드로만 한다 (패널이 원본을 직접 바꾸지 않는다, TOOL.md 3절). 모든 수정은 Undo 기록을 거친다.
// 파일 형식(anim.json)은 모른다. 형식은 기획에 따라 바뀔 수 있어 읽기/쓰기는 별도 직렬화 파일이 맡는다 (6단계).

#include <functional>
#include <string>
#include <vector>

#include "CAnimClip.h"
#include "CEditHistory.h"

NS_BEGIN(Tool)

// 클립 하나의 편집 원본. 프레임 나열은 사용자가 쓴 텍스트 그대로 보존한다 (ANIM_TOOL.md 3-1절)
struct ANIM_CLIP_SOURCE
{
	std::string					strName;
	std::string					strFrameText;		// "0,1,2,7,12,210~216"
	std::vector<int32_t>		vecFrameMs;			// 마지막으로 성공한 나열의 프레임 수와 같은 길이
	bool						bLoop{ false };
	int32_t						iLoopFrom{ 0 };
	float						fSpeed{ 1.f };
	std::vector<ANIM_EVENT>		vecEvents;
};

// Undo 단위 = 문서 전체 원본 (클립 추가·삭제·이름 변경도 같은 방식으로 되돌린다)
struct ANIM_DOCUMENT_DATA
{
	std::vector<ANIM_CLIP_SOURCE>	vecClips;
};

class CAnimDocument final
{
public:
	static constexpr int32_t	DEFAULT_FRAME_MS = 100;

public:
	// ===== 조회 =====
	int32_t						Get_ClipCount() const { return static_cast<int32_t>(m_tData.vecClips.size()); }
	const ANIM_CLIP_SOURCE&		Get_Source(int32_t iClip) const { return m_tData.vecClips[static_cast<size_t>(iClip)]; }
	// 만든 클립. 원본에 오류가 있으면(나열 오류, 이벤트 범위 등) nullptr
	const CAnimClip*			Get_Clip(int32_t iClip) const;
	// 원본 오류 메시지. 없으면 빈 문자열
	const std::string&			Get_BuildError(int32_t iClip) const { return m_vecBuilds[static_cast<size_t>(iClip)].strError; }
	bool						Is_ValidIndex(int32_t iClip) const { return iClip >= 0 && iClip < Get_ClipCount(); }
	int32_t						Find_Clip(const std::string& strName) const;

	// 문서가 바뀔 때마다 1씩 오른다. 재생기·입력칸이 "다시 읽어야 하는지" 판단할 때 쓴다
	// (클립 주소는 추가·삭제·Undo 때 바뀔 수 있어 들고 있지 말고 이 값이 바뀌면 다시 받는다)
	uint32_t					Get_Revision() const { return m_iRevision; }

public:
	// ===== 클립 목록 수정 =====
	// 새 클립을 끝에 추가하고 번호를 돌려준다. 이름이 겹치면 뒤에 _1, _2를 붙인다
	int32_t						Add_Clip(const std::string& strName);
	int32_t						Duplicate_Clip(int32_t iClip);
	bool						Remove_Clip(int32_t iClip);
	// 이름이 비었거나 다른 클립과 겹치면 false
	bool						Rename_Clip(int32_t iClip, const std::string& strName, std::string* pOutError = nullptr);

	// ===== 클립 내용 수정 (strMergeKey: 같은 키의 연속 수정은 Undo 한 단계로 합친다) =====
	// 나열 텍스트를 바꾼다. 텍스트는 오류가 있어도 저장한다(입력 중인 모양 보존).
	// 해석에 성공하면 ms 개수를 새 프레임 수에 맞추고(늘어난 칸은 마지막 값), 반복 시작이 범위를 넘으면 끝으로 붙인다
	void						Set_FrameText(int32_t iClip, const std::string& strText, const std::string& strMergeKey = std::string());
	void						Set_Loop(int32_t iClip, bool bLoop);
	void						Set_LoopFrom(int32_t iClip, int32_t iLoopFrom, const std::string& strMergeKey = std::string());
	void						Set_Speed(int32_t iClip, float fSpeed, const std::string& strMergeKey = std::string());
	void						Set_FrameMs(int32_t iClip, int32_t iFrame, int32_t iMs, const std::string& strMergeKey = std::string());
	// [iFrom, iTo] 구간 프레임 ms를 모두 iMs로 (전체 = 0 ~ 프레임 수 - 1)
	void						Set_SegmentMs(int32_t iClip, int32_t iFrom, int32_t iTo, int32_t iMs);
	// [iFrom, iTo] 구간을 fSpeed배 빠르게 (ms ÷ fSpeed, 반올림). 속도 값은 저장하지 않는다 (ANIM_TOOL.md 3절)
	void						Apply_SegmentSpeed(int32_t iClip, int32_t iFrom, int32_t iTo, float fSpeed);

	// ===== 이벤트 수정 =====
	// 종류 표의 기본값으로 새 이벤트를 iFrame에 추가하고 번호를 돌려준다. 실패하면 -1
	int32_t						Add_Event(int32_t iClip, const std::string& strType, int32_t iFrame);
	bool						Remove_Event(int32_t iClip, int32_t iEvent);
	// 위치·길이를 바꾼다 (트랙 드래그). 프레임 범위 안으로 붙이고, 시작 마커형(INSTANT)은 길이 1로 고정한다
	void						Set_EventSpan(int32_t iClip, int32_t iEvent, int32_t iFrame, int32_t iLength, const std::string& strMergeKey = std::string());
	void						Set_EventName(int32_t iClip, int32_t iEvent, const std::string& strName, const std::string& strMergeKey = std::string());
	// 파라미터 값. 종류 표에 있는 키면 스키마대로 맞춘다 (범위, INTEGER는 반올림, BOOL은 0/1)
	void						Set_EventNum(int32_t iClip, int32_t iEvent, const std::string& strKey, float fValue, const std::string& strMergeKey = std::string());
	void						Set_EventStr(int32_t iClip, int32_t iEvent, const std::string& strKey, const std::string& strValue, const std::string& strMergeKey = std::string());

	// 새 편집 기능은 이 함수로 만든다: 원본을 바꾸는 함수를 넘기면 Undo 기록·클립 재생성을 대신 한다.
	// fnModify가 false를 돌려주면 바뀐 것이 없다고 보고 기록하지 않는다
	void						Modify_Clip(int32_t iClip, const std::string& strLabel,
									const std::function<bool(ANIM_CLIP_SOURCE&)>& fnModify, const std::string& strMergeKey = std::string());

public:
	// ===== 되돌리기 =====
	bool						Undo();
	bool						Redo();
	bool						Can_Undo() const { return m_tHistory.Can_Undo(); }
	bool						Can_Redo() const { return m_tHistory.Can_Redo(); }
	std::string					Get_UndoLabel() const { return m_tHistory.Get_UndoLabel(); }
	std::string					Get_RedoLabel() const { return m_tHistory.Get_RedoLabel(); }
	// 드래그·타이핑이 끝났을 때 호출 (다음 수정은 새 Undo 단계)
	void						End_Merge() { m_tHistory.End_Merge(); }
	bool						Is_Dirty() const { return m_tHistory.Is_Dirty(); }

private:
	struct CLIP_BUILD
	{
		CAnimClip				tClip;
		bool					bValid{ false };
		std::string				strError;
	};

private:
	// 문서 전체를 바꾸는 공통 경로: 전 상태를 저장 → 적용 → 기록 → 재생성
	void						Commit(const std::string& strLabel, const ANIM_DOCUMENT_DATA& tBefore, const std::string& strMergeKey);
	void						Rebuild_Clip(int32_t iClip);
	void						Rebuild_All();
	std::string					Make_UniqueName(const std::string& strBase) const;

private:
	ANIM_DOCUMENT_DATA					m_tData;
	std::vector<CLIP_BUILD>				m_vecBuilds;		// m_tData.vecClips와 같은 순서·길이
	CEditHistory<ANIM_DOCUMENT_DATA>	m_tHistory;
	uint32_t							m_iRevision{ 0 };
};

NS_END
