#include "CInputLayout.h"


CInputLayout::CInputLayout(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: m_pDevice(pDevice), m_pDeviceContext(pContext), m_iTotalElementNum(0), m_tElementDesc{}
{
}

HRESULT CInputLayout::Initialize(const D3D11_INPUT_ELEMENT_DESC* tDesc, uint32 iCount, const D3DX11_PASS_DESC& tPassDesc)
{
	HRESULT hr = { E_FAIL };

	hr = (m_pDevice->CreateInputLayout(
		tDesc, iCount, tPassDesc.pIAInputSignature, tPassDesc.IAInputSignatureSize, m_pInputLayout.GetAddressOf()
	));


	m_tElementDesc = *tDesc;
	m_iTotalElementNum = iCount;

	return hr;
}


CInputLayout* CInputLayout::Create(const D3D11_INPUT_ELEMENT_DESC* tDesc, uint32 iCount, const D3DX11_PASS_DESC& tPassDes, ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
	CInputLayout* pInputLayout = new CInputLayout(pDevice, pContext);

	if (FAILED(pInputLayout->Initialize(tDesc, iCount, tPassDes)))
	{
		Safe_Release(pInputLayout);
		MSG_BOX("InputLayout is failed to Create");
		return nullptr;
	}

	return pInputLayout;
}

void CInputLayout::Free()
{
	__super::Free();

	/* CInputLayout::Free()*/
}