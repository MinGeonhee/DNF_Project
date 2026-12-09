#pragma once

// 되돌리기(Undo/Redo). 모든 툴이 같이 쓴다 (TOOL.md 3절).
// 방식: 수정 전후의 문서 데이터(T)를 통째로 저장한다.
//  - 수정 종류마다 되돌리기 명령을 만들지 않아도 된다 → 편집 기능·데이터 형식이 바뀌어도 이 클래스는 그대로.
//  - T는 복사 가능한 값 타입이어야 한다. 툴 문서는 작아서(클립 수십 개) 통째 복사해도 부담이 없다.
// 드래그·타이핑처럼 연속으로 들어오는 수정은 같은 병합 키로 Push해 한 단계로 합치고, 입력이 끝나면 End_Merge를 부른다.

#include <cstdint>
#include <string>
#include <vector>

NS_BEGIN(Tool)

template<typename T>
class CEditHistory final
{
public:
	static constexpr size_t		MAX_ENTRIES = 200;	// 넘으면 가장 오래된 단계부터 버린다

public:
	// 수정 한 단계를 기록한다. 되돌린 뒤 새 수정이 들어오면 다시 실행 목록은 버린다.
	// strMergeKey가 비어 있지 않고 직전 단계와 같으며 병합이 열려 있으면, 직전 단계의 "후" 값만 바꾼다
	void					Push(const std::string& strLabel, const T& tBefore, const T& tAfter, const std::string& strMergeKey = std::string())
	{
		m_vecEntries.resize(m_iCursor);	// 다시 실행 목록 버림
		if (m_iSavedCursor > m_iCursor)
			m_iSavedCursor = INVALID_CURSOR;	// 저장 시점이 버려진 쪽에 있었다

		if (m_bMergeOpen && !strMergeKey.empty() && !m_vecEntries.empty() && m_vecEntries.back().strMergeKey == strMergeKey)
		{
			m_vecEntries.back().tAfter = tAfter;
			if (m_iSavedCursor == m_iCursor)
				m_iSavedCursor = INVALID_CURSOR;	// 저장 시점 이후로 바뀌었다
			return;
		}

		m_vecEntries.push_back(ENTRY{ strLabel, tBefore, tAfter, strMergeKey });
		if (m_vecEntries.size() > MAX_ENTRIES)
		{
			m_vecEntries.erase(m_vecEntries.begin());
			if (INVALID_CURSOR != m_iSavedCursor)
				m_iSavedCursor = (0 == m_iSavedCursor) ? INVALID_CURSOR : m_iSavedCursor - 1;
		}
		m_iCursor = m_vecEntries.size();
		m_bMergeOpen = !strMergeKey.empty();
	}

	// 연속 입력이 끝났다 (ImGui::IsItemDeactivated 등). 다음 Push는 새 단계가 된다
	void					End_Merge() { m_bMergeOpen = false; }

	// 되돌린 결과를 tOut에 넣는다. 되돌릴 게 없으면 false
	bool					Undo(T& tOut)
	{
		if (!Can_Undo())
			return false;
		m_bMergeOpen = false;
		--m_iCursor;
		tOut = m_vecEntries[m_iCursor].tBefore;
		return true;
	}

	bool					Redo(T& tOut)
	{
		if (!Can_Redo())
			return false;
		m_bMergeOpen = false;
		tOut = m_vecEntries[m_iCursor].tAfter;
		++m_iCursor;
		return true;
	}

	bool					Can_Undo() const { return m_iCursor > 0; }
	bool					Can_Redo() const { return m_iCursor < m_vecEntries.size(); }
	// 메뉴 표시용 ("실행 취소: 프레임 나열")
	std::string				Get_UndoLabel() const { return Can_Undo() ? m_vecEntries[m_iCursor - 1].strLabel : std::string(); }
	std::string				Get_RedoLabel() const { return Can_Redo() ? m_vecEntries[m_iCursor].strLabel : std::string(); }

	// 저장 시점 표시. 지금 상태가 저장 시점과 다른지로 "저장 안 됨"을 판단한다
	void					Mark_Saved() { m_iSavedCursor = m_iCursor; m_bMergeOpen = false; }
	bool					Is_Dirty() const { return m_iSavedCursor != m_iCursor; }

	void					Clear()
	{
		m_vecEntries.clear();
		m_iCursor = 0;
		m_iSavedCursor = 0;
		m_bMergeOpen = false;
	}

private:
	struct ENTRY
	{
		std::string			strLabel;
		T					tBefore;
		T					tAfter;
		std::string			strMergeKey;
	};

	static constexpr size_t	INVALID_CURSOR = static_cast<size_t>(-1);	// 저장 시점이 기록 밖으로 사라짐

private:
	std::vector<ENTRY>		m_vecEntries;
	size_t					m_iCursor{ 0 };			// 다음 Redo할 단계 = 지금까지 적용된 단계 수
	size_t					m_iSavedCursor{ 0 };	// 저장 시점의 커서
	bool					m_bMergeOpen{ false };
};

NS_END
