#include "pch.h"
#include "CAnimSpriteSet.h"

#include "CTexture.h"

USING(Tool)

namespace
{
	wstring Utf8_To_Wide(const string& strText)
	{
		if (strText.empty())
			return wstring();

		const int32_t iLength = MultiByteToWideChar(CP_UTF8, 0, strText.data(), static_cast<int32_t>(strText.size()), nullptr, 0);
		wstring wstrResult(static_cast<size_t>(iLength), L'\0');
		MultiByteToWideChar(CP_UTF8, 0, strText.data(), static_cast<int32_t>(strText.size()), wstrResult.data(), iLength);
		return wstrResult;
	}

	// [a, b] 정수 배열 두 칸 읽기 (canvas, pivot, origin)
	void Read_Int2(const json& tArray, int32_t& iOutA, int32_t& iOutB)
	{
		iOutA = tArray.at(0).get<int32_t>();
		iOutB = tArray.at(1).get<int32_t>();
	}
}

CAnimSpriteSet::CAnimSpriteSet(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: m_pDevice(pDevice)
	, m_pContext(pContext)
{
}

bool CAnimSpriteSet::Load(const wstring& wstrJsonPath, string* pOutError)
{
	auto Fail = [pOutError](const string& strError)
		{
			if (nullptr != pOutError)
				*pOutError = strError;
			return false;
		};

	const path tJsonPath(wstrJsonPath);
	if (!exists(tJsonPath))
		return Fail("파일이 없습니다");

	// 1) json 해석: 실패하면 아무것도 바꾸지 않는다
	string strName;
	int32_t iCanvasW = 0, iCanvasH = 0, iPivotX = 0, iPivotY = 0;
	vector<string> vecSheetNames;
	vector<FRAME> vecFrames;
	try
	{
		std::ifstream tFile(tJsonPath);
		const json tRoot = json::parse(tFile);

		strName = tRoot.value("name", string());
		Read_Int2(tRoot.at("canvas"), iCanvasW, iCanvasH);
		Read_Int2(tRoot.at("pivot"), iPivotX, iPivotY);
		for (const json& tSheet : tRoot.at("sheets"))
			vecSheetNames.push_back(tSheet.get<string>());

		for (const json& tFrame : tRoot.at("frames"))
		{
			FRAME tOut;
			if (!tFrame.is_null())
			{
				const json& tSrc = tFrame.at("src");
				tOut.bValid = true;
				tOut.iSheet = tFrame.at("sheet").get<int32_t>();
				tOut.iSrcX = tSrc.at(0).get<int32_t>();
				tOut.iSrcY = tSrc.at(1).get<int32_t>();
				tOut.iSrcW = tSrc.at(2).get<int32_t>();
				tOut.iSrcH = tSrc.at(3).get<int32_t>();
				Read_Int2(tFrame.at("origin"), tOut.iOriginX, tOut.iOriginY);

				if (tOut.iSheet < 0 || tOut.iSheet >= static_cast<int32_t>(vecSheetNames.size()))
					return Fail(std::to_string(vecFrames.size()) + "번 프레임의 sheet 번호가 범위를 벗어났습니다");
			}
			vecFrames.push_back(tOut);
		}
	}
	catch (const json::exception& tException)
	{
		return Fail(string("json 형식 오류: ") + tException.what());
	}

	if (vecFrames.empty())
		return Fail("프레임이 없습니다");

	// 2) 시트 텍스처 올리기 (json과 같은 폴더 기준)
	vector<SHEET> vecSheets;
	for (const string& strSheetName : vecSheetNames)
	{
		const path tSheetPath = tJsonPath.parent_path() / Utf8_To_Wide(strSheetName);
		const wstring wstrSheetPath = tSheetPath.wstring();

		// CTexture::Create는 실패하면 메시지 박스를 띄우므로 미리 걸러 낸다.
		// 경로를 서식 문자열로 쓰므로(wsprintf) '%'가 들어간 경로도 막는다
		if (!exists(tSheetPath) || wstring::npos != wstrSheetPath.find(L'%'))
		{
			Release_Sheets(vecSheets);
			return Fail("시트 파일이 없거나 경로에 '%'가 있습니다: " + strSheetName);
		}

		SHEET tSheet;
		tSheet.pTexture = CTexture::Create(wstrSheetPath, 1, m_pDevice, m_pContext);
		if (nullptr == tSheet.pTexture)
		{
			Release_Sheets(vecSheets);
			return Fail("시트를 읽지 못했습니다: " + strSheetName);
		}
		tSheet.pSRV = tSheet.pTexture->GetShaderResourceView(0);

		// UV 계산에 시트 크기가 필요하다
		ComPtr<ID3D11Resource> pResource;
		tSheet.pSRV->GetResource(pResource.GetAddressOf());
		ComPtr<ID3D11Texture2D> pTexture2D;
		if (SUCCEEDED(pResource.As(&pTexture2D)))
		{
			D3D11_TEXTURE2D_DESC tDesc{};
			pTexture2D->GetDesc(&tDesc);
			tSheet.fWidth = static_cast<float>(tDesc.Width);
			tSheet.fHeight = static_cast<float>(tDesc.Height);
		}
		vecSheets.push_back(tSheet);
	}

	// 3) 모두 성공: 교체
	Release_Sheets(m_vecSheets);
	m_vecSheets = std::move(vecSheets);
	m_vecFrames = std::move(vecFrames);
	m_strName = strName;
	m_iCanvasWidth = iCanvasW;
	m_iCanvasHeight = iCanvasH;
	m_iPivotX = iPivotX;
	m_iPivotY = iPivotY;

	return true;
}

void CAnimSpriteSet::Unload()
{
	Release_Sheets(m_vecSheets);
	m_vecFrames.clear();
	m_strName.clear();
}

bool CAnimSpriteSet::Get_Frame(int32_t iIndex, ANIM_SPRITE_FRAME& tOutFrame) const
{
	if (iIndex < 0 || iIndex >= Get_FrameCount())
		return false;

	const FRAME& tFrame = m_vecFrames[static_cast<size_t>(iIndex)];
	if (!tFrame.bValid)
		return false;

	const SHEET& tSheet = m_vecSheets[static_cast<size_t>(tFrame.iSheet)];
	tOutFrame.pSRV = tSheet.pSRV;
	tOutFrame.fU0 = static_cast<float>(tFrame.iSrcX) / tSheet.fWidth;
	tOutFrame.fV0 = static_cast<float>(tFrame.iSrcY) / tSheet.fHeight;
	tOutFrame.fU1 = static_cast<float>(tFrame.iSrcX + tFrame.iSrcW) / tSheet.fWidth;
	tOutFrame.fV1 = static_cast<float>(tFrame.iSrcY + tFrame.iSrcH) / tSheet.fHeight;
	tOutFrame.iWidth = tFrame.iSrcW;
	tOutFrame.iHeight = tFrame.iSrcH;
	tOutFrame.iOriginX = tFrame.iOriginX;
	tOutFrame.iOriginY = tFrame.iOriginY;
	return true;
}

bool CAnimSpriteSet::Is_EmptyFrame(int32_t iIndex) const
{
	return iIndex >= 0 && iIndex < Get_FrameCount() && !m_vecFrames[static_cast<size_t>(iIndex)].bValid;
}

bool CAnimSpriteSet::Build_DrawCmd(int32_t iIndex, float fPivotX, float fPivotY, bool bFlip, TOOL_SPRITE_DRAW& tOutDraw) const
{
	ANIM_SPRITE_FRAME tFrame;
	if (!Get_Frame(iIndex, tFrame))
		return false;

	// 피벗이 캐릭터 위치. 그림은 (origin - pivot)만큼 떨어진 곳에 src 크기로 놓는다
	const float fOffsetX = static_cast<float>(tFrame.iOriginX - m_iPivotX);
	const float fOffsetY = static_cast<float>(tFrame.iOriginY - m_iPivotY);
	const float fWidth = static_cast<float>(tFrame.iWidth);
	const float fHeight = static_cast<float>(tFrame.iHeight);

	tOutDraw.pSRV = tFrame.pSRV;
	// 반전: 피벗 세로선 기준으로 위치를 뒤집고 UV 좌우도 바꾼다
	tOutDraw.fX = bFlip ? fPivotX - (fOffsetX + fWidth) : fPivotX + fOffsetX;
	tOutDraw.fY = fPivotY + fOffsetY;
	tOutDraw.fWidth = fWidth;
	tOutDraw.fHeight = fHeight;
	tOutDraw.fU0 = bFlip ? tFrame.fU1 : tFrame.fU0;
	tOutDraw.fU1 = bFlip ? tFrame.fU0 : tFrame.fU1;
	tOutDraw.fV0 = tFrame.fV0;
	tOutDraw.fV1 = tFrame.fV1;
	return true;
}

void CAnimSpriteSet::Release_Sheets(vector<SHEET>& vecSheets)
{
	for (SHEET& tSheet : vecSheets)
		Safe_Release(tSheet.pTexture);
	vecSheets.clear();
}

void CAnimSpriteSet::Free()
{
	__super::Free();

	Release_Sheets(m_vecSheets);
}

CAnimSpriteSet* CAnimSpriteSet::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
	return new CAnimSpriteSet(pDevice, pContext);
}
