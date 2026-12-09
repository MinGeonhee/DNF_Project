#pragma once
#include "CPartObject.h"

namespace Engine
{
	class CSpriteAnimation;
	class CVIBuffer_Rect;
	class CTexture;
	class CShader;
}

NS_BEGIN(Client)

/* 아바타 한 부위(Skin, Coat ...). 그리기만 맡음 : 주인(캐릭터)의 재생기가 알려 주는 프레임 번호로 자기 텍스처를 그림 */
class CAvatar : public CPartObject
{
	using Super = CPartObject;
public:
	/* Clone 할 때 넘기는 정보 */
	typedef struct Clone_Desc : public CPartObject::CLONE_DESC
	{
		CHARACTER_AVATAR_TYPE			eAvatarType{ CHARACTER_AVATAR_TYPE::END };	/* 어느 부위인지 */
		vector<pair<wstring,uint32>>	vecAvatarLayerData{};						/* 아바타에서 사용할 Texture모음 */
		wstring							wstrShaderTag{ L"Shader_Sprite" };			/* 사용할 쉐이더 이름 */
		string							strRenderPass{ "Default" };					/* 쉐이더에서 사용할 Pass이름 */
		CSpriteAnimation*				pSpriteAnimCom{ nullptr };					/* 주인(캐릭터)의 재생기 */
	}CLONE_DESC;
protected:
	explicit CAvatar(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	explicit CAvatar(const CAvatar& Proto);
	virtual ~CAvatar() {}
protected:
	HRESULT					Proto_Initialize(void* pProtoArg) override;
	HRESULT					Clone_Initialize(void* pCloneArg)override;
	virtual HRESULT			Ready_Component(const CLONE_DESC* pCloneDesc);
	HRESULT					Ready_Resource(const CLONE_DESC* pCloneDesc);
public:
	virtual void			Late_Update(float DT)						override;
	virtual HRESULT			Render(FD CCameraObjectBase* pRenderCam)	override;
	void					Add_ColliderGroup() override;
public:
	CHARACTER_AVATAR_TYPE	Get_AvatarType() const { return m_eAvatarType; }
private:
	CHARACTER_AVATAR_TYPE	m_eAvatarType;

	string					m_strRenderPass;
	CShader*				m_pShader;

	vector<AVATAR_LAYER>	m_vecLayer;		/* 빈 텍스처? */

	const CSpriteAnimation*	m_pSpriteAnim;	/* 주인의 재생기. 프레임 번호만 물어봄 */
	CVIBuffer_Rect*			m_pVIBuffer;
public:
	static CAvatar*			Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, void* pProtoArg = nullptr);
	CGameObject*			Clone(void* pArg)override;
	virtual void			Free() override;
};

NS_END
