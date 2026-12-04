#include "CBlendState.h"

CBlendState::CBlendState(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CRenderState(pDevice,pContext), m_pBlendStateCom(nullptr), m_fBlendFactor(0.f), m_iSampleMask(0xFFFFFFFF)
{
	m_eStateType = STATE_TYPE::BLEND;
}

HRESULT CBlendState::Initialize(const D3D11_BLEND_DESC& tDesc, float fBlendFactor, uint32 iSampleMask)
{

	if (FAILED(m_pDevice->CreateBlendState(&tDesc, m_pBlendStateCom.GetAddressOf())))
		return E_FAIL;


	m_fBlendFactor = fBlendFactor;
	m_iSampleMask = iSampleMask;

	return S_OK;
}

HRESULT CBlendState::Set_GPU_RenderState()
{
	m_pDeviceContext->OMSetBlendState(m_pBlendStateCom.Get(), &m_fBlendFactor, m_iSampleMask);
	return S_OK;
}

CBlendState* CBlendState::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, const D3D11_BLEND_DESC& tDesc, float fBlendFactor, uint32 iSampleMask)
{
	CBlendState* pBlendState = new CBlendState(pDevice,pContext);

	if (FAILED(pBlendState->Initialize(tDesc, fBlendFactor, iSampleMask)))
	{
		
		(pBlendState);
		MSG_BOX("BlendState is failed to Create");
		return nullptr;
	}

	return pBlendState;
}


void CBlendState::Free()
{
	__super::Free();

	/* CBlendState::Free() */
}