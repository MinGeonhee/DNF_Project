#pragma once

// [AnimCore] 엔진을 모른다. 표준 라이브러리만 쓴다 (나중에 엔진으로 그대로 옮김).
// 클립 하나의 "펼친 결과": 재생기·트랙이 읽는 읽기 전용 데이터. 여러 재생기가 공유한다.
// 편집 원본(사용자가 쓴 블록 텍스트, 모르는 키 등)은 툴의 문서가 갖고, 바뀔 때마다 Build로 다시 만든다.

#include <cstdint>
#include <string>
#include <vector>

#include "CAnimFrameList.h"

namespace Tool
{
	class CAnimClip final
	{
	public:
		static constexpr int32_t	MIN_FRAME_MS = 1;
		static constexpr int32_t	MAX_FRAME_MS = 60000;
		static constexpr float		MIN_SPEED = 0.05f;
		static constexpr float		MAX_SPEED = 20.f;

	public:
		// 검증 후 만든다. 실패하면 false, pOutError에 이유를 넣고 *this는 바꾸지 않는다.
		// vecFrameMs는 펼친 프레임 수와 길이가 같아야 한다 (맞추는 건 Resize_FrameMs)
		bool						Build(const std::string& strName, const CAnimFrameList& tFrameList,
										const std::vector<int32_t>& vecFrameMs,
										bool bLoop, int32_t iLoopFrom, float fSpeed, std::string* pOutError = nullptr);

	public:
		const std::string&			Get_Name() const { return m_strName; }
		int32_t						Get_FrameCount() const { return static_cast<int32_t>(m_vecSpriteIndex.size()); }

		// i = 펼친 목록 안의 순서 (이벤트의 frame과 같은 기준)
		int32_t						Get_SpriteIndex(int32_t i) const { return m_vecSpriteIndex[static_cast<size_t>(i)]; }
		int32_t						Get_FrameMs(int32_t i) const { return m_vecFrameMs[static_cast<size_t>(i)]; }
		int32_t						Get_FrameStartMs(int32_t i) const { return m_vecFrameStartMs[static_cast<size_t>(i)]; }

		// 배속을 적용하지 않은 데이터 시간 (트랙 눈금 기준)
		int32_t						Get_TotalMs() const { return m_iTotalMs; }
		// 실제 재생 시간(초) = 데이터 시간 ÷ 배속
		float						Get_PlaySeconds() const { return static_cast<float>(m_iTotalMs) * 0.001f / m_fSpeed; }

		// 데이터 시간 iMs가 몇 번째 프레임인지 (이진 탐색). 범위 밖은 처음/끝으로 붙인다
		int32_t						Find_FrameAtMs(int32_t iMs) const;

		bool						Is_Loop() const { return m_bLoop; }
		int32_t						Get_LoopFrom() const { return m_iLoopFrom; }
		float						Get_Speed() const { return m_fSpeed; }

		const std::vector<int32_t>&	Get_SpriteIndices() const { return m_vecSpriteIndex; }
		const std::vector<int32_t>&	Get_FrameMsList() const { return m_vecFrameMs; }

	public:
		// ===== 편집 도우미 (데이터를 바꾸는 연산. 문서가 Undo와 함께 호출한다) =====

		// 프레임 목록이 바뀌어 개수가 달라졌을 때 ms 배열 길이를 맞춘다.
		// 앞에서부터 순서대로 유지하고, 늘어난 칸은 마지막 값(없으면 iDefaultMs)으로 채운다
		static std::vector<int32_t>	Resize_FrameMs(const std::vector<int32_t>& vecFrameMs, int32_t iNewCount, int32_t iDefaultMs);

		// 구간별 재생 속도: [iFrom, iTo] 구간 프레임의 ms를 fSpeed배 빠르게 바꾼다 (ms ÷ fSpeed, 반올림, 최소 1ms).
		// 속도 값 자체는 저장하지 않는다 (ANIM_TOOL.md 3절). 반올림 때문에 ×2 후 ×0.5가 원래 값과 1ms 다를 수 있다 → 되돌리기는 Undo로
		static bool					Apply_SegmentSpeed(std::vector<int32_t>& vecFrameMs, int32_t iFrom, int32_t iTo, float fSpeed);

		// [iFrom, iTo] 구간 프레임의 ms를 모두 iMs로 맞춘다
		static bool					Set_SegmentMs(std::vector<int32_t>& vecFrameMs, int32_t iFrom, int32_t iTo, int32_t iMs);

	private:
		std::string					m_strName;
		std::vector<int32_t>		m_vecSpriteIndex;	// 펼친 스프라이트 번호
		std::vector<int32_t>		m_vecFrameMs;		// 프레임별 길이 (시간의 유일한 원천)
		std::vector<int32_t>		m_vecFrameStartMs;	// 프레임별 시작 시각 (누적, Find_FrameAtMs용)
		int32_t						m_iTotalMs{ 0 };
		bool						m_bLoop{ false };
		int32_t						m_iLoopFrom{ 0 };	// 반복할 때 돌아갈 프레임 (도입부 + 반복부)
		float						m_fSpeed{ 1.f };	// 클립 재생 배율
	};
}
