#include "pch.h"
#include "CTestWorld.h"

USING(Client)
USING(Engine)

CTestWorld::CTestWorld()
{
}

HRESULT CTestWorld::Initialize(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
	return S_OK;
}

void CTestWorld::Update(float DT)
{
}

HRESULT CTestWorld::Render()
{
	return S_OK;
}

CTestWorld* CTestWorld::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
	CTestWorld* pInstance = new CTestWorld();

	if (FAILED(pInstance->Initialize(pDevice, pContext)))
	{
		Safe_Release(pInstance);
		MSG_BOX("CTestWorld is failed to Create");
		return nullptr;
	}

	return pInstance;
}

void CTestWorld::Free()
{
	__super::Free();
}
