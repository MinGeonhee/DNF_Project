#pragma once

#include "CBase.h"

NS_BEGIN(Engine)
FD CGameManager;
FD CShader;
FD CVIBuffer_Rect;
NS_END

NS_BEGIN(Tool)

// 스프라이트 그리기 명령 하나. 렌더러의 입력은 이것 하나로 고정한다 (ANIM_TOOL.md 2절).
// 좌표는 월드 픽셀이고 y는 아래가 +다 (FORMAT.md·스프라이트 캔버스와 같은 방향).
struct TOOL_SPRITE_DRAW
{
	ID3D11ShaderResourceView*	pSRV{ nullptr };	// 빌려 씀
	float						fU0{ 0.f };			// 시트 안 영역. 좌우 반전은 fU0 > fU1로 넘긴다
	float						fV0{ 0.f };
	float						fU1{ 1.f };
	float						fV1{ 1.f };
	float						fX{ 0.f };			// 왼쪽 위
	float						fY{ 0.f };
	float						fWidth{ 0.f };
	float						fHeight{ 0.f };
	float						fAlpha{ 1.f };
};

// 툴 전용 2D 렌더러: 엔진 CShader + CVIBuffer_Rect로 백버퍼에 그린다 (툴 셰이더 Shader_ToolSprite.hlsl).
// 애니메이션을 모른다. 이펙트·맵 툴도 같은 명령으로 쓸 수 있다.
// 지금은 애니메이션 툴이 소유한다. 두 번째 툴이 쓰게 되면 셸이 소유하고 CToolContext로 빌려 준다.
class CToolSpriteRenderer final : public CBase
{
private:
	explicit CToolSpriteRenderer() = default;
	virtual ~CToolSpriteRenderer() = default;

public:
	HRESULT						Initialize(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, Engine::CGameManager* pGameManager);

	// 그리기 시작: 백버퍼를 대상으로 잡고, 월드 (fCenterX, fCenterY)가 화면 가운데에 fZoom배로 보이게 한다.
	// Render_World 안에서 한 번 부르고 그 뒤에 Draw_* 를 부른다
	HRESULT						Begin(float fCenterX, float fCenterY, float fZoom);

	HRESULT						Draw_Sprite(const TOOL_SPRITE_DRAW& tDraw);
	// 단색 채운 사각형 (보조선용)
	HRESULT						Draw_Rect(float fX, float fY, float fWidth, float fHeight, const Color& vColor);
	// 사각형 테두리. 두께는 확대와 상관없이 화면 1픽셀
	HRESULT						Draw_Frame(float fX, float fY, float fWidth, float fHeight, const Color& vColor);
	// 십자선 (피벗 표시). 크기·두께는 화면 픽셀
	HRESULT						Draw_Cross(float fX, float fY, float fScreenSize, const Color& vColor);

private:
	HRESULT						Draw_Quad(float fX, float fY, float fWidth, float fHeight, const char* pPass);

private:
	ComPtr<DeviceContext>		m_pContext;
	Engine::CGameManager*		m_pGameManager{ nullptr };
	Engine::CShader*			m_pShader{ nullptr };		// 소유 (전역 리소스 키를 쓰지 않으려고 매니저에 등록하지 않는다)
	Engine::CVIBuffer_Rect*		m_pVIBuffer{ nullptr };		// 소유
	float						m_fZoom{ 1.f };				// Begin에서 받은 값 (화면 1픽셀 = 월드 1/zoom)

public:
	virtual void				Free() override;
	static CToolSpriteRenderer*	Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, Engine::CGameManager* pGameManager);
};

NS_END
