#include "pch.h"
#include "CLoader.h"
#include "CGameManager.h"
#include "CTexture.h"
#include "CSpriteAnimation.h"
#include "CClip.h"
#include "CSpriteSheet.h"
#include "CCharacter.h"
#include "CAvatar.h"
#include "CCharacterFile.h"
#include <algorithm>
#include "CClipFile.h"
#include "CAction.h"
#include "CActionFile.h"
#include "CStateMachine.h"
#include "CPlayerState_Idle.h"
#include "CPlayerState_Walk.h"
#include "CPlayerState_Run.h"
#include "CPlayerState_Jump.h"
#include "CPlayerState_Attack.h"
#include "PlayerClipTable.h"
#include "CRemotePlayer.h"
#include "CPiuArena.h"
#include "PiuVisual.h"
#include "PiuData.h"
#include "RoomFile.h"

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

	/* 패커가 만든 sprite.json을 읽어 CSpriteSheet 리소스를 만듦 (형식 : Docs/FORMAT.md 1절). 실패하면 nullptr */
	/* TODO : 툴 CAnimSpriteSet::Load와 같은 계산. 공용 로직 자리가 생기면 그쪽으로 옮기고 툴도 같은 함수를 쓰게 할 것 */
	/* 기준점(피벗)은 굽지 않음 : vOffset = origin (캔버스 좌표) 그대로. 기준점은 그릴 때 CAvatarParts가 정함 */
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

			/* 픽셀 영역 -> UV, origin -> 캔버스에서 조각 왼쪽 위 위치. null은 빈 프레임 */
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
					tOut.vOffset	= Float2(tFrame.at("origin").at(0).get<float>(), tFrame.at("origin").at(1).get<float>());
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
	/* 제국기사 character.json. 파일 형식은 엔진 CCharacterFile만 앎. 경로는 전체 경로로, 레이어는 그리는 순서(z)로 줄 세워져 나옴 */
	CHARACTER_DATA tCharacterData;
	if (!CCharacterFile::Load(L"../../Data/Character/Imperialknight.character.json", tCharacterData) || tCharacterData.vecAvatars.empty())
		return E_FAIL;

	/* 제국기사 클립. 파일 형식은 엔진 CClipFile만 앎 */
	vector<CLIP_DATA> vecClipData;
	if (!CClipFile::Load(L"../../Data/Clip/Imperialknight.clip.json", vecClipData) || vecClipData.empty())
		return E_FAIL;

	/* 제국기사 Action (재생 속도). 파일 형식은 엔진 CActionFile만 앎. 리소스 Tag = Action 이름 */
	/* CCharacter::Play_Clip 이 이름으로 찾아 씀. 로딩 화면이 없는 작은 작업이라 진행 수에는 넣지 않음 */
	vector<ACTION_DATA> vecActionData;
	if (!CActionFile::Load(L"../../Data/Action/Imperialknight.action.json", vecActionData))
		return E_FAIL;
	for (const ACTION_DATA& tAction : vecActionData)
	{
		CAction* pAction = CAction::Create(tAction.wstrName, tAction.fSpeedRate, tAction.vecFrameMs, m_pDevice, m_pDeviceContext);
		NULLPTR_RETURN_EFAIL(pAction);
		if (FAILED(m_pGameManager->ResourceManager_Add_Resource(tAction.wstrName, pAction)))
			return E_FAIL;
	}

	m_iMaxWorkCount = 4 + Cast_Int(tCharacterData.vecAvatars.size());	/* 재생기 + 상태 머신 + 아바타 + 캐릭터 프로토타입 + 시트들 */

#pragma region Component Prototype

	/* 클립은 리소스(CClip). 재생기 프로토타입은 Tag로 받아 감. Tag와 클립 이름은 같은 글자 (ik_Idle ...) */
	CSpriteAnimation::PROTO_DESC tSpriteAnimDesc{};
	for (const CLIP_DATA& tClip : vecClipData)
	{
		CClip* pClip = CClip::Create(tClip.wstrName, tClip.vecFrames, tClip.fFPS, tClip.isLoop, m_pDevice, m_pDeviceContext);
		NULLPTR_RETURN_EFAIL(pClip);
		if (FAILED(m_pGameManager->ResourceManager_Add_Resource(tClip.wstrName, pClip)))
			return E_FAIL;
		tSpriteAnimDesc.vecClipTags.push_back(tClip.wstrName);
	}

	CSpriteAnimation* pProtoAnim = CSpriteAnimation::Create(m_pDevice, m_pDeviceContext, &tSpriteAnimDesc);
	NULLPTR_RETURN_EFAIL(pProtoAnim);
	if (FAILED(m_pGameManager->PrototypeManager_Add_Prototype_InGlobal(PROTOTYPE_TYPE::COMPONENT, L"Proto_Component_SpriteAnim", pProtoAnim)))
		return E_FAIL;
	++m_iCurWorkCount;

	/* 플레이어 상태 머신. State 클래스는 모든 직업이 같이 쓰고, 직업마다 다른 것은 여기서 넘기는 (Clip, Action) 짝 */
	/* 짝은 PlayerClipTable 한곳에 있음 : 원격 플레이어(CRemotePlayer)도 같은 표로 클립을 찾음 */
	CCharacterState::MAKE_DESC tIdleDesc{}, tWalkDesc{}, tRunDesc{}, tJumpDesc{}, tAttackDesc{};
	tIdleDesc.vecClipPlay	= Get_PlayerClipPlays(CHARACTER_STATE::Idle);
	tWalkDesc.vecClipPlay	= Get_PlayerClipPlays(CHARACTER_STATE::Walk);
	tRunDesc.vecClipPlay	= Get_PlayerClipPlays(CHARACTER_STATE::Run);
	tJumpDesc.vecClipPlay	= Get_PlayerClipPlays(CHARACTER_STATE::Jump);
	tAttackDesc.vecClipPlay	= Get_PlayerClipPlays(CHARACTER_STATE::Attack);

	CStateMachine::PROTO_DESC tStateMachineDesc{};
	tStateMachineDesc.vecStateData = {
		{ CPlayerState_Idle::Create(tIdleDesc),	Cast_Uint(CHARACTER_STATE::Idle) },
		{ CPlayerState_Walk::Create(tWalkDesc),	Cast_Uint(CHARACTER_STATE::Walk) },
		{ CPlayerState_Run::Create(tRunDesc),	Cast_Uint(CHARACTER_STATE::Run) },
		{ CPlayerState_Jump::Create(tJumpDesc),	Cast_Uint(CHARACTER_STATE::Jump) },
		{ CPlayerState_Attack::Create(tAttackDesc),	Cast_Uint(CHARACTER_STATE::Attack) },
	};

	/* 넘긴 State 는 머신 프로토타입이 소유 */
	CStateMachine* pProtoStateMachine = CStateMachine::Create(m_pDevice, m_pDeviceContext, &tStateMachineDesc);
	NULLPTR_RETURN_EFAIL(pProtoStateMachine);
	if (FAILED(m_pGameManager->PrototypeManager_Add_Prototype_InGlobal(PROTOTYPE_TYPE::COMPONENT, L"Proto_Component_StateMachine_Player", pProtoStateMachine)))
		return E_FAIL;
	++m_iCurWorkCount;

#pragma endregion

#pragma region Resource

	/* 셰이더(Shader_Sprite)는 여기서 만들지 않음 : CMainApp::Ready_Shader (메인 스레드) */

	/* 아바타 시트. sprite.json 하나가 CSpriteSheet 리소스 하나 (텍스처는 시트가 소유). CAvatarParts가 Tag로 받아 씀 */
	/* 같은 레이어 줄로 아바타 프로토타입 정보(부위 -> 시트 Tag, 깊이, 피벗 보정)도 같이 채움 */
	CAvatar::PROTO_DESC tAvatarDesc{};
	tAvatarDesc.vPivot = Float2(static_cast<float>(tCharacterData.iPivotX), static_cast<float>(tCharacterData.iPivotY));
	for (size_t i = 0; i < tCharacterData.vecAvatars.size(); ++i)
	{
		const CHARACTER_AVATAR& tAvatar = tCharacterData.vecAvatars[i];

		/* Tag = "SpriteSheet_" + 파일 이름 (ik_body0000.sprite.json -> ik_body0000) */
		const wstring wstrSheetTag = L"SpriteSheet_" + std::filesystem::path(tAvatar.wstrSpritePath).stem().stem().wstring();

		CSpriteSheet* pSheet = Create_SpriteSheet(m_pDevice, m_pDeviceContext, tAvatar.wstrSpritePath);
		NULLPTR_RETURN_EFAIL(pSheet);
		if (FAILED(m_pGameManager->ResourceManager_Add_Resource(wstrSheetTag, pSheet)))
			return E_FAIL;
		++m_iCurWorkCount;

		CAvatar::PARTS_DESC tPartsDesc{};
		tPartsDesc.wstrSheetTag	= wstrSheetTag;
		tPartsDesc.iDepth		= Cast_Uint(i);		/* 목록에서의 순번이 곧 깊이 */
		tPartsDesc.vPivotOffset	= Float2(static_cast<float>(tAvatar.iPivotOffsetX), static_cast<float>(tAvatar.iPivotOffsetY));
		tAvatarDesc.umapPartsData[tAvatar.eType].push_back(tPartsDesc);
	}

	/* 장판 바탕 그림 (Packer로 뽑은 원작 warning 그림, CPiuArena가 씀). Tag = "SpriteSheet_" + 이름 */
	/* 원작 리소스라 커밋하지 않음 : 파일이 없으면 건너뛰고, CPiuArena가 계산한 원으로 대신 그림 */
	for (const wchar_t* pHazardImg : { L"warningfloor_circle1000" })
	{
		CSpriteSheet* pHazardSheet = Create_SpriteSheet(m_pDevice, m_pDeviceContext, wstring(L"../../Resource/Effect/Hazard/") + pHazardImg + L".sprite.json");
		if (nullptr == pHazardSheet)
		{
			OutputDebugStringW((wstring(L"CLoader::Loading_Title, 장판 그림 없음 (건너뜀). img: ") + pHazardImg + L"\n").c_str());
			continue;
		}
		if (FAILED(m_pGameManager->ResourceManager_Add_Resource(wstring(L"SpriteSheet_") + pHazardImg, pHazardSheet)))
			return E_FAIL;
	}

	/* 피우 본체와 이펙트 시트 : 방 파일 묶음(보스 파일 look.body, 이펙트 표)이 가리키는 그림. 원작 리소스라 커밋하지 않음 */
	/* 없으면 건너뛰고 CPiuArena가 색 도형으로 그림. 묶음을 못 읽으면 CPiuArena 가 같은 이유로 실패를 알림 */
	{
		std::string strError;
		const std::optional<Shared::ROOM_BUNDLE> optBundle = Shared::Load_RoomBundle(Shared::PIU_ROOM_PATH, &strError, false);
		vector<std::filesystem::path> vecPiuSheets;
		if (optBundle)
		{
			if (!optBundle->BodySheetPath.empty())
				vecPiuSheets.push_back(optBundle->BodySheetPath);
			if (optBundle->optEffects)
				for (const Shared::EFFECT_DESC& tDesc : optBundle->optEffects->vecEffects)
					for (const std::string* pImg : { &tDesc.strNormalImg, &tDesc.strAddImg })
						if (!pImg->empty())
							vecPiuSheets.push_back(optBundle->optEffects->ImageDir / PiuVisual::To_Wide(*pImg));
		}
		else
			OutputDebugStringA(("CLoader::Loading_Title Failed, room data. reason: " + strError + "\n").c_str());

		/* 같은 그림을 여러 이펙트가 쓸 수 있음 (보스 줄기 반복·플레이어 줄기 = tentacle_loop) : 한 번만 등록. 같은 태그를 두 번 넣으면 Add_Resource 가 실패 */
		std::sort(vecPiuSheets.begin(), vecPiuSheets.end());
		vecPiuSheets.erase(std::unique(vecPiuSheets.begin(), vecPiuSheets.end()), vecPiuSheets.end());

		for (const std::filesystem::path& SheetPath : vecPiuSheets)
		{
			CSpriteSheet* pPiuSheet = Create_SpriteSheet(m_pDevice, m_pDeviceContext, PiuVisual::Sheet_File(SheetPath).wstring());
			if (nullptr == pPiuSheet)
			{
				OutputDebugStringW((L"CLoader::Loading_Title, 피우 그림 없음 (건너뜀). path: " + SheetPath.wstring() + L"\n").c_str());
				continue;
			}
			if (FAILED(m_pGameManager->ResourceManager_Add_Resource(PiuVisual::Sheet_Tag(SheetPath), pPiuSheet)))
				return E_FAIL;
		}
	}

#pragma endregion

#pragma region Component Prototype (Avatar)

	/* 제국기사가 기본으로 입는 아바타. 시트를 Tag로 찾으므로 시트 등록 뒤에 만듦 */
	CAvatar* pProtoAvatar = CAvatar::Create(m_pDevice, m_pDeviceContext, &tAvatarDesc);
	NULLPTR_RETURN_EFAIL(pProtoAvatar);
	if (FAILED(m_pGameManager->PrototypeManager_Add_Prototype_InGlobal(PROTOTYPE_TYPE::COMPONENT, L"Proto_Component_Avatar_Imperialknight", pProtoAvatar)))
		return E_FAIL;
	++m_iCurWorkCount;

#pragma endregion

#pragma region GameObject Prototype

	/* 제국기사. 입은 아바타는 Avatar 프로토타입이 가짐. 종류 등 캐릭터마다 다른 값은 Clone 할 때 CLONE_DESC로 넘김 */
	CCharacter::PROTO_DESC tImperialknight{};
	tImperialknight.wstrAvatarProtoTag = L"Proto_Component_Avatar_Imperialknight";

	CCharacter* pProtoCharacter = CCharacter::Create(m_pDevice, m_pDeviceContext, &tImperialknight);
	NULLPTR_RETURN_EFAIL(pProtoCharacter);
	if (FAILED(m_pGameManager->PrototypeManager_Add_Prototype_InGlobal(PROTOTYPE_TYPE::GAMEOBJECT, L"Proto_GameObject_Character_Imperialknight", pProtoCharacter)))
		return E_FAIL;
	++m_iCurWorkCount;

	/* 다른 클라의 제국기사. 같은 아바타를 입고, 상태 머신 대신 동기화 변수대로 그려짐 (E2) */
	CRemotePlayer* pProtoRemote = CRemotePlayer::Create(m_pDevice, m_pDeviceContext, &tImperialknight);
	NULLPTR_RETURN_EFAIL(pProtoRemote);
	if (FAILED(m_pGameManager->PrototypeManager_Add_Prototype_InGlobal(PROTOTYPE_TYPE::GAMEOBJECT, CRemotePlayer::PROTO_TAG, pProtoRemote)))
		return E_FAIL;

	/* 피우 보스방 (서버 방 이벤트를 받아 보스, 장판, 구슬을 그리고 내 캐릭터를 판정) (E2) */
	CPiuArena* pProtoArena = CPiuArena::Create(m_pDevice, m_pDeviceContext);
	NULLPTR_RETURN_EFAIL(pProtoArena);
	if (FAILED(m_pGameManager->PrototypeManager_Add_Prototype_InGlobal(PROTOTYPE_TYPE::GAMEOBJECT, CPiuArena::PROTO_TAG, pProtoArena)))
		return E_FAIL;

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
