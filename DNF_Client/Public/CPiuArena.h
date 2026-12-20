#pragma once
#include "CGameObject.h"
#include <optional>
#include "CHazardTable.h"
#include "PickupData.h"
#include "RoomEvent.h"
#include "PiuData.h"
#include "RoomFile.h"
#include "NetVar.h"

NS_BEGIN(Engine)
FD CCharacter;
FD CShader;
FD CVIBuffer_Rect;
FD CSpriteSheet;
FD CTexture;
NS_END

NS_BEGIN(Client)

FD CRemotePlayer;
FD CShapeDrawer;		/* 색 도형을 모아 그리는 작은 도우미 (CPiuArena.cpp) */

/* 피우 보스방의 클라 쪽 (E2). 서버 방(CRoom)이 보낸 것을 받아 화면에 보여 주고, 내 캐릭터에 대한 판정을 함 */
/*  - 받는 것 : 방 이벤트 패킷(Room_Events), 서버 변수 "#0/..." (방 틱, 보스 위치·상태·HP, 슬롯) */
/*  - 보내는 것 : 내 변수 (위치, 높이, 좌우, HP, 줍기 신청, 신청 틱, 보스 대미지 누적). anim은 CPlayerState가 씀 */
/*  - 판정 (D37) : 장판 맞음, 구슬 닿음, 평타로 보스 때림은 내 클라가 정함. 구슬 줍기 확정은 서버 */
/*  - 원격 플레이어(CRemotePlayer)를 접속자 목록대로 만들고 지움 */
/*  - 데이터 : 방 파일 하나(Data/Room/Piu.room.json)에서 맵·보스·장판·패턴·이펙트·클립을 읽음 (서버와 같은 함수 Load_RoomBundle) */
/*  - 보스 클립은 보스 파일의 look, 이펙트는 이펙트 표, 판정 수치는 방 파일의 player 를 씀. 이 클래스에는 데이터를 적지 않음 */
/* 그리기 : 장판 바탕은 원작 warning 그림, 채움·터짐·구슬은 셰이더(Shader_RoomFx)로 계산한 원, 보스·이펙트는 시트 그림 */
class CPiuArena final : public CGameObject
{
	using Super = CGameObject;
public:
	static constexpr const wchar_t*	PROTO_TAG		= L"Proto_GameObject_PiuArena";

	typedef struct Clone_Desc : public GAMEOBJECT_DESC
	{
		CCharacter*		pLocalPlayer{ nullptr };	/* 내가 조작하는 캐릭터. 소유는 GameObjectManager (같은 씬이라 AddRef 안 함) */
		uint32			iSceneID{ 0 };				/* 원격 플레이어를 넣을 씬 */
	}CLONE_DESC;
private:
	/* 받은 장판 하나. 시간은 받은 순간부터 셈 (D25) */
	struct HAZARD_VIEW
	{
		uint32_t						iId{ 0 };
		const Shared::COMPILED_HAZARD*	pHazard{ nullptr };
		Shared::HAZARD_GEOMETRY			tGeometry{};
		Shared::HAZARD_TRACK			eTrack{ Shared::HAZARD_TRACK::None };
		uint8_t							iTrackSlot{ Shared::INVALID_SLOT };
		Shared::HAZARD_TRACK_STATE		tTrackState{};
		Shared::VEC2					vSource{};
		float							fSourceHeight{ 0.f };
		uint8_t							iVisibleMask{ 0 };
		float							fAge{ 0.f };			/* 받은 뒤 지난 시간 (초) */
		int32_t							iLastTick{ -1 };		/* 판정까지 끝낸 마지막 틱 */
		bool							isCancelled{ false };
		float							fCancelAge{ 0.f };
		bool							isImpactShown{ false };	/* 터질 때 이펙트(HAZARD_PRESET::strImpactEffectId)를 냈는지 */
		bool							isSyncPlayed{ false };	/* 터지는 순간에 맞춘 보스 클립을 틀었는지 (BOSS_PATTERN_LOOK::strSyncHazard) */
	};

	/* 받은 줍기 물체 하나 */
	struct PICKUP_VIEW
	{
		uint32_t						iId{ 0 };
		const Shared::COMPILED_PICKUP*	pPickup{ nullptr };
		Shared::VEC2					vPos{};					/* 떨어질 자리 */
		Shared::VEC2					vFrom{};				/* 튀어나온 자리 (받은 순간 내 화면의 그 플레이어 위치) */
		uint8_t							iVisibleMask{ 0 };
		float							fAge{ 0.f };
		bool							isClaimed{ false };		/* 내가 신청함 (서버 확정 전) */
		float							fAbsorbAge{ -1.f };		/* 0 이상 = 아무도 못 주워 보스에게 날아가는 중 (초) */
	};

	/* 장판 하나를 이번 프레임에 어떻게 그릴지 (Get_HazardLook) */
	struct HAZARD_LOOK
	{
		Shared::HAZARD_GEOMETRY		tGeometry{};			/* 그릴 모양 (추적 중이면 대상의 지금 위치) */
		float						fAlpha{ 1.f };			/* 끝·취소 뒤 흐려짐 */
		float						fFillRadius{ 0.f };		/* 채움 원 반지름 (정규화 공간) */
		float						fBurst{ 0.f };			/* 터짐 밝기 1 -> 0 */
		bool						isTracked{ false };		/* 추적 장판 (안쪽 원 표시) */
		bool						isActive{ false };		/* 경고가 끝남 (터짐 이후) */
	};

	/* 스프라이트 그림 하나 : 시트 + 피벗(sprite.json "pivot", 캔버스 픽셀) + 섞기 방식 */
	struct SPRITE_SET
	{
		CSpriteSheet*	pSheet{ nullptr };		/* AddRef 해서 가짐. 그림이 없으면 nullptr */
		Float2			vPivot{};
		bool			isAdditive{ false };	/* 더하기 섞기 (이펙트 표의 add 그림, 검은 바탕) */
	};

	/* 그리는 층 (원작 2D 게임의 그리는 순서). 위 층부터 차례로 그리고, 물체 층 안에서만 깊이(바닥 y)로 앞뒤를 정함 */
	/*  - Background : 방 배경 그림                    (NONLIGHT 때)                                    */
	/*  - Floor      : 바닥에 붙은 것. 항상 캐릭터 아래   (NONLIGHT 때) 장판, 균열, 그림자, 구슬 시간 원 */
	/*  - Object     : 서 있는 것. 깊이로 캐릭터와 앞뒤  (불투명 = NONLIGHT, 반투명 = BLEND 때) 보스, 구슬, 기둥, 마름모 */
	/*  - Ui         : 화면 UI, 머리 위 HP              (BLEND 때, 맨 마지막)                            */
	enum class RENDER_LAYER : uint8_t { Background, Floor, Object, Ui };

	/* 이펙트 한 종류 (이펙트 표 한 줄) = 일반 그림 + 더하기 그림 (둘 중 하나만 있어도 됨) */
	struct EFFECT_KIND
	{
		const Shared::EFFECT_DESC*	pDesc{ nullptr };		/* 표 (m_optBundle 이 가짐) : 속도, 크기, 반복, 뒤집기 */
		RENDER_LAYER				eLayer{ RENDER_LAYER::Object };
		SPRITE_SET					tNormal;
		SPRITE_SET					tAdd;
		uint32						iFrameCnt{ 0 };
		float						fTipLength{ 0.f };		/* 피벗에서 앞쪽(forwardDeg) 끝까지 (캔버스 픽셀). 투사체는 이 끝이 장판에 닿을 때 폭발 */
		float						fSpanLength{ 0.f };		/* 모든 프레임 그림의 왼쪽 끝 ~ 오른쪽 끝 (캔버스 픽셀). 길이를 맞춰 늘릴 때 (EFFECT_ARGS::fLength) */
	};

	/* 이펙트를 틀 때 더 주는 것. 묶음 조각·이어 틀 것도 같은 값을 받음 */
	struct EFFECT_ARGS
	{
		uint64_t			iKey{ 0 };			/* 0 이 아니면 이 키로 자리를 옮기거나(Set_EffectPose) 끔(Stop_Effects). 서버 상태를 따라가는 이펙트 */
		float				fRotRad{ 0.f };		/* 피벗 둘레로 돌림 (화면 반시계 +) */
		float				fLength{ 0.f };		/* > 0 이면 그림 가로 길이(fSpanLength)를 이 길이로 늘림 (화면 픽셀). 줄기 */
	};

	/* 재생 중인 이펙트 하나 (반복이 아니면 한 번 재생하고 사라짐) */
	struct EFFECT_VIEW
	{
		const EFFECT_KIND*	pKind{ nullptr };
		Shared::VEC2		vPos{};			/* 방 좌표 바닥 */
		float				fHeight{ 0.f };
		float				fAge{ 0.f };
		bool				isFlip{ false };	/* 생길 때 보스가 왼쪽을 보고 있었음 (EFFECT_DESC::isFlipWithBoss) */
		Float2				vOffset{};			/* 묶음 조각 : 바닥 점에서 화면 픽셀 (x 오른쪽, y 위) */
		float				fScale{ 1.f };		/* 묶음 조각 : 부모 크기 누적 (자기 표의 scale 은 따로 곱함) */
		uint32				iDepth{ 0 };		/* 묶음 깊이 (parts·next 를 따라간 수) */
		EFFECT_ARGS			tArgs{};
		float				fAlpha{ 1.f };
		bool				isReversing{ false };	/* 꺼지는 중 (EFFECT_STOP::Reverse) : fAge 가 줄어 0 이 되면 사라짐 */
	};

	/* 묶음 조각 중 delayMs 가 남아 아직 틀지 않은 것 */
	struct EFFECT_PENDING
	{
		string				strEffectId;
		Shared::VEC2		vPos{};
		float				fHeight{ 0.f };
		Float2				vOffset{};
		float				fScale{ 1.f };
		bool				isFlip{ false };
		float				fDelayLeft{ 0.f };	/* 초 */
		uint32				iDepth{ 0 };
		EFFECT_ARGS			tArgs{};
	};

	/* 한 플레이어가 내 화면에서 서 있는 곳 */
	struct PLAYER_VIEW
	{
		Shared::VEC2	vPos{};
		float			fHeight{ 0.f };
	};
private:
	explicit CPiuArena(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	explicit CPiuArena(const CPiuArena& Proto);
	virtual ~CPiuArena() = default;
private:
	virtual HRESULT		Clone_Initialize(void* pArg) override;
	HRESULT				Ready_Render();
	void				Ready_WarnFrame();
	HRESULT				Ready_Background();
	void				Ready_PiuVisual();
	SPRITE_SET			Load_SpriteSet(const std::filesystem::path& SheetPath, bool isAdditive) const;	/* SheetPath = sprite.json 경로에서 ".sprite.json" 을 뺀 것 */
public:
	virtual void		Update(float DT)							override;
	virtual HRESULT		Add_RenderGroup()							override;
	virtual HRESULT		Render(FD CCameraObjectBase* pRenderCam)	override;
	virtual void		Add_ColliderGroup()							override {}
private:
	/* Update 순서대로 */
	void				Update_RoomTick();
	void				Update_LocalPlayer();
	void				Update_Remotes();
	void				Process_Events();
	void				Update_Boss(float DT);
	void				Update_Hazards(float DT);
	void				Update_Pickups(float DT);
	void				Update_Debuff(float DT);
	void				Update_Tether(float DT);			/* 플레이어 줄기·쉴드를 플레이어 자리로, 전멸기 번쩍임 */
	void				Update_BossHit();
	void				Update_Hp(float DT);
	void				Publish_LocalVars(float DT);
	void				Update_Camera();

	void				On_Event(const Shared::ROOM_EVENT& tEvent);

	/* 보스 클립 : 차례로 틀 클립들. 반복하지 않는 클립이 끝나면 다음으로, 마지막은 그대로 (없는 클립은 건너뜀) */
	void				Play_BossClips(const vector<string>& vecClips);
	void				Update_BossClip(float DT);
	void				Update_BossMoveClip();				/* 걷기·돌진처럼 움직이는 동안의 클립 (BOSS_PATTERN_LOOK::strMoveClip, 패턴 사이는 look 의 walk) */
	void				Update_BossFacing(bool isForce);	/* 동작 클립(반복 아님) 중에는 돌아보지 않음. isForce = 순간이동 직후처럼 바로 정할 때 */
	bool				Is_BossSpriteReady() const;
	uint32				Get_BossFrame() const;
	Float2				Get_BossDrawPos() const;					/* 발밑 엔진 좌표 + 떠 있는 높이 (look 의 hover 클립이면 위아래로 흔들림) */
	float				Get_ClipSec(const string& strClip) const;	/* 클립 한 번 길이 (없으면 0) */
	float				Get_ClipSecToFrame(const string& strClip, uint32 iFrame) const;	/* 클립 시작부터 그 그림 프레임이 처음 나올 때까지 (없으면 0) */
	bool				Is_BossUntargetable() const;
	const Shared::BOSS_LOOK&			Get_Look() const		{ return m_optBundle->tBossFile.tLook; }
	const Shared::BOSS_PATTERN_LOOK*	Get_PatternLook() const	{ return Get_Look().Find(m_strBossPattern); }
	const Shared::PLAYER_COMBAT_DATA&	Get_Player() const		{ return m_optBundle->tRoom.tPlayer; }

	void				Spawn_Effect(const string& strEffectId, const Shared::VEC2& vPos, float fHeight);
	/* 이펙트 하나 + 그 조각(parts, delayMs 0 은 바로, 나머지는 대기열) . 깊이 제한으로 데이터 고리에도 멈춤 */
	void				Spawn_EffectTree(const string& strEffectId, const Shared::VEC2& vPos, float fHeight, const Float2& vOffset, float fScale, bool isParentFlip, uint32 iDepth,
							const EFFECT_ARGS& tArgs);
	/* 키로 켠 이펙트 : 자리·각도·길이·투명도 바꾸기, 끄기 (EFFECT_DESC::eStop, strStopId) */
	void				Set_EffectPose(uint64_t iKey, const Shared::VEC2& vPos, float fHeight, float fRotRad = 0.f, float fLength = 0.f, float fAlpha = 1.f);
	void				Stop_Effects(uint64_t iKey);
	/* 줄기 끊기 기믹 상태가 바뀜 : 보스 줄기·플레이어 줄기·쉴드 이펙트를 켜고 끔 */
	void				Apply_TetherState(const Shared::TETHER_STATE_EVENT& tState);
	void				Update_Effects(float DT);
	void				Reset_Room();									/* 서버 방이 처음부터 다시 시작함 (R 키) */
	void				Apply_Damage(float fDamage);
	void				Place_LocalPlayer(const Shared::VEC2& vPos);
private:
	uint8_t						Get_MySlot() const;
	std::optional<PLAYER_VIEW>	Get_LocalView() const;
	std::optional<PLAYER_VIEW>	Get_SlotView(uint8_t iSlot) const;
	bool						Is_VisibleToMe(uint8_t iMask) const;
	uint32_t					Get_EstimatedRoomTick() const;
private:
	/* NONLIGHT 때 (캐릭터와 같은 그룹) : Background, Floor, 불투명 Object */
	HRESULT				Render_Opaque(const XMMATRIX& matView, const XMMATRIX& matProj, CShapeDrawer& tDraw);
	/* BLEND 때 (모든 캐릭터 다음) : 반투명 Object, Ui. 캐릭터가 깊이를 이미 썼으므로 앞뒤가 그리는 순서와 상관없이 맞음 */
	HRESULT				Render_Translucent(const XMMATRIX& matView, const XMMATRIX& matProj, CShapeDrawer& tDraw);

	HRESULT				Render_FloorFx();					/* Background·Floor (셰이더) : 배경, 장판, 바닥 이펙트, 구슬 시간 원, 그림자 */
	HRESULT				Render_BossBody();					/* 불투명 Object (셰이더) : 보스 본체 그림 */
	HRESULT				Render_ObjectFx();					/* 반투명 Object (셰이더) : 보스 맞음 번쩍, 이펙트, 구슬, 마름모 빛 */
	void				Render_Floor(CShapeDrawer& tDraw);	/* Floor (색 도형) : 셰이더로 안 그리는 장판 모양 (사각형, 부채꼴) */
	void				Render_BossShape(CShapeDrawer& tDraw);	/* 불투명 Object (색 도형) : 그림이 없을 때 임시 보스 */
	void				Render_Objects(CShapeDrawer& tDraw);	/* Object·Ui (색 도형) : 마름모 몸통, 머리 위 HP */
	void				Render_Hud(CShapeDrawer& tDraw);
	void				Render_Debug(CShapeDrawer& tDraw);	/* F11 : 타일(막힌 칸), 판정 모양 (플레이어 발밑 원·평타 범위, 보스 발밑 상자, 장판 판정 모양, 구슬) */

	void				Begin_Batch(const XMMATRIX& matView, const XMMATRIX& matProj, ID3D11DepthStencilState* pDepthState);
	/* Shader_RoomFx 한 번 그리기. pPass = Sprite, Disc, DiscAdd, DiscSolid. vShape는 셰이더 g_vFxShape 주석 참고 */
	HRESULT				Draw_Fx(const XMMATRIX& matWorld, const char* pPass, const Float4& vColor, const Float4& vShape,
							const Float4& vUVRect = Float4(0.f, 0.f, 1.f, 1.f), ShaderResourceView* pTexture = nullptr);
	HRESULT				Draw_FloorDisc(const Shared::VEC2& vCenter, float fRadius, const char* pPass, const Float4& vColor, const Float4& vShape);
	HRESULT				Draw_FloorRing(const Shared::VEC2& vCenter, float fRadius, float fAlpha);	/* 장판 원의 흰 테두리 (안쪽 채움 원, 바깥 원 모두) */
	HRESULT				Draw_WarnSprite(const Shared::VEC2& vCenter, float fRadius, float fAlpha);
	/* 시트 프레임 하나를 엔진 위치(발밑 = 피벗)에 그림. 더하기 그림이면 pPass 대신 SpriteAdd */
	/* fRotRad : 피벗 둘레로 돌림 (화면 반시계 +) */
	/* fStretch : 피벗에서 그림 가로(돌리기 전)만 늘림 (줄기 길이) */
	HRESULT				Draw_Sprite(const SPRITE_SET& tSet, uint32 iFrame, const Float2& vEnginePos, float fZ, bool isFlip, float fAlpha, const char* pPass, float fScale = 1.f, float fRotRad = 0.f, float fStretch = 1.f);
	HRESULT				Draw_Effect(const EFFECT_VIEW& tEffect, const Float2& vEnginePos, float fZ, float fAlpha, float fRotRad = 0.f);	/* 일반 그림 -> 더하기 그림 */
	uint32				Get_EffectFrame(const EFFECT_KIND& tKind, float fAge) const;

	HAZARD_LOOK			Get_HazardLook(const HAZARD_VIEW& tView) const;
	/* 마름모 투사체 위치 (방 좌표 바닥 + 높이)와 화면 방향. 그릴 게 없으면 false */
	bool				Get_DiamondPose(const HAZARD_VIEW& tView, Shared::VEC2& vOutFloor, float& fOutHeight, Float2& vOutDir) const;
	/* 구슬 위치 (몸에서 떨어지는 포물선 → 떠 있음 → 보스에게 포물선)와 깜빡임 */
	void				Get_PickupPose(const PICKUP_VIEW& tView, Shared::VEC2& vOutFloor, float& fOutHeight, float& fOutAlpha) const;
	/* 줄기 끊기 : 플레이어 화면 평면 점 (방 x, 방 y − 높이). 없으면 false */
	bool				Get_SlotScreenPoint(uint8_t iSlot, Shared::VEC2& vOutPoint, Shared::VEC2& vOutFloor) const;
	/* 장판 프리셋의 projectileEffect 그림. 없으면 nullptr (계산한 마름모로 그림) */
	const EFFECT_KIND*	Find_ProjectileEffect(const HAZARD_VIEW& tView) const;
private:
	CCharacter*							m_pLocalPlayer{ nullptr };
	uint32								m_iSceneID{ 0 };
	bool								m_isHandlerSet{ false };

	std::optional<Shared::ROOM_BUNDLE>	m_optBundle;			/* 방 파일 묶음 (맵·보스·장판·패턴·이펙트·클립). 서버와 같은 파일, 같은 함수 */
	Shared::VEC2						m_vLastLocalPos{};		/* 내 캐릭터가 마지막으로 서 있던 이동 가능한 자리 */
	std::optional<Shared::CHazardTable>	m_optHazardTable;
	std::optional<Shared::CPickupTable>	m_optPickupTable;
	vector<Shared::ROOM_EVENT>			m_vecPendingEvents;		/* 패킷 처리 함수가 넣고 Update가 꺼냄 */

	float								m_fTime{ 0.f };

	/* 방 틱 : 서버 변수가 바뀐 순간을 기억해 지금 틱을 추정 (줍기 신청 틱) */
	uint32_t							m_iSeenRoomTick{ 0 };
	float								m_fSeenRoomTickTime{ 0.f };
	uint8_t								m_iPlacedSlot{ Shared::INVALID_SLOT };		/* 시작 위치로 옮겨 둔 슬롯 */

	unordered_map<uint64_t, CRemotePlayer*>	m_umapRemotes;		/* 클라 키 -> 원격 플레이어 (소유는 GameObjectManager) */

	/* 보스 (서버 변수를 따라가게 보간) */
	bool								m_isBossShown{ false };
	Shared::VEC2						m_vBossPos{};
	uint32_t							m_iBossState{ 0xFF };
	float								m_fBossHp{ 1.f };
	float								m_fBossHpTrail{ 1.f };		/* 깎인 HP를 천천히 따라가는 막대 */
	float								m_fBossFlash{ 0.f };

	vector<HAZARD_VIEW>					m_vecHazards;
	vector<PICKUP_VIEW>					m_vecPickups;

	/* 기믹 */
	uint32_t							m_iGauge{ 0 };
	uint32_t							m_iGaugeMax{ 0 };
	float								m_fDebuffLeft{ 0.f };
	uint32_t							m_iMashLeft{ 0 };
	uint32_t							m_iMashTotal{ 0 };
	int8_t								m_iMashLastDir{ 0 };		/* 연타 : 마지막으로 센 쪽 (-1 왼쪽, 1 오른쪽, 0 아직 없음). 번갈아야 셈 */
	array<float, 2>						m_arrDrainFlash{};			/* 슬롯마다 HP를 빼앗긴 표시 시간 */
	Shared::TETHER_STATE_EVENT			m_tTether{};				/* 줄기 끊기 기믹 마지막 상태 (서버) */
	uint8_t								m_iLineFxMask{ 0 };			/* 지금 켜 둔 보스 줄기 이펙트 */
	float								m_fJudgeFlash{ 0.f };		/* 전멸기 번쩍임 1 -> 0 */

	/* 내 HP. 0이 되면 잠깐 뒤 다시 가득 (영상용 임시. 사망 처리는 없음) */
	float								m_fReviveLeft{ 0.f };
	float								m_fHitFlash{ 0.f };
	uint32_t							m_iLastMyAnim{ UINT32_MAX };
	float								m_fSendAcc{ 0.f };

	/* 내 동기화 변수. 이름은 Proto::VarName */
	Net::NetVar<float>					m_varPosX, m_varPosY, m_varPosZ, m_varHp;
	Net::NetVar<bool>					m_varFlip;
	Net::NetVar<uint32_t>				m_varPickupClaim, m_varInputTick, m_varBossDamage;

	/* 그리기 : 색 도형 (DirectXTK PrimitiveBatch + BasicEffect) */
	std::unique_ptr<BasicEffect>							m_pEffect;
	std::unique_ptr<PrimitiveBatch<VertexPositionColor>>	m_pBatch;
	ComPtr<ID3D11InputLayout>			m_pInputLayout;
	ComPtr<ID3D11BlendState>			m_pBlendAlpha;
	ComPtr<ID3D11DepthStencilState>		m_pDepthTestOnly;	/* 바닥 : 앞 물체에 가려지지만 서로 가리지 않음 */
	ComPtr<ID3D11DepthStencilState>		m_pDepthWrite;		/* 보스, 구슬 : 깊이로 캐릭터와 앞뒤를 가림 */
	ComPtr<ID3D11DepthStencilState>		m_pDepthOff;		/* 화면 UI */
	ComPtr<ID3D11RasterizerState>		m_pNoCull;
	uint32								m_iRenderCall{ 0 };			/* 이번 프레임에 Render가 불린 횟수 : 0 = NONLIGHT, 1 = BLEND */

	/* 그리기 : 셰이더 연출 (Shader_RoomFx + 사각형 하나) */
	CShader*							m_pFxShader{ nullptr };		/* 원본을 AddRef 해서 가짐 */
	CVIBuffer_Rect*						m_pFxBuffer{ nullptr };		/* 컴포넌트 (CGameObject가 놓음) */
	CSpriteSheet*						m_pWarnCircle{ nullptr };	/* 장판 바탕 그림. 리소스가 없으면 nullptr */
	/* 방 배경 그림 (맵 툴 배경 정보). 없으면 비어 있음. CTexture가 아니라 직접 읽음 : PNG의 sRGB 표시를 무시해야 해서 (Ready_Background) */
	ComPtr<ID3D11ShaderResourceView>	m_pBackground;
	Shared::VEC2						m_vBackgroundPos{};			/* 배경 그림 왼쪽 위 (방 좌표) */
	Float2								m_vBackgroundSize{};		/* 배경 그림 크기 (픽셀 = 방 좌표 단위) */

	/* 보스 본체 그림 (보스 파일 look.body). 없으면 색 도형 */
	SPRITE_SET							m_tBossBody;
	const Shared::CClipTiming*			m_pClips{ nullptr };		/* 클립 시간표 (m_optBundle 이 가짐). 없으면 색 도형 */
	string								m_strBossClip;				/* 지금 클립 */
	float								m_fBossClipTime{ 0.f };
	vector<string>						m_vecBossClipQueue;			/* 다음에 틀 클립들 */
	std::string							m_strBossPattern;			/* 지금 패턴 ID (순간이동 뒤 클립을 고를 때) */
	uint32_t							m_iPrevBossState{ 0xFF };
	bool								m_isBossFacingLeft{ false };
	Shared::VEC2						m_vBossPrevPos{};			/* 지난 프레임 위치 (움직임 빠르기·방향) */
	bool								m_isBossHidden{ false };	/* 사라짐 클립이 끝나 숨은 상태 (그리지 않음, 맞지 않음). 다음 클립을 틀면 풀림 */
	bool								m_isDebugView{ false };		/* F11 로 켜고 끔 (Render_Debug) */
	Shared::VEC2						m_vBossVelocity{};			/* 화면에 그리는 위치 기준 속도 (픽셀/초, 부드럽게) */

	/* 이펙트 */
	unordered_map<string, EFFECT_KIND>	m_umapEffects;				/* 이펙트 표 ID -> 그림 */
	vector<EFFECT_VIEW>					m_vecEffects;
	vector<EFFECT_PENDING>				m_vecPendingEffects;
	uint32								m_iWarnFrame{ 0 };			/* 바탕으로 쓸 프레임 (그림 영역이 가장 큰 것) */
	Float2								m_vWarnCenter{};			/* 모든 프레임을 합친 그림 영역의 가운데 (캔버스 픽셀) */
public:
	static CPiuArena*		Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual CGameObject*	Clone(void* pArg) override;
	virtual void			Free() override;
};

NS_END
