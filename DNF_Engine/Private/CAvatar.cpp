#include "CAvatar.h"
#include "CAvatarParts.h"

CAvatar::CAvatar(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CComponent(pDevice, pContext)
{
}

CAvatar::CAvatar(const CAvatar& Prototype)
	: CComponent(Prototype)
	, m_vPivot{ Prototype.m_vPivot }
	, m_umapParts{ Prototype.m_umapParts }
	, m_vecDrawParts{ Prototype.m_vecDrawParts }
{
	/* 파츠는 만든 뒤 바뀌지 않으므로 프로토타입 것을 같이 씀. 갈아입히면 Set_Parts가 이 아바타 것만 새로 만듦 */
	for (auto& [eType, vecParts] : m_umapParts)
		for (CAvatarParts* pParts : vecParts)
			Safe_AddRef(pParts);
}

HRESULT CAvatar::Proto_Initialize(void* pProtoArg)
{
	if (FAILED(Super::Proto_Initialize(pProtoArg)))
		return E_FAIL;

	/* 인자가 없으면 아무것도 안 입은 프로토타입 */
	PROTO_DESC* pProtoDesc = static_cast<PROTO_DESC*>(pProtoArg);
	if (nullptr == pProtoDesc)
		return S_OK;

	m_vPivot = pProtoDesc->vPivot;
	for (const auto& [eType, vecPartsData] : pProtoDesc->umapPartsData)
	{
		if (FAILED(Set_Parts(eType, vecPartsData)))
			return E_FAIL;
	}

	return S_OK;
}

HRESULT CAvatar::Set_Parts(AVATAR_TYPE eType, const PARTS_DATA& vecPartsData)
{
	/* 새 것을 먼저 다 만든 뒤에 바꿈. 중간에 실패하면 입고 있던 것을 건드리지 않음 */
	vector<CAvatarParts*> vecNewParts;
	for (const PARTS_DESC& tPartsDesc : vecPartsData)
	{
		CAvatarParts* pParts = CAvatarParts::Create(tPartsDesc.wstrSheetTag, tPartsDesc.iDepth, tPartsDesc.vPivotOffset);
		if (nullptr == pParts)
		{
			for (CAvatarParts*& pNew : vecNewParts)
				Safe_Release(pNew);
			return E_FAIL;
		}

		vecNewParts.push_back(pParts);
	}

	Remove_Parts(eType);
	m_umapParts.emplace(eType, std::move(vecNewParts));
	Rebuild_DrawParts();

	return S_OK;
}

void CAvatar::Remove_Parts(AVATAR_TYPE eType)
{
	auto iter = m_umapParts.find(eType);
	if (iter == m_umapParts.end())
		return;

	for (CAvatarParts*& pParts : iter->second)
		Safe_Release(pParts);
	m_umapParts.erase(iter);

	Rebuild_DrawParts();
}

void CAvatar::Rebuild_DrawParts()
{
	m_vecDrawParts.clear();

	/* unordered_map은 도는 순서가 정해져 있지 않으므로 부위 순서(enum 순서)대로 직접 꺼냄 */
	for (uint32 i = 0; i < Cast_Uint(AVATAR_TYPE::END); ++i)
	{
		auto iter = m_umapParts.find(static_cast<AVATAR_TYPE>(i));
		if (iter != m_umapParts.end())
			m_vecDrawParts.insert(m_vecDrawParts.end(), iter->second.begin(), iter->second.end());
	}

	/* 깊이가 같으면 부위 순서(enum 순서), 부위 안에서는 넣은 순서 유지 */
	std::stable_sort(m_vecDrawParts.begin(), m_vecDrawParts.end(),
		[](const CAvatarParts* pA, const CAvatarParts* pB) { return pA->Get_Depth() < pB->Get_Depth(); });
}

CAvatar* CAvatar::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, void* pProtoArg)
{
	CAvatar* pCom = new CAvatar(pDevice, pContext);

	if (FAILED(pCom->Proto_Initialize(pProtoArg)))
	{
		MSG_BOX("CAvatar is failed to Create");
		Safe_Release(pCom);
		return nullptr;
	}

	return pCom;
}

CComponent* CAvatar::Clone(void* pArg)
{
	CAvatar* pCom = new CAvatar(*this);

	if (FAILED(pCom->Clone_Initialize(pArg)))
	{
		MSG_BOX("CAvatar is failed to Clone");
		Safe_Release(pCom);
		return nullptr;
	}

	return pCom;
}

void CAvatar::Free()
{
	Super::Free();

	for (auto& [eType, vecParts] : m_umapParts)
		for (CAvatarParts*& pParts : vecParts)
			Safe_Release(pParts);
}
