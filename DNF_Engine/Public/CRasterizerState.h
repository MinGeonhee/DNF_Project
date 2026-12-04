#pragma once
#include "CRenderState.h"

NS_BEGIN(Engine)

class ENGINE_DLL CRasterizerState : public CRenderState
{
private:
	explicit						CRasterizerState(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual							~CRasterizerState() {}
private:
	HRESULT							Initialize(const D3D11_RASTERIZER_DESC& tDesc);
public:
	virtual HRESULT					Set_GPU_RenderState()override;
	ComPtr<RasterizerState>			Get_RasterizerState() { return m_pRasterizerStateCom; }
	const D3D11_RASTERIZER_DESC&	Get_Desc() { return m_tRasterizerState_Desc; }

	HRESULT							Set_GPU_RasterizerState()
	{
		NULLPTR_RETURN_EFAIL(m_pDeviceContext);
		m_pDeviceContext->RSSetState(m_pRasterizerStateCom.Get());
		return S_OK;
	}
protected:
	ComPtr<RasterizerState>			m_pRasterizerStateCom;
	D3D11_RASTERIZER_DESC			m_tRasterizerState_Desc;
public:
	static CRasterizerState* Create(const D3D11_RASTERIZER_DESC& tDesc, ComPtr<Device>pDevce, ComPtr<DeviceContext>pContext);
	virtual void Free() override;
};



NS_END