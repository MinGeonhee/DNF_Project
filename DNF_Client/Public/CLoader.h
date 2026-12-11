#pragma once
#include "CBase.h"
#include <atomic>
#include <thread>

namespace Engine
{
	class CGameManager;
}

NS_BEGIN(Client)

/* 다음 씬에 필요한 리소스와 프로토타입을 별도 스레드에서 준비함. CLoading 씬이 만들고 끝났는지 지켜봄 */
class CLoader final : public CBase
{
private:
	explicit CLoader(ComPtr<Device> pDevice, ComPtr<DeviceContext> pDeviceContext);
	virtual ~CLoader() = default;
	HRESULT					Initialize(const CreateScene_Desc& tCreateSceneDesc);
public:
	/* character.json의 아바타 한 줄 (형식 : Docs/FORMAT.md) */
	typedef struct Avatar_Layer
	{
		AVATAR_TYPE	eType{ AVATAR_TYPE::END };
		wstring		wstrSheetTag;		/* ResourceManager에 올릴 CSpriteSheet Tag */
		wstring		wstrSpritePath;		/* sprite.json 경로 */
		uint32		iDepth{ 0 };		/* 작을수록 뒤에 그려짐 */
		Float2		vPivot{ 0.f, 0.f };	/* 이 레이어의 기준점 (캔버스 픽셀) = 캐릭터 피벗 + 레이어 pivotOffset. sprite.json의 피벗 대신 씀 */
	}AVATAR_LAYER;

	/* character.json을 엔진 CCharacterFile::Load로 읽어, Client가 쓰는 모양(Tag, 깊이, 기준점)으로 풀어 돌려줌 */
	/* 로더(시트 등록)와 씬(CLONE_DESC 채우기)이 같이 씀. 실패하면 빈 목록 */
	static vector<AVATAR_LAYER>	Read_CharacterData(const wstring& wstrJsonPath);
public:
	HRESULT					Loading();		/* 로딩 스레드가 부름 */
private:
	HRESULT					Loading_Title();
public:
	float					Get_CurProgress() const { return m_iMaxWorkCount ? static_cast<float>(m_iCurWorkCount) / static_cast<float>(m_iMaxWorkCount) : 0.f; }
	bool					GetIsFinish() const { return m_isFinished; }
private:
	std::thread				m_Thread;

	std::atomic<int32>		m_iMaxWorkCount;
	std::atomic<int32>		m_iCurWorkCount;
	std::atomic<bool>		m_isFinished;	/* 로딩 스레드가 쓰고 메인 스레드가 읽음 */
private:
	CreateScene_Desc		m_tCreateSceneInfo;

	ComPtr<Device>			m_pDevice;
	ComPtr<DeviceContext>	m_pDeviceContext;
	CGameManager*			m_pGameManager;
public:
	static CLoader*			Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pDeviceContext, const CreateScene_Desc& tCreateSceneDesc);
	virtual void			Free() override;
};

NS_END
