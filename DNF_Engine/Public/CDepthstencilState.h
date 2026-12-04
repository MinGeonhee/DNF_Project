#pragma once
#include "CRenderState.h"


NS_BEGIN(Engine)

class ENGINE_DLL CDepthStencilState final : public CRenderState
{
private:
	explicit CDepthStencilState(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual ~CDepthStencilState() {}
private:
	HRESULT							Initialize(const D3D11_DEPTH_STENCIL_DESC& tDesc);

public:
	virtual HRESULT							Set_GPU_RenderState()override;
	ComPtr<DepthstencilState>				Get_DepthstencilState() { return m_pDepthstencilStateCom; }
	const D3D11_DEPTH_STENCIL_DESC&			Get_Desc() { return m_tDepthstencilState_Desc; }

	HRESULT									Set_GPU_DepthstencilState()
	{
		m_pDeviceContext->OMSetDepthStencilState(m_pDepthstencilStateCom.Get(),0);
		return S_OK;
	}
private:
	D3D11_DEPTH_STENCIL_DESC				m_tDepthstencilState_Desc;
private:
	ComPtr<DepthstencilState>				m_pDepthstencilStateCom;
public:
	static CDepthStencilState* Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, const D3D11_DEPTH_STENCIL_DESC& tDesc);
	virtual void Free() override;
};


NS_END
