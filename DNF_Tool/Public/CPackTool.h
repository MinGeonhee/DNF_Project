#pragma once

#include "CToolBase.h"
#include "CSpritePacker.h"
#include "CNpkSource.h"

NS_BEGIN(Tool)

// 패킹 결과 창 상태
struct PACK_RESULT_UI
{
	SPRITE_PACK_REPORT		tReport;
	bool					bHasResult{ false };	// 한 번이라도 패킹했는지
};

// NPK 입력 상태: 연 NPK 하나와 그 안의 IMG 목록 (체크, 이름 필터)
struct PACK_NPK_UI
{
	// 목록 한 줄 = NPK 안의 IMG 하나
	struct ROW
	{
		int32_t			iEntry{ -1 };		// NPK 안 파일 번호 (CNpkSource)
		std::string		strName;			// 경로의 파일 이름 (화면 표시)
		std::string		strLowerPath;		// 필터 비교용 (소문자 전체 경로)
		bool			bChecked{ false };
		bool			bInfoLoaded{ false };	// tInfo는 목록에 처음 보일 때 읽는다 (NPK 하나에 IMG가 수백 개다)
		NPK_IMG_INFO	tInfo;
	};

	CNpkSource				tSource;
	wstring					wstrPath;			// 연 NPK. 비어 있으면 아직 안 열었다
	std::string				strError;			// 열기 실패 이유
	std::vector<ROW>		vecRows;
	char					szFilter[64]{};
	int32_t					iSelectedRow{ -1 };	// 클릭한 줄 (미리보기에 뜨고, [발밑 자동 찾기]가 잰다)
};

// 미리보기 창 상태: 목록에서 클릭한 IMG를 풀어 두고 프레임 하나를 텍스처로 올린다
struct PACK_PREVIEW_UI
{
	int32_t					iEntry{ -1 };			// tData가 어느 IMG인지 (NPK 안 파일 번호). -1이면 없음
	NPK_IMG_DATA			tData;
	std::string				strError;				// 풀기 실패 이유
	int32_t					iFrame{ 0 };			// tData.vecFrames 안의 순번 (그림이 있는 프레임만 센다)
	int32_t					iTextureFrame{ -1 };	// pFrameSRV에 올라가 있는 순번. iFrame과 다르면 다시 만든다
	ComPtr<ID3D11ShaderResourceView>	pFrameSRV;
	float					fZoom{ 1.f };
	bool					bPlaying{ false };		// [재생]: 그림이 있는 프레임을 처음부터 끝까지 돌려 본다
	int32_t					iPlayFps{ 10 };
	float					fPlayTime{ 0.f };		// 다음 프레임으로 넘어가기까지 쌓인 시간 (초)
	PACK_RECT				tCommon;				// 모든 프레임을 덮는 네모 (여백 제거 "공통 영역"의 칸)
};

// Packer 탭: 원작 NPK 안의 IMG → 시트 PNG + sprite.json (CSpritePacker).
// 창: 패킹 설정(NPK, IMG 체크 목록, 출력 폴더, 옵션, [패킹]) / 미리보기(클릭한 IMG의 프레임을 지금 옵션의 칸 위에) / 결과(로그). Scene은 쓰지 않는다.
// 미리보기는 "패킹하기 전 원본"만 보여 준다. 패킹 결과는 Animation 탭 스프라이트 창 [레이어 추가...]로 확인한다
class CPackTool final : public CToolBase
{
private:
	explicit CPackTool() = default;
	virtual ~CPackTool() = default;

public:
	virtual const char*		Get_Name() const override { return "Packer"; }
	virtual HRESULT			Initialize(const CToolContext& tContext) override;
	virtual void			Draw_Windows() override;
	virtual void			Build_DefaultLayout(ImGuiID iDockspaceID) override;

private:
	void					Open_Npk(const wstring& wstrNpkPath);
	// 클릭한 줄(없으면 체크한 첫 IMG)에서 피벗을 잰다
	void					Find_Pivot();
	// 클릭한 줄이 바뀌었으면 그 IMG를 풀고, 보여 줄 프레임이 바뀌었으면 텍스처를 다시 만든다
	void					Update_Preview();

private:
	SPRITE_PACK_DESC		m_tDesc;					// 패킹 설정 (저장하지 않는다). NPK 경로와 IMG 번호는 [패킹]을 누를 때 m_tNpkUI에서 채운다
	PACK_NPK_UI				m_tNpkUI;
	PACK_PREVIEW_UI			m_tPreviewUI;
	ComPtr<Device>			m_pDevice;					// 미리보기 텍스처 생성
	PACK_RESULT_UI			m_tResultUI;
	std::string				m_strPivotMessage;			// [발밑 자동 찾기] 결과 한 줄 (UTF-8)
	bool					m_bComInitialized{ false };	// 파일, 폴더 고르기 창과 PNG(WIC)에 필요. 이 툴이 올린 몫만 내린다

public:
	virtual void			Free() override;
	static CPackTool*		Create() { return new CPackTool(); }
};

NS_END
