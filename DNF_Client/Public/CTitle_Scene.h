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
	void					OnEnter() override;		/* 카메라가 플레이어를 따라가게 함 */
	void					OnExit() override;		/* 카메라의 대상을 비움 */
	virtual void			Ready_CollisionTable() override;
public:
	std::string				GetSceneName() override;
private:
	CTestWorld*				m_pTestWorld;
	CGameObject*			m_pPlayer{ nullptr };	/* 소유는 GameObjectManager. 카메라 대상으로 넘기려고 기억만 해 둠 */
	CGameObject*			m_pArena{ nullptr };	/* 소유는 GameObjectManager. 카메라 대상 (보스방이 카메라 자리를 정함) */
public:
	static CTitle_Scene*	Create(const CreateScene_Desc& tCreateSceneDesc, ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual void			Free() override;
};

NS_END
