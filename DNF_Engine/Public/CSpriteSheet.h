#pragma once
#include "CResource.h"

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
	Float2	vOffset{ 0.f, 0.f };			/* 조각 왼쪽 위 위치 (픽셀, y는 아래가 +). 보통 sprite.json의 origin (캔버스 좌표) */
}SPRITE_FRAME;

/* 프레임 번호 -> "텍스처의 어디를, 얼마 크기로, 어디에" 를 알려 주는 리소스. 그리기는 쓰는 쪽이 함 */
/* 스스로 Update하지 않는 읽기 전용 데이터라 CTexture처럼 ResourceManager에 Tag로 올려 여럿이 같이 씀 (isCopy = false) */
/* 기준점(피벗)은 갖지 않음 : 같은 시트를 캐릭터마다 다른 기준점으로 그릴 수 있어야 하므로 그리는 쪽이 Get_FrameWorld에 넘김 */
/* 파일 형식(json 등)은 모름. 읽는 쪽이 값을 만들어 PROTO_DESC로 넘김 */
class ENGINE_DLL CSpriteSheet final : public CResource
{
	using Super = CResource;
public:
	typedef struct Proto_Desc
	{
		CTexture*				pTexture{ nullptr };	/* 조각이 붙어 있는 텍스처. 시트가 AddRef 해서 가짐 */
		vector<SPRITE_FRAME>	vecFrames;				/* Index = 프레임 번호 */
	}PROTO_DESC;
protected:
	explicit CSpriteSheet(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	explicit CSpriteSheet(const CSpriteSheet& Prototype);
	virtual ~CSpriteSheet() {}
protected:
	HRESULT					Initialize(void* pProtoArg);
public:
	/* 범위 밖이거나 빈 프레임이면 nullptr (그리는 쪽은 건너뜀) */
	const SPRITE_FRAME*		Get_Frame(uint32 iIndex) const;
	/* 그 프레임 조각을 그릴 월드 행렬. matWorld = 주인의 월드 (크기 1 기준, 조각 크기는 여기서 곱함) */
	/* vPivot = 주인의 위치에 올 점 (vOffset과 같은 좌표계, 픽셀). 조각은 vOffset - vPivot 에 그려짐 */
	Float4x4				Get_FrameWorld(const SPRITE_FRAME& tFrame, const Float4x4& matWorld, const Float2& vPivot) const;
	CTexture*				Get_Texture() const { return m_pTexture; }
	uint32					Get_FrameCnt() const { return Cast_Uint(m_pFrames->size()); }
private:
	shared_ptr<const vector<SPRITE_FRAME>>	m_pFrames;		/* 프레임 표 */
	CTexture*								m_pTexture;		/* 조각이 붙어 있는 텍스처. 원본이 Tag로 한 번만 찾음 */
public:
	static CSpriteSheet*	Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, void* pProtoArg);
	virtual CResource*		Copy_Resource(void* pArg) override;
	virtual void			Free() override;
};

NS_END
