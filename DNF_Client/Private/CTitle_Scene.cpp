#include "pch.h"
#include "CTitle_Scene.h"
#include "CTestWorld.h"
#include "CGameManager.h"
#include "CLoader.h"
#include "CCharacter.h"

USING(Client)
USING(Engine)

CTitle_Scene::CTitle_Scene(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CScene(pDevice, pContext), m_pTestWorld(nullptr)
{
	m_tSceneInfo.iSceneID = Cast_Int(SCENEID::TITLE);
	m_tSceneInfo.eStackType = SCENE_STACK_TYPE::REPLACE;
	m_tSceneInfo.ePopFlag = SCENE_POPFLAG::Scene_Pop_Default;
	m_tSceneInfo.eRenderFlag = SCENE_RENDER_FALG::Scene_Render_OnlyThisScene;
}

HRESULT CTitle_Scene::Initialize(const CreateScene_Desc& tCreateSceneDesc)
{
	if (FAILED(__super::Initialize(tCreateSceneDesc)))
		return E_FAIL;

	/* 필요한 리소스와 프로토타입은 CLoader::Loading_Title 이 이미 올려 둔 상태 */
	m_pTestWorld = CTestWorld::Create(m_pDevice, m_pDeviceContext);
	NULLPTR_RETURN_EFAIL(m_pTestWorld);

	/* [테스트] 제국기사를 화면 가운데(Transform 기본값)에 세워 둠. 입힐 아바타는 character.json 그대로 */
	CCharacter::CLONE_DESC tPlayerDesc{};
	tPlayerDesc.GameObect_Desc_strGameObjectName	= L"Player";
	tPlayerDesc.eCharacterType						= CHARACTER_TYPE::Player;
	for (const CLoader::AVATAR_LAYER& tLayer : CLoader::Read_CharacterData(L"../../Data/Character/Imperialknight.character.json"))
		tPlayerDesc.umapAvatarLayerData[tLayer.eType].emplace_back(tLayer.wstrSheetTag, tLayer.iDepth);

	CCharacter* pPlayer = static_cast<CCharacter*>(m_pGameManager->GameObjectManager_Add_GameObject_ByGlobalProto(
		L"Proto_GameObject_Character_Imperialknight", L"Layer_Player", &tPlayerDesc, Cast_Uint(SCENEID::TITLE)));
	NULLPTR_RETURN_EFAIL(pPlayer);
	pPlayer->Play_Clip(L"Idle");

	return S_OK;
}

void CTitle_Scene::Update(float DT)
{
	CScene::Update(DT);

	m_pTestWorld->Update(DT);
}

HRESULT CTitle_Scene::Render()
{
	return m_pTestWorld->Render();
}

void CTitle_Scene::Ready_CollisionTable()
{
}

std::string CTitle_Scene::GetSceneName()
{
	return "Title";
}

CTitle_Scene* CTitle_Scene::Create(const CreateScene_Desc& tCreateSceneDesc, ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
	CTitle_Scene* pScene = new CTitle_Scene(pDevice, pContext);

	if (FAILED(pScene->Initialize(tCreateSceneDesc)))
	{
		MSG_BOX("CTitle_Scene is failed to Create");
		Safe_Release(pScene);
		return nullptr;
	}

	return pScene;
}

void CTitle_Scene::Free()
{
	__super::Free();

	Safe_Release(m_pTestWorld);
}
