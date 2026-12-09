#include "CCollider_Sphere.h"
#include "CCollider_Box.h"
#include "CCollider_RotBox.h"
#include "MyImGuiHeader.h"
#include "CTransform.h"
#include "CGameObject.h"


CCollider_Sphere::CCollider_Sphere(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
    : CCollider(pDevice, pContext)
{
    m_eColliderType = COLLIDER_TYPE::SPHERE;
}

CCollider_Sphere::CCollider_Sphere(const CCollider_Sphere& Proto)
    :CCollider(Proto), m_tCollider{}
{

}


void CCollider_Sphere::Update_Collider(const Float4x4& matWorld)
{
    m_tCollider.Center = Float3(matWorld._41 + m_tOffset.x, matWorld._42 + m_tOffset.y, matWorld._43 + m_tOffset.z);
    m_tCollider.Radius = m_tScale.x * 0.5f;
}

bool CCollider_Sphere::Intersects(const CCollider* pOther, CollisionInfo* pCollisionInfo) const
{
    if (pCollisionInfo == nullptr) return false;
    if (pOther == nullptr) return false;

    bool isCollision{ false };

    switch (pOther->Get_ColliderType())
    {
    case COLLIDER_TYPE::SPHERE: isCollision =  m_tCollider.Intersects(static_cast<CONST CCollider_Sphere*>(pOther)->Get_BoundingSphere());
        break;
    case COLLIDER_TYPE::BOX:      isCollision =  m_tCollider.Intersects(static_cast<CONST CCollider_Box*>(pOther)->Get_BoundingBox());
        break;
    case COLLIDER_TYPE::ROTBOX: isCollision = m_tCollider.Intersects(static_cast<CONST CCollider_RotBox*>(pOther)->Get_BoundingOrientedBox());
        break;
    default:
        break;
    }

    if (isCollision == true)
    {
        /* 충돌처리된 두 오브젝트 넣어주기... */
        pCollisionInfo->pSrcGameObject = this->Get_Owner();
        pCollisionInfo->pDstGameObject = pOther->Get_Owner();
    }

    return isCollision;
}


bool CCollider_Sphere::Intersects_Ray(const RAY_INFO& tRayInfo, RAY_HIT* pRayOut) const
{
    if (pRayOut == nullptr)  return false;

    float fDist{};
    pRayOut->isHit = m_tCollider.Intersects(XMLoadFloat3(&tRayInfo.vRayOrigin), XMLoadFloat3(&tRayInfo.vRayDir), fDist);

    if (pRayOut->isHit == true)
    {
        /* Distance가 있다는 가정이다... */
        pRayOut->SetHitPos(tRayInfo, fDist);
        /* HitGameObject에 Owner넣어주기... */
        if (m_pOwner != nullptr)
            pRayOut->pRayHitGameObject = this->m_pOwner;
    }

    return pRayOut->isHit;
}




HRESULT CCollider_Sphere::Set_GPU_ColliderLine()
{


    return S_OK;
}

CCollider* CCollider_Sphere::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
    CCollider_Sphere* pCollider = new CCollider_Sphere(pDevice, pContext);

    if (FAILED(pCollider->CCollider::Proto_Initialize()))
    {
        Safe_Release(pCollider);

        MSG_BOX("CCollider_Sphere is Failed to Clone");

        return nullptr;
    }
    return pCollider;

}



void CCollider_Sphere::Free()
{
    __super::Free();
}

/* Offset 값을 들고있을 필요가있나 */
#ifdef _DEBUG
void CCollider_Sphere::ImGuiUpdate(const wstring& wstrName)
{
    /* Collider 수치가 변경되었다고해서흠... 디버깅 라인이 켜저있으면 아마 Offset Sclae값을 가져가서그릴거기떄문에 */

    if (ImGui::TreeNode("Collider Component"))
    {
        bool isClick{ false };

        CCollider::ImGuiUpdate(wstrName);

        ImGui::Text(" Collider Type => [ Sphere ] ");

        ImGui::Text("-- Collider Center Pos--");
        ImGui::Text(" X : [%f]    Y : [%f]    Z : [%f]", m_tCollider.Center.x, m_tCollider.Center.y, m_tCollider.Center.z);

        ImGui::Text(" -- Collider Offset --");
        if (ImGui::InputFloat("X##1", &m_tOffset.x, 0.1f)) { isClick = true; }
        if (ImGui::InputFloat("Y##1", &m_tOffset.y, 0.1f)) { isClick = true; }
        if (ImGui::InputFloat("Z##1", &m_tOffset.z, 0.1f)) { isClick = true; }

        ImGui::Text(" -- Collider Scale --");
        if (ImGui::InputFloat("X##2", &m_tScale.x, 0.1f)) { m_tScale.y = m_tScale.x , m_tScale.z = m_tScale.x , isClick = true; }


        if (isClick)
            if (m_pOwner && m_pOwner->Get_Component<CTransform>())
                Update_Collider(m_pOwner->Get_Component<CTransform>()->Get_matWorld());
    }
}
#endif



void CCollider_Sphere::Set_Scale(const Float3& tScale)
{
    float r = (tScale.x + tScale.y + tScale.z) / 3.f;

    m_tScale = {r,r,r};

    if (m_pOwner && m_pOwner->Get_Component<CTransform>())
        this->Update_Collider(m_pOwner->Get_Component<CTransform>()->Get_matWorld());
}



Float3 CCollider_Sphere::Get_Center_ToStore() const
{
    return m_tCollider.Center;
}
Vector4 CCollider_Sphere::Get_Center_ToCal() const
{
    return XMLoadFloat3(&m_tCollider.Center);
}