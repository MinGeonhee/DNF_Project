#include "CSpriteSheet.h"
#include "CTexture.h"

CSpriteSheet::CSpriteSheet(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CResource(pDevice, pContext), m_pTexture{ nullptr }
{
	m_eResourceType = RESOURCE_TYPE::SPRITESHEET;
}

CSpriteSheet::CSpriteSheet(const CSpriteSheet& Prototype)
	: CResource(Prototype)
	, m_pFrames{ Prototype.m_pFrames }
	, m_pTexture{ Prototype.m_pTexture }
{
	Safe_AddRef(m_pTexture);
}

HRESULT CSpriteSheet::Initialize(void* pProtoArg)
{
	if (FAILED(Super::Proto_Initialize())) return E_FAIL;

	PROTO_DESC* pProtoDesc = static_cast<PROTO_DESC*>(pProtoArg);
	NULLPTR_RETURN_EFAIL(pProtoDesc);

	/* AddRef 해서 갖고 Free에서 Release */
	m_pTexture = pProtoDesc->pTexture;
	NULLPTR_RETURN_EFAIL(m_pTexture);
	Safe_AddRef(m_pTexture);

	/* 텍스처에 없는 장을 가리키는 프레임이 있으면 장수를 잘못 넣은 것 */
	for (const SPRITE_FRAME& tFrame : pProtoDesc->vecFrames)
	{
		if (tFrame.isValid && tFrame.iSheet >= m_pTexture->Get_TextureCnt())
		{
			MSG_BOX("SpriteSheet : Frame uses a sheet index the Texture does not have");
			return E_FAIL;
		}
	}

	m_pFrames = make_shared<const vector<SPRITE_FRAME>>(pProtoDesc->vecFrames);

	return S_OK;
}

Float4x4 CSpriteSheet::Get_FrameWorld(const SPRITE_FRAME& tFrame, const Float4x4& matWorld, const Float2& vPivot) const
{
	/* 사각형은 중심 기준 1 x 1, y는 위가 +. 조각의 왼쪽 위 -> 중심으로 바꾸고 y를 뒤집음 */
	const float fLeft	= tFrame.vOffset.x - vPivot.x;
	const float fTop	= tFrame.vOffset.y - vPivot.y;
	const XMMATRIX matLocal = XMMatrixScaling(tFrame.vSize.x, tFrame.vSize.y, 1.f)
							* XMMatrixTranslation(fLeft + tFrame.vSize.x * 0.5f, -(fTop + tFrame.vSize.y * 0.5f), 0.f);

	Float4x4 matFinal{};
	XMStoreFloat4x4(&matFinal, matLocal * XMLoadFloat4x4(&matWorld));
	return matFinal;
}

const SPRITE_FRAME* CSpriteSheet::Get_Frame(uint32 iIndex) const
{
	if (iIndex >= m_pFrames->size() || false == (*m_pFrames)[iIndex].isValid)
		return nullptr;

	return &(*m_pFrames)[iIndex];
}

CSpriteSheet* CSpriteSheet::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, void* pProtoArg)
{
	CSpriteSheet* pCom = new CSpriteSheet(pDevice, pContext);

	if (FAILED(pCom->Initialize(pProtoArg)))
	{
		MSG_BOX("SpriteSheet is failed to Create");
		Safe_Release(pCom);
		return nullptr;
	}

	return pCom;
}

CResource* CSpriteSheet::Copy_Resource(void* pArg)
{
	CSpriteSheet* pCom = new CSpriteSheet(*this);

	if (FAILED(pCom->Copy_Initialize(pArg)))
	{
		MSG_BOX("SpriteSheet is failed to Copy");
		Safe_Release(pCom);
		return nullptr;
	}

	return pCom;
}

void CSpriteSheet::Free()
{
	Super::Free();

	Safe_Release(m_pTexture);
}
