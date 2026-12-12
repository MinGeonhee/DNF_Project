#pragma once
#include "CBase.h"
#include <atomic>
#include <thread>

namespace Engine
{
	class CGameManager;
}

NS_BEGIN(Client)

/* 다음 씬에 필요한 리소스와 프로토타입을 별도 스레드에서 준비함. CLoading 씬이 만들고 끝났는지 지켜봄 */
class CLoader final : public CBase
{
private:
	explicit CLoader(ComPtr<Device> pDevice, ComPtr<DeviceContext> pDeviceContext);
	virtual ~CLoader() = default;
	HRESULT					Initialize(const CreateScene_Desc& tCreateSceneDesc);
public:
	HRESULT					Loading();		/* 로딩 스레드가 부름 */
private:
	HRESULT					Loading_Title();
public:
	float					Get_CurProgress() const { return m_iMaxWorkCount ? static_cast<float>(m_iCurWorkCount) / static_cast<float>(m_iMaxWorkCount) : 0.f; }
	bool					GetIsFinish() const { return m_isFinished; }
private:
	std::thread				m_Thread;

	std::atomic<int32>		m_iMaxWorkCount;
	std::atomic<int32>		m_iCurWorkCount;
	std::atomic<bool>		m_isFinished;	/* 로딩 스레드가 쓰고 메인 스레드가 읽음 */
private:
	CreateScene_Desc		m_tCreateSceneInfo;

	ComPtr<Device>			m_pDevice;
	ComPtr<DeviceContext>	m_pDeviceContext;
	CGameManager*			m_pGameManager;
public:
	static CLoader*			Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pDeviceContext, const CreateScene_Desc& tCreateSceneDesc);
	virtual void			Free() override;
};

NS_END
