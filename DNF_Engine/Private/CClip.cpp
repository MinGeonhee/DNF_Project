#include "CClip.h"

NS_BEGIN(Engine)

CClip::CClip(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CResource(pDevice, pContext)
{
	m_eResourceType = RESOURCE_TYPE::CLIP;
}

CClip::CClip(const CClip& Proto)
	: CResource(Proto)
	, m_wstrName{ Proto.m_wstrName }
	, m_vecFrames{ Proto.m_vecFrames }
	, m_fFPS{ Proto.m_fFPS }
	, m_isLoop{ Proto.m_isLoop }
	, m_iMaxFrame{ Proto.m_iMaxFrame }
{
}

HRESULT CClip::Initialize(const wstring& wstrName, const vector<uint32>& vecFrames, float fFPS, bool isLoop)
{
	if (FAILED(Super::Proto_Initialize())) return E_FAIL;

	/* 프레임이 비어 있는 클립은 재생할 수 없음 */
	if (vecFrames.empty())
	{
		MSG_BOX("Clip : Frame list is empty");
		return E_FAIL;
	}

	m_wstrName	= wstrName;
	m_vecFrames	= vecFrames;
	m_fFPS		= fFPS;
	m_isLoop	= isLoop;
	m_iMaxFrame	= *std::max_element(m_vecFrames.begin(), m_vecFrames.end());

	return S_OK;
}

HRESULT CClip::Copy_Initialize(void* pArg)
{
	return Super::Copy_Initialize(pArg);
}

CClip* CClip::Create(const wstring& wstrName, const vector<uint32>& vecFrames, float fFPS, bool isLoop, ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
	CClip* pInstance = new CClip(pDevice, pContext);

	if (FAILED(pInstance->Initialize(wstrName, vecFrames, fFPS, isLoop)))
	{
		Safe_Release(pInstance);
		MSG_BOX("Clip is failed to Create");
		return nullptr;
	}

	return pInstance;
}

CResource* CClip::Copy_Resource(void* pArg)
{
	CClip* pCopyClip = new CClip(*this);

	if (FAILED(pCopyClip->Copy_Initialize(pArg)))
	{
		Safe_Release(pCopyClip);
		MSG_BOX("Copy Resource is failed To Clip");
		return nullptr;
	}

	return pCopyClip;
}

void CClip::Free()
{
	Super::Free();
}

NS_END
