#include "CPartObject.h"
#include "CContainerObject.h"
#include "CCameraObjectBase.h"
#include "CTransform.h"

CPartObject::CPartObject(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
    : CGameObject(pDevice, pContext) , m_matCombinedWorld{} , m_pMasterWorldMatrix(nullptr) , m_pMasterContainerObject(nullptr)
{
    m_isPartObject = true;
}

CPartObject::CPartObject(const CPartObject& Proto)
    : CGameObject(Proto), m_matCombinedWorld(Proto.m_matCombinedWorld)
    , m_pMasterWorldMatrix(Proto.m_pMasterWorldMatrix), m_pMasterContainerObject(Proto.m_pMasterContainerObject)
{
    m_isPartObject = true;
}

HRESULT CPartObject::Proto_Initialize(void* pProtoArg)
{
    if (FAILED(__super::Proto_Initialize(pProtoArg)))
        return E_FAIL;

    return S_OK;
}

HRESULT CPartObject::Clone_Initialize(void* pArg)
{
    if (FAILED(__super::Clone_Initialize(pArg)))
        return E_FAIL;

    CLONE_DESC* pDesc = static_cast<CLONE_DESC*>(pArg);
    m_pMasterContainerObject = pDesc->PartObjectDesc_pContainerObject;
    m_pMasterWorldMatrix = m_pMasterContainerObject->Get_Component<CTransform>()->Get_matWorldPtr();

    if (FAILED(CPartObject::Ready_Component(pArg)))
        return E_FAIL;

    return S_OK;
}


HRESULT CPartObject::Ready_Component(void* pArg)
{
    return S_OK;
}

void CPartObject::Pre_Update(float DT)
{
    __super::Pre_Update(DT);
}

void CPartObject::Update(float DT)
{
    __super::Update(DT);

}

void CPartObject::Late_Update(float DT)
{
    __super::Late_Update(DT);
}

HRESULT CPartObject::Add_RenderGroup()
{
    return S_OK;
}

HRESULT CPartObject::Render(FD CCameraObjectBase* pRenderCam)
{
    return S_OK;
}

bool CPartObject::Get_IsInCamArea(const Float4& vRenderCamAreaXZ)
{
    return m_pMasterContainerObject->Get_Component<CTransform>()->Get_IsInCamArea(vRenderCamAreaXZ);
}

void CPartObject::SetUp_CombinedWorldMatrix(const XMatrix_1& ParentWorldMatrix)
{
    XMStoreFloat4x4(&m_matCombinedWorld, Get_Component<CTransform>()->Get_matWorld_ToCal() * ParentWorldMatrix);
}

void CPartObject::Free()
{
    __super::Free();

    /* CPartObject::Free() */
}
