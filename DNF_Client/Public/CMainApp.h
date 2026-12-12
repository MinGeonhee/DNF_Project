#pragma once

#include "CBase.h"

namespace Engine
{
	class CGameManager;
}

NS_BEGIN(Client)

class CMainApp final : public CBase
{
private:
	explicit CMainApp();
	virtual ~CMainApp();

public:
	HRESULT						Initialize();
	void						Update(float DT);
	HRESULT						Render();
private:
	HRESULT						Ready_Shader();		/* 모든 씬이 같이 쓰는 셰이더. 로더 스레드가 아니라 여기(메인 스레드)에서 만듦 */
	HRESULT						Ready_RegisterSceneFactory();
	HRESULT						Ready_Scene(SCENEID eType);

private:
	CGameManager*				m_pGameManager;

	ComPtr<Device>				m_pDevice;
	ComPtr<DeviceContext>		m_pContext;

	Engine_Desc					m_EngineDesc{};

public:
	virtual void				Free() override;
	static CMainApp*			Create();
};

NS_END
