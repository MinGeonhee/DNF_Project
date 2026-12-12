#pragma once
#include "CComponent.h"

NS_BEGIN(Engine)

FD CAvatarParts;

/* 캐릭터가 입은 아바타 전체. 캐릭터에 하나만 붙는 컴포넌트 */
/* 부위(Skin, Pants, Coat ...)마다 파츠(CAvatarParts : 그림 한 벌 + 깊이 + 피벗 보정)를 여러 개 가짐 : 0000번 바지 = 0000a, 0000b ... */
/* 그리기는 주인(캐릭터)이 함. 여기서는 "무엇을 어떤 순서로, 어느 기준점으로 그릴지"만 알려 줌 */
/* 캐릭터마다 프로토타입을 하나 만듦 (character.json 하나 = 프로토타입 하나). Clone은 프로토타입의 파츠를 같이 씀 */
class ENGINE_DLL CAvatar final : public CComponent
{
	using Super = CComponent;
public:
	/* 파츠 하나 = character.json의 레이어 한 줄 */
	typedef struct Parts_Desc
	{
		wstring		wstrSheetTag{};					/* ResourceManager에 등록된 CSpriteSheet의 Tag */
		uint32		iDepth{ 0 };					/* 작을수록 뒤에 그려짐 */
		Float2		vPivotOffset{ 0.f, 0.f };		/* "pivotOffset" : 캐릭터 피벗에서 이 파츠만 옮긴 양 */
	}PARTS_DESC;
	using PARTS_DATA = vector<PARTS_DESC>;			/* 부위 하나를 이루는 파츠 목록 */

	/* 프로토타입을 만들 때 넘기는 정보 (character.json 하나) */
	typedef struct Proto_Desc
	{
		Float2									vPivot{ 0.f, 0.f };	/* "pivot" : 캐릭터 피벗 (캔버스 안 발밑, 픽셀) */
		unordered_map<AVATAR_TYPE, PARTS_DATA>	umapPartsData{};	/* 기본으로 입는 부위들 */
	}PROTO_DESC;
protected:
	explicit CAvatar(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	explicit CAvatar(const CAvatar& Prototype);
	virtual ~CAvatar() {}
protected:
	virtual HRESULT			Proto_Initialize(void* pProtoArg) override;
public:
	/* 캐릭터 피벗. 파츠를 그릴 기준점 = 캐릭터 피벗 + 파츠의 Get_PivotOffset() */
	const Float2&			Get_Pivot() const { return m_vPivot; }

	/* 부위 하나를 입힘. 이미 입고 있으면 갈아입힘. 실패하면 입고 있던 것은 그대로 */
	HRESULT					Set_Parts(AVATAR_TYPE eType, const PARTS_DATA& vecPartsData);
	void					Remove_Parts(AVATAR_TYPE eType);

	/* 모든 부위의 파츠를 깊이 오름차순으로 늘어놓은 것. 앞에서부터 그리면 됨 */
	/* 깊이가 부위를 넘나들어서 (코트 뒷자락은 몸 뒤, 앞섶은 몸 앞) 부위별이 아니라 전체를 한 줄로 세움 */
	const vector<CAvatarParts*>&	Get_DrawParts() const { return m_vecDrawParts; }
private:
	void					Rebuild_DrawParts();	/* 부위가 바뀔 때만 부름 */
private:
	Float2												m_vPivot{ 0.f, 0.f };	/* 캐릭터 피벗 */

	/* 부위 -> 그 부위의 파츠들 (AddRef 해서 가짐). 부위로 바로 찾는 용도 */
	unordered_map<AVATAR_TYPE, vector<CAvatarParts*>>	m_umapParts;
	vector<CAvatarParts*>								m_vecDrawParts;	/* 그리는 순서(깊이 오름차순)로 늘어놓은 것. m_umapParts의 것을 빌려 봄 (Release 안 함) */
public:
	static CAvatar*			Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, void* pProtoArg = nullptr);
	virtual CComponent*		Clone(void* pArg) override;
	virtual void			Free() override;
};

NS_END
