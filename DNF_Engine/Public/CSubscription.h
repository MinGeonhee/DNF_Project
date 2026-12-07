#pragma once

NS_BEGIN(Engine)

class CSubscription
{
public:
	CSubscription() = default;
	CSubscription(DelegateHandle handle) : m_handle(handle) {}
	~CSubscription() { Reset(); }
	CSubscription(CSubscription&& rhs)
		: m_handle(rhs.m_handle)
	{
		rhs.m_handle = {};
	}
	CSubscription& operator =(CSubscription&& rhs)
	{
		if (this != &rhs)
		{
			Reset();
			m_handle = rhs.m_handle;
			rhs.m_handle = {};
		}
	}
	CSubscription(const CSubscription&) = delete;
	CSubscription& operator = (const CSubscription&) = delete;
	void Reset(){
		if (m_handle.IsValid())
		{
			m_handle.pfnUnsubscribe(m_handle.pOwner, m_handle.iID);
			m_handle = {};
		}
	}
private:
	DelegateHandle m_handle{};
};

NS_END