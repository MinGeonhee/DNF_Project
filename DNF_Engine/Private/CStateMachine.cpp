#include "CStateMachine.h"
#include "CState.h"

CStateMachine::CStateMachine(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
    : CComponent(pDevice,pContext)
    , m_umapState{}
    , m_iCurState{ NONE_STATE }
    , m_vecChangeStateDesc{}
{
}

CStateMachine::CStateMachine(const CStateMachine& Prototype)
    : CComponent(Prototype)
    , m_umapState{}
    , m_iCurState{ NONE_STATE }
    , m_vecChangeStateDesc{}
{
    /* State는 객체마다 따로 가진다. 프로토타입의 State를 복사 생성 */
    for (auto& [iKey, pState] : Prototype.m_umapState)
        m_umapState.emplace(iKey, pState->Clone());
}

CStateMachine::~CStateMachine()
{
}

HRESULT CStateMachine::Proto_Initialize(void* pProtoArg)
{
    if(FAILED(Super::Proto_Initialize(pProtoArg))) return E_FAIL;

    PROTO_DESC* pDesc = static_cast<PROTO_DESC*>(pProtoArg);
    NULLPTR_RETURN_EFAIL(pDesc);

    
    /* 생성될 State 모음 */
    for (auto& [pState, iKey] : pDesc->vecStateData)
    {
        if (!m_umapState.emplace(iKey, pState).second)
        {
            MSG_BOX("같은 State Key가 등록되려합니다");
            return E_FAIL;    /* 같은 키가 이미 등록됨 */
        }
    }

    return S_OK;
}

HRESULT CStateMachine::Clone_Initialize(void* pCloneArg)
{
    if (FAILED(Super::Clone_Initialize(pCloneArg))) return E_FAIL;

    CLONE_DESC* pDesc = static_cast<CLONE_DESC*>(pCloneArg);
    NULLPTR_RETURN_EFAIL(pDesc);

    /* 복사 생성에 실패한 State가 있으면 실패 */
    for (auto& [iKey, pState] : m_umapState)
    {
        NULLPTR_RETURN_EFAIL(pState);
    }

    /* State 바꾸기 */
    Request_ChangeState(CHANGE_DESC{ pDesc->iStartState });

    return S_OK;
}

void CStateMachine::Pre_Update(float DT)
{
    /* State 변환 실패시 Return */
    if (FAILED(Process_Change_State_Request())) return;

    if(m_iCurState != NONE_STATE) m_umapState[m_iCurState]->Pre_Update(this, DT);
}

void CStateMachine::Update(float DT)
{
    if(m_iCurState != NONE_STATE) m_umapState[m_iCurState]->Update(this, DT);
}

void CStateMachine::Late_Update(float DT)
{
    if(m_iCurState != NONE_STATE) m_umapState[m_iCurState]->Late_Update(this, DT);
}


void CStateMachine::Request_ChangeState(const CHANGE_DESC& tChangeDesc)
{
    this->m_vecChangeStateDesc.push_back(tChangeDesc);
}

HRESULT CStateMachine::Process_Change_State_Request()
{
    if (m_vecChangeStateDesc.empty()) return S_OK;

    CHANGE_DESC tDesc = m_vecChangeStateDesc.back();
    m_vecChangeStateDesc.clear();

    /* 저장된 State가 없는 경우 */
    if (m_umapState.find(tDesc.iChangState) == m_umapState.end())
    {
        MSG_BOX("바뀔 State가 없는 State 입니다");
        return E_FAIL;
    }

    /* 같은 State로 진입하는 것을 막을 경우 */
    if (m_iCurState == tDesc.iChangState) if (!m_umapState[m_iCurState]->Get_IsCanChangeSameState())
    {
        MSG_BOX("같은 State로 진입하는 것이 금지된 State입니다");
        return E_FAIL;
    }
    
    if(m_iCurState != NONE_STATE) m_umapState[m_iCurState]->Exit(this);
    m_iCurState = tDesc.iChangState;
    m_umapState[m_iCurState]->Enter(this);

    return S_OK;
}

CStateMachine* CStateMachine::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, void* pProtoArg)
{
    CStateMachine* pCom = new CStateMachine(pDevice,pContext);

    if (FAILED(pCom->Proto_Initialize(pProtoArg)))
    {
        Safe_Release(pCom);
        MSG_BOX("State Machine 프로토타입 생성 실패");
        return nullptr;
    }

    return pCom;
}

CComponent* CStateMachine::Clone(void* pArg)
{
    CStateMachine* pCom = new CStateMachine(*this);

    if (FAILED(pCom->Clone_Initialize(pArg)))
    {
        Safe_Release(pCom);
        MSG_BOX("State Machine 클론 생성 실패");
        return nullptr;
    }

    return pCom;
}

void CStateMachine::Free()
{
    Super::Free();

    for (auto& [idx, state] : m_umapState) Safe_Release(state);
}
