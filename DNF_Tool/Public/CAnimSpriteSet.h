#pragma once
#include "CBase.h"
#include "CToolSpriteRenderer.h"	// TOOL_SPRITE_DRAW

NS_BEGIN(Engine)
FD CSpriteSheet;
NS_END

NS_BEGIN(Tool)

// <이름>.sprite.json 하나 + 시트 PNG들 (AnimPacker 출력). 툴 미리보기용.
// 파일 형식은 기획, 패커에 따라 바뀔 수 있어, 읽는 코드는 이 클래스의 Load 한 곳에만 둔다.
// 프레임 표와 위치 계산은 엔진 CSpriteSheet가 맡는다. 여기는 json을 읽어 그 값을 만들어 넘기고, 화면 표시용 값(이름, 캔버스, 피벗)을 들고 있다
class CAnimSpriteSet final : public CBase
{
private:
	explicit CAnimSpriteSet(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual ~CAnimSpriteSet() = default;

public:
	// sprite.json을 읽고 시트를 올린다. 실패하면 false, 기존 내용은 그대로 둔다 (성공했을 때만 교체)
	bool						Load(const wstring& wstrJsonPath, string* pOutError);
	void						Unload();

	bool						Is_Loaded() const { return nullptr != m_pSheet; }
	const string&				Get_Name() const { return m_strName; }
	int32_t						Get_FrameCount() const;
	int32_t						Get_CanvasWidth() const { return m_iCanvasWidth; }
	int32_t						Get_CanvasHeight() const { return m_iCanvasHeight; }
	// 그릴 때 쓰는 피벗 = sprite.json의 피벗 + 보정
	int32_t						Get_PivotX() const { return m_iPivotX + m_iPivotOffsetX; }
	int32_t						Get_PivotY() const { return m_iPivotY + m_iPivotOffsetY; }
	// sprite.json에 적힌 피벗 (패킹할 때 넣은 값)
	int32_t						Get_FilePivotX() const { return m_iPivotX; }
	int32_t						Get_FilePivotY() const { return m_iPivotY; }

	// 피벗 보정 (그릴 때 엔진 CSpriteSheet::Get_FrameWorld의 vPivot으로 넘기는 값. 시트는 같이 쓰는 리소스라 보정을 갖지 않는다). Load로 다시 읽어도 유지된다
	void						Set_PivotOffset(int32_t iX, int32_t iY);

	// 범위 안인데 빈 프레임인지 (미리보기에서 "빈 프레임"과 "범위 밖"을 구분해 보여 주기 위해)
	bool						Is_EmptyFrame(int32_t iIndex) const;
	// 원작 프레임 iIndex를 피벗이 (fPivotX, fPivotY)에 오게 그리는 명령을 만든다 (반전 포함).
	// 그릴 수 없으면(범위 밖, 빈 프레임) false
	bool						Build_DrawCmd(int32_t iIndex, float fPivotX, float fPivotY, bool bFlip, TOOL_SPRITE_DRAW& tOutDraw) const;

private:
	ComPtr<Device>				m_pDevice;
	ComPtr<DeviceContext>		m_pContext;

	string						m_strName;
	int32_t						m_iCanvasWidth{ 0 };
	int32_t						m_iCanvasHeight{ 0 };
	int32_t						m_iPivotX{ 0 };
	int32_t						m_iPivotY{ 0 };
	int32_t						m_iPivotOffsetX{ 0 };
	int32_t						m_iPivotOffsetY{ 0 };
	Engine::CSpriteSheet*		m_pSheet{ nullptr };	// 소유. 프레임 표 + 시트 텍스처

public:
	virtual void				Free() override;
	static CAnimSpriteSet*		Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
};

NS_END
