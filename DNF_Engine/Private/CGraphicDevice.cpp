#include "CGraphicDevice.h"

CGraphicDevice::CGraphicDevice()
    : m_pDevice{ nullptr }
    , m_pDeviceContext{ nullptr }
    , m_iWinSizeX{}, m_iWinSizeY{}
    , m_hInst(nullptr) , m_hWnd(nullptr)
    , m_tOriginViewPort{}
{

}

HRESULT CGraphicDevice::Initialize(const GraphicDevice_Desc& tDesc, ComPtr<ID3D11Device>* pDevice, ComPtr<ID3D11DeviceContext>* pContext)
{
    uint32      iFlag = 0;

#ifdef _DEBUG
    iFlag = D3D11_CREATE_DEVICE_DEBUG;
#endif
    D3D_FEATURE_LEVEL         FeatureLV;

    /* dx9 : 장치 초기화를 하기위한 설정을 쭈욱 하고나서 최종적으로 장치객체를 생성한다. */
    /* dx11 : 우선적으로 장치 객체를 생성하고 장치객체를 통해서 기타 초기화작업 및 설정을 해나간다. */

    /* 그래픽 장치를 초기화한다. */
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, 0, iFlag, nullptr, 0, D3D11_SDK_VERSION,&m_pDevice, &FeatureLV, &m_pDeviceContext)))
        return E_FAIL;

    /* SwapChain : 더블버퍼링. 전면과 후면버퍼를 번갈아가며 화면에 보여준다.(Present) */


    /* 스왑체인객체를 생성하였고 생성한 스왑체인 객체가 백버퍼를 내장한다. 백버퍼를 생성하기 위한 ID3D11Texture2D 만든거야. */
    /* 스왑체인 객체를 만들면서 백버퍼에 해당하는 ID3D11Texture2D객체를 만들어 스왑체인 객체가 내장한다. */
    if (FAILED(Ready_SwapChain(tDesc.hWnd, tDesc.eWindowMode, tDesc.iWinSizeX, tDesc.iWinSizeY)))
        return E_FAIL;

    /* 스왑체인이 들고 있는 텍스쳐 2D를 가져와서 이를 바탕으로 백버퍼 렌더타겟 뷰를 만든다.*/
    if (FAILED(Ready_BackBufferRenderTargetView()))
        return E_FAIL;

    if (FAILED(Ready_DepthStencilView(tDesc.iWinSizeX, tDesc.iWinSizeY)))
        return E_FAIL;

    /* 장치에 바인드해놓을 렌더 타겟들과 뎁스스텐실뷰를 세팅한다. */
    /* 장치는 동시에 최대 4->8개의 렌더타겟을 들고 있을 수 있다. */
    ID3D11RenderTargetView* pRTVs[] = {
       m_pBackBufferRTV.Get(),
    };

    /* 렌더타겟의 픽셀 수와 깊이스텐실버퍼의 픽셀수가 서로 다르다면 절대 렌더링이 불가능해진다. */
    m_pDeviceContext->OMSetRenderTargets(1, pRTVs,
        m_pDepthStencilView.Get());

    D3D11_VIEWPORT         ViewPortDesc;
    ZeroMemory(&ViewPortDesc, sizeof(D3D11_VIEWPORT));
    ViewPortDesc.TopLeftX = 0;
    ViewPortDesc.TopLeftY = 0;
    ViewPortDesc.Width = (float)tDesc.iWinSizeX;
    ViewPortDesc.Height = (float)tDesc.iWinSizeY;
    ViewPortDesc.MinDepth = 0.f;
    ViewPortDesc.MaxDepth = 1.f;

    m_pDeviceContext->RSSetViewports(1, &ViewPortDesc);

    *pDevice = nullptr;
    *pContext = nullptr;

    *pDevice = m_pDevice;
    *pContext = m_pDeviceContext;


    m_iWinSizeX = tDesc.iWinSizeX;
    m_iWinSizeY = tDesc.iWinSizeY;

    m_tOriginViewPort.TopLeftX = 0.f;
    m_tOriginViewPort.TopLeftY = 0.f;
    m_tOriginViewPort.Width = (float)m_iWinSizeX;
    m_tOriginViewPort.Height = (float)m_iWinSizeY;
    m_tOriginViewPort.MaxDepth = D3D11_MAX_DEPTH;
    m_tOriginViewPort.MinDepth = D3D11_MIN_DEPTH;


    m_hWnd = tDesc.hWnd;
    m_hInst = tDesc.hInst;

    return S_OK;
}

HRESULT CGraphicDevice::Clear_BackBuffer_View(const Float4* pClearColor)
{
    if (nullptr == m_pDeviceContext)
        return E_FAIL;

    /* DX9기준 : Clear함수는 백버퍼, 깊이스텐실버퍼를 한꺼번에 지운다.  */
    // m_pGraphic_Device->Clear(어떤 영역만큼 지울까, 어떤 것들을 지울까? , 뭘로 지울가. );   
    ID3D11RenderTargetView* pRTVs[] = { m_pBackBufferRTV.Get() };
    m_pDeviceContext->OMSetRenderTargets(1, pRTVs, m_pDepthStencilView.Get());
    /* 백버퍼를 초기화한다.  */
    m_pDeviceContext->ClearRenderTargetView(m_pBackBufferRTV.Get(), reinterpret_cast<const float*>(pClearColor));

    return S_OK;
}

HRESULT CGraphicDevice::Clear_DepthStencil_View()
{
    if (nullptr == m_pDeviceContext)
        return E_FAIL;

    m_pDeviceContext->ClearDepthStencilView(m_pDepthStencilView.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.f, 0);

    return S_OK;
}

HRESULT CGraphicDevice::Present()
{
    if (nullptr == m_pSwapChain)
        return E_FAIL;

    /* 전면 버퍼와 후면 버퍼를 교체하여 후면 버퍼를 전면으로 보여주는 역할을 한다. */
    /* 후면 버퍼를 직접 화면에 보여줄게. */
    /* measurement : vsync off keeps the GPU at its normal clock. 1 for normal play. */
    return m_pSwapChain->Present(1, 0);
}

void CGraphicDevice::Set_ScissorRectsOrigin()
{
    D3D11_RECT tRect;

    tRect.left = (LONG)m_tOriginViewPort.TopLeftX;
    tRect.top = (LONG)m_tOriginViewPort.TopLeftY;
    tRect.right = (LONG)tRect.left + (LONG)m_tOriginViewPort.Width;
    tRect.bottom = (LONG)tRect.top + (LONG)m_tOriginViewPort.Height;

    m_pDeviceContext->RSSetScissorRects(1, &tRect);
}

HRESULT CGraphicDevice::Set_GPU_OriginViewPort()
{
    m_pDeviceContext->RSSetViewports(1,&m_tOriginViewPort);

    return S_OK;
}


HRESULT CGraphicDevice::Ready_SwapChain(HWND hWnd, WINMODE isWindowed, uint32 iWinCX, uint32 iWinCY)
{
    ComPtr<IDXGIFactory2> pFactory;
    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory2), (void**)&pFactory)))
        return E_FAIL;

    /* 스왑체인을 생성한다. = 텍스쳐를 생성하는 행위 + 스왑하는 형태  */
    DXGI_SWAP_CHAIN_DESC1      SwapChain;
    ZeroMemory(&SwapChain, sizeof(DXGI_SWAP_CHAIN_DESC1));

    /* 백버퍼 == 텍스쳐 */
    /*텍스처(백버퍼 == ID3D11Texture2D)를 생성하는 행위*/
    SwapChain.Width = iWinCX;   /* 가로 픽셀 수 */
    SwapChain.Height = iWinCY;   /* 세로 픽셀 수 */

    /* float4(1.f, 1.f, 1.f, 1.f) */
    /* float4(1.f, 0.f, 0.f, 1.f) */

    //SwapChain.BufferDesc.Format = DXGI_FORMAT_B8G8R8X8_UNORM; /* 만든 픽셀하나의 데이터 정보 : 32BIT픽셀생성하되 부호가 없는 정규화된 수를 저장할께 */
    SwapChain.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    //DXGI_FORMAT_R8G8B8A8_UNORM : R8G8B8A8사용, Unsigned(양수) Norm(정규화) 사용,
                            //즉 0~1값으로만 표현

    //SwapChain.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED;
    SwapChain.Scaling = DXGI_SCALING_STRETCH;

    /* 스케치북에 사과를 그릴꺼야. */
    /* RENDER_TARGET : 그림을 당하는 대상. 스케치북 */
    SwapChain.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT ;
    SwapChain.BufferCount = 2;
    SwapChain.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

    DXGI_SWAP_CHAIN_FULLSCREEN_DESC fcDesc{};

    /*스왑하는 형태 : 모니터 주사율에 따라 조절해도 됨. */
    fcDesc.RefreshRate.Numerator = 60;
    fcDesc.RefreshRate.Denominator = 1;
    fcDesc.Windowed = static_cast<BOOL>(isWindowed);
    fcDesc.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED;
    fcDesc.Scaling = DXGI_MODE_SCALING_UNSPECIFIED;

    /* 멀티샘플링 : 안티얼라이징 (계단현상방지) */
    /* 나중에 후처리 렌더링 : 멀티샘플링 지원(x) */
    SwapChain.SampleDesc.Quality = 0;
    SwapChain.SampleDesc.Count = 1;


    //DXGI_SWAP_EFFECT_DISCARD
    /* 백버퍼라는 텍스처(ID3D11Texture2D)를 생성했다. */
    if (FAILED(pFactory->CreateSwapChainForHwnd(m_pDevice.Get(),hWnd,&SwapChain,&fcDesc,nullptr,m_pSwapChain.GetAddressOf())))
        return E_FAIL;

    OutputDebugString((L"My SwapEffect: " + std::to_wstring(SwapChain.SwapEffect) + L"\n").c_str());

    return S_OK;
}


HRESULT CGraphicDevice::Ready_BackBufferRenderTargetView()
{
    if (nullptr == m_pDevice)
        return E_FAIL;

    /* 내가 앞으로 사용 하기위한 용도의 텍스쳐를 생성하기위한 베이스 데이터를 가지고 있는 객체이다. */
    /* 내가 앞으로 사용 하기위한 용도의 텍스쳐 : ID3D11RenderTargetView, ID3D11ShaderResoureView, ID3D11DepthStencilView */
    ID3D11Texture2D* pBackBufferTexture = nullptr;

    /* 스왑체인이 들고있던 텍스처를 가져와봐. */
    if (FAILED(m_pSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&pBackBufferTexture)))
        return E_FAIL;

    /* 실제 렌더타겟용도로 사용할 수 있는 텍스쳐 타입(ID3D11RenderTargetView)의 객체를 생성ㅎ나다. */
    if (FAILED(m_pDevice->CreateRenderTargetView(pBackBufferTexture, nullptr, &m_pBackBufferRTV)))
        return E_FAIL;

    Safe_Release(pBackBufferTexture);

    return S_OK;
}

HRESULT CGraphicDevice::Ready_DepthStencilView(uint32 iWinCX, uint32 iWinCY)
{
    if (nullptr == m_pDevice)
        return E_FAIL;

    ID3D11Texture2D* pDepthStencilTexture = nullptr;

    D3D11_TEXTURE2D_DESC   TextureDesc;
    ZeroMemory(&TextureDesc, sizeof(D3D11_TEXTURE2D_DESC));

    /* 깊이 버퍼의 픽셀은 백버퍼의 픽셀과 갯수가 동일해야만 깊이 텍스트가 가능해진다. */
    /* 픽셀의 수가 다르면 아에 렌더링을 못함. */
    TextureDesc.Width = iWinCX;
    TextureDesc.Height = iWinCY;
    TextureDesc.MipLevels = 1;
    TextureDesc.ArraySize = 1;
    TextureDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;

    TextureDesc.SampleDesc.Quality = 0;
    TextureDesc.SampleDesc.Count = 1;

    /* 동적? 정적?  */
    TextureDesc.Usage = D3D11_USAGE_DEFAULT /* 정적 */;
    /* 추후에 어떤 용도로 바인딩 될 수 있는 View타입의 텍스쳐를 만들기위한 Texture2D입니까? */
    TextureDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL
        /*| D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE*/;
    TextureDesc.CPUAccessFlags = 0;
    TextureDesc.MiscFlags = 0;

    if (FAILED(m_pDevice->CreateTexture2D(&TextureDesc, nullptr, &pDepthStencilTexture)))
        return E_FAIL;

    /* RenderTargetView */
    /* ShaderResourceView */
    /* DepthStencilView */

    if (FAILED(m_pDevice->CreateDepthStencilView(pDepthStencilTexture, nullptr, &m_pDepthStencilView)))
        return E_FAIL;

    Safe_Release(pDepthStencilTexture);

    return S_OK;
}

CGraphicDevice* CGraphicDevice::Create( CONST GraphicDevice_Desc& tDesc, _Out_ ComPtr<ID3D11Device>* pDevice, _Out_ ComPtr<ID3D11DeviceContext>* pDeviceContextOut)
{
    CGraphicDevice* pInstance = new CGraphicDevice();

    if (FAILED(pInstance->Initialize(tDesc,pDevice, pDeviceContextOut)))
    {
        MSG_BOX("Failed to Created : CGraphicDevice");
        Safe_Release(pInstance);
    }

    return pInstance;
}

void CGraphicDevice::Free()
{
    m_pDeviceContext->ClearState();  
    m_pDeviceContext->Flush();

    m_pBackBufferRTV.Reset();
    m_pDepthStencilView.Reset();
    m_pSwapChain.Reset();

    m_pDeviceContext.Reset();

#if defined(DEBUG) || defined(_DEBUG)
    ID3D11Debug* d3dDebug;
    HRESULT hr = m_pDevice->QueryInterface(__uuidof(ID3D11Debug), reinterpret_cast<void**>(&d3dDebug));
    if (SUCCEEDED(hr))
    {
        OutputDebugStringW(L"----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- \r ");
        OutputDebugStringW(L"                                                                    D3D11 Live Object ref Count Checker \r ");
        OutputDebugStringW(L"----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- \r ");

        hr = d3dDebug->ReportLiveDeviceObjects(D3D11_RLDO_DETAIL);

        OutputDebugStringW(L"----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- \r ");
        OutputDebugStringW(L"                                                                    D3D11 Live Object ref Count Checker END \r ");
        OutputDebugStringW(L"----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- \r ");
    }
    if (d3dDebug != nullptr)            d3dDebug->Release();
#endif



    m_pDevice.Reset();
}
