#pragma once
#include "CScene.h"

NS_BEGIN(Client)

class CLoader;

/* 로딩 씬. CLoader 를 만들어 두고, 끝나면 원래 가려던 씬으로 넘어감 */
class CLoading final : public CScene
{
private:
	explicit				CLoading(const CreateScene_Desc& tCreateSceneDesc, ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual					~CLoading() = default;
	HRESULT					Initialize();
private:
	void					Pre_Update(float DT) override;
	void					Update(float DT) override;
	void					Late_Update(float DT) override;
	HRESULT					Render() override;
public:
	virtual void			Ready_CollisionTable() override;
public:
	std::string				GetSceneName() override;
private:
	CLoader*				m_pLoader;
public:
	static CLoading*		Create(const CreateScene_Desc& tCreateSceneDesc, ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual void			Free() override;
};

NS_END
