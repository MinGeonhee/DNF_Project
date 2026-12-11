#include "CResourceManager.h"
#include "CGameManager.h"
#include "CResource.h"
#include "CShader.h"
#include "CTexture.h"
#include "CMaterial.h"
#include "CModel.h"

CResourceManager::CResourceManager(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
    : m_pDevice(pDevice) , m_pDeviceContext(pContext) , m_pGameManager(CGameManager::GetInstance())
{
    Safe_AddRef(m_pGameManager);
}

CResource* CResourceManager::Find_Resrouce(type_index tType, const wstring& wstrKey)
{
    auto iterType = m_umapResource.find(tType);
    if (iterType == m_umapResource.end()) return nullptr;

    auto iter = iterType->second.find(wstrKey);
    if (iter == iterType->second.end()) return nullptr;

    return iter->second;
}

HRESULT CResourceManager::Ready_Default_Shader()
{
    CShader* pShader{ nullptr };

    pShader = CShader::Create(L"../../DNF_Engine/Bin/Shader/Shader_EngineUI.hlsl", VTXPOSTEX().GetInputElementDesc().data(), VTXPOSTEX().GetInputElementDescSize(), m_pDevice, m_pDeviceContext);
    NULLPTR_RETURN_EFAIL(pShader);
    if (FAILED(Add_Resource(Shader_EngineUI, pShader))) return E_FAIL;

    pShader = CShader::Create(L"../../DNF_Engine/Bin/Shader/Shader_Deferred.hlsl", VTXPOSTEX().GetInputElementDesc().data(), VTXPOSTEX().GetInputElementDescSize(), m_pDevice, m_pDeviceContext);
    NULLPTR_RETURN_EFAIL(pShader);
    if (FAILED(Add_Resource(Shader_Deferred, pShader))) return E_FAIL;
    pShader->Add_EffectVariable(EFFECT_VAL_TYPE::TEXTURE,"g_DiffuseTexture");
    pShader->Add_EffectVariable(EFFECT_VAL_TYPE::TEXTURE,"g_NormalTexture");
    pShader->Add_EffectVariable(EFFECT_VAL_TYPE::TEXTURE,"g_ShadeTexture");
    pShader->Add_EffectVariable(EFFECT_VAL_TYPE::TEXTURE,"g_DepthTexture");
    pShader->Add_EffectVariable(EFFECT_VAL_TYPE::TEXTURE,"g_SpecularTexture");


    pShader->Add_EffectVariable(EFFECT_VAL_TYPE::MATRIX,"g_GlobalInvProjMatrix");


    return S_OK;
}

HRESULT CResourceManager::Ready_Default_Texture()
{
    if (FAILED(m_pGameManager->ResourceManager_Add_Resource(L"ScreenFade", CTexture::Create(L"../../Resource/UI/ScreenFade.jpg", 1, m_pDevice, m_pDeviceContext))))
        return E_FAIL;

    return S_OK;
}
HRESULT CResourceManager::Ready_Default_Material()
{
    return S_OK;
}
HRESULT CResourceManager::Ready_Default_Model()
{
    return S_OK;
}
HRESULT CResourceManager::Ready_DefaultResource()
{
    if (FAILED(Ready_Default_Shader()))
        return E_FAIL;

    if (FAILED(Ready_Default_Texture()))
        return E_FAIL;

    return S_OK;
}

CResource* CResourceManager::Get_Resource(type_index tType, const wstring& wstrKey, bool isCopy, void* pArg)
{
    CResource* pFind = Find_Resrouce(tType, wstrKey);
    NULLPTR_RETURN_NULLPTR(pFind);

    if (isCopy == false)
    {
        Safe_AddRef(pFind);
        return pFind;
    }
    else
        return pFind->Copy_Resource(pArg);
}

HRESULT  CResourceManager::Add_Resource(const wstring& wstrKey,CResource* pResource)
{
    NULLPTR_RETURN_EFAIL(pResource);

    /* 실제 클래스 타입으로 분류. Get_Resource<T>의 T와 정확히 같은 타입이어야 찾아짐 */
    if (!m_umapResource[typeid(*pResource)].emplace(wstrKey, pResource).second) return E_FAIL;

    return S_OK;
}

CResourceManager* CResourceManager::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
    return new CResourceManager(pDevice, pContext);
}

void CResourceManager::Free()
{
    __super::Free();

    /* 원본삭제 */
    for (auto& ResourceMap : m_umapResource)
        for (auto& Resource : ResourceMap.second)
            Safe_Release(Resource.second);

    Safe_Release(m_pGameManager);
}
