#include "pch.h"
#include "CLoader.h"
#include "CGameManager.h"
#include "CShader.h"
#include "CTexture.h"
#include "CSpriteAnimation.h"
#include "CAvatar.h"
#include "CCharacter.h"

USING(Client)
USING(Engine)

CLoader::CLoader(ComPtr<Device> pDevice, ComPtr<DeviceContext> pDeviceContext)
	: m_pDevice(pDevice), m_pDeviceContext(pDeviceContext), m_isFinished(false)
	, m_pGameManager(CGameManager::GetInstance()), m_tCreateSceneInfo{}
	, m_iCurWorkCount(0), m_iMaxWorkCount(0)
{
}

HRESULT CLoader::Initialize(const CreateScene_Desc& tCreateSceneDesc)
{
	m_tCreateSceneInfo = tCreateSceneDesc;

	/* 로딩 스레드 시작. 끝나기를 기다리는 것은 Free 의 join */
	m_Thread = std::thread([this]() { Loading(); });

	return S_OK;
}

HRESULT CLoader::Loading()
{
	/* Device, Context 등 D11 관련 Com 객체를 이 스레드에서 쓰기 전에 반드시 초기화 */
	CoInitializeEx(nullptr, COINIT_MULTITHREADED);

	HRESULT hr = { E_FAIL };

	switch (static_cast<SCENEID>(m_tCreateSceneInfo.iNextSceneNum_ForLoading))
	{
	case Client::SCENEID::TITLE:
		hr = Loading_Title();
		break;
	default:
		break;
	}

	CoUninitialize();

	if (FAILED(hr))
	{
		MSG_BOX("Loader : Loading is failed");
		return E_FAIL;
	}

	m_isFinished = true;

	return S_OK;
}

HRESULT CLoader::Loading_Title()
{
	m_iMaxWorkCount = 5;

#pragma region Component Prototype

	/* 클립 표는 재생기 프로토타입이 가짐. TODO : Tool이 만든 json에서 읽어 오기 추후 작업 */
	CSpriteAnimation::PROTO_DESC tSpriteAnimDesc{};
	tSpriteAnimDesc.vecClip = {
		CLIP{ L"Idle", { 0, 1, 2, 3 }, 6.f },
		CLIP{ L"Walk", { 10, 11, 12, 13, 14, 15, 16, 17 }, 12.f },
	};

	CSpriteAnimation* pProtoAnim = CSpriteAnimation::Create(m_pDevice, m_pDeviceContext, &tSpriteAnimDesc);
	NULLPTR_RETURN_EFAIL(pProtoAnim);
	if (FAILED(m_pGameManager->PrototypeManager_Add_Prototype_InGlobal(PROTOTYPE_TYPE::COMPONENT, L"Proto_Component_SpriteAnim", pProtoAnim)))
		return E_FAIL;
	++m_iCurWorkCount;

#pragma endregion

#pragma region Resource

	/* 리소스 매니저가 원본을 소유 */
	CShader* pShader = CShader::Create(L"../../DNF_Client/Bin/Shader/Shader_Sprite.hlsl", VTXPOSTEX().GetInputElementDesc().data(), VTXPOSTEX().GetInputElementDescSize(), m_pDevice, m_pDeviceContext);
	NULLPTR_RETURN_EFAIL(pShader);
	if (FAILED(m_pGameManager->ResourceManager_Add_Resource(L"Shader_Sprite", pShader)))
		return E_FAIL;
	++m_iCurWorkCount;

	/* 지금 클립이 쓰는 0 ~ 17번만 올림 (전체는 150장) */
	CTexture* pTexture = CTexture::Create(L"../../Resource/Character/Imperialknight/Skin/frame_%03d.png", 18, m_pDevice, m_pDeviceContext);
	NULLPTR_RETURN_EFAIL(pTexture);
	if (FAILED(m_pGameManager->ResourceManager_Add_Resource(L"Texture_Imperialknight_Skin", pTexture)))
		return E_FAIL;
	++m_iCurWorkCount;

#pragma endregion

#pragma region GameObject Prototype

	/* 아바타 파츠. 부위와 텍스처는 Clone 할 때 정해지므로 프로토타입은 하나면 됨 */
	CAvatar* pProtoAvatar = CAvatar::Create(m_pDevice, m_pDeviceContext);
	NULLPTR_RETURN_EFAIL(pProtoAvatar);
	if (FAILED(m_pGameManager->PrototypeManager_Add_Prototype_InGlobal(PROTOTYPE_TYPE::GAMEOBJECT, L"Proto_GameObject_Avatar", pProtoAvatar)))
		return E_FAIL;
	++m_iCurWorkCount;

	/* 제국기사. 종류, 직업은 Clone 할 때 CLONE_DESC로 넘김 */
	CCharacter::PROTO_DESC tImperialknight{};
	tImperialknight.vecNeedAvatarType	= { CHARACTER_AVATAR_TYPE::Skin };

	CCharacter* pProtoCharacter = CCharacter::Create(m_pDevice, m_pDeviceContext, &tImperialknight);
	NULLPTR_RETURN_EFAIL(pProtoCharacter);
	if (FAILED(m_pGameManager->PrototypeManager_Add_Prototype_InGlobal(PROTOTYPE_TYPE::GAMEOBJECT, L"Proto_GameObject_Character_Imperialknight", pProtoCharacter)))
		return E_FAIL;
	++m_iCurWorkCount;

#pragma endregion

	return S_OK;
}

CLoader* CLoader::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pDeviceContext, const CreateScene_Desc& tCreateSceneDesc)
{
	CLoader* pLoader = new CLoader(pDevice, pDeviceContext);

	if (FAILED(pLoader->Initialize(tCreateSceneDesc)))
	{
		MSG_BOX("Loader is failed to Create");
		Safe_Release(pLoader);
	}

	return pLoader;
}

void CLoader::Free()
{
	/* 로딩 스레드가 끝날 때까지 기다린 뒤 정리 */
	if (m_Thread.joinable())
		m_Thread.join();

	__super::Free();
}
