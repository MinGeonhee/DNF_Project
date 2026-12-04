#include "CScreenShot.h"
#include "DirectXTex.h"
#include "DirectXTex.inl"
#include <wincodec.h>   


uint32 CScreenShot::m_iScreenShotNum = 0;

 
CScreenShot::CScreenShot(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: m_pDevice(pDevice) , m_pDeviceContext(pContext)
{

}

ComPtr<ID3D11Texture2D> CScreenShot::Get_ScreenShot_Textre2D()
{
	return m_pTexture2D;
}

HRESULT CScreenShot::Save_ScreenShot(const wstring& wstrFilePath)
{
	ID3D11Texture2D* pSaveTexture2D{ nullptr };

	D3D11_TEXTURE2D_DESC tDesc{};
	m_pTexture2D->GetDesc(&tDesc);


	tDesc.Usage = D3D11_USAGE_STAGING;
	tDesc.BindFlags = 0;
	tDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;

	if (FAILED(m_pDevice->CreateTexture2D(&tDesc, nullptr, &pSaveTexture2D)))
		return E_FAIL;
	NULLPTR_RETURN_EFAIL(pSaveTexture2D);

	m_pDeviceContext->CopyResource(pSaveTexture2D, m_pTexture2D.Get());
	if (pSaveTexture2D == nullptr) return E_FAIL;
	NULLPTR_RETURN_EFAIL(pSaveTexture2D);


	ScratchImage image{};
	if (FAILED(DirectX::CaptureTexture(m_pDevice.Get(), m_pDeviceContext.Get(), pSaveTexture2D, image)))
		return E_FAIL;

	wstring wstr = wstrFilePath + L"ScreenShot" + to_wstring(m_iScreenShotNum++) + L".jpg";

	const GUID containerFormat = GUID_ContainerFormatJpeg;  // PNG로 저장
	if (FAILED(DirectX::SaveToWICFile(*image.GetImage(0, 0, 0), WIC_FLAGS_NONE, containerFormat, wstr.c_str())))
		return E_FAIL;

	return S_OK;
}

HRESULT CScreenShot::Initialize(ComPtr<ID3D11Texture2D> pTexture2D)
{
	/* 매개변수로 받아온 랜더타겟 뷰에 있는 리소스를 받아온다 => Texture 의 부모객체이다 */
/* RTV 에서 GetResource로 해서 얻은 Texture2D의 플래그값은 D3D11_USAGE_DEFAULT , CPUAccessFlags = 0 으로*/
/* CPU에서 접근이 불가능하도록 디폴트값으로 되어있다.*/
/* 접근 가능하게하고싶다면 플래그값을 조정해서 새로운 Texture2D를 만들어서 저장해주자 */
/* Staging 을 사용할경우 CPU에서 접근가능하도록 CopyResource를 해줘야한다. */
/* Staging 은 CPU 접근 메모리를 이미 가지고는 있지만 GPU 데이터는 기본적으로 그 안에 들어있지 않다 */
/* CopyResourceData를 호출해줘야 GPU 메모리의 내용을 복사해올 수 있는거다 */

/* Dynamice은 CPU가 접근 가능한 메모리공간에 할당이 되기때문에 자동으로 Map을쓰면 접근가능해지고 */
/* GPU에서는 이 메모리 공간을 내부적으로 복사해서 유지하게 된다. 즉 GPU에서 직접 접근이 아니라 카피해서 들고있는 것*/

	NULLPTR_RETURN_EFAIL(pTexture2D);

	CD3D11_TEXTURE2D_DESC tDesc{};

	pTexture2D->GetDesc(&tDesc);

	/* 바인드값은 이대로 두기 */
	tDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	tDesc.Usage = D3D11_USAGE::D3D11_USAGE_DEFAULT;
	tDesc.CPUAccessFlags = 0;
	tDesc.MiscFlags = 0;


	if (FAILED(m_pDevice->CreateTexture2D(&tDesc, nullptr, m_pTexture2D.GetAddressOf())))
		return E_FAIL;

	/* 리소스 카피 */
	m_pDeviceContext->CopyResource(m_pTexture2D.Get(), pTexture2D.Get());

	return S_OK;
}

CScreenShot* CScreenShot::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, ComPtr<ID3D11Texture2D> pTexture2D)
{
	CScreenShot* pScreenShot = new CScreenShot(pDevice, pContext);

	if (FAILED(pScreenShot->Initialize(pTexture2D)))
	{
		Safe_Release(pScreenShot);
		MSG_BOX("ScreenShot is failed to Create");
		return nullptr;
	}

	return pScreenShot;
}

void CScreenShot::Free()
{
	__super::Free();

	/* ScreenShot::Free() */
}


