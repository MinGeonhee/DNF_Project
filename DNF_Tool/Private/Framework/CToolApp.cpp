#include "pch.h"
#include "CToolApp.h"
#include "CGameManager.h"

USING(Tool)
USING(Engine)

CToolApp::CToolApp()
{
}

CToolApp::~CToolApp()
{
}

HRESULT CToolApp::Initialize()
{
	m_pGameManager = CGameManager::GetInstance();
	Safe_AddRef(m_pGameManager);

	m_tEngineDesc.tGameObjectManager_Desc.iTotalSceneNum = Cast_Uint(SCENEID::END);
	m_tEngineDesc.tPrototypeManager_Desc.iTotalSceneNum = Cast_Uint(SCENEID::END);

	m_tEngineDesc.tGraphicDevice_Desc.hWnd = g_hWnd;
	m_tEngineDesc.tGraphicDevice_Desc.hInst = g_hInst;
	m_tEngineDesc.tGraphicDevice_Desc.iWinSizeX = TOOL_WINCX;
	m_tEngineDesc.tGraphicDevice_Desc.iWinSizeY = TOOL_WINCY;
	m_tEngineDesc.tGraphicDevice_Desc.eWindowMode = WINMODE::WIN;

	m_tEngineDesc.tCollisionManager_Desc.iMaxColliderGroupID = Cast_Uint(COLLIDER_GROUP_ID::END);

	if (FAILED(m_pGameManager->Initialize_Engine(m_tEngineDesc, &m_pDevice, &m_pContext)))
		return E_FAIL;

	if (FAILED(m_pGameManager->Reaydy_Default(m_pDevice, m_pContext)))
		return E_FAIL;

	// 툴은 로컬 전용이므로 Net_Connect를 호출하지 않는다

	return S_OK;
}

void CToolApp::Update(float fTimeDelta)
{
	m_pGameManager->Pre_Update_Engine(fTimeDelta);
	m_pGameManager->Update_Engine(fTimeDelta);
	m_pGameManager->Late_Update_Engine(fTimeDelta);
	m_pGameManager->Add_RenderGroup();
}

HRESULT CToolApp::Render()
{
	m_pGameManager->GraphicDevice_RenderBegin(COLOR_BLACK);

	m_pGameManager->Draw();

	// EndFrame 안에서 Present 한다
	m_pGameManager->EndFrame();

	return S_OK;
}

CToolApp* CToolApp::Create()
{
	CToolApp* pInstance = new CToolApp;

	if (FAILED(pInstance->Initialize()))
	{
		MSG_BOX("Failed to Create : CToolApp");
		Safe_Release(pInstance);
		return nullptr;
	}

	return pInstance;
}

void CToolApp::Free()
{
	__super::Free();

	if (nullptr != m_pGameManager)
		m_pGameManager->Release_Manager();

	Safe_Release(m_pGameManager);
}
