#include "CRenderTarget.h"
#include "CGameManager.h"
#include "CVIBuffer_Rect.h"
#include "CShader.h"


CRenderTarget::CRenderTarget(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
    : m_pDevice(pDevice), m_pDeviceContext(pContext), m_pRTV(nullptr), m_pSRV(nullptr), m_pTexture2D(nullptr), m_vClearColor{}, m_iWidth(), m_iHeight(), m_eFormat()
#ifdef _DEBUG
    , m_matWorld{}
#endif
{
#ifdef _DEBUG
    XMStoreFloat4x4(&m_matWorld, XMMatrixIdentity());
#endif
}

HRESULT CRenderTarget::Initialize(uint32 iWidth, uint32 iHeight, const Color& vColor, DXGI_FORMAT eFormat)
{
    m_iWidth = iWidth;
    m_iHeight = iHeight;
    m_eFormat = eFormat;
    m_vClearColor = vColor;

    if(FAILED(Ready_Texture2D()))
        return E_FAIL;

    if(FAILED(Ready_ShaderResourceView()))
        return E_FAIL;
     

    if (FAILED(Ready_RenderTargetView()))
        return E_FAIL;
       
    return S_OK;
}

HRESULT CRenderTarget::Ready_Texture2D()
{
    D3D11_TEXTURE2D_DESC tDesc{};
    tDesc.Width = m_iWidth;
    tDesc.Height = m_iHeight;
    tDesc.BindFlags = D3D11_BIND_FLAG::D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_FLAG::D3D11_BIND_RENDER_TARGET;
    tDesc.Usage = D3D11_USAGE_DEFAULT;
    tDesc.CPUAccessFlags = 0;
    tDesc.Format = m_eFormat;
    tDesc.MiscFlags = 0;
    tDesc.SampleDesc.Count = 1;
    tDesc.SampleDesc.Quality = 0;
    tDesc.ArraySize = 1;
    tDesc.MipLevels = 1;


    if (FAILED(m_pDevice->CreateTexture2D(&tDesc, nullptr, &m_pTexture2D)))
        return E_FAIL;


    return S_OK;
}

HRESULT CRenderTarget::Ready_ShaderResourceView()
{
    return m_pDevice->CreateShaderResourceView(m_pTexture2D,nullptr,&m_pSRV);
}

HRESULT CRenderTarget::Ready_RenderTargetView()
{
    return m_pDevice->CreateRenderTargetView(m_pTexture2D,nullptr,&m_pRTV);
}

HRESULT CRenderTarget::Clear_RenderTargetView()
{
    m_pDeviceContext->ClearRenderTargetView(m_pRTV , reinterpret_cast<float*>(&m_vClearColor) );

    return S_OK;
}

HRESULT CRenderTarget::Bind_ShaderResource(const string& strBindTexName, CShader* pShader)
{
    return pShader->Set_GPU_Texture(strBindTexName, m_pSRV);
}




CRenderTarget* CRenderTarget::Create(uint32 iWidth, uint32 iHeight, const Color& vColor, DXGI_FORMAT eFormat, ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
    CRenderTarget* pRenderTarget = new CRenderTarget(pDevice,pContext);

    if (FAILED(pRenderTarget->Initialize(iWidth, iHeight,vColor, eFormat)))
    {
        Safe_Release(pRenderTarget);
        MSG_BOX("Render Target View is Failed To Create");
        return nullptr;
    }

    return pRenderTarget;
}

void CRenderTarget::Free()
{
    __super::Free();

    Safe_Release(m_pSRV);
    Safe_Release(m_pRTV);
    Safe_Release(m_pTexture2D);
}




#ifdef _DEBUG
HRESULT CRenderTarget::Ready_Debug(float fX, float fY, float fSizeX, float fSizeY)
{
    D3D11_VIEWPORT tOriginViewPort = CGameManager::GetInstance()->GraphicDevice_Get_OriginViewPort();

    XMStoreFloat4x4(&m_matWorld, XMMatrixScaling(fSizeX, fSizeY, 1.f) * XMMatrixTranslation(fX - tOriginViewPort.Width * 0.5f, -fY + tOriginViewPort.Height * 0.5f, 0.1f));

    return S_OK;
}
HRESULT CRenderTarget::Render(CShader* pShader, CVIBuffer_Rect* pBuffer)
{
    NULLPTR_RETURN_EFAIL(pShader); NULLPTR_RETURN_EFAIL(pBuffer);

    /* 내 월드행렬 던져주기 */
    pShader->Set_GPU_Transform(m_matWorld);
    /* 내가가진 RenderTargte에 그려진 ShaderResourceView를 텍스처 바인등으로 던져준다 */
    pShader->Set_GPU_Texture(m_pSRV);
    
    pShader->Apply_Pass("Debug");

    pBuffer->Draw();

    return S_OK;
}
#endif