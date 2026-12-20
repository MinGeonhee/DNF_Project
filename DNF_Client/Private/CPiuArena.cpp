#include "pch.h"
#include "CPiuArena.h"
#include "CGameManager.h"
#include "CTransform.h"
#include "CMovement.h"
#include "CCharacter.h"
#include "CCameraObjectBase.h"
#include "CRemotePlayer.h"
#include "CPlayerState.h"
#include "Packet.h"
#include "RoomView.h"
#include "RoomEventCodec.h"
#include "PiuData.h"
#include "CShader.h"
#include "CVIBuffer_Rect.h"
#include "CSpriteSheet.h"
#include "CTexture.h"
#include "CTileGrid.h"
#include "PiuVisual.h"
#include <fstream>

USING(Client)
USING(Engine)

namespace
{
	constexpr float		TICK_SEC			= Shared::PIU_TICK_MS / 1000.f;
	constexpr float		FADE_SEC			= 0.25f;		/* 끝난 장판, 취소된 장판이 사라지는 시간 */
	constexpr float		PICKUP_KEEP_SEC		= 2.f;			/* 수명이 지나도 서버 확정(TAKEN/EXPIRED)을 기다리는 시간 */
	constexpr float		SEND_INTERVAL		= 1.f / 30.f;	/* 내 위치를 보내는 간격 (방 틱과 같게) */
	constexpr float		BOSS_FOLLOW_RATE	= 12.f;
	constexpr float		BOSS_SNAP_DISTANCE	= 400.f;
	constexpr float		HEAD_HEIGHT			= 140.f;		/* 머리 위 HP 막대 높이 */
	constexpr float		NO_VALUE			= -1.e9f;
	constexpr float		BURST_SEC			= 0.35f;		/* 장판이 터질 때 번쩍임이 사라지는 시간 */
	constexpr float		RING_WIDTH			= 3.f;			/* 장판 원 흰 테두리 두께 (정규화 바닥 공간) */
	constexpr float		TRACK_INNER_RATIO	= 0.45f;		/* 추적 장판의 안쪽 원 크기 (바깥 원 대비). 안쪽이 다 차면 위치 고정 */
	constexpr uint32	EFFECT_TREE_DEPTH	= 8;			/* 묶음 이펙트(parts·next)를 따라가는 최대 깊이. 표는 고리를 거부하지만 한 번 더 막음 */
	constexpr float		BOSS_TURN_DISTANCE	= 15.f;			/* 가장 가까운 플레이어가 이만큼 넘어가야 보스가 돌아봄 (떨림 방지) */
	constexpr float		JUDGE_FLASH_SEC		= 0.6f;			/* 줄기 끊기 판정(전멸기) 화면 번쩍임이 사라지는 시간 */

	/* 이펙트 키 (EFFECT_ARGS::iKey) : 위쪽 비트 = 종류, 아래 = 번호. 서버 상태를 따라가는 이펙트를 다시 찾을 때 */
	constexpr uint64_t	KEY_PICKUP			= 1ull << 40;	/* + 줍기 물체 ID (떠 있는 동안의 visual) */
	constexpr uint64_t	KEY_LINE			= 2ull << 40;	/* + 보스 줄기 번호 */
	constexpr uint64_t	KEY_TETHER			= 3ull << 40;	/* + 슬롯 (플레이어 줄기) */
	constexpr uint64_t	KEY_SHIELD			= 4ull << 40;	/* + 슬롯 */
	constexpr uint64_t	KEY_GROGGY			= 5ull << 40;	/* 그로기 동안 보스 몸 */

	constexpr float		BOSS_MOVE_SPEED		= 60.f;			/* 이보다 빠르면 움직이는 중 (픽셀/초) */
	constexpr float		BOSS_STOP_SPEED		= 20.f;			/* 이보다 느리면 멈춤 (사이 값은 그대로 : 떨림 방지) */
	constexpr float		BOSS_VELOCITY_RATE	= 12.f;			/* 속도를 부드럽게 따라가는 빠르기 */

	/* 추적 장판의 두 단계 채움 (안쪽 원이 차면 고정, 바깥 원이 차면 충돌). HAZARD_FILL::Steady 면 일정하게 한 번에 */
	bool Is_TwoStageFill(const Shared::COMPILED_HAZARD& tHazard)
	{
		return tHazard.iTrackTicks > 0 && tHazard.tData.eFill != Shared::HAZARD_FILL::Steady;
	}

	bool Is_WarningHidden(const Shared::COMPILED_HAZARD& tHazard)	/* 경고 없이 터지는 장판 (이펙트만) */
	{
		return tHazard.tData.strVisualId == Shared::HAZARD_VISUAL_NONE;
	}

	/* 장판 바탕 그림 warningfloor_circle1000 : 툴(CSimulationTool HAZARD_IMG_DEFAULTS)과 같은 값 */
	constexpr const wchar_t*	WARN_CIRCLE_TAG		= L"SpriteSheet_warningfloor_circle1000";
	constexpr float				WARN_TEX_HALF		= 500.f;							/* 테두리 반지름 (바깥 번짐 제외, 픽셀) */
	constexpr float				WARN_TEX_DEPTH_SCALE	= Shared::FLOOR_DEPTH_SCALE;	/* 그림이 이미 세로로 눌려 있는 비율 */

	Float4 RGBA(float r, float g, float b, float a)	{ return Float4(r, g, b, a); }
	Float4 Faded(Float4 vColor, float fAlpha)		{ vColor.w *= fAlpha; return vColor; }

	const Float4 COLOR_WARN_BASE	= RGBA(1.f, 0.15f, 0.1f, 0.18f);
	const Float4 COLOR_WARN_FILL	= RGBA(1.f, 0.25f, 0.1f, 0.35f);
	const Float4 COLOR_WARN_LINE	= RGBA(1.f, 0.35f, 0.25f, 0.85f);
	const Float4 COLOR_ACTIVE		= RGBA(1.f, 0.65f, 0.25f, 0.75f);
	const Float4 COLOR_BOSS			= RGBA(0.35f, 0.1f, 0.45f, 1.f);

	Float2 Offset(const Float2& a, const Float2& b)	{ return Float2(a.x + b.x, a.y + b.y); }
}

NS_BEGIN(Client)

/* 색 삼각형을 모아 두었다가 한 번에 그림. 바닥 모양은 방 좌표 + 정규화 크기로 받아 RoomView로 화면에 눌러 그림 */
class CShapeDrawer
{
public:
	explicit CShapeDrawer(PrimitiveBatch<VertexPositionColor>* pBatch) : m_pBatch(pBatch) {}

	void Tri(const Float2& a, const Float2& b, const Float2& c, float fZ, const Float4& vColor)
	{
		m_vecVertices.emplace_back(XMFLOAT3(a.x, a.y, fZ), vColor);
		m_vecVertices.emplace_back(XMFLOAT3(b.x, b.y, fZ), vColor);
		m_vecVertices.emplace_back(XMFLOAT3(c.x, c.y, fZ), vColor);
		if (m_vecVertices.size() >= FLUSH_COUNT) Flush();
	}
	void Quad(const Float2& a, const Float2& b, const Float2& c, const Float2& d, float fZ, const Float4& vColor)
	{
		Tri(a, b, c, fZ, vColor);
		Tri(a, c, d, fZ, vColor);
	}
	/* 화면에 똑바로 선 사각형 (왼쪽, 아래, 오른쪽, 위) */
	void Rect(float fLeft, float fBottom, float fRight, float fTop, float fZ, const Float4& vColor)
	{
		Quad(Float2(fLeft, fBottom), Float2(fRight, fBottom), Float2(fRight, fTop), Float2(fLeft, fTop), fZ, vColor);
	}
	/* 화면에 동그란 원 (공중에 뜬 구슬 등) */
	void Circle(const Float2& vCenter, float fRadius, float fZ, const Float4& vColor)
	{
		constexpr int SEGMENTS = 20;
		for (int i = 0; i < SEGMENTS; ++i)
		{
			const float a0 = Shared::PI * 2.f * i / SEGMENTS;
			const float a1 = Shared::PI * 2.f * (i + 1) / SEGMENTS;
			Tri(vCenter, Offset(vCenter, Float2(std::cos(a0) * fRadius, std::sin(a0) * fRadius)),
				Offset(vCenter, Float2(std::cos(a1) * fRadius, std::sin(a1) * fRadius)), fZ, vColor);
		}
	}
	/* 마름모. vDir(화면 단위 벡터) 쪽이 뾰족한 끝 */
	void Diamond(const Float2& vCenter, const Float2& vDir, float fLength, float fWidth, float fZ, const Float4& vColor)
	{
		const Float2 vSide(-vDir.y, vDir.x);
		const Float2 vTip	= Offset(vCenter, Float2(vDir.x * fLength, vDir.y * fLength));
		const Float2 vTail	= Offset(vCenter, Float2(-vDir.x * fLength * 0.6f, -vDir.y * fLength * 0.6f));
		const Float2 vLeft	= Offset(vCenter, Float2(vSide.x * fWidth, vSide.y * fWidth));
		const Float2 vRight	= Offset(vCenter, Float2(-vSide.x * fWidth, -vSide.y * fWidth));
		Quad(vTip, vLeft, vTail, vRight, fZ, vColor);
	}

	/* 바닥의 고리 조각 : 중심은 방 좌표, 반지름은 정규화 공간. 각도도 정규화 공간 (0 = 오른쪽, + = 화면 아래쪽으로 돎) */
	/* 안쪽 반지름 0 = 꽉 찬 원(부채꼴) */
	void Floor_Arc(const Shared::VEC2& vCenter, float fInner, float fOuter, float fFromRad, float fToRad, float fZ, const Float4& vColor)
	{
		if (fOuter <= fInner) return;
		const Float2	vC			= RoomView::To_Engine(vCenter);
		const int		iSegments	= (std::max)(4, static_cast<int>(48.f * (fToRad - fFromRad) / (Shared::PI * 2.f)));
		for (int i = 0; i < iSegments; ++i)
		{
			const float a0 = fFromRad + (fToRad - fFromRad) * i / iSegments;
			const float a1 = fFromRad + (fToRad - fFromRad) * (i + 1) / iSegments;
			const Float2 vOut0 = Offset(vC, RoomView::Floor_To_Engine(Shared::VEC2{ std::cos(a0) * fOuter, std::sin(a0) * fOuter }));
			const Float2 vOut1 = Offset(vC, RoomView::Floor_To_Engine(Shared::VEC2{ std::cos(a1) * fOuter, std::sin(a1) * fOuter }));
			if (fInner <= 0.f)
			{
				Tri(vC, vOut0, vOut1, fZ, vColor);
				continue;
			}
			const Float2 vIn0 = Offset(vC, RoomView::Floor_To_Engine(Shared::VEC2{ std::cos(a0) * fInner, std::sin(a0) * fInner }));
			const Float2 vIn1 = Offset(vC, RoomView::Floor_To_Engine(Shared::VEC2{ std::cos(a1) * fInner, std::sin(a1) * fInner }));
			Quad(vIn0, vOut0, vOut1, vIn1, fZ, vColor);
		}
	}
	void Floor_Ellipse(const Shared::VEC2& vCenter, float fRadius, float fZ, const Float4& vColor)
	{
		Floor_Arc(vCenter, 0.f, fRadius, 0.f, Shared::PI * 2.f, fZ, vColor);
	}
	/* 바닥의 회전 사각형 : vAxis 방향으로 중심에서 fFrom ~ fTo 구간, 수직으로 ±fHalfWidth (모두 정규화 공간) */
	void Floor_Rect(const Shared::VEC2& vCenter, const Shared::VEC2& vAxis, float fFrom, float fTo, float fHalfWidth, float fZ, const Float4& vColor)
	{
		const Float2		vC = RoomView::To_Engine(vCenter);
		const Shared::VEC2	vSide{ -vAxis.fY, vAxis.fX };
		auto Point = [&](float u, float v) { return Offset(vC, RoomView::Floor_To_Engine(vAxis * u + vSide * v)); };
		Quad(Point(fFrom, -fHalfWidth), Point(fTo, -fHalfWidth), Point(fTo, fHalfWidth), Point(fFrom, fHalfWidth), fZ, vColor);
	}

	void Flush()
	{
		if (m_vecVertices.empty()) return;
		m_pBatch->Draw(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST, m_vecVertices.data(), m_vecVertices.size());
		m_vecVertices.clear();
	}
private:
	static constexpr size_t					FLUSH_COUNT = 3000;		/* 3의 배수. MAX_VERTICES 이하여야 함 (넘으면 Draw가 std::out_of_range) */
public:
	static constexpr size_t					MAX_VERTICES = 4096;	/* PrimitiveBatch를 만들 때 넘기는 최대 정점 수 (기본값은 2048) */
private:
	PrimitiveBatch<VertexPositionColor>*	m_pBatch{ nullptr };
	vector<VertexPositionColor>				m_vecVertices;
};

NS_END

namespace
{
	/* 장판 모양을 fProgress(0~1)만큼 채워 그림. 원·고리·부채꼴은 안에서 밖으로, 사각형은 축 방향으로 쓸어 나감 */
	void Draw_HazardFill(CShapeDrawer& tDraw, const Shared::HAZARD_GEOMETRY& tGeo, float fProgress, const Float4& vColor,
		Shared::HAZARD_FILL eFill = Shared::HAZARD_FILL::Sweep)
	{
		if (fProgress <= 0.f) return;
		const float fZ = RoomView::FLOOR_Z;
		switch (tGeo.eShape)
		{
		case Shared::HAZARD_SHAPE::Circle:
			tDraw.Floor_Ellipse(tGeo.vCenter, tGeo.fRadius * fProgress, fZ, vColor);
			break;
		case Shared::HAZARD_SHAPE::Ring:
			tDraw.Floor_Arc(tGeo.vCenter, tGeo.fInnerRadius, tGeo.fInnerRadius + (tGeo.fRadius - tGeo.fInnerRadius) * fProgress, 0.f, Shared::PI * 2.f, fZ, vColor);
			break;
		case Shared::HAZARD_SHAPE::Rect:
			if (eFill == Shared::HAZARD_FILL::InsideOut)	/* 가운데 줄에서 폭 방향으로 (가로지르기 장판) */
				tDraw.Floor_Rect(tGeo.vCenter, tGeo.vAxis, -tGeo.vHalfSize.fX, tGeo.vHalfSize.fX, tGeo.vHalfSize.fY * fProgress, fZ, vColor);
			else											/* 축 방향으로 쓸어 나감 */
				tDraw.Floor_Rect(tGeo.vCenter, tGeo.vAxis, -tGeo.vHalfSize.fX, -tGeo.vHalfSize.fX + tGeo.vHalfSize.fX * 2.f * fProgress, tGeo.vHalfSize.fY, fZ, vColor);
			break;
		case Shared::HAZARD_SHAPE::Sector:
		{
			const float fMid = std::atan2(tGeo.vAxis.fY, tGeo.vAxis.fX);
			tDraw.Floor_Arc(tGeo.vCenter, 0.f, tGeo.fRadius * fProgress, fMid - tGeo.fHalfAngleRad, fMid + tGeo.fHalfAngleRad, fZ, vColor);
			break;
		}
		}
	}

	/* 장판 테두리 (정규화 공간 두께 fWidth) */
	void Draw_HazardLine(CShapeDrawer& tDraw, const Shared::HAZARD_GEOMETRY& tGeo, float fWidth, const Float4& vColor, float fZ = RoomView::FLOOR_Z)
	{
		switch (tGeo.eShape)
		{
		case Shared::HAZARD_SHAPE::Circle:
			tDraw.Floor_Arc(tGeo.vCenter, tGeo.fRadius - fWidth, tGeo.fRadius, 0.f, Shared::PI * 2.f, fZ, vColor);
			break;
		case Shared::HAZARD_SHAPE::Ring:
			tDraw.Floor_Arc(tGeo.vCenter, tGeo.fRadius - fWidth, tGeo.fRadius, 0.f, Shared::PI * 2.f, fZ, vColor);
			tDraw.Floor_Arc(tGeo.vCenter, tGeo.fInnerRadius, tGeo.fInnerRadius + fWidth, 0.f, Shared::PI * 2.f, fZ, vColor);
			break;
		case Shared::HAZARD_SHAPE::Rect:
		{
			const float fX = tGeo.vHalfSize.fX, fY = tGeo.vHalfSize.fY;
			const Shared::VEC2 vSide{ -tGeo.vAxis.fY, tGeo.vAxis.fX };
			/* 바깥 상자 네 변만 (가운데 선 없음). 변 위치는 정규화 공간 오프셋이라 월드로 바꿔 더함 (채움 상자와 같은 크기) */
			const Shared::VEC2 vToTop	= Shared::From_FloorSpace(vSide * (fY - fWidth * 0.5f));
			const Shared::VEC2 vToEnd	= Shared::From_FloorSpace(tGeo.vAxis * (fX - fWidth * 0.5f));
			tDraw.Floor_Rect(tGeo.vCenter + vToTop, tGeo.vAxis, -fX, fX, fWidth * 0.5f, fZ, vColor);
			tDraw.Floor_Rect(tGeo.vCenter - vToTop, tGeo.vAxis, -fX, fX, fWidth * 0.5f, fZ, vColor);
			tDraw.Floor_Rect(tGeo.vCenter + vToEnd, vSide, -fY, fY, fWidth * 0.5f, fZ, vColor);
			tDraw.Floor_Rect(tGeo.vCenter - vToEnd, vSide, -fY, fY, fWidth * 0.5f, fZ, vColor);
			break;
		}
		case Shared::HAZARD_SHAPE::Sector:
		{
			const float fMid = std::atan2(tGeo.vAxis.fY, tGeo.vAxis.fX);
			tDraw.Floor_Arc(tGeo.vCenter, tGeo.fRadius - fWidth, tGeo.fRadius, fMid - tGeo.fHalfAngleRad, fMid + tGeo.fHalfAngleRad, fZ, vColor);
			break;
		}
		}
	}
}

CPiuArena::CPiuArena(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CGameObject(pDevice, pContext)
{
}

CPiuArena::CPiuArena(const CPiuArena& Proto)
	: CGameObject(Proto)
{
}

HRESULT CPiuArena::Clone_Initialize(void* pArg)
{
	if (FAILED(Super::Clone_Initialize(pArg)))
		return E_FAIL;

	CLONE_DESC* pDesc = static_cast<CLONE_DESC*>(pArg);
	m_pLocalPlayer	= pDesc->pLocalPlayer;
	m_iSceneID		= pDesc->iSceneID;
	NULLPTR_RETURN_EFAIL(m_pLocalPlayer);

	/* 방 전체에 걸쳐 그려지므로 화면 밖 판정(컬링)은 끔 */
	Set_IsRenderCulling(false);

	/* 방 파일 묶음 : 서버(DNF_Server)와 같은 파일, 같은 함수. 실행 위치(DNF_Client/Default) 기준 경로 */
	std::string strError;
	m_optBundle = Shared::Load_RoomBundle(Shared::PIU_ROOM_PATH, &strError);
	if (!m_optBundle)
	{
		OutputDebugStringA(("CPiuArena::Clone_Initialize Failed, room data. reason: " + strError + "\n").c_str());
		MSG_BOX("CPiuArena::Clone_Initialize Failed, room data (Data/Room/Piu.room.json)");
		return E_FAIL;
	}

	/* 받은 이벤트의 프리셋 ID로 시간, 대미지를 찾는 표 (서버와 같은 프리셋) */
	m_optHazardTable = Shared::CHazardTable::Create(m_optBundle->vecHazards, Shared::PIU_TICK_MS, &strError);
	if (!m_optHazardTable)
	{
		OutputDebugStringA(("CPiuArena::Clone_Initialize Failed, hazard table. reason: " + strError + "\n").c_str());
		MSG_BOX("CPiuArena::Clone_Initialize Failed, hazard table");
		return E_FAIL;
	}
	m_optPickupTable = Shared::CPickupTable::Create(m_optBundle->tBossFile.vecPickups, Shared::PIU_TICK_MS, &strError);
	if (!m_optPickupTable)
	{
		OutputDebugStringA(("CPiuArena::Clone_Initialize Failed, pickup table. reason: " + strError + "\n").c_str());
		MSG_BOX("CPiuArena::Clone_Initialize Failed, pickup table");
		return E_FAIL;
	}

	RoomView::Set_Room(m_optBundle->optMap->Grid);

	/* 슬롯을 받기 전에도 이동 가능한 자리에 세워 둠 (첫 슬롯 시작 자리) */
	m_vLastLocalPos = m_optBundle->arrPlayerStart[0];
	Place_LocalPlayer(m_vLastLocalPos);

	/* 내 동기화 변수. 바뀔 때만 서버로 감 */
	m_varPosX		= m_pGameManager->Net_Register<float>(Proto::VarName::POS_X, 0.f);
	m_varPosY		= m_pGameManager->Net_Register<float>(Proto::VarName::POS_Y, 0.f);
	m_varPosZ		= m_pGameManager->Net_Register<float>(Proto::VarName::POS_Z, 0.f);
	m_varFlip		= m_pGameManager->Net_Register<bool>(Proto::VarName::FLIP, false);
	m_varHp			= m_pGameManager->Net_Register<float>(Proto::VarName::HP, Get_Player().fMaxHp);
	m_varPickupClaim= m_pGameManager->Net_Register<uint32_t>(Proto::VarName::PICKUP_CLAIM, 0u);
	m_varInputTick	= m_pGameManager->Net_Register<uint32_t>(Proto::VarName::INPUT_TICK, 0u);
	m_varBossDamage	= m_pGameManager->Net_Register<uint32_t>(Proto::VarName::BOSS_DMG, 0u);

	/* 방 이벤트 패킷. 엔진 Pre_Update에서 불림 : 여기서는 풀어서 쌓기만 하고 Update에서 처리 */
	m_pGameManager->Net_Set_PacketHandler(static_cast<uint16_t>(Proto::PKT::Room_Events), [this](const uint8_t* pBody, size_t iBodyLen)
	{
		if (!Shared::Decode_RoomEvents(pBody, iBodyLen, m_vecPendingEvents))
			OutputDebugStringA("CPiuArena::Room_Events Failed, decode. (앞부분만 처리)\n");
	});
	m_isHandlerSet = true;

	if (FAILED(Ready_Render()))
	{
		MSG_BOX("CPiuArena::Clone_Initialize Failed, Ready_Render");
		return E_FAIL;
	}

	return S_OK;
}

HRESULT CPiuArena::Ready_Render()
{
	m_pEffect = std::make_unique<BasicEffect>(m_pDevice.Get());
	m_pEffect->SetVertexColorEnabled(true);

	const void*	pShaderCode{ nullptr };
	size_t		iShaderCodeLength{ 0 };
	m_pEffect->GetVertexShaderBytecode(&pShaderCode, &iShaderCodeLength);
	if (FAILED(m_pDevice->CreateInputLayout(VertexPositionColor::InputElements, VertexPositionColor::InputElementCount,
		pShaderCode, iShaderCodeLength, m_pInputLayout.GetAddressOf())))
		return E_FAIL;

	/* 최대 정점 수를 직접 넘김 : 기본값(2048)이면 CShapeDrawer가 한 번에 넘기는 양(FLUSH_COUNT)보다 작아 Draw가 예외를 던짐 */
	m_pBatch = std::make_unique<PrimitiveBatch<VertexPositionColor>>(m_pDeviceContext.Get(), CShapeDrawer::MAX_VERTICES * 3, CShapeDrawer::MAX_VERTICES);

	D3D11_BLEND_DESC tBlendDesc{};
	tBlendDesc.RenderTarget[0].BlendEnable				= TRUE;
	tBlendDesc.RenderTarget[0].SrcBlend					= D3D11_BLEND_SRC_ALPHA;
	tBlendDesc.RenderTarget[0].DestBlend				= D3D11_BLEND_INV_SRC_ALPHA;
	tBlendDesc.RenderTarget[0].BlendOp					= D3D11_BLEND_OP_ADD;
	tBlendDesc.RenderTarget[0].SrcBlendAlpha			= D3D11_BLEND_ONE;
	tBlendDesc.RenderTarget[0].DestBlendAlpha			= D3D11_BLEND_INV_SRC_ALPHA;
	tBlendDesc.RenderTarget[0].BlendOpAlpha				= D3D11_BLEND_OP_ADD;
	tBlendDesc.RenderTarget[0].RenderTargetWriteMask	= D3D11_COLOR_WRITE_ENABLE_ALL;
	if (FAILED(m_pDevice->CreateBlendState(&tBlendDesc, m_pBlendAlpha.GetAddressOf())))
		return E_FAIL;

	D3D11_DEPTH_STENCIL_DESC tDepthDesc{};
	tDepthDesc.DepthEnable		= TRUE;
	tDepthDesc.DepthWriteMask	= D3D11_DEPTH_WRITE_MASK_ZERO;
	tDepthDesc.DepthFunc		= D3D11_COMPARISON_LESS_EQUAL;
	if (FAILED(m_pDevice->CreateDepthStencilState(&tDepthDesc, m_pDepthTestOnly.GetAddressOf())))
		return E_FAIL;

	tDepthDesc.DepthWriteMask	= D3D11_DEPTH_WRITE_MASK_ALL;
	if (FAILED(m_pDevice->CreateDepthStencilState(&tDepthDesc, m_pDepthWrite.GetAddressOf())))
		return E_FAIL;

	tDepthDesc.DepthEnable		= FALSE;
	tDepthDesc.DepthWriteMask	= D3D11_DEPTH_WRITE_MASK_ZERO;
	if (FAILED(m_pDevice->CreateDepthStencilState(&tDepthDesc, m_pDepthOff.GetAddressOf())))
		return E_FAIL;

	D3D11_RASTERIZER_DESC tRasterDesc{};
	tRasterDesc.FillMode		= D3D11_FILL_SOLID;
	tRasterDesc.CullMode		= D3D11_CULL_NONE;
	tRasterDesc.DepthClipEnable	= TRUE;
	if (FAILED(m_pDevice->CreateRasterizerState(&tRasterDesc, m_pNoCull.GetAddressOf())))
		return E_FAIL;

	/* 셰이더 연출 : 원본을 같이 씀 (AddRef). 사각형 하나에 그림·계산한 원을 그림 */
	m_pFxShader = m_pGameManager->ResourceManager_Get_Resource<CShader>(L"Shader_RoomFx", false);
	NULLPTR_RETURN_EFAIL(m_pFxShader);
	if (FAILED(Add_Component<CVIBuffer_Rect>(GLOBAL, L"Proto_Component_VIBuffer_Rect", L"Com_VIBuffer", nullptr)))
		return E_FAIL;
	m_pFxBuffer = Get_Component<CVIBuffer_Rect>();

	/* 장판 바탕 그림. 원작 리소스라 커밋하지 않음 : 없으면(nullptr) 계산한 원으로 대신 그림 */
	m_pWarnCircle = m_pGameManager->ResourceManager_Get_Resource<CSpriteSheet>(WARN_CIRCLE_TAG, false);
	if (nullptr == m_pWarnCircle)
		OutputDebugStringA("CPiuArena::Ready_Render, warning 그림 없음 (Resource/Effect/Hazard). 계산한 원으로 그림\n");
	else
		Ready_WarnFrame();

	Ready_PiuVisual();
	return Ready_Background();
}

CPiuArena::SPRITE_SET CPiuArena::Load_SpriteSet(const std::filesystem::path& SheetPath, bool isAdditive) const
{
	SPRITE_SET tSet{};
	tSet.isAdditive = isAdditive;
	tSet.pSheet = m_pGameManager->ResourceManager_Get_Resource<CSpriteSheet>(PiuVisual::Sheet_Tag(SheetPath), false);
	if (nullptr == tSet.pSheet) return tSet;

	/* 피벗 : sprite.json의 "pivot" (Packer에 넣은 값, 캔버스 픽셀). 시트 리소스는 피벗을 갖지 않아 파일에서 다시 읽음 */
	std::ifstream tFile(PiuVisual::Sheet_File(SheetPath));
	try
	{
		const nlohmann::json tRoot = nlohmann::json::parse(tFile);
		if (tRoot.contains("pivot"))
			tSet.vPivot = Float2(tRoot.at("pivot").at(0).get<float>(), tRoot.at("pivot").at(1).get<float>());
		else if (tRoot.contains("canvas"))
			tSet.vPivot = Float2(tRoot.at("canvas").at(0).get<float>() * 0.5f, tRoot.at("canvas").at(1).get<float>() * 0.5f);
	}
	catch (const std::exception& e)
	{
		OutputDebugStringA((std::string("CPiuArena::Load_SpriteSet Failed, pivot. reason: ") + e.what() + "\n").c_str());
	}
	return tSet;
}

void CPiuArena::Ready_PiuVisual()
{
	/* 본체 그림과 클립 시간표 (보스 파일 look.body, clip/action 파일). 그림이나 대기 클립이 없으면 색 도형 보스 */
	const Shared::ROOM_BUNDLE& tBundle = *m_optBundle;
	m_pClips = tBundle.optClips ? &*tBundle.optClips : nullptr;
	if (!tBundle.BodySheetPath.empty())
		m_tBossBody = Load_SpriteSet(tBundle.BodySheetPath, false);
	Play_BossClips({ Get_Look().strIdle });

	/* 이펙트 : 이펙트 표 한 줄마다 일반 + 더하기 그림 */
	if (!tBundle.optEffects) return;
	for (const Shared::EFFECT_DESC& tDesc : tBundle.optEffects->vecEffects)
	{
		EFFECT_KIND tKind{};
		tKind.pDesc = &tDesc;
		tKind.eLayer = (tDesc.eLayer == Shared::EFFECT_LAYER::Floor) ? RENDER_LAYER::Floor : RENDER_LAYER::Object;
		if (!tDesc.strNormalImg.empty())	tKind.tNormal	= Load_SpriteSet(tBundle.optEffects->ImageDir / PiuVisual::To_Wide(tDesc.strNormalImg), false);
		if (!tDesc.strAddImg.empty())		tKind.tAdd		= Load_SpriteSet(tBundle.optEffects->ImageDir / PiuVisual::To_Wide(tDesc.strAddImg), true);
		if (tKind.tNormal.pSheet)	tKind.iFrameCnt = (std::max)(tKind.iFrameCnt, tKind.tNormal.pSheet->Get_FrameCnt());
		if (tKind.tAdd.pSheet)		tKind.iFrameCnt = (std::max)(tKind.iFrameCnt, tKind.tAdd.pSheet->Get_FrameCnt());

		/* 바닥에서 솟는 그림 : 캔버스 가운데(Packer 피벗)가 아니라 모든 프레임의 그림 아래 끝을 바닥 점에 */
		/* 일반·더하기 그림은 같은 캔버스라 둘을 합친 아래 끝 하나를 씀 (따로 맞추면 두 그림이 몇 픽셀 어긋남) */
		if (tDesc.ePivot == Shared::EFFECT_PIVOT::Bottom)
		{
			float fBottom = 0.f;
			for (const SPRITE_SET* pSet : { &tKind.tNormal, &tKind.tAdd })
			{
				if (nullptr == pSet->pSheet) continue;
				for (uint32 i = 0; i < pSet->pSheet->Get_FrameCnt(); ++i)
					if (const SPRITE_FRAME* pFrame = pSet->pSheet->Get_Frame(i))
						fBottom = (std::max)(fBottom, pFrame->vOffset.y + pFrame->vSize.y);
			}
			for (SPRITE_SET* pSet : { &tKind.tNormal, &tKind.tAdd })
				if (nullptr != pSet->pSheet && fBottom > 0.f)
					pSet->vPivot.y = fBottom;
		}
		/* 한쪽으로 뻗는 줄기 : 모든 프레임 그림의 왼쪽 끝 · 세로 가운데를 점에 (돌리기·늘리기 기준이 뻗기 시작하는 끝) */
		if (tDesc.ePivot == Shared::EFFECT_PIVOT::Left)
		{
			for (SPRITE_SET* pSet : { &tKind.tNormal, &tKind.tAdd })
			{
				if (nullptr == pSet->pSheet) continue;
				float fLeft = FLT_MAX, fTop = FLT_MAX, fBottom = -FLT_MAX;
				for (uint32 i = 0; i < pSet->pSheet->Get_FrameCnt(); ++i)
					if (const SPRITE_FRAME* pFrame = pSet->pSheet->Get_Frame(i))
					{
						fLeft	= (std::min)(fLeft, pFrame->vOffset.x);
						fTop	= (std::min)(fTop, pFrame->vOffset.y);
						fBottom	= (std::max)(fBottom, pFrame->vOffset.y + pFrame->vSize.y);
					}
				if (fLeft != FLT_MAX)
					pSet->vPivot = Float2(fLeft, (fTop + fBottom) * 0.5f);
			}
		}
		/* 가로 길이 (EFFECT_ARGS::fLength 로 늘릴 때) : 모든 프레임 그림의 왼쪽 끝 ~ 오른쪽 끝 */
		for (const SPRITE_SET* pSet : { &tKind.tNormal, &tKind.tAdd })
		{
			if (nullptr == pSet->pSheet) continue;
			float fLeft = FLT_MAX, fRight = -FLT_MAX;
			for (uint32 i = 0; i < pSet->pSheet->Get_FrameCnt(); ++i)
				if (const SPRITE_FRAME* pFrame = pSet->pSheet->Get_Frame(i))
				{
					fLeft	= (std::min)(fLeft, pFrame->vOffset.x);
					fRight	= (std::max)(fRight, pFrame->vOffset.x + pFrame->vSize.x);
				}
			if (fLeft != FLT_MAX)
				tKind.fSpanLength = (std::max)(tKind.fSpanLength, fRight - fLeft);
		}
		/* 그림이 없어도 조각·이어 틀 것만 있는 묶음 이펙트는 둔다 (그리지 않고 조각만 틂) */
		/* 앞쪽 끝 길이 : 모든 프레임 네 모서리를 앞쪽 방향(캔버스는 y 아래가 + 라 sin 을 뒤집음)으로 내린 것 중 가장 먼 것 */
		{
			const float fRad = XMConvertToRadians(tDesc.fForwardDeg);
			const Float2 vDirCanvas(std::cos(fRad), -std::sin(fRad));
			for (const SPRITE_SET* pSet : { &tKind.tNormal, &tKind.tAdd })
			{
				if (nullptr == pSet->pSheet) continue;
				for (uint32 i = 0; i < pSet->pSheet->Get_FrameCnt(); ++i)
				{
					const SPRITE_FRAME* pFrame = pSet->pSheet->Get_Frame(i);
					if (nullptr == pFrame) continue;
					for (const Float2& vCorner : { Float2(pFrame->vOffset.x, pFrame->vOffset.y), Float2(pFrame->vOffset.x + pFrame->vSize.x, pFrame->vOffset.y),
												   Float2(pFrame->vOffset.x, pFrame->vOffset.y + pFrame->vSize.y), Float2(pFrame->vOffset.x + pFrame->vSize.x, pFrame->vOffset.y + pFrame->vSize.y) })
						tKind.fTipLength = (std::max)(tKind.fTipLength, (vCorner.x - pSet->vPivot.x) * vDirCanvas.x + (vCorner.y - pSet->vPivot.y) * vDirCanvas.y);
				}
			}
		}
		if (tKind.iFrameCnt > 0 || !tDesc.vecParts.empty() || !tDesc.strNextId.empty())
			m_umapEffects.emplace(tDesc.strId, tKind);
		if (tKind.iFrameCnt == 0 && (!tDesc.strNormalImg.empty() || !tDesc.strAddImg.empty()))
			OutputDebugStringA(("CPiuArena::Ready_PiuVisual, effect image not found (skip image). id: " + tDesc.strId + "\n").c_str());
	}
}

void CPiuArena::Play_BossClips(const vector<string>& vecClips)
{
	m_isBossHidden = false;		/* 숨은 뒤에는 순간이동(나타남 클립)이 와야 다시 보임 */
	m_vecBossClipQueue.clear();
	for (const string& strClip : vecClips)
		if (m_pClips && m_pClips->Find(strClip))
			m_vecBossClipQueue.push_back(strClip);

	/* 하나도 없으면 대기 클립 (그것도 없으면 그리지 않음 : Is_BossSpriteReady) */
	if (m_vecBossClipQueue.empty())
		m_vecBossClipQueue.push_back(Get_Look().strIdle);

	m_strBossClip = m_vecBossClipQueue.front();
	m_vecBossClipQueue.erase(m_vecBossClipQueue.begin());
	m_fBossClipTime = 0.f;
}

void CPiuArena::Update_BossClip(float DT)
{
	m_fBossClipTime += DT;

	/* 반복하지 않는 클립이 끝났으면 다음 클립. 다음이 없으면 마지막 칸에 멈춰 있음 */
	const Shared::CLIP_TIMING* pClip = m_pClips ? m_pClips->Find(m_strBossClip) : nullptr;
	if (pClip && !pClip->isLoop && !m_vecBossClipQueue.empty() && m_fBossClipTime * 1000.f >= pClip->Get_LengthMs())
	{
		m_strBossClip = m_vecBossClipQueue.front();
		m_vecBossClipQueue.erase(m_vecBossClipQueue.begin());
		m_fBossClipTime = 0.f;
	}

	/* 사라짐 클립이 끝나고 이어 틀 클립이 없으면 숨음 (마지막 칸·그림자를 남기지 않음). 순간이동 이벤트가 나타남 클립을 틀며 풀림 */
	if (m_strBossClip == Get_Look().strVanish && m_vecBossClipQueue.empty() && m_fBossClipTime >= Get_ClipSec(Get_Look().strVanish))
		m_isBossHidden = true;

	Update_BossMoveClip();
	Update_BossFacing(false);
}

void CPiuArena::Update_BossFacing(bool isForce)
{
	/* 휘두르기·찌르기·시전 같은 동작(반복하지 않는 클립) 중에는 방향을 바꾸지 않음 : 동작 중간에 뒤집히면 끊겨 보임 */
	const Shared::CLIP_TIMING* pClip = m_pClips ? m_pClips->Find(m_strBossClip) : nullptr;
	if (!isForce && pClip && !pClip->isLoop)
		return;

	/* 바라보는 쪽 (원본 그림은 오른쪽을 봄) : 움직이는 중이면 가는 쪽, 벽에서 찌르는 패턴이면 맵 가운데, 아니면 가장 가까운 플레이어 */
	if (std::abs(m_vBossVelocity.fX) > BOSS_MOVE_SPEED)
	{
		m_isBossFacingLeft = m_vBossVelocity.fX < 0.f;
		return;
	}
	if (const Shared::BOSS_PATTERN_LOOK* pLook = Get_PatternLook(); nullptr != pLook && pLook->isFaceCenter)
	{
		m_isBossFacingLeft = m_vBossPos.fX > RoomView::g_tFrame.Get_CenterX();
		return;
	}
	float fNearest = FLT_MAX;
	for (uint8_t iSlot = 0; iSlot < Shared::MAX_PLAYERS; ++iSlot)
	{
		const std::optional<PLAYER_VIEW> optView = Get_SlotView(iSlot);
		if (!optView) continue;
		const float fDx = optView->vPos.fX - m_vBossPos.fX;
		if (std::abs(fDx) < std::abs(fNearest))
			fNearest = fDx;
	}
	if (fNearest != FLT_MAX && std::abs(fNearest) > BOSS_TURN_DISTANCE)
		m_isBossFacingLeft = fNearest < 0.f;
}

void CPiuArena::Update_BossMoveClip()
{
	/* 움직이는 동안 틀 클립 : 패턴 중이면 그 패턴의 것(없으면 바꾸지 않음), 패턴 사이(재정비 걷기)면 look 의 walk */
	const Shared::BOSS_PATTERN_LOOK*	pLook		= Get_PatternLook();
	const string						strMove		= m_strBossPattern.empty() ? Get_Look().strWalk : (pLook ? pLook->strMoveClip : string());
	if (strMove.empty() || !m_pClips || !m_pClips->Find(strMove)) return;

	/* 대기 중에만 움직임 클립으로 (나타남·시전 같은 동작은 끊지 않음), 멈추면 대기로 */
	const float fSpeed = std::sqrt(m_vBossVelocity.Dot(m_vBossVelocity));
	if (fSpeed > BOSS_MOVE_SPEED && m_strBossClip == Get_Look().strIdle)
		Play_BossClips({ strMove });
	else if (fSpeed < BOSS_STOP_SPEED && m_strBossClip == strMove)
		Play_BossClips({ Get_Look().strIdle });
}

bool CPiuArena::Is_BossSpriteReady() const
{
	return nullptr != m_tBossBody.pSheet && nullptr != m_pClips && nullptr != m_pClips->Find(Get_Look().strIdle);
}

uint32 CPiuArena::Get_BossFrame() const
{
	const Shared::CLIP_TIMING* pClip = m_pClips ? m_pClips->Find(m_strBossClip) : nullptr;
	if (nullptr == pClip || pClip->vecFrames.empty()) return 0;
	return pClip->vecFrames[pClip->Get_StepAt(m_fBossClipTime * 1000.f)];
}

Float2 CPiuArena::Get_BossDrawPos() const
{
	const Shared::BOSS_LOOK& tLook = Get_Look();
	Float2 vPos = RoomView::To_Engine(m_vBossPos);
	if (!tLook.strHover.empty() && m_strBossClip == tLook.strHover)
		vPos.y += tLook.fHoverHeight + std::sin(m_fBossClipTime * Shared::PI * 2.f * tLook.fHoverHz) * tLook.fHoverAmplitude;
	return vPos;
}

float CPiuArena::Get_ClipSec(const string& strClip) const
{
	const std::optional<float> optMs = m_pClips ? m_pClips->Get_LengthMs(strClip) : std::nullopt;
	return optMs ? *optMs * 0.001f : 0.f;
}

float CPiuArena::Get_ClipSecToFrame(const string& strClip, uint32 iFrame) const
{
	const std::optional<float> optMs = m_pClips ? m_pClips->Get_MsToFrame(strClip, iFrame) : std::nullopt;
	return optMs ? *optMs * 0.001f : 0.f;		/* 그 그림이 없으면 클립 시작에 맞춤 */
}

bool CPiuArena::Is_BossUntargetable() const
{
	/* 패턴 look 의 untargetable 클립 동안만 (예 : 땅에 숨은 동안). 모습을 드러낸 뒤에는 맞음 */
	const Shared::BOSS_PATTERN_LOOK* pLook = Get_PatternLook();
	return nullptr != pLook && std::find(pLook->vecUntargetableClips.begin(), pLook->vecUntargetableClips.end(), m_strBossClip) != pLook->vecUntargetableClips.end();
}

void CPiuArena::Spawn_Effect(const string& strEffectId, const Shared::VEC2& vPos, float fHeight)
{
	Spawn_EffectTree(strEffectId, vPos, fHeight, Float2(0.f, 0.f), 1.f, false, 0, EFFECT_ARGS{});
}

void CPiuArena::Spawn_EffectTree(const string& strEffectId, const Shared::VEC2& vPos, float fHeight, const Float2& vOffset, float fScale, bool isParentFlip, uint32 iDepth,
	const EFFECT_ARGS& tArgs)
{
	if (strEffectId.empty() || iDepth > EFFECT_TREE_DEPTH) return;
	const auto iter = m_umapEffects.find(strEffectId);
	if (iter == m_umapEffects.end()) return;		/* 그림이 없으면 조용히 건너뜀 (Ready_PiuVisual 에서 이미 알림) */
	const EFFECT_KIND&			tKind	= iter->second;
	const Shared::EFFECT_DESC&	tDesc	= *tKind.pDesc;
	const bool					isFlip	= isParentFlip || (tDesc.isFlipWithBoss && m_isBossFacingLeft);

	if (tKind.iFrameCnt > 0)
		m_vecEffects.push_back(EFFECT_VIEW{ &tKind, vPos, fHeight, 0.f, isFlip, vOffset, fScale, iDepth, tArgs });
	else if (!tDesc.strNextId.empty())
		Spawn_EffectTree(tDesc.strNextId, vPos, fHeight, vOffset, fScale, isFlip, iDepth + 1, tArgs);	/* 그릴 게 없으면 바로 다음 */

	/* 조각 : 오프셋은 부모 크기를 따르고, 부모가 뒤집혔으면 좌우가 바뀜 */
	for (const Shared::EFFECT_PART& tPart : tDesc.vecParts)
	{
		const Float2	vPartOffset	= Float2(vOffset.x + (isFlip ? -tPart.vOffset.fX : tPart.vOffset.fX) * fScale, vOffset.y + tPart.vOffset.fY * fScale);
		const float		fPartScale	= fScale * tPart.fScale;
		if (0 == tPart.iDelayMs)
			Spawn_EffectTree(tPart.strEffectId, vPos, fHeight, vPartOffset, fPartScale, isFlip, iDepth + 1, tArgs);
		else
			m_vecPendingEffects.push_back(EFFECT_PENDING{ tPart.strEffectId, vPos, fHeight, vPartOffset, fPartScale, isFlip, tPart.iDelayMs * 0.001f, iDepth + 1, tArgs });
	}
}

void CPiuArena::Update_Effects(float DT)
{
	/* 꺼지며 거꾸로 재생하는 것은 시간이 줄어듦 */
	for (EFFECT_VIEW& tEffect : m_vecEffects)
		tEffect.fAge += tEffect.isReversing ? -DT : DT;

	/* 끝난 것 지우고, 이어 틀 것(next)을 같은 자리에서. 지우는 중에 넣지 않게 모아 둠 */
	/* 반복(loop)·멈춰 남음(hold)은 시간으로 끝나지 않음 : 지우는 쪽(Stop_Effects)이 따로 있음 */
	vector<EFFECT_VIEW> vecFinished;
	std::erase_if(m_vecEffects, [&vecFinished](const EFFECT_VIEW& tEffect)
	{
		const Shared::EFFECT_DESC& tDesc = *tEffect.pKind->pDesc;
		if (tEffect.isReversing)			return tEffect.fAge <= 0.f;
		if (tDesc.isLoop || tDesc.isHold)	return false;
		const bool isEnd = tEffect.fAge * tDesc.fFps >= static_cast<float>(tEffect.pKind->iFrameCnt);
		if (isEnd && !tDesc.strNextId.empty())
			vecFinished.push_back(tEffect);
		return isEnd;
	});
	for (const EFFECT_VIEW& tEffect : vecFinished)
		Spawn_EffectTree(tEffect.pKind->pDesc->strNextId, tEffect.vPos, tEffect.fHeight, tEffect.vOffset, tEffect.fScale, tEffect.isFlip, tEffect.iDepth + 1, tEffect.tArgs);

	/* 늦게 틀 조각 */
	vector<EFFECT_PENDING> vecReady;
	std::erase_if(m_vecPendingEffects, [DT, &vecReady](EFFECT_PENDING& tPending)
	{
		tPending.fDelayLeft -= DT;
		if (tPending.fDelayLeft > 0.f) return false;
		vecReady.push_back(tPending);
		return true;
	});
	for (const EFFECT_PENDING& tPending : vecReady)
		Spawn_EffectTree(tPending.strEffectId, tPending.vPos, tPending.fHeight, tPending.vOffset, tPending.fScale, tPending.isFlip, tPending.iDepth, tPending.tArgs);
}

void CPiuArena::Set_EffectPose(uint64_t iKey, const Shared::VEC2& vPos, float fHeight, float fRotRad, float fLength, float fAlpha)
{
	if (0 == iKey) return;
	for (EFFECT_VIEW& tEffect : m_vecEffects)
	{
		if (tEffect.tArgs.iKey != iKey) continue;
		tEffect.vPos			= vPos;
		tEffect.fHeight			= fHeight;
		tEffect.tArgs.fRotRad	= fRotRad;
		tEffect.tArgs.fLength	= fLength;
		tEffect.fAlpha			= fAlpha;
	}
	for (EFFECT_PENDING& tPending : m_vecPendingEffects)
	{
		if (tPending.tArgs.iKey != iKey) continue;
		tPending.vPos			= vPos;
		tPending.fHeight		= fHeight;
		tPending.tArgs.fRotRad	= fRotRad;
		tPending.tArgs.fLength	= fLength;
	}
}

void CPiuArena::Stop_Effects(uint64_t iKey)
{
	if (0 == iKey) return;
	std::erase_if(m_vecPendingEffects, [iKey](const EFFECT_PENDING& tPending) { return tPending.tArgs.iKey == iKey; });

	/* 꺼질 때 : Reverse 는 지금 프레임에서 거꾸로 재생하고 사라짐, Cut 은 바로. stopEffect 는 같은 자리·각도·길이로 한 번 */
	vector<EFFECT_VIEW> vecStopped;
	for (EFFECT_VIEW& tEffect : m_vecEffects)
	{
		if (tEffect.tArgs.iKey != iKey) continue;
		const EFFECT_KIND& tKind = *tEffect.pKind;
		if (!tKind.pDesc->strStopId.empty())
			vecStopped.push_back(tEffect);
		if (tKind.pDesc->eStop == Shared::EFFECT_STOP::Reverse && tKind.iFrameCnt > 0)
		{
			const uint32 iFrame		= (std::min)(Get_EffectFrame(tKind, tEffect.fAge), tKind.iFrameCnt - 1);
			tEffect.fAge			= (iFrame + 0.999f) / tKind.pDesc->fFps;
			tEffect.isReversing		= true;
			tEffect.tArgs.iKey		= 0;		/* 더는 키로 옮기거나 끄지 않음 */
		}
	}
	std::erase_if(m_vecEffects, [iKey](const EFFECT_VIEW& tEffect) { return tEffect.tArgs.iKey == iKey; });

	for (const EFFECT_VIEW& tEffect : vecStopped)
		Spawn_EffectTree(tEffect.pKind->pDesc->strStopId, tEffect.vPos, tEffect.fHeight, tEffect.vOffset, tEffect.fScale, tEffect.isFlip, tEffect.iDepth + 1,
			EFFECT_ARGS{ 0, tEffect.tArgs.fRotRad, tEffect.tArgs.fLength });
}

uint32 CPiuArena::Get_EffectFrame(const EFFECT_KIND& tKind, float fAge) const
{
	const uint32 iFrame = static_cast<uint32>((std::max)(0.f, fAge) * tKind.pDesc->fFps);
	if (tKind.iFrameCnt == 0)	return iFrame;
	if (tKind.pDesc->isLoop)	return iFrame % tKind.iFrameCnt;
	if (tKind.pDesc->isHold)	return (std::min)(iFrame, tKind.iFrameCnt - 1);		/* 마지막 프레임에 멈춰 남음 */
	return iFrame;
}

HRESULT CPiuArena::Draw_Effect(const EFFECT_VIEW& tEffect, const Float2& vEnginePos, float fZ, float fAlpha, float fRotRad)
{
	const EFFECT_KIND&	tKind	= *tEffect.pKind;
	const uint32		iFrame	= Get_EffectFrame(tKind, tEffect.fAge);
	const float			fScale	= tKind.pDesc->fScale * tEffect.fScale;
	const Float2		vPos	= Float2(vEnginePos.x + tEffect.vOffset.x, vEnginePos.y + tEffect.vOffset.y);
	const float			fRot	= fRotRad + tEffect.tArgs.fRotRad;
	/* 길이를 받았으면 그림 가로 길이를 그 길이로 (줄기). 피벗에서 늘어나므로 Left 피벗과 같이 씀 */
	const float			fStretch = (tEffect.tArgs.fLength > 0.f && tKind.fSpanLength > 0.f) ? tEffect.tArgs.fLength / (tKind.fSpanLength * fScale) : 1.f;
	const float			fA		= fAlpha * tEffect.fAlpha;
	if (fA <= 0.f) return S_OK;
	/* 일반·더하기 그림의 프레임 수가 다를 수 있음 (tentacle_loop : 일반 1장 + 더하기 16장). 이펙트 프레임 수는 긴 쪽이라
	   짧은 그림에 없는 프레임을 그대로 넘기면 그 그림이 빠져 깜빡임 : 짧은 쪽은 반복이면 자기 길이로 돌고, 아니면 끝 프레임에 멈춤 */
	auto Frame_Of = [&](const SPRITE_SET& tSet) -> uint32
	{
		const uint32 iCnt = tSet.pSheet ? tSet.pSheet->Get_FrameCnt() : 0;
		if (0 == iCnt || iFrame < iCnt) return iFrame;
		return tKind.pDesc->isLoop ? iFrame % iCnt : iCnt - 1;
	};
	if (FAILED(Draw_Sprite(tKind.tNormal, Frame_Of(tKind.tNormal), vPos, fZ, tEffect.isFlip, fA, "Sprite", fScale, fRot, fStretch)))			return E_FAIL;
	return Draw_Sprite(tKind.tAdd, Frame_Of(tKind.tAdd), vPos, fZ - 0.01f, tEffect.isFlip, fA, "Sprite", fScale, fRot, fStretch);
}

const CPiuArena::EFFECT_KIND* CPiuArena::Find_ProjectileEffect(const HAZARD_VIEW& tView) const
{
	const std::string& strId = tView.pHazard->tData.strProjectileEffectId;
	if (strId.empty()) return nullptr;
	const auto iter = m_umapEffects.find(strId);
	return iter != m_umapEffects.end() ? &iter->second : nullptr;
}

HRESULT CPiuArena::Ready_Background()
{
	/* 맵 툴이 맵 파일 옆에 저장한 배경 정보 (<이름>.map.editor.json). 그림 경로는 이 파일이 있는 폴더 기준, 위치는 방 좌표 */
	/* 원작 그림이라 커밋하지 않음 : 없으면 배경 없이(검은 바탕) 진행 */
	const std::filesystem::path	tEditorPath		= std::filesystem::path(m_optBundle->MapPath).replace_extension(".editor.json");

	std::ifstream tEditorFile(tEditorPath);
	if (!tEditorFile.is_open())
	{
		OutputDebugStringA("CPiuArena::Ready_Background, 배경 정보 없음 (Data/Map/Piu.map.editor.json)\n");
		return S_OK;
	}

	std::filesystem::path tImagePath;
	try
	{
		const nlohmann::json tRoot		= nlohmann::json::parse(tEditorFile);
		const nlohmann::json& tBack		= tRoot.at("background");
		tImagePath						= tEditorPath.parent_path() / std::filesystem::path(tBack.at("image").get<std::string>());
		m_vBackgroundPos				= Shared::VEC2{ tBack.at("x").get<float>(), tBack.at("y").get<float>() };
	}
	catch (const std::exception& e)
	{
		OutputDebugStringA((std::string("CPiuArena::Ready_Background Failed, editor json. reason: ") + e.what() + "\n").c_str());
		return S_OK;
	}

	/* 그림 크기 : PNG 머리(IHDR)의 가로·세로 (16바이트부터, 빅 엔디언 4바이트씩) */
	std::ifstream tImageFile(tImagePath, std::ios::binary);
	unsigned char arrHeader[24]{};
	if (!tImageFile.read(reinterpret_cast<char*>(arrHeader), sizeof(arrHeader)) || arrHeader[1] != 'P' || arrHeader[2] != 'N' || arrHeader[3] != 'G')
	{
		OutputDebugStringA(("CPiuArena::Ready_Background, 배경 그림 없음 (원작 리소스, 커밋 안 됨). path: " + tImagePath.string() + "\n").c_str());
		return S_OK;
	}
	auto Read_BE32 = [&](size_t iAt) { return static_cast<float>((arrHeader[iAt] << 24) | (arrHeader[iAt + 1] << 16) | (arrHeader[iAt + 2] << 8) | arrHeader[iAt + 3]); };
	m_vBackgroundSize = Float2(Read_BE32(16), Read_BE32(20));

	/* PNG에 sRGB 표시(sRGB 청크)가 있으면 DirectXTK가 sRGB 텍스처로 만들어, 읽을 때 선형으로 바뀌어 어둡게 나옴 */
	/* (화면 버퍼는 일반 형식이라 다시 밝히지 않음). room.png는 합칠 때 표시가 붙었고, Packer 그림에는 없음 → 표시를 무시하고 픽셀 그대로 */
	if (FAILED(CreateWICTextureFromFileEx(m_pDevice.Get(), tImagePath.wstring().c_str(), 0, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE, 0, 0,
		WIC_LOADER_IGNORE_SRGB, nullptr, m_pBackground.ReleaseAndGetAddressOf())))
		OutputDebugStringA(("CPiuArena::Ready_Background Failed, texture. path: " + tImagePath.string() + "\n").c_str());

	return S_OK;
}

void CPiuArena::Ready_WarnFrame()
{
	/* 툴(CSimulationTool)과 같은 규칙 : 모든 프레임을 합친 그림 영역의 가운데를 원점으로, 영역이 가장 큰 프레임을 바탕으로 (같으면 뒤 프레임) */
	float fMinX = FLT_MAX, fMinY = FLT_MAX, fMaxX = -FLT_MAX, fMaxY = -FLT_MAX;
	float fLargestArea = -1.f;
	for (uint32 i = 0; i < m_pWarnCircle->Get_FrameCnt(); ++i)
	{
		const SPRITE_FRAME* pFrame = m_pWarnCircle->Get_Frame(i);
		if (nullptr == pFrame) continue;

		fMinX = (std::min)(fMinX, pFrame->vOffset.x);
		fMinY = (std::min)(fMinY, pFrame->vOffset.y);
		fMaxX = (std::max)(fMaxX, pFrame->vOffset.x + pFrame->vSize.x);
		fMaxY = (std::max)(fMaxY, pFrame->vOffset.y + pFrame->vSize.y);

		const float fArea = pFrame->vSize.x * pFrame->vSize.y;
		if (fArea >= fLargestArea)
		{
			fLargestArea	= fArea;
			m_iWarnFrame	= i;
		}
	}
	if (fMinX <= fMaxX)
		m_vWarnCenter = Float2((fMinX + fMaxX) * 0.5f, (fMinY + fMaxY) * 0.5f);
}

#pragma region Update

void CPiuArena::Update(float DT)
{
	m_fTime += DT;

	Update_RoomTick();
	Update_LocalPlayer();
	Update_Remotes();
	Process_Events();
	Update_Boss(DT);
	Update_BossClip(DT);
	Update_Effects(DT);
	Update_Hazards(DT);
	Update_Pickups(DT);
	Update_Tether(DT);
	Update_Debuff(DT);
	Update_BossHit();
	Update_Hp(DT);
	Publish_LocalVars(DT);
	Update_Camera();

	if (m_pGameManager->InputManager_GetButtonDown(KEY_TYPE::F11))
		m_isDebugView = !m_isDebugView;

	Super::Update(DT);
}

void CPiuArena::Update_RoomTick()
{
	const uint32_t iTick = m_pGameManager->Net_Get<uint32_t>(Proto::SERVER_OWNER_KEY, Proto::VarName::ROOM_TICK, 0u);
	if (iTick == m_iSeenRoomTick) return;

	/* 틱이 크게 줄었으면 서버 방이 처음부터 다시 시작한 것 (서버 창 R 키) */
	if (iTick + 30 < m_iSeenRoomTick)
		Reset_Room();

	m_iSeenRoomTick		= iTick;
	m_fSeenRoomTickTime	= m_fTime;
}

void CPiuArena::Update_LocalPlayer()
{
	/* 슬롯을 처음 받으면(또는 방이 다시 시작하면) 맵 파일의 그 슬롯 시작 위치(player_0, player_1)로 */
	const uint8_t iSlot = Get_MySlot();
	if (iSlot != Shared::INVALID_SLOT && iSlot != m_iPlacedSlot)
	{
		m_vLastLocalPos = m_optBundle->arrPlayerStart[iSlot];
		Place_LocalPlayer(m_vLastLocalPos);
		m_iPlacedSlot = iSlot;
	}

	/* 막힌 칸(계단, 석상, 격자 밖)으로 못 들어가게. 발밑 한 점으로 봄 */
	/* 막히면 x만 움직인 자리, y만 움직인 자리를 차례로 시도 (벽을 따라 미끄러짐), 둘 다 막히면 제자리 */
	/* ponytail: 점 하나로 봄. 발밑 박스(Move_WithSlide)로 바꾸면 벽에 몸이 반쯤 들어가는 것도 막힘 */
	const Shared::CTileGrid&	tGrid	= m_optBundle->optMap->Grid;
	const Float4				vPos	= m_pLocalPlayer->Get_Component<CTransform>()->Get_State_ToStore(STATE::POSITION);
	const Shared::VEC2			vNow	= RoomView::To_Room(vPos.x, vPos.y);

	Shared::VEC2 vAllowed = vNow;
	if (tGrid.Is_BlockedAt(vNow))
	{
		const Shared::VEC2 vOnlyX{ vNow.fX, m_vLastLocalPos.fY };
		const Shared::VEC2 vOnlyY{ m_vLastLocalPos.fX, vNow.fY };
		if (!tGrid.Is_BlockedAt(vOnlyX))		vAllowed = vOnlyX;
		else if (!tGrid.Is_BlockedAt(vOnlyY))	vAllowed = vOnlyY;
		else									vAllowed = m_vLastLocalPos;
	}
	m_vLastLocalPos = vAllowed;

	/* 깊이에 맞는 z도 여기서 줌 */
	Place_LocalPlayer(vAllowed);
}

void CPiuArena::Update_Remotes()
{
	const vector<uint64_t>& vecPeers = m_pGameManager->Net_Get_Peers();

	/* 나간 접속자 */
	for (auto iter = m_umapRemotes.begin(); iter != m_umapRemotes.end(); )
	{
		if (std::find(vecPeers.begin(), vecPeers.end(), iter->first) == vecPeers.end())
		{
			iter->second->Set_Dead();
			iter = m_umapRemotes.erase(iter);
		}
		else
			++iter;
	}

	/* 새 접속자 : 위치를 한 번 받은 뒤에 만듦 (받기 전엔 그릴 자리가 없음) */
	for (uint64_t iKey : vecPeers)
	{
		if (m_umapRemotes.contains(iKey)) continue;
		if (m_pGameManager->Net_Get<float>(iKey, Proto::VarName::POS_X, NO_VALUE) == NO_VALUE) continue;

		CRemotePlayer::CLONE_DESC tDesc{};
		tDesc.GameObect_Desc_strGameObjectName	= L"RemotePlayer_" + std::to_wstring(iKey);
		tDesc.eCharacterType					= CHARACTER_TYPE::Player;
		tDesc.iOwnerKey							= iKey;

		CGameObject* pObject = m_pGameManager->GameObjectManager_Add_GameObject_ByGlobalProto(CRemotePlayer::PROTO_TAG, L"Layer_RemotePlayer", &tDesc, m_iSceneID);
		if (nullptr == pObject)
		{
			OutputDebugStringA(("CPiuArena::Update_Remotes Failed, clone. key: " + std::to_string(iKey) + "\n").c_str());
			continue;
		}
		m_umapRemotes.emplace(iKey, static_cast<CRemotePlayer*>(pObject));
	}
}

void CPiuArena::Process_Events()
{
	if (m_vecPendingEvents.empty()) return;

	vector<Shared::ROOM_EVENT> vecEvents;
	vecEvents.swap(m_vecPendingEvents);
	for (const Shared::ROOM_EVENT& tEvent : vecEvents)
		On_Event(tEvent);
}

void CPiuArena::On_Event(const Shared::ROOM_EVENT& tEvent)
{
	const uint8_t iMySlot = Get_MySlot();

	if (const auto* pSpawn = std::get_if<Shared::HAZARD_SPAWNED_EVENT>(&tEvent.data))
	{
		const Shared::COMPILED_HAZARD* pHazard = m_optHazardTable->Find(pSpawn->strPresetId);
		if (nullptr == pHazard)
		{
			OutputDebugStringA(("CPiuArena::On_Event Failed, unknown hazard. id: " + pSpawn->strPresetId + "\n").c_str());
			return;
		}
		HAZARD_VIEW tView{};
		tView.iId			= pSpawn->iId;
		tView.pHazard		= pHazard;
		tView.tGeometry		= pSpawn->tGeometry;
		tView.eTrack		= pSpawn->eTrack;
		tView.iTrackSlot	= pSpawn->iTrackSlot;
		tView.vSource		= pSpawn->vSourcePos;
		tView.fSourceHeight	= pSpawn->fSourceHeight;
		tView.iVisibleMask	= pSpawn->iVisibleMask;
		m_vecHazards.push_back(tView);

		/* 생길 때 이펙트 (프리셋 데이터. 예: 찌르기 균열) */
		if (!pHazard->tData.strSpawnEffectId.empty())
			Spawn_Effect(pHazard->tData.strSpawnEffectId, pSpawn->tGeometry.vCenter, 0.f);
	}
	else if (const auto* pCancel = std::get_if<Shared::HAZARD_CANCELLED_EVENT>(&tEvent.data))
	{
		for (HAZARD_VIEW& tView : m_vecHazards)
			if (tView.iId == pCancel->iId)
				tView.isCancelled = true;
	}
	else if (const auto* pPickup = std::get_if<Shared::PICKUP_SPAWNED_EVENT>(&tEvent.data))
	{
		const Shared::COMPILED_PICKUP* pCompiled = m_optPickupTable->Find(pPickup->strPresetId);
		if (nullptr == pCompiled)
		{
			OutputDebugStringA(("CPiuArena::On_Event Failed, unknown pickup. id: " + pPickup->strPresetId + "\n").c_str());
			return;
		}
		PICKUP_VIEW tView{};
		tView.iId			= pPickup->iId;
		tView.pPickup		= pCompiled;
		tView.vPos			= pPickup->vPos;
		tView.iVisibleMask	= pPickup->iVisibleMask;
		/* 출발점 = 내 화면에서 그 플레이어가 지금 서 있는 곳 (D38) */
		const std::optional<PLAYER_VIEW> optSource = Get_SlotView(pPickup->iSourceSlot);
		tView.vFrom			= optSource ? optSource->vPos : pPickup->vPos;
		m_vecPickups.push_back(tView);
		/* 떠 있는 동안의 그림 (visual) : 키로 켜 두고 자리는 Update_Pickups 가 옮김, 사라질 때 끔 (기둥은 거꾸로 들어감) */
		Spawn_EffectTree(pCompiled->tData.strVisualId, pPickup->vPos, pCompiled->tData.fFloatHeight, Float2(0.f, 0.f), 1.f, false, 0, EFFECT_ARGS{ KEY_PICKUP + pPickup->iId });
	}
	else if (const auto* pTaken = std::get_if<Shared::PICKUP_TAKEN_EVENT>(&tEvent.data))
	{
		/* 주운 사람이 나면 효과를 내 HP에 반영 (D38) */
		for (const PICKUP_VIEW& tView : m_vecPickups)
		{
			if (tView.iId != pTaken->iId || pTaken->iSlot != iMySlot) continue;
			if (tView.pPickup->tData.eEffect == Shared::PICKUP_EFFECT::HealPercent && m_fReviveLeft <= 0.f)
				m_varHp = (std::min)(Get_Player().fMaxHp, m_varHp.Get() + Get_Player().fMaxHp * tView.pPickup->tData.fEffectValue / 100.f);
			/* ponytail: Barrier는 데이터만 있음. 효과는 잡기 패턴이 생길 때 */
		}
		for (const PICKUP_VIEW& tView : m_vecPickups)
			if (tView.iId == pTaken->iId)
				Spawn_Effect(tView.pPickup->tData.strEndEffectId, tView.vPos, tView.pPickup->tData.fFloatHeight);
		Stop_Effects(KEY_PICKUP + pTaken->iId);
		std::erase_if(m_vecPickups, [&](const PICKUP_VIEW& tView) { return tView.iId == pTaken->iId; });
	}
	else if (const auto* pExpired = std::get_if<Shared::PICKUP_EXPIRED_EVENT>(&tEvent.data))
	{
		/* 아무도 못 주움 = 보스가 흡수 : 보스에게 포물선으로 날아가고(absorb), 도착하면 사라짐 이펙트. 비행 시간이 0 이면 그 자리에서 */
		for (PICKUP_VIEW& tView : m_vecPickups)
		{
			if (tView.iId != pExpired->iId) continue;
			if (tView.pPickup->tData.iAbsorbFlightMs > 0)
				tView.fAbsorbAge = 0.f;
			else
			{
				Spawn_Effect(tView.pPickup->tData.strEndEffectId, tView.vPos, tView.pPickup->tData.fFloatHeight);
				Stop_Effects(KEY_PICKUP + tView.iId);
			}
		}
		std::erase_if(m_vecPickups, [&](const PICKUP_VIEW& tView) { return tView.iId == pExpired->iId && tView.fAbsorbAge < 0.f; });
	}
	else if (const auto* pDrained = std::get_if<Shared::PLAYER_DRAINED_EVENT>(&tEvent.data))
	{
		if (pDrained->iSlot < m_arrDrainFlash.size())
			m_arrDrainFlash[pDrained->iSlot] = 0.5f;
		/* 흡수로는 죽지 않게 1은 남김 */
		if (pDrained->iSlot == iMySlot && m_fReviveLeft <= 0.f)
			m_varHp = (std::max)(1.f, m_varHp.Get() - Get_Player().fMaxHp * pDrained->fHpPercent / 100.f);
	}
	else if (const auto* pGauge = std::get_if<Shared::GIMMICK_GAUGE_EVENT>(&tEvent.data))
	{
		m_iGauge	= pGauge->iValue;
		m_iGaugeMax	= pGauge->iMax;
	}
	else if (const auto* pDebuff = std::get_if<Shared::PLAYER_DEBUFF_EVENT>(&tEvent.data))
	{
		if (iMySlot == Shared::INVALID_SLOT || 0 == (pDebuff->iSlotMask & (1u << iMySlot))) return;
		m_fDebuffLeft	= pDebuff->iDurationMs / 1000.f;
		m_iMashTotal	= pDebuff->iMashCount;
		m_iMashLeft		= pDebuff->iMashCount;
		m_iMashLastDir	= 0;
		CPlayerState::Set_SpeedRatio(pDebuff->fSlowRatio);
	}
	else if (const auto* pTether = std::get_if<Shared::TETHER_STATE_EVENT>(&tEvent.data))
	{
		Apply_TetherState(*pTether);
	}
	else if (const auto* pJudged = std::get_if<Shared::TETHER_JUDGED_EVENT>(&tEvent.data))
	{
		/* 전멸기 : 화면이 번쩍이고, 쉴드가 없던 내 캐릭터는 즉사 (사망 처리가 없어 쓰러졌다가 다시 일어남) */
		m_fJudgeFlash = 1.f;
		if (iMySlot != Shared::INVALID_SLOT && 0 != (pJudged->iKilledMask & (1u << iMySlot)))
			Apply_Damage(Get_Player().fMaxHp);
	}
	else if (const auto* pTeleport = std::get_if<Shared::BOSS_TELEPORTED_EVENT>(&tEvent.data))
	{
		/* 순간이동은 보간하지 않고 바로 옮김. 나타나는 클립 뒤에 그 패턴의 동작 */
		m_vBossPos		= pTeleport->vPos;
		m_vBossPrevPos	= pTeleport->vPos;		/* 순간이동은 움직임으로 치지 않음 */
		m_vBossVelocity	= {};
		m_isBossShown	= true;
		m_isBossHidden	= false;				/* 순간이동 = 다시 나타남. 이 패턴 보기에 틀 클립이 없어도 숨은 채로 남지 않게 */
		Update_BossFacing(true);				/* 나타남 클립은 반복이 아니라 그 동안 돌아보지 않으므로 지금 정함 */
		/* 맵(격자) 밖으로 순간이동 = 화면 밖에서 등장해 들어오는 동작 (가로지르기) : 나타남 없이 바로 움직임 클립 */
		bool isOffMap = false;
		if (m_optBundle->optMap)
		{
			const Shared::CTileGrid&	tGrid	= m_optBundle->optMap->Grid;
			const Shared::VEC2			vMin	= tGrid.Get_Origin();
			const float					fSize	= tGrid.Get_TileSize();
			isOffMap = pTeleport->vPos.fX < vMin.fX || pTeleport->vPos.fX > vMin.fX + fSize * tGrid.Get_Width()
					|| pTeleport->vPos.fY < vMin.fY || pTeleport->vPos.fY > vMin.fY + fSize * tGrid.Get_Height();
		}
		const Shared::BOSS_PATTERN_LOOK* pLook = Get_PatternLook();
		if (nullptr == pLook)										Play_BossClips({ Get_Look().strAppear, Get_Look().strIdle });
		else if (isOffMap && !pLook->strMoveClip.empty())			Play_BossClips({ pLook->strMoveClip });
		else if (!pLook->vecTeleport.empty())						Play_BossClips(pLook->vecTeleport);
	}
	else if (const auto* pStarted = std::get_if<Shared::PATTERN_STARTED_EVENT>(&tEvent.data))
	{
		/* 패턴 -> 보스 클립 (보스 파일 look). 사라지는 클립부터, 나타남은 BOSS_TELEPORTED */
		m_strBossPattern = pStarted->strPatternID;
		if (const Shared::BOSS_PATTERN_LOOK* pLook = Get_PatternLook())
			Play_BossClips(pLook->vecStart);
	}
	else if (std::holds_alternative<Shared::PATTERN_ENDED_EVENT>(tEvent.data))
	{
		const Shared::BOSS_PATTERN_LOOK* pLook = Get_PatternLook();
		m_strBossPattern.clear();
		Play_BossClips((nullptr != pLook && !pLook->vecEnd.empty()) ? pLook->vecEnd : vector<string>{ Get_Look().strIdle });
	}
	/* 나머지(입장·퇴장, 보스 상태 바뀜)는 서버 변수(boss.state)로 봄 */
}

void CPiuArena::Update_Boss(float DT)
{
	m_iBossState = m_pGameManager->Net_Get<uint32_t>(Proto::SERVER_OWNER_KEY, Proto::VarName::BOSS_STATE, 0xFFu);
	if (m_iBossState == 0xFFu)
	{
		m_isBossShown = false;
		return;
	}

	const Shared::VEC2 vTarget{
		m_pGameManager->Net_Get<float>(Proto::SERVER_OWNER_KEY, Proto::VarName::BOSS_X, 0.f),
		m_pGameManager->Net_Get<float>(Proto::SERVER_OWNER_KEY, Proto::VarName::BOSS_Y, 0.f) };
	const Shared::VEC2 vDiff = vTarget - m_vBossPos;
	if (!m_isBossShown || vDiff.Dot(vDiff) > BOSS_SNAP_DISTANCE * BOSS_SNAP_DISTANCE)
		m_vBossPos = vTarget;
	else
		m_vBossPos += vDiff * (1.f - std::exp(-BOSS_FOLLOW_RATE * DT));
	m_isBossShown = true;

	const float fHp = m_pGameManager->Net_Get<float>(Proto::SERVER_OWNER_KEY, Proto::VarName::BOSS_HP, 1.f);
	if (fHp < m_fBossHp)	m_fBossFlash	= 0.1f;		/* 맞은 순간 번쩍 */
	if (fHp > m_fBossHp)	m_fBossHpTrail	= fHp;		/* 방이 다시 시작함 */
	m_fBossHp		= fHp;
	m_fBossHpTrail	= (std::max)(m_fBossHp, m_fBossHpTrail - DT * 0.3f);
	m_fBossFlash	= (std::max)(0.f, m_fBossFlash - DT);

	/* 큰 상태가 바뀌면 클립 : 처음 나타남 = 첫 등장 클립, 그로기·사망 = 그로기 클립, 전투로 돌아오면 대기 */
	if (m_iBossState != m_iPrevBossState)
	{
		const Shared::BOSS_LOOK& tLook = Get_Look();
		if (m_iPrevBossState == 0xFFu)												Play_BossClips({ tLook.strAppearFirst, tLook.strIdle });
		else if (m_iBossState == static_cast<uint32_t>(Shared::BOSS_STATE::Combat))	Play_BossClips({ tLook.strIdle });
		else																		Play_BossClips({ tLook.strGroggy, tLook.strIdle });

		/* 그로기 : 패턴이 끊긴 것 (PATTERN_ENDED 가 오지 않음) + 보스 몸 이펙트를 켜 둠 */
		if (m_iBossState == static_cast<uint32_t>(Shared::BOSS_STATE::Groggy))
		{
			m_strBossPattern.clear();
			Spawn_EffectTree(tLook.strGroggyEffect, m_vBossPos, 0.f, Float2(0.f, 0.f), 1.f, false, 0, EFFECT_ARGS{ KEY_GROGGY });
		}
		else
			Stop_Effects(KEY_GROGGY);
		m_iPrevBossState = m_iBossState;
	}
	Set_EffectPose(KEY_GROGGY, m_vBossPos, 0.f);

	/* 그리는 위치 기준 속도 (움직임 클립, 바라보는 방향) */
	if (DT > 0.f)
	{
		const Shared::VEC2 vFrameVelocity = (m_vBossPos - m_vBossPrevPos) * (1.f / DT);
		m_vBossVelocity += (vFrameVelocity - m_vBossVelocity) * (1.f - std::exp(-BOSS_VELOCITY_RATE * DT));
	}
	m_vBossPrevPos = m_vBossPos;
}

void CPiuArena::Update_Hazards(float DT)
{
	const std::optional<PLAYER_VIEW>	optMe	= Get_LocalView();
	const uint8_t						iMySlot	= Get_MySlot();

	for (HAZARD_VIEW& tView : m_vecHazards)
	{
		tView.fAge += DT;
		if (tView.isCancelled)
		{
			tView.fCancelAge += DT;
			continue;
		}

		/* 이번 프레임 사이에 지나간 틱을 하나씩 (프레임이 33ms보다 길어도 판정 틱을 놓치지 않게) */
		const int32_t iNowTick = static_cast<int32_t>(tView.fAge / TICK_SEC);
		for (int32_t i = tView.iLastTick + 1; i <= iNowTick; ++i)
		{
			const uint32_t iTick = static_cast<uint32_t>(i);

			/* 추적 (D36) : 대상의 내 화면 위치를 따라가다 iTrackTicks에 고정 */
			if (tView.eTrack != Shared::HAZARD_TRACK::None)
			{
				Shared::VEC2 vTarget = tView.tGeometry.vCenter;
				if (tView.eTrack == Shared::HAZARD_TRACK::Player)
				{
					if (const std::optional<PLAYER_VIEW> optTarget = Get_SlotView(tView.iTrackSlot))
						vTarget = optTarget->vPos;
				}
				else if (m_isBossShown)
					vTarget = m_vBossPos;
				tView.tGeometry.vCenter = Shared::Update_TrackedCenter(*tView.pHazard, tView.tTrackState, iTick, vTarget);
			}

			/* 판정은 내 캐릭터만 (D14). 나에게 안 보이는 장판은 나를 때리지 않음 */
			if (optMe && iMySlot != Shared::INVALID_SLOT && Is_VisibleToMe(tView.iVisibleMask))
			{
				const Shared::HAZARD_TARGET tTarget{ optMe->vPos, Get_Player().fRadius, optMe->fHeight };
				if (Shared::Is_HitByHazard(*tView.pHazard, tView.tGeometry, iTick, tTarget))
					Apply_Damage(tView.pHazard->tData.fDamage);
			}
		}
		tView.iLastTick = (std::max)(tView.iLastTick, iNowTick);

		/* 터지는 순간에 맞춘 보스 클립 : 남은 시간이 앞에 걸리는 시간보다 짧아지면 틀기 */
		if (!tView.isSyncPlayed)
		{
			const Shared::BOSS_PATTERN_LOOK* pLook = Get_PatternLook();
			if (nullptr != pLook && !pLook->strSyncHazard.empty() && tView.pHazard->tData.strId == pLook->strSyncHazard)
			{
				float fLeadSec = Get_ClipSecToFrame(pLook->strSyncClip, pLook->iSyncFrame);
				for (const string& strClip : pLook->vecSyncClips)
				{
					if (strClip == pLook->strSyncClip) break;
					fLeadSec += Get_ClipSec(strClip);
				}
				if (tView.fAge >= tView.pHazard->iWarnTicks * TICK_SEC - fLeadSec)
				{
					tView.isSyncPlayed = true;
					Play_BossClips(pLook->vecSyncClips);
				}
			}
		}

		/* 터지는 순간 (경고 끝 = 충돌 틱) 이펙트 (프리셋 데이터. 예: 마름모 충돌, 가시, 기둥) */
		const std::string& strImpact = tView.pHazard->tData.strImpactEffectId;
		if (!tView.isImpactShown && !strImpact.empty() && tView.fAge >= tView.pHazard->iWarnTicks * TICK_SEC)
		{
			tView.isImpactShown = true;
			Spawn_Effect(strImpact, tView.tGeometry.vCenter, 0.f);
		}
	}

	std::erase_if(m_vecHazards, [](const HAZARD_VIEW& tView)
	{
		if (tView.isCancelled)
			return tView.fCancelAge > FADE_SEC;
		const float fEndSec = (tView.pHazard->iWarnTicks + tView.pHazard->iActiveTicks) * TICK_SEC;
		return tView.fAge > fEndSec + FADE_SEC;
	});
}

void CPiuArena::Update_Pickups(float DT)
{
	const std::optional<PLAYER_VIEW>	optMe	= Get_LocalView();
	const uint8_t						iMySlot	= Get_MySlot();

	for (PICKUP_VIEW& tView : m_vecPickups)
	{
		tView.fAge += DT;
		if (tView.fAbsorbAge >= 0.f)
		{
			tView.fAbsorbAge += DT;		/* 보스에게 날아가는 중 : 주울 수 없음 */
			continue;
		}

		if (tView.isClaimed || !optMe || iMySlot == Shared::INVALID_SLOT || !Is_VisibleToMe(tView.iVisibleMask)) continue;
		if (tView.fAge < tView.pPickup->tData.iSpawnFlightMs * 0.001f) continue;		/* 날아가는 동안은 못 주움 */
		if (m_fReviveLeft > 0.f) continue;

		/* 감지는 내 위치로, 확정은 서버 (D37) : 신청 ID와 그때의 방 틱을 변수로 보냄 */
		if (Shared::Is_TouchingPickup(*tView.pPickup, tView.vPos, optMe->vPos, Get_Player().fRadius))
		{
			tView.isClaimed		= true;
			m_varInputTick		= Get_EstimatedRoomTick();
			m_varPickupClaim	= tView.iId;
		}
	}

	/* 보스에게 도착한 구슬 : 보스 몸에서 사라짐 이펙트 */
	for (const PICKUP_VIEW& tView : m_vecPickups)
		if (tView.fAbsorbAge >= tView.pPickup->tData.iAbsorbFlightMs * 0.001f && tView.fAbsorbAge >= 0.f)
			Spawn_Effect(tView.pPickup->tData.strEndEffectId, m_vBossPos, tView.pPickup->tData.fAbsorbToHeight);

	/* 떠 있는 그림(visual)을 지금 자리로. 내게 안 보이는 물체는 투명 */
	for (const PICKUP_VIEW& tView : m_vecPickups)
	{
		Shared::VEC2	vFloor{};
		float			fHeight{ 0.f }, fAlpha{ 1.f };
		Get_PickupPose(tView, vFloor, fHeight, fAlpha);
		Set_EffectPose(KEY_PICKUP + tView.iId, vFloor, fHeight, 0.f, 0.f, Is_VisibleToMe(tView.iVisibleMask) ? fAlpha : 0.f);
	}

	/* 도착한 것, 서버 확정(TAKEN, EXPIRED)이 끝내 오지 않은 물체 정리 */
	vector<uint32_t> vecGone;
	std::erase_if(m_vecPickups, [&vecGone](const PICKUP_VIEW& tView)
	{
		bool isGone = false;
		if (tView.fAbsorbAge >= 0.f)
			isGone = tView.fAbsorbAge >= tView.pPickup->tData.iAbsorbFlightMs * 0.001f;
		else
		{
			const float fLifeSec = tView.pPickup->iLifeTicks * TICK_SEC;
			isGone = fLifeSec > 0.f && tView.fAge > fLifeSec + PICKUP_KEEP_SEC;
		}
		if (isGone)
			vecGone.push_back(tView.iId);
		return isGone;
	});
	for (uint32_t iId : vecGone)
		Stop_Effects(KEY_PICKUP + iId);
}

void CPiuArena::Get_PickupPose(const PICKUP_VIEW& tView, Shared::VEC2& vOutFloor, float& fOutHeight, float& fOutAlpha) const
{
	/* 위치 : 몸에서 떨어질 자리로 포물선 (spawn flight) → 떠 있음 → 못 주우면 보스에게 포물선 (absorb) */
	const Shared::PICKUP_PRESET& tData = tView.pPickup->tData;
	vOutFloor	= tView.vPos;
	fOutHeight	= tData.fFloatHeight + (tData.fFloatHeight > 0.f ? std::sin(m_fTime * 4.f) * 4.f : 0.f);	/* 바닥에 선 물체(기둥)는 흔들지 않음 */
	const float fSpawnSec = tData.iSpawnFlightMs * 0.001f;
	if (tView.fAbsorbAge >= 0.f)
	{
		const float fT = std::clamp(tView.fAbsorbAge / (std::max)(0.001f, tData.iAbsorbFlightMs * 0.001f), 0.f, 1.f);
		vOutFloor	= tView.vPos + (m_vBossPos - tView.vPos) * fT;
		fOutHeight	= tData.fFloatHeight + (tData.fAbsorbToHeight - tData.fFloatHeight) * fT + tData.fAbsorbArc * 4.f * fT * (1.f - fT);
	}
	else if (tView.fAge < fSpawnSec)
	{
		const float fT = tView.fAge / fSpawnSec;
		vOutFloor	= tView.vFrom + (tView.vPos - tView.vFrom) * fT;
		fOutHeight	= tData.fSpawnFromHeight + (tData.fFloatHeight - tData.fSpawnFromHeight) * fT + tData.fSpawnArc * 4.f * fT * (1.f - fT);
	}

	/* 수명 마지막 1초는 깜빡임 */
	fOutAlpha = 1.f;
	const float fLifeSec = tView.pPickup->iLifeTicks * TICK_SEC;
	if (fLifeSec > 0.f && tView.fAge > fLifeSec - 1.f && tView.fAbsorbAge < 0.f)
		fOutAlpha = std::sin(m_fTime * 25.f) > 0.f ? 1.f : 0.35f;
}

void CPiuArena::Apply_TetherState(const Shared::TETHER_STATE_EVENT& tState)
{
	if (!m_optBundle->tBossFile.optTetherTrial) return;
	const Shared::TETHER_TRIAL_DATA& tData = *m_optBundle->tBossFile.optTetherTrial;

	/* 보스 줄기 : 원점(보스 몸)에서 각도대로 뻗음. 바닥 점은 보스 발밑(시작할 때 자리)이라 플레이어가 앞에 그려짐 */
	const uint8_t		iNewLines	= tState.isActive ? tState.iLineMask : 0;
	const Shared::VEC2	vBossFloor	{ tState.vOrigin.fX - tData.vOrigin.fX, tState.vOrigin.fY + tData.vOrigin.fY };
	for (size_t i = 0; i < tData.vecLines.size(); ++i)
	{
		const uint8_t iBit = static_cast<uint8_t>(1u << i);
		if ((iNewLines & iBit) && !(m_iLineFxMask & iBit))
			Spawn_EffectTree(tData.strLineEffect, vBossFloor, tData.vOrigin.fY, Float2(tData.vOrigin.fX, 0.f), 1.f, false, 0,
				EFFECT_ARGS{ KEY_LINE + i, XMConvertToRadians(tData.vecLines[i].fAngleDeg), tData.vecLines[i].fLength });
		else if (!(iNewLines & iBit) && (m_iLineFxMask & iBit))
			Stop_Effects(KEY_LINE + i);		/* 끊김 : stopEffect (빨려 들어감) */
	}
	m_iLineFxMask = iNewLines;

	/* 플레이어 줄기·쉴드 : 켜고 끄기만. 자리는 Update_Tether */
	const uint8_t iOldTether	= m_tTether.isActive ? m_tTether.iTetherMask : 0;
	const uint8_t iNewTether	= tState.isActive ? tState.iTetherMask : 0;
	const uint8_t iOldShield	= m_tTether.isActive ? m_tTether.iShieldMask : 0;
	const uint8_t iNewShield	= tState.isActive ? tState.iShieldMask : 0;
	for (uint8_t iSlot = 0; iSlot < Shared::MAX_PLAYERS; ++iSlot)
	{
		const uint8_t iBit = static_cast<uint8_t>(1u << iSlot);
		if ((iNewTether & iBit) && !(iOldTether & iBit))
			Spawn_EffectTree(tData.strTetherEffect, Shared::VEC2{}, 0.f, Float2(0.f, 0.f), 1.f, false, 0, EFFECT_ARGS{ KEY_TETHER + iSlot });
		else if (!(iNewTether & iBit) && (iOldTether & iBit))
			Stop_Effects(KEY_TETHER + iSlot);
		if ((iNewShield & iBit) && !(iOldShield & iBit))
			Spawn_EffectTree(tData.strShieldEffect, Shared::VEC2{}, 0.f, Float2(0.f, 0.f), 1.f, false, 0, EFFECT_ARGS{ KEY_SHIELD + iSlot });
		else if (!(iNewShield & iBit) && (iOldShield & iBit))
			Stop_Effects(KEY_SHIELD + iSlot);
	}
	m_tTether = tState;
	Update_Tether(0.f);		/* 켠 것을 바로 제자리로 (첫 프레임이 원점에 그려지지 않게) */
}

void CPiuArena::Update_Tether(float DT)
{
	m_fJudgeFlash = (std::max)(0.f, m_fJudgeFlash - DT / JUDGE_FLASH_SEC);
	if (!m_tTether.isActive || !m_optBundle->tBossFile.optTetherTrial) return;
	const Shared::TETHER_TRIAL_DATA& tData = *m_optBundle->tBossFile.optTetherTrial;

	for (uint8_t iSlot = 0; iSlot < Shared::MAX_PLAYERS; ++iSlot)
	{
		Shared::VEC2 vPoint{}, vFloor{};
		if (!Get_SlotScreenPoint(iSlot, vPoint, vFloor)) continue;
		const uint8_t iBit = static_cast<uint8_t>(1u << iSlot);

		/* 고정점에서 플레이어(몸통 아래 끝 = 발밑 + 높이)까지 늘림. 바닥 점은 플레이어 깊이 (앞뒤를 플레이어와 맞춤) */
		if ((m_tTether.iTetherMask & iBit) && m_tTether.iAnchor < tData.vecAnchors.size())
		{
			const Shared::VEC2	vAnchor	= tData.vecAnchors[m_tTether.iAnchor];
			const Shared::VEC2	vDiff	= vPoint - vAnchor;
			const float			fLength	= std::sqrt(vDiff.Dot(vDiff));
			Set_EffectPose(KEY_TETHER + iSlot, Shared::VEC2{ vAnchor.fX, vFloor.fY }, vFloor.fY - vAnchor.fY, std::atan2(-vDiff.fY, vDiff.fX), fLength);
		}
		if (m_tTether.iShieldMask & iBit)
			Set_EffectPose(KEY_SHIELD + iSlot, vFloor, vFloor.fY - vPoint.fY);
	}
}

bool CPiuArena::Get_SlotScreenPoint(uint8_t iSlot, Shared::VEC2& vOutPoint, Shared::VEC2& vOutFloor) const
{
	const std::optional<PLAYER_VIEW> optView = Get_SlotView(iSlot);
	if (!optView) return false;
	vOutFloor = optView->vPos;
	vOutPoint = Shared::To_ScreenPlane(optView->vPos, optView->fHeight);
	return true;
}

void CPiuArena::Update_Debuff(float DT)
{
	for (float& fFlash : m_arrDrainFlash)
		fFlash = (std::max)(0.f, fFlash - DT);

	if (m_fDebuffLeft <= 0.f) return;

	/* 좌우 연타로 풀기 : ← → 를 번갈아 누를 때마다 한 번 (같은 쪽을 거듭 누르면 세지 않음) */
	if (m_iMashLeft > 0)
	{
		for (const auto& [eKey, iDir] : { std::pair{ KEY_TYPE::LEFT, int8_t{ -1 } }, std::pair{ KEY_TYPE::RIGHT, int8_t{ 1 } } })
		{
			if (!m_pGameManager->InputManager_GetButtonDown(eKey) || iDir == m_iMashLastDir) continue;
			m_iMashLastDir = iDir;
			--m_iMashLeft;
			break;
		}
	}

	m_fDebuffLeft -= DT;
	if (m_fDebuffLeft <= 0.f || (m_iMashTotal > 0 && m_iMashLeft == 0))
	{
		m_fDebuffLeft = 0.f;
		CPlayerState::Set_SpeedRatio(1.f);
	}
}

void CPiuArena::Update_BossHit()
{
	/* 내 anim 값이 바뀌었고 평타 상태면 = 한 타가 막 시작됨 (CPlayerState::Play_Clip이 씀) */
	const uint32_t iAnim = m_pGameManager->Net_Get<uint32_t>(Proto::VarName::ANIM, UINT32_MAX);
	if (iAnim == m_iLastMyAnim) return;
	m_iLastMyAnim = iAnim;

	if (iAnim == UINT32_MAX || Proto::VarName::Anim_State(iAnim) != Cast_Uint(CHARACTER_STATE::Attack)) return;
	if (!m_isBossShown || m_iBossState == static_cast<uint32_t>(Shared::BOSS_STATE::Dead)) return;
	if (m_isBossHidden || Is_BossUntargetable()) return;
	if (Get_MySlot() == Shared::INVALID_SLOT) return;

	const std::optional<PLAYER_VIEW> optMe = Get_LocalView();
	const Shared::PLAYER_COMBAT_DATA& tPlayer = Get_Player();
	if (!optMe || optMe->fHeight > tPlayer.fHitMaxHeight) return;

	/* 바라보는 쪽 앞에 있는지 (원본 그림은 오른쪽을 봄. 왼쪽을 보면 RIGHT 축이 -X) */
	const bool	isLeft	= m_pLocalPlayer->Get_Component<CTransform>()->Get_State_ToStore(STATE::RIGHT).x < 0.f;
	const float	fFront	= (m_vBossPos.fX - optMe->vPos.fX) * (isLeft ? -1.f : 1.f);
	if (fFront < -tPlayer.fHitBack || fFront > tPlayer.fHitFront) return;
	if (std::abs(m_vBossPos.fY - optMe->vPos.fY) > tPlayer.fHitDepth) return;

	/* 누적값이라 같은 값이 여러 번 가도 서버는 늘어난 만큼만 반영 (E0) */
	m_varBossDamage += tPlayer.iHitDamage;
}

void CPiuArena::Update_Hp(float DT)
{
	m_fHitFlash = (std::max)(0.f, m_fHitFlash - DT);

	if (m_fReviveLeft <= 0.f) return;
	m_fReviveLeft -= DT;
	if (m_fReviveLeft <= 0.f)
		m_varHp = Get_Player().fMaxHp;
}

void CPiuArena::Publish_LocalVars(float DT)
{
	m_fSendAcc += DT;
	if (m_fSendAcc < SEND_INTERVAL) return;
	m_fSendAcc = 0.f;

	const std::optional<PLAYER_VIEW> optMe = Get_LocalView();
	if (!optMe) return;

	/* 0.5 단위로 : 서 있을 때 작은 떨림으로 계속 보내지 않게 */
	m_varPosX	= std::round(optMe->vPos.fX * 2.f) * 0.5f;
	m_varPosY	= std::round(optMe->vPos.fY * 2.f) * 0.5f;
	m_varPosZ	= std::round(optMe->fHeight);
	m_varFlip	= m_pLocalPlayer->Get_Component<CTransform>()->Get_State_ToStore(STATE::RIGHT).x < 0.f;
}

void CPiuArena::Update_Camera()
{
	/* 카메라는 이 물체를 따라감 (CTitle_Scene::OnEnter). 이 물체의 위치 = 카메라가 볼 곳 */
	/* 배경 그림 밖(검은 곳)이 화면에 나오지 않게 : 그림이 화면보다 크면 그 안에서 내 캐릭터를 따라가고, 작으면 그림 가운데 */
	/* 피우 방 그림은 1344 × 720 이라 세로는 고정, 가로만 조금 따라감 (원작처럼) */
	const Float4 vPlayer = m_pLocalPlayer->Get_Component<CTransform>()->Get_State_ToStore(STATE::POSITION);
	float fX = vPlayer.x;
	float fY = vPlayer.y;

	if (nullptr != m_pBackground)
	{
		const Float2 vLeftBottom	= RoomView::To_Engine(Shared::VEC2{ m_vBackgroundPos.fX, m_vBackgroundPos.fY + m_vBackgroundSize.y });
		const Float2 vRightTop		= RoomView::To_Engine(Shared::VEC2{ m_vBackgroundPos.fX + m_vBackgroundSize.x, m_vBackgroundPos.fY });
		auto Keep_Inside = [](float fValue, float fMin, float fMax, float fHalfScreen)
		{
			return (fMax - fMin) <= fHalfScreen * 2.f ? (fMin + fMax) * 0.5f : std::clamp(fValue, fMin + fHalfScreen, fMax - fHalfScreen);
		};
		fX = Keep_Inside(fX, vLeftBottom.x, vRightTop.x, WINCX * 0.5f);
		fY = Keep_Inside(fY, vLeftBottom.y, vRightTop.y, WINCY * 0.5f);
	}

	Get_Component<CTransform>()->Set_State(STATE::POSITION, XMVectorSet(fX, fY, 0.f, 1.f));
}

void CPiuArena::Reset_Room()
{
	m_vecHazards.clear();
	m_vecPickups.clear();
	m_vecEffects.clear();
	m_vecPendingEffects.clear();
	m_tTether		= {};
	m_iLineFxMask	= 0;
	m_fJudgeFlash	= 0.f;
	m_iGauge		= 0;
	m_fDebuffLeft	= 0.f;
	m_fReviveLeft	= 0.f;
	m_isBossShown	= false;
	m_fBossHp		= 1.f;
	m_fBossHpTrail	= 1.f;
	m_iPlacedSlot	= Shared::INVALID_SLOT;		/* 다음 Update_LocalPlayer가 시작 위치로 옮김 */
	m_varHp			= Get_Player().fMaxHp;
	CPlayerState::Set_SpeedRatio(1.f);
}

void CPiuArena::Apply_Damage(float fDamage)
{
	if (m_fReviveLeft > 0.f) return;

	m_varHp		= (std::max)(0.f, m_varHp.Get() - fDamage);
	m_fHitFlash	= 0.15f;
	if (m_varHp.Get() <= 0.f)
		m_fReviveLeft = Get_Player().fReviveSec;
}

void CPiuArena::Place_LocalPlayer(const Shared::VEC2& vPos)
{
	const Float2 vEngine = RoomView::To_Engine(vPos);
	m_pLocalPlayer->Get_Component<CTransform>()->Set_State(STATE::POSITION, XMVectorSet(vEngine.x, vEngine.y, RoomView::Depth_Z(vPos.fY), 1.f));
}

#pragma endregion

#pragma region Query

uint8_t CPiuArena::Get_MySlot() const
{
	const uint64_t iMyKey = m_pGameManager->Net_Get_MyKey();
	if (iMyKey == 0) return Shared::INVALID_SLOT;

	const uint32_t iSlot = m_pGameManager->Net_Get<uint32_t>(Proto::SERVER_OWNER_KEY, Proto::VarName::Slot_Of(iMyKey), 0xFFu);
	return iSlot < Shared::MAX_PLAYERS ? static_cast<uint8_t>(iSlot) : Shared::INVALID_SLOT;
}

std::optional<CPiuArena::PLAYER_VIEW> CPiuArena::Get_LocalView() const
{
	if (nullptr == m_pLocalPlayer) return std::nullopt;

	const Float4 vPos = m_pLocalPlayer->Get_Component<CTransform>()->Get_State_ToStore(STATE::POSITION);
	return PLAYER_VIEW{ RoomView::To_Room(vPos.x, vPos.y), m_pLocalPlayer->Get_Movement()->Get_Height() };
}

std::optional<CPiuArena::PLAYER_VIEW> CPiuArena::Get_SlotView(uint8_t iSlot) const
{
	if (iSlot >= Shared::MAX_PLAYERS) return std::nullopt;
	if (iSlot == Get_MySlot()) return Get_LocalView();

	for (const auto& [iKey, pRemote] : m_umapRemotes)
	{
		if (!pRemote->Is_Placed()) continue;
		const uint32_t iRemoteSlot = m_pGameManager->Net_Get<uint32_t>(Proto::SERVER_OWNER_KEY, Proto::VarName::Slot_Of(iKey), 0xFFu);
		if (iRemoteSlot == iSlot)
			return PLAYER_VIEW{ pRemote->Get_ShownFloorPos(), pRemote->Get_ShownHeight() };
	}
	return std::nullopt;
}

bool CPiuArena::Is_VisibleToMe(uint8_t iMask) const
{
	/* 슬롯이 없으면(관전, 접속 전) 전부 보여 줌 */
	const uint8_t iMySlot = Get_MySlot();
	return iMySlot == Shared::INVALID_SLOT || 0 != (iMask & (1u << iMySlot));
}

uint32_t CPiuArena::Get_EstimatedRoomTick() const
{
	/* 마지막으로 받은 방 틱 + 그 뒤 지난 시간. 전송 지연만큼 서버보다 늦음 = 내 화면 기준 시각 (D37) */
	return m_iSeenRoomTick + static_cast<uint32_t>((m_fTime - m_fSeenRoomTickTime) / TICK_SEC);
}

#pragma endregion

#pragma region Render

HRESULT CPiuArena::Add_RenderGroup()
{
	/* 두 그룹에 한 번씩 : NONLIGHT(캐릭터와 같은 때) -> BLEND(모든 캐릭터 다음). Render에서 불린 차례로 구분 */
	m_iRenderCall = 0;
	if (FAILED(m_pGameManager->RenderManager_Add_RenderGroup(RENDER_GROUP::NONLIGHT, this)))
		return E_FAIL;
	return m_pGameManager->RenderManager_Add_RenderGroup(RENDER_GROUP::BLEND, this);
}

HRESULT CPiuArena::Render(CCameraObjectBase* pRenderCam)
{
	NULLPTR_RETURN_EFAIL(pRenderCam);

	const Float4x4* pView = m_pGameManager->PipeLine_Get_PipeLineMatrixPtr(pRenderCam->GetName(), D3DTS::VIEW, false);
	const Float4x4* pProj = m_pGameManager->PipeLine_Get_PipeLineMatrixPtr(pRenderCam->GetName(), D3DTS::PROJ, false);
	if (nullptr == pView || nullptr == pProj) return S_OK;

	CShapeDrawer	tDraw(m_pBatch.get());
	const bool		isBlendGroup	= (m_iRenderCall++ % 2) == 1;		/* 엔진은 NONLIGHT 다음에 BLEND를 그림 (CRenderManager::RenderGruop) */
	const HRESULT	hr				= isBlendGroup
		? Render_Translucent(XMLoadFloat4x4(pView), XMLoadFloat4x4(pProj), tDraw)
		: Render_Opaque(XMLoadFloat4x4(pView), XMLoadFloat4x4(pProj), tDraw);

	/* 다음에 그리는 것이 자기 상태를 다시 정하지 않을 때를 대비해 기본값으로 */
	m_pDeviceContext->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);
	m_pDeviceContext->OMSetDepthStencilState(nullptr, 0);
	m_pDeviceContext->RSSetState(nullptr);

	return hr;
}

HRESULT CPiuArena::Render_Opaque(const XMMATRIX& matView, const XMMATRIX& matProj, CShapeDrawer& tDraw)
{
	/* Background, Floor (셰이더) */
	if (FAILED(Render_FloorFx()))
		return E_FAIL;

	/* Floor (색 도형) : 깊이를 쓰지 않음 */
	Begin_Batch(matView, matProj, m_pDepthTestOnly.Get());
	Render_Floor(tDraw);
	tDraw.Flush();
	m_pBatch->End();

	/* 불투명 Object : 보스 본체. 깊이를 써서 캐릭터와 앞뒤를 가림 */
	Begin_Batch(matView, matProj, m_pDepthWrite.Get());
	Render_BossShape(tDraw);
	tDraw.Flush();
	m_pBatch->End();

	return Render_BossBody();
}

HRESULT CPiuArena::Render_Translucent(const XMMATRIX& matView, const XMMATRIX& matProj, CShapeDrawer& tDraw)
{
	/* 반투명 Object : 마름모 몸통·머리 위 HP (색 도형) -> 이펙트·구슬·빛 (셰이더). 깊이 검사로 앞의 캐릭터에 가려짐 */
	Begin_Batch(matView, matProj, m_pDepthWrite.Get());
	Render_Objects(tDraw);
	Render_Debug(tDraw);
	tDraw.Flush();
	m_pBatch->End();

	if (FAILED(Render_ObjectFx()))
		return E_FAIL;

	/* Ui : 화면 픽셀 (가운데 0, 위가 +) */
	Begin_Batch(XMMatrixIdentity(), XMMatrixOrthographicLH(static_cast<float>(WINCX), static_cast<float>(WINCY), 0.f, 1.f), m_pDepthOff.Get());
	Render_Hud(tDraw);
	tDraw.Flush();
	m_pBatch->End();

	return S_OK;
}

void CPiuArena::Begin_Batch(const XMMATRIX& matView, const XMMATRIX& matProj, ID3D11DepthStencilState* pDepthState)
{
	/* 셰이더 패스가 바꿔 둔 상태를 색 도형용으로 다시 정함 */
	m_pDeviceContext->GSSetShader(nullptr, nullptr, 0);
	m_pDeviceContext->OMSetBlendState(m_pBlendAlpha.Get(), nullptr, 0xFFFFFFFF);
	m_pDeviceContext->RSSetState(m_pNoCull.Get());
	m_pDeviceContext->OMSetDepthStencilState(pDepthState, 0);

	m_pEffect->SetWorld(XMMatrixIdentity());
	m_pEffect->SetView(matView);
	m_pEffect->SetProjection(matProj);
	m_pEffect->Apply(m_pDeviceContext.Get());
	m_pDeviceContext->IASetInputLayout(m_pInputLayout.Get());

	m_pBatch->Begin();
}

HRESULT CPiuArena::Draw_Fx(const XMMATRIX& matWorld, const char* pPass, const Float4& vColor, const Float4& vShape, const Float4& vUVRect, ShaderResourceView* pTexture)
{
	/* 셰이더 cbuffer g_FxBuffer와 같은 순서 (float4 세 개) */
	struct FX_BUFFER { Float4 vUVRect; Float4 vColor; Float4 vShape; };
	const FX_BUFFER tBuffer{ vUVRect, vColor, vShape };

	Float4x4 matStore{};
	XMStoreFloat4x4(&matStore, matWorld);

	if (FAILED(m_pFxShader->Set_GPU_Transform(matStore)))								return E_FAIL;
	if (FAILED(m_pFxShader->Set_GPU_ConstantBuffer("g_FxBuffer", &tBuffer, sizeof(tBuffer))))	return E_FAIL;
	if (nullptr != pTexture && FAILED(m_pFxShader->Set_GPU_Texture(pTexture)))			return E_FAIL;
	if (FAILED(m_pFxShader->Apply_Pass(pPass)))											return E_FAIL;
	if (FAILED(m_pFxBuffer->Bind_Resource()))											return E_FAIL;
	return m_pFxBuffer->Draw();
}

HRESULT CPiuArena::Draw_FloorDisc(const Shared::VEC2& vCenter, float fRadius, const char* pPass, const Float4& vColor, const Float4& vShape)
{
	if (fRadius <= 0.f) return S_OK;

	/* 사각형(1 × 1)을 지름만큼 키우고 세로를 k배로 눌러 바닥 타원으로 */
	const Float2 vEngine = RoomView::To_Engine(vCenter);
	const XMMATRIX matWorld = XMMatrixScaling(fRadius * 2.f, fRadius * 2.f * Shared::FLOOR_DEPTH_SCALE, 1.f)
							* XMMatrixTranslation(vEngine.x, vEngine.y, RoomView::FLOOR_Z);
	return Draw_Fx(matWorld, pPass, vColor, vShape);
}

HRESULT CPiuArena::Draw_FloorRing(const Shared::VEC2& vCenter, float fRadius, float fAlpha)
{
	/* 원작 경고 원은 안쪽 채움 원·바깥 원 모두 흰 테두리. 두께는 반지름과 관계없이 일정하게 (정규화 바닥 공간 RING_WIDTH) */
	if (fRadius <= RING_WIDTH || fAlpha <= 0.f) return S_OK;
	const float fInnerRatio	= 1.f - RING_WIDTH / fRadius;
	const float fSoft		= (std::min)(0.3f, 1.f / fRadius);
	return Draw_FloorDisc(vCenter, fRadius, "Disc", Float4(1.f, 1.f, 1.f, 0.9f * fAlpha), Float4(fInnerRatio, fSoft, 0.f, 1.f));
}

HRESULT CPiuArena::Draw_WarnSprite(const Shared::VEC2& vCenter, float fRadius, float fAlpha)
{
	const SPRITE_FRAME* pFrame = m_pWarnCircle ? m_pWarnCircle->Get_Frame(m_iWarnFrame) : nullptr;
	if (nullptr == pFrame || fRadius <= 0.f) return S_OK;

	/* 툴(CSimulationTool::Draw_HazardSprite)과 같은 순서 : 프레임(그림 영역 가운데가 원점) -> 이미 눌린 그림을 폄 */
	/* -> 판정 반지름 / 그림 반지름 -> 세로 k배 -> 중심. 원이라 방향 회전은 없음 */
	const Float4x4	matFrame	= m_pWarnCircle->Get_FrameWorld(*pFrame, Float4x4(1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f), m_vWarnCenter);
	const float		fScale		= fRadius / WARN_TEX_HALF;
	const Float2	vEngine		= RoomView::To_Engine(vCenter);
	const XMMATRIX	matWorld	= XMLoadFloat4x4(&matFrame)
								* XMMatrixScaling(1.f, 1.f / WARN_TEX_DEPTH_SCALE, 1.f)
								* XMMatrixScaling(fScale, fScale, 1.f)
								* XMMatrixScaling(1.f, Shared::FLOOR_DEPTH_SCALE, 1.f)
								* XMMatrixTranslation(vEngine.x, vEngine.y, RoomView::FLOOR_Z);

	return Draw_Fx(matWorld, "Sprite", Float4(1.f, 1.f, 1.f, fAlpha), Float4(0.f, 0.f, 0.f, 1.f), pFrame->vUVRect,
		m_pWarnCircle->Get_Texture()->GetShaderResourceView(pFrame->iSheet));
}

HRESULT CPiuArena::Render_FloorFx()
{
	/* 방 배경 그림 (모든 것 뒤, BACKGROUND_Z) */
	if (nullptr != m_pBackground)
	{
		const Shared::VEC2	vCenter{ m_vBackgroundPos.fX + m_vBackgroundSize.x * 0.5f, m_vBackgroundPos.fY + m_vBackgroundSize.y * 0.5f };
		const Float2		vEngine	= RoomView::To_Engine(vCenter);
		const XMMATRIX		matWorld = XMMatrixScaling(m_vBackgroundSize.x, m_vBackgroundSize.y, 1.f) * XMMatrixTranslation(vEngine.x, vEngine.y, RoomView::BACKGROUND_Z);
		if (FAILED(Draw_Fx(matWorld, "Sprite", Float4(1.f, 1.f, 1.f, 1.f), Float4(0.f, 0.f, 0.f, 1.f), Float4(0.f, 0.f, 1.f, 1.f), m_pBackground.Get())))
			return E_FAIL;
	}

	/* 장판 : 원·고리만 셰이더로 (피우 장판은 전부 원). 사각형·부채꼴은 Render_Floor의 색 도형 */
	for (const HAZARD_VIEW& tView : m_vecHazards)
	{
		if (!Is_VisibleToMe(tView.iVisibleMask)) continue;
		if (Is_WarningHidden(*tView.pHazard)) continue;
		const Shared::HAZARD_SHAPE eShape = tView.tGeometry.eShape;
		if (eShape != Shared::HAZARD_SHAPE::Circle && eShape != Shared::HAZARD_SHAPE::Ring) continue;

		const HAZARD_LOOK tLook = Get_HazardLook(tView);
		if (tLook.fAlpha <= 0.f) continue;
		const Shared::HAZARD_GEOMETRY& tGeo = tLook.tGeometry;

		/* 바탕 : 원작 warning 그림 (흰 테두리 + 어두운 안쪽). 그림이 없으면 계산한 원으로 */
		if (m_pWarnCircle)
		{
			if (FAILED(Draw_WarnSprite(tGeo.vCenter, tGeo.fRadius, tLook.fAlpha)))
				return E_FAIL;
		}
		else if (FAILED(Draw_FloorDisc(tGeo.vCenter, tGeo.fRadius, "Disc", Float4(0.25f, 0.f, 0.02f, 0.35f * tLook.fAlpha), Float4(0.f, 0.02f, 0.9f, 0.6f))))
			return E_FAIL;

		/* 고리는 안쪽 안전지대를 비움 */
		const float fInner = eShape == Shared::HAZARD_SHAPE::Ring ? tGeo.fInnerRadius : 0.f;

		/* 추적 장판 (D36) : 안쪽 원(TRACK_INNER_RATIO)이 다 차면 위치 고정, 바깥 원이 다 차면 충돌. 안쪽 원 테두리를 보여 줌 */
		if (Is_TwoStageFill(*tView.pHazard) && !tLook.isActive && !tView.isCancelled)
		{
			const float fInnerRadius = tGeo.fRadius * TRACK_INNER_RATIO;
			if (FAILED(Draw_FloorDisc(tGeo.vCenter, fInnerRadius, "Disc", Float4(1.f, 1.f, 1.f, 0.8f * tLook.fAlpha), Float4(0.9f, 0.03f, 0.f, 1.f))))
				return E_FAIL;
		}

		/* 채움 : 중심(고리는 안쪽 원)에서 바깥으로 자라는 붉은 원. 가장자리가 밝음 (원작 경고 원) */
		if (!tLook.isActive && !tView.isCancelled && tLook.fFillRadius > fInner)
		{
			const float fRatio = fInner > 0.f ? fInner / tLook.fFillRadius : 0.f;
			if (FAILED(Draw_FloorDisc(tGeo.vCenter, tLook.fFillRadius, "Disc", Float4(0.85f, 0.02f, 0.05f, 0.75f * tLook.fAlpha), Float4(fRatio, 0.04f, 0.35f, 0.45f))))
				return E_FAIL;
			if (FAILED(Draw_FloorRing(tGeo.vCenter, tLook.fFillRadius, tLook.fAlpha)))		/* 안쪽(채움) 원 흰 테두리 */
				return E_FAIL;
		}

		/* 바깥 원 흰 테두리 (경고 동안) */
		if (!tLook.isActive && !tView.isCancelled && FAILED(Draw_FloorRing(tGeo.vCenter, tGeo.fRadius, tLook.fAlpha)))
			return E_FAIL;

		/* 터짐 : 바깥 원까지 밝게 번쩍이고 사라짐 (더하기) */
		if (tLook.fBurst > 0.f)
		{
			const float fRatio = fInner > 0.f ? fInner / tGeo.fRadius : 0.f;
			if (FAILED(Draw_FloorDisc(tGeo.vCenter, tGeo.fRadius * (1.f + 0.08f * (1.f - tLook.fBurst)), "DiscAdd", Float4(1.f, 0.35f, 0.15f, tLook.fBurst), Float4(fRatio, 0.12f, 0.6f, 0.7f))))
				return E_FAIL;
		}
	}

	/* 구슬 시간 원 : 초록 테두리 안에서 초록 원이 중심부터 자라 테두리에 닿으면 사라짐 */
	for (const PICKUP_VIEW& tView : m_vecPickups)
	{
		if (!Is_VisibleToMe(tView.iVisibleMask) || tView.fAbsorbAge >= 0.f) continue;		/* 날아가는 중에는 바닥 원 없음 */
		const float fRadius		= tView.pPickup->tData.fRadius;
		const float fLanded		= (std::min)(1.f, tView.fAge / (std::max)(0.001f, tView.pPickup->tData.iSpawnFlightMs * 0.001f));
		const float fLifeSec	= tView.pPickup->iLifeTicks * TICK_SEC;
		const float fLife		= fLifeSec > 0.f ? std::clamp(tView.fAge / fLifeSec, 0.f, 1.f) : 0.f;

		if (FAILED(Draw_FloorDisc(tView.vPos, fRadius * fLanded, "Disc", Float4(0.35f, 1.f, 0.35f, 0.9f), Float4(0.88f, 0.05f, 0.5f, 1.f))))
			return E_FAIL;
		if (FAILED(Draw_FloorDisc(tView.vPos, fRadius * fLife, "Disc", Float4(0.3f, 0.95f, 0.3f, 0.45f), Float4(0.f, 0.08f, 0.3f, 0.6f))))
			return E_FAIL;
	}

	/* 보스 그림자 */
	if (m_isBossShown && !m_isBossHidden && FAILED(Draw_FloorDisc(m_vBossPos, 75.f, "Disc", Float4(0.f, 0.f, 0.f, 0.5f), Float4(0.f, 0.5f, 0.f, 1.f))))
		return E_FAIL;

	/* 바닥 이펙트 (돌진 균열 등) : 바닥에 붙어 캐릭터 아래 */
	for (const EFFECT_VIEW& tEffect : m_vecEffects)
	{
		if (tEffect.pKind->eLayer != RENDER_LAYER::Floor) continue;
		if (FAILED(Draw_Effect(tEffect, RoomView::To_Engine(tEffect.vPos), RoomView::FLOOR_Z, 1.f)))	return E_FAIL;
	}

	/* 발밑 표시 : HP를 빼앗김(빨간 빛), 둔화(보라 고리) */
	for (uint8_t iSlot = 0; iSlot < Shared::MAX_PLAYERS; ++iSlot)
	{
		const std::optional<PLAYER_VIEW> optView = Get_SlotView(iSlot);
		if (!optView) continue;
		if (m_arrDrainFlash[iSlot] > 0.f && FAILED(Draw_FloorDisc(optView->vPos, 50.f, "DiscAdd", Float4(1.f, 0.05f, 0.1f, m_arrDrainFlash[iSlot] * 2.f), Float4(0.f, 0.6f, 0.4f, 0.3f))))
			return E_FAIL;
		if (iSlot == Get_MySlot() && m_fDebuffLeft > 0.f && FAILED(Draw_FloorDisc(optView->vPos, 42.f, "Disc", Float4(0.65f, 0.2f, 1.f, 0.8f), Float4(0.8f, 0.08f, 0.4f, 1.f))))
			return E_FAIL;
	}

	return S_OK;
}

HRESULT CPiuArena::Draw_Sprite(const SPRITE_SET& tSet, uint32 iFrame, const Float2& vEnginePos, float fZ, bool isFlip, float fAlpha, const char* pPass, float fScale, float fRotRad, float fStretch)
{
	const SPRITE_FRAME* pFrame = tSet.pSheet ? tSet.pSheet->Get_Frame(iFrame) : nullptr;
	if (nullptr == pFrame) return S_OK;		/* 빈 프레임 */

	/* 주인(발밑) 행렬 : 좌우 반전은 x 배율 -1 (CCharacter::Move와 같은 방식, 셰이더는 NONCULL) */
	Float4x4 matOwner{};
	XMStoreFloat4x4(&matOwner, XMMatrixScaling((isFlip ? -fScale : fScale) * fStretch, fScale, 1.f) * XMMatrixRotationZ(fRotRad) * XMMatrixTranslation(vEnginePos.x, vEnginePos.y, fZ));
	const Float4x4 matFrame = tSet.pSheet->Get_FrameWorld(*pFrame, matOwner, tSet.vPivot);

	return Draw_Fx(XMLoadFloat4x4(&matFrame), tSet.isAdditive ? "SpriteAdd" : pPass, Float4(1.f, 1.f, 1.f, fAlpha), Float4(0.f, 0.f, 0.f, 1.f),
		pFrame->vUVRect, tSet.pSheet->Get_Texture()->GetShaderResourceView(pFrame->iSheet));
}

HRESULT CPiuArena::Render_BossBody()
{
	if (!m_isBossShown || m_isBossHidden || !Is_BossSpriteReady()) return S_OK;

	const float fAlpha = m_iBossState == static_cast<uint32_t>(Shared::BOSS_STATE::Dead) ? 0.5f : 1.f;
	return Draw_Sprite(m_tBossBody, Get_BossFrame(), Get_BossDrawPos(), RoomView::Depth_Z(m_vBossPos.fY), m_isBossFacingLeft, fAlpha, "SpriteSolid");
}

HRESULT CPiuArena::Render_ObjectFx()
{
	/* 보스가 맞으면 같은 그림을 더하기로 한 번 더 그려 번쩍 (본체는 Render_BossBody) */
	if (m_isBossShown && !m_isBossHidden && Is_BossSpriteReady() && m_fBossFlash > 0.f)
	{
		if (FAILED(Draw_Sprite(m_tBossBody, Get_BossFrame(), Get_BossDrawPos(), RoomView::Depth_Z(m_vBossPos.fY) - 0.01f, m_isBossFacingLeft, 0.6f, "SpriteAdd")))
			return E_FAIL;
	}

	/* 서 있는 이펙트 (일반 레이어 -> 더하기 레이어). 바닥 이펙트는 Render_FloorFx */
	for (const EFFECT_VIEW& tEffect : m_vecEffects)
	{
		if (tEffect.pKind->eLayer != RENDER_LAYER::Object) continue;
		const Float2	vBase	= RoomView::To_Engine(tEffect.vPos);
		if (FAILED(Draw_Effect(tEffect, Float2(vBase.x, vBase.y + tEffect.fHeight), RoomView::Depth_Z(tEffect.vPos.fY) - 0.05f, 1.f)))	return E_FAIL;
	}

	/* 구슬 : 줍기 프리셋의 visual 이펙트가 있으면 그 그림이 위 이펙트로 그려짐 (키로 켜 둠, Update_Pickups 가 옮김) */
	/* 없으면 계산한 구슬 : 빛(더하기) -> 몸통 -> 반짝임. 분홍 = 생명구슬, 금색 = 베리어 */
	for (const PICKUP_VIEW& tView : m_vecPickups)
	{
		if (!Is_VisibleToMe(tView.iVisibleMask)) continue;
		if (m_umapEffects.contains(tView.pPickup->tData.strVisualId)) continue;

		Shared::VEC2	vFloor{};
		float			fHeight{ 0.f }, fAlpha{ 1.f };
		Get_PickupPose(tView, vFloor, fHeight, fAlpha);
		const Float2	vEngine		= RoomView::To_Engine(vFloor);
		const float		fZ			= RoomView::Depth_Z(vFloor.fY) - 0.01f;
		const bool		isBarrier	= tView.pPickup->tData.eEffect == Shared::PICKUP_EFFECT::Barrier;
		const Float4	vGlow		= isBarrier ? Float4(1.f, 0.75f, 0.1f, 0.55f * fAlpha) : Float4(1.f, 0.1f, 0.45f, 0.55f * fAlpha);
		const Float4	vBody		= isBarrier ? Float4(1.f, 0.85f, 0.25f, fAlpha) : Float4(1.f, 0.15f, 0.5f, fAlpha);

		const float		fPulse		= 1.f + 0.06f * std::sin(m_fTime * 6.f);
		auto World = [&](float fRadius, float fX, float fY)
		{
			return XMMatrixScaling(fRadius * 2.f, fRadius * 2.f, 1.f) * XMMatrixTranslation(vEngine.x + fX, vEngine.y + fHeight + fY, fZ);
		};

		if (FAILED(Draw_Fx(World(30.f * fPulse, 0.f, 0.f), "DiscAdd",   vGlow, Float4(0.f, 1.f, 0.f, 1.f))))									return E_FAIL;
		if (FAILED(Draw_Fx(World(14.f * fPulse, 0.f, 0.f), "DiscSolid", vBody, Float4(0.f, 0.25f, 0.45f, 0.85f))))								return E_FAIL;
		if (FAILED(Draw_Fx(World(5.f, -4.f, 4.f), "DiscAdd", Float4(1.f, 0.85f, 0.95f, 0.8f * fAlpha), Float4(0.f, 1.f, 0.f, 1.f))))				return E_FAIL;
	}

	/* 날아오는 투사체 : 프리셋 projectileEffect 그림이 있으면 그것을 날아가는 쪽으로 돌려 반복 재생,
	   없으면 계산한 마름모의 빛 (몸통은 Render_Objects 의 색 도형) */
	for (const HAZARD_VIEW& tView : m_vecHazards)
	{
		Shared::VEC2	vFloor{};
		float			fHeight{ 0.f };
		Float2			vDir{};
		if (!Get_DiamondPose(tView, vFloor, fHeight, vDir)) continue;

		const Float2 vEngine = RoomView::To_Engine(vFloor);
		if (const EFFECT_KIND* pKind = Find_ProjectileEffect(tView))
		{
			/* 그림의 앞쪽(forwardDeg)을 날아가는 쪽(vDir)으로. 반복 이펙트가 아니어도 날아가는 동안은 돌려 틂 */
			const float			fRot	= std::atan2(vDir.y, vDir.x) - XMConvertToRadians(pKind->pDesc->fForwardDeg);
			const float			fAge	= pKind->iFrameCnt > 0 ? std::fmod(tView.fAge, static_cast<float>(pKind->iFrameCnt) / pKind->pDesc->fFps) : 0.f;
			const EFFECT_VIEW	tFly{ pKind, vFloor, fHeight, fAge, false };
			/* 투사체 위치(장판 시간에 맞춰 중심에 닿음) = 그림의 앞쪽 끝. 그림 피벗은 날아가는 반대쪽으로 끝 길이만큼 뒤 */
			const float			fBack	= pKind->fTipLength * pKind->pDesc->fScale;
			if (FAILED(Draw_Effect(tFly, Float2(vEngine.x - vDir.x * fBack, vEngine.y + fHeight - vDir.y * fBack), RoomView::Depth_Z(vFloor.fY) - 0.03f, 1.f, fRot)))
				return E_FAIL;
			continue;
		}
		const XMMATRIX matWorld = XMMatrixScaling(70.f, 70.f, 1.f) * XMMatrixTranslation(vEngine.x, vEngine.y + fHeight, RoomView::Depth_Z(vFloor.fY) - 0.03f);
		if (FAILED(Draw_Fx(matWorld, "DiscAdd", Float4(1.f, 0.1f, 0.4f, 0.5f), Float4(0.f, 1.f, 0.f, 1.f))))
			return E_FAIL;
	}

	return S_OK;
}

CPiuArena::HAZARD_LOOK CPiuArena::Get_HazardLook(const HAZARD_VIEW& tView) const
{
	HAZARD_LOOK tLook{};
	const Shared::COMPILED_HAZARD&	tHazard		= *tView.pHazard;
	const float						fWarnSec	= tHazard.iWarnTicks * TICK_SEC;
	const float						fTrackSec	= tHazard.iTrackTicks * TICK_SEC;
	const float						fEndSec		= (tHazard.iWarnTicks + tHazard.iActiveTicks) * TICK_SEC;

	/* 끝났거나 취소된 장판은 FADE_SEC 동안 흐려짐 */
	tLook.fAlpha = 1.f;
	if (tView.isCancelled)			tLook.fAlpha = 1.f - tView.fCancelAge / FADE_SEC;
	else if (tView.fAge > fEndSec)	tLook.fAlpha = 1.f - (tView.fAge - fEndSec) / FADE_SEC;
	tLook.fAlpha = std::clamp(tLook.fAlpha, 0.f, 1.f);

	/* 추적 중이면 판정 틱 사이에도 대상에 붙어 보이게 지금 위치로 */
	tLook.tGeometry = tView.tGeometry;
	tLook.isTracked = tView.eTrack != Shared::HAZARD_TRACK::None && tHazard.iTrackTicks > 0;
	if (tView.eTrack != Shared::HAZARD_TRACK::None && !tView.tTrackState.vLockedCenter.has_value())
	{
		if (tView.eTrack == Shared::HAZARD_TRACK::Player)
		{
			if (const std::optional<PLAYER_VIEW> optTarget = Get_SlotView(tView.iTrackSlot))
				tLook.tGeometry.vCenter = optTarget->vPos;
		}
		else if (m_isBossShown)
			tLook.tGeometry.vCenter = m_vBossPos;
	}

	tLook.isActive = !tView.isCancelled && tView.fAge >= fWarnSec;

	/* 채움 반지름. 고리는 안쪽 원에서 시작. 추적 장판은 고정까지 안쪽 원, 고정 뒤 바깥 원까지 (Steady 는 두 단계 없이 일정하게) */
	const float fStart	= tLook.tGeometry.eShape == Shared::HAZARD_SHAPE::Ring ? tLook.tGeometry.fInnerRadius : 0.f;
	const float fEnd	= tLook.tGeometry.fRadius;
	if (Is_TwoStageFill(tHazard) && fTrackSec < fWarnSec)
	{
		const float fMid = fEnd * TRACK_INNER_RATIO;
		if (tView.fAge < fTrackSec)
			tLook.fFillRadius = fMid * (tView.fAge / fTrackSec);
		else
			tLook.fFillRadius = fMid + (fEnd - fMid) * std::clamp((tView.fAge - fTrackSec) / (fWarnSec - fTrackSec), 0.f, 1.f);
	}
	else
		tLook.fFillRadius = fStart + (fEnd - fStart) * (fWarnSec > 0.f ? std::clamp(tView.fAge / fWarnSec, 0.f, 1.f) : 1.f);

	/* 터짐 밝기 : 활성 시작 순간 1에서 BURST_SEC 동안 0으로 */
	if (tLook.isActive)
		tLook.fBurst = std::clamp(1.f - (tView.fAge - fWarnSec) / BURST_SEC, 0.f, 1.f) * tLook.fAlpha;

	return tLook;
}

bool CPiuArena::Get_DiamondPose(const HAZARD_VIEW& tView, Shared::VEC2& vOutFloor, float& fOutHeight, Float2& vOutDir) const
{
	/* 출발 높이가 있는 장판만 (P1 원기옥). 판정은 장판이 하고 이건 보여 주기만 */
	if (tView.isCancelled || tView.fSourceHeight <= 0.f || !Is_VisibleToMe(tView.iVisibleMask)) return false;
	const Shared::COMPILED_HAZARD& tHazard = *tView.pHazard;
	const float fTicks = tView.fAge / TICK_SEC;
	if (fTicks > static_cast<float>(tHazard.iWarnTicks)) return false;		/* 충돌 틱에 장판에 닿고 사라짐 */

	/* 지금 중심 : 고정됐으면 고정 위치, 아니면 대상의 지금 위치 */
	Shared::VEC2 vCenter = tView.tGeometry.vCenter;
	if (!tView.tTrackState.vLockedCenter.has_value() && tView.eTrack == Shared::HAZARD_TRACK::Player)
		if (const std::optional<PLAYER_VIEW> optTarget = Get_SlotView(tView.iTrackSlot))
			vCenter = optTarget->vPos;

	/* 틱 단위 위치 두 개 사이를 보간 (30틱이라 그대로 쓰면 끊겨 보임) */
	const uint32_t	iTick	= static_cast<uint32_t>(fTicks);
	const float		fFrac	= fTicks - static_cast<float>(iTick);
	const Shared::PROJECTILE_POSE tA = Shared::Get_ProjectilePose(tHazard, tView.vSource, tView.fSourceHeight, vCenter, iTick);
	const Shared::PROJECTILE_POSE tB = Shared::Get_ProjectilePose(tHazard, tView.vSource, tView.fSourceHeight, vCenter, iTick + 1);
	vOutFloor	= tA.vFloorPos + (tB.vFloorPos - tA.vFloorPos) * fFrac;
	fOutHeight	= tA.fHeight + (tB.fHeight - tA.fHeight) * fFrac;

	/* 화면에서 마름모 끝이 장판 중심(바닥)을 향하게 */
	const Float2	vBase	= RoomView::To_Engine(vOutFloor);
	const Float2	vTarget	= RoomView::To_Engine(vCenter);
	const Float2	vDiff	= Float2(vTarget.x - vBase.x, vTarget.y - (vBase.y + fOutHeight));
	const float		fLength	= std::sqrt(vDiff.x * vDiff.x + vDiff.y * vDiff.y);
	vOutDir = fLength > 0.001f ? Float2(vDiff.x / fLength, vDiff.y / fLength) : Float2(0.f, -1.f);
	return true;
}

void CPiuArena::Render_Floor(CShapeDrawer& tDraw)
{
	/* 셰이더로 그리지 않는 장판 모양 (사각형, 부채꼴). 피우 장판에는 아직 없음 */
	for (const HAZARD_VIEW& tView : m_vecHazards)
	{
		if (!Is_VisibleToMe(tView.iVisibleMask)) continue;
		if (Is_WarningHidden(*tView.pHazard)) continue;
		const Shared::HAZARD_SHAPE eShape = tView.tGeometry.eShape;
		if (eShape == Shared::HAZARD_SHAPE::Circle || eShape == Shared::HAZARD_SHAPE::Ring) continue;

		const HAZARD_LOOK tLook = Get_HazardLook(tView);
		if (tLook.fAlpha <= 0.f) continue;

		Draw_HazardFill(tDraw, tLook.tGeometry, 1.f, Faded(COLOR_WARN_BASE, tLook.fAlpha));
		Draw_HazardLine(tDraw, tLook.tGeometry, 3.f, Faded(COLOR_WARN_LINE, tLook.fAlpha));
		if (tLook.isActive)
			Draw_HazardFill(tDraw, tLook.tGeometry, 1.f, Faded(COLOR_ACTIVE, tLook.fAlpha));
		else if (!tView.isCancelled)
		{
			const float fWarnSec = tView.pHazard->iWarnTicks * TICK_SEC;
			Draw_HazardFill(tDraw, tLook.tGeometry, fWarnSec > 0.f ? tView.fAge / fWarnSec : 1.f, COLOR_WARN_FILL, tView.pHazard->tData.eFill);
		}
	}
}

void CPiuArena::Render_BossShape(CShapeDrawer& tDraw)
{
	/* 보스 (그림이 없을 때만 임시 사각형. 그림은 Render_BossBody) */
	if (m_isBossShown && !m_isBossHidden && !Is_BossSpriteReady())
	{
		const Float2	vFoot	= RoomView::To_Engine(m_vBossPos);
		const float		fZ		= RoomView::Depth_Z(m_vBossPos.fY);
		Float4 vColor = COLOR_BOSS;
		if (m_iBossState == static_cast<uint32_t>(Shared::BOSS_STATE::Dead))		vColor = RGBA(0.3f, 0.3f, 0.3f, 1.f);
		else if (m_iBossState == static_cast<uint32_t>(Shared::BOSS_STATE::Groggy))	vColor = RGBA(0.55f, 0.45f, 0.2f, 1.f);
		if (m_fBossFlash > 0.f)																vColor = RGBA(1.f, 1.f, 1.f, 1.f);

		tDraw.Rect(vFoot.x - 40.f, vFoot.y, vFoot.x + 40.f, vFoot.y + 150.f, fZ, vColor);
		tDraw.Circle(Float2(vFoot.x, vFoot.y + 175.f), 32.f, fZ, vColor);
		tDraw.Circle(Float2(vFoot.x - 11.f, vFoot.y + 180.f), 6.f, fZ - 0.01f, RGBA(1.f, 0.2f, 0.2f, 1.f));
		tDraw.Circle(Float2(vFoot.x + 11.f, vFoot.y + 180.f), 6.f, fZ - 0.01f, RGBA(1.f, 0.2f, 0.2f, 1.f));
	}

}

void CPiuArena::Render_Debug(CShapeDrawer& tDraw)
{
	if (!m_isDebugView || !m_optBundle->optMap) return;

	/* 모든 것 앞 (카메라 쪽 z). 방 좌표 사각형 -> 엔진 좌표 */
	constexpr float	DEBUG_Z		= 1.f;
	constexpr float	LINE		= 1.f;		/* 선 굵기의 절반 (픽셀) */
	auto Room_Rect = [&](float fLeft, float fTop, float fRight, float fBottom, const Float4& vColor)
	{
		const Float2 vLT = RoomView::To_Engine(Shared::VEC2{ fLeft, fTop });
		const Float2 vRB = RoomView::To_Engine(Shared::VEC2{ fRight, fBottom });
		tDraw.Rect(vLT.x, vRB.y, vRB.x, vLT.y, DEBUG_Z, vColor);
	};
	auto Room_Box = [&](float fLeft, float fTop, float fRight, float fBottom, const Float4& vColor)
	{
		Room_Rect(fLeft, fTop - LINE, fRight, fTop + LINE, vColor);
		Room_Rect(fLeft, fBottom - LINE, fRight, fBottom + LINE, vColor);
		Room_Rect(fLeft - LINE, fTop, fLeft + LINE, fBottom, vColor);
		Room_Rect(fRight - LINE, fTop, fRight + LINE, fBottom, vColor);
	};

	/* 타일 : 막힌 칸은 빨간 면, 모든 칸 경계는 옅은 선 */
	const Shared::CTileGrid&	tGrid	= m_optBundle->optMap->Grid;
	const Shared::VEC2			vOrigin	= tGrid.Get_Origin();
	const float					fTile	= tGrid.Get_TileSize();
	const float					fRight	= vOrigin.fX + fTile * tGrid.Get_Width();
	const float					fBottom	= vOrigin.fY + fTile * tGrid.Get_Height();
	for (int32_t y = 0; y < tGrid.Get_Height(); ++y)
		for (int32_t x = 0; x < tGrid.Get_Width(); ++x)
			if (tGrid.Is_Blocked(Shared::CELL_COORD{ x, y }))
				Room_Rect(vOrigin.fX + fTile * x, vOrigin.fY + fTile * y, vOrigin.fX + fTile * (x + 1), vOrigin.fY + fTile * (y + 1), RGBA(1.f, 0.1f, 0.1f, 0.35f));
	const Float4 vGridColor = RGBA(1.f, 1.f, 1.f, 0.18f);
	for (int32_t x = 0; x <= tGrid.Get_Width(); ++x)
		Room_Rect(vOrigin.fX + fTile * x - 0.5f, vOrigin.fY, vOrigin.fX + fTile * x + 0.5f, fBottom, vGridColor);
	for (int32_t y = 0; y <= tGrid.Get_Height(); ++y)
		Room_Rect(vOrigin.fX, vOrigin.fY + fTile * y - 0.5f, fRight, vOrigin.fY + fTile * y + 0.5f, vGridColor);

	/* 장판 판정 모양 (경고 숨김 장판 포함). 노랑 = 경고 중, 빨강 = 판정 중 */
	for (const HAZARD_VIEW& tView : m_vecHazards)
	{
		if (tView.isCancelled) continue;
		const HAZARD_LOOK tLook = Get_HazardLook(tView);
		Draw_HazardLine(tDraw, tLook.tGeometry, 2.f, tLook.isActive ? RGBA(1.f, 0.2f, 0.2f, 1.f) : RGBA(1.f, 0.9f, 0.1f, 0.9f), DEBUG_Z);
	}

	/* 구슬 줍기 범위 */
	for (const PICKUP_VIEW& tView : m_vecPickups)
		tDraw.Floor_Arc(tView.vPos, tView.pPickup->tData.fRadius - 2.f, tView.pPickup->tData.fRadius, 0.f, Shared::PI * 2.f, DEBUG_Z, RGBA(0.3f, 1.f, 0.3f, 1.f));

	/* 플레이어 : 발밑 판정 원 (장판·구슬). 나는 평타가 보스에 닿는 범위도 (Update_BossHit) */
	for (uint8_t iSlot = 0; iSlot < Shared::MAX_PLAYERS; ++iSlot)
		if (const std::optional<PLAYER_VIEW> optView = Get_SlotView(iSlot))
			tDraw.Floor_Arc(optView->vPos, Get_Player().fRadius - 2.f, Get_Player().fRadius, 0.f, Shared::PI * 2.f, DEBUG_Z, RGBA(0.2f, 0.9f, 1.f, 1.f));
	if (const std::optional<PLAYER_VIEW> optMe = Get_LocalView(); optMe && nullptr != m_pLocalPlayer)
	{
		const bool	isLeft	= m_pLocalPlayer->Get_Component<CTransform>()->Get_State_ToStore(STATE::RIGHT).x < 0.f;
		const Shared::PLAYER_COMBAT_DATA& tPlayer = Get_Player();
		const float	fFrom	= isLeft ? optMe->vPos.fX - tPlayer.fHitFront : optMe->vPos.fX - tPlayer.fHitBack;
		const float	fTo		= isLeft ? optMe->vPos.fX + tPlayer.fHitBack : optMe->vPos.fX + tPlayer.fHitFront;
		Room_Box(fFrom, optMe->vPos.fY - tPlayer.fHitDepth, fTo, optMe->vPos.fY + tPlayer.fHitDepth, RGBA(0.2f, 0.9f, 1.f, 0.8f));
	}

	/* 보스 발밑 상자 (서버 이동 충돌과 같은 크기). 숨었거나 맞지 않는 동안은 회색 */
	if (m_isBossShown)
	{
		const Float4 vColor = (m_isBossHidden || Is_BossUntargetable()) ? RGBA(0.6f, 0.6f, 0.6f, 0.8f) : RGBA(1.f, 0.4f, 1.f, 1.f);
		const Shared::VEC2 vHalf = m_optBundle->tBoss.vFootSize * 0.5f;
		Room_Box(m_vBossPos.fX - vHalf.fX, m_vBossPos.fY - vHalf.fY, m_vBossPos.fX + vHalf.fX, m_vBossPos.fY + vHalf.fY, vColor);
	}
}

void CPiuArena::Render_Objects(CShapeDrawer& tDraw)
{
	/* 마름모 투사체 몸통 (P1). 프리셋에 projectileEffect 그림이 없을 때만 : 분홍 결정 + 밝은 속 */
	for (const HAZARD_VIEW& tView : m_vecHazards)
	{
		Shared::VEC2	vFloor{};
		float			fHeight{ 0.f };
		Float2			vDir{};
		if (!Get_DiamondPose(tView, vFloor, fHeight, vDir)) continue;
		if (nullptr != Find_ProjectileEffect(tView)) continue;		/* 그림으로 그림 (Render_ObjectFx) */

		/* 투사체 위치 = 마름모 끝 (Diamond 의 길이 32 만큼 뒤가 가운데) */
		const Float2	vBase	= RoomView::To_Engine(vFloor);
		const Float2	vPos	= Float2(vBase.x - vDir.x * 32.f, vBase.y + fHeight - vDir.y * 32.f);
		const float		fZ		= RoomView::Depth_Z(vFloor.fY) - 0.02f;
		tDraw.Diamond(vPos, vDir, 32.f, 13.f, fZ, RGBA(0.8f, 0.05f, 0.35f, 1.f));
		tDraw.Diamond(vPos, vDir, 18.f, 6.f, fZ - 0.01f, RGBA(1.f, 0.6f, 0.8f, 1.f));
	}

	/* 줄기 끊기 : 남은 보스 줄기의 X. 플레이어 줄기가 X 를 지나는 동안 둘레에 어두운 원 (판정 순간에 닿아 있으면 끊김. 원작 안내) */
	/* 줄기 그림(이펙트 표)이 없으면 색 선으로 */
	if (m_tTether.isActive && m_optBundle->tBossFile.optTetherTrial)
	{
		const Shared::TETHER_TRIAL_DATA&	tData		= *m_optBundle->tBossFile.optTetherTrial;
		const float							fBossFloorY	= m_tTether.vOrigin.fY + tData.vOrigin.fY;
		const float							fZ			= RoomView::Depth_Z(fBossFloorY) - 0.06f;		/* 보스 줄기 그림(-0.05) 앞 */
		const Float2						vOrigin		= RoomView::To_Engine(m_tTether.vOrigin);			/* 화면 평면 점은 높이가 이미 들어 있음 */
		const bool							hasAnchor	= m_tTether.iAnchor < tData.vecAnchors.size();
		auto Line = [&](const Float2& a, const Float2& b, float fWidth, float fLineZ, const Float4& vColor)
		{
			const float fLen = std::sqrt((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y));
			if (fLen <= 0.f) return;
			const Float2 vSide(-(b.y - a.y) / fLen * fWidth * 0.5f, (b.x - a.x) / fLen * fWidth * 0.5f);
			tDraw.Quad(Float2(a.x + vSide.x, a.y + vSide.y), Float2(b.x + vSide.x, b.y + vSide.y), Float2(b.x - vSide.x, b.y - vSide.y), Float2(a.x - vSide.x, a.y - vSide.y), fLineZ, vColor);
		};

		/* 플레이어 줄기 (지금 화면 위치) */
		array<std::optional<Shared::VEC2>, Shared::MAX_PLAYERS> arrPoints{};
		for (uint8_t iSlot = 0; iSlot < Shared::MAX_PLAYERS; ++iSlot)
		{
			Shared::VEC2 vPoint{}, vFloor{};
			if (0 != (m_tTether.iTetherMask & (1u << iSlot)) && Get_SlotScreenPoint(iSlot, vPoint, vFloor))
				arrPoints[iSlot] = vPoint;
			if (arrPoints[iSlot] && hasAnchor && !m_umapEffects.contains(tData.strTetherEffect))
				Line(RoomView::To_Engine(tData.vecAnchors[m_tTether.iAnchor]), RoomView::To_Engine(*arrPoints[iSlot]), 10.f, RoomView::Depth_Z(vFloor.fY) - 0.04f, RGBA(1.f, 0.45f, 0.1f, 0.9f));
		}

		for (size_t i = 0; i < tData.vecLines.size(); ++i)
		{
			if (0 == (m_tTether.iLineMask & (1u << i))) continue;
			const Shared::VEC2	vMark	= Shared::Get_TetherMark(tData, m_tTether.vOrigin, i);
			const Float2		vM		= RoomView::To_Engine(vMark);
			if (!m_umapEffects.contains(tData.strLineEffect))
			{
				const float fLength = tData.vecLines[i].fLength > 0.f ? tData.vecLines[i].fLength : tData.vecLines[i].fMarkDist * 2.f;
				const float fRad	= XMConvertToRadians(tData.vecLines[i].fAngleDeg);
				Line(vOrigin, Float2(vOrigin.x + std::cos(fRad) * fLength, vOrigin.y + std::sin(fRad) * fLength), 14.f, fZ + 0.01f, RGBA(0.75f, 0.05f, 0.3f, 0.9f));
			}

			bool isTouched = false;
			for (uint8_t iSlot = 0; iSlot < Shared::MAX_PLAYERS && hasAnchor; ++iSlot)
				isTouched |= arrPoints[iSlot].has_value() && Shared::Is_TetherTouchingMark(tData.vecAnchors[m_tTether.iAnchor], *arrPoints[iSlot], vMark, tData.fMarkRadius);
			if (isTouched)
				tDraw.Circle(vM, tData.fMarkRadius * (1.1f + 0.05f * std::sin(m_fTime * 12.f)), fZ + 0.005f, RGBA(0.12f, 0.f, 0.05f, 0.75f));

			/* X */
			const float fArm = tData.fMarkRadius * 0.45f;
			const Float4 vColor = isTouched ? RGBA(1.f, 0.9f, 0.95f, 1.f) : RGBA(1.f, 0.55f, 0.8f, 0.95f);
			Line(Float2(vM.x - fArm, vM.y - fArm), Float2(vM.x + fArm, vM.y + fArm), 4.f, fZ, vColor);
			Line(Float2(vM.x - fArm, vM.y + fArm), Float2(vM.x + fArm, vM.y - fArm), 4.f, fZ, vColor);
		}
	}

	/* 머리 위 HP 막대 (나, 원격 플레이어) */
	auto Draw_HeadBar = [&](const PLAYER_VIEW& tView, float fRatio)
	{
		const Float2 vFoot = RoomView::To_Engine(tView.vPos);
		const float fY = vFoot.y + tView.fHeight + HEAD_HEIGHT;
		tDraw.Rect(vFoot.x - 31.f, fY - 1.f, vFoot.x + 31.f, fY + 7.f, 1.f, RGBA(0.f, 0.f, 0.f, 0.7f));
		tDraw.Rect(vFoot.x - 30.f, fY, vFoot.x - 30.f + 60.f * std::clamp(fRatio, 0.f, 1.f), fY + 6.f, 0.9f, RGBA(0.2f, 0.9f, 0.3f, 1.f));
	};
	if (const std::optional<PLAYER_VIEW> optMe = Get_LocalView())
		Draw_HeadBar(*optMe, m_varHp.Get() / Get_Player().fMaxHp);
	for (const auto& [iKey, pRemote] : m_umapRemotes)
	{
		if (!pRemote->Is_Placed()) continue;
		const float fHp = m_pGameManager->Net_Get<float>(iKey, Proto::VarName::HP, Get_Player().fMaxHp);
		Draw_HeadBar(PLAYER_VIEW{ pRemote->Get_ShownFloorPos(), pRemote->Get_ShownHeight() }, fHp / Get_Player().fMaxHp);
	}
}

void CPiuArena::Render_Hud(CShapeDrawer& tDraw)
{
	const float fHalfW = WINCX * 0.5f;
	const float fHalfH = WINCY * 0.5f;

	/* 전멸기 (줄기 끊기 판정) : 화면 전체가 하얗게 번쩍이고 사라짐 */
	if (m_fJudgeFlash > 0.f)
		tDraw.Rect(-fHalfW, -fHalfH, fHalfW, fHalfH, 0.f, RGBA(1.f, 0.97f, 0.95f, 0.85f * m_fJudgeFlash));

	/* 보스 HP (위 가운데) + 기믹 게이지 칸 */
	if (m_isBossShown)
	{
		const float fTop = fHalfH - 24.f;
		tDraw.Rect(-302.f, fTop - 18.f, 302.f, fTop + 2.f, 0.f, RGBA(0.f, 0.f, 0.f, 0.7f));
		tDraw.Rect(-300.f, fTop - 16.f, -300.f + 600.f * m_fBossHpTrail, fTop, 0.f, RGBA(1.f, 0.85f, 0.3f, 1.f));
		tDraw.Rect(-300.f, fTop - 16.f, -300.f + 600.f * m_fBossHp, fTop, 0.f, m_fBossFlash > 0.f ? RGBA(1.f, 1.f, 1.f, 1.f) : RGBA(0.85f, 0.1f, 0.15f, 1.f));

		if (m_iGaugeMax > 0)
		{
			constexpr float CELL = 40.f, GAP = 6.f;
			const float fWidth	= CELL * m_iGaugeMax + GAP * (m_iGaugeMax - 1);
			const float fY		= fTop - 40.f;
			for (uint32_t i = 0; i < m_iGaugeMax; ++i)
			{
				const float fX = -fWidth * 0.5f + (CELL + GAP) * i;
				tDraw.Rect(fX, fY, fX + CELL, fY + 12.f, 0.f, RGBA(0.f, 0.f, 0.f, 0.7f));
				if (i < m_iGauge)
					tDraw.Rect(fX + 2.f, fY + 2.f, fX + CELL - 2.f, fY + 10.f, 0.f, RGBA(0.7f, 0.25f, 1.f, 1.f));
			}
		}
	}

	/* 내 HP (왼쪽 아래). 맞으면 빨갛게, 쓰러져 있으면 회색 */
	{
		const float fLeft = -fHalfW + 30.f, fBottom = -fHalfH + 30.f;
		Float4 vColor = RGBA(0.2f, 0.9f, 0.3f, 1.f);
		if (m_fReviveLeft > 0.f)		vColor = RGBA(0.4f, 0.4f, 0.4f, 1.f);
		else if (m_fHitFlash > 0.f)		vColor = RGBA(1.f, 0.2f, 0.2f, 1.f);
		tDraw.Rect(fLeft - 2.f, fBottom - 2.f, fLeft + 302.f, fBottom + 18.f, 0.f, RGBA(0.f, 0.f, 0.f, 0.7f));
		tDraw.Rect(fLeft, fBottom, fLeft + 300.f * (m_varHp.Get() / Get_Player().fMaxHp), fBottom + 16.f, 0.f, vColor);
	}

	/* 둔화 : 연타 진행(굵은 막대)과 남은 시간(얇은 막대). 아래 가운데 */
	if (m_fDebuffLeft > 0.f)
	{
		const float fBottom = -fHalfH + 90.f;
		const float fMash = m_iMashTotal > 0 ? static_cast<float>(m_iMashTotal - m_iMashLeft) / m_iMashTotal : 0.f;
		tDraw.Rect(-152.f, fBottom - 2.f, 152.f, fBottom + 22.f, 0.f, RGBA(0.f, 0.f, 0.f, 0.7f));
		tDraw.Rect(-150.f, fBottom + 6.f, -150.f + 300.f * fMash, fBottom + 20.f, 0.f, RGBA(0.7f, 0.25f, 1.f, 1.f));
		tDraw.Rect(-150.f, fBottom, -150.f + 300.f * (std::min)(1.f, m_fDebuffLeft / 5.f), fBottom + 4.f, 0.f, RGBA(1.f, 1.f, 1.f, 0.8f));
	}
}

#pragma endregion

CPiuArena* CPiuArena::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
	CPiuArena* pInstance = new CPiuArena(pDevice, pContext);

	if (FAILED(pInstance->Proto_Initialize(nullptr)))
	{
		MSG_BOX("CPiuArena::Create Failed, Proto_Initialize");
		Safe_Release(pInstance);
		return nullptr;
	}

	return pInstance;
}

CGameObject* CPiuArena::Clone(void* pArg)
{
	CPiuArena* pInstance = new CPiuArena(*this);

	if (FAILED(pInstance->Clone_Initialize(pArg)))
	{
		MSG_BOX("CPiuArena::Clone Failed, Clone_Initialize");
		Safe_Release(pInstance);
		return nullptr;
	}

	return pInstance;
}

void CPiuArena::Free()
{
	if (m_isHandlerSet)
	{
		m_pGameManager->Net_Set_PacketHandler(static_cast<uint16_t>(Proto::PKT::Room_Events), nullptr);
		m_isHandlerSet = false;
		CPlayerState::Set_SpeedRatio(1.f);
	}

	/* 원격 플레이어는 GameObjectManager 소유 : 씬이 정리하므로 여기서는 잊기만 함 */
	m_umapRemotes.clear();

	m_pBatch.reset();
	m_pEffect.reset();
	Safe_Release(m_pFxShader);
	Safe_Release(m_pWarnCircle);
	m_pBackground.Reset();
	Safe_Release(m_tBossBody.pSheet);
	for (auto& [wstrKind, tKind] : m_umapEffects)
	{
		Safe_Release(tKind.tNormal.pSheet);
		Safe_Release(tKind.tAdd.pSheet);
	}
	m_umapEffects.clear();
	m_vecEffects.clear();
	m_vecPendingEffects.clear();

	__super::Free();
}
