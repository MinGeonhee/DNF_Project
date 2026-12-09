#pragma once
#include "CScene.h"

NS_BEGIN(Client)

class CTestWorld;

/* 로딩이 끝나면 들어오는 씬. 지금은 테스트용 CTestWorld 를 그대로 돌림 */
class CTitle_Scene final : public CScene
{
private:
	explicit				CTitle_Scene(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual					~CTitle_Scene() = default;
	HRESULT					Initialize(const CreateScene_Desc& tCreateSceneDesc) override;
public:
	void					Update(float DT) override;
	HRESULT					Render() override;
	virtual void			Ready_CollisionTable() override;
public:
	std::string				GetSceneName() override;
private:
	CTestWorld*				m_pTestWorld;
public:
	static CTitle_Scene*	Create(const CreateScene_Desc& tCreateSceneDesc, ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual void			Free() override;
};

NS_END
