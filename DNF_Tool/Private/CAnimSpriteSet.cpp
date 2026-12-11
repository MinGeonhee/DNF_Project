#include "pch.h"
#include "CAnimSpriteSet.h"

#include "CSpriteSheet.h"
#include "CTexture.h"

USING(Tool)

namespace
{
	const string SHEET_SUFFIX_FIRST = "_0.png";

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

	// 시트 한 장의 픽셀 크기 (UV 계산용)
	Float2 Get_SheetSize(ID3D11ShaderResourceView* pSRV)
	{
		ComPtr<ID3D11Resource> pResource;
		pSRV->GetResource(pResource.GetAddressOf());
		ComPtr<ID3D11Texture2D> pTexture2D;
		if (FAILED(pResource.As(&pTexture2D)))
			return Float2(1.f, 1.f);

		D3D11_TEXTURE2D_DESC tDesc{};
		pTexture2D->GetDesc(&tDesc);
		return Float2(static_cast<float>(tDesc.Width), static_cast<float>(tDesc.Height));
	}

	// json에 적힌 그대로의 프레임 (픽셀). 시트 크기를 알아야 UV로 바꿀 수 있어 잠깐 들고 있는다
	struct RAW_FRAME
	{
		bool	bValid{ false };	// false = 빈 프레임 (null)
		int32_t	iSheet{ 0 };
		int32_t	iSrcX{ 0 }, iSrcY{ 0 }, iSrcW{ 0 }, iSrcH{ 0 };
		int32_t	iOriginX{ 0 }, iOriginY{ 0 };
	};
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
	vector<RAW_FRAME> vecRawFrames;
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
			RAW_FRAME tOut;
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
					return Fail(std::to_string(vecRawFrames.size()) + "번 프레임의 sheet 번호가 범위를 벗어났습니다");
			}
			vecRawFrames.push_back(tOut);
		}
	}
	catch (const json::exception& tException)
	{
		return Fail(string("json 형식 오류: ") + tException.what());
	}

	if (vecRawFrames.empty())
		return Fail("프레임이 없습니다");
	if (vecSheetNames.empty())
		return Fail("시트가 없습니다");

	// 2) 시트 텍스처 올리기 (json과 같은 폴더 기준).
	// 엔진 CTexture는 "<앞부분>_%d.png" 꼴 하나로 여러 장을 읽으므로, 시트 이름이 패커 규칙(<이름>_0.png, _1.png ...)인지 확인한다
	const string& strFirst = vecSheetNames.front();
	if (strFirst.size() <= SHEET_SUFFIX_FIRST.size() || 0 != strFirst.compare(strFirst.size() - SHEET_SUFFIX_FIRST.size(), SHEET_SUFFIX_FIRST.size(), SHEET_SUFFIX_FIRST))
		return Fail("시트 이름이 <이름>_0.png 꼴이 아닙니다: " + strFirst);

	const string strPrefix = strFirst.substr(0, strFirst.size() - SHEET_SUFFIX_FIRST.size());
	for (size_t i = 0; i < vecSheetNames.size(); ++i)
	{
		if (vecSheetNames[i] != strPrefix + "_" + std::to_string(i) + ".png")
			return Fail("시트 이름이 번호 순서(<이름>_번호.png)가 아닙니다: " + vecSheetNames[i]);

		// CTexture::Create는 실패하면 메시지 박스를 띄우므로 미리 걸러 낸다.
		// 경로를 서식 문자열로 쓰므로(wsprintf) '%'가 들어간 경로도 막는다
		const path tSheetPath = tJsonPath.parent_path() / Utf8_To_Wide(vecSheetNames[i]);
		if (!exists(tSheetPath) || wstring::npos != tSheetPath.wstring().find(L'%'))
			return Fail("시트 파일이 없거나 경로에 '%'가 있습니다: " + vecSheetNames[i]);
	}

	const wstring wstrPattern = (tJsonPath.parent_path() / (Utf8_To_Wide(strPrefix) + L"_%d.png")).wstring();
	CTexture* pTexture = CTexture::Create(wstrPattern, static_cast<uint32>(vecSheetNames.size()), m_pDevice, m_pContext);
	if (nullptr == pTexture)
		return Fail("시트를 읽지 못했습니다: " + strFirst);

	// 3) 엔진 CSpriteSheet에 넘길 값 만들기: 픽셀 영역 -> UV, origin - pivot -> 기준점에서의 거리 (FORMAT.md 1절)
	vector<Float2> vecSheetSizes;
	for (uint32 i = 0; i < pTexture->Get_TextureCnt(); ++i)
		vecSheetSizes.push_back(Get_SheetSize(pTexture->GetShaderResourceView(i)));

	CSpriteSheet::PROTO_DESC tSheetDesc;
	tSheetDesc.pTexture = pTexture;
	for (const RAW_FRAME& tRaw : vecRawFrames)
	{
		SPRITE_FRAME tFrame;
		if (tRaw.bValid)
		{
			const Float2& vSheetSize = vecSheetSizes[static_cast<size_t>(tRaw.iSheet)];
			tFrame.isValid = true;
			tFrame.iSheet = static_cast<uint32>(tRaw.iSheet);
			tFrame.vUVRect = Float4(tRaw.iSrcX / vSheetSize.x, tRaw.iSrcY / vSheetSize.y,
				(tRaw.iSrcX + tRaw.iSrcW) / vSheetSize.x, (tRaw.iSrcY + tRaw.iSrcH) / vSheetSize.y);
			tFrame.vSize = Float2(static_cast<float>(tRaw.iSrcW), static_cast<float>(tRaw.iSrcH));
			tFrame.vOffset = Float2(static_cast<float>(tRaw.iOriginX - iPivotX), static_cast<float>(tRaw.iOriginY - iPivotY));
		}
		tSheetDesc.vecFrames.push_back(tFrame);
	}

	CSpriteSheet* pSheet = CSpriteSheet::Create(m_pDevice, m_pContext, &tSheetDesc);
	Safe_Release(pTexture);		// 시트가 AddRef 했다
	if (nullptr == pSheet)
		return Fail("스프라이트 시트를 만들지 못했습니다");

	// 4) 모두 성공: 교체
	Safe_Release(m_pSheet);
	m_pSheet = pSheet;
	m_strName = strName;
	m_iCanvasWidth = iCanvasW;
	m_iCanvasHeight = iCanvasH;
	m_iPivotX = iPivotX;
	m_iPivotY = iPivotY;
	Set_PivotOffset(m_iPivotOffsetX, m_iPivotOffsetY);	// 새 시트는 보정이 0이라 다시 넣는다

	return true;
}

void CAnimSpriteSet::Unload()
{
	Safe_Release(m_pSheet);
	m_strName.clear();
}

int32_t CAnimSpriteSet::Get_FrameCount() const
{
	return nullptr != m_pSheet ? static_cast<int32_t>(m_pSheet->Get_FrameCnt()) : 0;
}

bool CAnimSpriteSet::Is_EmptyFrame(int32_t iIndex) const
{
	return iIndex >= 0 && iIndex < Get_FrameCount() && nullptr == m_pSheet->Get_Frame(static_cast<uint32>(iIndex));
}

void CAnimSpriteSet::Set_PivotOffset(int32_t iX, int32_t iY)
{
	m_iPivotOffsetX = iX;
	m_iPivotOffsetY = iY;
	if (nullptr != m_pSheet)
		m_pSheet->Set_PivotOffset(Float2(static_cast<float>(iX), static_cast<float>(iY)));
}

bool CAnimSpriteSet::Build_DrawCmd(int32_t iIndex, float fPivotX, float fPivotY, bool bFlip, TOOL_SPRITE_DRAW& tOutDraw) const
{
	if (nullptr == m_pSheet || iIndex < 0)
		return false;

	const SPRITE_FRAME* pFrame = m_pSheet->Get_Frame(static_cast<uint32>(iIndex));
	if (nullptr == pFrame)
		return false;

	// 주인의 월드: 피벗 위치에 서 있고, 툴 월드는 y 아래가 +라 y를 뒤집는다 (엔진 계산은 y 위가 +).
	// 반전은 x 크기 -1 (피벗 세로선 기준으로 뒤집힌다)
	Float4x4 matOwner{};
	XMStoreFloat4x4(&matOwner, XMMatrixScaling(bFlip ? -1.f : 1.f, -1.f, 1.f) * XMMatrixTranslation(fPivotX, fPivotY, 0.f));

	tOutDraw.pSRV = m_pSheet->Get_Texture()->GetShaderResourceView(pFrame->iSheet);
	tOutDraw.vUVRect = pFrame->vUVRect;
	tOutDraw.matWorld = m_pSheet->Get_FrameWorld(*pFrame, matOwner);
	return true;
}

void CAnimSpriteSet::Free()
{
	__super::Free();

	Safe_Release(m_pSheet);
}

CAnimSpriteSet* CAnimSpriteSet::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
	return new CAnimSpriteSet(pDevice, pContext);
}
