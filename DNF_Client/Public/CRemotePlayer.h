#pragma once
#include "CCharacter.h"
#include "SharedMath.h"

NS_BEGIN(Client)

/* 다른 클라가 조작하는 플레이어 (E2). 상태 머신 없이 그 클라의 동기화 변수("#키/이름")대로 그려짐 */
/*  - 위치, 높이, 좌우 : pos.x, pos.y, pos.z, flip. 받은 값을 바로 쓰지 않고 따라가게 보간 (패킷 간격만큼 끊겨 보이지 않게) */
/*  - 애니메이션 : anim 값이 바뀌면 (종류, 클립 번호)로 PlayerClipTable에서 같은 짝을 찾아 처음부터 재생 */
/* 만들고 지우는 것은 CPiuArena (접속자 목록을 보고) */
class CRemotePlayer final : public CCharacter
{
	using Super = CCharacter;
public:
	static constexpr const wchar_t*	PROTO_TAG = L"Proto_GameObject_RemotePlayer_Imperialknight";

	typedef struct Clone_Desc : public CCharacter::CLONE_DESC
	{
		uint64_t		iOwnerKey{ 0 };		/* 이 플레이어를 조작하는 클라의 키 */
	}CLONE_DESC;
private:
	explicit CRemotePlayer(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	explicit CRemotePlayer(const CRemotePlayer& Proto);
	virtual ~CRemotePlayer() = default;
private:
	virtual HRESULT		Clone_Initialize(void* pArg) override;
public:
	virtual void		Update(float DT) override;
public:
	uint64_t			Get_OwnerKey() const	{ return m_iOwnerKey; }
	bool				Is_Placed() const		{ return m_isPlaced; }		/* 위치를 한 번이라도 받았는지 */
	/* 화면에 보이는 위치 (SharedLib 좌표, 보간된 값). 장판 추적, 구슬 출발점은 각 클라가 자기 화면 기준으로 정함 (D36) */
	const Shared::VEC2&	Get_ShownFloorPos() const	{ return m_vShownPos; }
	float				Get_ShownHeight() const		{ return m_fShownHeight; }
private:
	void				Sync_Transform(float DT);
	void				Sync_Anim();
private:
	uint64_t			m_iOwnerKey{ 0 };
	bool				m_isPlaced{ false };
	Shared::VEC2		m_vShownPos{};
	float				m_fShownHeight{ 0.f };
	uint32_t			m_iLastAnim{ UINT32_MAX };		/* 마지막으로 재생한 anim 값. 처음엔 없는 값이라 첫 값을 꼭 재생 */
public:
	static CRemotePlayer*		Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, void* pProtoArg);
	virtual CGameObject*		Clone(void* pArg) override;
};

NS_END
