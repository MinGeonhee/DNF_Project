#pragma once
#include "CBase.h"
#include "ConstantBufferData.h"

NS_BEGIN(Engine)


template<typename T>
class  CConstantBuffer final:
    public CBase
{
private:
	explicit	CConstantBuffer(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
		: m_pDevice(pDevice) , m_pConstantBuffer(nullptr) , m_pDeviceContext(pContext)
	{
	}
	virtual	~CConstantBuffer() {}
private:
	HRESULT	Initialize()
	{

		D3D11_BUFFER_DESC	tDesc{};
		tDesc.ByteWidth = sizeof(T);
		tDesc.Usage = D3D11_USAGE_DYNAMIC;
		tDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		tDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		tDesc.StructureByteStride = 0;
		tDesc.MiscFlags = 0;

			
		if (FAILED(m_pDevice->CreateBuffer(&tDesc, nullptr, m_pConstantBuffer.GetAddressOf())))
			return E_FAIL;


		return S_OK;
	}
public:
	ConstantBuffer* GetConstantBufferPtr()  const{ return m_pConstantBuffer.Get(); }
	ConstantBuffer** GetConstantBufferPPtr()  const{ return m_pConstantBuffer.GetAddressOf(); }


	HRESULT	CopyData(const T& tData)
	{
		D3D11_MAPPED_SUBRESOURCE subResource{};

		if (FAILED(m_pDeviceContext->Map(m_pConstantBuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &subResource)))
			return E_FAIL;

		::memcpy(subResource.pData, &tData , sizeof(T));

		m_pDeviceContext->Unmap(m_pConstantBuffer.Get(), 0);

		return S_OK;
	}
public:
	HRESULT	SetConstantBuffer(SHADER_TYPE eShaderType, uint32 iSlot)
	{
		if ( SHADER_TYPE::VERTEX == eShaderType)
			m_pDeviceContext->VSSetConstantBuffers(iSlot, 1 , m_pConstantBuffer.GetAddressOf());
		else if (SHADER_TYPE::PIXEL == eShaderType)
			m_pDeviceContext->PSSetConstantBuffers(iSlot, 1, m_pConstantBuffer.GetAddressOf());
		else
			return E_FAIL;

		return S_OK;
	}
private:
	ComPtr<ConstantBuffer>		m_pConstantBuffer;
private:
	ComPtr<Device>				m_pDevice;
	ComPtr<DeviceContext>		m_pDeviceContext;
public:
	static CConstantBuffer* Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	{
		CConstantBuffer* pConstantBuffer = new CConstantBuffer(pDevice, pContext);

		if (FAILED(pConstantBuffer->Initialize()))
		{
			Safe_Release(pConstantBuffer);
			MSG_BOX("ConstantBuffer is failed to Create");
			return nullptr;
		}

		return pConstantBuffer;
	}
	virtual void Free()
	{
		__super::Free();

		/* CConstantBuffer::Free()*/
	}
};



NS_END