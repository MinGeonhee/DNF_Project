#include "CSpriteAnimation.h"
#include "CGameManager.h"

NS_BEGIN(Engine)

CSpriteAnimation::CSpriteAnimation(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
    : CComponent(pDevice,pContext)
    , m_pCurClip{nullptr}
    , m_fAcc{0}
    , m_isPlaying{false}
{
}

CSpriteAnimation::CSpriteAnimation(const CSpriteAnimation& Prototype)
    : CComponent(Prototype)
    , m_umapClips{ Prototype.m_umapClips }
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

    /* 지금 칸이 1초에 몇 번 넘어가는 속도인지 : 칸별 시간이 있으면 그 값, 없으면 Clip의 FPS */
    /* 한 프레임에 칸을 여러 개 건너뛸 만큼 DT가 크면 건너뛴 칸의 시간은 반영되지 않음 */
    const float fFPS = m_vecFrameMs.empty() ? m_pCurClip->Get_FPS() : 1000.f / m_vecFrameMs[static_cast<size_t>(m_fAcc)];

    m_fAcc += DT * m_fSpeedRate * fFPS;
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

bool CSpriteAnimation::Play_Clip(const wstring& wstrName, bool isRestart)
{
    auto iter = m_umapClips.find(wstrName);
    if (iter == m_umapClips.end()) return false;

    if (!isRestart && m_isPlaying && m_pCurClip == iter->second) return true;

    m_pCurClip = iter->second;
    m_fAcc = 0.f;
    m_isPlaying = true;

    /* 속도는 클립마다 다시 정함 (이전 클립의 칸별 시간은 칸 수가 맞지 않음) */
    m_fSpeedRate = 1.f;
    m_vecFrameMs.clear();

    return true;
}

bool CSpriteAnimation::Set_PlaySpeed(float fSpeedRate, const vector<float>& vecFrameMs)
{
    if (nullptr == m_pCurClip || fSpeedRate <= 0.f) return false;
    if (!vecFrameMs.empty() && vecFrameMs.size() != m_pCurClip->Get_FrameCnt()) return false;
    for (float fFrameMs : vecFrameMs)
        if (fFrameMs <= 0.f) return false;

    m_fSpeedRate = fSpeedRate;
    m_vecFrameMs = vecFrameMs;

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
