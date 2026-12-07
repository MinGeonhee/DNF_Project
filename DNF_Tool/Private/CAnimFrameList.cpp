#include "pch.h"
#include "CAnimFrameList.h"

using namespace Tool;

namespace
{
	bool Is_Space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
	bool Is_Separator(char c) { return c == ',' || Is_Space(c); }
	bool Is_Digit(char c) { return c >= '0' && c <= '9'; }
	bool Is_RangeMark(char c) { return c == '~' || c == '-'; }

	void Skip_Spaces(const std::string& strText, size_t& iPos)
	{
		while (iPos < strText.size() && Is_Space(strText[iPos]))
			++iPos;
	}

	enum class READ_RESULT { OK, NO_DIGIT, TOO_LARGE };

	// iPos에서 0 이상의 정수를 읽는다. 성공하면 iPos는 숫자 다음 칸
	READ_RESULT Read_Number(const std::string& strText, size_t& iPos, int32_t& iOut)
	{
		if (iPos >= strText.size() || !Is_Digit(strText[iPos]))
			return READ_RESULT::NO_DIGIT;

		int64_t iValue = 0;
		while (iPos < strText.size() && Is_Digit(strText[iPos]))
		{
			iValue = iValue * 10 + (strText[iPos] - '0');
			if (iValue > CAnimFrameList::MAX_SPRITE_INDEX)
				return READ_RESULT::TOO_LARGE;
			++iPos;
		}

		iOut = static_cast<int32_t>(iValue);
		return READ_RESULT::OK;
	}

	// 오류 메시지에 보여 줄 항목 텍스트: iBegin부터 다음 쉼표 전까지 (공백 정리)
	std::string Get_ItemText(const std::string& strText, size_t iBegin)
	{
		size_t iEnd = strText.find(',', iBegin);
		if (iEnd == std::string::npos)
			iEnd = strText.size();

		while (iEnd > iBegin && Is_Space(strText[iEnd - 1]))
			--iEnd;

		return strText.substr(iBegin, iEnd - iBegin);
	}

	std::string Make_ItemError(int32_t iItem, const std::string& strItem, const char* pReason)
	{
		return std::to_string(iItem) + "번째 항목 '" + strItem + "': " + pReason;
	}

	void Set_Error(std::string* pOutError, const std::string& strError)
	{
		if (nullptr != pOutError)
			*pOutError = strError;
	}
}

bool CAnimFrameList::Parse(const std::string& strText, std::string* pOutError)
{
	std::vector<ANIM_FRAME_BLOCK> vecBlocks;
	int64_t iTotalCount = 0;
	int32_t iItem = 0;
	size_t iPos = 0;

	while (true)
	{
		// 항목 사이의 쉼표·공백은 몇 개든 건너뛴다 ("0,,1" "0 , 1" 모두 허용)
		while (iPos < strText.size() && Is_Separator(strText[iPos]))
			++iPos;
		if (iPos >= strText.size())
			break;

		++iItem;
		const size_t iItemBegin = iPos;

		ANIM_FRAME_BLOCK tBlock{};
		int32_t iFirst = 0;

		READ_RESULT eResult = Read_Number(strText, iPos, iFirst);
		if (READ_RESULT::NO_DIGIT == eResult)
		{
			Set_Error(pOutError, Make_ItemError(iItem, Get_ItemText(strText, iItemBegin), "숫자로 시작해야 합니다"));
			return false;
		}
		if (READ_RESULT::TOO_LARGE == eResult)
		{
			Set_Error(pOutError, Make_ItemError(iItem, Get_ItemText(strText, iItemBegin), "번호가 너무 큽니다 (최대 99999)"));
			return false;
		}

		// 범위 기호가 있는지 본다. 기호 앞뒤 공백 허용 ("210 ~ 216")
		const size_t iAfterFirst = iPos;
		Skip_Spaces(strText, iPos);

		if (iPos < strText.size() && Is_RangeMark(strText[iPos]))
		{
			++iPos;
			Skip_Spaces(strText, iPos);

			int32_t iLast = 0;
			eResult = Read_Number(strText, iPos, iLast);
			if (READ_RESULT::NO_DIGIT == eResult)
			{
				Set_Error(pOutError, Make_ItemError(iItem, Get_ItemText(strText, iItemBegin), "범위의 끝 번호가 없습니다"));
				return false;
			}
			if (READ_RESULT::TOO_LARGE == eResult)
			{
				Set_Error(pOutError, Make_ItemError(iItem, Get_ItemText(strText, iItemBegin), "번호가 너무 큽니다 (최대 99999)"));
				return false;
			}

			tBlock.eType = ANIM_FRAME_BLOCK::TYPE::RANGE;
			tBlock.iStart = iFirst;
			tBlock.iEnd = iLast;
		}
		else
		{
			// 범위가 아니면 숫자 바로 뒤로 되돌린다 (뒤의 공백은 다음 항목 구분자)
			iPos = iAfterFirst;

			tBlock.eType = ANIM_FRAME_BLOCK::TYPE::SINGLE;
			tBlock.iStart = iFirst;
			tBlock.iEnd = iFirst;
		}

		// 항목 바로 뒤는 끝이거나 구분자여야 한다 ("12a", "1~2~3" 같은 입력 거부)
		if (iPos < strText.size() && !Is_Separator(strText[iPos]))
		{
			Set_Error(pOutError, Make_ItemError(iItem, Get_ItemText(strText, iItemBegin), "알 수 없는 문자가 있습니다"));
			return false;
		}

		iTotalCount += tBlock.Get_Count();
		if (iTotalCount > MAX_FRAME_COUNT)
		{
			Set_Error(pOutError, "프레임이 너무 많습니다 (최대 " + std::to_string(MAX_FRAME_COUNT) + "장)");
			return false;
		}

		vecBlocks.push_back(tBlock);
	}

	if (vecBlocks.empty())
	{
		Set_Error(pOutError, "번호가 하나도 없습니다");
		return false;
	}

	// 모두 성공했을 때만 반영한다 (실패하면 기존 목록 유지)
	m_vecBlocks = std::move(vecBlocks);
	return true;
}

std::string CAnimFrameList::To_Text() const
{
	std::string strText;

	for (size_t i = 0; i < m_vecBlocks.size(); ++i)
	{
		if (i > 0)
			strText += ", ";

		const ANIM_FRAME_BLOCK& tBlock = m_vecBlocks[i];
		strText += std::to_string(tBlock.iStart);
		if (ANIM_FRAME_BLOCK::TYPE::RANGE == tBlock.eType)
			strText += "~" + std::to_string(tBlock.iEnd);
	}

	return strText;
}

std::vector<int32_t> CAnimFrameList::Expand() const
{
	std::vector<int32_t> vecFrames;
	vecFrames.reserve(static_cast<size_t>(Get_FrameCount()));

	for (const ANIM_FRAME_BLOCK& tBlock : m_vecBlocks)
	{
		const int32_t iStep = tBlock.iEnd >= tBlock.iStart ? 1 : -1;
		for (int32_t iFrame = tBlock.iStart; ; iFrame += iStep)
		{
			vecFrames.push_back(iFrame);
			if (iFrame == tBlock.iEnd)
				break;
		}
	}

	return vecFrames;
}

int32_t CAnimFrameList::Get_FrameCount() const
{
	int32_t iCount = 0;
	for (const ANIM_FRAME_BLOCK& tBlock : m_vecBlocks)
		iCount += tBlock.Get_Count();
	return iCount;
}

int32_t CAnimFrameList::Get_BlockStartIndex(size_t iBlock) const
{
	int32_t iStart = 0;
	for (size_t i = 0; i < iBlock && i < m_vecBlocks.size(); ++i)
		iStart += m_vecBlocks[i].Get_Count();
	return iStart;
}

bool CAnimFrameList::Set_Blocks(const std::vector<ANIM_FRAME_BLOCK>& vecBlocks, std::string* pOutError)
{
	if (vecBlocks.empty())
	{
		Set_Error(pOutError, "번호가 하나도 없습니다");
		return false;
	}

	std::vector<ANIM_FRAME_BLOCK> vecChecked = vecBlocks;
	int64_t iTotalCount = 0;

	for (size_t i = 0; i < vecChecked.size(); ++i)
	{
		ANIM_FRAME_BLOCK& tBlock = vecChecked[i];

		// 단일 블록은 끝을 시작과 같게 맞춰 둔다 (파일에서 잘못 들어온 값 정리)
		if (ANIM_FRAME_BLOCK::TYPE::SINGLE == tBlock.eType)
			tBlock.iEnd = tBlock.iStart;

		if (tBlock.iStart < 0 || tBlock.iEnd < 0 || tBlock.iStart > MAX_SPRITE_INDEX || tBlock.iEnd > MAX_SPRITE_INDEX)
		{
			Set_Error(pOutError, std::to_string(i + 1) + "번째 블록: 번호는 0~" + std::to_string(MAX_SPRITE_INDEX) + " 사이여야 합니다");
			return false;
		}

		iTotalCount += tBlock.Get_Count();
		if (iTotalCount > MAX_FRAME_COUNT)
		{
			Set_Error(pOutError, "프레임이 너무 많습니다 (최대 " + std::to_string(MAX_FRAME_COUNT) + "장)");
			return false;
		}
	}

	m_vecBlocks = std::move(vecChecked);
	return true;
}
