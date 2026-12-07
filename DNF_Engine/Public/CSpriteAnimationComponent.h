#pragma once
#include "CComponent.h"
#include "CSpriteAnimator.h"

NS_BEGIN(Engine)

class CGameManager;
class CSpriteAnimator;
class CTexture;
class CVIBuffer_Rect;
class CShader;

class ENGINE_DLL CSpriteAnimationComponent final : public CComponent
{
	using Super = CComponent;
public:
	typedef struct SpriteAnimationComponent_Desc
	{
		wstring						wstrTextureTag{};			/* 사용할 텍스처 이름 */
		wstring						wstrShaderTag{};			/* 사용할 쉐이더 이름 */
		string						strRenderPass{ "Default" };	/* 쉐이더에서 사용할 Pass이름 */
		const vector<CSpriteAnimator::CLIP>& vecClips{};				/* 해당 텍스처의 애니매이션 클립 정보 */
	} SPRITE_ANIM_COM_DESC;
protected:
	explicit CSpriteAnimationComponent(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	explicit CSpriteAnimationComponent(const CSpriteAnimationComponent& Prototype);
	virtual ~CSpriteAnimationComponent() {}
protected:
	virtual HRESULT	Proto_Initialize()override;
	virtual HRESULT	Clone_Initialize(void* pArg)override;
public:
	virtual void            Pre_Update(float DT)override;
	virtual void            Update(float DT)override;
	virtual void            Late_Update(float DT)override;
	virtual HRESULT         Render(FD CCameraObjectBase* pRenderCam)override;
	/* 주어진 월드 행렬 위치에 주어진 프레임을 그림. Render()는 주인의 Transform과 자기 프레임으로 이걸 부름 */
	HRESULT                 Render_Sprite(const Float4x4& matWorld, uint32 iFrame);
public:
#ifdef _DEBUG
	virtual void			ImGuiUpdate() override;
#endif
public:
	bool					Play_Clip(const wstring& wstrName);
	uint32					Get_Frame() const { return m_cSpriteAnimator.Get_Frame(); }
	HRESULT					Add_Clip(const CSpriteAnimator::CLIP& tClip);
private:
	HRESULT					Add_Clip(const vector<CSpriteAnimator::CLIP>& vecClip);
private:
	CGameManager*					m_pGameManager;
private:
	string							m_strRenderPass;
	CSpriteAnimator					m_cSpriteAnimator;
	CVIBuffer_Rect*					m_pVIBuffer;
	CShader*						m_pShader;
	CTexture*						m_pTexture; //애니매이션을 재생할 텍스처
public:
	static	CSpriteAnimationComponent*  Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	CComponent*							Clone(void* pArg)override;
	virtual void						Free()override;
};

NS_END