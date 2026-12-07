#include "pch.h"
#include "CTestWorld.h"
#include "CGameManager.h"
#include "CShader.h"
#include "CTexture.h"
#include "CSpriteAnimationComponent.h"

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

	/* Sprite Animation Component 생성 */
	CSpriteAnimationComponent* pProtoAnim = CSpriteAnimationComponent::Create(pDevice, pContext);
	NULLPTR_RETURN_EFAIL(pProtoAnim);
	if (FAILED(m_pGameManager->PrototypeManager_Add_Prototype_InGlobal(PROTOTYPE_TYPE::COMPONENT, L"Proto_Component_SpriteAnim", pProtoAnim)))
		return E_FAIL;

	/* Shader 생성 (리소스 매니저가 원본을 소유) */
	CShader* pShader = CShader::Create(L"../../DNF_Client/Bin/Shader/Shader_Sprite.hlsl", VTXPOSTEX().GetInputElementDesc().data(), VTXPOSTEX().GetInputElementDescSize(), pDevice, pContext);
	NULLPTR_RETURN_EFAIL(pShader);
	if (FAILED(m_pGameManager->ResourceManager_Add_Resource(L"Shader_Sprite", pShader)))
		return E_FAIL;

	/* Canvas 행렬을 넣을 때 쓰려고 같은 셰이더를 하나 더 잡아 둠 */
	m_pShader = pShader;
	Safe_AddRef(m_pShader);

	/* Texture 생성 (리소스 매니저가 원본을 소유) */
	CTexture* pTexture = CTexture::Create(L"../../Resource/Character/Imperialknight/Skin/frame_%03d.png", FRAME_COUNT, pDevice, pContext);
	NULLPTR_RETURN_EFAIL(pTexture);
	if (FAILED(m_pGameManager->ResourceManager_Add_Resource(L"Texture_Imperialknight_Skin", pTexture)))
		return E_FAIL;


	/* start somewhere random so two clients do not spawn on top of each other */
	srand(GetTickCount64());
	m_fPosX  = m_pGameManager->Net_Register<float>("Player.X", static_cast<float>(rand() % 600 - 300));
	m_fPosZ  = m_pGameManager->Net_Register<float>("Player.Z", static_cast<float>(rand() % 300 - 150));
	m_isLeft = m_pGameManager->Net_Register<bool>("Player.Left", false);
	m_isMove = m_pGameManager->Net_Register<bool>("Player.Move", false);

	m_pSpriteAnimCom = Make_Animator();
	NULLPTR_RETURN_EFAIL(m_pSpriteAnimCom);

	return S_OK;
}

CSpriteAnimationComponent* CTestWorld::Make_Animator()
{
	vector<CSpriteAnimator::CLIP> vecClip{
		CSpriteAnimator::CLIP{L"Idle", { 0, 1, 2, 3 }, 6.f},
		CSpriteAnimator::CLIP{L"Walk", { 10, 11, 12, 13, 14, 15, 16, 17 }, 12.f},
	};

	CSpriteAnimationComponent::SPRITE_ANIM_COM_DESC tDesc{ L"Texture_Imperialknight_Skin", L"Shader_Sprite", "Default", vecClip };

	CSpriteAnimationComponent* pAnim =
		static_cast<CSpriteAnimationComponent*>(m_pGameManager->PrototypeManager_Clone_Prototype_InGlobal(PROTOTYPE_TYPE::COMPONENT, L"Proto_Component_SpriteAnim", &tDesc));
	if (pAnim) pAnim->Play_Clip(L"Idle");

	return pAnim;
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

	m_pSpriteAnimCom->Play_Clip(m_isMove ? L"Walk" : L"Idle");
	m_pSpriteAnimCom->Update(DT);

	const vector<uint64_t>& vecPeers = m_pGameManager->Net_Get_Peers();

	/* 나간 접속자의 컴포넌트 정리 */
	for (auto iter = m_umapPeerAnims.begin(); iter != m_umapPeerAnims.end(); )
	{
		if (std::find(vecPeers.begin(), vecPeers.end(), iter->first) == vecPeers.end())
		{
			Safe_Release(iter->second);
			iter = m_umapPeerAnims.erase(iter);
		}
		else
			++iter;
	}

	for (uint64_t iKey : vecPeers)
	{
		auto iter = m_umapPeerAnims.find(iKey);
		if (iter == m_umapPeerAnims.end())
		{
			CSpriteAnimationComponent* pAnim = Make_Animator();
			if (!pAnim) continue;
			iter = m_umapPeerAnims.emplace(iKey, pAnim).first;
		}

		iter->second->Play_Clip(m_pGameManager->Net_Get<bool>(iKey, "Player.Move") ? L"Walk" : L"Idle");
		iter->second->Update(DT);
	}
}

HRESULT CTestWorld::Render()
{
	ComPtr<RTV>					pRTV = m_pGameManager->GraphicDevice_Get_RTV();
	ComPtr<DepthStencilView>	pDSV = m_pGameManager->GraphicDevice_Get_DSV();
	auto* pRawRTV = pRTV.Get();
	m_pContext->OMSetRenderTargets(1, &pRawRTV, pDSV.Get());
	m_pGameManager->GraphicDevice_Set_GPU_OriginViewPort();

	Float4x4 matCanvas{};
	XMStoreFloat4x4(&matCanvas, XMMatrixOrthographicLH(static_cast<float>(WINCX), static_cast<float>(WINCY), -DEPTH_RANGE, DEPTH_RANGE));
	if (FAILED(m_pShader->Set_GPU_Canvas(matCanvas)))
		return E_FAIL;

	/* no sorting : the depth buffer handles who is in front */
	if (FAILED(Draw_Character(m_pSpriteAnimCom, m_fPosX, m_fPosZ, m_isLeft)))
		return E_FAIL;

	for (auto& [iKey, pAnim] : m_umapPeerAnims)
		if (FAILED(Draw_Character(pAnim, m_pGameManager->Net_Get<float>(iKey, "Player.X"), m_pGameManager->Net_Get<float>(iKey, "Player.Z"),
			m_pGameManager->Net_Get<bool>(iKey, "Player.Left"))))
			return E_FAIL;

	return S_OK;
}

HRESULT CTestWorld::Draw_Character(CSpriteAnimationComponent* pAnim, float fX, float fZ, bool isLeft)
{
	NULLPTR_RETURN_EFAIL(pAnim);

	/* negative x scale = mirrored. The sheet is assumed to face right */
	Float4x4 matWorld{};
	XMStoreFloat4x4(&matWorld, XMMatrixScaling(isLeft ? -SPRITE_SIZE : SPRITE_SIZE, SPRITE_SIZE, 1.f) * XMMatrixTranslation(fX, fZ * FLOOR_RATIO, fZ));

	/* 주인(GameObject)이 없어서 컴포넌트의 Render() 대신, 행렬을 직접 넘기는 Render_Sprite를 씀 */
	return pAnim->Render_Sprite(matWorld, pAnim->Get_Frame());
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

	for (auto& [iKey, pAnim] : m_umapPeerAnims)
		Safe_Release(pAnim);
	m_umapPeerAnims.clear();

	Safe_Release(m_pSpriteAnimCom);
	Safe_Release(m_pShader);
}
