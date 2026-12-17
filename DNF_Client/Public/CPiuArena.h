#pragma once
#include "CGameObject.h"
#include <optional>
#include "CHazardTable.h"
#include "PickupData.h"
#include "RoomEvent.h"
#include "PiuData.h"
#include "NetVar.h"

NS_BEGIN(Engine)
FD CCharacter;
FD CShader;
FD CVIBuffer_Rect;
FD CSpriteSheet;
FD CTexture;
struct Clip_Data;		/* CClipFile.h  CLIP_DATA */
struct Action_Data;		/* CActionFile.h ACTION_DATA */
NS_END

NS_BEGIN(Client)

FD CRemotePlayer;
FD CShapeDrawer;		/* 색 도형을 모아 그리는 작은 도우미 (CPiuArena.cpp) */

/* 피우 보스방의 클라 쪽 (E2). 서버 방(CRoom)이 보낸 것을 받아 화면에 보여 주고, 내 캐릭터에 대한 판정을 함 */
/*  - 받는 것 : 방 이벤트 패킷(Room_Events), 서버 변수 "#0/..." (방 틱, 보스 위치·상태·HP, 슬롯) */
/*  - 보내는 것 : 내 변수 (위치, 높이, 좌우, HP, 줍기 신청, 신청 틱, 보스 대미지 누적). anim은 CPlayerState가 씀 */
/*  - 판정 (D37) : 장판 맞음, 구슬 닿음, 평타로 보스 때림은 내 클라가 정함. 구슬 줍기 확정은 서버 */
/*  - 원격 플레이어(CRemotePlayer)를 접속자 목록대로 만들고 지움 */
/* 그리기 : 장판 바탕은 원작 warning 그림, 채움·터짐·구슬은 셰이더(Shader_RoomFx)로 계산한 원, 보스는 임시 색 도형 */
/*  (보스 그림 cursedpius.img가 아직 없음. 생기면 Render_Objects만 바꿈) */
class CPiuArena final : public CGameObject
{
	using Super = CGameObject;
public:
	static constexpr const wchar_t*	PROTO_TAG		= L"Proto_GameObject_PiuArena";
	static constexpr float			PLAYER_MAX_HP	= 1000.f;
	static constexpr float			PLAYER_RADIUS	= 20.f;		/* 판정 반지름 (정규화 바닥 공간) */
	static constexpr uint32_t		BOSS_HIT_DAMAGE	= 500;		/* 평타 한 타가 보스에게 주는 대미지 */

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
		bool							isSyncPlayed{ false };	/* 터지는 순간에 맞춘 보스 클립을 틀었는지 (PATTERN_LOOK::pSyncHazardId) */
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
		bool			isAdditive{ false };	/* "_d", "add" 이름 = 더하기 섞기 (검은 바탕) */
	};

	/* 보스 본체 클립 하나 (Data/Clip/Piu.clip.json) */
	/* 칸 시간은 Action(Data/Action/Piu.action.json)의 칸별 시간이 있으면 그것, 없으면 클립의 일괄 칸 시간. 배속까지 곱해 둔 값 */
	struct BOSS_CLIP
	{
		vector<uint32>	vecFrames;
		vector<float>	vecEndSec;				/* 칸 i 가 끝나는 시각(초, 누적). 마지막 값 = 클립 길이 */
		bool			isLoop{ false };
		uint32			iLoopFrom{ 0 };			/* 반복할 때 되돌아갈 칸 (CLIP_DATA::iLoopFrom). 앞부분은 한 번만 */

		float			Get_Length() const		{ return vecEndSec.empty() ? 0.f : vecEndSec.back(); }
		float			Get_LoopStart() const	{ return (iLoopFrom == 0 || iLoopFrom > vecEndSec.size()) ? 0.f : vecEndSec[iLoopFrom - 1]; }
	};

	/* 그리는 층 (원작 2D 게임의 그리는 순서). 위 층부터 차례로 그리고, 물체 층 안에서만 깊이(바닥 y)로 앞뒤를 정함 */
	/*  - Background : 방 배경 그림                    (NONLIGHT 때)                                    */
	/*  - Floor      : 바닥에 붙은 것. 항상 캐릭터 아래   (NONLIGHT 때) 장판, 균열, 그림자, 구슬 시간 원 */
	/*  - Object     : 서 있는 것. 깊이로 캐릭터와 앞뒤  (불투명 = NONLIGHT, 반투명 = BLEND 때) 보스, 구슬, 기둥, 마름모 */
	/*  - Ui         : 화면 UI, 머리 위 HP              (BLEND 때, 맨 마지막)                            */
	enum class RENDER_LAYER : uint8_t { Background, Floor, Object, Ui };

	/* 이펙트 한 종류 = 일반 레이어 + 더하기 레이어 (둘 중 하나만 있어도 됨) */
	struct EFFECT_KIND
	{
		RENDER_LAYER	eLayer{ RENDER_LAYER::Object };
		SPRITE_SET		tNormal;
		SPRITE_SET		tAdd;
		uint32			iFrameCnt{ 0 };
		bool			isGroundAnchor{ false };	/* 바닥에서 솟는 그림 : 피벗을 그림 아래 끝으로 (Ready_PiuVisual) */
	};

	/* 재생 중인 이펙트 하나 (한 번 재생하고 사라짐) */
	struct EFFECT_VIEW
	{
		const EFFECT_KIND*	pKind{ nullptr };
		Shared::VEC2		vPos{};			/* 방 좌표 바닥 */
		float				fHeight{ 0.f };
		float				fAge{ 0.f };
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
	SPRITE_SET			Load_SpriteSet(const wstring& wstrDir, const wstring& wstrImg) const;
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
	void				Update_BossHit();
	void				Update_Hp(float DT);
	void				Publish_LocalVars(float DT);
	void				Update_Camera();

	void				On_Event(const Shared::ROOM_EVENT& tEvent);

	/* 보스 클립 : 차례로 틀 클립들. 반복하지 않는 클립이 끝나면 다음으로, 마지막은 그대로 (없는 클립은 건너뜀) */
	void				Play_BossClips(const vector<const wchar_t*>& vecClips);
	void				Update_BossClip(float DT);
	void				Update_BossMoveClip();
	void				Update_BossFacing(bool isForce);	/* 동작 클립(반복 아님) 중에는 돌아보지 않음. isForce = 순간이동 직후처럼 바로 정할 때 */		/* 걷기·돌진처럼 움직이는 동안의 클립 (PATTERN_LOOK::pMoveClip) */
	bool				Is_BossSpriteReady() const	{ return nullptr != m_tBossBody.pSheet && !m_umapBossClips.empty(); }
	uint32				Get_BossFrame() const;
	Float2				Get_BossDrawPos() const;					/* 발밑 엔진 좌표 + 떠 있는 높이 (땅에 숨은 기둥이 위아래로 흔들림) */
	float				Get_ClipSec(const wchar_t* pClip) const;	/* 클립 한 번 길이 (없으면 0) */
	float				Get_ClipSecToFrame(const wchar_t* pClip, uint32 iFrame) const;	/* 클립 시작부터 그 그림 프레임이 처음 나올 때까지 (없으면 0) */
	bool				Is_BossUntargetable() const;
	static BOSS_CLIP	Make_BossClip(const Engine::Clip_Data& tClip, const Engine::Action_Data* pAction);	/* CClipFile.h, CActionFile.h */

	void				Spawn_Effect(const wstring& wstrKind, const Shared::VEC2& vPos, float fHeight);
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
	HRESULT				Draw_Sprite(const SPRITE_SET& tSet, uint32 iFrame, const Float2& vEnginePos, float fZ, bool isFlip, float fAlpha, const char* pPass);

	HAZARD_LOOK			Get_HazardLook(const HAZARD_VIEW& tView) const;
	/* 마름모 투사체 위치 (방 좌표 바닥 + 높이)와 화면 방향. 그릴 게 없으면 false */
	bool				Get_DiamondPose(const HAZARD_VIEW& tView, Shared::VEC2& vOutFloor, float& fOutHeight, Float2& vOutDir) const;
private:
	CCharacter*							m_pLocalPlayer{ nullptr };
	uint32								m_iSceneID{ 0 };
	bool								m_isHandlerSet{ false };

	std::optional<Shared::PIU_ROOM>		m_optRoom;				/* 맵 파일 (격자 + 스폰). 서버와 같은 파일 */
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
	array<float, 2>						m_arrDrainFlash{};			/* 슬롯마다 HP를 빼앗긴 표시 시간 */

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

	/* 보스 본체 그림 (PiuVisual). 없으면 색 도형 */
	SPRITE_SET							m_tBossBody;
	unordered_map<wstring, BOSS_CLIP>	m_umapBossClips;
	wstring								m_wstrBossClip;				/* 지금 클립 */
	float								m_fBossClipTime{ 0.f };
	vector<wstring>						m_vecBossClipQueue;			/* 다음에 틀 클립들 */
	std::string							m_strBossPattern;			/* 지금 패턴 ID (순간이동 뒤 클립을 고를 때) */
	uint32_t							m_iPrevBossState{ 0xFF };
	bool								m_isBossFacingLeft{ false };
	Shared::VEC2						m_vBossPrevPos{};			/* 지난 프레임 위치 (움직임 빠르기·방향) */
	bool								m_isBossHidden{ false };
	bool								m_isDebugView{ false };		/* F11 로 켜고 끔 (Render_Debug) */
	Shared::VEC2						m_vBossFootSize{};			/* 보스 발밑 상자 (BOSS_DATA::vFootSize, 디버그 그리기용) */	/* 사라짐 클립이 끝나 숨은 상태 (그리지 않음, 맞지 않음). 다음 클립을 틀면 풀림 */
	Shared::VEC2						m_vBossVelocity{};			/* 화면에 그리는 위치 기준 속도 (픽셀/초, 부드럽게) */

	/* 이펙트 */
	unordered_map<wstring, EFFECT_KIND>	m_umapEffects;				/* 종류 이름 (bottomboom ...) -> 그림 */
	vector<EFFECT_VIEW>					m_vecEffects;
	uint32								m_iWarnFrame{ 0 };			/* 바탕으로 쓸 프레임 (그림 영역이 가장 큰 것) */
	Float2								m_vWarnCenter{};			/* 모든 프레임을 합친 그림 영역의 가운데 (캔버스 픽셀) */
public:
	static CPiuArena*		Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual CGameObject*	Clone(void* pArg) override;
	virtual void			Free() override;
};

NS_END
