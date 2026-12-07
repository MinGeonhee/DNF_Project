#pragma once
#include "Engine_Define.h"

NS_BEGIN(Engine)

class CSpriteAnimator final
{
public:
	struct CLIP
	{
		wstring			wstrName{};
		vector<uint32>	vecFrames{};		/* 재생할 프레임 번호를 순서대로. 예: { 3, 4, 4, 7, 2 } (순서 자유, 반복 가능) */
		float			fFPS{};
		bool			isLoop{ true };
	};
public:
	/* grid sheet only. separate images keep the default 1 x 1 */
	void	Set_Grid(uint32 iCols, uint32 iRows) { m_iCols = max(iCols, 1u); m_iRows = max(iRows, 1u); }

	/* 이름 없이 바로 재생. 프레임 번호를 적힌 순서대로 fFPS 속도로 넘김 */
	void	Play(const vector<uint32>& vecFrames, float fFPS, bool isLoop = true, function<void()> EndFunc = nullptr)
	{
		if (vecFrames.empty()) return;

		m_vecFrames = vecFrames; m_wstrCurClip.clear();
		m_fFPS = fFPS; m_isLoop = isLoop;
		m_EndFunc = EndFunc; m_fAcc = 0.f; m_isPlaying = true;
	}

	/* 클립 등록 : Add_Clip(L"Idle", { 0, 1, 2, 3 }, 8.f). 같은 이름이면 덮어씀. 프레임이 비어 있으면 무시 */
	void	Add_Clip(const CLIP& tClip)
	{
		if (tClip.vecFrames.empty()) return;

		m_umapClips[tClip.wstrName] = tClip;
	}
	void	Add_Clip(const wstring& wstrName, const vector<uint32>& vecFrames, float fFPS, bool isLoop = true)
	{
		Add_Clip(CLIP{ wstrName, vecFrames, fFPS, isLoop });
	}

	/* play by name. Safe to call every frame : the same clip keeps playing unless isRestart. false = unknown name */
	bool	Play_Clip(const wstring& wstrName, function<void()> EndFunc = nullptr, bool isRestart = false)
	{
		auto iter = m_umapClips.find(wstrName);
		if (iter == m_umapClips.end()) return false;

		if (!isRestart && m_isPlaying && m_wstrCurClip == wstrName) return true;

		const CLIP& tClip = iter->second;
		Play(tClip.vecFrames, tClip.fFPS, tClip.isLoop, EndFunc);
		m_wstrCurClip = wstrName;
		return true;
	}
	const wstring&	Get_CurClip() const { return m_wstrCurClip; }

	void	Stop() { m_isPlaying = false; }

	void	Update(float DT)
	{
		if (!m_isPlaying) return;

		const float fCount = (float)m_vecFrames.size();

		m_fAcc += DT * m_fFPS;
		if (m_fAcc < fCount) return;

		if (m_isLoop)
			m_fAcc = fmodf(m_fAcc, fCount);
		else
		{
			/* hold the last frame */
			m_fAcc = fCount - 0.001f;
			m_isPlaying = false;
			if (m_EndFunc) m_EndFunc();
		}
	}

	bool	Is_Playing()	const { return m_isPlaying; }
	uint32	Get_Frame()		const { return m_vecFrames.empty() ? 0 : m_vecFrames[(uint32)m_fAcc]; }
	Float2	Get_UVScale()	const { return Float2{ 1.f / m_iCols, 1.f / m_iRows }; }
	Float2	Get_UVOffset()	const
	{
		uint32 iFrame = Get_Frame();
		return Float2{ (float)(iFrame % m_iCols) / m_iCols, (float)(iFrame / m_iCols % m_iRows) / m_iRows };
	}
private:
	unordered_map<wstring, CLIP> m_umapClips;	/* 등록된 클립 모음 */
	wstring				m_wstrCurClip;				/* 재생 중인 클립 이름 (비어 있으면 이름 없는 재생) */
	uint32				m_iCols{ 1 };				/* 가로 칸 수, 열 (스프라이트 시트 전용) */
	uint32				m_iRows{ 1 };				/* 세로 칸 수, 행 (스프라이트 시트 전용) */
	vector<uint32>		m_vecFrames;				/* 지금 재생 중인 프레임 번호 목록 */
	float				m_fFPS{ 0.f };				/* 재생 속도 (1초에 넘기는 장 수) */
	float				m_fAcc{ 0.f };				/* m_vecFrames 안에서의 현재 위치 (정수 부분이 몇 번째 칸인지) */
	bool				m_isLoop{ true };			/* 끝나면 처음으로 돌아갈지 */
	bool				m_isPlaying{ false };		/* 지금 재생 중인지 */
	function<void()>	m_EndFunc;					/* 반복 없는 재생이 끝났을 때 한 번 불리는 함수 나중에 Event Bus로 연동될 예정 */
};

NS_END
