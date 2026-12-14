#pragma once
#include "CComponent.h"

NS_BEGIN(Engine)

/* 캐릭터의 움직임을 한곳에서 맡는 컴포넌트 : 바닥 위 이동(속도, 미끄러짐)과 높이(점프, 중력) */
/* 축은 세 개. x = 좌우, y = 깊이(화면 위아래로 걷는 것), 높이 = 바닥에서 뜬 정도 */
/* x, y는 주인의 Transform 위치를 직접 옮김. 높이는 Transform에 넣지 않고 따로 가짐 : 그릴 때만 y에 더함 (바닥 위치는 그대로) */
/* 주인이 CGameObject여야 함. 주인이 자기 Update에서 이 컴포넌트의 Update를 부름 */
class ENGINE_DLL CMovement final : public CComponent
{
	using Super = CComponent;
public:
	static constexpr const wchar_t*	PROTO_TAG = L"Proto_Component_Movement";	/* 엔진이 기본으로 등록해 둠 */
protected:
	explicit CMovement(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	explicit CMovement(const CMovement& Prototype) = default;
	virtual ~CMovement() = default;
public:
	/* 속도만큼 위치를 옮기고, 바닥이면 미끄러짐을, 공중이면 중력을 적용 */
	virtual void	Update(float DT) override;
public:
	/* 바닥 위 속도 (1초에 움직일 양. x = 오른쪽이 +, y = 위가 +) */
	/* 움직이는 동안에는 매 프레임 넣어 줌. 넣지 않으면 바로 멈춤 (기본은 미끄러짐 없음) */
	void			Set_Velocity(const Float2& vVelocity)	{ m_vVelocity = vVelocity; }
	void			Add_Velocity(const Float2& vVelocity)	{ m_vVelocity.x += vVelocity.x; m_vVelocity.y += vVelocity.y; }	/* 밀려남 등 */
	const Float2&	Get_Velocity() const					{ return m_vVelocity; }
	void			Stop()									{ m_vVelocity = Float2(0.f, 0.f); }		/* 미끄러짐 없이 바로 멈춤 */

	/* 미끄러짐 : 속도를 넣지 않을 때 1초에 줄어드는 속도. 클수록 빨리 멈춤. 0이면 멈추지 않음. 바닥에서만 적용 */
	/* 기본값은 FLT_MAX = 바로 멈춤. 빙판, 밀려남처럼 미끄러져야 할 때만 작은 값을 넣음 */
	void			Set_Friction(float fFriction)			{ m_fFriction = fFriction; }
public:
	/* 위로 띄움 (점프, 맞아서 뜸). fSpeed : 처음 올라가는 속도 */
	void			Launch(float fSpeed)					{ m_fHeightSpeed = fSpeed; }
	bool			Is_InAir() const						{ return m_fHeight > 0.f || m_fHeightSpeed > 0.f; }
	float			Get_Height() const						{ return m_fHeight; }
	float			Get_HeightSpeed() const					{ return m_fHeightSpeed; }		/* + 면 올라가는 중, - 면 내려오는 중 */
	/* 높이를 직접 정함 (스킬이 궤적을 직접 그릴 때). 보통 Set_UseGravity(false)와 같이 씀 */
	void			Set_Height(float fHeight)				{ m_fHeight = max(0.f, fHeight); }

	void			Set_Gravity(float fGravity)				{ m_fGravity = fGravity; }
	void			Set_UseGravity(bool isUseGravity)		{ m_isUseGravity = isUseGravity; }
private:
	Float2			m_vVelocity{ 0.f, 0.f };	/* 바닥 위 속도 */
	float			m_fFriction{ FLT_MAX };		/* 1초에 줄어드는 속도. FLT_MAX = 바로 멈춤 */

	float			m_fHeight{ 0.f };			/* 바닥에서 뜬 높이 */
	float			m_fHeightSpeed{ 0.f };		/* 위로 올라가는 속도 */
	float			m_fGravity{ 1800.f };		/* 1초에 줄어드는 올라가는 속도 */
	bool			m_isUseGravity{ true };
public:
	static CMovement*		Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual CComponent*		Clone(void* pArg) override;
};

NS_END
