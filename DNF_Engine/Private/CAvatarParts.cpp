#include "CAvatarParts.h"
#include "CGameManager.h"
#include "CSpriteSheet.h"

HRESULT CAvatarParts::Initialize(const wstring& wstrSheetTag, uint32 iDepth, const Float2& vPivotOffset)
{
	/* 시트는 읽기 전용이라 원본을 같이 씀 (isCopy = false : AddRef 된 포인터를 받음) */
	m_pSheet = CGameManager::GetInstance()->ResourceManager_Get_Resource<CSpriteSheet>(wstrSheetTag, false);
	NULLPTR_RETURN_EFAIL(m_pSheet);

	m_iDepth		= iDepth;
	m_vPivotOffset	= vPivotOffset;

	return S_OK;
}

CAvatarParts* CAvatarParts::Create(const wstring& wstrSheetTag, uint32 iDepth, const Float2& vPivotOffset)
{
	CAvatarParts* pInstance = new CAvatarParts();

	if (FAILED(pInstance->Initialize(wstrSheetTag, iDepth, vPivotOffset)))
	{
		MSG_BOX("CAvatarParts is failed to Create");
		Safe_Release(pInstance);
		return nullptr;
	}

	return pInstance;
}

void CAvatarParts::Free()
{
	__super::Free();

	Safe_Release(m_pSheet);
}
