#include "CSpriteAnimationComponent.h"
#include "CGameManager.h"
#include "CTexture.h"
#include "CTransform.h"
#include "CShader.h"
#include "CVIBuffer_Rect.h"
#include "CSpriteAnimator.h"
NS_BEGIN(Engine)

CSpriteAnimationComponent::CSpriteAnimationComponent(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
    : CComponent(pDevice,pContext)
    , m_pTexture{nullptr}
    , m_cSpriteAnimator{}
    , m_pGameManager{CGameManager::GetInstance()}
    , m_pVIBuffer{nullptr}
    , m_strRenderPass{}
    , m_pShader{nullptr}
{
    Safe_AddRef(m_pGameManager);
}

CSpriteAnimationComponent::CSpriteAnimationComponent(const CSpriteAnimationComponent& Prototype)
    : CComponent(Prototype)
    , m_pTexture{nullptr}
    , m_cSpriteAnimator{}
    , m_pGameManager(CGameManager::GetInstance())
    , m_pShader{nullptr}
    , m_strRenderPass{"Default"}
    , m_pVIBuffer{Prototype.m_pVIBuffer}
{
    Safe_AddRef(m_pGameManager);
    Safe_AddRef(m_pVIBuffer);
}

HRESULT CSpriteAnimationComponent::Proto_Initialize()
{
    if (FAILED(Super::Proto_Initialize())) return E_FAIL;

    m_pVIBuffer =
        static_cast<CVIBuffer_Rect*>(
            m_pGameManager->PrototypeManager_Clone_Prototype_InGlobal(PROTOTYPE_TYPE::COMPONENT, L"Proto_Component_VIBuffer_Rect", nullptr));
    NULLPTR_RETURN_EFAIL(m_pVIBuffer);


    return S_OK;
}

HRESULT CSpriteAnimationComponent::Clone_Initialize(void* pArg)
{
    if(FAILED(Super::Clone_Initialize(pArg))) return E_FAIL;

    SPRITE_ANIM_COM_DESC* pDesc = static_cast<SPRITE_ANIM_COM_DESC*>(pArg);
    NULLPTR_RETURN_EFAIL(pDesc); /* 해당 Clone은 반드시 Arg를 포함해야함 */

    /* Texture 가져오기 없는 리소스인 경우 nullptr 반환 체크*/
    /* isCopy = false : 원본을 공유(AddRef). CTexture / CShader는 복사 생성자가 없어서 복사하면 같은 포인터를 두 번 Release하게 됨 */
    m_pTexture =
        static_cast<CTexture*>(m_pGameManager->ResourceManager_Get_Resource(pDesc->wstrTextureTag, RESOURCE_TYPE::TEXTURE, false));
    NULLPTR_RETURN_EFAIL(m_pTexture);

    /* 해당 SpriteAnimation에서 사용할 쉐이더  */
    m_pShader =
        static_cast<CShader*>(m_pGameManager->ResourceManager_Get_Resource(pDesc->wstrShaderTag, RESOURCE_TYPE::SHADER, false));
    NULLPTR_RETURN_EFAIL(m_pShader);

    /* 해당 쉐이더에서 사용할 Pass이름 */
    m_strRenderPass = pDesc->strRenderPass.empty() ? "Default"  : pDesc->strRenderPass;

    /* Clip넣기 */
    if (FAILED(Add_Clip(pDesc->vecClips))) return E_FAIL;

    return S_OK;
}

void CSpriteAnimationComponent::Pre_Update(float DT)
{
    
}

void CSpriteAnimationComponent::Update(float DT)
{
    m_cSpriteAnimator.Update(DT); /* Animation 재생 */
}

void CSpriteAnimationComponent::Late_Update(float DT)
{

}

HRESULT CSpriteAnimationComponent::Render(FD CCameraObjectBase* pRenderCam)
{
    NULLPTR_RETURN_EFAIL(pRenderCam);
    NULLPTR_RETURN_EFAIL(m_pOwner);

    return Render_Sprite(static_cast<CGameObject*>(m_pOwner)->GetTransform()->Get_matWorld(), m_cSpriteAnimator.Get_Frame());
}

HRESULT CSpriteAnimationComponent::Render_Sprite(const Float4x4& matWorld, uint32 iFrame)
{
    NULLPTR_RETURN_EFAIL(m_pTexture);
    NULLPTR_RETURN_EFAIL(m_pShader);
    NULLPTR_RETURN_EFAIL(m_pVIBuffer);

    if (FAILED(m_pShader->Set_GPU_Transform(matWorld)))             return E_FAIL;
    if (FAILED(m_pTexture->Set_GPU_Texture(m_pShader, iFrame)))     return E_FAIL;
    if (FAILED(m_pShader->Apply_Pass(m_strRenderPass)))             return E_FAIL;
    if (FAILED(m_pVIBuffer->Bind_Resource()))                       return E_FAIL;

    return m_pVIBuffer->Draw();
}

#ifdef _DEBUG
void CSpriteAnimationComponent::ImGuiUpdate()
{
}
#endif

bool CSpriteAnimationComponent::Play_Clip(const wstring& wstrName)
{
    return m_cSpriteAnimator.Play_Clip(wstrName);
}

HRESULT CSpriteAnimationComponent::Add_Clip(const CSpriteAnimator::CLIP& tClip)
{
    NULLPTR_RETURN_EFAIL(m_pTexture);
    if (tClip.vecFrames.empty()) return E_FAIL;

    /* 가장 큰 프레임 번호가 텍스처 장수 안에 들어와야 함 (150장이면 0 ~ 149) */
    uint32 iTexCount = m_pTexture->Get_TextureCnt();
    if (*std::max_element(tClip.vecFrames.begin(), tClip.vecFrames.end()) >= iTexCount)
    {
        MSG_BOX(" Add Clip 중 개수 문제 발생 ");
        return E_FAIL;
    }
    m_cSpriteAnimator.Add_Clip(tClip);

    return S_OK;
}


HRESULT CSpriteAnimationComponent::Add_Clip(const vector<CSpriteAnimator::CLIP>& vecClip)
{
    for (const CSpriteAnimator::CLIP& tClip : vecClip)
        if (FAILED(Add_Clip(tClip)))
            return E_FAIL;

    return S_OK;
}


CSpriteAnimationComponent* CSpriteAnimationComponent::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
    CSpriteAnimationComponent* pCom = new CSpriteAnimationComponent(pDevice,pContext);
    if (FAILED(pCom->Proto_Initialize()))
    {
        MSG_BOX("SpriteAnimationComponent 프로토타입 생성 실패");
        Safe_Release(pCom);
        return nullptr;
    }

    return pCom;
}

CComponent* CSpriteAnimationComponent::Clone(void* pArg)
{
    CSpriteAnimationComponent* pCom = new CSpriteAnimationComponent(*this);
    if (FAILED(pCom->Clone_Initialize(pArg)))
    {
        MSG_BOX("SpriteAnimationComponent 클론 생성 실패");
        Safe_Release(pCom);
        return nullptr;
    }
    return pCom;
}

void CSpriteAnimationComponent::Free()
{
    Super::Free();

    Safe_Release(m_pGameManager);
    Safe_Release(m_pTexture);
    Safe_Release(m_pShader);
    Safe_Release(m_pVIBuffer);
}
NS_END
