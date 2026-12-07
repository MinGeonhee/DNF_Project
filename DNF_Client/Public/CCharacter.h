#pragma once
#include "CContainerObject.h"
#include "CSpriteAnimator.h"

namespace Engine
{
	class CSpriteAnimationComponent;
}

NS_BEGIN(Client)

/* 캐릭터 본체. 위치(Transform)와 애니메이션 진행을 맡고, 실제 그림은 파츠(Skin, Coat, Weapon ...)가 그림. */


class CCharacter : public CContainerObject
{
public:
	typedef struct Character_Desc : public CONTAINEROBJECT_DESC
	{
		vector<CHARACTER_AVATAR_TYPE> vecNeedAvatarType{}; /* 이 캐릭터에서 사용할 필요한 아바타 타입 추후 오프셋 추가예정*/
	} CHARACTER_DESC; 
protected:
	explicit CCharacter(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	explicit CCharacter(const CCharacter& Proto);
	virtual ~CCharacter() = default;
protected:
	HRESULT				Proto_Initialize();
	virtual HRESULT		Clone_Initialize(void* pArg)				override;
	virtual HRESULT		Ready_Component(void* pArg)					override;
public:
	virtual void		Pre_Update(float DT)						override;
	virtual void		Update(float DT)							override;
	virtual void		Late_Update(float DT)						override;
	virtual HRESULT		Add_RenderGroup()							override;
	virtual HRESULT		Render(FD CCameraObjectBase* pRenderCam)	override;
	virtual void		Add_ColliderGroup()							override;
protected:
public:
	static CCharacter*		Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual CGameObject*	Clone(void* pArg) override;
	virtual void			Free() override;
};

NS_END
