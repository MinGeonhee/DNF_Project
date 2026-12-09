#pragma once
#include "CGameObject.h"
#include "CSpriteAnimation.h"

namespace Engine
{
	FD CSpriteSheet;
	FD CVIBuffer_Rect;
	FD CShader;
}

NS_BEGIN(Client)

/* 캐릭터 본체. 위치(Transform)와 애니메이션 진행(재생기)을 맡고, 아바타 레이어(CSpriteSheet)를 깊이 순서대로 직접 그림 */
class CCharacter : public CGameObject
{
	using Super = CGameObject;
public:
	/* 프로토타입을 만들 때 넘기는 정보. 같은 직업이면 전부 같은 값 */
	typedef struct Proto_Desc
	{
		vector<CHARACTER_AVATAR_TYPE>	vecNeedAvatarType{};	/* 이 캐릭터가 쓰는 아바타 부위 종류 */
	}PROTO_DESC;

	/* Clone 할 때 넘기는 정보. 캐릭터마다 다른 값 */
	typedef struct Clone_Desc : public GAMEOBJECT_DESC
	{
		/* 지금 입은 아바타 : 부위 -> (CSpriteSheet 프로토타입 이름, 깊이) 목록. 깊이가 작을수록 뒤에 그려짐 */
		map<CHARACTER_AVATAR_TYPE, vector<pair<wstring, uint32>>>	mapAvatarLayerData{};

		CHARACTER_TYPE					eCharacterType{ CHARACTER_TYPE::END };		/* Character Type */
		PLAYER_CLASS					ePlayerClass{ PLAYER_CLASS::END };			/* Player일 때만 추후 상속으로 빠질 예정*/
		PLAYER_JOB						ePlayerJob{ PLAYER_JOB::END };				/* Player일 때만 추후 상속으로 빠질 예정*/


		/* 나중에 이 Clip과 State랑 연결될 예정 아마 Clip도 ClipDataMangaer에서 따로 관리하지 않을까..? */
		vector<CLIP>					vecClips{};	/* 동작별 프레임 번호 표 (Idle, Walk ...) */
	}CLONE_DESC;
protected:
	/* 그릴 레이어 하나. 한 부위가 여러 레이어일 수 있고, 깊이는 부위를 넘나듦 (코트 뒷자락은 몸 뒤, 앞섶은 몸 앞) */
	typedef struct Layer
	{
		CSpriteSheet*			pSheet{ nullptr };	/* 컴포넌트 목록이 소유. 여기서는 빌려 봄 (Release 안 함) */
		uint32					iDepth{ 0 };
		CHARACTER_AVATAR_TYPE	eType{ CHARACTER_AVATAR_TYPE::END };
	}LAYER;
protected:
	explicit CCharacter(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	explicit CCharacter(const CCharacter& Proto);
	virtual ~CCharacter() = default;
protected:
	HRESULT				Proto_Initialize(void* pProtoArg)			override;
	virtual HRESULT		Clone_Initialize(void* pArg)				override;
	virtual HRESULT		Ready_Component(const CLONE_DESC* pCloneDesc);
	virtual HRESULT		Ready_AvatarLayer(const CLONE_DESC* pCloneDesc);
public:
	virtual void		Update(float DT)							override;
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

	/* 재생기. 캐릭터에 하나뿐이고 모든 레이어가 이 프레임 번호로 그려짐 */
	CSpriteAnimation*				m_pSpriteAnimCom;

	vector<LAYER>					m_vecLayer;		/* iDepth 오름차순. 앞에서부터 그리므로 깊이가 작을수록 뒤에 깔림 */
	CShader*						m_pShader;
	CVIBuffer_Rect*					m_pVIBuffer;
public:
	static CCharacter*				Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, void* pProtoArg = nullptr);
	virtual CGameObject*			Clone(void* pArg) override;
	virtual void					Free() override;
};

NS_END
