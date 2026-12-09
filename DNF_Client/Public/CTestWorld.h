#pragma once

#include "CBase.h"

NS_BEGIN(Client)

/* 테스트용 월드. 지금은 비워 둠 */
class CTestWorld final : public CBase
{
private:
	explicit CTestWorld();
	virtual ~CTestWorld() = default;

public:
	HRESULT		Initialize(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	void		Update(float DT);
	HRESULT		Render();

public:
	static CTestWorld*	Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual void		Free() override;
};

NS_END
