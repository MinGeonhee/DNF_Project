#include "pch.h"
#include "CMainApp.h"
#include "CGameManager.h"
#include "Packet.h"
#include "CTestWorld.h"

USING(Client)
USING(Engine)

CMainApp::CMainApp()
	: m_pGameManager(nullptr), m_pDevice(nullptr), m_pContext(nullptr)
{
}

CMainApp::~CMainApp()
{
}

HRESULT CMainApp::Initialize()
{
	m_pGameManager = CGameManager::GetInstance();
	Safe_AddRef(m_pGameManager);

	m_EngineDesc.tGameObjectManager_Desc.iTotalSceneNum = Cast_Uint(SCENEID::END);
	m_EngineDesc.tPrototypeManager_Desc.iTotalSceneNum = Cast_Uint(SCENEID::END);

	m_EngineDesc.tGraphicDevice_Desc.hWnd = g_hWnd;
	m_EngineDesc.tGraphicDevice_Desc.hInst = g_hInst;
	m_EngineDesc.tGraphicDevice_Desc.iWinSizeX = WINCX;
	m_EngineDesc.tGraphicDevice_Desc.iWinSizeY = WINCY;
	m_EngineDesc.tGraphicDevice_Desc.eWindowMode = WINMODE::WIN;

	m_EngineDesc.tCollisionManager_Desc.iMaxColliderGroupID = Cast_Uint(COLLIDER_GROUP_ID::END);

	if (FAILED(m_pGameManager->Initialize_Engine(m_EngineDesc, &m_pDevice, &m_pContext)))
		return E_FAIL;

	if (FAILED(m_pGameManager->Reaydy_Default(m_pDevice, m_pContext)))
		return E_FAIL;

	/* server off = keep running offline (values are sent once a connection exists) */
	m_pGameManager->Net_Connect(Net::DEFAULT_SERVER_IP, Proto::SERVER_PORT);

	m_pTestWorld = CTestWorld::Create(m_pDevice, m_pContext);
	NULLPTR_RETURN_EFAIL(m_pTestWorld);

	return S_OK;
}

void CMainApp::Update(float DT)
{
	m_pGameManager->Pre_Update_Engine(DT);

	m_pGameManager->Update_Engine(DT);
	m_pTestWorld->Update(DT);
	m_pGameManager->Late_Update_Engine(DT);
	m_pGameManager->Add_RenderGroup();
}

HRESULT CMainApp::Render()
{
	m_pGameManager->GraphicDevice_RenderBegin(COLOR_BLACK);

	m_pGameManager->Draw();

	m_pTestWorld->Render();

	m_pGameManager->EndFrame();

	return S_OK;
}

CMainApp* CMainApp::Create()
{
	CMainApp* Obj = new CMainApp;

	if (FAILED(Obj->Initialize()))
	{
		Safe_Release(Obj);
		return nullptr;
	}

	return Obj;
}

void CMainApp::Free()
{
	__super::Free();

	Safe_Release(m_pTestWorld);

	m_pGameManager->Release_Manager();

	Safe_Release(m_pGameManager);
}
