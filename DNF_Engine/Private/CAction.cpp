#include "CAction.h"

NS_BEGIN(Engine)

CAction::CAction(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CResource(pDevice, pContext)
{
}

CAction::CAction(const CAction& Proto)
	: CResource(Proto)
	, m_wstrName{ Proto.m_wstrName }
	, m_fSpeedRate{ Proto.m_fSpeedRate }
	, m_vecFrameMs{ Proto.m_vecFrameMs }
{
}

HRESULT CAction::Initialize(const wstring& wstrName, float fSpeedRate, const vector<float>& vecFrameMs)
{
	if (FAILED(Super::Proto_Initialize())) return E_FAIL;

	/* 0 이하의 속도, 시간으로는 재생할 수 없음 */
	if (fSpeedRate <= 0.f)
	{
		MSG_BOX("Action : SpeedRate must be greater than 0");
		return E_FAIL;
	}
	for (float fFrameMs : vecFrameMs)
	{
		if (fFrameMs <= 0.f)
		{
			MSG_BOX("Action : FrameMs must be greater than 0");
			return E_FAIL;
		}
	}

	m_wstrName		= wstrName;
	m_fSpeedRate	= fSpeedRate;
	m_vecFrameMs	= vecFrameMs;

	return S_OK;
}

CAction* CAction::Create(const wstring& wstrName, float fSpeedRate, const vector<float>& vecFrameMs, ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
	CAction* pInstance = new CAction(pDevice, pContext);

	if (FAILED(pInstance->Initialize(wstrName, fSpeedRate, vecFrameMs)))
	{
		Safe_Release(pInstance);
		MSG_BOX("Action is failed to Create");
		return nullptr;
	}

	return pInstance;
}

CResource* CAction::Copy_Resource(void* pArg)
{
	CAction* pCopyAction = new CAction(*this);

	if (FAILED(pCopyAction->Copy_Initialize(pArg)))
	{
		Safe_Release(pCopyAction);
		MSG_BOX("Copy Resource is failed To Action");
		return nullptr;
	}

	return pCopyAction;
}

void CAction::Free()
{
	Super::Free();
}

NS_END
