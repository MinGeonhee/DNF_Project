#pragma once
#include "Engine_Define.h"

NS_BEGIN(Engine)

/* <캐릭터>.character.json 을 읽고 쓰는 곳은 여기 한 군데 (형식 : Docs/FORMAT.md 3절) */
/* 툴(Character 탭)이 Save 하고, 툴과 클라가 Load 함. 형식이 바뀌면 이 파일의 cpp 만 고치면 됨 */
/* 읽은 결과를 어디에 쓸지는 모름 : CAvatar 같은 컴포넌트는 파일을 받지 않고, 부른 쪽이 이 값을 풀어서 넘겨줌 */

/* 아바타 레이어 한 줄 */
typedef struct Character_Avatar
{
	AVATAR_TYPE		eType{ AVATAR_TYPE::END };	/* 부위. 파일에서는 묶음의 키 이름 (Skin, Hair ...) */
	wstring			wstrSpritePath;				/* sprite.json 전체 경로 (파일에는 character.json 폴더 기준 상대 경로로 적힘) */
	/* 이 레이어만 따로 주는 피벗 보정 (캔버스 픽셀, y 는 아래가 +). 캐릭터 피벗을 이만큼 옮긴 것으로 봄 */
	int32			iPivotOffsetX{ 0 };
	int32			iPivotOffsetY{ 0 };
}CHARACTER_AVATAR;

/* character.json 하나의 내용 */
typedef struct Character_Data
{
	string						strName;		/* 캐릭터 이름 (UTF-8) */
	wstring						wstrAnimPath;	/* anim.json 전체 경로. 없으면 빈 문자열 */
	/* 캐릭터 피벗 (캔버스 좌표). 이 점이 캐릭터 위치(Pos)에 옴. 모든 레이어는 자기 sprite.json 의 피벗 대신 이 값을 씀. 기본 0,0 */
	int32						iPivotX{ 0 };
	int32						iPivotY{ 0 };
	/* 그리는 순서대로 (앞에 있는 것부터 그림 = 뒤에 깔림). 파일의 z 는 이 순번이고, 읽을 때 z 순서로 줄 세움 */
	vector<CHARACTER_AVATAR>	vecAvatars;
}CHARACTER_DATA;

class ENGINE_DLL CCharacterFile
{
public:
	/* 실패하면 false, tOutData 는 건드리지 않음. pOutError 에 사람이 읽을 이유 (UTF-8) */
	static bool		Load(const wstring& wstrJsonPath, CHARACTER_DATA& tOutData, string* pOutError = nullptr);
	/* 부위가 END 인 레이어가 있으면 저장하지 않고 false */
	static bool		Save(const wstring& wstrJsonPath, const CHARACTER_DATA& tData, string* pOutError = nullptr);

public:
	/* "avatar" 묶음 ( { "Skin" : [ ... ], "Hair" : [ ... ] } ) 만 읽고 씀. Load / Save 도 이 둘을 부름 */
	/* character.json 이 아닌 파일에 같은 묶음이 들어가도 그 json 조각을 넘겨서 그대로 쓸 수 있음 */
	/* wstrJsonDir : 그 json 파일이 있는 폴더 (sprite 경로의 기준). 실패하면 false, vecOutAvatars 는 건드리지 않음 */
	static bool		Read_Avatars(const nlohmann::json& tAvatarJson, const wstring& wstrJsonDir, vector<CHARACTER_AVATAR>& vecOutAvatars, string* pOutError = nullptr);
	/* 부위가 END 인 레이어가 있으면 쓰지 않고 false */
	static bool		Write_Avatars(nlohmann::ordered_json& tOutAvatarJson, const vector<CHARACTER_AVATAR>& vecAvatars, const wstring& wstrJsonDir, string* pOutError = nullptr);
};

NS_END
