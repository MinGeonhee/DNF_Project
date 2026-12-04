#include "CVIBuffer.h"
#include "CGameObject.h"

CVIBuffer::CVIBuffer(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CComponent(pDevice, pContext),m_pVertexPosition(nullptr)  , m_iCountVertexBuffer(0)
	, m_pVertexBuffer(nullptr), m_pIndexBuffer(nullptr) , m_iOffsetIndex(0) , m_iOffsetVertex(0) ,
	m_iCountIndex(0) , m_iCountVertex(0)  , m_iStrideVertex(0) , m_iStrideIndex(0) , m_ePrimitiveType(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST)
	, m_pIndices(nullptr) , m_eIndexForamat(INDEX_FORMAT::END) , m_pNormal(nullptr)
{

}

CVIBuffer::CVIBuffer(const CVIBuffer& Prototype)
	: CComponent(Prototype),m_pVertexPosition(Prototype.m_pVertexPosition) , m_pVertexBuffer(Prototype.m_pVertexBuffer), m_pIndexBuffer(Prototype.m_pIndexBuffer), m_iCountVertexBuffer(Prototype.m_iCountVertexBuffer)
	,m_iCountVertex(Prototype.m_iCountVertex),m_iCountIndex(Prototype.m_iCountIndex) , m_iStrideVertex(Prototype.m_iStrideVertex), m_iStrideIndex(Prototype.m_iStrideIndex)
	, m_iOffsetIndex(Prototype.m_iOffsetIndex), m_iOffsetVertex(Prototype.m_iOffsetVertex) , m_ePrimitiveType(Prototype.m_ePrimitiveType)
	, m_pIndices(Prototype.m_pIndices) , m_eIndexForamat(Prototype.m_eIndexForamat)
	, m_pNormal(Prototype.m_pNormal)
{
}

HRESULT CVIBuffer::Ready_VertexBuffer(const D3D11_BUFFER_DESC& tVertexDesc, const D3D11_SUBRESOURCE_DATA& tVertexData, uint32 iOffsetIndex)
{
	NULLPTR_RETURN_EFAIL(m_pDevice); NULLPTR_RETURN_EFAIL(m_pDeviceContext);

	/* Vertex Buffer Create */
	if (FAILED(m_pDevice->CreateBuffer(&tVertexDesc, &tVertexData, m_pVertexBuffer.GetAddressOf())))
		return E_FAIL;

	return S_OK;
}

HRESULT CVIBuffer::Ready_IndexBuffer(const D3D11_BUFFER_DESC& tIndexDesc, const D3D11_SUBRESOURCE_DATA& tIndexData, uint32 iOffsetIndex)
{
	NULLPTR_RETURN_EFAIL(m_pDevice); NULLPTR_RETURN_EFAIL(m_pDeviceContext);

	/* Index Buffer Create */
	if (FAILED(m_pDevice->CreateBuffer(&tIndexDesc, &tIndexData, m_pIndexBuffer.GetAddressOf())))
		return E_FAIL;


	/* Size 2 거나 */
	if (m_iStrideIndex == sizeof(uint16))
	{
		m_eIndexForamat = INDEX_FORMAT::UINT16;
		m_pIndices = static_cast<void*>(new uint16[m_iCountIndex]);
		memcpy(m_pIndices, tIndexData.pSysMem, sizeof(uint16)*m_iCountIndex);
	}

	else if (m_iStrideIndex == sizeof(uint32))
	{
		m_eIndexForamat = INDEX_FORMAT::UINT32;
		m_pIndices = static_cast<void*>(new uint32[m_iCountIndex]);
		memcpy(m_pIndices, tIndexData.pSysMem, sizeof(uint32) * m_iCountIndex);
	}

	return S_OK;
}

HRESULT CVIBuffer::Bind_Resource()
{
	VertexBuffer* pVertexBuffer[] = {
		m_pVertexBuffer.Get()
	};

	m_pDeviceContext->IASetVertexBuffers(0,m_iCountVertexBuffer, m_pVertexBuffer.GetAddressOf() , &m_iStrideVertex, &m_iOffsetVertex);
	m_pDeviceContext->IASetIndexBuffer( m_pIndexBuffer.Get(), m_iStrideIndex == 2 ? DXGI_FORMAT_R16_UINT : DXGI_FORMAT_R32_UINT, m_iOffsetIndex);
	m_pDeviceContext->IASetPrimitiveTopology(m_ePrimitiveType);


	//m_pDevice->CreateInputLayout(,);

	return S_OK;
}

HRESULT	CVIBuffer::Draw()
{
	m_pDeviceContext->DrawIndexed(m_iCountIndex, 0, 0);

	return S_OK;
}

bool CVIBuffer::Picking_Buffer(_In_ const RAY_INFO& tLocalRayInfo, _Outptr_ RAY_HIT* pLocalRayHit)
{
	/* Local상태의 RayInfo를 받아서  RayHit를 받고 Out시켜준다.. */
	if (m_iCountIndex <= 3) return false;
	if (pLocalRayHit == nullptr) return false;
		 
	Vector4 RayPos = XMLoadFloat3(&tLocalRayInfo.vRayOrigin);
	Vector4 RayDir = XMLoadFloat3(&tLocalRayInfo.vRayDir);


	if (m_eIndexForamat == INDEX_FORMAT::UINT16)
	{
		uint16* pIndices = static_cast<uint16*>(m_pIndices);
		
		for (uint32 i = 0;i < m_iCountIndex; i+=3)
		{
			Vector4 vPos1 = XMLoadFloat3(&m_pVertexPosition[pIndices[i]]);
			Vector4 vPos2 = XMLoadFloat3(&m_pVertexPosition[pIndices[i+1]]);
			Vector4 vPos3 = XMLoadFloat3(&m_pVertexPosition[pIndices[i+2]]);

			float fDist{0.f};

			if (TriangleTests::Intersects(RayPos, RayDir, vPos1, vPos2, vPos3, fDist) == true)
			{
				pLocalRayHit->SetRayHit(tLocalRayInfo,fDist,vPos1,vPos2,vPos3,reinterpret_cast<uint32*>(&pIndices[i]));
				if (m_pNormal != nullptr)
					pLocalRayHit->Set_Normal(m_pNormal[pIndices[i]], m_pNormal[pIndices[i+1]], m_pNormal[pIndices[i+2]]);
				pLocalRayHit->pRayHitGameObject = static_cast<CGameObject*>(this->Get_Owner());
				return true;
			}
		}
	}
	else
	{
		uint32* pIndices = static_cast<uint32*>(m_pIndices);

		for (uint32 i = 0;i < m_iCountIndex;i += 3)
		{
			Vector4 vPos1 = XMLoadFloat3(&m_pVertexPosition[pIndices[i]]);
			Vector4 vPos2 = XMLoadFloat3(&m_pVertexPosition[pIndices[i + 1]]);
			Vector4 vPos3 = XMLoadFloat3(&m_pVertexPosition[pIndices[i + 2]]);

			float fDist{ 0.f };

			if (TriangleTests::Intersects( RayPos , RayDir , vPos1, vPos2, vPos3, fDist) == true)
			{
				pLocalRayHit->SetRayHit(tLocalRayInfo,fDist,vPos1,vPos2,vPos3,&pIndices[i]);
				if (m_pNormal != nullptr)
					pLocalRayHit->Set_Normal(m_pNormal[pIndices[i]], m_pNormal[pIndices[i + 1]], m_pNormal[pIndices[i + 2]]);
				pLocalRayHit->pRayHitGameObject = static_cast<CGameObject*>(this->Get_Owner());
				return true;
			}
		}
	}

	return false;
}

HRESULT	CVIBuffer::Proto_Initialize(const D3D11_BUFFER_DESC& tVertexDesc, const D3D11_SUBRESOURCE_DATA& tVertexData, const D3D11_BUFFER_DESC& tIndexDesc, const D3D11_SUBRESOURCE_DATA& tIndexData, D3D11_PRIMITIVE_TOPOLOGY ePrimitiveType, uint32 iOffsetVertex, uint32 iOffsetIndex)
{
	if (FAILED(Ready_VertexBuffer(tVertexDesc, tVertexData, iOffsetVertex)))
		return E_FAIL;

	if (FAILED(Ready_IndexBuffer(tIndexDesc, tIndexData, iOffsetIndex )))
		return E_FAIL;

	return S_OK;
}


HRESULT	CVIBuffer::Clone_Initialize(void* pArg)
{
	if (FAILED(__super::Clone_Initialize(pArg)))
		return E_FAIL;

	return S_OK;
}


