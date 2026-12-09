#include "CSpriteSheet.h"
#include "CGameManager.h"
#include "CTexture.h"

CSpriteSheet::CSpriteSheet(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CComponent(pDevice, pContext), m_pTexture{ nullptr }
{
}

CSpriteSheet::CSpriteSheet(const CSpriteSheet& Prototype)
	: CComponent(Prototype)
	, m_pFrames{ Prototype.m_pFrames }
	, m_pTexture{ Prototype.m_pTexture }
	, m_vPivotOffset{ Prototype.m_vPivotOffset }
{
	Safe_AddRef(m_pTexture);
}

HRESULT CSpriteSheet::Proto_Initialize(void* pProtoArg)
{
	if (FAILED(Super::Proto_Initialize(pProtoArg))) return E_FAIL;

	PROTO_DESC* pProtoDesc = static_cast<PROTO_DESC*>(pProtoArg);
	NULLPTR_RETURN_EFAIL(pProtoDesc);

	/* 어느 쪽이든 AddRef 된 포인터를 갖고 Free에서 Release */
	if (nullptr != pProtoDesc->pTexture)
	{
		m_pTexture = pProtoDesc->pTexture;
		Safe_AddRef(m_pTexture);
	}
	else	/* 원본을 같이 씀 (isCopy = false) */
		m_pTexture = static_cast<CTexture*>(CGameManager::GetInstance()->ResourceManager_Get_Resource(pProtoDesc->wstrTextureTag, RESOURCE_TYPE::TEXTURE, false));
	if (nullptr == m_pTexture)
	{
		MSG_BOX("SpriteSheet : Texture Tag is not found (Add Texture first)");
		return E_FAIL;
	}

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

Float4x4 CSpriteSheet::Get_FrameWorld(const SPRITE_FRAME& tFrame, const Float4x4& matWorld) const
{
	/* 사각형은 중심 기준 1 x 1, y는 위가 +. 조각의 왼쪽 위 -> 중심으로 바꾸고 y를 뒤집음 */
	const float fLeft	= tFrame.vOffset.x - m_vPivotOffset.x;
	const float fTop	= tFrame.vOffset.y - m_vPivotOffset.y;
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

	if (FAILED(pCom->Proto_Initialize(pProtoArg)))
	{
		MSG_BOX("SpriteSheet is failed to Create");
		Safe_Release(pCom);
		return nullptr;
	}

	return pCom;
}

CComponent* CSpriteSheet::Clone(void* pArg)
{
	CSpriteSheet* pCom = new CSpriteSheet(*this);

	if (FAILED(pCom->Clone_Initialize(pArg)))
	{
		MSG_BOX("SpriteSheet is failed to Clone");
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
