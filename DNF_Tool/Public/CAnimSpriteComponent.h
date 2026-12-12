#pragma once

// 툴용 스프라이트 애니메이션 컴포넌트 (엔진 CSpriteAnimationComponent와 같은 자리, ANIM_TOOL.md 2절 래퍼).
// AnimCore 재생기(CAnimPlayer)를 들고 시간 진행·이벤트 알림·그리기 명령 만들기를 맡는다.
//
// [임시] 들고 있는 데이터와 API는 확정이 아니다. 엔진 컴포넌트가 정해지면 그 모양에 맞춰 바꾸거나 엔진 것으로 교체한다.
// 이벤트 알림(델리게이트)은 창구만 열어 둔 상태다. 지금 툴은 구독하지 않는다.

#include "CComponent.h"
#include "CMulticastDelegate.h"
#include "CAnimPlayer.h"

NS_BEGIN(Tool)
FD CAnimSpriteSet;
struct TOOL_SPRITE_DRAW;

class CAnimSpriteComponent final : public Engine::CComponent
{
public:
	// 원형 키 (전역 키이고 해제 API가 없어서 Tool_Anim_ 접두사, TOOL.md 4절)
	static constexpr const wchar_t*	PROTO_KEY = L"Tool_Anim_Proto_Component_Sprite";

	using ANIM_EVENT_FUNC	= std::function<void(const ANIM_EVENT_KEY&)>;
	using CLIP_END_FUNC		= std::function<void()>;

private:
	explicit CAnimSpriteComponent(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	explicit CAnimSpriteComponent(const CAnimSpriteComponent& Prototype);
	virtual ~CAnimSpriteComponent() = default;

public:
	// 시간 진행. 지나간 이벤트 키와 클립 끝을 델리게이트로 알린다
	virtual void				Update(float fTimeDelta) override;

	// 클립 재생. bRestart가 false면 같은 클립 재생 중에는 처음으로 돌리지 않는다. 반복 횟수는 다시 센다
	void						Play_Clip(const CAnimClip* pClip, bool bRestart = false);

	// 그릴 시트들 = 파츠 레이어 (앞에 있는 것부터 그린다 = 뒤에 깔린다). 툴이 소유하고 빌려 준다. 목록이 바뀌면 다시 넘긴다
	void						Set_SpriteSets(std::vector<const CAnimSpriteSet*> vecSpriteSets) { m_vecSpriteSets = std::move(vecSpriteSets); }
	// 지금 프레임을 피벗 (fPivotX, fPivotY)에 그리는 명령을 레이어 순서대로 vecOutDraws 뒤에 붙인다.
	// 그릴 수 없는 레이어(빈 프레임, 시트 밖)는 그 레이어만 건너뛴다. 파츠는 같은 프레임 번호를 쓴다 (ANIM_TOOL.md 5절)
	void						Build_DrawCmds(float fPivotX, float fPivotY, bool bFlip, std::vector<TOOL_SPRITE_DRAW>& vecOutDraws) const;

	// 구독 창구. 반환값을 멤버로 보관해야 구독이 유지된다 (CLAUDE.md 11절)
	[[nodiscard]] CSubscription	Subscribe_AnimEvent(ANIM_EVENT_FUNC fnCallback) { return m_tOnAnimEvent.Subscribe(std::move(fnCallback)); }
	[[nodiscard]] CSubscription	Subscribe_ClipEnd(CLIP_END_FUNC fnCallback) { return m_tOnClipEnd.Subscribe(std::move(fnCallback)); }

	int32_t						Get_LoopCount() const { return m_iLoopCount; }	// Play_Clip 뒤 반복 횟수 (재생 확인용)

	// [편집기 전용] 스크럽·한 칸 이동·미리보기 속도·편집 후 Refresh_Clip. 엔진 컴포넌트로 옮길 때는 빠진다
	CAnimPlayer&				Get_Player() { return m_tPlayer; }
	const CAnimPlayer&			Get_Player() const { return m_tPlayer; }

private:
	CAnimPlayer					m_tPlayer;
	std::vector<ANIM_EVENT_KEY>	m_vecTickKeys;					// Tick 출력 재사용
	int32_t						m_iLoopCount{ 0 };
	std::vector<const CAnimSpriteSet*>	m_vecSpriteSets;		// 빌려 씀 (그리는 순서)

	CMulticastDelegate<void(const ANIM_EVENT_KEY&)>	m_tOnAnimEvent;
	CMulticastDelegate<void()>						m_tOnClipEnd;

public:
	static CAnimSpriteComponent*	Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual Engine::CComponent*		Clone(void* pArg) override;
	virtual void					Free() override;
};

NS_END
