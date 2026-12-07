#include "Engine_Define.h"
#include "CEventBus.h"

CEventBus::CEventBus()
{
	m_channels.reserve(50);
}

HRESULT CEventBus::Initialize()
{
	return S_OK;
}

void CEventBus::Clear_All()
{
	for (auto& Pair : m_channels)
	{
		Safe_Delete(Pair.second);
	}
	m_channels.clear();
}

CEventBus* CEventBus::Create()
{
	CEventBus* pInstance = new CEventBus;
	if (FAILED(pInstance->Initialize()))
	{
		MSG_BOX("CEventBus::Create, Failed");
		Safe_Release(pInstance);
	}
	return pInstance;
}

void CEventBus::Free()
{
	Clear_All();
	Super::Free();
}
