#pragma once

#include "CBase.h"

namespace Engine
{
	class CGameManager;
	class CShader;
	class CSpriteAnimationComponent;
}

NS_BEGIN(Client)

/* Network test : my character (arrow keys) + one character per other connected client. */
/* Draws straight to the back buffer, no GameObject / Scene yet.                         */
/* Logical position = (x, z) on the floor. Screen = (x, z * FLOOR_RATIO), ortho.          */
/* Depth = z, so the depth buffer puts whoever stands in front on top (no sorting).      */
class CTestWorld final : public CBase
{
private:
	explicit CTestWorld();
	virtual ~CTestWorld() = default;

public:
	HRESULT		Initialize(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	void		Update(float DT);
	HRESULT		Render();

private:
	/* one component per character (mine + every peer). nullptr = failed */
	CSpriteAnimationComponent*	Make_Animator();
	HRESULT		Draw_Character(CSpriteAnimationComponent* pAnim, float fX, float fZ, bool isLeft);

private:
	CGameManager*			m_pGameManager{ nullptr };
	ComPtr<DeviceContext>	m_pContext;

	/* only for Set_GPU_Canvas. The same shader object the components share */
	CShader*				m_pShader{ nullptr };

	/* mine : written here, sent to the server by the engine */
	Net::NetVar<float>		m_fPosX;
	Net::NetVar<float>		m_fPosZ;
	Net::NetVar<bool>		m_isLeft;
	Net::NetVar<bool>		m_isMove;
	CSpriteAnimationComponent*	m_pSpriteAnimCom{ nullptr };

	/* others : values are read from the engine by owner key, only the animation state lives here */
	unordered_map<uint64_t, CSpriteAnimationComponent*>	m_umapPeerAnims;

public:
	static CTestWorld*	Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual void		Free() override;
};

NS_END
