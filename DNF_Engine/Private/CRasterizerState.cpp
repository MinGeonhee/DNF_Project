#include "CRasterizerState.h"

CRasterizerState::CRasterizerState(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
    : CRenderState(pDevice, pContext), m_tRasterizerState_Desc{}
{
    m_eStateType = STATE_TYPE::RASTERIZER;
}

HRESULT CRasterizerState::Initialize(const D3D11_RASTERIZER_DESC& tDesc)
{
    if (FAILED(m_pDevice->CreateRasterizerState(&tDesc, m_pRasterizerStateCom.GetAddressOf())))
        return E_FAIL;

    m_tRasterizerState_Desc = tDesc;

    return S_OK;
}

HRESULT CRasterizerState::Set_GPU_RenderState()
{
    m_pDeviceContext->RSSetState(m_pRasterizerStateCom.Get());
    return S_OK;
}

CRasterizerState* CRasterizerState::Create(const D3D11_RASTERIZER_DESC& tDesc, ComPtr<Device> pDevce, ComPtr<DeviceContext> pContext)
{
    CRasterizerState* pRasterizerState = new CRasterizerState(pDevce, pContext);
    
    if (FAILED(pRasterizerState->Initialize(tDesc)))
    {
        Safe_Release(pRasterizerState);
        MSG_BOX("RasterizerState is failed to Create");
    }

    return pRasterizerState;
}

void CRasterizerState::Free()
{
}
