#pragma once
#include "CBase.h"

NS_BEGIN(Engine)

FD CSpriteSheet;

/* 아바타를 이루는 그림 한 벌 (0000a, 0000b ...). 시트, 깊이, 피벗 보정을 가짐 (character.json의 레이어 한 줄) */
/* 한 부위(0000번 바지)는 이것 여러 개로 이루어짐. CAvatar가 부위별로 묶어 들고 있음 */
/* 만든 뒤에는 바뀌지 않으므로 같은 프로토타입에서 나온 아바타끼리 AddRef로 같이 씀 */
class ENGINE_DLL CAvatarParts final : public CBase
{
private:
	explicit CAvatarParts() = default;
	virtual ~CAvatarParts() = default;
private:
	HRESULT			Initialize(const wstring& wstrSheetTag, uint32 iDepth, const Float2& vPivotOffset);
public:
	CSpriteSheet*	Get_Sheet() const { return m_pSheet; }				/* 프레임 번호 -> 그릴 영역 */
	uint32			Get_Depth() const { return m_iDepth; }				/* 작을수록 뒤에 그려짐 */
	const Float2&	Get_PivotOffset() const { return m_vPivotOffset; }	/* 캐릭터 피벗에서 이 파츠만 옮긴 양 */
private:
	CSpriteSheet*	m_pSheet{ nullptr };	/* ResourceManager의 원본을 같이 씀 (AddRef). Free에서 Release */
	uint32			m_iDepth{ 0 };
	Float2			m_vPivotOffset{ 0.f, 0.f };	/* character.json "pivotOffset" (캔버스 픽셀, y는 아래가 +) */
public:
	/* wstrSheetTag = ResourceManager에 등록된 CSpriteSheet의 Tag. 없으면 nullptr */
	static CAvatarParts*	Create(const wstring& wstrSheetTag, uint32 iDepth, const Float2& vPivotOffset);
	virtual void			Free() override;
};

NS_END
