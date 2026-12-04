#pragma once

#include "CBase.h"
#include "CSpriteAnimator.h"

namespace Engine
{
	class CGameManager;
	class CShader;
	class CTexture;
	class CVIBuffer_Rect;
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
	CSpriteAnimator	Make_Animator() const;
	HRESULT			Draw_Character(float fX, float fZ, bool isLeft, uint32 iFrame);

private:
	CGameManager*			m_pGameManager{ nullptr };
	ComPtr<DeviceContext>	m_pContext;

	CShader*				m_pShader{ nullptr };
	CTexture*				m_pTexture{ nullptr };
	CVIBuffer_Rect*			m_pVIBuffer{ nullptr };

	/* mine : written here, sent to the server by the engine */
	Net::NetVar<float>		m_fPosX;
	Net::NetVar<float>		m_fPosZ;
	Net::NetVar<bool>		m_isLeft;
	Net::NetVar<bool>		m_isMove;
	CSpriteAnimator			m_Anim;

	/* others : values are read from the engine by owner key, only the animation state lives here */
	unordered_map<uint64_t, CSpriteAnimator>	m_umapPeerAnims;

public:
	static CTestWorld*	Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual void		Free() override;
};

NS_END
