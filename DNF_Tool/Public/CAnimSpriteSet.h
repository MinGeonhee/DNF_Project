#pragma once

#include "CBase.h"
#include "CToolSpriteRenderer.h"	// TOOL_SPRITE_DRAW

NS_BEGIN(Engine)
FD CTexture;
NS_END

NS_BEGIN(Tool)

// 프레임 하나를 그리는 데 필요한 값 (원작 프레임 번호 기준, FORMAT.md 1절)
struct ANIM_SPRITE_FRAME
{
	ID3D11ShaderResourceView*	pSRV{ nullptr };	// 시트 텍스처 (CAnimSpriteSet 소유, 빌려 씀)
	float						fU0{ 0.f };			// 시트 안 영역 UV
	float						fV0{ 0.f };
	float						fU1{ 0.f };
	float						fV1{ 0.f };
	int32_t						iWidth{ 0 };		// 픽셀 크기
	int32_t						iHeight{ 0 };
	int32_t						iOriginX{ 0 };		// 원래 캔버스에서의 왼쪽 위
	int32_t						iOriginY{ 0 };
};

// <이름>.sprite.json 하나 + 시트 PNG들 (AnimPacker 출력). 툴 미리보기용.
// 파일 형식은 기획·패커에 따라 바뀔 수 있어, 읽는 코드는 이 클래스의 Load 한 곳에만 둔다.
class CAnimSpriteSet final : public CBase
{
private:
	explicit CAnimSpriteSet(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual ~CAnimSpriteSet() = default;

public:
	// sprite.json을 읽고 시트를 올린다. 실패하면 false, 기존 내용은 그대로 둔다 (성공했을 때만 교체)
	bool						Load(const wstring& wstrJsonPath, string* pOutError);
	void						Unload();

	bool						Is_Loaded() const { return !m_vecFrames.empty(); }
	const string&				Get_Name() const { return m_strName; }
	int32_t						Get_FrameCount() const { return static_cast<int32_t>(m_vecFrames.size()); }
	int32_t						Get_CanvasWidth() const { return m_iCanvasWidth; }
	int32_t						Get_CanvasHeight() const { return m_iCanvasHeight; }
	int32_t						Get_PivotX() const { return m_iPivotX; }
	int32_t						Get_PivotY() const { return m_iPivotY; }

	// 원작 프레임 번호 iIndex의 그리기 정보. 범위 밖이거나 빈 프레임(null)이면 false
	bool						Get_Frame(int32_t iIndex, ANIM_SPRITE_FRAME& tOutFrame) const;
	// 범위 안인데 빈 프레임인지 (미리보기에서 "빈 프레임"과 "범위 밖"을 구분해 보여 주기 위해)
	bool						Is_EmptyFrame(int32_t iIndex) const;
	// 원작 프레임 iIndex를 피벗이 (fPivotX, fPivotY)에 오게 그리는 명령을 만든다 (FORMAT.md 1절 공식, 반전 포함).
	// 위치 계산은 이 함수 한 곳에만 둔다. 그릴 수 없으면(범위 밖·빈 프레임) false
	bool						Build_DrawCmd(int32_t iIndex, float fPivotX, float fPivotY, bool bFlip, TOOL_SPRITE_DRAW& tOutDraw) const;

private:
	struct SHEET
	{
		Engine::CTexture*		pTexture{ nullptr };
		ID3D11ShaderResourceView* pSRV{ nullptr };	// pTexture 소유
		float					fWidth{ 1.f };
		float					fHeight{ 1.f };
	};

	struct FRAME
	{
		bool					bValid{ false };	// false = 빈 프레임 (null)
		int32_t					iSheet{ 0 };
		int32_t					iSrcX{ 0 }, iSrcY{ 0 }, iSrcW{ 0 }, iSrcH{ 0 };
		int32_t					iOriginX{ 0 }, iOriginY{ 0 };
	};

private:
	void						Release_Sheets(vector<SHEET>& vecSheets);

private:
	ComPtr<Device>				m_pDevice;
	ComPtr<DeviceContext>		m_pContext;

	string						m_strName;
	int32_t						m_iCanvasWidth{ 0 };
	int32_t						m_iCanvasHeight{ 0 };
	int32_t						m_iPivotX{ 0 };
	int32_t						m_iPivotY{ 0 };
	vector<SHEET>				m_vecSheets;
	vector<FRAME>				m_vecFrames;

public:
	virtual void				Free() override;
	static CAnimSpriteSet*		Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
};

NS_END
