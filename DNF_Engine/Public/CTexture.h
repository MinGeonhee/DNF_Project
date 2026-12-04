#pragma once
#include "CResource.h"

namespace Engine
{
	class CShader;
}

NS_BEGIN(Engine)

class ENGINE_DLL  CTexture : public CResource
{
private:
	explicit CTexture(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual ~CTexture() {}
private:
	HRESULT	Initialize(const wstring& Path, uint32 iTextureCnt);
	HRESULT	Initialize(ID3D11Texture2D* pTexture2DCom);
	virtual HRESULT		Copy_Initialize(void* pArg);
public:
	ShaderResourceView*							GetShaderResourceView(uint32 iIndex= 0 ) { MAX_ENUM_CHECK_RETURN_NULLPTR(m_iTextureCnt, iIndex); return m_vecTexture[iIndex]; }
	ShaderResourceView**						GetShaderResourceViewPP(uint32 iIndex= 0 ) { MAX_ENUM_CHECK_RETURN_NULLPTR(m_iTextureCnt, iIndex); return &m_vecTexture[iIndex]; }
	const uint32&								Get_TextureCnt() const { return m_iTextureCnt; }

	/* Defualt Texture */
	HRESULT										Set_GPU_Texture(CShader* pShader, uint32 iIndex = 0);
	HRESULT										Set_GPU_Textures(CShader* pShader, uint32 iCountTex , uint32 iOffset = 0);

	/* Mix Textures */
	HRESULT										Set_GPU_MixTextureArr(CShader* pShader,uint32 iCountTex, uint32 iOffset = 0);
	HRESULT										Set_GPU_MaskTexture(CShader* pShader);

private:
	wstring										m_wstrFileName;
private:
	vector<ShaderResourceView*>					m_vecTexture;
	uint32										m_iTextureCnt;
public:
	static CTexture* Create(const wstring& Path, uint32 iTextureCnt,ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	static CTexture* Create( ID3D11Texture2D* pTexture2DCom ,ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);

	CResource*				Copy_Resource(void* pArg);

	virtual void			Free();
};

NS_END

