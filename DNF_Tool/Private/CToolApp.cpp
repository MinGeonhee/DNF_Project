#include "pch.h"
#include "CToolApp.h"
#include "CGameManager.h"
#include "CToolShell.h"
#include "CEmptyTool.h"
#include "CAnimTool.h"
#include "CPackTool.h"
#include "CCharacterTool.h"
#include "CSimulationTool.h"
#include "CMapTool.h"
#include "CEffectTool.h"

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

	CToolContext tContext{};
	tContext.pDevice = m_pDevice;
	tContext.pContext = m_pContext;
	tContext.pGameManager = m_pGameManager;

	m_pToolShell = CToolShell::Create(g_hWnd, tContext);
	NULLPTR_RETURN_EFAIL(m_pToolShell);

	// 툴 등록: 탭 순서 = 등록 순서. 새 툴은 여기에 한 줄 추가한다 (실제 툴이 생기면 CEmptyTool 줄을 교체)
	if (FAILED(m_pToolShell->Register_Tool<CAnimTool>()))				return E_FAIL;
	if (FAILED(m_pToolShell->Register_Tool<CPackTool>()))				return E_FAIL;
	if (FAILED(m_pToolShell->Register_Tool<CCharacterTool>()))			return E_FAIL;
	if (FAILED(m_pToolShell->Register_Tool<CEffectTool>()))			return E_FAIL;
	if (FAILED(m_pToolShell->Register_Tool<CMapTool>()))				return E_FAIL;
	if (FAILED(m_pToolShell->Register_Tool<CSimulationTool>()))		return E_FAIL;

	return S_OK;
}

void CToolApp::Update(float fTimeDelta)
{
	m_pGameManager->Pre_Update_Engine(fTimeDelta);
	m_pGameManager->Update_Engine(fTimeDelta);
	m_pToolShell->Update_World(fTimeDelta);
	m_pGameManager->Late_Update_Engine(fTimeDelta);
	m_pGameManager->Add_RenderGroup();
}

HRESULT CToolApp::Render()
{
	// Scene 창의 레터박스(검정)와 구분되도록 배경은 어두운 회색으로 지운다
	m_pGameManager->GraphicDevice_RenderBegin(Color(0.18f, 0.19f, 0.22f, 1.f));

	m_pGameManager->Draw();

	m_pToolShell->Render_World();

	// 안에서 백버퍼를 Scene 창용으로 복사한 뒤 ImGui를 그린다
	m_pToolShell->Render_UI();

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

	// 셸(ImGui DX11 백엔드, 툴 자원)은 디바이스가 살아 있을 때 먼저 해제한다
	Safe_Release(m_pToolShell);

	if (nullptr != m_pGameManager)
		m_pGameManager->Release_Manager();

	Safe_Release(m_pGameManager);
}
