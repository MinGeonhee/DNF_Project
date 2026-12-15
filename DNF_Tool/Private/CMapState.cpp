#include "pch.h"
#include "CMapState.h"

USING(Tool)

namespace
{
	// 되돌리기 병합 키: 붓 한 번(누름~뗌) 동안의 칠하기를 한 단계로 합친다 (끝은 End_Stroke)
	constexpr const char*	MERGE_KEY_BRUSH	= "Map_Brush";
	constexpr const char*	MERGE_KEY_ORIGIN	= "Map_Origin";
	// 스폰은 순번별로 키를 나눈다 (다른 스폰을 고친 것이 앞 단계에 합쳐지지 않게)
	std::string Make_SpawnMergeKey(const char* pKind, int32 iIndex) { return std::format("Map_Spawn{}_{}", pKind, iIndex); }

	const char* Get_SideName(MAP_GRID_SIDE eSide)
	{
		switch (eSide)
		{
		case MAP_GRID_SIDE::LEFT:	return "왼쪽";
		case MAP_GRID_SIDE::RIGHT:	return "오른쪽";
		case MAP_GRID_SIDE::TOP:	return "위";
		case MAP_GRID_SIDE::BOTTOM:	return "아래";
		}
		return "";
	}

	// 오류 문자열용 (ImGui·오류 문자열은 UTF-8)
	std::string To_Utf8String(const std::filesystem::path& Path)
	{
		const std::u8string strUtf8 = Path.u8string();
		return std::string(strUtf8.begin(), strUtf8.end());
	}

	// float를 그대로 json에 넣으면 double로 넓혀져 0.4가 0.4000000059604645로 써진다.
	// float의 가장 짧은 10진 표기("0.4")를 double로 읽어 넣는다 (맵 파일 Serialize_Map과 같은 목적)
	double Float_ToJsonNumber(float fValue)
	{
		return std::stod(std::format("{}", fValue));
	}

	bool Is_ValidSpawnIndex(const MAP_DOCUMENT& tDocument, int32 iIndex)
	{
		return iIndex >= 0 && static_cast<size_t>(iIndex) < tDocument.vecSpawns.size();
	}

	// 칸 하나의 TILE_WALKABLE 비트를 바꾼다. 격자 밖이거나 이미 같으면 false.
	// 다른 비트는 건드리지 않는다 (지금은 비트 0만 쓰지만 형식은 4비트까지 둔다, SHARED.md 5절)
	bool Set_CellWalkable(MAP_DOCUMENT& tDocument, int32 iX, int32 iY, bool bWalkable)
	{
		if (iX < 0 || iY < 0 || iX >= tDocument.iWidth || iY >= tDocument.iHeight)
			return false;

		uint8& byFlags = tDocument.vecFlags[static_cast<size_t>(iY) * tDocument.iWidth + iX];
		const uint8 byNewFlags = bWalkable
			? static_cast<uint8>(byFlags | Shared::CTileGrid::TILE_WALKABLE)
			: static_cast<uint8>(byFlags & ~Shared::CTileGrid::TILE_WALKABLE);
		if (byNewFlags == byFlags)
			return false;

		byFlags = byNewFlags;
		return true;
	}

	bool Is_CellWalkable(const MAP_DOCUMENT& tDocument, int32 iX, int32 iY)
	{
		return 0 != (tDocument.vecFlags[static_cast<size_t>(iY) * tDocument.iWidth + iX] & Shared::CTileGrid::TILE_WALKABLE);
	}

	// 붓 한 번 찍기: (iCenterX, iCenterY)를 중심으로 iBrushSize × iBrushSize
	bool Paint_Brush(MAP_DOCUMENT& tDocument, int32 iCenterX, int32 iCenterY, int32 iBrushSize, bool bWalkable)
	{
		const int32 iStartX = iCenterX - (iBrushSize - 1) / 2;
		const int32 iStartY = iCenterY - (iBrushSize - 1) / 2;
		bool bChanged = false;
		for (int32 y = iStartY; y < iStartY + iBrushSize; ++y)
			for (int32 x = iStartX; x < iStartX + iBrushSize; ++x)
				bChanged |= Set_CellWalkable(tDocument, x, y, bWalkable);
		return bChanged;
	}
}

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
	m_tHistory.Clear();
	m_MapPath.clear();
	On_DocumentChanged();
}

void CMapState::Paint_Line(const Shared::CELL_COORD& tFrom, const Shared::CELL_COORD& tTo, int32 iBrushSize, bool bWalkable)
{
	const int32 iSize = (std::max)(1, iBrushSize);
	Modify_Document(bWalkable ? "붓: 이동 가능" : "붓: 막힘", MERGE_KEY_BRUSH, [&](MAP_DOCUMENT& tDocument)
	{
		// 브레젠험 직선: 두 칸 사이의 칸을 x·y 한 칸씩 빠짐없이 지난다
		int32 iX = tFrom.iX;
		int32 iY = tFrom.iY;
		const int32 iDeltaX = abs(tTo.iX - iX);
		const int32 iDeltaY = -abs(tTo.iY - iY);
		const int32 iStepX = iX < tTo.iX ? 1 : -1;
		const int32 iStepY = iY < tTo.iY ? 1 : -1;
		int32 iError = iDeltaX + iDeltaY;

		bool bChanged = false;
		while (true)
		{
			bChanged |= Paint_Brush(tDocument, iX, iY, iSize, bWalkable);
			if (iX == tTo.iX && iY == tTo.iY)
				break;

			const int32 iError2 = iError * 2;
			if (iError2 >= iDeltaY)
			{
				iError += iDeltaY;
				iX += iStepX;
			}
			if (iError2 <= iDeltaX)
			{
				iError += iDeltaX;
				iY += iStepY;
			}
		}
		return bChanged;
	});
}

void CMapState::Fill_Rect(const Shared::CELL_COORD& tCornerA, const Shared::CELL_COORD& tCornerB, bool bWalkable)
{
	Modify_Document(bWalkable ? "사각: 이동 가능" : "사각: 막힘", std::string(), [&](MAP_DOCUMENT& tDocument)
	{
		// 격자 안으로 자른 뒤 돈다 (격자 밖에서 시작한 사각형도 안쪽만 칠한다)
		const int32 iMinX = (std::max)((std::min)(tCornerA.iX, tCornerB.iX), 0);
		const int32 iMinY = (std::max)((std::min)(tCornerA.iY, tCornerB.iY), 0);
		const int32 iMaxX = (std::min)((std::max)(tCornerA.iX, tCornerB.iX), tDocument.iWidth - 1);
		const int32 iMaxY = (std::min)((std::max)(tCornerA.iY, tCornerB.iY), tDocument.iHeight - 1);

		bool bChanged = false;
		for (int32 y = iMinY; y <= iMaxY; ++y)
			for (int32 x = iMinX; x <= iMaxX; ++x)
				bChanged |= Set_CellWalkable(tDocument, x, y, bWalkable);
		return bChanged;
	});
}

void CMapState::Flood_Fill(const Shared::CELL_COORD& tStart, bool bWalkable)
{
	Modify_Document(bWalkable ? "영역 채우기: 이동 가능" : "영역 채우기: 막힘", std::string(), [&](MAP_DOCUMENT& tDocument)
	{
		if (tStart.iX < 0 || tStart.iY < 0 || tStart.iX >= tDocument.iWidth || tStart.iY >= tDocument.iHeight)
			return false;

		// 시작 칸이 이미 목표 값이면 바꿀 영역이 없다
		const bool bSourceWalkable = Is_CellWalkable(tDocument, tStart.iX, tStart.iY);
		if (bSourceWalkable == bWalkable)
			return false;

		// 칸을 바꾸면서 넣으므로 같은 칸이 두 번 들어가지 않는다 (바뀐 칸은 더 이상 "원래 값"이 아니다)
		std::vector<Shared::CELL_COORD> vecStack;
		vecStack.push_back(tStart);
		Set_CellWalkable(tDocument, tStart.iX, tStart.iY, bWalkable);

		constexpr int32 arrOffsetX[4] = { 1, -1, 0, 0 };
		constexpr int32 arrOffsetY[4] = { 0, 0, 1, -1 };
		while (!vecStack.empty())
		{
			const Shared::CELL_COORD tCell = vecStack.back();
			vecStack.pop_back();

			for (int32 i = 0; i < 4; ++i)
			{
				const int32 iX = tCell.iX + arrOffsetX[i];
				const int32 iY = tCell.iY + arrOffsetY[i];
				if (iX < 0 || iY < 0 || iX >= tDocument.iWidth || iY >= tDocument.iHeight)
					continue;
				if (Is_CellWalkable(tDocument, iX, iY) != bSourceWalkable)
					continue;

				Set_CellWalkable(tDocument, iX, iY, bWalkable);
				vecStack.push_back(Shared::CELL_COORD{ iX, iY });
			}
		}
		return true;
	});
}

void CMapState::Resize_Grid(MAP_GRID_SIDE eSide, bool bAdd)
{
	const std::string strLabel = std::format("{} {} {}", Get_SideName(eSide),
		(MAP_GRID_SIDE::LEFT == eSide || MAP_GRID_SIDE::RIGHT == eSide) ? "열" : "행", bAdd ? "추가" : "삭제");

	Modify_Document(strLabel, std::string(), [&](MAP_DOCUMENT& tDocument)
	{
		const bool bColumn = MAP_GRID_SIDE::LEFT == eSide || MAP_GRID_SIDE::RIGHT == eSide;
		const int32 iDelta = bAdd ? 1 : -1;
		const int32 iNewWidth = tDocument.iWidth + (bColumn ? iDelta : 0);
		const int32 iNewHeight = tDocument.iHeight + (bColumn ? 0 : iDelta);
		if (iNewWidth < 1 || iNewHeight < 1 || iNewWidth > MAP_MAX_GRID_CELLS || iNewHeight > MAP_MAX_GRID_CELLS)
			return false;

		// 새 칸 (x, y)가 옛 칸의 어디에서 왔는지: 왼쪽·위에 더하면 한 칸 밀리고, 빼면 한 칸 당겨진다
		const int32 iShiftX = MAP_GRID_SIDE::LEFT == eSide ? iDelta : 0;
		const int32 iShiftY = MAP_GRID_SIDE::TOP == eSide ? iDelta : 0;

		std::vector<uint8> vecNewFlags(static_cast<size_t>(iNewWidth) * iNewHeight, Shared::CTileGrid::TILE_WALKABLE);
		for (int32 y = 0; y < iNewHeight; ++y)
		{
			for (int32 x = 0; x < iNewWidth; ++x)
			{
				const int32 iOldX = x - iShiftX;
				const int32 iOldY = y - iShiftY;
				if (iOldX < 0 || iOldY < 0 || iOldX >= tDocument.iWidth || iOldY >= tDocument.iHeight)
					continue;	// 새로 생긴 칸 = 이동 가능
				vecNewFlags[static_cast<size_t>(y) * iNewWidth + x] = tDocument.vecFlags[static_cast<size_t>(iOldY) * tDocument.iWidth + iOldX];
			}
		}

		// 0번 칸이 한 칸 밀리거나 당겨진 만큼 origin을 반대로 옮긴다 → 남은 칸의 월드 위치가 그대로다
		tDocument.vOrigin.fX -= static_cast<float>(iShiftX) * tDocument.fTileSize;
		tDocument.vOrigin.fY -= static_cast<float>(iShiftY) * tDocument.fTileSize;
		tDocument.iWidth = iNewWidth;
		tDocument.iHeight = iNewHeight;
		tDocument.vecFlags = std::move(vecNewFlags);
		return true;
	});
}

void CMapState::Set_Origin(const Shared::VEC2& vOrigin, bool bMerge)
{
	Modify_Document("origin 이동", bMerge ? MERGE_KEY_ORIGIN : std::string(), [&](MAP_DOCUMENT& tDocument)
	{
		if (tDocument.vOrigin.fX == vOrigin.fX && tDocument.vOrigin.fY == vOrigin.fY)
			return false;
		tDocument.vOrigin = vOrigin;
		return true;
	});
}

int32 CMapState::Add_Spawn(const Shared::VEC2& vPos)
{
	int32 iAdded = -1;
	Modify_Document("스폰 추가", std::string(), [&](MAP_DOCUMENT& tDocument)
	{
		// 겹치지 않는 가장 작은 번호 (ID 중복은 Parse_Map이 막지 않지만, 기본값부터 겹칠 이유는 없다)
		std::string strId;
		for (int32 n = 0; ; ++n)
		{
			strId = std::format("spawn_{}", n);
			const bool bUsed = std::any_of(tDocument.vecSpawns.begin(), tDocument.vecSpawns.end(),
										   [&](const Shared::SPAWN_POINT& tSpawn) { return tSpawn.strId == strId; });
			if (!bUsed)
				break;
		}

		tDocument.vecSpawns.push_back(Shared::SPAWN_POINT{ strId, vPos });
		iAdded = static_cast<int32>(tDocument.vecSpawns.size()) - 1;
		return true;
	});
	return iAdded;
}

void CMapState::Move_Spawn(int32 iIndex, const Shared::VEC2& vPos, bool bMerge)
{
	Modify_Document("스폰 이동", bMerge ? Make_SpawnMergeKey("Move", iIndex) : std::string(), [&](MAP_DOCUMENT& tDocument)
	{
		if (!Is_ValidSpawnIndex(tDocument, iIndex))
			return false;
		Shared::VEC2& vSpawnPos = tDocument.vecSpawns[static_cast<size_t>(iIndex)].vPos;
		if (vSpawnPos.fX == vPos.fX && vSpawnPos.fY == vPos.fY)
			return false;
		vSpawnPos = vPos;
		return true;
	});
}

void CMapState::Remove_Spawn(int32 iIndex)
{
	Modify_Document("스폰 삭제", std::string(), [&](MAP_DOCUMENT& tDocument)
	{
		if (!Is_ValidSpawnIndex(tDocument, iIndex))
			return false;
		tDocument.vecSpawns.erase(tDocument.vecSpawns.begin() + iIndex);
		return true;
	});
}

void CMapState::Set_SpawnId(int32 iIndex, const std::string& strId, bool bMerge)
{
	Modify_Document("스폰 ID", bMerge ? Make_SpawnMergeKey("Id", iIndex) : std::string(), [&](MAP_DOCUMENT& tDocument)
	{
		if (!Is_ValidSpawnIndex(tDocument, iIndex))
			return false;
		std::string& strSpawnId = tDocument.vecSpawns[static_cast<size_t>(iIndex)].strId;
		if (strSpawnId == strId)
			return false;
		strSpawnId = strId;		// 빈 ID도 받는다 (편집 중일 수 있다). 저장 때 Parse_Map이 막는다
		return true;
	});
}

bool CMapState::Undo()
{
	MAP_DOCUMENT tDocument;
	if (!m_tHistory.Undo(tDocument))
		return false;

	m_tDocument = std::move(tDocument);
	On_DocumentChanged();
	return true;
}

bool CMapState::Redo()
{
	MAP_DOCUMENT tDocument;
	if (!m_tHistory.Redo(tDocument))
		return false;

	m_tDocument = std::move(tDocument);
	On_DocumentChanged();
	return true;
}

void CMapState::Modify_Document(const std::string& strLabel, const std::string& strMergeKey,
								const std::function<bool(MAP_DOCUMENT&)>& fnModify)
{
	if (!m_tDocument.Has_Map())
		return;

	const MAP_DOCUMENT tBefore = m_tDocument;
	if (!fnModify(m_tDocument))
		return;		// 바뀐 칸이 없으면 기록하지 않는다 (같은 칸을 다시 칠해도 되돌리기가 늘지 않게)

	m_tHistory.Push(strLabel, tBefore, m_tDocument, strMergeKey);
	On_DocumentChanged();
}

void CMapState::Set_Background(const MAP_BACKGROUND& tBackground)
{
	m_tBackground = tBackground;
	m_tBackground.fOpacity = std::clamp(m_tBackground.fOpacity, 0.f, 1.f);
	m_bBackgroundDirty = true;
}

void CMapState::Clear_Background()
{
	if (m_tBackground.Has_Image())
		m_bBackgroundDirty = true;
	m_tBackground = MAP_BACKGROUND{};
}

void CMapState::Apply_BackgroundImageSize(int32 iWidth, int32 iHeight)
{
	m_tBackground.iWidth = iWidth;
	m_tBackground.iHeight = iHeight;
}

path CMapState::Get_EditorPath(const path& MapPath)
{
	// "boss.map.json" → "boss.map" + ".editor.json". .json으로 끝나지 않으면 그대로 붙인다
	path EditorPath = MapPath;
	if (EditorPath.extension() == ".json")
		EditorPath.replace_extension();
	EditorPath += ".editor.json";
	return EditorPath;
}

bool CMapState::Save_Map(const path& MapPath, std::string& strOutError, std::string& strOutWarning)
{
	strOutError.clear();
	strOutWarning.clear();

	// 1. 격자: 문서가 바뀔 때마다 만들어 둔 미리보기 격자가 곧 저장할 격자다
	if (!m_optPreviewGrid.has_value())
	{
		strOutError = m_tDocument.Has_Map() ? "격자 생성 실패: " + m_strGridError : "맵이 없음";
		return false;
	}

	// 2. 문자열로. 빈 문자열이면 파일로 쓸 수 없는 맵 (SHARED.md 5절)
	const Shared::MAP_DATA tMap{ Shared::MAP_FORMAT_VERSION, *m_optPreviewGrid, m_tDocument.vecSpawns };
	const std::string strJson = Shared::Serialize_Map(tMap);
	if (strJson.empty())
	{
		strOutError = "파일로 쓸 수 없는 맵 (플래그 범위·스폰 좌표 등, SHARED.md 5절)";
		return false;
	}

	// 3. 쓰기 전 검증: 서버가 읽을 때와 같은 Parse_Map. 실패하면 파일을 쓰지 않는다 (기존 파일을 깨진 내용으로 덮지 않게)
	std::string strParseError;
	if (!Shared::Parse_Map(strJson, &strParseError).has_value())
	{
		strOutError = "검증 실패, 저장하지 않음: " + strParseError;
		return false;
	}

	// 4. 폴더 (Write_TextFile은 폴더를 만들지 않는다. Data/Map이 아직 없을 수 있다)
	std::error_code tDirError;
	if (MapPath.has_parent_path())
		create_directories(MapPath.parent_path(), tDirError);
	if (tDirError)
	{
		strOutError = "폴더를 만들 수 없음: " + tDirError.message();
		return false;
	}

	std::string strWriteError;
	if (!Shared::Write_TextFile(MapPath, strJson, &strWriteError))
	{
		strOutError = strWriteError;
		return false;
	}

	// 5. 쓴 파일을 다시 읽어 확인 (디스크에 실제로 남은 내용이 읽히는지)
	std::string strLoadError;
	if (!Shared::Load_Map(MapPath, &strLoadError).has_value())
	{
		strOutError = "저장한 파일을 다시 읽을 수 없음: " + strLoadError;
		return false;
	}

	m_MapPath = MapPath;
	m_tHistory.Mark_Saved();

	// 6. 배경 정보 (실패해도 맵은 저장됐다)
	std::string strEditorError;
	if (Save_EditorFile(Get_EditorPath(MapPath), strEditorError))
		m_bBackgroundDirty = false;
	else
		strOutWarning = "배경 정보를 저장하지 못함: " + strEditorError;
	return true;
}

bool CMapState::Open_Map(const path& MapPath, std::string& strOutError, std::string& strOutWarning)
{
	strOutError.clear();
	strOutWarning.clear();

	std::optional<Shared::MAP_DATA> optMap = Shared::Load_Map(MapPath, &strOutError);
	if (!optMap.has_value())
		return false;	// 지금 문서는 그대로

	// MAP_DATA → 문서. CTileGrid에는 플래그 배열을 통째로 주는 함수가 없어 칸마다 읽는다
	const Shared::CTileGrid& tGrid = optMap->Grid;
	MAP_DOCUMENT tDocument;
	tDocument.iWidth = tGrid.Get_Width();
	tDocument.iHeight = tGrid.Get_Height();
	tDocument.fTileSize = tGrid.Get_TileSize();
	tDocument.vOrigin = tGrid.Get_Origin();
	tDocument.vecFlags.resize(static_cast<size_t>(tDocument.iWidth) * tDocument.iHeight);
	for (int32 y = 0; y < tDocument.iHeight; ++y)
		for (int32 x = 0; x < tDocument.iWidth; ++x)
			tDocument.vecFlags[static_cast<size_t>(y) * tDocument.iWidth + x] = tGrid.Get_Flags(Shared::CELL_COORD{ x, y });
	tDocument.vecSpawns = std::move(optMap->vecSpawns);

	m_tDocument = std::move(tDocument);
	m_tHistory.Clear();		// 저장 시점 = 지금
	m_MapPath = MapPath;
	On_DocumentChanged();

	// 배경 정보: 맵과 따로 실패할 수 있다 (맵은 열렸다)
	std::string strEditorError;
	if (!Load_EditorFile(Get_EditorPath(MapPath), strEditorError))
		strOutWarning = "배경 정보를 읽지 못함: " + strEditorError;
	m_bBackgroundDirty = false;
	return true;
}

bool CMapState::Save_EditorFile(const path& EditorPath, std::string& strOutError) const
{
	// 툴 전용 파일. 서버·SharedLib는 읽지 않는다 (tool-map.md "가정·범위")
	nlohmann::ordered_json tRoot = nlohmann::ordered_json::object();
	tRoot["version"] = 1;
	if (m_tBackground.Has_Image())
	{
		// 같은 저장소 안에서 옮겨도 맞도록 상대 경로. 드라이브가 다르면 relative가 비어 절대 경로로
		std::error_code tError;
		path ImagePath = relative(m_tBackground.Path, EditorPath.parent_path(), tError);
		if (tError || ImagePath.empty())
			ImagePath = m_tBackground.Path;

		const std::u8string strImage = ImagePath.generic_u8string();	// 구분자 '/'
		nlohmann::ordered_json tBackground = nlohmann::ordered_json::object();
		tBackground["image"] = std::string(strImage.begin(), strImage.end());
		tBackground["x"] = Float_ToJsonNumber(m_tBackground.vPos.fX);
		tBackground["y"] = Float_ToJsonNumber(m_tBackground.vPos.fY);
		tBackground["opacity"] = Float_ToJsonNumber(m_tBackground.fOpacity);
		tRoot["background"] = std::move(tBackground);
	}
	else
		tRoot["background"] = nullptr;

	return Shared::Write_TextFile(EditorPath, tRoot.dump(2) + "\n", &strOutError);
}

bool CMapState::Load_EditorFile(const path& EditorPath, std::string& strOutError)
{
	m_tBackground = MAP_BACKGROUND{};

	std::error_code tExistError;
	if (!exists(EditorPath, tExistError))
		return true;	// 배경 정보를 저장한 적 없는 맵

	const std::optional<std::string> optText = Shared::Read_TextFile(EditorPath, &strOutError);
	if (!optText.has_value())
		return false;

	// 툴 전용 파일이라 검증은 필요한 값의 타입만 본다 (CLAUDE.md 13절: 형식 검증 코드를 크게 만들지 않는다)
	const nlohmann::json tRoot = nlohmann::json::parse(*optText, nullptr, false);
	if (tRoot.is_discarded() || !tRoot.is_object())
	{
		strOutError = "JSON이 아님: " + To_Utf8String(EditorPath);
		return false;
	}

	const auto iterBackground = tRoot.find("background");
	if (iterBackground == tRoot.end() || iterBackground->is_null())
		return true;

	const nlohmann::json& tBackground = *iterBackground;
	if (!tBackground.is_object() || !tBackground.contains("image") || !tBackground["image"].is_string()
		|| !tBackground.value("x", nlohmann::json()).is_number() || !tBackground.value("y", nlohmann::json()).is_number()
		|| !tBackground.value("opacity", nlohmann::json()).is_number())
	{
		strOutError = "background 형식이 틀림 (image 문자열, x·y·opacity 숫자): " + To_Utf8String(EditorPath);
		return false;
	}

	const std::string strImage = tBackground["image"].get<std::string>();
	path ImagePath(std::u8string(strImage.begin(), strImage.end()));
	if (ImagePath.is_relative())
		ImagePath = EditorPath.parent_path() / ImagePath;

	m_tBackground.Path = ImagePath.lexically_normal();
	m_tBackground.vPos = Shared::VEC2{ tBackground["x"].get<float>(), tBackground["y"].get<float>() };
	m_tBackground.fOpacity = std::clamp(tBackground["opacity"].get<float>(), 0.f, 1.f);
	return true;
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
