#pragma once
#include "CBase.h"

NS_BEGIN(Engine)

FD CSpriteSheet;

/* 아바타를 이루는 그림 한 벌 (0000a, 0000b ...). 시트와 깊이를 가짐 */
/* 한 부위(0000번 바지)는 이것 여러 개로 이루어짐. CAvatar가 부위별로 묶어 들고 있음 */
class ENGINE_DLL CAvatarParts final : public CBase
{
private:
	explicit CAvatarParts() = default;
	virtual ~CAvatarParts() = default;
private:
	HRESULT			Initialize(const wstring& wstrSheetTag, uint32 iDepth);
public:
	CSpriteSheet*	Get_Sheet() const { return m_pSheet; }	/* 프레임 번호 -> 그릴 영역 */
	uint32			Get_Depth() const { return m_iDepth; }	/* 작을수록 뒤에 그려짐 */
private:
	CSpriteSheet*	m_pSheet{ nullptr };	/* ResourceManager에서 받은 복사본을 소유. Free에서 Release */
	uint32			m_iDepth{ 0 };
public:
	/* wstrSheetTag = ResourceManager에 등록된 CSpriteSheet의 Tag. 없으면 nullptr */
	static CAvatarParts*	Create(const wstring& wstrSheetTag, uint32 iDepth);
	virtual void			Free() override;
};

NS_END
