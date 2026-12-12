#pragma once
#include "CBase.h"

namespace Engine
{
	class CGameManager;
	class CResource;
}


NS_BEGIN(Engine)

class ENGINE_DLL CResourceManager : public CBase
{
private:
	explicit CResourceManager(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual ~CResourceManager() {}

private:
	CResource* Find_Resrouce(type_index tType, const wstring& wstrKey);

	HRESULT		Ready_Default_Shader();
	HRESULT		Ready_Default_Texture();
	HRESULT		Ready_Default_Material();
	HRESULT		Ready_Default_Model();

public:
	HRESULT		Ready_DefaultResource();




	CResource* Get_Resource(type_index tType, const wstring& wstrKey, bool isCopy, void* pArg = nullptr);
	HRESULT    Add_Resource(const wstring& wstrKey, CResource* pResource);
private:
	unordered_map<type_index, unordered_map<wstring, CResource*>>	m_umapResource;
private:
	CGameManager*			m_pGameManager;

	ComPtr<Device>		   m_pDevice;
	ComPtr<DeviceContext>  m_pDeviceContext;
public:
	static	CResourceManager* Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual	void Free();
};

NS_END

