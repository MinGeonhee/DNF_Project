#pragma once
#include "CComponent.h"

NS_BEGIN(Engine)

FD CAvatarParts;

/* 캐릭터가 입은 아바타 전체. 캐릭터에 하나만 붙는 컴포넌트 */
/* 부위(Skin, Pants, Coat ...)마다 파츠(CAvatarParts : 그림 한 벌 + 깊이)를 여러 개 가짐 : 0000번 바지 = 0000a, 0000b ... */
/* 그리기는 주인(캐릭터)이 함. 여기서는 "무엇을 어떤 순서로 그릴지"만 알려 줌 */
class ENGINE_DLL CAvatar final : public CComponent
{
	using Super = CComponent;
public:
	/* 부위 하나를 이루는 파츠 목록 : (CSpriteSheet 리소스 Tag, 깊이) */
	using PARTS_DATA = vector<pair<wstring, uint32>>;

	/* Clone 할 때 넘기는 정보. 처음부터 입고 있을 부위들 (없어도 됨. 나중에 Set_Parts로 입힘) */
	typedef struct Clone_Desc
	{
		unordered_map<AVATAR_TYPE, PARTS_DATA>	umapPartsData{};
	}CLONE_DESC;
protected:
	explicit CAvatar(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	explicit CAvatar(const CAvatar& Prototype);
	virtual ~CAvatar() {}
protected:
	virtual HRESULT			Clone_Initialize(void* pArg) override;
public:
	/* 부위 하나를 입힘. 이미 입고 있으면 갈아입힘. 실패하면 입고 있던 것은 그대로 */
	HRESULT					Set_Parts(AVATAR_TYPE eType, const PARTS_DATA& vecPartsData);
	void					Remove_Parts(AVATAR_TYPE eType);
	bool					Has_Parts(AVATAR_TYPE eType) const { return m_umapParts.end() != m_umapParts.find(eType); }

	/* 모든 부위의 파츠를 깊이 오름차순으로 늘어놓은 것. 앞에서부터 그리면 됨 */
	/* 깊이가 부위를 넘나들어서 (코트 뒷자락은 몸 뒤, 앞섶은 몸 앞) 부위별이 아니라 전체를 한 줄로 세움 */
	const vector<CAvatarParts*>&	Get_DrawParts() const { return m_vecDrawParts; }
private:
	void					Rebuild_DrawParts();	/* 부위가 바뀔 때만 부름 */
private:
	/* 부위 -> 그 부위의 파츠들 (소유). 부위로 바로 찾는 용도 */
	unordered_map<AVATAR_TYPE, vector<CAvatarParts*>>	m_umapParts;
	vector<CAvatarParts*>								m_vecDrawParts;	/* 그리는 순서(깊이 오름차순)로 늘어놓은 것. m_umapParts의 것을 빌려 봄 (Release 안 함) */
public:
	static CAvatar*			Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual CComponent*		Clone(void* pArg) override;
	virtual void			Free() override;
};

NS_END
