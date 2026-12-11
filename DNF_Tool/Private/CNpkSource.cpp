#include "pch.h"
#include "CNpkSource.h"

#include "NpkFile.h"
#include "ImgFile.h"
#include "Inflate.h"

#include "DirectXTex.h"

#include <cassert>

USING(Tool)

namespace
{
#ifdef _DEBUG
	// 가져온 zlib 해제 코드가 제대로 옮겨졌는지: 고정 입력을 풀어 기대 글자와 비교한다 (Debug에서 NPK를 처음 열 때 한 번)
	bool Check_Inflate()
	{
		static constexpr uint8_t COMPRESSED[] = {
			0x78,0xDA,0x73,0xF1,0x73,0x8B,0x0F,0xC9,0xCF,0xCF,0x51,0xC8,0xCC,0x4B,0xCB,0x49,0x2C,0x49,0x55,0x28,0x4E,0xCD,0x49,0x53,0x48,0xCE,0x48,
			0x4D,0xCE,0xB6,0x52,0x48,0x4C,0x4A,0x46,0x46,0x0A,0x06,0x86,0x46,0xC6,0x26,0xA6,0x66,0xE6,0x16,0x96,0x48,0x4C,0x00,0xEC,0x76,0x14,0x33 };
		static constexpr char EXPECTED[] = "DNF_Tool inflate self check: abcabcabcabcabc 0123456789 0123456789";

		std::vector<uint8_t> vecOut;
		return ZlibInflate(COMPRESSED, sizeof(COMPRESSED), vecOut)
			&& vecOut.size() == sizeof(EXPECTED) - 1
			&& 0 == memcmp(vecOut.data(), EXPECTED, vecOut.size());
	}
#endif

	// "sprite/character/.../ik_body0000.img" → "ik_body0000"
	std::string Make_ImgName(const std::string& strEntryPath)
	{
		const size_t iSlash = strEntryPath.find_last_of("/\\");
		std::string strName = std::string::npos == iSlash ? strEntryPath : strEntryPath.substr(iSlash + 1);
		if (strName.size() > 4 && 0 == _stricmp(strName.c_str() + strName.size() - 4, ".img"))
			strName.resize(strName.size() - 4);
		return strName;
	}

	// 가져온 코드가 돌려준 텍스처 한 장을 RGBA로 바꾼다.
	// BGRA8은 R, B만 바꾸고, BC 블록(DXT1 / 3 / 5, BC7)은 DirectXTex로 CPU에서 푼다 (뷰어는 GPU로 풀었다)
	std::shared_ptr<NPK_IMAGE> Convert_ToRGBA(const TextureView& tView, std::string& strOutError)
	{
		auto pImage = std::make_shared<NPK_IMAGE>();
		pImage->iWidth = tView.texWidth;
		pImage->iHeight = tView.texHeight;
		const size_t iRowBytes = static_cast<size_t>(tView.texWidth) * 4;
		pImage->vecRGBA.resize(iRowBytes * tView.texHeight);

		if (TexFormat::BGRA8 == tView.format)
		{
			for (int32_t iRow = 0; iRow < tView.texHeight; ++iRow)
			{
				const uint8_t* pSrc = tView.data + static_cast<size_t>(iRow) * tView.rowPitch;
				uint8_t* pDst = &pImage->vecRGBA[iRow * iRowBytes];
				for (int32_t iCol = 0; iCol < tView.texWidth; ++iCol)
				{
					pDst[iCol * 4 + 0] = pSrc[iCol * 4 + 2];
					pDst[iCol * 4 + 1] = pSrc[iCol * 4 + 1];
					pDst[iCol * 4 + 2] = pSrc[iCol * 4 + 0];
					pDst[iCol * 4 + 3] = pSrc[iCol * 4 + 3];
				}
			}
			return pImage;
		}

		DirectX::Image tBlocks{};
		tBlocks.width = static_cast<size_t>(tView.texWidth);
		tBlocks.height = static_cast<size_t>(tView.texHeight);
		switch (tView.format)
		{
		case TexFormat::BC1: tBlocks.format = DXGI_FORMAT_BC1_UNORM; break;
		case TexFormat::BC2: tBlocks.format = DXGI_FORMAT_BC2_UNORM; break;
		case TexFormat::BC3: tBlocks.format = DXGI_FORMAT_BC3_UNORM; break;
		default:			 tBlocks.format = DXGI_FORMAT_BC7_UNORM; break;
		}
		tBlocks.rowPitch = tView.rowPitch;
		tBlocks.slicePitch = static_cast<size_t>(tView.rowPitch) * (tView.texHeight / 4);
		tBlocks.pixels = const_cast<uint8_t*>(tView.data);	// DirectXTex가 읽기만 한다

		DirectX::ScratchImage tDecoded;
		if (FAILED(DirectX::Decompress(tBlocks, DXGI_FORMAT_R8G8B8A8_UNORM, tDecoded)))
		{
			strOutError = "압축 텍스처(BC)를 풀 수 없음";
			return nullptr;
		}
		const DirectX::Image* pDecoded = tDecoded.GetImage(0, 0, 0);
		for (int32_t iRow = 0; iRow < tView.texHeight; ++iRow)
			memcpy(&pImage->vecRGBA[iRow * iRowBytes], pDecoded->pixels + iRow * pDecoded->rowPitch, iRowBytes);
		return pImage;
	}
}

CNpkSource::CNpkSource() = default;
CNpkSource::~CNpkSource() = default;

bool CNpkSource::Open(const wstring& wstrNpkPath, std::string& strOutError)
{
	assert(Check_Inflate());

	auto pNpk = std::make_unique<NpkFile>();
	if (!pNpk->Open(std::filesystem::path(wstrNpkPath), strOutError))
		return false;

	m_pNpk = std::move(pNpk);
	return true;
}

int32_t CNpkSource::Get_EntryCount() const
{
	return nullptr == m_pNpk ? 0 : static_cast<int32_t>(m_pNpk->Entries().size());
}

const std::string& CNpkSource::Get_EntryPath(int32_t iEntry) const
{
	return m_pNpk->Entries()[static_cast<size_t>(iEntry)].name;
}

bool CNpkSource::Is_Img(int32_t iEntry) const
{
	const std::string& strPath = Get_EntryPath(iEntry);
	return strPath.size() > 4 && 0 == _stricmp(strPath.c_str() + strPath.size() - 4, ".img");
}

NPK_IMG_INFO CNpkSource::Get_ImgInfo(int32_t iEntry)
{
	NPK_IMG_INFO tInfo;
	if (nullptr == m_pNpk || iEntry < 0 || iEntry >= Get_EntryCount())
	{
		tInfo.strReason = "NPK 안에 없는 번호";
		return tInfo;
	}

	std::vector<uint8_t> vecData;
	ImgFile tImg;
	if (!m_pNpk->ReadEntry(static_cast<size_t>(iEntry), vecData, tInfo.strReason) || !tImg.Parse(std::move(vecData), tInfo.strReason))
		return tInfo;

	tInfo.bSupported = true;
	tInfo.iVersion = tImg.Version();
	tInfo.iFrameCount = static_cast<int32_t>(tImg.Frames().size());
	tInfo.iPaletteCount = tImg.PaletteCount();
	return tInfo;
}

bool CNpkSource::Load_Img(int32_t iEntry, int32_t iPalette, NPK_IMG_DATA& tOutData, std::string& strOutError)
{
	if (nullptr == m_pNpk || iEntry < 0 || iEntry >= Get_EntryCount())
	{
		strOutError = "NPK 안에 없는 번호";
		return false;
	}

	std::vector<uint8_t> vecData;
	if (!m_pNpk->ReadEntry(static_cast<size_t>(iEntry), vecData, strOutError))
		return false;

	ImgFile tImg;
	if (!tImg.Parse(std::move(vecData), strOutError))
		return false;
	tImg.SetPaletteIndex(iPalette);		// 범위 밖이면 무시되어 0번 그대로

	NPK_IMG_DATA tData;
	tData.strName = Make_ImgName(Get_EntryPath(iEntry));
	tData.iVersion = tImg.Version();
	tData.iFrameCount = static_cast<int32_t>(tImg.Frames().size());

	// 같은 그림은 한 번만 푼다: Ver5는 큰 텍스처 한 장(key), Ver2 / 4 / 6은 링크가 가리키는 원본 프레임 번호
	std::map<uint64_t, std::shared_ptr<NPK_IMAGE>> mapDdsImages;
	std::map<int32_t, std::shared_ptr<NPK_IMAGE>> mapFrameImages;

	for (int32_t i = 0; i < tData.iFrameCount; ++i)
	{
		// 링크 프레임은 위치, 크기도 원본 프레임 것을 쓴다 (뷰어 Export.cpp의 FrameRect와 같은 규칙)
		const int32_t iReal = tImg.ResolveLink(i);
		if (iReal < 0)
			continue;	// 빈 번호로 둔다
		const ImgFrame& tFrame = tImg.Frames()[static_cast<size_t>(iReal)];

		// 반환된 data 포인터는 다음 GetFrameTexture 전까지만 유효하다. 이 반복 안에서 바로 복사한다
		TextureView tView;
		std::string strFrameError;
		if (!tImg.GetFrameTexture(i, tView, strFrameError))
		{
			// 빈 프레임: 원작은 그림이 없는 번호를 1x1짜리로 채워 두는데, 데이터가 없거나(길이 0) 풀리지 않는 조각(4바이트)이다.
			// 그래서 "1x1 이하인데 풀기에 실패한 프레임"은 오류가 아니라 빈 프레임으로 본다.
			// 프레임으로 넣지 않고 번호만 센다 → sprite.json에서 null
			if (tFrame.width <= 1 && tFrame.height <= 1)
				continue;
			strOutError = "frame_" + std::to_string(i) + ": " + strFrameError;
			return false;
		}
		if (tView.right <= tView.left || tView.bottom <= tView.top)
			continue;

		std::shared_ptr<NPK_IMAGE>& pImage = 0 != tView.key ? mapDdsImages[tView.key] : mapFrameImages[iReal];
		if (nullptr == pImage)
		{
			pImage = Convert_ToRGBA(tView, strOutError);
			if (nullptr == pImage)
				return false;
		}

		NPK_FRAME tOut;
		tOut.iIndex = i;
		tOut.pSource = pImage;
		tOut.iSrcX = tView.left;
		tOut.iSrcY = tView.top;
		tOut.iWidth = tView.right - tView.left;
		tOut.iHeight = tView.bottom - tView.top;
		tOut.iLeft = tFrame.x;
		tOut.iTop = tFrame.y;
		tData.vecFrames.push_back(tOut);

		tData.iCanvasWidth = (std::max)(tData.iCanvasWidth, tFrame.canvasW);
		tData.iCanvasHeight = (std::max)(tData.iCanvasHeight, tFrame.canvasH);
	}

	tOutData = std::move(tData);
	return true;
}
