#pragma once

// [AnimCore] 엔진을 모른다. 표준 라이브러리만 쓴다 (나중에 엔진으로 그대로 옮김).
// 스프라이트 번호 나열을 다룬다: "0,1,2,7,12,210~216" 같은 텍스트 ↔ 블록 목록 ↔ 펼친 번호 목록.

#include <cstdint>
#include <string>
#include <vector>

namespace Tool
{
	// 블록 하나: 단일 번호 또는 범위. 사용자가 쓴 모양을 그대로 보존하기 위해 종류를 따로 둔다
	// ("5"와 "5~5"는 펼치면 같지만 다시 텍스트로 만들 때 쓴 대로 돌려준다)
	struct ANIM_FRAME_BLOCK
	{
		enum class TYPE : uint8_t { SINGLE, RANGE };

		TYPE		eType{ TYPE::SINGLE };
		int32_t		iStart{ 0 };	// SINGLE이면 번호, RANGE면 시작
		int32_t		iEnd{ 0 };		// RANGE의 끝 (시작보다 작으면 역순). SINGLE이면 iStart와 같다

		// 이 블록을 펼친 번호 개수
		int32_t		Get_Count() const { return (iEnd >= iStart ? iEnd - iStart : iStart - iEnd) + 1; }
	};

	class CAnimFrameList final
	{
	public:
		static constexpr int32_t MAX_SPRITE_INDEX = 99999;	// 번호 상한 (오타로 큰 수가 들어오는 것 방지)
		static constexpr int32_t MAX_FRAME_COUNT = 4096;	// 펼친 목록 길이 상한 ("0~99999" 같은 실수 방지)

	public:
		// 텍스트를 읽어 블록 목록을 만든다. 실패하면 false, pOutError에 사람이 읽을 이유를 넣고 *this는 바꾸지 않는다.
		// 문법: 항목은 쉼표/공백으로 구분, 항목은 "n" 또는 "a~b"/"a-b" (공백 허용: "210 ~ 216")
		bool						Parse(const std::string& strText, std::string* pOutError = nullptr);

		// 블록 목록을 텍스트로 만든다. 단일은 "n", 범위는 "a~b", 구분은 ", "
		std::string					To_Text() const;

		// 펼친 스프라이트 번호 목록 (재생 순서 그대로)
		std::vector<int32_t>		Expand() const;
		int32_t						Get_FrameCount() const;

		// 블록 i가 펼친 목록에서 몇 번째부터 시작하는지 (트랙의 블록 줄 표시용)
		int32_t						Get_BlockStartIndex(size_t iBlock) const;

		const std::vector<ANIM_FRAME_BLOCK>&	Get_Blocks() const { return m_vecBlocks; }
		bool						Is_Empty() const { return m_vecBlocks.empty(); }

		// 파일에서 읽은 블록으로 바로 만든다 (검증 포함). 저장 형식(sequence) 변환은 문서 쪽에서 한다
		bool						Set_Blocks(const std::vector<ANIM_FRAME_BLOCK>& vecBlocks, std::string* pOutError = nullptr);

	private:
		std::vector<ANIM_FRAME_BLOCK>	m_vecBlocks;
	};
}
