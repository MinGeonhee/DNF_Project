#include "CMovement.h"
#include "CGameObject.h"
#include "CTransform.h"

NS_BEGIN(Engine)

CMovement::CMovement(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CComponent(pDevice, pContext)
{
}

void CMovement::Update(float DT)
{
	/* 바닥 위 이동 */
	if (0.f != m_vVelocity.x || 0.f != m_vVelocity.y)
	{
		CTransform* pTransform = static_cast<CGameObject*>(m_pOwner)->Get_Component<CTransform>();
		pTransform->Set_State(STATE::POSITION, pTransform->Get_State_ToCal(STATE::POSITION) + XMVectorSet(m_vVelocity.x * DT, m_vVelocity.y * DT, 0.f, 0.f));
	}

	if (Is_InAir())
	{
		/* 공중 : 속도는 유지하고 중력만 */
		if (m_isUseGravity)
		{
			m_fHeightSpeed	-= m_fGravity * DT;
			m_fHeight		+= m_fHeightSpeed * DT;
		}

		/* 착지 */
		if (m_fHeight <= 0.f && m_fHeightSpeed <= 0.f)
		{
			m_fHeight		= 0.f;
			m_fHeightSpeed	= 0.f;
		}
	}
	else if (m_fFriction > 0.f)
	{
		/* 바닥 : 속도의 크기를 줄임 (방향은 유지). 남은 속도보다 많이 줄이지는 않음 */
		const float fSpeed = sqrtf(m_vVelocity.x * m_vVelocity.x + m_vVelocity.y * m_vVelocity.y);
		if (fSpeed > 0.f)
		{
			const float fRate = max(0.f, fSpeed - m_fFriction * DT) / fSpeed;
			m_vVelocity.x *= fRate;
			m_vVelocity.y *= fRate;
		}
	}
}

CMovement* CMovement::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
	CMovement* pCom = new CMovement(pDevice, pContext);
	if (FAILED(pCom->Proto_Initialize(nullptr)))
	{
		MSG_BOX("Movement is failed to Create");
		Safe_Release(pCom);
		return nullptr;
	}

	return pCom;
}

CComponent* CMovement::Clone(void* pArg)
{
	CMovement* pCom = new CMovement(*this);
	if (FAILED(pCom->Clone_Initialize(pArg)))
	{
		MSG_BOX("Movement is failed to Clone");
		Safe_Release(pCom);
		return nullptr;
	}

	return pCom;
}

NS_END
