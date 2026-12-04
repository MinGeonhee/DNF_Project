#include "pch.h"
#include "CTestWorld.h"
#include "CGameManager.h"
#include "CShader.h"
#include "CTexture.h"
#include "CVIBuffer_Rect.h"

USING(Client)
USING(Engine)

namespace
{
	constexpr uint32	FRAME_COUNT = 18;		/* only what the clips below use (0 ~ 17 of 150) */
	constexpr float		SPRITE_SIZE = 500.f;	/* every frame is 500 x 500 */
	constexpr float		FLOOR_RATIO = 0.5f;		/* how flat the floor looks : screen y = z * ratio */
	constexpr float		DEPTH_RANGE = 5000.f;	/* floor z is expected inside -range ~ +range */
	constexpr float		SPEED_X = 250.f;
	constexpr float		SPEED_Z = 180.f;
}

CTestWorld::CTestWorld()
{
}

HRESULT CTestWorld::Initialize(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
	m_pGameManager = CGameManager::GetInstance();
	m_pContext = pContext;

	m_pShader = CShader::Create(L"../../DNF_Client/Bin/Shader/Shader_Sprite.hlsl",
		VTXPOSTEX().GetInputElementDesc().data(), VTXPOSTEX().GetInputElementDescSize(), pDevice, pContext);
	NULLPTR_RETURN_EFAIL(m_pShader);

	m_pTexture = CTexture::Create(L"../../Resource/Character/Imperialknight/Skin/frame_%03d.png", FRAME_COUNT, pDevice, pContext);
	NULLPTR_RETURN_EFAIL(m_pTexture);

	m_pVIBuffer = CVIBuffer_Rect::Create(pDevice, pContext);
	NULLPTR_RETURN_EFAIL(m_pVIBuffer);

	/* start somewhere random so two clients do not spawn on top of each other */
	srand(GetTickCount());
	m_fPosX  = m_pGameManager->Net_Register<float>("Player.X", static_cast<float>(rand() % 600 - 300));
	m_fPosZ  = m_pGameManager->Net_Register<float>("Player.Z", static_cast<float>(rand() % 300 - 150));
	m_isLeft = m_pGameManager->Net_Register<bool>("Player.Left", false);
	m_isMove = m_pGameManager->Net_Register<bool>("Player.Move", false);

	m_Anim = Make_Animator();

	return S_OK;
}

CSpriteAnimator CTestWorld::Make_Animator() const
{
	CSpriteAnimator Anim;
	Anim.Add_Clip("Idle", 0, 3, 6.f);
	Anim.Add_Clip("Walk", 10, 17, 12.f);
	Anim.Play_Clip("Idle");
	return Anim;
}

void CTestWorld::Update(float DT)
{
	/* mine : arrow keys, only while this window is focused */
	float fDirX{ 0.f }, fDirZ{ 0.f };
	if (GetForegroundWindow() == g_hWnd)
	{
		if (GetAsyncKeyState(VK_LEFT) & 0x8000)		fDirX -= 1.f;
		if (GetAsyncKeyState(VK_RIGHT) & 0x8000)	fDirX += 1.f;
		if (GetAsyncKeyState(VK_UP) & 0x8000)		fDirZ += 1.f;
		if (GetAsyncKeyState(VK_DOWN) & 0x8000)		fDirZ -= 1.f;
	}

	m_fPosX += fDirX * SPEED_X * DT;
	m_fPosZ += fDirZ * SPEED_Z * DT;
	if (fDirX != 0.f) m_isLeft = fDirX < 0.f;
	m_isMove = fDirX != 0.f || fDirZ != 0.f;

	m_Anim.Play_Clip(m_isMove ? "Walk" : "Idle");
	m_Anim.Update(DT);

	/* others : drop the ones that left, create the ones that joined, animate from their synced state */
	const vector<uint64_t>& vecPeers = m_pGameManager->Net_Get_Peers();

	for (auto iter = m_umapPeerAnims.begin(); iter != m_umapPeerAnims.end(); )
		iter = std::find(vecPeers.begin(), vecPeers.end(), iter->first) == vecPeers.end() ? m_umapPeerAnims.erase(iter) : std::next(iter);

	for (uint64_t iKey : vecPeers)
	{
		auto iter = m_umapPeerAnims.find(iKey);
		if (iter == m_umapPeerAnims.end())
			iter = m_umapPeerAnims.emplace(iKey, Make_Animator()).first;

		iter->second.Play_Clip(m_pGameManager->Net_Get<bool>(iKey, "Player.Move") ? "Walk" : "Idle");
		iter->second.Update(DT);
	}
}

HRESULT CTestWorld::Render()
{
	/* back buffer + depth buffer, full viewport (whatever the engine passes left bound) */
	ComPtr<RTV>					pRTV = m_pGameManager->GraphicDevice_Get_RTV();
	ComPtr<DepthStencilView>	pDSV = m_pGameManager->GraphicDevice_Get_DSV();
	auto* pRawRTV = pRTV.Get();
	m_pContext->OMSetRenderTargets(1, &pRawRTV, pDSV.Get());
	m_pGameManager->GraphicDevice_Set_GPU_OriginViewPort();

	/* ortho : origin at the screen center, 1 unit = 1 pixel, y up.                          */
	/* depth = floor z : small z (front, lower on screen) is nearer, so it ends up on top    */
	Float4x4 matCanvas{};
	XMStoreFloat4x4(&matCanvas, XMMatrixOrthographicLH(static_cast<float>(WINCX), static_cast<float>(WINCY), -DEPTH_RANGE, DEPTH_RANGE));
	if (FAILED(m_pShader->Set_GPU_Canvas(matCanvas)))
		return E_FAIL;

	/* no sorting : the depth buffer handles who is in front */
	if (FAILED(Draw_Character(m_fPosX, m_fPosZ, m_isLeft, m_Anim.Get_Frame())))
		return E_FAIL;

	for (auto& [iKey, Anim] : m_umapPeerAnims)
		if (FAILED(Draw_Character(m_pGameManager->Net_Get<float>(iKey, "Player.X"), m_pGameManager->Net_Get<float>(iKey, "Player.Z"),
			m_pGameManager->Net_Get<bool>(iKey, "Player.Left"), Anim.Get_Frame())))
			return E_FAIL;

	return S_OK;
}

HRESULT CTestWorld::Draw_Character(float fX, float fZ, bool isLeft, uint32 iFrame)
{
	/* negative x scale = mirrored. The sheet is assumed to face right */
	Float4x4 matWorld{};
	XMStoreFloat4x4(&matWorld, XMMatrixScaling(isLeft ? -SPRITE_SIZE : SPRITE_SIZE, SPRITE_SIZE, 1.f) * XMMatrixTranslation(fX, fZ * FLOOR_RATIO, fZ));

	if (FAILED(m_pShader->Set_GPU_Transform(matWorld)))				return E_FAIL;
	if (FAILED(m_pTexture->Set_GPU_Texture(m_pShader, iFrame)))		return E_FAIL;
	if (FAILED(m_pShader->Apply_Pass("Default")))					return E_FAIL;
	if (FAILED(m_pVIBuffer->Bind_Resource()))						return E_FAIL;

	return m_pVIBuffer->Draw();
}

CTestWorld* CTestWorld::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
	CTestWorld* pInstance = new CTestWorld();

	if (FAILED(pInstance->Initialize(pDevice, pContext)))
	{
		Safe_Release(pInstance);
		MSG_BOX("CTestWorld is failed to Create");
		return nullptr;
	}

	return pInstance;
}

void CTestWorld::Free()
{
	__super::Free();

	Safe_Release(m_pVIBuffer);
	Safe_Release(m_pTexture);
	Safe_Release(m_pShader);
}
