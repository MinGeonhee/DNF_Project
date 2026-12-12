#pragma once

#include "CTileGrid.h"	// SharedLib
#include "MapData.h"	// SharedLib (SPAWN_POINT. 5단계에서 저장·열기)

NS_BEGIN(Tool)

// 편집 중인 맵 (Docs/Work/tool-map.md "편집 문서").
// CTileGrid는 만든 뒤 플래그를 바꿀 수 없으므로, 툴은 이 값 타입을 고치고 필요할 때 CTileGrid::Create로 격자를 만든다.
// 복사 가능한 값 타입이다 (3단계에서 CEditHistory<MAP_DOCUMENT>가 통째로 저장한다).
// 엔진 Desc 구조체처럼 값만 담는 묶음이라 m_ 접두사를 붙이지 않는다
struct MAP_DOCUMENT
{
	int32								iWidth{ 0 };		// 가로 칸 수 (0이면 맵 없음)
	int32								iHeight{ 0 };		// 세로 칸 수
	float								fTileSize{ 25.f };	// 칸 한 변 (월드 픽셀)
	Shared::VEC2						vOrigin;			// 0번 칸의 왼쪽 위 꼭짓점 (월드)
	std::vector<uint8>					vecFlags;			// 일렬 인덱스 = y * iWidth + x (CTileGrid와 같다)
	std::vector<Shared::SPAWN_POINT>	vecSpawns;			// 4단계

	bool								Has_Map() const { return iWidth > 0 && iHeight > 0; }
};

// 새 맵 만들기 입력 (패널 입력값)
struct MAP_NEW_DESC
{
	int32				iWidth{ 40 };
	int32				iHeight{ 12 };
	float				fTileSize{ 25.f };		// SHARED.md 3절: 칸 한 변 = 발밑 박스 d (임시 25)
	Shared::VEC2		vOrigin;
};

// 배경 이미지 정보 (편집 참고용. 맵 파일에 넣지 않는다, tool-map.md "가정·범위").
// 5단계에서 맵 파일 옆 <이름>.map.editor.json에 저장한다. 텍스처(GPU 자원)는 그리기 쪽(CMapTool)이 들고 있다.
// 맵 데이터가 아니므로 MAP_DOCUMENT·되돌리기에 넣지 않는다
struct MAP_BACKGROUND
{
	std::filesystem::path	Path;				// 비어 있으면 배경 없음
	int32					iWidth{ 0 };		// 이미지 픽셀 크기 = 월드 크기 (배율 1: 이미지 1픽셀 = 월드 1픽셀)
	int32					iHeight{ 0 };
	Shared::VEC2			vPos;				// 이미지 왼쪽 위의 월드 위치
	float					fOpacity{ 1.f };	// 0 ~ 1

	bool					Has_Image() const { return !Path.empty(); }
};

// Map 탭의 상태. 문서 수정과 SharedLib 호출은 이 타입에서만 한다.
// 그리기 쪽(CMapTool)은 이 타입을 const로 읽기만 한다 (Simulation 탭과 같은 나눔, TOOL.md 3절).
// 문서가 바뀔 때마다 미리보기 격자를 다시 만든다. 칸 좌표·칸 영역·막힘 판정은 이 격자에 묻는다 (툴이 직접 계산하지 않는다)
class CMapState final
{
public:
	// 전부 이동 가능으로 채운 새 맵. 이전 문서는 버린다 (저장 확인은 5단계)
	void										Create_NewMap(const MAP_NEW_DESC& tDesc);

	const MAP_DOCUMENT&							Get_Document() const		{ return m_tDocument; }
	// 문서로 격자를 만들지 못했으면(맵 없음, 칸 크기 0 이하 등) nullopt
	const std::optional<Shared::CTileGrid>&		Get_PreviewGrid() const		{ return m_optPreviewGrid; }
	// 미리보기 격자를 만들지 못한 이유 (맵이 없으면 빈 문자열)
	const std::string&							Get_GridError() const		{ return m_strGridError; }
	// 문서가 바뀔 때마다 오른다. 그리기 쪽이 다시 읽을지(보기 맞춤 등) 판단할 때 쓴다 (TOOL.md 3절)
	size_t										Get_Revision() const		{ return m_iRevision; }

	// 배경 (그리기 쪽이 이미지를 읽어 텍스처를 만든 뒤 정보를 넘긴다). 불투명도는 0 ~ 1로 자른다
	void										Set_Background(const MAP_BACKGROUND& tBackground);
	void										Clear_Background()			{ m_tBackground = MAP_BACKGROUND{}; }
	const MAP_BACKGROUND&						Get_Background() const		{ return m_tBackground; }

private:
	// 문서가 바뀐 뒤 반드시 부른다: 미리보기 격자를 다시 만들고 버전을 올린다
	void										On_DocumentChanged();

private:
	MAP_DOCUMENT								m_tDocument;
	std::optional<Shared::CTileGrid>			m_optPreviewGrid;
	std::string									m_strGridError;
	size_t										m_iRevision{ 0 };

	MAP_BACKGROUND								m_tBackground;
};

NS_END
