#pragma once

// 애니메이션 툴의 문서: 편집 원본(Clip 목록 + Action 목록)을 들고, 바뀔 때마다 재생용 클립(CAnimClip)을 다시 만든다.
// Clip = 프레임 나열, Action = 재생 방법(칸별 시간, 배속, 이벤트). 둘은 따로 저장하고 재생할 때 합친다 (Work/tool-action.md)
// 수정은 이 클래스의 메서드로만 한다 (패널이 원본을 직접 바꾸지 않는다, TOOL.md 3절). 모든 수정은 Undo 기록을 거친다.
// 파일 형식은 모른다. 읽기, 쓰기는 엔진 CClipFile, CActionFile이 맡는다 (FORMAT.md 4, 5절).

#include <functional>
#include <string>
#include <vector>

#include "CAnimClip.h"
#include "CEditHistory.h"

NS_BEGIN(Tool)

// Clip 원본: "무엇을 보여 줄지". 프레임 나열은 사용자가 쓴 텍스트 그대로 보존한다 (ANIM_TOOL.md 3-1절)
struct ANIM_CLIP_SOURCE
{
	std::string					strName;
	std::string					strFrameText;		// "0,1,2,7,12,210~216"
	int32_t						iFrameCount{ 1 };	// 마지막으로 성공한 나열의 칸 수 (입력 중 오류여도 트랙을 이 길이로 그린다)
	bool						bLoop{ false };
	int32_t						iLoopFrom{ 0 };
	int32_t						iFrameMs{ 100 };	// Action 없이 재생할 때 한 칸의 시간
};

// Action 원본: "어떻게 재생할지". Clip을 소유하지도 가리키지도 않는다 (짝은 쓰는 쪽이 정한다, Work/tool-action.md)
struct ANIM_ACTION_SOURCE
{
	std::string					strName;
	// 칸별 시간. 길이 = 이 Action이 기준으로 삼은 칸 수. 비어 있으면 칸 수와 무관한 Action(배속만)이라 어느 Clip에나 붙는다
	std::vector<int32_t>		vecFrameMs;
	float						fSpeed{ 1.f };
	std::vector<ANIM_EVENT>		vecEvents;			// frame은 칸 순서. 칸별 시간이 있어야 넣을 수 있다
	// [편집기 전용] 이 Action이 딸린 Clip 이름. 툴에서는 Action을 Clip에 딸린 것처럼 다룬다 (Clip을 고르면 그 Clip의 Action만 보이고,
	// 칸 수를 따라가고, 같이 복제, 삭제된다). 엔진에서는 Action이 Clip을 모른다: 짝은 쓰는 쪽(스킬, State)이 정한다
	std::string					strPreviewClip;

	int32_t						Get_Steps() const { return static_cast<int32_t>(vecFrameMs.size()); }
};

// 재생 한 건의 원본 = Clip 하나, 또는 Clip + Action 짝을 합친 값. 트랙, 인스펙터는 이것만 본다 (Clip인지 Action인지 모른다)
struct ANIM_PLAY_SOURCE
{
	std::string					strName;
	std::vector<int32_t>		vecFrameMs;
	bool						bLoop{ false };
	int32_t						iLoopFrom{ 0 };
	std::vector<ANIM_EVENT>		vecEvents;
};

// 합친 결과. 짝이 안 맞거나 원본에 오류가 있으면 Get_Clip()이 nullptr, strError에 이유
struct ANIM_PLAY
{
	ANIM_PLAY_SOURCE			tSource;
	CAnimClip					tClip;
	bool						bValid{ false };
	std::string					strError;

	const CAnimClip*			Get_Clip() const { return bValid ? &tClip : nullptr; }
};

// Undo 단위 = 문서 전체 원본 (추가, 삭제, 이름 변경도 같은 방식으로 되돌린다)
struct ANIM_DOCUMENT_DATA
{
	std::vector<ANIM_CLIP_SOURCE>	vecClips;
	std::vector<ANIM_ACTION_SOURCE>	vecActions;
};

class CAnimDocument final
{
public:
	static constexpr int32_t	DEFAULT_FRAME_MS = 100;

public:
	// ===== 조회 =====
	int32_t						Get_ClipCount() const { return static_cast<int32_t>(m_tData.vecClips.size()); }
	int32_t						Get_ActionCount() const { return static_cast<int32_t>(m_tData.vecActions.size()); }
	bool						Is_ValidClip(int32_t iClip) const { return iClip >= 0 && iClip < Get_ClipCount(); }
	bool						Is_ValidAction(int32_t iAction) const { return iAction >= 0 && iAction < Get_ActionCount(); }
	const ANIM_CLIP_SOURCE&		Get_ClipSource(int32_t iClip) const { return m_tData.vecClips[static_cast<size_t>(iClip)]; }
	const ANIM_ACTION_SOURCE&	Get_ActionSource(int32_t iAction) const { return m_tData.vecActions[static_cast<size_t>(iAction)]; }
	int32_t						Find_Clip(const std::string& strName) const;
	int32_t						Find_Action(const std::string& strName) const;

	// 재생할 결과. Clip만(기본 속도), 또는 Action + 그 Action의 미리보기 Clip.
	// 문서를 고치면 주소가 바뀐다: 들고 있지 말고 Get_Revision이 바뀌면 다시 받는다
	const ANIM_PLAY&			Get_ClipPlay(int32_t iClip) const { return m_vecClipPlays[static_cast<size_t>(iClip)]; }
	const ANIM_PLAY&			Get_ActionPlay(int32_t iAction) const { return m_vecActionPlays[static_cast<size_t>(iAction)]; }

	// 문서가 바뀔 때마다 1씩 오른다. 재생기, 입력칸이 "다시 읽어야 하는지" 판단할 때 쓴다
	uint32_t					Get_Revision() const { return m_iRevision; }

public:
	// ===== Clip 수정 (strMergeKey: 같은 키의 연속 수정은 Undo 한 단계로 합친다) =====
	// 새 Clip을 끝에 추가하고 번호를 돌려준다. 이름이 겹치면 뒤에 _1, _2를 붙인다
	int32_t						Add_Clip(const std::string& strName);
	// 복제, 삭제는 그 Clip에 딸린 Action도 같이 한다
	int32_t						Duplicate_Clip(int32_t iClip);
	bool						Remove_Clip(int32_t iClip);
	// 이름이 비었거나 다른 Clip과 겹치면 false. 딸린 Action이 가리키는 Clip 이름과, Action 이름 앞의 Clip 이름도 같이 바꾼다
	// (파일에서는 Action 이름의 앞부분으로 딸린 Clip을 찾는다)
	bool						Rename_Clip(int32_t iClip, const std::string& strName, std::string* pOutError = nullptr);
	// 나열 텍스트를 바꾼다. 텍스트는 오류가 있어도 저장한다(입력 중인 모양 보존).
	// 해석에 성공하면 칸 수를 새로 적고, 반복 시작이 범위를 넘으면 끝으로 붙이고, 이 Clip에 딸린 Action의 칸별 시간 길이도 맞춘다
	void						Set_FrameText(int32_t iClip, const std::string& strText, const std::string& strMergeKey = std::string());
	void						Set_Loop(int32_t iClip, bool bLoop);
	void						Set_LoopFrom(int32_t iClip, int32_t iLoopFrom, const std::string& strMergeKey = std::string());
	void						Set_ClipFrameMs(int32_t iClip, int32_t iMs, const std::string& strMergeKey = std::string());

	// ===== Action 수정 =====
	// iFromClip에 딸린 Action을 만든다: 그 Clip의 칸 수, 칸 시간으로 채운다. 없으면(-1) 어디에도 딸리지 않은 빈 Action
	int32_t						Add_Action(const std::string& strName, int32_t iFromClip);
	int32_t						Duplicate_Action(int32_t iAction);
	bool						Remove_Action(int32_t iAction);
	bool						Rename_Action(int32_t iAction, const std::string& strName, std::string* pOutError = nullptr);
	void						Set_PreviewClip(int32_t iAction, const std::string& strClipName);
	// 기준 칸 수를 바꾼다 (0 = 칸별 시간을 지워 칸 수와 무관하게). 앞에서부터 유지하고 늘어난 칸은 마지막 값. 이벤트는 지우지 않는다
	void						Set_Steps(int32_t iAction, int32_t iSteps);
	void						Set_Speed(int32_t iAction, float fSpeed, const std::string& strMergeKey = std::string());
	void						Set_FrameMs(int32_t iAction, int32_t iFrame, int32_t iMs, const std::string& strMergeKey = std::string());
	// [iFrom, iTo] 구간 칸의 ms를 모두 iMs로 (전체 = 0 ~ 칸 수 - 1)
	void						Set_SegmentMs(int32_t iAction, int32_t iFrom, int32_t iTo, int32_t iMs);
	// [iFrom, iTo] 구간을 fSpeed배 빠르게 (ms ÷ fSpeed, 반올림). 속도 값은 저장하지 않는다 (ANIM_TOOL.md 3절)
	void						Apply_SegmentSpeed(int32_t iAction, int32_t iFrom, int32_t iTo, float fSpeed);

	// ===== Action의 이벤트 수정 =====
	// 종류 표의 기본값으로 새 이벤트를 iFrame에 추가하고 번호를 돌려준다. 실패하면 -1 (칸별 시간이 없는 Action 포함)
	int32_t						Add_Event(int32_t iAction, const std::string& strType, int32_t iFrame);
	bool						Remove_Event(int32_t iAction, int32_t iEvent);
	// 위치, 길이를 바꾼다 (트랙 드래그). 칸 범위 안으로 붙이고, 시작 마커형(INSTANT)은 길이 1로 고정한다
	void						Set_EventSpan(int32_t iAction, int32_t iEvent, int32_t iFrame, int32_t iLength, const std::string& strMergeKey = std::string());
	void						Set_EventName(int32_t iAction, int32_t iEvent, const std::string& strName, const std::string& strMergeKey = std::string());
	// 파라미터 값. 종류 표에 있는 키면 스키마대로 맞춘다 (범위, INTEGER는 반올림, BOOL은 0/1)
	void						Set_EventNum(int32_t iAction, int32_t iEvent, const std::string& strKey, float fValue, const std::string& strMergeKey = std::string());
	void						Set_EventStr(int32_t iAction, int32_t iEvent, const std::string& strKey, const std::string& strValue, const std::string& strMergeKey = std::string());

	// 새 편집 기능은 이 함수로 만든다: 원본을 바꾸는 함수를 넘기면 Undo 기록, 재생성을 대신 한다.
	// fnModify가 false를 돌려주면 바뀐 것이 없다고 보고 기록하지 않는다
	void						Modify_Clip(int32_t iClip, const std::string& strLabel,
									const std::function<bool(ANIM_CLIP_SOURCE&)>& fnModify, const std::string& strMergeKey = std::string());
	void						Modify_Action(int32_t iAction, const std::string& strLabel,
									const std::function<bool(ANIM_ACTION_SOURCE&)>& fnModify, const std::string& strMergeKey = std::string());

public:
	// ===== 되돌리기 =====
	bool						Undo();
	bool						Redo();
	bool						Can_Undo() const { return m_tHistory.Can_Undo(); }
	bool						Can_Redo() const { return m_tHistory.Can_Redo(); }
	std::string					Get_UndoLabel() const { return m_tHistory.Get_UndoLabel(); }
	std::string					Get_RedoLabel() const { return m_tHistory.Get_RedoLabel(); }
	// 드래그, 타이핑이 끝났을 때 호출 (다음 수정은 새 Undo 단계)
	void						End_Merge() { m_tHistory.End_Merge(); }
	bool						Is_Dirty() const { return m_tHistory.Is_Dirty(); }

public:
	// ===== 파일 (형식은 모른다. 읽기, 쓰기는 엔진 CClipFile, CActionFile, 값 변환은 CAnimTool) =====
	const ANIM_DOCUMENT_DATA&	Get_Data() const { return m_tData; }
	// 파일에서 읽은 내용으로 통째로 바꾼다. Undo 기록은 비우고 "저장된 상태"로 본다
	void						Reset_Data(ANIM_DOCUMENT_DATA tData);
	void						Mark_Saved() { m_tHistory.Mark_Saved(); }

private:
	// 문서 전체를 바꾸는 공통 경로: 기록 → 재생성
	void						Commit(const std::string& strLabel, const ANIM_DOCUMENT_DATA& tBefore, const std::string& strMergeKey);
	void						Rebuild_All();
	// pAction이 없으면 Clip만, pClip이 없으면 "미리보기 Clip 없음" 오류
	static void					Build_Play(ANIM_PLAY& tOut, const ANIM_CLIP_SOURCE* pClip, const ANIM_ACTION_SOURCE* pAction);

private:
	ANIM_DOCUMENT_DATA					m_tData;
	std::vector<ANIM_PLAY>				m_vecClipPlays;		// m_tData.vecClips와 같은 순서, 길이
	std::vector<ANIM_PLAY>				m_vecActionPlays;	// m_tData.vecActions와 같은 순서, 길이
	CEditHistory<ANIM_DOCUMENT_DATA>	m_tHistory;
	uint32_t							m_iRevision{ 0 };
};

NS_END
