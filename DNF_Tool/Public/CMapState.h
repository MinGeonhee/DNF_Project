#pragma once

#include <functional>
#include "CTileGrid.h"	// SharedLib
#include "MapData.h"	// SharedLib (SPAWN_POINT. 5단계에서 저장·열기)
#include "CEditHistory.h"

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

// 가로·세로 칸 수 한도 (입력 실수로 너무 큰 배열을 만들지 않게. 새 맵·행·열 추가 모두)
constexpr int32		MAP_MAX_GRID_CELLS = 1000;

// 행·열을 더하거나 뺄 쪽 (4단계)
enum class MAP_GRID_SIDE : uint8
{
	LEFT,		// 0번 열 앞 (origin x가 칸 크기만큼 옮겨진다)
	RIGHT,
	TOP,		// 0번 행 앞 (origin y가 칸 크기만큼 옮겨진다)
	BOTTOM,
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
	// 전부 이동 가능으로 채운 새 맵. 이전 문서·되돌리기 기록·파일 경로는 버린다 (버리기 확인은 그리기 쪽이 먼저 묻는다).
	// 배경은 그대로 둔다 (같은 보스방 이미지 위에 다시 만들 수 있게)
	void										Create_NewMap(const MAP_NEW_DESC& tDesc);

	// 저장·열기 (5단계). 맵 파일은 SharedLib MapData 함수만 거친다 (SHARED.md 5절).
	// 저장: 미리보기 격자 → MAP_DATA → Serialize_Map → Parse_Map(쓰기 전 검증) → 폴더 만들기 → Write_TextFile → Load_Map(쓴 파일 확인).
	//  쓰기 전 검증에 실패하면 파일을 쓰지 않는다. 성공하면 경로를 기억하고 "저장됨"으로 표시한다.
	//  배경 정보(<이름>.map.editor.json)는 맵 저장이 성공한 뒤 쓴다. 실패해도 맵 저장은 성공이고 strOutWarning에 남긴다
	bool										Save_Map(const std::filesystem::path& MapPath, std::string& strOutError, std::string& strOutWarning);
	// 열기: Load_Map → 문서. 실패하면 지금 문서를 그대로 둔다. 배경 정보 파일이 있으면 읽는다 (없으면 배경 없음, 깨졌으면 경고).
	// 배경 텍스처는 그리기 쪽이 Get_Background().Path로 다시 만든다
	bool										Open_Map(const std::filesystem::path& MapPath, std::string& strOutError, std::string& strOutWarning);
	// 마지막으로 저장하거나 연 맵 파일 (새 맵이면 비어 있음)
	const std::filesystem::path&				Get_MapPath() const			{ return m_MapPath; }
	// 저장하지 않은 변경 (문서: 되돌리기 기록의 저장 시점, 배경: 저장 뒤 바꿨는가)
	bool										Has_UnsavedChanges() const	{ return m_tHistory.Is_Dirty() || m_bBackgroundDirty; }
	// <이름>.map.json → <이름>.map.editor.json (끝의 .json만 .editor.json으로 바꾼다)
	static std::filesystem::path				Get_EditorPath(const std::filesystem::path& MapPath);

	// 칠하기 (3단계). bWalkable = true면 TILE_WALKABLE 비트를 켜고, false면 끈다 (다른 비트는 그대로).
	// 격자 밖 칸은 무시한다. 바뀐 칸이 없으면 되돌리기 기록을 남기지 않는다.
	//  - 붓: 누름~뗌 동안의 Paint_Line을 한 단계로 합친다. 떼면 End_Stroke를 부른다
	//  - 붓 크기 N: 칸 하나를 중심으로 N×N (짝수면 오른쪽·아래로 한 칸 더)
	//  - Paint_Line: tFrom → tTo 사이 칸을 빠짐없이 칠한다 (마우스가 빨리 움직여 칸을 건너뛰어도 끊기지 않게)
	void										Paint_Line(const Shared::CELL_COORD& tFrom, const Shared::CELL_COORD& tTo, int32 iBrushSize, bool bWalkable);
	// 연속 수정(붓 드래그, origin·스폰 드래그, 입력칸 타이핑)이 끝났다. 다음 수정은 새 단계가 된다
	void										End_Merge()					{ m_tHistory.End_Merge(); }
	// 두 칸을 모서리로 하는 사각 영역 (양 끝 포함). 한 번 = 한 단계
	void										Fill_Rect(const Shared::CELL_COORD& tCornerA, const Shared::CELL_COORD& tCornerB, bool bWalkable);
	// 시작 칸과 이동 가능 여부가 같은 칸을 4방향 이웃으로만 따라가 바꾼다 (대각선으로 새지 않게). 한 번 = 한 단계
	void										Flood_Fill(const Shared::CELL_COORD& tStart, bool bWalkable);

	// 격자 편집 (4단계). 한 번 = 한 단계.
	// 행·열 하나를 더하거나(bAdd) 뺀다. 더한 칸은 이동 가능. 왼쪽·위를 바꾸면 기존 칸이 월드에서 제자리에 있도록 origin을 칸 크기만큼 옮긴다.
	// 스폰은 월드 좌표라 그대로 둔다. 1칸 미만·MAP_MAX_GRID_CELLS 초과가 되면 하지 않는다
	void										Resize_Grid(MAP_GRID_SIDE eSide, bool bAdd);
	// origin만 옮긴다 (칸 플래그는 그대로 = 격자 전체가 월드에서 움직인다). 드래그·입력칸은 bMerge로 한 단계로 합친다
	void										Set_Origin(const Shared::VEC2& vOrigin, bool bMerge);

	// 스폰 (4단계). 순번은 문서 vecSpawns의 순번. 잘못된 순번은 무시한다.
	// 추가: 기본 ID "spawn_<n>"(겹치지 않는 가장 작은 n). 추가한 순번을 돌려준다 (맵이 없으면 -1)
	int32										Add_Spawn(const Shared::VEC2& vPos);
	void										Move_Spawn(int32 iIndex, const Shared::VEC2& vPos, bool bMerge);
	void										Remove_Spawn(int32 iIndex);
	void										Set_SpawnId(int32 iIndex, const std::string& strId, bool bMerge);

	// 되돌리기 (CEditHistory<MAP_DOCUMENT>, 통째 저장, TOOL.md 3절)
	bool										Undo();
	bool										Redo();
	bool										Can_Undo() const			{ return m_tHistory.Can_Undo(); }
	bool										Can_Redo() const			{ return m_tHistory.Can_Redo(); }
	std::string									Get_UndoLabel() const		{ return m_tHistory.Get_UndoLabel(); }
	std::string									Get_RedoLabel() const		{ return m_tHistory.Get_RedoLabel(); }

	const MAP_DOCUMENT&							Get_Document() const		{ return m_tDocument; }
	// 문서로 격자를 만들지 못했으면(맵 없음, 칸 크기 0 이하 등) nullopt
	const std::optional<Shared::CTileGrid>&		Get_PreviewGrid() const		{ return m_optPreviewGrid; }
	// 미리보기 격자를 만들지 못한 이유 (맵이 없으면 빈 문자열)
	const std::string&							Get_GridError() const		{ return m_strGridError; }
	// 문서가 바뀔 때마다 오른다. 그리기 쪽이 다시 읽을지(보기 맞춤 등) 판단할 때 쓴다 (TOOL.md 3절)
	size_t										Get_Revision() const		{ return m_iRevision; }

	// 배경 (그리기 쪽이 이미지를 읽어 텍스처를 만든 뒤 정보를 넘긴다). 불투명도는 0 ~ 1로 자른다. 바꾸면 "저장 안 됨"
	void										Set_Background(const MAP_BACKGROUND& tBackground);
	void										Clear_Background();
	// 열기 뒤 그리기 쪽이 이미지를 다시 읽어 알아낸 크기. 편집이 아니라 "저장 안 됨"으로 만들지 않는다
	void										Apply_BackgroundImageSize(int32 iWidth, int32 iHeight);
	const MAP_BACKGROUND&						Get_Background() const		{ return m_tBackground; }

private:
	// 문서 수정은 모두 이 함수를 거친다 (TOOL.md 3절 "원본을 바꾸는 람다를 받는 공통 수정 함수").
	// fnModify가 true(바뀜)를 돌려주면 수정 전후를 기록하고 On_DocumentChanged. strMergeKey가 같으면 직전 단계에 합친다
	void										Modify_Document(const std::string& strLabel, const std::string& strMergeKey,
																const std::function<bool(MAP_DOCUMENT&)>& fnModify);
	// 문서가 바뀐 뒤 반드시 부른다: 미리보기 격자를 다시 만들고 버전을 올린다
	void										On_DocumentChanged();

	// 배경 정보 파일 (툴 전용, nlohmann). 이미지 경로는 이 파일 폴더 기준 상대 경로로 쓴다 (만들 수 없으면 절대 경로)
	bool										Save_EditorFile(const std::filesystem::path& EditorPath, std::string& strOutError) const;
	// 파일이 없으면 배경 없음으로 true. 형식이 틀리면 false (배경은 비운다)
	bool										Load_EditorFile(const std::filesystem::path& EditorPath, std::string& strOutError);

private:
	MAP_DOCUMENT								m_tDocument;
	std::optional<Shared::CTileGrid>			m_optPreviewGrid;
	std::string									m_strGridError;
	size_t										m_iRevision{ 0 };
	CEditHistory<MAP_DOCUMENT>					m_tHistory;

	MAP_BACKGROUND								m_tBackground;
	bool										m_bBackgroundDirty{ false };	// 배경은 되돌리기 기록 밖이라 따로 센다

	std::filesystem::path						m_MapPath;
};

NS_END
