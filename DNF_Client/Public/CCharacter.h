#pragma once
#include "CContainerObject.h"
#include "CSpriteAnimation.h"

NS_BEGIN(Client)

/* 캐릭터 본체. 위치(Transform)와 애니메이션 진행(재생기)을 맡고, 실제 그림은 파츠(Skin, Coat, Weapon ...)가 그림. */
class CCharacter : public CContainerObject
{
	using Super = CContainerObject;
public:
	/* 프로토타입을 만들 때 넘기는 정보. 같은 직업이면 전부 같은 값 */
	typedef struct Proto_Desc
	{
		vector<CHARACTER_AVATAR_TYPE>	vecNeedAvatarType{};	/* 이 캐릭터가 쓰는 아바타 부위 종류 */
	}PROTO_DESC;

	/* Clone 할 때 넘기는 정보. 캐릭터마다 다른 값 */
	typedef struct Clone_Desc : public CContainerObject::CLONE_DESC
	{
		/* 지금 입은 아바타 : 부위 -> (텍스처 이름, 깊이) 목록. 여기에 없는 부위는 파츠를 만들지 않음 */
		map<CHARACTER_AVATAR_TYPE, vector<pair<wstring, uint32>>>	mapAvatarLayerData{};

		CHARACTER_TYPE					eCharacterType{ CHARACTER_TYPE::END };		/* Character Type */
		PLAYER_CLASS					ePlayerClass{ PLAYER_CLASS::END };			/* Player일 때만 추후 상속으로 빠질 예정*/
		PLAYER_JOB						ePlayerJob{ PLAYER_JOB::END };				/* Player일 때만 추후 상속으로 빠질 예정*/


		/* 나중에 이 Clip과 State랑 연결될 예정 아마 Clip도 ClipDataMangaer에서 따로 관리하지 않을까..? */
		vector<CLIP>					vecClips{};	/* 동작별 프레임 번호 표 (Idle, Walk ...) */
	}CLONE_DESC;
protected:
	explicit CCharacter(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	explicit CCharacter(const CCharacter& Proto);
	virtual ~CCharacter() = default;
protected:
	HRESULT				Proto_Initialize(void* pProtoArg)			override;
	virtual HRESULT		Clone_Initialize(void* pArg)				override;
	virtual HRESULT		Ready_Component(const CLONE_DESC* pCloneDesc);
	virtual HRESULT		Ready_PartObject(const CLONE_DESC* pCloneDesc);
public:
	virtual void		Pre_Update(float DT)						override;
	virtual void		Update(float DT)							override;
	virtual void		Late_Update(float DT)						override;
	virtual HRESULT		Add_RenderGroup()							override;
	virtual HRESULT		Render(FD CCameraObjectBase* pRenderCam)	override;
	virtual void		Add_ColliderGroup()							override;
public:
	bool				Play_Clip(const wstring& wstrName);
protected:
	CHARACTER_TYPE					m_eCharacterType;

	/* Player인 경우 사용될 값 추후 상속으로 빠질 예정 */
	PLAYER_CLASS					m_ePlayerClass;
	PLAYER_JOB						m_ePlayerJob;

	vector<CHARACTER_AVATAR_TYPE>	m_vecNeedAvatarType;		   /* 사용하는 Avatar 종류 */

	/* 재생기. 캐릭터에 하나뿐이고 파츠들이 이걸 보고 같은 프레임을 그림 */
	CSpriteAnimation*				m_pSpriteAnimCom;
public:
	static CCharacter*				Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, void* pProtoArg = nullptr);
	virtual CGameObject*			Clone(void* pArg) override;
	virtual void					Free() override;
};

NS_END
