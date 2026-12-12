#pragma once

// 원작 NPK 안의 IMG → 시트 PNG + <이름>.sprite.json (FORMAT.md 1절).
// UI는 모르고 패킹만 한다 (화면은 CPackTool). NPK, IMG 형식 해석은 CNpkSource가 한다.
//
// 입력: NPK 파일 + 그 안의 IMG 번호들
// 출력: <출력폴더>/<IMG이름>.sprite.json + <IMG이름>_<장>.png (같은 폴더)

#include <string>
#include <vector>

#include "CNpkSource.h"		// NPK_IMG_DATA (Get_CommonRect)

NS_BEGIN(Tool)

// 캔버스 좌표의 네모
struct PACK_RECT
{
	int32_t     iX{ 0 };
	int32_t     iY{ 0 };
	int32_t     iWidth{ 0 };
	int32_t     iHeight{ 0 };
};

// 여백 제거 방식 = 프레임 하나가 차지하는 "칸"을 어떻게 잡는가. 칸 밖으로 나가는 그림은 잘린다
enum class PACK_TRIM
{
	CANVAS,     // 안 함: 칸 = 캔버스 전체 (예: 500x500). 모든 칸이 같은 크기
	FRAME,      // 프레임마다: 칸 = 그 프레임의 그림 조각. 용량이 가장 작다
	COMMON,     // 공통 영역: 칸 = 모든 프레임의 그림을 다 덮는 가장 작은 네모. 모든 칸이 같은 크기이고 프레임끼리 위치가 맞는다
	CUSTOM,     // 직접 지정: 칸 = 캔버스 가운데를 중심으로 한 (가로 x 세로)
};

// 시트의 한 줄 안에서 높이가 다른 칸을 어디에 맞추는가 (시트 PNG의 모양만 바뀐다. 화면에 그려지는 위치는 같다)
enum class PACK_VALIGN { TOP, CENTER, BOTTOM };

struct SPRITE_PACK_DESC
{
	wstring						wstrNpkPath;
	std::vector<int32_t>		vecNpkEntries;			// 패킹할 IMG (NPK 안 파일 번호, CNpkSource)
	wstring						wstrOutputDir;
	int32_t						iPivotX{ 250 };			// 캔버스 안 발밑 위치. 음수면 캔버스 가운데
	int32_t						iPivotY{ 323 };
	int32_t						iPageSize{ 2048 };		// 시트 한 장의 가로, 세로 최대 크기. 넘치면 다음 장
	int32_t						iPadding{ 2 };			// 프레임 사이 간격 (점 샘플링 번짐 방지)
	PACK_TRIM                   eTrim{ PACK_TRIM::FRAME };
	int32_t                     iCustomWidth{ 500 };    // eTrim == CUSTOM일 때 칸 크기
	int32_t                     iCustomHeight{ 500 };
	PACK_VALIGN                 eVAlign{ PACK_VALIGN::TOP };
	// true: 시트로 묶지 않고 칸마다 PNG 하나 (<출력폴더>/<IMG이름>/frame_NNN.png). sprite.json은 PNG 하나를 시트 한 장으로 적는다
	bool						bSeparatePng{ false };
};

struct SPRITE_PACK_REPORT
{
	int32_t						iSucceeded{ 0 };		// 성공한 IMG 수
	int32_t						iFailed{ 0 };
	std::vector<std::string>	vecLines;				// 결과 로그 (UTF-8, IMG마다 한 줄)
};

class CSpritePacker final
{
public:
	static constexpr int32_t	MIN_PAGE_SIZE	= 64;
	static constexpr int32_t	MAX_PAGE_SIZE	= 16384;	// D3D11 텍스처 최대 크기
	static constexpr int32_t	MAX_PADDING		= 64;

	// 고른 IMG마다 패킹한다. 한 IMG가 실패해도 나머지는 계속한다. PNG 쓰기(WIC)에 COM 초기화가 필요하다
	static SPRITE_PACK_REPORT	Pack(const SPRITE_PACK_DESC& tDesc);

	// 몸체 IMG(NPK 안 파일 번호)에서 발밑 위치(피벗 후보)를 잰다. x = 캔버스 가로 가운데, y = 가장 앞 번호 프레임의 맨 아래 불투명 픽셀 바로 아래(발끝).
	// 몸체가 아닌 파츠(상의, 무기)에는 쓰지 않는다 (맨 아래 픽셀이 발이 아니다). 실패하면 strOutError에 이유
	static bool					Find_FootPivot(const wstring& wstrNpkPath, int32_t iNpkEntry, int32_t& iOutX, int32_t& iOutY, std::string& strOutError);
	// 같은 일을 이미 패킹해 둔 sprite.json(+ 시트 PNG)으로 한다. Character 탭이 스킨 레이어에서 캐릭터 피벗을 잡을 때 쓴다
	static bool                 Find_FootPivotInSprite(const wstring& wstrSpriteJsonPath, int32_t& iOutX, int32_t& iOutY, std::string& strOutError);

	// 프레임 하나의 칸 (캔버스 좌표). 패킹과 미리보기가 같은 계산을 쓴다.
	// tCommon: Get_CommonRect 결과, tFrame: 그 프레임의 그림 조각 (캔버스 안 위치와 크기)
	static PACK_RECT            Get_CellRect(const SPRITE_PACK_DESC& tDesc, int32_t iCanvasWidth, int32_t iCanvasHeight, const PACK_RECT& tCommon, const PACK_RECT& tFrame);
	// 모든 프레임의 그림을 다 덮는 가장 작은 네모. 프레임이 없으면 크기 0
	static PACK_RECT            Get_CommonRect(const NPK_IMG_DATA& tData);

	CSpritePacker() = delete;
};

NS_END
