#include "CSpriteAnimation.h"
#include "CGameManager.h"

NS_BEGIN(Engine)

CSpriteAnimation::CSpriteAnimation(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
    : CComponent(pDevice,pContext)
    , m_iCols{1}
    , m_iRows{1}
    , m_pCurClip{nullptr}
    , m_fAcc{0}
    , m_isPlaying{false}
{
}

CSpriteAnimation::CSpriteAnimation(const CSpriteAnimation& Prototype)
    : CComponent(Prototype)
    , m_umapClips{ Prototype.m_umapClips }
    , m_iMaxFrame{ Prototype.m_iMaxFrame }
    , m_iCols{ Prototype.m_iCols }
    , m_iRows{ Prototype.m_iRows }
    , m_pCurClip{ nullptr }
    , m_fAcc{0}
    , m_isPlaying{false}
{
    /* 클립은 프로토타입과 같은 원본을 같이 씀 */
    for (auto& [wstrName, pClip] : m_umapClips)
        Safe_AddRef(pClip);
}

HRESULT CSpriteAnimation::Proto_Initialize(void* pProtoArg)
{
    if (FAILED(Super::Proto_Initialize(pProtoArg))) return E_FAIL;

    /* Sprite Animation */
    PROTO_DESC* pProtoDesc = static_cast<PROTO_DESC*>(pProtoArg);
    NULLPTR_RETURN_EFAIL(pProtoDesc); 

    /* 클립은 리소스. 원본을 같이 씀 (isCopy = false : AddRef 된 포인터를 받음) */
    for (const wstring& wstrTag : pProtoDesc->vecClipTags)
    {
        CClip* pClip = CGameManager::GetInstance()->ResourceManager_Get_Resource<CClip>(wstrTag, false);
        if (nullptr == pClip)
        {
            MSG_BOX("SpriteAnimation : Clip Tag is not found (Add Clip first)");
            return E_FAIL;
        }
        /* 같은 이름의 클립이 두 번 들어오면 잘못 넣은 것 */
        if (!m_umapClips.emplace(pClip->Get_Name(), pClip).second)
        {
            Safe_Release(pClip);
            MSG_BOX("SpriteAnimation : Clip Name is duplicated");
            return E_FAIL;
        }
        m_iMaxFrame = max(m_iMaxFrame, pClip->Get_MaxFrame());
    }

    return S_OK;
}

HRESULT CSpriteAnimation::Clone_Initialize(void* pArg)
{
    if(FAILED(Super::Clone_Initialize(pArg))) return E_FAIL;


    return S_OK;
}

void CSpriteAnimation::Update(float DT)
{
    if (!m_isPlaying || !m_pCurClip) return;

    const float fCount = static_cast<float>(m_pCurClip->Get_FrameCnt());

    m_fAcc += DT * m_pCurClip->Get_FPS();
    if (m_fAcc < fCount) return;

    if (m_pCurClip->Is_Loop())
        m_fAcc = fmodf(m_fAcc, fCount);
    else
    {
        /* 마지막 프레임에서 멈춤 */
        m_fAcc = fCount - 0.001f;
        m_isPlaying = false;
    }
}

bool CSpriteAnimation::Play_Clip(const wstring& wstrName, function<void()> EndFunc, bool isRestart)
{
    auto iter = m_umapClips.find(wstrName);
    if (iter == m_umapClips.end()) return false;

    if (!isRestart && m_isPlaying && m_pCurClip == iter->second) return true;

    m_pCurClip = iter->second;
    m_fAcc = 0.f;
    m_isPlaying = true;

    return true;
}

const wstring& CSpriteAnimation::Get_CurClip() const
{
    static const wstring wstrEmpty{};
    return m_pCurClip ? m_pCurClip->Get_Name() : wstrEmpty;
}

CSpriteAnimation* CSpriteAnimation::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, void* pProtoArg)
{
    CSpriteAnimation* pCom = new CSpriteAnimation(pDevice,pContext);
    if (FAILED(pCom->Proto_Initialize(pProtoArg)))
    {
        MSG_BOX("SpriteAnimation 프로토타입 생성 실패");
        Safe_Release(pCom);
        return nullptr;
    }

    return pCom;
}

CComponent* CSpriteAnimation::Clone(void* pArg)
{
    CSpriteAnimation* pCom = new CSpriteAnimation(*this);
    if (FAILED(pCom->Clone_Initialize(pArg)))
    {
        MSG_BOX("SpriteAnimation 클론 생성 실패");
        Safe_Release(pCom);
        return nullptr;
    }
    return pCom;
}

void CSpriteAnimation::Free()
{
    Super::Free();

    for (auto& [wstrName, pClip] : m_umapClips)
        Safe_Release(pClip);
    m_umapClips.clear();
}
NS_END
