#include "pch.h"
#include "CLoader.h"
#include "CGameManager.h"
#include "CShader.h"
#include "CTexture.h"
#include "CSpriteAnimation.h"
#include "CSpriteSheet.h"
#include "CCharacter.h"

USING(Client)
USING(Engine)

namespace
{
	/* 시트 한 장의 픽셀 크기 (UV 계산용) */
	Float2 Get_SheetSize(ShaderResourceView* pSRV)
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

	/* 패커가 만든 sprite.json을 읽어 CSpriteSheet 프로토타입을 만듦 (형식 : Docs/FORMAT.md 1절). 실패하면 nullptr */
	/* TODO : 툴 CAnimSpriteSet::Load와 같은 계산. 공용 로직 자리가 생기면 그쪽으로 옮기고 툴도 같은 함수를 쓰게 할 것 */
	CSpriteSheet* Create_SpriteSheet(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, const wstring& wstrJsonPath)
	{
		const std::filesystem::path tJsonPath(wstrJsonPath);
		std::ifstream tFile(tJsonPath);
		if (!tFile.is_open())
			return nullptr;

		CTexture*		pTexture{ nullptr };
		CSpriteSheet*	pSheet{ nullptr };
		try
		{
			const json	tRoot	= json::parse(tFile);
			const json&	tSheets	= tRoot.at("sheets");
			const float	fPivotX	= tRoot.at("pivot").at(0).get<float>();
			const float	fPivotY	= tRoot.at("pivot").at(1).get<float>();

			/* 시트 이름은 <이름>_0.png, _1.png ... : CTexture는 "<이름>_%d.png" 하나로 여러 장을 읽음 */
			const string	strFirst	= tSheets.at(0).get<string>();
			const string	strSuffix	= "_0.png";
			if (strFirst.size() <= strSuffix.size() || 0 != strFirst.compare(strFirst.size() - strSuffix.size(), strSuffix.size(), strSuffix))
				return nullptr;

			const wstring wstrPrefix = String_To_WString(strFirst.substr(0, strFirst.size() - strSuffix.size()));
			pTexture = CTexture::Create((tJsonPath.parent_path() / (wstrPrefix + L"_%d.png")).wstring(), Cast_Uint(tSheets.size()), pDevice, pContext);
			if (nullptr == pTexture)
				return nullptr;

			vector<Float2> vecSheetSizes;
			for (uint32 i = 0; i < pTexture->Get_TextureCnt(); ++i)
				vecSheetSizes.push_back(Get_SheetSize(pTexture->GetShaderResourceView(i)));

			/* 픽셀 영역 -> UV, origin - pivot -> 기준점(발밑)에서 조각 왼쪽 위까지. null은 빈 프레임 */
			CSpriteSheet::PROTO_DESC tSheetDesc;
			tSheetDesc.pTexture = pTexture;
			for (const json& tFrame : tRoot.at("frames"))
			{
				SPRITE_FRAME tOut;
				if (!tFrame.is_null())
				{
					const json&		tSrc	= tFrame.at("src");
					const float		fX		= tSrc.at(0).get<float>();
					const float		fY		= tSrc.at(1).get<float>();
					const float		fW		= tSrc.at(2).get<float>();
					const float		fH		= tSrc.at(3).get<float>();
					const Float2&	vSheet	= vecSheetSizes.at(tFrame.at("sheet").get<uint32>());	/* 범위 밖이면 예외 -> 아래 catch */

					tOut.isValid	= true;
					tOut.iSheet		= tFrame.at("sheet").get<uint32>();
					tOut.vUVRect	= Float4(fX / vSheet.x, fY / vSheet.y, (fX + fW) / vSheet.x, (fY + fH) / vSheet.y);
					tOut.vSize		= Float2(fW, fH);
					tOut.vOffset	= Float2(tFrame.at("origin").at(0).get<float>() - fPivotX, tFrame.at("origin").at(1).get<float>() - fPivotY);
				}
				tSheetDesc.vecFrames.push_back(tOut);
			}

			pSheet = CSpriteSheet::Create(pDevice, pContext, &tSheetDesc);
		}
		catch (const std::exception&)	/* json 형식 오류, 없는 시트 번호 */
		{
			pSheet = nullptr;
		}

		Safe_Release(pTexture);		/* 시트가 AddRef 했음 */
		return pSheet;
	}
}

CLoader::CLoader(ComPtr<Device> pDevice, ComPtr<DeviceContext> pDeviceContext)
	: m_pDevice(pDevice), m_pDeviceContext(pDeviceContext), m_isFinished(false)
	, m_pGameManager(CGameManager::GetInstance()), m_tCreateSceneInfo{}
	, m_iCurWorkCount(0), m_iMaxWorkCount(0)
{
}

HRESULT CLoader::Initialize(const CreateScene_Desc& tCreateSceneDesc)
{
	m_tCreateSceneInfo = tCreateSceneDesc;

	/* 로딩 스레드 시작. 끝나기를 기다리는 것은 Free 의 join */
	m_Thread = std::thread([this]() { Loading(); });

	return S_OK;
}

HRESULT CLoader::Loading()
{
	/* Device, Context 등 D11 관련 Com 객체를 이 스레드에서 쓰기 전에 반드시 초기화 */
	CoInitializeEx(nullptr, COINIT_MULTITHREADED);

	HRESULT hr = { E_FAIL };

	switch (static_cast<SCENEID>(m_tCreateSceneInfo.iNextSceneNum_ForLoading))
	{
	case Client::SCENEID::TITLE:
		hr = Loading_Title();
		break;
	default:
		break;
	}

	CoUninitialize();

	if (FAILED(hr))
	{
		MSG_BOX("Loader : Loading is failed");
		return E_FAIL;
	}

	m_isFinished = true;

	return S_OK;
}

HRESULT CLoader::Loading_Title()
{
	m_iMaxWorkCount = 5;

#pragma region Component Prototype

	/* 클립 표는 재생기 프로토타입이 가짐. TODO : Tool이 만든 json에서 읽어 오기 추후 작업 */
	CSpriteAnimation::PROTO_DESC tSpriteAnimDesc{};
	tSpriteAnimDesc.vecClip = {
		CLIP{ L"Idle", { 0, 1, 2, 3 }, 6.f },
		CLIP{ L"Walk", { 10, 11, 12, 13, 14, 15, 16, 17 }, 12.f },
	};

	CSpriteAnimation* pProtoAnim = CSpriteAnimation::Create(m_pDevice, m_pDeviceContext, &tSpriteAnimDesc);
	NULLPTR_RETURN_EFAIL(pProtoAnim);
	if (FAILED(m_pGameManager->PrototypeManager_Add_Prototype_InGlobal(PROTOTYPE_TYPE::COMPONENT, L"Proto_Component_SpriteAnim", pProtoAnim)))
		return E_FAIL;
	++m_iCurWorkCount;

	/* 아바타 레이어 시트. sprite.json 하나가 CSpriteSheet 프로토타입 하나 (텍스처는 시트가 소유) */
	const pair<const wchar_t*, const wchar_t*> arrSheets[] = {
		{ L"Proto_Component_SpriteSheet_Imperialknight_Skin",	L"../../Resource/Character/Imperialknight/Skin/ik_body0000.sprite.json" },
		{ L"Proto_Component_SpriteSheet_Imperialknight_Pants",	L"../../Resource/Character/Imperialknight/Pants/0000/a.sprite.json" },
	};
	for (const auto& [pProtoName, pJsonPath] : arrSheets)
	{
		CSpriteSheet* pProtoSheet = Create_SpriteSheet(m_pDevice, m_pDeviceContext, pJsonPath);
		NULLPTR_RETURN_EFAIL(pProtoSheet);
		if (FAILED(m_pGameManager->PrototypeManager_Add_Prototype_InGlobal(PROTOTYPE_TYPE::COMPONENT, pProtoName, pProtoSheet)))
			return E_FAIL;
		++m_iCurWorkCount;
	}

#pragma endregion

#pragma region Resource

	/* 리소스 매니저가 원본을 소유 */
	CShader* pShader = CShader::Create(L"../../DNF_Client/Bin/Shader/Shader_Sprite.hlsl", VTXPOSTEX().GetInputElementDesc().data(), VTXPOSTEX().GetInputElementDescSize(), m_pDevice, m_pDeviceContext);
	NULLPTR_RETURN_EFAIL(pShader);
	if (FAILED(m_pGameManager->ResourceManager_Add_Resource(L"Shader_Sprite", pShader)))
		return E_FAIL;
	++m_iCurWorkCount;

#pragma endregion

#pragma region GameObject Prototype

	/* 제국기사. 종류, 직업, 입은 아바타(시트 프로토타입 이름과 깊이)는 Clone 할 때 CLONE_DESC로 넘김 */
	CCharacter::PROTO_DESC tImperialknight{};
	tImperialknight.vecNeedAvatarType	= { CHARACTER_AVATAR_TYPE::Skin, CHARACTER_AVATAR_TYPE::Pants };

	CCharacter* pProtoCharacter = CCharacter::Create(m_pDevice, m_pDeviceContext, &tImperialknight);
	NULLPTR_RETURN_EFAIL(pProtoCharacter);
	if (FAILED(m_pGameManager->PrototypeManager_Add_Prototype_InGlobal(PROTOTYPE_TYPE::GAMEOBJECT, L"Proto_GameObject_Character_Imperialknight", pProtoCharacter)))
		return E_FAIL;
	++m_iCurWorkCount;

#pragma endregion

	return S_OK;
}

CLoader* CLoader::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pDeviceContext, const CreateScene_Desc& tCreateSceneDesc)
{
	CLoader* pLoader = new CLoader(pDevice, pDeviceContext);

	if (FAILED(pLoader->Initialize(tCreateSceneDesc)))
	{
		MSG_BOX("Loader is failed to Create");
		Safe_Release(pLoader);
	}

	return pLoader;
}

void CLoader::Free()
{
	/* 로딩 스레드가 끝날 때까지 기다린 뒤 정리 */
	if (m_Thread.joinable())
		m_Thread.join();

	__super::Free();
}
