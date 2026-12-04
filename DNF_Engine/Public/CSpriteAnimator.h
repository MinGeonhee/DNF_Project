#pragma once
#include "Engine_Define.h"

NS_BEGIN(Engine)

/* Sprite frame player. Logic only, owns no GPU resource.                                  */
/*  - separate images : CTexture::Create(L"..._%d.png", n) + Set_GPU_Texture(shader, Get_Frame()) */
/*  - grid sheet      : Set_Grid(cols, rows), then in the shader uv * Get_UVScale() + Get_UVOffset() */
class CSpriteAnimator final
{
public:
	/* grid sheet only. separate images keep the default 1 x 1 */
	void	Set_Grid(uint32 iCols, uint32 iRows) { m_iCols = max(iCols, 1u); m_iRows = max(iRows, 1u); }

	/* play frames [iStart, iStart + iCount) at fFPS */
	void	Play(uint32 iStart, uint32 iCount, float fFPS, bool isLoop = true, function<void()> EndFunc = nullptr)
	{
		m_vecFrames.clear(); m_strCurClip.clear();
		m_iStart = iStart; m_iCount = max(iCount, 1u); m_fFPS = fFPS; m_isLoop = isLoop;
		m_EndFunc = EndFunc; m_fAcc = 0.f; m_isPlaying = true;
	}

	/* play the given frame indices in order, e.g. { 3, 4, 4, 7, 2 } (any order, repeats allowed) */
	void	Play(const vector<uint32>& vecFrames, float fFPS, bool isLoop = true, function<void()> EndFunc = nullptr)
	{
		if (vecFrames.empty()) return;

		Play(0, (uint32)vecFrames.size(), fFPS, isLoop, EndFunc);
		m_vecFrames = vecFrames;
	}
	/* name a frame range once : Add_Clip("Idle", 0, 3, 8.f) = frames 0 ~ 3 (both ends included) */
	void	Add_Clip(const string& strName, uint32 iFirst, uint32 iLast, float fFPS, bool isLoop = true)
	{
		m_umapClips[strName] = CLIP{ iFirst, max(iLast, iFirst) - iFirst + 1, fFPS, isLoop };
	}

	/* play by name. Safe to call every frame : the same clip keeps playing unless isRestart. false = unknown name */
	bool	Play_Clip(const string& strName, function<void()> EndFunc = nullptr, bool isRestart = false)
	{
		auto iter = m_umapClips.find(strName);
		if (iter == m_umapClips.end()) return false;

		if (!isRestart && m_isPlaying && m_strCurClip == strName) return true;

		const CLIP& tClip = iter->second;
		Play(tClip.iStart, tClip.iCount, tClip.fFPS, tClip.isLoop, EndFunc);
		m_strCurClip = strName;
		return true;
	}
	const string&	Get_CurClip() const { return m_strCurClip; }

	void	Stop() { m_isPlaying = false; }

	void	Update(float DT)
	{
		if (!m_isPlaying) return;

		m_fAcc += DT * m_fFPS;
		if (m_fAcc < (float)m_iCount) return;

		if (m_isLoop)
			m_fAcc = fmodf(m_fAcc, (float)m_iCount);
		else
		{
			/* hold the last frame */
			m_fAcc = (float)m_iCount - 0.001f;
			m_isPlaying = false;
			if (m_EndFunc) m_EndFunc();
		}
	}

	bool	Is_Playing()	const { return m_isPlaying; }
	uint32	Get_Frame()		const { return m_vecFrames.empty() ? m_iStart + (uint32)m_fAcc : m_vecFrames[(uint32)m_fAcc]; }
	Float2	Get_UVScale()	const { return Float2{ 1.f / m_iCols, 1.f / m_iRows }; }
	Float2	Get_UVOffset()	const
	{
		uint32 iFrame = Get_Frame();
		return Float2{ (float)(iFrame % m_iCols) / m_iCols, (float)(iFrame / m_iCols % m_iRows) / m_iRows };
	}

private:
	struct CLIP { uint32 iStart; uint32 iCount; float fFPS; bool isLoop; };

	unordered_map<string, CLIP>	m_umapClips;
	string				m_strCurClip;		/* empty = not playing a named clip */
	uint32				m_iCols{ 1 };
	uint32				m_iRows{ 1 };
	vector<uint32>		m_vecFrames;		/* empty = contiguous range from m_iStart */
	uint32				m_iStart{ 0 };
	uint32				m_iCount{ 1 };
	float				m_fFPS{ 0.f };
	float				m_fAcc{ 0.f };
	bool				m_isLoop{ true };
	bool				m_isPlaying{ false };
	function<void()>	m_EndFunc;
};

NS_END
