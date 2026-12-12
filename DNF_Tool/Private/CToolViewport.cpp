#include "pch.h"
#include "CToolViewport.h"
#include "CGameManager.h"

USING(Tool)
USING(Engine)

CToolViewport::CToolViewport()
{
}

HRESULT CToolViewport::Initialize(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, CGameManager* pGameManager)
{
	m_pDevice = pDevice;
	m_pContext = pContext;
	m_pGameManager = pGameManager;

	// 시작 시 백버퍼 크기로 한 번 만든다. 이후 크기가 바뀌면 Capture_Frame에서 다시 만든다
	ComPtr<ID3D11Texture2D> pBackBuffer;
	if (FAILED(m_pGameManager->GraphicDevice_Get_BackBuffer(&pBackBuffer)))
		return E_FAIL;

	D3D11_TEXTURE2D_DESC tDesc{};
	pBackBuffer->GetDesc(&tDesc);

	return Create_FrameTexture(tDesc);
}

HRESULT CToolViewport::Capture_Frame()
{
	// FLIP 스왑체인에서 GetBuffer(0)은 항상 "이번 프레임에 그리는 백버퍼"다
	ComPtr<ID3D11Texture2D> pBackBuffer;
	if (FAILED(m_pGameManager->GraphicDevice_Get_BackBuffer(&pBackBuffer)))
		return E_FAIL;

	D3D11_TEXTURE2D_DESC tDesc{};
	pBackBuffer->GetDesc(&tDesc);

	// CopyResource는 크기·형식이 같아야 한다. 엔진에 Resize가 생겨 백버퍼가 바뀌면 복사본도 다시 만든다
	if (tDesc.Width != m_iFrameWidth || tDesc.Height != m_iFrameHeight)
	{
		if (FAILED(Create_FrameTexture(tDesc)))
			return E_FAIL;
	}

	m_pContext->CopyResource(m_pFrameTexture.Get(), pBackBuffer.Get());

	return S_OK;
}

void CToolViewport::Draw_Window(const char* pWindowName)
{
	m_bHovered = false;
	m_bFocused = false;
	m_vImageSize = ImVec2(0.f, 0.f);

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.f, 0.f));
	const bool bVisible = ImGui::Begin(pWindowName);
	ImGui::PopStyleVar();

	if (!bVisible || 0 == m_iFrameWidth || 0 == m_iFrameHeight)
	{
		ImGui::End();
		return;
	}

	const ImVec2 vAvail = ImGui::GetContentRegionAvail();
	if (vAvail.x <= 0.f || vAvail.y <= 0.f)
	{
		ImGui::End();
		return;
	}

	// 종횡비 유지: 가로에 맞춰 보고, 세로가 넘치면 세로에 맞춘다 (남는 쪽은 레터박스)
	const float fAspect = static_cast<float>(m_iFrameWidth) / static_cast<float>(m_iFrameHeight);
	float fViewWidth = vAvail.x;
	float fViewHeight = fViewWidth / fAspect;
	if (fViewHeight > vAvail.y)
	{
		fViewHeight = vAvail.y;
		fViewWidth = fViewHeight * fAspect;
	}

	// 레터박스는 검정. 창 배경색이 비치지 않게 내용 영역 전체를 먼저 칠한다
	const ImVec2 vContentMin = ImGui::GetCursorScreenPos();
	ImDrawList* pDrawList = ImGui::GetWindowDrawList();
	pDrawList->AddRectFilled(vContentMin, ImVec2(vContentMin.x + vAvail.x, vContentMin.y + vAvail.y), IM_COL32(0, 0, 0, 255));

	// 가운데 정렬. 오프셋을 정수 픽셀로 내려 이미지가 픽셀 경계에 걸려 흐려지지 않게 한다
	const float fOffsetX = floorf((vAvail.x - fViewWidth) * 0.5f);
	const float fOffsetY = floorf((vAvail.y - fViewHeight) * 0.5f);
	const ImVec2 vCursor = ImGui::GetCursorPos();
	ImGui::SetCursorPos(ImVec2(vCursor.x + fOffsetX, vCursor.y + fOffsetY));

	m_vImageMin = ImGui::GetCursorScreenPos();
	m_vImageSize = ImVec2(fViewWidth, fViewHeight);

	ImGui::Image(ImTextureRef(reinterpret_cast<ImTextureID>(m_pFrameSRV.Get())), m_vImageSize);

	// 이미지 자체 위에 있을 때만 hovered (레터박스·다른 창에 가린 경우 제외)
	m_bHovered = ImGui::IsItemHovered();
	m_bFocused = ImGui::IsWindowFocused();

	// 확인용: 마우스가 이미지 위에 있으면 왼쪽 위에 게임 픽셀 좌표를 표시한다
	XMFLOAT2 vGamePos{};
	if (m_bHovered && Get_MouseInGame(&vGamePos))
	{
		char szText[64]{};
		// 픽셀 번호는 내림이다. %.0f는 반올림이라 899.6이 900으로 보인다
		snprintf(szText, sizeof(szText), "%d, %d", static_cast<int32>(floorf(vGamePos.x)), static_cast<int32>(floorf(vGamePos.y)));
		const ImVec2 vTextPos(m_vImageMin.x + 6.f, m_vImageMin.y + 4.f);
		pDrawList->AddText(ImVec2(vTextPos.x + 1.f, vTextPos.y + 1.f), IM_COL32(0, 0, 0, 255), szText);
		pDrawList->AddText(vTextPos, IM_COL32(255, 255, 255, 255), szText);
	}

	ImGui::End();
}

bool CToolViewport::Get_MouseInGame(XMFLOAT2* pOutPos) const
{
	if (nullptr == pOutPos || m_vImageSize.x <= 0.f || m_vImageSize.y <= 0.f)
		return false;

	// ImGui 마우스 좌표는 창 클라이언트 픽셀이다 (Win32 백엔드가 ScreenToClient로 넣어 줌).
	// GetCursorPos를 직접 쓰지 않으므로 창 위치·메뉴바 높이와 무관하다
	const ImVec2 vMouse = ImGui::GetIO().MousePos;
	const float fLocalX = vMouse.x - m_vImageMin.x;
	const float fLocalY = vMouse.y - m_vImageMin.y;

	// 바깥은 끝으로 붙이지(clamp) 않고 false를 돌려준다. 붙이면 레터박스 클릭이 화면 끝 클릭으로 처리된다
	if (fLocalX < 0.f || fLocalY < 0.f || fLocalX >= m_vImageSize.x || fLocalY >= m_vImageSize.y)
		return false;

	// 배율은 전역 상수가 아니라 실제 복사본(=백버퍼) 크기로 계산한다
	pOutPos->x = fLocalX * (static_cast<float>(m_iFrameWidth) / m_vImageSize.x);
	pOutPos->y = fLocalY * (static_cast<float>(m_iFrameHeight) / m_vImageSize.y);

	return true;
}

bool CToolViewport::Game_To_Screen(const XMFLOAT2& vGamePos, ImVec2* pOutScreen) const
{
	if (nullptr == pOutScreen || m_vImageSize.x <= 0.f || m_vImageSize.y <= 0.f || 0 == m_iFrameWidth || 0 == m_iFrameHeight)
		return false;

	// Get_MouseInGame과 같은 배율의 역방향 (배율은 실제 복사본 크기 기준)
	pOutScreen->x = m_vImageMin.x + vGamePos.x * (m_vImageSize.x / static_cast<float>(m_iFrameWidth));
	pOutScreen->y = m_vImageMin.y + vGamePos.y * (m_vImageSize.y / static_cast<float>(m_iFrameHeight));

	return true;
}

HRESULT CToolViewport::Create_FrameTexture(const D3D11_TEXTURE2D_DESC& tBackBufferDesc)
{
	m_pFrameSRV.Reset();
	m_pFrameTexture.Reset();
	m_iFrameWidth = 0;
	m_iFrameHeight = 0;

	// 백버퍼와 크기·형식·샘플 수를 같게 해야 CopyResource가 된다. 셰이더에서 읽기만 하므로 SRV 바인드만 둔다
	D3D11_TEXTURE2D_DESC tDesc{};
	tDesc.Width = tBackBufferDesc.Width;
	tDesc.Height = tBackBufferDesc.Height;
	tDesc.MipLevels = 1;
	tDesc.ArraySize = 1;
	tDesc.Format = tBackBufferDesc.Format;
	tDesc.SampleDesc = tBackBufferDesc.SampleDesc;
	tDesc.Usage = D3D11_USAGE_DEFAULT;
	tDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

	if (FAILED(m_pDevice->CreateTexture2D(&tDesc, nullptr, m_pFrameTexture.GetAddressOf())))
		return E_FAIL;

	if (FAILED(m_pDevice->CreateShaderResourceView(m_pFrameTexture.Get(), nullptr, m_pFrameSRV.GetAddressOf())))
		return E_FAIL;

	m_iFrameWidth = tDesc.Width;
	m_iFrameHeight = tDesc.Height;

	return S_OK;
}

CToolViewport* CToolViewport::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, CGameManager* pGameManager)
{
	CToolViewport* pInstance = new CToolViewport;

	if (FAILED(pInstance->Initialize(pDevice, pContext, pGameManager)))
	{
		MSG_BOX("Failed to Create : CToolViewport");
		Safe_Release(pInstance);
		return nullptr;
	}

	return pInstance;
}

void CToolViewport::Free()
{
	__super::Free();
}
