#pragma once
#include "CRenderState.h"

NS_BEGIN(Engine)

class ENGINE_DLL CBlendState :    public CRenderState
{
private:
	explicit CBlendState(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual ~CBlendState() {}
private:
	HRESULT							Initialize(const D3D11_BLEND_DESC& tDesc, float fBlendFactor, uint32 iSampleMask);

public:
	virtual HRESULT					Set_GPU_RenderState()override;
	ComPtr<BlendState>				Get_BlendState() { return m_pBlendStateCom; }
	const D3D11_BLEND_DESC&			Get_Desc()		 { return m_pBlendState_Desc; }

	HRESULT							Set_GPU_BlendState()
	{
		m_pDeviceContext->OMSetBlendState(m_pBlendStateCom.Get() , &m_fBlendFactor , m_iSampleMask);
		return S_OK;
	}
private:
	float									m_fBlendFactor;
	uint32									m_iSampleMask;
private:
	D3D11_BLEND_DESC						m_pBlendState_Desc;
	ComPtr<BlendState>						m_pBlendStateCom;
public:
	static CBlendState* Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContex,const D3D11_BLEND_DESC& tDesc, float fBlendFactor=0 , uint32 iSampleMask = 0xFFFFFFFF);
	virtual void Free() override;
};

NS_END