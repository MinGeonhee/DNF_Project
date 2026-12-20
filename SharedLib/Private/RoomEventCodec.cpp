#include "pch.h"
#include "RoomEventCodec.h"
#include <cstring>

NS_BEGIN(Shared)

namespace
{
	struct WRITER
	{
		std::vector<uint8_t>& vecOut;

		void Bytes(const void* pSrc, size_t iSize) {
			const uint8_t* p = static_cast<const uint8_t*>(pSrc);
			vecOut.insert(vecOut.end(), p, p + iSize);
		}
		void U8(uint8_t v)      { vecOut.push_back(v); }
		void U16(uint16_t v)    { Bytes(&v, sizeof(v)); }
		void U32(uint32_t v)    { Bytes(&v, sizeof(v)); }
		void F32(float v)       { Bytes(&v, sizeof(v)); }
		void Vec2(VEC2 v)       { F32(v.fX); F32(v.fY); }
		void Str(const std::string& str) {
			const uint8_t iLen = static_cast<uint8_t>((std::min)(str.size(), size_t{ 255 }));
			U8(iLen);
			Bytes(str.data(), iLen);
		}
	};

	struct READER
	{
		const uint8_t*  pData{ nullptr };
		size_t          iSize{ 0 };
		size_t          iPos{ 0 };
		bool            isOk{ true };

		bool Bytes(void* pDst, size_t iCount) {
			if (isOk == false || iPos + iCount > iSize) { isOk = false; return false; }
			std::memcpy(pDst, pData + iPos, iCount);
			iPos += iCount;
			return true;
		}
		uint8_t  U8()   { uint8_t v{};  Bytes(&v, sizeof(v)); return v; }
		uint16_t U16()  { uint16_t v{}; Bytes(&v, sizeof(v)); return v; }
		uint32_t U32()  { uint32_t v{}; Bytes(&v, sizeof(v)); return v; }
		float    F32()  { float v{};    Bytes(&v, sizeof(v)); return v; }
		VEC2     Vec2() { VEC2 v{}; v.fX = F32(); v.fY = F32(); return v; }
		std::string Str() {
			const uint8_t iLen = U8();
			std::string str(iLen, '\0');
			if (iLen > 0) Bytes(str.data(), iLen);
			return str;
		}
	};

	void Write_Geometry(WRITER& w, const HAZARD_GEOMETRY& g)
	{
		w.U8(static_cast<uint8_t>(g.eShape));
		w.Vec2(g.vCenter); w.Vec2(g.vAxis);
		w.F32(g.fRadius); w.F32(g.fInnerRadius);
		w.Vec2(g.vHalfSize); w.F32(g.fHalfAngleRad);
	}

	HAZARD_GEOMETRY Read_Geometry(READER& r)
	{
		HAZARD_GEOMETRY g{};
		g.eShape = static_cast<HAZARD_SHAPE>(r.U8());
		g.vCenter = r.Vec2(); g.vAxis = r.Vec2();
		g.fRadius = r.F32(); g.fInnerRadius = r.F32();
		g.vHalfSize = r.Vec2(); g.fHalfAngleRad = r.F32();
		return g;
	}

	// 종류마다 필드 쓰기. 나머지를 받는 함수를 두지 않는다 (이벤트를 추가하면 컴파일 오류)
	struct EVENT_WRITER
	{
		WRITER& w;
		void operator()(const PLAYER_JOINED_EVENT& e) const       { w.U8(e.iSlot); }
		void operator()(const PLAYER_LEFT_EVENT& e) const         { w.U8(e.iSlot); }
		void operator()(const LOG_EVENT& e) const                 { w.Str(e.strText); }
		void operator()(const PATTERN_STARTED_EVENT& e) const     { w.Str(e.strPatternID); }
		void operator()(const PATTERN_ENDED_EVENT& e) const       { w.Str(e.strPatternID); }
		void operator()(const BOSS_STATE_CHANGED_EVENT& e) const  { w.U8(static_cast<uint8_t>(e.ePrev)); w.U8(static_cast<uint8_t>(e.eNext)); }
		void operator()(const BOSS_TELEPORTED_EVENT& e) const     { w.Vec2(e.vPos); }
		void operator()(const HAZARD_SPAWNED_EVENT& e) const {
			w.U32(e.iId); w.Str(e.strPresetId); Write_Geometry(w, e.tGeometry); w.U8(e.iVisibleMask);
			w.U8(static_cast<uint8_t>(e.eTrack)); w.U8(e.iTrackSlot); w.Vec2(e.vSourcePos); w.F32(e.fSourceHeight);
		}
		void operator()(const HAZARD_CANCELLED_EVENT& e) const    { w.U32(e.iId); }
		void operator()(const PICKUP_SPAWNED_EVENT& e) const {
			w.U32(e.iId); w.Str(e.strPresetId); w.Vec2(e.vPos); w.U8(e.iSourceSlot); w.U8(e.iVisibleMask);
		}
		void operator()(const PICKUP_TAKEN_EVENT& e) const        { w.U32(e.iId); w.U8(e.iSlot); }
		void operator()(const PICKUP_EXPIRED_EVENT& e) const      { w.U32(e.iId); }
		void operator()(const PLAYER_DRAINED_EVENT& e) const      { w.U8(e.iSlot); w.F32(e.fHpPercent); }
		void operator()(const GIMMICK_GAUGE_EVENT& e) const       { w.Str(e.strGimmickId); w.U32(e.iValue); w.U32(e.iMax); }
		void operator()(const PLAYER_DEBUFF_EVENT& e) const       { w.U8(e.iSlotMask); w.F32(e.fSlowRatio); w.U32(e.iDurationMs); w.U32(e.iMashCount); }
		void operator()(const TETHER_STATE_EVENT& e) const {
			w.U8(e.isActive ? 1 : 0); w.Vec2(e.vOrigin); w.U8(e.iLineMask); w.U8(e.iAnchor); w.U8(e.iTetherMask); w.U8(e.iShieldMask);
		}
		void operator()(const TETHER_JUDGED_EVENT& e) const       { w.U8(e.iCutMask); w.U8(e.iKilledMask); }
	};

	void Write_Event(WRITER& w, const ROOM_EVENT& tEvent)
	{
		w.U32(tEvent.iTick);
		w.U8(static_cast<uint8_t>(tEvent.data.index()));
		std::visit(EVENT_WRITER{ w }, tEvent.data);
	}

	// 종류 번호 → 이벤트. 번호 순서는 ROOM_EVENT_DATA 선언 순서
	bool Read_Event(READER& r, ROOM_EVENT& tOut)
	{
		tOut.iTick = r.U32();
		const uint8_t iType = r.U8();
		switch (iType)
		{
		case 0:  tOut.data = PLAYER_JOINED_EVENT{ r.U8() }; break;
		case 1:  tOut.data = PLAYER_LEFT_EVENT{ r.U8() }; break;
		case 2:  tOut.data = LOG_EVENT{ r.Str() }; break;
		case 3:  tOut.data = PATTERN_STARTED_EVENT{ r.Str() }; break;
		case 4:  tOut.data = PATTERN_ENDED_EVENT{ r.Str() }; break;
		case 5: {
			BOSS_STATE_CHANGED_EVENT e{};
			e.ePrev = static_cast<BOSS_STATE>(r.U8()); e.eNext = static_cast<BOSS_STATE>(r.U8());
			tOut.data = e;
		} break;
		case 6:  tOut.data = BOSS_TELEPORTED_EVENT{ r.Vec2() }; break;
		case 7: {
			HAZARD_SPAWNED_EVENT e{};
			e.iId = r.U32(); e.strPresetId = r.Str(); e.tGeometry = Read_Geometry(r); e.iVisibleMask = r.U8();
			e.eTrack = static_cast<HAZARD_TRACK>(r.U8()); e.iTrackSlot = r.U8(); e.vSourcePos = r.Vec2(); e.fSourceHeight = r.F32();
			tOut.data = std::move(e);
		} break;
		case 8:  tOut.data = HAZARD_CANCELLED_EVENT{ r.U32() }; break;
		case 9: {
			PICKUP_SPAWNED_EVENT e{};
			e.iId = r.U32(); e.strPresetId = r.Str(); e.vPos = r.Vec2(); e.iSourceSlot = r.U8(); e.iVisibleMask = r.U8();
			tOut.data = std::move(e);
		} break;
		case 10: {
			PICKUP_TAKEN_EVENT e{};
			e.iId = r.U32(); e.iSlot = r.U8();
			tOut.data = e;
		} break;
		case 11: tOut.data = PICKUP_EXPIRED_EVENT{ r.U32() }; break;
		case 12: {
			PLAYER_DRAINED_EVENT e{};
			e.iSlot = r.U8(); e.fHpPercent = r.F32();
			tOut.data = e;
		} break;
		case 13: {
			GIMMICK_GAUGE_EVENT e{};
			e.strGimmickId = r.Str(); e.iValue = r.U32(); e.iMax = r.U32();
			tOut.data = std::move(e);
		} break;
		case 14: {
			PLAYER_DEBUFF_EVENT e{};
			e.iSlotMask = r.U8(); e.fSlowRatio = r.F32(); e.iDurationMs = r.U32(); e.iMashCount = r.U32();
			tOut.data = e;
		} break;
		case 15: {
			TETHER_STATE_EVENT e{};
			e.isActive = r.U8() != 0; e.vOrigin = r.Vec2(); e.iLineMask = r.U8(); e.iAnchor = r.U8(); e.iTetherMask = r.U8(); e.iShieldMask = r.U8();
			tOut.data = e;
		} break;
		case 16: {
			TETHER_JUDGED_EVENT e{};
			e.iCutMask = r.U8(); e.iKilledMask = r.U8();
			tOut.data = e;
		} break;
		default:
			return false;
		}
		return r.isOk;
	}
}

static_assert(std::variant_size_v<ROOM_EVENT_DATA> == 17, "RoomEventCodec: 이벤트 종류가 바뀌었다. Read_Event의 case를 맞출 것");

void Encode_RoomEvents(const std::vector<ROOM_EVENT>& vecEvents, size_t iMaxBytes, std::vector<std::vector<uint8_t>>& vecOutChunks)
{
	vecOutChunks.clear();
	std::vector<uint8_t> vecOne;

	size_t iCountPos = 0;
	uint16_t iCount = 0;
	auto Begin_Chunk = [&]() {
		vecOutChunks.emplace_back();
		vecOutChunks.back().resize(sizeof(uint16_t));       // 개수 자리
		iCountPos = 0;
		iCount = 0;
	};
	auto End_Chunk = [&]() {
		if (vecOutChunks.empty()) return;
		std::memcpy(vecOutChunks.back().data() + iCountPos, &iCount, sizeof(iCount));
	};

	for (const ROOM_EVENT& tEvent : vecEvents)
	{
		vecOne.clear();
		WRITER w{ vecOne };
		Write_Event(w, tEvent);

		if (vecOutChunks.empty() || vecOutChunks.back().size() + vecOne.size() > iMaxBytes || iCount == UINT16_MAX)
		{
			End_Chunk();
			Begin_Chunk();
		}
		std::vector<uint8_t>& chunk = vecOutChunks.back();
		chunk.insert(chunk.end(), vecOne.begin(), vecOne.end());
		++iCount;
	}
	End_Chunk();
}

bool Decode_RoomEvents(const uint8_t* pData, size_t iSize, std::vector<ROOM_EVENT>& vecOut)
{
	READER r{ pData, iSize };
	const uint16_t iCount = r.U16();
	for (uint16_t i = 0; i < iCount && r.isOk; ++i)
	{
		ROOM_EVENT tEvent{};
		if (Read_Event(r, tEvent) == false)
			return false;
		vecOut.push_back(std::move(tEvent));
	}
	return r.isOk && r.iPos == iSize;
}

NS_END
