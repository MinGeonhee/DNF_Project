#include "CSpriteAnimation.h"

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
    , m_iCols{ Prototype.m_iCols }
    , m_iRows{ Prototype.m_iRows }
    , m_pCurClip{ nullptr }
    , m_fAcc{0}
    , m_isPlaying{false}
{
}

HRESULT CSpriteAnimation::Proto_Initialize(void* pProtoArg)
{
    if (FAILED(Super::Proto_Initialize(pProtoArg))) return E_FAIL;

    /* Sprite Animation */
    PROTO_DESC* pProtoDesc = static_cast<PROTO_DESC*>(pProtoArg);
    NULLPTR_RETURN_EFAIL(pProtoDesc); 

    //shared_ptr<vector<CLIP>>

    /* 프레임이 비어 있는 클립은 재생할 수 없으니 여기서 걸러 냄 */
    for (const CLIP& tClip : pProtoDesc->vecClip )
    {
        if (tClip.vecFrames.empty())
        {
            MSG_BOX("SpriteAnimation : 프레임이 비어 있는 클립이 있음");
            return E_FAIL;
        }
        m_iMaxFrame = max(m_iMaxFrame, *std::max_element(tClip.vecFrames.begin(), tClip.vecFrames.end()));
    }

    m_pClips = make_shared<const vector<CLIP>>(pProtoDesc->vecClip);
    NULLPTR_RETURN_EFAIL(m_pClips);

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

    const float fCount = static_cast<float>(m_pCurClip->vecFrames.size());

    m_fAcc += DT * m_pCurClip->fFPS;
    if (m_fAcc < fCount) return;

    if (m_pCurClip->isLoop)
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
    if (!m_pClips) return false;

    auto iter = std::find_if(m_pClips->begin(), m_pClips->end(), [&](const CLIP& tClip) { return tClip.wstrName == wstrName; });
    if (iter == m_pClips->end()) return false;

    if (!isRestart && m_isPlaying && m_pCurClip == &*iter) return true;

    m_pCurClip = &*iter;
    m_fAcc = 0.f;
    m_isPlaying = true;

    return true;
}

const wstring& CSpriteAnimation::Get_CurClip() const
{
    static const wstring wstrEmpty{};
    return m_pCurClip ? m_pCurClip->wstrName : wstrEmpty;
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
}
NS_END
