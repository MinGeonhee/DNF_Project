#pragma once
#include "CRenderState.h"

NS_BEGIN(Engine)

class ENGINE_DLL CSamplerState : public CRenderState
{
private:
	explicit CSamplerState(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual ~CSamplerState() {}
private:
	HRESULT							Initialize(CONST D3D11_SAMPLER_DESC& tDesc);
public:
	virtual HRESULT					Set_GPU_RenderState()override;
	ComPtr<SamplerState>			Get_SamplerState()	{ return m_pSamplerStateCom; }
	const D3D11_SAMPLER_DESC&		Get_Desc()			{ return m_tSamplerState_Desc; }
	HRESULT							Set_GPU_SamplerState(SHADER_TYPE eShaderType , uint32 iSlot);
private:
	ComPtr<SamplerState>			m_pSamplerStateCom;
	D3D11_SAMPLER_DESC				m_tSamplerState_Desc;
public:
	static CSamplerState* Create(CONST D3D11_SAMPLER_DESC& tDesc, ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual void Free() override;
};



NS_END