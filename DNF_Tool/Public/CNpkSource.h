#pragma once

// NPK 파일 하나를 열어 들고, 안의 IMG를 "RGBA 이미지 + 프레임 위치"로 풀어 준다.
// 원작 파일 형식(NPK, IMG Ver2 / 4 / 5 / 6)은 가져온 코드(NpkFile, ImgFile, 필터 14. Npk)가 해석하고,
// 이 클래스는 그 결과를 툴이 쓰는 모양으로 바꾸기만 한다. 패킹은 모른다 (CSpritePacker가 이 결과를 받는다).

#include <memory>
#include <string>
#include <vector>

class NpkFile;	// 가져온 코드 (이름 규칙 예외)

NS_BEGIN(Tool)

// RGBA 8비트 이미지 (한 줄 = 가로 × 4바이트, 줄 사이 여백 없음)
struct NPK_IMAGE
{
	int32_t					iWidth{ 0 };
	int32_t					iHeight{ 0 };
	std::vector<uint8_t>	vecRGBA;
};

// 프레임 하나: 픽셀은 pSource의 (iSrcX, iSrcY, iWidth, iHeight) 영역.
// Ver5는 여러 프레임이 큰 텍스처 한 장을 나눠 쓰고, 링크 프레임은 원본 프레임과 같은 이미지를 가리킨다
struct NPK_FRAME
{
	int32_t						iIndex{ -1 };		// 원작 프레임 번호
	std::shared_ptr<NPK_IMAGE>	pSource;
	int32_t						iSrcX{ 0 };
	int32_t						iSrcY{ 0 };
	int32_t						iWidth{ 0 };
	int32_t						iHeight{ 0 };
	int32_t						iLeft{ 0 };			// 캔버스 안에서 이 조각이 놓이는 위치
	int32_t						iTop{ 0 };
};

struct NPK_IMG_DATA
{
	std::string				strName;				// NPK 안 경로의 파일 이름에서 .img를 뺀 것 (UTF-8). 예: ik_body0000
	int32_t					iVersion{ 0 };
	int32_t					iCanvasWidth{ 0 };
	int32_t					iCanvasHeight{ 0 };
	int32_t					iFrameCount{ 0 };		// 원작 프레임 수 (빈 번호 포함)
	std::vector<NPK_FRAME>	vecFrames;				// 그림이 있는 프레임만 (번호 순)
};

// IMG 목록에 보여 줄 요약 (프레임 표만 읽고 픽셀은 풀지 않는다)
struct NPK_IMG_INFO
{
	bool					bSupported{ false };	// false면 strReason에 이유 (Ver1, IMG가 아님 등)
	std::string				strReason;
	int32_t					iVersion{ 0 };
	int32_t					iFrameCount{ 0 };
	int32_t					iPaletteCount{ 0 };
};

class CNpkSource final
{
public:
	CNpkSource();
	~CNpkSource();
	CNpkSource(const CNpkSource&) = delete;
	CNpkSource& operator=(const CNpkSource&) = delete;

	// 실패하면 false, strOutError에 이유 (UTF-8)
	bool				Open(const wstring& wstrNpkPath, std::string& strOutError);

	// NPK 안의 파일들 (IMG가 아닌 것도 섞여 있다. 번호는 NPK에 적힌 순서)
	int32_t				Get_EntryCount() const;
	const std::string&	Get_EntryPath(int32_t iEntry) const;	// 예: sprite/character/.../ik_body0000.img
	bool				Is_Img(int32_t iEntry) const;			// 이름이 .img로 끝나는지
	// IMG 하나의 요약. 그 IMG 데이터를 파일에서 읽으므로 필요한 줄만 부른다 (목록에 보이는 줄)
	NPK_IMG_INFO		Get_ImgInfo(int32_t iEntry);

	// IMG 하나를 푼다. iPalette: Ver6의 팔레트 번호 (범위 밖이면 0번). 실패하면 false
	bool				Load_Img(int32_t iEntry, int32_t iPalette, NPK_IMG_DATA& tOutData, std::string& strOutError);

private:
	std::unique_ptr<NpkFile>	m_pNpk;
};

NS_END
