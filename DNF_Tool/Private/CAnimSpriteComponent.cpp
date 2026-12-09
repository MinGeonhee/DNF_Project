#include "pch.h"
#include "CAnimSpriteComponent.h"

#include "CAnimSpriteSet.h"

USING(Tool)

CAnimSpriteComponent::CAnimSpriteComponent(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CComponent(pDevice, pContext)
{
}

// 원형 복사: 재생 상태·구독은 인스턴스마다 따로라 복사하지 않는다 (델리게이트는 복사 금지)
CAnimSpriteComponent::CAnimSpriteComponent(const CAnimSpriteComponent& Prototype)
	: CComponent(Prototype)
{
}

void CAnimSpriteComponent::Update(float fTimeDelta)
{
	m_vecTickKeys.clear();
	const ANIM_TICK_REPORT tReport = m_tPlayer.Tick(fTimeDelta, m_vecTickKeys);
	m_iLoopCount += tReport.iLoopCount;

	for (const ANIM_EVENT_KEY& tKey : m_vecTickKeys)
		m_tOnAnimEvent.Broadcast(tKey);
	if (tReport.bFinished)
		m_tOnClipEnd.Broadcast();
}

void CAnimSpriteComponent::Play_Clip(const CAnimClip* pClip, bool bRestart)
{
	m_tPlayer.Play(pClip, bRestart);
	m_iLoopCount = 0;
}

void CAnimSpriteComponent::Build_DrawCmds(float fPivotX, float fPivotY, bool bFlip, std::vector<TOOL_SPRITE_DRAW>& vecOutDraws) const
{
	const int32_t iSpriteIndex = m_tPlayer.Get_SpriteIndex();
	for (const CAnimSpriteSet* pSpriteSet : m_vecSpriteSets)
	{
		TOOL_SPRITE_DRAW tDraw;
		if (pSpriteSet->Build_DrawCmd(iSpriteIndex, fPivotX, fPivotY, bFlip, tDraw))
			vecOutDraws.push_back(tDraw);
	}
}

CAnimSpriteComponent* CAnimSpriteComponent::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
	CAnimSpriteComponent* pInstance = new CAnimSpriteComponent(pDevice, pContext);
	if (FAILED(pInstance->Proto_Initialize(nullptr)))
	{
		Safe_Release(pInstance);
		return nullptr;
	}
	return pInstance;
}

Engine::CComponent* CAnimSpriteComponent::Clone(void* pArg)
{
	CAnimSpriteComponent* pInstance = new CAnimSpriteComponent(*this);
	if (FAILED(pInstance->Clone_Initialize(pArg)))
	{
		Safe_Release(pInstance);
		return nullptr;
	}
	return pInstance;
}

void CAnimSpriteComponent::Free()
{
	__super::Free();
}
