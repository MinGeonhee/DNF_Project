#pragma once
#include "CGameObject.h"
#include "CSpriteAnimation.h"
#include "CAvatar.h"

NS_BEGIN(Engine)

FD CVIBuffer_Rect;
FD CShader;
FD CStateMachine;
FD CMovement;

/* 캐릭터 본체. 위치(Transform)와 애니메이션 진행(재생기)을 맡고, 입고 있는 아바타(CAvatar)의 레이어를 깊이 순서대로 그림 */
/* 플레이어 클래스, 직업처럼 게임 규칙에 속하는 정보는 여기 두지 않음 (Client 쪽 컴포넌트가 가짐) */
class ENGINE_DLL CCharacter : public CGameObject
{
	using Super = CGameObject;
public:
	/* 프로토타입을 만들 때 넘기는 정보. 같은 직업이면 전부 같은 값 */
	typedef struct Proto_Desc
	{
		wstring				wstrAvatarProtoTag{};	/* 이 캐릭터의 CAvatar 프로토타입 Tag (기본으로 입는 아바타와 피벗을 가짐) */
	}PROTO_DESC;

	/* Clone 할 때 넘기는 정보. 캐릭터마다 다른 값 */
	typedef struct Clone_Desc : public GAMEOBJECT_DESC
	{
		CHARACTER_TYPE		eCharacterType{ CHARACTER_TYPE::END };		/* Character Type */

		/* 붙일 CStateMachine 프로토타입 Tag. 비어 있으면 머신 없이 만들어짐 (클립은 Play_Clip으로 직접 재생) */
		wstring				wstrStateMachineProtoTag{};
		uint32				iStartState{ 0 };							/* 머신이 시작할 State Key */
	}CLONE_DESC;
protected:
	explicit CCharacter(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	explicit CCharacter(const CCharacter& Proto);
	virtual ~CCharacter() = default;
protected:
	HRESULT				Proto_Initialize(void* pProtoArg)			override;
	virtual HRESULT		Clone_Initialize(void* pArg)				override;
	virtual HRESULT		Ready_Component();
	virtual HRESULT		Ready_Avatar();
	virtual HRESULT		Ready_StateMachine(const CLONE_DESC* pCloneDesc);
public:
	virtual void		Pre_Update(float DT)						override;
	virtual void		Update(float DT)							override;
	virtual void		Late_Update(float DT)						override;
	virtual HRESULT		Add_RenderGroup()							override;
	virtual HRESULT		Render(FD CCameraObjectBase* pRenderCam)	override;
	virtual void		Add_ColliderGroup()							override;
public:
	/* Clip(무엇을)과 Action(어떻게)을 짝지어 재생. Action 이름이 비어 있으면 Clip 기본 속도 */
	/* false = 없는 Clip, 없는 Action, Action의 칸 수가 Clip과 다름 */
	bool				Play_Clip(const wstring& wstrClipName, const wstring& wstrActionName = L"", bool isRestart = false);
	bool				Is_ClipPlaying() const;		/* 반복하지 않는 클립은 끝나면 false */
	/* 이 속도로 움직이고, 좌우로 움직이면 그쪽을 봄. 움직이는 동안 매 프레임 부름 (안 부르면 바로 멈춤) */
	/* vVelocity : 1초에 움직일 양 (x = 오른쪽이 +, y = 위가 +) */
	void				Move(const Float2& vVelocity);
	/* 속도, 높이, 중력. 점프(Launch)나 밀려남처럼 방향을 바꾸지 않는 움직임은 여기로 직접 */
	CMovement*			Get_Movement() const { return m_pMovementCom; }
protected:
	CHARACTER_TYPE					m_eCharacterType;

	wstring							m_wstrAvatarProtoTag;	/* Clone 때 붙일 CAvatar 프로토타입 */

	/* 재생기. 캐릭터에 하나뿐이고 모든 레이어가 이 프레임 번호로 그려짐 */
	CSpriteAnimation*				m_pSpriteAnimCom;

	/* 입고 있는 아바타 전체. 부위별 레이어와 그리는 순서를 가짐. 갈아입히기는 CAvatar::Set_Parts */
	CAvatar*						m_pAvatarCom;

	/* 움직임. 바닥 위 속도와 높이를 가짐 */
	CMovement*						m_pMovementCom;

	/* 상태 머신. 없을 수 있음 (CLONE_DESC::wstrStateMachineProtoTag) */
	CStateMachine*					m_pStateMachineCom;
	CShader*						m_pShader;
	CVIBuffer_Rect*					m_pVIBuffer;
public:
	static CCharacter*				Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, void* pProtoArg = nullptr);
	virtual CGameObject*			Clone(void* pArg) override;
	virtual void					Free() override;
};

NS_END
