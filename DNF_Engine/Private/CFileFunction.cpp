#include "CFileFunction.h"
#include "CGameManager.h"
#include "CJsonFunction.h"
#include "CFilePath.h"
#include "EnumUtils.h"
#include "CCollider.h"

/* 단일 텍스처 로딩 */
ID3D11ShaderResourceView* CFileFunction::CreateShaderResourceViewReadFile(const std::wstring& _wstrFilePath, ComPtr<Device> _pDeviceCom)
{
	if (_wstrFilePath.empty()) return nullptr;
	if (_pDeviceCom == nullptr)  return nullptr;

	std::wstring wstrFilePath = _wstrFilePath;

	filesystem::path fsPath(wstrFilePath);
	/* 파일 확장자 검사 */
	std::wstring fsPathEXT = fsPath.extension();

	ID3D11ShaderResourceView* pSRV{nullptr};
	ID3D11Resource* pResource{ nullptr };

	HRESULT hr{ E_FAIL };

	if (fsPathEXT == L".dds")
		hr = DirectX::CreateDDSTextureFromFile(_pDeviceCom.Get(), wstrFilePath.c_str(), &pResource, &pSRV);
	else if (fsPathEXT == L".tga")
		MSG_BOX("TGA File is Can't Read");
	else
		hr = DirectX::CreateWICTextureFromFile(_pDeviceCom.Get(), wstrFilePath.c_str(), &pResource, &pSRV);

	Safe_Release(pResource);

	return pSRV;
}

vector<ID3D11ShaderResourceView*> CFileFunction::CreateShaderResourceViewsReadFile(const std::wstring& _wstrFilePath, uint32 iCountTex  ,ComPtr<Device> _pDevice)
{
	if (_wstrFilePath.empty()) return	vector<ID3D11ShaderResourceView*>();
	vector<ID3D11ShaderResourceView*> vecSRV{};
	wstring wstrFilePath= _wstrFilePath;
	filesystem::path fsFullPath(wstrFilePath);
	filesystem::path fsName(fsFullPath.filename());
	filesystem::path fsExt(fsName.extension());
	/* 이거 실제로도 제거해버리니 조심하자... 반환해주는게아니라 실제 이 객체에서 지워버린다 */
	filesystem::path fsPath(fsFullPath.remove_filename());

	HRESULT hr{ E_FAIL };

	for (uint32 i = 0; i < iCountTex; ++i)
	{
		ID3D11ShaderResourceView* pSRV{NULLPTR};
		ID3D11Resource* pResource{ nullptr };
		TCHAR szPath[MAX_PATH] = L"";

		/* i 채워주면될듯? */
		wsprintf(szPath, fsName.c_str() , i );
		wstring FinalPath = fsPath.wstring() + szPath;

		if (fsExt == L".dds")
			hr = DirectX::CreateDDSTextureFromFile(_pDevice.Get(), FinalPath.c_str(), &pResource, &pSRV);
		else if (fsExt == L".tga")
			MSG_BOX("TGA File is Can't Read");
		else
			hr = DirectX::CreateWICTextureFromFile(_pDevice.Get(), FinalPath.c_str(), &pResource, &pSRV);


		if (hr == E_FAIL)
		{
			for (auto& SRV : vecSRV)
				Safe_Release(SRV);
			return vector<ID3D11ShaderResourceView*>();
		}


		vecSRV.push_back(pSRV);


		Safe_Release(pResource);
	}

	/* 파일명이 %d 을 찾아서 변환해주자...*/	
	return vecSRV;
}

HRESULT CFileFunction::Save_ColliderData(const std::wstring& _wstrModelName,const CCollider* pCollider)
{
	if (_wstrModelName.empty()) return E_FAIL;

	nlohmann::ordered_json json;

	ifstream is(CFilePath::ColliderData_Path_Json);
	if (is.is_open())
	{
		is >> json;
		is.close();
	}

	string strName = WString_To_String(_wstrModelName);
	auto& Collider_Data = json[strName];
	COLLIDER_TYPE eType = pCollider->Get_ColliderType();


	ofstream os(CFilePath::ColliderData_Path_Json);
	os << json;
	os.close();
	
	return S_OK;
}

CCollider* CFileFunction::Load_ColliderData(const std::wstring& _wstrModelName)
{ 
	//if (_wstrModelName.empty()) return nullptr;
	//
	//ifstream fs(CFilePath::ColliderData_Path_Json);

	//if (!fs.is_open()) return nullptr;

	//nlohmann::ordered_json json;

	//fs >> json;

	//fs.close();

	//string strName = WString_To_String(_wstrModelName);

	//Component_Desc tCom_Desc{};
	//COLLIDERCOM_DESC tCollider_Desc{};
	//tCom_Desc.pColliderCom_Desc = &tCollider_Desc;

	//CCollider* pCollider{ nullptr };

	//if (!json.contains(strName))
	//{
	//	pCollider = static_cast<CCollider*>(CGameManager::GetInstance()->PrototypeManager_Clone_Prototype_InGlobal(PROTOTYPE_TYPE::COMPONENT, Proto_Com_ColliderBox, &tCom_Desc));
	//	return pCollider;
	//}

	//auto& Collider_Data = json[strName];

	//COLLIDER_TYPE eColliderType{};

	//CJsonFunction::Load_ColliderData(Collider_Data, eColliderType, tCollider_Desc.vColliderOffset , tCollider_Desc.vColliderScale);

	//if (eColliderType == COLLIDER_TYPE::SPHERE)
	//	pCollider = static_cast<CCollider*>(CGameManager::GetInstance()->PrototypeManager_Clone_Prototype_InGlobal(PROTOTYPE_TYPE::COMPONENT,Proto_Com_ColliderSphere, &tCom_Desc));
	//else if (eColliderType == COLLIDER_TYPE::BOX)
	//	pCollider = static_cast<CCollider*>(CGameManager::GetInstance()->PrototypeManager_Clone_Prototype_InGlobal(PROTOTYPE_TYPE::COMPONENT, Proto_Com_ColliderBox, &tCom_Desc));
	//else if (eColliderType == COLLIDER_TYPE::ROTBOX)
	//	pCollider = static_cast<CCollider*>(CGameManager::GetInstance()->PrototypeManager_Clone_Prototype_InGlobal(PROTOTYPE_TYPE::COMPONENT, Proto_Com_ColliderRotBox, &tCom_Desc));

	//NULLPTR_RETURN_NULLPTR(pCollider);

	return nullptr;
}




