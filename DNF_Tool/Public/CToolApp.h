#pragma once

#include "CBase.h"

namespace Engine
{
	class CGameManager;
}

NS_BEGIN(Tool)

// 엔진 초기화와 프레임 흐름(Update/Render)을 담당한다. Client의 CMainApp과 같은 흐름, 서버 연결만 뺀다.
class CToolApp final : public CBase
{
private:
	explicit CToolApp();
	virtual ~CToolApp();

public:
	HRESULT						Initialize();
	void						Update(float fTimeDelta);
	HRESULT						Render();

private:
	CGameManager*				m_pGameManager{ nullptr };

	ComPtr<Device>				m_pDevice;
	ComPtr<DeviceContext>		m_pContext;

	Engine_Desc					m_tEngineDesc{};

	class CToolShell*			m_pToolShell{ nullptr };

public:
	virtual void				Free() override;
	static CToolApp*			Create();
};

NS_END
