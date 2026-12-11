#pragma once
#include "CComponent.h"
#include "CClip.h"

NS_BEGIN(Engine)

/* 스프라이트 애니메이션 재생기. "지금 몇 번 프레임인가"만 알려 주고, 그리는 일은 하지 않음 */
/* 캐릭터 본체가 하나만 갖고, 파츠(Avatar)들은 이 컴포넌트의 Get_Frame()으로 같은 프레임을 그림 */
class ENGINE_DLL CSpriteAnimation final : public CComponent
{
	using Super = CComponent;
public:
	/* 프로토타입이 쓸 클립들. ResourceManager에 먼저 등록해 둔 CClip의 Tag */
	typedef struct Proto_Desc
	{
		vector<wstring> vecClipTags{};
	}PROTO_DESC;

	/* Clone -> 자신만의 개별 프레임 */
	typedef struct Clone_Desc
	{
	}CLONE_DESC;
protected:
	explicit CSpriteAnimation(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	explicit CSpriteAnimation(const CSpriteAnimation& Prototype);
	virtual ~CSpriteAnimation() {}
protected:
	virtual HRESULT	Proto_Initialize(void* pProtoArg)override;
	virtual HRESULT	Clone_Initialize(void* pArg)override;
public:
	virtual void	Update(float DT)override;
public:
	/* 이름으로 재생. 매 프레임 불러도 됨 : 같은 클립이면 isRestart가 아닌 한 이어서 재생. false = 없는 이름 */
	bool			Play_Clip(const wstring& wstrName, function<void()> EndFunc = nullptr, bool isRestart = false);
	void			Stop() { m_isPlaying = false; }

	bool			Is_Playing()	const { return m_isPlaying; }
	const wstring&	Get_CurClip()	const;
	uint32			Get_Frame()		const { return m_pCurClip ? m_pCurClip->Get_Frame(static_cast<uint32>(m_fAcc)) : 0; }	/* 지금 그릴 프레임 번호 */
	uint32			Get_MaxFrame()	const { return m_iMaxFrame; }	/* 클립 표에서 가장 큰 프레임 번호. 텍스처 장수 검사용 */
public:
	/* 스프라이트 시트 전용. 낱장 이미지는 기본값 1 x 1 그대로 */
	void			Set_Grid(uint32 iCols, uint32 iRows) { m_iCols = max(iCols, 1u); m_iRows = max(iRows, 1u); }
	Float2			Get_UVScale()	const { return Float2{ 1.f / m_iCols, 1.f / m_iRows }; }
	Float2			Get_UVOffset()	const
	{
		uint32 iFrame = Get_Frame();
		return Float2{ (float)(iFrame % m_iCols) / m_iCols, (float)(iFrame / m_iCols % m_iRows) / m_iRows };
	}
private:
	/* 같이 읽는 것 */
	unordered_map<wstring, CClip*>	m_umapClips;			/* 클립 이름 -> 클립 리소스 (원본을 같이 씀. AddRef 해서 갖고 Free에서 Release) */
	uint32							m_iMaxFrame{ 0 };		/* 클립 표에서 가장 큰 프레임 번호 */

	/* 인스턴스마다 따로 갖는 것 */
	const CClip*					m_pCurClip;				/* 재생 중인 클립 (m_umapClips 중 하나) */
	float							m_fAcc;					/* 클립 안에서의 현재 위치 (정수 부분이 몇 번째 칸인지) */
	bool							m_isPlaying;			/* 지금 재생 중인지 */

	uint32							m_iCols;				/* 가로 칸 수, 열 (스프라이트 시트 전용) */
	uint32							m_iRows;				/* 세로 칸 수, 행 (스프라이트 시트 전용) */
public:
	static	CSpriteAnimation*  Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, void* pProtoArg = nullptr);
	CComponent*							Clone(void* pArg)override;
	virtual void						Free()override;
};

NS_END
