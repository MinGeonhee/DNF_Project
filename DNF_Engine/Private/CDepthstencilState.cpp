#include "CDepthStencilState.h"




CDepthStencilState::CDepthStencilState(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)\
	:  CRenderState(pDevice,pContext), m_tDepthstencilState_Desc{}, m_pDepthstencilStateCom(nullptr)
{
	m_eStateType = STATE_TYPE::DEAPTHSTENCIL;
}

HRESULT CDepthStencilState::Initialize(const D3D11_DEPTH_STENCIL_DESC& tDesc)
{
	m_tDepthstencilState_Desc = tDesc;


	if (m_pDevice->CreateDepthStencilState(&tDesc, m_pDepthstencilStateCom.GetAddressOf()))
		return E_FAIL;

	return S_OK;
}

HRESULT CDepthStencilState::Set_GPU_RenderState()
{
	m_pDeviceContext->OMSetDepthStencilState(m_pDepthstencilStateCom.Get(), 0);
	return S_OK;
}

CDepthStencilState* CDepthStencilState::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, const D3D11_DEPTH_STENCIL_DESC& tDesc)
{
	CDepthStencilState* pDepthstencilState = new CDepthStencilState(pDevice, pContext);

	if (FAILED(pDepthstencilState->Initialize(tDesc)))
	{
		Safe_Release(pDepthstencilState);
		MSG_BOX("BlendState is failed to Create");
		return nullptr;
	}

	return pDepthstencilState;
}

void CDepthStencilState::Free()
{
	__super::Free();

	/* CDepthStencilState::Free() */
	
}
