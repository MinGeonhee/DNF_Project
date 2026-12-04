#include "CTexture.h"
#include "CShader.h"



CTexture::CTexture(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CResource(pDevice,pContext), m_wstrFileName{}, m_iTextureCnt{}
{
	m_eResourceType = RESOURCE_TYPE::TEXTURE;

}


HRESULT CTexture::Initialize(const wstring& Path, uint32 iTextureCnt)
{
	/* 파일 경로 3분활 */
	WCHAR	szDrive[MAX_PATH]; // 드라이브
	WCHAR	szDir[MAX_PATH]; // 경로
	WCHAR	szFileName[MAX_PATH]; // 파일명
	WCHAR	szEXT[MAX_PATH]; // 확장자명 => . 점 포함


	/* 드라이브 이름 , 경로 , 확장자명 중간에 밭는건 파일명인데  */
	_wsplitpath_s(Path.c_str(), szDrive, MAX_PATH, szDir, MAX_PATH, szFileName, MAX_PATH, szEXT, MAX_PATH);

	HRESULT hr{ E_FAIL };

	std::wstring wstrEXT = szEXT;
	for (uint32 i = 0; i < iTextureCnt; ++i)
	{
		ShaderResourceView* pSRV{ nullptr };
		ID3D11Resource* pResource{ nullptr };
		TCHAR szResult[MAX_PATH] = {};

		wsprintf(szResult, Path.c_str(), i);

		wstring Result = szResult;

		HRESULT hr = { E_FAIL };

		if (wstrEXT == L".dds")	// CreateDDs
			hr = DirectX::CreateDDSTextureFromFile(m_pDevice.Get(), Result.c_str(), &pResource, &pSRV);
		else if (wstrEXT == L".tga")	// 실패 리턴
		{
			MSG_BOX("Input File EXT is tga , return FAIL");
			return E_FAIL;
		}
		else
			hr = DirectX::CreateWICTextureFromFile(m_pDevice.Get(), Result.c_str(), &pResource, &pSRV);

		if (hr == E_FAIL)
			return E_FAIL;

		if (pSRV == nullptr)
			return E_FAIL;

		m_vecTexture.push_back(pSRV);

		Safe_Release(pResource);
	}

	m_wstrFileName = szFileName;

	m_iTextureCnt = iTextureCnt;


	return S_OK;
}

HRESULT CTexture::Initialize(ID3D11Texture2D* pTexture2DCom)
{
	if (pTexture2DCom == nullptr) return E_FAIL;

	ShaderResourceView* pSRV{ nullptr };

	if (FAILED(m_pDevice->CreateShaderResourceView(pTexture2DCom, nullptr, &pSRV)))
		return E_FAIL;
	NULLPTR_RETURN_EFAIL(pSRV);
	

	m_vecTexture.push_back(pSRV);
	m_iTextureCnt = Cast_Uint(m_vecTexture.size());

	return S_OK;
}

HRESULT		CTexture::Copy_Initialize(void* pArg)
{
	return S_OK;
}


HRESULT CTexture::Set_GPU_Texture(CShader* pShader, uint32 iIndex)
{
	NULLPTR_RETURN_EFAIL(pShader);
	if (iIndex >= m_iTextureCnt) return E_FAIL;

	return pShader->Set_GPU_Texture(m_vecTexture[iIndex]);
}

HRESULT CTexture::Set_GPU_Textures(CShader* pShader, uint32 iCountTex, uint32 iOffset)
{
	NULLPTR_RETURN_EFAIL(pShader);

	return pShader->Set_GPU_Textures(iCountTex, &m_vecTexture[0], iOffset);
}

HRESULT CTexture::Set_GPU_MixTextureArr(CShader* pShader, uint32 iCountTex, uint32 iOffset)
{
	NULLPTR_RETURN_EFAIL(pShader);

	return pShader->Set_GPU_MixTextureArr(iCountTex, &m_vecTexture[0], iOffset);
}

HRESULT CTexture::Set_GPU_MaskTexture(CShader* pShader)
{
	NULLPTR_RETURN_EFAIL(pShader);

	return pShader->Set_GPU_MaskTexture(m_vecTexture[0]);
}

//HRESULT CTexture::Set_GPU_ShaderResourceView(CShader* pShader, uint32 iTexCount, uint32 iOffset)
//{
//	//return pShader->;
//}
//
//HRESULT CTexture::Set_GPU_ShaderResourceViews(CShader* pShader)
//{
//	return E_NOTIMPL;
//}


CTexture* CTexture::Create(const wstring& Path, uint32 iTextureCnt, ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{

	CTexture* pInstance = new CTexture(pDevice,pContext);

	if (FAILED(pInstance->Initialize(Path, iTextureCnt)))
	{
		Safe_Release(pInstance);
		MSG_BOX("Texture is failed to Create");
		return nullptr;
	}

	return pInstance;

}

CTexture* CTexture::Create(ID3D11Texture2D* pTexture2DCom,ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
	CTexture* pInstance = new CTexture(pDevice, pContext);

	if (FAILED(pInstance->Initialize(pTexture2DCom)))
	{
		Safe_Release(pInstance);
		MSG_BOX("Texture is failed to Create");
		return nullptr;
	}

	return pInstance;
}

CResource* CTexture::Copy_Resource(void* pArg)
{
	CTexture* pCopyTexture = new CTexture(*this);

	if (FAILED(pCopyTexture->Copy_Initialize(pArg)))
	{
		Safe_Release(pCopyTexture);
		MSG_BOX("Copy Resource is failed To Texture");
		return nullptr;
	}

	return pCopyTexture;
}

void CTexture::Free()
{
	__super::Free();

	/* CTexture::Fee()*/

	for (auto& Texture : m_vecTexture)
		Safe_Release(Texture);

}