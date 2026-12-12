#include "pch.h"
#include "CMapState.h"

USING(Tool)

void CMapState::Create_NewMap(const MAP_NEW_DESC& tDesc)
{
	MAP_DOCUMENT tDocument;
	tDocument.iWidth = tDesc.iWidth;
	tDocument.iHeight = tDesc.iHeight;
	tDocument.fTileSize = tDesc.fTileSize;
	tDocument.vOrigin = tDesc.vOrigin;

	// 크기가 0 이하면 플래그를 만들지 않는다. 격자 생성 실패는 On_DocumentChanged에서 CTileGrid::Create가 알려 준다
	if (tDocument.Has_Map())
		tDocument.vecFlags.assign(static_cast<size_t>(tDocument.iWidth) * tDocument.iHeight, Shared::CTileGrid::TILE_WALKABLE);

	m_tDocument = std::move(tDocument);
	On_DocumentChanged();
}

void CMapState::Set_Background(const MAP_BACKGROUND& tBackground)
{
	m_tBackground = tBackground;
	m_tBackground.fOpacity = std::clamp(m_tBackground.fOpacity, 0.f, 1.f);
}

void CMapState::On_DocumentChanged()
{
	++m_iRevision;
	m_strGridError.clear();
	m_optPreviewGrid.reset();

	if (!m_tDocument.Has_Map())
		return;

	// 검사(칸 크기·크기·플래그 수)는 CTileGrid::Create가 한다. 문서는 그대로 두고 격자만 못 만든 상태가 된다
	m_optPreviewGrid = Shared::CTileGrid::Create(m_tDocument.vOrigin, m_tDocument.fTileSize,
												 m_tDocument.iWidth, m_tDocument.iHeight,
												 m_tDocument.vecFlags, &m_strGridError);
}
