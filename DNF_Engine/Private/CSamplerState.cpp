#include "CSamplerState.h"

CSamplerState::CSamplerState(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CRenderState(pDevice, pContext), m_tSamplerState_Desc{}
{
	m_eStateType = STATE_TYPE::SAMPLER;
}



HRESULT CSamplerState::Initialize(CONST D3D11_SAMPLER_DESC& tDesc)
{

	if (FAILED(m_pDevice->CreateSamplerState(&tDesc, m_pSamplerStateCom.GetAddressOf())))
		return E_FAIL;

	m_tSamplerState_Desc = tDesc;

	return S_OK;
}

HRESULT CSamplerState::Set_GPU_RenderState()
{
	return S_OK;
}



HRESULT CSamplerState::Set_GPU_SamplerState(SHADER_TYPE eShaderType, uint32 iSlot)
{
	if (SHADER_TYPE::VERTEX == eShaderType)
		m_pDeviceContext->VSSetSamplers(iSlot, 1, m_pSamplerStateCom.GetAddressOf());
	else if (SHADER_TYPE::PIXEL == eShaderType)
		m_pDeviceContext->PSSetSamplers(iSlot, 1, m_pSamplerStateCom.GetAddressOf());
	else
		return E_FAIL;

	return S_OK;
}

CSamplerState* CSamplerState::Create(CONST D3D11_SAMPLER_DESC& tDesc, ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
	CSamplerState* pSamplerState = new CSamplerState(pDevice, pContext);


	if (FAILED(pSamplerState->Initialize(tDesc)))
	{
		Safe_Release(pSamplerState);
		MSG_BOX("pSamplerState is failed to Create");
		return nullptr;
	}

	return pSamplerState;
}

void CSamplerState::Free()
{
	__super::Free();

	/*  CSamplerState::Free()*/
}
