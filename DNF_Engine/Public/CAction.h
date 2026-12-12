#pragma once
#include "CResource.h"

NS_BEGIN(Engine)

/* Clip을 "어떻게" 재생할지. Clip(무엇을)과 따로 있고, 서로를 모름 : 쓰는 쪽(State, 스킬)이 Clip 이름과 Action 이름을 짝지어 줌 */
/* 지금은 재생 속도만 가짐. 이벤트(히트박스, 캔슬 구간)는 받는 쪽이 생길 때 추가 */
/* ResourceManager에 Tag로 등록해 두고 씀. 읽기 전용이라 보통 원본을 같이 씀 (isCopy = false) */
class ENGINE_DLL CAction final : public CResource
{
	using Super = CResource;
protected:
	explicit CAction(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	explicit CAction(const CAction& Proto);
	virtual ~CAction() {}
protected:
	HRESULT					Initialize(const wstring& wstrName, float fSpeedRate, const vector<float>& vecFrameMs);
public:
	const wstring&			Get_Name()			const { return m_wstrName; }
	float					Get_SpeedRate()		const { return m_fSpeedRate; }
	/* 칸별 시간(ms). 비어 있으면 Clip의 FPS를 그대로 씀. 개수는 짝지은 Clip의 칸 수와 같아야 함 (재생할 때 확인) */
	const vector<float>&	Get_FrameMs()		const { return m_vecFrameMs; }
private:
	wstring					m_wstrName;				/* Action 이름 */
	float					m_fSpeedRate{ 1.f };	/* 전체 속도 배율. 2 = 두 배 빠르게 */
	vector<float>			m_vecFrameMs;			/* 칸별 시간(ms). 비어 있으면 Clip의 FPS를 씀 */
public:
	static CAction*			Create(const wstring& wstrName, float fSpeedRate, const vector<float>& vecFrameMs, ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual CResource*		Copy_Resource(void* pArg) override;
	virtual void			Free() override;
};

NS_END
