#include "pch.h"
#include "CToolSpriteRenderer.h"

#include "CGameManager.h"
#include "CShader.h"
#include "CVIBuffer_Rect.h"

USING(Tool)

namespace
{
	// 실행 위치(Default 또는 Bin) 기준. 두 폴더 깊이가 같아 "../Bin/"이면 어느 쪽에서도 같은 파일이다
	constexpr const wchar_t*	SHADER_PATH = L"../Bin/Shader/Shader_ToolSprite.hlsl";
	constexpr const char*		PASS_SPRITE = "Sprite";
	constexpr const char*		PASS_COLOR	= "Color";
	constexpr const char*		VAR_UV_RECT	= "g_vUVRect";
}

HRESULT CToolSpriteRenderer::Initialize(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, Engine::CGameManager* pGameManager)
{
	NULLPTR_RETURN_EFAIL(pGameManager);
	m_pContext = pContext;
	m_pGameManager = pGameManager;

	m_pShader = CShader::Create(SHADER_PATH, VTXPOSTEX().GetInputElementDesc().data(), VTXPOSTEX().GetInputElementDescSize(), pDevice, pContext);
	NULLPTR_RETURN_EFAIL(m_pShader);
	// 엔진 공통 변수에 없는 툴 셰이더 변수는 등록해야 Set_GPU_Vector로 찾을 수 있다
	if (FAILED(m_pShader->Add_EffectVariable(EFFECT_VAL_TYPE::VECTOR, VAR_UV_RECT)))
		return E_FAIL;

	m_pVIBuffer = CVIBuffer_Rect::Create(pDevice, pContext);
	NULLPTR_RETURN_EFAIL(m_pVIBuffer);

	return S_OK;
}

HRESULT CToolSpriteRenderer::Begin(float fCenterX, float fCenterY, float fZoom)
{
	// 엔진 Draw가 다른 렌더 타깃(디퍼드 MRT)을 남겼을 수 있어 백버퍼를 다시 잡는다 (클라이언트 CTestWorld와 같은 방식)
	ComPtr<RTV>					pRTV = m_pGameManager->GraphicDevice_Get_RTV();
	ComPtr<DepthStencilView>	pDSV = m_pGameManager->GraphicDevice_Get_DSV();
	ID3D11RenderTargetView*		pRawRTV = pRTV.Get();
	m_pContext->OMSetRenderTargets(1, &pRawRTV, pDSV.Get());
	if (FAILED(m_pGameManager->GraphicDevice_Set_GPU_OriginViewPort()))
		return E_FAIL;

	m_fZoom = (std::max)(fZoom, 0.01f);

	// 월드(y 아래가 +) → 화면 가운데 기준, 확대, y 뒤집기(직교 투영은 y 위가 +) → 직교 투영
	const D3D11_VIEWPORT& tViewport = m_pGameManager->GraphicDevice_Get_OriginViewPort();
	const XMMATRIX matCanvas = XMMatrixTranslation(-fCenterX, -fCenterY, 0.f)
		* XMMatrixScaling(m_fZoom, -m_fZoom, 1.f)
		* XMMatrixOrthographicLH(tViewport.Width, tViewport.Height, -1.f, 1.f);

	Float4x4 tCanvas{};
	XMStoreFloat4x4(&tCanvas, matCanvas);
	return m_pShader->Set_GPU_Canvas(tCanvas);
}

HRESULT CToolSpriteRenderer::Draw_Sprite(const TOOL_SPRITE_DRAW& tDraw)
{
	NULLPTR_RETURN_EFAIL(tDraw.pSRV);

	if (FAILED(m_pShader->Set_GPU_Vector(tDraw.vUVRect, VAR_UV_RECT)))
		return E_FAIL;
	if (FAILED(m_pShader->Set_GPU_Texture(tDraw.pSRV)))
		return E_FAIL;
	if (FAILED(m_pShader->Set_GPU_Color(Color(1.f, 1.f, 1.f, tDraw.fAlpha))))
		return E_FAIL;

	// 크기와 위치는 엔진 CSpriteSheet가 계산한 월드를 그대로 쓴다
	if (FAILED(m_pShader->Set_GPU_Transform(tDraw.matWorld)))	return E_FAIL;
	if (FAILED(m_pShader->Apply_Pass(PASS_SPRITE)))				return E_FAIL;
	if (FAILED(m_pVIBuffer->Bind_Resource()))					return E_FAIL;

	return m_pVIBuffer->Draw();
}

HRESULT CToolSpriteRenderer::Draw_Rect(float fX, float fY, float fWidth, float fHeight, const Color& vColor)
{
	if (FAILED(m_pShader->Set_GPU_Color(vColor)))
		return E_FAIL;

	return Draw_Quad(fX, fY, fWidth, fHeight, PASS_COLOR);
}

HRESULT CToolSpriteRenderer::Draw_Frame(float fX, float fY, float fWidth, float fHeight, const Color& vColor)
{
	// 화면 1픽셀 두께의 막대 네 개
	const float fLine = 1.f / m_fZoom;
	if (FAILED(Draw_Rect(fX, fY, fWidth, fLine, vColor)))						return E_FAIL;
	if (FAILED(Draw_Rect(fX, fY + fHeight - fLine, fWidth, fLine, vColor)))		return E_FAIL;
	if (FAILED(Draw_Rect(fX, fY, fLine, fHeight, vColor)))						return E_FAIL;
	return Draw_Rect(fX + fWidth - fLine, fY, fLine, fHeight, vColor);
}

HRESULT CToolSpriteRenderer::Draw_Cross(float fX, float fY, float fScreenSize, const Color& vColor)
{
	// (fX, fY)를 가운데로 가로, 세로 막대. 두께는 화면 3픽셀
	const float fLine = 3.f / m_fZoom;
	const float fHalf = fScreenSize / m_fZoom;
	if (FAILED(Draw_Rect(fX - fHalf, fY - fLine * 0.5f, fHalf * 2.f, fLine, vColor)))
		return E_FAIL;
	return Draw_Rect(fX - fLine * 0.5f, fY - fHalf, fLine, fHalf * 2.f, vColor);
}

HRESULT CToolSpriteRenderer::Draw_Quad(float fX, float fY, float fWidth, float fHeight, const char* pPass)
{
	// 사각형 버퍼는 가운데 원점의 1x1 (위쪽 정점 y = +0.5, v = 0).
	// 월드는 y 아래가 +라 세로 크기를 음수로 줘야 v = 0이 위쪽(작은 y)에 온다
	const XMMATRIX matWorld = XMMatrixScaling(fWidth, -fHeight, 1.f)
		* XMMatrixTranslation(fX + fWidth * 0.5f, fY + fHeight * 0.5f, 0.f);

	Float4x4 tWorld{};
	XMStoreFloat4x4(&tWorld, matWorld);
	if (FAILED(m_pShader->Set_GPU_Transform(tWorld)))	return E_FAIL;
	if (FAILED(m_pShader->Apply_Pass(pPass)))			return E_FAIL;
	if (FAILED(m_pVIBuffer->Bind_Resource()))			return E_FAIL;

	return m_pVIBuffer->Draw();
}

CToolSpriteRenderer* CToolSpriteRenderer::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, Engine::CGameManager* pGameManager)
{
	CToolSpriteRenderer* pInstance = new CToolSpriteRenderer();

	if (FAILED(pInstance->Initialize(pDevice, pContext, pGameManager)))
	{
		Safe_Release(pInstance);
		return nullptr;
	}

	return pInstance;
}

void CToolSpriteRenderer::Free()
{
	__super::Free();

	Safe_Release(m_pVIBuffer);
	Safe_Release(m_pShader);
}
