#pragma once
#include "CComponent.h"

namespace Engine
{
	FD CTexture;
}

NS_BEGIN(Engine)

/* 프레임 하나를 그리는 데 필요한 값. 그림은 없고 숫자만 있음 (그림은 CTexture) */
typedef struct Sprite_Frame
{
	bool	isValid{ false };				/* false = 빈 프레임. 이 번호에서는 그리지 않음 */
	uint32	iSheet{ 0 };					/* 텍스처 안에서 몇 번째 장인지 (CTexture의 Index) */
	Float4	vUVRect{ 0.f, 0.f, 1.f, 1.f };	/* 그 장에서 쓸 영역 (u0, v0, u1, v1) */
	Float2	vSize{ 0.f, 0.f };				/* 조각 크기 (픽셀) */
	Float2	vOffset{ 0.f, 0.f };			/* 기준점(발밑)에서 조각 왼쪽 위까지 (픽셀, y는 아래가 +) */
}SPRITE_FRAME;

/* 프레임 번호 -> "텍스처의 어디를, 얼마 크기로, 어디에" 를 알려 주는 컴포넌트. 그리기는 주인이 함 */
/* 프레임 표는 프로토타입이 만들고 클론들이 같이 읽음 (CSpriteAnimation의 클립 표와 같은 방식) */
/* 파일 형식(json 등)은 모름. 읽는 쪽이 값을 만들어 PROTO_DESC로 넘김 */
class ENGINE_DLL CSpriteSheet final : public CComponent
{
	using Super = CComponent;
public:
	typedef struct Proto_Desc
	{
		wstring					wstrTextureTag;	/* ResourceManager에 먼저 등록해 둔 텍스처의 Tag */
		CTexture*				pTexture{ nullptr };	/* 등록하지 않은 텍스처를 직접 줄 때 (툴). 있으면 Tag 대신 이걸 씀 */
		vector<SPRITE_FRAME>	vecFrames;		/* Index = 프레임 번호 */
	}PROTO_DESC;
protected:
	explicit CSpriteSheet(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	explicit CSpriteSheet(const CSpriteSheet& Prototype);
	virtual ~CSpriteSheet() {}
protected:
	virtual HRESULT			Proto_Initialize(void* pProtoArg) override;
public:
	/* 범위 밖이거나 빈 프레임이면 nullptr (그리는 쪽은 건너뜀) */
	const SPRITE_FRAME*		Get_Frame(uint32 iIndex) const;
	/* 그 프레임 조각을 그릴 월드 행렬. matWorld = 주인의 월드 (크기 1 기준, 조각 크기는 여기서 곱함) */
	Float4x4				Get_FrameWorld(const SPRITE_FRAME& tFrame, const Float4x4& matWorld) const;
	CTexture*				Get_Texture() const { return m_pTexture; }
	uint32					Get_FrameCnt() const { return Cast_Uint(m_pFrames->size()); }

	/* 이 객체만 기준점을 옮김 (픽셀, y는 아래가 +). 표와 다른 객체는 그대로 */
	void					Set_PivotOffset(const Float2& vPivotOffset) { m_vPivotOffset = vPivotOffset; }
	const Float2&			Get_PivotOffset() const { return m_vPivotOffset; }
private:
	/* 같이 읽는 값 */
	shared_ptr<const vector<SPRITE_FRAME>>	m_pFrames;		/* 프레임 표 */
	CTexture*								m_pTexture;		/* 조각이 붙어 있는 텍스처. 프로토타입이 Tag로 한 번만 찾음 */

	/* 인스턴스마다 따로 갖는 값 */
	Float2									m_vPivotOffset{ 0.f, 0.f };
public:
	static CSpriteSheet*	Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, void* pProtoArg);
	virtual CComponent*		Clone(void* pArg) override;
	virtual void			Free() override;
};

NS_END
