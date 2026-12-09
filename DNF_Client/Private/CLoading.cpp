#include "pch.h"
#include "CLoading.h"
#include "CLoader.h"
#include "CGameManager.h"

USING(Client)
USING(Engine)

CLoading::CLoading(const CreateScene_Desc& tCreateSceneDesc, ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CScene(pDevice, pContext), m_pLoader(nullptr)
{
	m_tSceneInfo.iSceneID = Cast_Int(SCENEID::LOADING);
	m_tSceneInfo.eStackType = SCENE_STACK_TYPE::PUSH;
	m_tSceneInfo.ePopFlag = SCENE_POPFLAG::Scene_Pop_Temporary;
	m_tSceneInfo.eRenderFlag = Scene_Render_OnlyThisScene;

	m_tCreateSceneInfo = tCreateSceneDesc;
}

HRESULT CLoading::Initialize()
{
	/* 추가 스레드를 만들어서 다음 씬의 리소스를 준비시킨다 */
	m_pLoader = CLoader::Create(m_pDevice, m_pDeviceContext, m_tCreateSceneInfo);
	NULLPTR_RETURN_EFAIL(m_pLoader);

	return S_OK;
}

void CLoading::Pre_Update(float DT)
{
	CScene::Pre_Update(DT);
}

void CLoading::Update(float DT)
{
	CScene::Update(DT);

	if (m_pLoader->GetIsFinish())
	{
		m_tCreateSceneInfo.eIsPop = SCENE_ISPOP::NO;
		m_tCreateSceneInfo.iMakeSceneNum = m_tCreateSceneInfo.iNextSceneNum_ForLoading;
		m_tCreateSceneInfo.isNeedSceneOverLay = m_tCreateSceneInfo.iNextSceneNum_NeedOverLay_ForLoading;

		m_pGameManager->SceneManager_RequestChangeScene(m_tCreateSceneInfo);
	}
}

void CLoading::Late_Update(float DT)
{
	CScene::Late_Update(DT);
}

HRESULT CLoading::Render()
{
	/* TODO : 로딩 화면 UI. 진행률은 m_pLoader->Get_CurProgress() */
	return S_OK;
}

void CLoading::Ready_CollisionTable()
{
}

std::string CLoading::GetSceneName()
{
	return "Loading";
}

CLoading* CLoading::Create(const CreateScene_Desc& tCreateSceneDesc, ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
	CLoading* pLoading = new CLoading(tCreateSceneDesc, pDevice, pContext);

	INIT_FAILED_CEHCK(pLoading);

	return pLoading;
}

void CLoading::Free()
{
	__super::Free();

	Safe_Release(m_pLoader);
}
