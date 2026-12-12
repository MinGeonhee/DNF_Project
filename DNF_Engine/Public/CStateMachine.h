#pragma once
#include "CComponent.h"

NS_BEGIN(Engine)

class CState;


class ENGINE_DLL CStateMachine : public CComponent
{
    const static inline uint32 NONE_STATE{ UINT32_MAX };
    using  Super = CComponent;
public:
    typedef struct Proto_Desc
    {
        /* 해당 머신에서 사용할 State 모음 */ /* Proto type => State저장소 추후 Struct로 뺼 예정 */
        vector<pair<CState*, uint32>> vecStateData{};
    }PROTO_DESC;

    typedef struct Clone_Desc
    {
        uint32 iStartState{};   /* 시작할 State */
    }CLONE_DESC;

    typedef struct Change_Desc /* CState가 변경 될 때 사용될 변경 데이터 */
    {
        uint32  iChangState{0};  /* 다음으로 변경될 State */
    }CHANGE_DESC;
protected:
    explicit CStateMachine(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
    explicit CStateMachine(const CStateMachine& Prototype);
    virtual ~CStateMachine() = default;
protected:
    virtual HRESULT         Proto_Initialize(void* pProtoArg)override;
    virtual HRESULT         Clone_Initialize(void* pArg)override;
public:
    virtual void            Pre_Update(float DT)    override;
    virtual void            Update(float DT)        override;
    virtual void            Late_Update(float DT)   override;
public:
    void                    Request_ChangeState(const CHANGE_DESC& tChangeDesc);
private:
    HRESULT                 Process_Change_State_Request();
private:
    unordered_map<uint32, CState*>      m_umapState; /* 해당 Machine에서 사용할 State모음 (Clone 때 복사 생성, 비공유) */
    uint32                              m_iCurState; /* 내 현재 State (비공유) */

    /* 최종적으로 마지막 요청만 받아지게 */
    vector<Change_Desc>     m_vecChangeStateDesc{};
public:
    static  CStateMachine*  Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext ,void* pProtoArg = nullptr);
    virtual CComponent*     Clone(void* pArg) override;
    virtual void            Free()override;
};

NS_END

