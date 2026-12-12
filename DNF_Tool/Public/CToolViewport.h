#pragma once

#include "CBase.h"



NS_BEGIN(Engine)
FD CGameManager;
NS_END

NS_BEGIN(Tool)

// Scene 창: 엔진이 그린 백버퍼를 텍스처로 복사해 ImGui 창에 종횡비를 유지한 채 보여 주고,
// ImGui 마우스 좌표를 게임(백버퍼) 픽셀 좌표로 바꿔 준다.
// SRV를 어디서 가져오는지(지금은 백버퍼 복사)는 이 클래스 안에서만 결정한다.
// 나중에 엔진 오프스크린 렌더가 생기면 Capture_Frame만 바꾸면 된다 (TOOL.md 5절).
class CToolViewport final : public CBase
{
private:
	explicit CToolViewport();
	virtual ~CToolViewport() = default;

public:
	HRESULT						Initialize(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, Engine::CGameManager* pGameManager);

	// 엔진 렌더가 끝나고 ImGui를 그리기 전에 한 번 호출한다 (셸이 호출)
	HRESULT						Capture_Frame();

	// 툴이 자기 Draw_Windows 안에서 호출한다. 창 이름은 툴마다 달라야 한다 (예: "Scene##Animation")
	void						Draw_Window(const char* pWindowName);

	// 마우스가 이미지 위에 있으면 게임 픽셀 좌표를 채우고 true. 바깥(레터박스 포함)이면 false.
	// 값은 연속 좌표 [0, 너비) × [0, 높이)다. 픽셀 번호가 필요하면 floor 한다 (반올림하면 끝에서 너비/높이가 나온다)
	bool						Get_MouseInGame(XMFLOAT2* pOutPos) const;
	// Get_MouseInGame의 반대: 게임 픽셀 좌표 → ImGui 화면 좌표. Scene 이미지 위에 디버그 도형을 그릴 때 쓴다.
	// 이번 프레임에 이미지를 그리지 않았으면(창이 가려짐 등) false. 이미지 밖 좌표도 변환한다 (잘라내기는 그리는 쪽 몫)
	bool						Game_To_Screen(const XMFLOAT2& vGamePos, ImVec2* pOutScreen) const;
	// 이미지 위에 마우스가 있고 다른 창에 가려지지 않았는지. 뷰포트 조작 입력을 받을지 판단할 때 쓴다
	bool						Is_Hovered() const { return m_bHovered; }
	bool						Is_Focused() const { return m_bFocused; }

private:
	HRESULT						Create_FrameTexture(const D3D11_TEXTURE2D_DESC& tBackBufferDesc);

private:
	ComPtr<Device>				m_pDevice;
	ComPtr<DeviceContext>		m_pContext;
	Engine::CGameManager*		m_pGameManager{ nullptr };

	ComPtr<ID3D11Texture2D>		m_pFrameTexture;		// 백버퍼 복사본
	ComPtr<ID3D11ShaderResourceView>	m_pFrameSRV;
	uint32						m_iFrameWidth{ 0 };		// 복사본 크기 = 백버퍼 크기 = 게임 해상도
	uint32						m_iFrameHeight{ 0 };

	// 마지막으로 그린 이미지 영역 (ImGui 좌표 = 창 클라이언트 픽셀)
	ImVec2						m_vImageMin{ 0.f, 0.f };
	ImVec2						m_vImageSize{ 0.f, 0.f };
	bool						m_bHovered{ false };
	bool						m_bFocused{ false };

public:
	virtual void				Free() override;
	static CToolViewport*		Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, Engine::CGameManager* pGameManager);
};

NS_END
