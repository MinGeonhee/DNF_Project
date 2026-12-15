#include "pch.h"
#include "CTitle_Scene.h"
#include "CTestWorld.h"
#include "CGameManager.h"
#include "CCharacter.h"
#include "CDefaultCameraObject.h"
#include "CPiuArena.h"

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

	/* [테스트] 제국기사를 화면 가운데(Transform 기본값)에 세워 둠. 입은 아바타는 Avatar 프로토타입(character.json) 그대로 */
	CCharacter::CLONE_DESC tPlayerDesc{};
	tPlayerDesc.GameObect_Desc_strGameObjectName	= L"Player";
	tPlayerDesc.eCharacterType						= CHARACTER_TYPE::Player;
	tPlayerDesc.wstrStateMachineProtoTag				= L"Proto_Component_StateMachine_Player";
	tPlayerDesc.iStartState							= Cast_Uint(CHARACTER_STATE::Idle);

	CCharacter* pPlayer = static_cast<CCharacter*>(m_pGameManager->GameObjectManager_Add_GameObject_ByGlobalProto(
		L"Proto_GameObject_Character_Imperialknight", L"Layer_Player", &tPlayerDesc, Cast_Uint(SCENEID::TITLE)));
	NULLPTR_RETURN_EFAIL(pPlayer);
	m_pPlayer = pPlayer;

	/* 피우 보스방 (E2) : 서버 방을 받아 보스, 장판, 구슬, 원격 플레이어를 보여 주고 내 캐릭터를 판정 */
	CPiuArena::CLONE_DESC tArenaDesc{};
	tArenaDesc.GameObect_Desc_strGameObjectName	= L"PiuArena";
	tArenaDesc.pLocalPlayer						= pPlayer;
	tArenaDesc.iSceneID							= Cast_Uint(SCENEID::TITLE);
	m_pArena = m_pGameManager->GameObjectManager_Add_GameObject_ByGlobalProto(CPiuArena::PROTO_TAG, L"Layer_Arena", &tArenaDesc, Cast_Uint(SCENEID::TITLE));
	NULLPTR_RETURN_EFAIL(m_pArena);

	return S_OK;
}

void CTitle_Scene::OnEnter()
{
	__super::OnEnter();

	/* CMainApp이 만든 MainCamera가 보스방(CPiuArena)을 따라가게 함. 보스방이 플레이어 위치를 배경 그림 안으로 잘라 카메라 자리를 정함 */
	if (CDefaultCameraObject* pCamera = static_cast<CDefaultCameraObject*>(m_pGameManager->CameraManager_Get_Camera(L"MainCamera", UPDATE_MODE::DYNAMIC)))
		pCamera->Set_CameraType(CAMERA_TYPE::THIRDPERSON, m_pArena ? m_pArena : m_pPlayer);
}

void CTitle_Scene::OnExit()
{
	/* 카메라는 플레이어를 AddRef 없이 가리킴. 씬과 함께 플레이어가 사라지므로 대상을 비우고 자유 카메라로 돌림 */
	if (CDefaultCameraObject* pCamera = static_cast<CDefaultCameraObject*>(m_pGameManager->CameraManager_Get_Camera(L"MainCamera", UPDATE_MODE::DYNAMIC)))
		pCamera->Set_CameraType(CAMERA_TYPE::FREE);

	__super::OnExit();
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
