#pragma once
#include "CBase.h"

NS_BEGIN(Engine)

class ENGINE_DLL CInputLayout : public CBase
{
private:
	explicit CInputLayout(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual ~CInputLayout() {}
public:
	CONST D3D11_INPUT_ELEMENT_DESC& Get_InputElementDesc()	CONST	{return m_tElementDesc; }
	CONST uint32&					Get_TotalElementNum()	CONST	{return m_iTotalElementNum; }
	
private:
	HRESULT			Initialize(const D3D11_INPUT_ELEMENT_DESC* tDesc, uint32 iCount , const D3DX11_PASS_DESC& tPassDesc);
public:
	HRESULT			SetInputLayout()
	{
		m_pDeviceContext->IASetInputLayout(m_pInputLayout.Get());
		return S_OK;
	}
private:
	ComPtr<InputLayout>		 m_pInputLayout;
	ComPtr<Device>			 m_pDevice;
	ComPtr<DeviceContext>	 m_pDeviceContext;
protected:
	D3D11_INPUT_ELEMENT_DESC m_tElementDesc;
	uint32					 m_iTotalElementNum;
public:
	static CInputLayout* Create(const D3D11_INPUT_ELEMENT_DESC* tDesc, uint32 iCount , const D3DX11_PASS_DESC& tPassDes ,ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual void Free();
};


NS_END