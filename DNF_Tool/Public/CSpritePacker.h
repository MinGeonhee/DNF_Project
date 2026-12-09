#pragma once

// Rabi(Npk Extractor Rabi) 출력 → 시트 PNG + <이름>.sprite.json (FORMAT.md 1절).
// 외부 AnimPacker.exe(명령줄)를 툴로 옮긴 것. UI는 모르고 패킹만 한다 (화면은 CPackTool).
//
// 입력: IMG 하나 = 폴더 하나. 이미지와 위치 정보 파일이 같은 폴더에 있다.
//   A) sheet.png + sheet_layout.txt          (Rabi "가로 시트")
//   B) frame_NNN.png + trim_offsets.txt      (Rabi "개별 PNG")
// Rabi 출력 형식에 기대는 코드는 이 파일(.cpp의 Load_*)에만 둔다. Rabi 출력이 바뀌면 여기만 고친다.
// 출력: <출력폴더>/<IMG이름>.sprite.json + <IMG이름>_<장>.png (같은 폴더)

#include <string>
#include <vector>

NS_BEGIN(Tool)

struct SPRITE_PACK_DESC
{
	std::vector<wstring>		vecInputDirs;			// IMG 폴더들 (폴더 이름 끝의 .img는 이름에서 뺀다)
	wstring						wstrOutputDir;
	int32_t						iPivotX{ 250 };			// 캔버스 안 발밑 위치. 음수면 캔버스 가운데
	int32_t						iPivotY{ 323 };
	int32_t						iPageSize{ 2048 };		// 시트 한 장의 가로, 세로 최대 크기. 넘치면 다음 장
	int32_t						iPadding{ 2 };			// 프레임 사이 간격 (점 샘플링 번짐 방지)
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

	// 입력 폴더마다 패킹한다. 한 IMG가 실패해도 나머지는 계속한다. PNG 읽기, 쓰기(WIC)에 COM 초기화가 필요하다
	static SPRITE_PACK_REPORT	Pack(const SPRITE_PACK_DESC& tDesc);

	// 몸체 IMG 폴더에서 발밑 위치(피벗 후보)를 잰다. x = 캔버스 가로 가운데, y = 가장 앞 번호 프레임의 맨 아래 불투명 픽셀 바로 아래(발끝).
	// 몸체가 아닌 파츠(상의, 무기)에는 쓰지 않는다 (맨 아래 픽셀이 발이 아니다). 실패하면 strOutError에 이유
	static bool					Find_FootPivot(const wstring& wstrInputDir, int32_t& iOutX, int32_t& iOutY, std::string& strOutError);

	CSpritePacker() = delete;
};

NS_END
