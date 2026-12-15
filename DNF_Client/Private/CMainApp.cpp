#include "pch.h"
#include "CMainApp.h"
#include "CGameManager.h"
#include "Packet.h"
#include "CLoading.h"
#include "CTitle_Scene.h"
#include "CShader.h"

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

	/* 화면 전체를 찍는 직교 투영 기본 카메라. 카메라가 하나도 없으면 아무것도 그려지지 않음 */
	/* 월드 1 = 화면 1픽셀, 화면 가운데가 (0, 0). 엔진의 직교 카메라는 뷰 행렬이 단위 행렬이라 카메라 위치는 아직 반영되지 않음 */
	CDefaultCameraObject::MAKE_DESC tCameraDesc{};
	tCameraDesc.GameObect_Desc_strGameObjectName		= L"MainCamera";
	tCameraDesc.CameraObjectBase_pRTVCom				= m_pGameManager->GraphicDevice_Get_RTV();
	tCameraDesc.CameraObjectBase_pDepthStencilViewCom	= m_pGameManager->GraphicDevice_Get_DSV();
	tCameraDesc.CameraObjectBase_eCameraUpdateDepth		= CAMERA_UPDATE_DEPTH::DEPTH_1;
	tCameraDesc.CameraObjectBase_eCameraRenderDepth		= CAMERA_RENDER_DEPTH::DEPTH_1;
	tCameraDesc.CameraObjectBase_eProjectonType			= PROJECTION_TYPE::ORTHOGRAPHIC;
	tCameraDesc.CameraObjectBase_fFilmingSizeX			= static_cast<float>(WINCX);
	tCameraDesc.CameraObjectBase_fFilmingSizeY			= static_cast<float>(WINCY);
	tCameraDesc.CameraObjectBase_fNear					= 0.f;
	tCameraDesc.CameraObjectBase_fFar					= 100.f;
	tCameraDesc.eCameraType								= CAMERA_TYPE::FREE;	/* 따라갈 대상은 씬이 OnEnter에서 Set_CameraType(THIRDPERSON, 대상)으로 잡아 줌 */
	tCameraDesc.eMoveType								= MOVE_TYPE::NORMAL;
	/* 카메라를 대상보다 z 20 앞(작은 쪽)에 둠. 직교 카메라는 near 0 : 대상보다 앞에 있는 물체(z가 작은 것)도 잘리지 않게 */
	/* 캐릭터는 깊이에 따라 z 10 ~ 17, 바닥 장판은 50 (Client::RoomView). 배경을 넣으면 z 60 이상으로 */
	tCameraDesc.tOffsetFromTarget						= Float3(0.f, 0.f, -20.f);
	if (FAILED(m_pGameManager->CameraManager_MakeDefaultCamera(&tCameraDesc)))
		return E_FAIL;

	/* server off = keep running offline (values are sent once a connection exists) */
	m_pGameManager->Net_Connect(Net::DEFAULT_SERVER_IP, Proto::SERVER_PORT);

	if (FAILED(Ready_Shader()))
		return E_FAIL;

	/* Scene Register 등록 */
	if (FAILED(Ready_RegisterSceneFactory()))
		return E_FAIL;

	/* 로딩 씬을 거쳐서 Title 로 들어감 */
	if (FAILED(Ready_Scene(SCENEID::TITLE)))
		return E_FAIL;

	return S_OK;
}

void CMainApp::Update(float DT)
{
	m_pGameManager->Pre_Update_Engine(DT);

	m_pGameManager->Update_Engine(DT);
	m_pGameManager->Late_Update_Engine(DT);
	m_pGameManager->Add_RenderGroup();
}

HRESULT CMainApp::Render()
{
	m_pGameManager->GraphicDevice_RenderBegin(COLOR_BLACK);

	m_pGameManager->Draw();

	m_pGameManager->EndFrame();

	return S_OK;
}

HRESULT CMainApp::Ready_Shader()
{
	/* 셰이더 생성은 DeviceContext를 씀. 로더 스레드에서 만들면 그리는 중인 메인 스레드와 Context가 겹침 */
	/* 리소스 매니저가 원본을 소유 */
	CShader* pShader = CShader::Create(L"../../DNF_Client/Bin/Shader/Shader_Sprite.hlsl", VTXPOSTEX().GetInputElementDesc().data(), VTXPOSTEX().GetInputElementDescSize(), m_pDevice, m_pContext);
	NULLPTR_RETURN_EFAIL(pShader);

	if (FAILED(m_pGameManager->ResourceManager_Add_Resource(L"Shader_Sprite", pShader)))
		return E_FAIL;

	/* 보스방 연출 (장판 바탕 그림, 계산한 원). CPiuArena가 씀 */
	CShader* pRoomFxShader = CShader::Create(L"../../DNF_Client/Bin/Shader/Shader_RoomFx.hlsl", VTXPOSTEX().GetInputElementDesc().data(), VTXPOSTEX().GetInputElementDescSize(), m_pDevice, m_pContext);
	NULLPTR_RETURN_EFAIL(pRoomFxShader);

	return m_pGameManager->ResourceManager_Add_Resource(L"Shader_RoomFx", pRoomFxShader);
}

HRESULT CMainApp::Ready_RegisterSceneFactory()
{
	if (FAILED(m_pGameManager->SceneManager_Register_SceneFactory(Cast_Int(SCENEID::LOADING),
		[=](const CreateScene_Desc& tCreateScene_Desc) -> CScene* { return CLoading::Create(tCreateScene_Desc, m_pDevice, m_pContext); }
	)))
		return E_FAIL;

	if (FAILED(m_pGameManager->SceneManager_Register_SceneFactory(Cast_Int(SCENEID::TITLE),
		[=](const CreateScene_Desc& tCreateScene_Desc) -> CScene* { return CTitle_Scene::Create(tCreateScene_Desc, m_pDevice, m_pContext); }
	)))
		return E_FAIL;

	return S_OK;
}

HRESULT CMainApp::Ready_Scene(SCENEID eType)
{
	CreateScene_Desc tDesc{};
	tDesc.eIsPop = SCENE_ISPOP::NO;
	tDesc.iMakeSceneNum = Cast_Uint(SCENEID::LOADING);
	tDesc.isNeedSceneOverLay = false;
	tDesc.iNextSceneNum_ForLoading = Cast_Uint(eType);
	tDesc.iNextSceneNum_NeedOverLay_ForLoading = false;
	tDesc.wstrNextScene_SceneDataPath = L"";

	m_pGameManager->SceneManager_RequestChangeScene(tDesc);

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

	m_pGameManager->Release_Manager();

	Safe_Release(m_pGameManager);
}
