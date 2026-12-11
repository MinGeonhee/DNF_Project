#pragma once
#include "CGameObject.h"
#include "CSpriteAnimation.h"
#include "CAvatar.h"

NS_BEGIN(Engine)

FD CVIBuffer_Rect;
FD CShader;

/* 캐릭터 본체. 위치(Transform)와 애니메이션 진행(재생기)을 맡고, 입고 있는 아바타(CAvatar)의 레이어를 깊이 순서대로 그림 */
/* 플레이어 클래스, 직업처럼 게임 규칙에 속하는 정보는 여기 두지 않음 (Client 쪽 컴포넌트가 가짐) */
class ENGINE_DLL CCharacter : public CGameObject
{
	using Super = CGameObject;
public:
	/* 프로토타입을 만들 때 넘기는 정보. 같은 직업이면 전부 같은 값 */
	typedef struct Proto_Desc
	{
		vector<AVATAR_TYPE>	vecNeedAvatarType{};	/* 이 캐릭터가 쓰는 아바타 부위 종류 */
	}PROTO_DESC;

	/* Clone 할 때 넘기는 정보. 캐릭터마다 다른 값 */
	typedef struct Clone_Desc : public GAMEOBJECT_DESC
	{
		/* 지금 입은 아바타 : 부위 -> (CSpriteSheet 리소스 Tag, 깊이) 목록. 깊이가 작을수록 뒤에 그려짐 */
		unordered_map<AVATAR_TYPE, vector<pair<wstring, uint32>>>	umapAvatarLayerData{};

		CHARACTER_TYPE					eCharacterType{ CHARACTER_TYPE::END };		/* Character Type */

	}CLONE_DESC;
protected:
	explicit CCharacter(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	explicit CCharacter(const CCharacter& Proto);
	virtual ~CCharacter() = default;
protected:
	HRESULT				Proto_Initialize(void* pProtoArg)			override;
	virtual HRESULT		Clone_Initialize(void* pArg)				override;
	virtual HRESULT		Ready_Component(const CLONE_DESC* pCloneDesc);
	virtual HRESULT		Ready_Avatar(const CLONE_DESC* pCloneDesc);
public:
	virtual void		Update(float DT)							override;
	virtual HRESULT		Add_RenderGroup()							override;
	virtual HRESULT		Render(FD CCameraObjectBase* pRenderCam)	override;
	virtual void		Add_ColliderGroup()							override;
public:
	bool				Play_Clip(const wstring& wstrName);
protected:
	CHARACTER_TYPE					m_eCharacterType;

	vector<AVATAR_TYPE>	m_vecNeedAvatarType;		   /* 사용하는 Avatar 종류 */

	/* 재생기. 캐릭터에 하나뿐이고 모든 레이어가 이 프레임 번호로 그려짐 */
	CSpriteAnimation*				m_pSpriteAnimCom;

	/* 입고 있는 아바타 전체. 부위별 레이어와 그리는 순서를 가짐. 갈아입히기는 CAvatar::Set_Parts */
	CAvatar*						m_pAvatarCom;
	CShader*						m_pShader;
	CVIBuffer_Rect*					m_pVIBuffer;
public:
	static CCharacter*				Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, void* pProtoArg = nullptr);
	virtual CGameObject*			Clone(void* pArg) override;
	virtual void					Free() override;
};

NS_END
