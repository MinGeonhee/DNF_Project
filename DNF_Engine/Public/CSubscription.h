#pragma once

NS_BEGIN(Engine)

// nodiscard를 통해서 반환값이 없으면 경고를 띄운다. 이 경고를 무시하지말것
// 만약 무시하게 된다면 아래 RAII를 활용한 클래스의 생명주기가 해당 임시객체가 소멸되고 동시에 Unsubscribe가 되기때문
class [[nodiscard]] CSubscription
{
public:
	CSubscription() = default;
	~CSubscription() { Unsubscribe(); }
	CSubscription(CSubscription&& rhs) noexcept
		: m_handle(rhs.m_handle)
	{
		rhs.m_handle = {};
	}
	CSubscription& operator =(CSubscription&& rhs) noexcept
	{
		if (this != &rhs)
		{
			Unsubscribe();
			m_handle = rhs.m_handle;
			rhs.m_handle = {};
		}
		return *this;
	}
	CSubscription(const CSubscription&) = delete;
	CSubscription& operator = (const CSubscription&) = delete;
	void Unsubscribe(){
		if (m_handle.IsValid())
		{
			m_handle.pfnUnsubscribe(m_handle.pOwner, m_handle.iID);
			m_handle = {};
		}
	}
	bool IsActive() const {	return m_handle.IsValid(); }
private:
	// CMulticastDelegate만 Handle을 통해서 객체 생성할수잇게 막아두기
	template<class> friend class CMulticastDelegate;
	explicit CSubscription(const DelegateHandle& handle) : m_handle(handle) {}
	DelegateHandle m_handle{};
};

NS_END