#include "CCollider_Box.h"
#include "CCollider_Sphere.h"
#include "MyImGuiHeader.h"
#include "CShader.h"
#include "CCollider_RotBox.h"
#include "CTransform.h"
#include "CGameObject.h"

CCollider_Box::CCollider_Box(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
    : CCollider(pDevice, pContext), m_tCollider{}
{
	m_eColliderType = COLLIDER_TYPE::BOX;
}

CCollider_Box::CCollider_Box(const CCollider_Box& Proto)
    : CCollider(Proto) , m_tCollider(Proto.m_tCollider)
{

}

HRESULT CCollider_Box::Set_GPU_ColliderLine()
{
    NULLPTR_RETURN_EFAIL(m_pShader);



    Collider_BufferBox tColliderBuffer{};
   
    /* 이게 진짜 중심 WorldPos */
    /* Extents가 오프셋인데 지짜그럼필요한게 Center 값->Worldos -> 이게 결국 Offset포함된 World 값*/
    memcpy(&tColliderBuffer.tCenter, &m_tCollider.Center, sizeof(Float3));
    memcpy(&tColliderBuffer.tExtents.x, &m_tCollider.Extents, sizeof(Float3));

    if (FAILED(m_pShader->Set_GPU_ConstantBuffer(ColliderShader_ColliderBufferBox, reinterpret_cast<void*>(&tColliderBuffer), sizeof(Collider_BufferBox))))
        return E_FAIL;

    return S_OK;
}

Float3 CCollider_Box::Get_Center_ToStore() const
{
    return m_tCollider.Center;
}

Vector4 CCollider_Box::Get_Center_ToCal() const
{
    return XMLoadFloat3(&m_tCollider.Center);
}


void CCollider_Box::Update_Collider(const Float4x4& matWorld)
{
    m_tCollider.Center = Float3( matWorld._41 + m_tOffset.x , matWorld._42 + m_tOffset.y, matWorld._43 + m_tOffset.z);
    m_tCollider.Extents = {m_tScale.x * 0.5f, m_tScale.y *0.5f , m_tScale.z * 0.5f};
}


#ifdef _DEBUG
void CCollider_Box::ImGuiUpdate(const wstring& Name)
{

    if (ImGui::TreeNode("Collider Component"))
    {
     
        bool isClick{ false };
        Float3 Extents = m_tCollider.Extents;

        CCollider::ImGuiUpdate(Name);

        ImGui::Text("-- Collider Center Pos--");
        ImGui::Text(" X : [%f]    Y : [%f]    Z : [%f]", m_tCollider.Center.x, m_tCollider.Center.y, m_tCollider.Center.z);

        ImGui::Text(" -- Collider Offset --");
        if (ImGui::InputFloat("X##1", &m_tOffset.x, 0.1f)) {  isClick = true; }
        if (ImGui::InputFloat("Y##1", &m_tOffset.y, 0.1f)) {  isClick = true; }
        if (ImGui::InputFloat("Z##1", &m_tOffset.z, 0.1f)) {  isClick = true; }

        ImGui::Text(" -- Collider Scale --");
        if (ImGui::InputFloat("X##2", &m_tScale.x, 0.1f)) { isClick = true; }
        if (ImGui::InputFloat("Y##2", &m_tScale.y, 0.1f)) { isClick = true; }
        if (ImGui::InputFloat("Z##2", &m_tScale.z, 0.1f)) { isClick = true; }


        if (isClick)
            if(m_pOwner && m_pOwner->Get_Component<CTransform>())
                Update_Collider(m_pOwner->Get_Component<CTransform>()->Get_matWorld());

        ImGui::TreePop();
    }
}
#endif


bool CCollider_Box::Intersects(const CCollider* pOther,CollisionInfo* pCollisionInfo) const
{
    if (pCollisionInfo == nullptr) return false;
    if (pOther == nullptr) return false;

    bool isCollision{ false };

    switch (pOther->Get_ColliderType())
    {
    case COLLIDER_TYPE::SPHERE: isCollision = m_tCollider.Intersects(static_cast<CONST CCollider_Sphere*>(pOther)->Get_BoundingSphere());
        break;
    case COLLIDER_TYPE::BOX:      isCollision = m_tCollider.Intersects(static_cast<CONST CCollider_Box*>(pOther)->Get_BoundingBox());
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

bool CCollider_Box::Intersects_Ray(const RAY_INFO& tRayInfo, RAY_HIT* pRayOut) const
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


CCollider* CCollider_Box::Create(ComPtr<Device>pDevice, ComPtr<DeviceContext>pContext)
{
    CCollider_Box* pCollider = new CCollider_Box(pDevice, pContext);

    if (FAILED(pCollider->CCollider::Proto_Initialize()))
    {
        Safe_Release(pCollider);

        MSG_BOX("CCollider_Box is Failed to Create");
    }
    return pCollider;

}


void CCollider_Box::Free()
{
	__super::Free();

	/* CCollider_Box */
}
