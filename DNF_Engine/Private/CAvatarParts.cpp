#include "CAvatarParts.h"
#include "CGameManager.h"
#include "CSpriteSheet.h"

HRESULT CAvatarParts::Initialize(const wstring& wstrSheetTag, uint32 iDepth)
{
	/* 복사본으로 받음 : 프레임 표와 텍스처는 원본과 같이 쓰고, 기준점 보정값만 따로 가짐 */
	m_pSheet = CGameManager::GetInstance()->ResourceManager_Get_Resource<CSpriteSheet>(wstrSheetTag, true);
	NULLPTR_RETURN_EFAIL(m_pSheet);

	m_iDepth = iDepth;

	return S_OK;
}

CAvatarParts* CAvatarParts::Create(const wstring& wstrSheetTag, uint32 iDepth)
{
	CAvatarParts* pInstance = new CAvatarParts();

	if (FAILED(pInstance->Initialize(wstrSheetTag, iDepth)))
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
