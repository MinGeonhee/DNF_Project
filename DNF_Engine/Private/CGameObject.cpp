#include "CGameObject.h"
#include "CGameManager.h"
#include "CLayer.h"
#include "CComponent.h"
#include "CTransform.h"
#include "CImGuiFuntion.h"
#include "CFileFunction.h"
#include "CJsonFunction.h"
#include "CCollider.h"
#include "CGameObjectInfoWindow.h"
#include "CUIObject.h"

CGameObject::CGameObject(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
    : m_pDevice(pDevice), m_pDeviceContext(pContext), m_strName{}, m_pGameManager(CGameManager::GetInstance()), m_mapComponent{}
    , m_pTargetObject(nullptr), m_eMakeType(MAKE_TYPE::PROTOTYPE), m_vecColliderCom{}, m_isExpectedDelete{ false }, m_iIndex{ NONINDEX }, m_iEventIndex{ No_EventIndex }
    , m_isRenderCulling(true), m_isDead(false) , m_pCollisionObject(nullptr) , m_iMainType(-1) , m_isPartObject(false)
    , m_vecComponentUpdater{}
    , m_umapComponentStorage{}
{
    Safe_AddRef(m_pGameManager);

    for (int i = 0; i < Cast_Uint(UPDATE_PHASE::END); ++i)
        m_isUpdatePahseActive[i] = true;
 
}

CGameObject::CGameObject(const CGameObject& pGameObject)
    : m_pDevice(pGameObject.m_pDevice), m_pDeviceContext(pGameObject.m_pDeviceContext), m_pGameManager(pGameObject.m_pGameManager)
    , m_pTargetObject(pGameObject.m_pTargetObject), m_eMakeType(MAKE_TYPE::CLONE), m_vecColliderCom{}
    , m_iIndex(pGameObject.m_iIndex), m_isExpectedDelete(pGameObject.m_isExpectedDelete), m_iEventIndex{ pGameObject.m_iEventIndex }
    , m_isRenderCulling(pGameObject.m_isRenderCulling), m_isDead(pGameObject.m_isDead), m_pCollisionObject(pGameObject.m_pCollisionObject)
    , m_iMainType(pGameObject.m_iMainType) , m_isPartObject(pGameObject.m_isPartObject)
{
    Safe_AddRef(m_pGameManager);

    for (int i = 0; i < Cast_Uint(UPDATE_PHASE::END); ++i)
    {
        m_isUpdatePahseActive[i] = pGameObject.m_isUpdatePahseActive[i];
    }
}

CGameObject::~CGameObject()
{
}



HRESULT CGameObject::Proto_Initialize(void* pProtoArg)
{
    return S_OK;
}

HRESULT CGameObject::Clone_Initialize(void* pArg)
{
    NULLPTR_RETURN_EFAIL(pArg);

    GameObject_Desc* pGameObject_Desc
        = static_cast<GameObject_Desc*>(pArg);

    m_strName = pGameObject_Desc->GameObect_Desc_strGameObjectName;
    m_iEventIndex = pGameObject_Desc->iEventIndex;
    /* 복사생성할떄 컴포넌트 복사해서 주기 */
    /* 기본적으로 엔진 단위에 있는 컴포넌트 들은 Global Proto에 있는 컴포넌트를 사용하면 될 거 같은데...*/

    if (FAILED(CGameObject::Ready_Component(pArg)))
        return E_FAIL;


    return S_OK;
}

HRESULT CGameObject::Ready_Component(void* pArg)
{
    if (FAILED(Add_Component<CTransform>(GLOBAL, L"Proto_Component_Transform", L"Com_Transform", pArg)))
        return E_FAIL;

    return S_OK;
}

CComponent* CGameObject::Clone_Component(uint32 iFindSceneID, const std::wstring& wstrFindProtoName, void* pArg)
{
    CComponent* pCom{ nullptr };

    iFindSceneID == GLOBAL ?
        pCom = static_cast<CComponent*>(m_pGameManager->PrototypeManager_Clone_Prototype_InGlobal(PROTOTYPE_TYPE::COMPONENT, wstrFindProtoName, pArg)) :
        pCom = static_cast<CComponent*>(m_pGameManager->PrototypeManager_Clone_Prototype(PROTOTYPE_TYPE::COMPONENT, iFindSceneID, wstrFindProtoName, pArg));

    return pCom;
}

void CGameObject::Register_Component(CComponent* pCom, type_index tType, const std::wstring& wstrAddName)
{
    pCom->Set_Owner(this);

    /* 탐색용 저장 (소유 X) */
    m_umapComponentStorage[tType].push_back(pCom);
    m_mapComponent.emplace(wstrAddName, pCom);

    /* 업데이트용 저장 오름차순 (소유 O, Free에서 여기만 Release) */
    auto iter = std::upper_bound(m_vecComponentUpdater.begin(), m_vecComponentUpdater.end(), pCom,
        [](const CComponent* a, const CComponent* b) { return a->Get_UpdateOrder() < b->Get_UpdateOrder(); });
    m_vecComponentUpdater.insert(iter, pCom);
}



void CGameObject::Pre_Update(float DT)
{
    return;
}

void CGameObject::Update(float DT)
{
    return;
}

void CGameObject::Late_Update(float DT)
{
    return;
}

HRESULT CGameObject::Add_RenderGroup()
{
    return S_OK;
}

HRESULT CGameObject::Render(FD CCameraObjectBase* pRenderCam)
{
    return S_OK;
}


#ifdef _DEBUG


void CGameObject::ImGuiUpdate()
{
    NULLPTR_RETURN_NULL(this);

    /* Name */
    CImGuiFuntion::RenderGameObjectName(this);

    /* Name Fix */
    CImGuiFuntion::FixName(&this->m_strName);

    /* Event Path 값 넣어주기 */
    ImGui::InputInt( " Event Path => [ %d ] " ,&m_iEventIndex);


    /* Target Object */
    ImGui::Text(" -- Target Obejct Information --");
    if (m_pTargetObject == nullptr)
        ImGui::Text("Nullptr");
    else
    {
        CImGuiFuntion::RenderName(m_pTargetObject->m_strName);
    }

    /* Update Active */
    if (ImGui::TreeNode("-- Update Active List --"))
    {
        for (uint32 i = 0; i < Cast_Uint(UPDATE_PHASE::END);++i)
        {
            string strNameTag = EnumUtils::UPDATE_PHASE_Enum_To_String((UPDATE_PHASE)i) + "###" + std::to_string(i);

            ImGui::Checkbox(strNameTag.c_str(), &m_isUpdatePahseActive[i]);

        }
        ImGui::TreePop();
    }



    if (m_mapComponent.empty())
    {
        CImGuiFuntion::ColorText(COLOR_RED, " Component is Eemty");
    }

    if (ImGui::CollapsingHeader(" Component list Info "))
    {
        for (auto& Component : m_mapComponent)
        {
            if (ImGui::TreeNode(WString_To_String(Component.first).c_str()))
            {
                Component.second->ImGuiUpdate();
                ImGui::TreePop();
            }
        }
        
    }
}

HRESULT CGameObject::Debug_ColliderAddRender()
{
    for (auto& Collider : m_vecColliderCom)
        if (Collider)
            if (FAILED(m_pGameManager->RenderManager_Add_DebugComponent(Collider)))
                return E_FAIL;

    return S_OK;
}

#endif // _DEBUG



bool CGameObject::Get_IsInCamArea(const Float4& vRenderCamAreaXZ)
{
    return Get_Component<CTransform>()->Get_IsInCamArea(vRenderCamAreaXZ);
}

void CGameObject::Set_Dead()
{
    m_isDead = true;

    for (auto& CCollider : m_vecColliderCom)
        if (CCollider)
            CCollider->Set_IsActive(false);

    CGameObject::Set_UpdatePhaseAllActive(false);
    Get_Component<CTransform>()->Set_State(Engine::STATE::POSITION, XMVectorSet(static_cast<float>(ANDROMEDA), static_cast<float>(ANDROMEDA), static_cast<float>(ANDROMEDA), 1.f));
}

void CGameObject::Respawn(const Float4& vRespawnPos)
{
    /* 일단 무책임하게 전부 true로 둘게 너가필요하면 함수내려서써 */
    for (auto& CCollider : m_vecColliderCom)
        if (CCollider)
            CCollider->Set_IsActive(true);

    Get_Component<CTransform>()->Set_State(Engine::STATE::POSITION, vRespawnPos );
    this->Set_UpdatePhaseAllActive(true);
}




float CGameObject::Get_Z()
{
    return Get_Component<CTransform>()->Get_State_ToStore(STATE::POSITION).z;
}

bool CGameObject::Get_IsColliderActive(uint32 iIndex) const
{
    if (m_vecColliderCom[iIndex])
        return m_vecColliderCom[iIndex]->Get_IsActive();
    else
        return false;
}

void CGameObject::Set_ColliderActive(bool isActive,uint32 iIndex)
{
    if (m_vecColliderCom[iIndex])
        m_vecColliderCom[iIndex]->Set_IsActive(isActive);
}

void CGameObject::Semi_Update()
{
    if (CTransform* pTransform = Get_Component<CTransform>())
    {
        for (auto& Collider : m_vecColliderCom)
            if (Collider)
                Collider->Update_World(pTransform->Get_matWorldPtr());
    }
}

void CGameObject::Collider_Update(const Float4x4* matWorld)
{
    for (auto& Collider : m_vecColliderCom)
        if (Collider)
            Collider->Update_World(matWorld);
}

void CGameObject::Set_AllColliderActive(bool isActive)
{
    for (auto& Collider : m_vecColliderCom)
        if (Collider)
            Collider->Set_IsActive(isActive);
}

void CGameObject::Free()
{
    __super::Free();

    for (auto& pComponent : m_vecComponentUpdater)
        Safe_Release(pComponent);

    for (auto& Collider : m_vecColliderCom)
        Safe_Release(Collider);

    Safe_Release(m_pGameManager);
}
