#pragma once
#include "CResource.h"

NS_BEGIN(Engine)

/* 애니메이션 동작 하나 (Idle, Walk ...). "몇 번 프레임을 어떤 속도로 넘기는가"만 가짐 */
/* ResourceManager에 Tag로 등록해 두고, 재생기(CSpriteAnimation)가 Tag로 받아 씀 */
/* 읽기 전용이라 보통 원본을 같이 씀 (isCopy = false) */
class ENGINE_DLL CClip final : public CResource
{
	using Super = CResource;
protected:
	explicit CClip(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	explicit CClip(const CClip& Proto);
	virtual ~CClip() {}
protected:
	HRESULT					Initialize(const wstring& wstrName, const vector<uint32>& vecFrames, float fFPS, bool isLoop);
	virtual HRESULT			Copy_Initialize(void* pArg) override;
public:
	const wstring&			Get_Name()		const { return m_wstrName; }	/* Play_Clip에 넘기는 이름 */
	uint32					Get_FrameCnt()	const { return Cast_Uint(m_vecFrames.size()); }
	uint32					Get_Frame(uint32 iIndex) const { return m_vecFrames[iIndex]; }	/* iIndex번째 칸에 그릴 프레임 번호 */
	uint32					Get_MaxFrame()	const { return m_iMaxFrame; }		/* 가장 큰 프레임 번호 */
	float					Get_FPS()		const { return m_fFPS; }
	bool					Is_Loop()		const { return m_isLoop; }
private:
	wstring					m_wstrName;				/* Play_Clip에 넘기는 이름 */
	vector<uint32>			m_vecFrames;			/* 칸마다 그릴 프레임 번호 */
	float					m_fFPS{ 0.f };			/* 1초에 넘기는 칸 수 */
	bool					m_isLoop{ true };		/* 끝나면 처음으로 돌아갈지 */
	uint32					m_iMaxFrame{ 0 };
public:
	static CClip*			Create(const wstring& wstrName, const vector<uint32>& vecFrames, float fFPS, bool isLoop, ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual CResource*		Copy_Resource(void* pArg) override;
	virtual void			Free() override;
};

NS_END
