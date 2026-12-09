#pragma once
#include "CBase.h"
#include "CMulticastDelegate.h"

NS_BEGIN(Engine)

struct Example { using Signature = void(int32 i, float f); };

// 위에서 선언한 구조체 Example
// using Signautre가 곧 아래 선언한 typename Tag
class CEventBus final : public CBase
{
	using Super = CBase;
private:
	CEventBus();
	virtual	~CEventBus() = default;
	struct IChannel
	{
		virtual ~IChannel() = default;
	};

	// 멀티캐스트 래핑
	template<class Signature>
	struct Channel : IChannel
	{
		CMulticastDelegate<Signature> multicast;
	};
	HRESULT Initialize();
public:
	template<typename Tag, typename Func>
	CSubscription Add_Lambda(Func&& func)
	{
		using Sig = typename Tag::Signature;
		return Subscribe<Tag>(std::function<Sig>(std::forward<Func>(func)));
	}

	template<typename Tag>
	CSubscription Add_Static(typename Tag::Signature* pFunc)
	{
		using Sig = typename Tag::Signature;
		return Subscribe<Tag>(std::function<Sig>(pFunc));
	}

	// T-Derived, C-Base
	// 객체 타입 T와 멤버가 속한 클래스 C를 따로 추론하도록 해서
	// T==C 이거나 T가 C의 Derived인지 타입검사를 하도록하여
	// 자식 타입으로 부모함수를 binding하더라도 컴파일 통과하도록
	template<typename Tag, typename T, typename C, typename... Args>
	CSubscription Add_MemFunc(T* pObj, void (C::* memFunc)(Args...))
	{
		using Sig = typename Tag::Signature;
		static_assert(std::is_base_of_v<C, T>, "member function must belong to T or base");
		static_assert(std::is_same_v<Sig, void(Args...)>, "signature not match");
		return Subscribe<Tag>([pObj, memFunc](Args... args)
			{
				(pObj->*memFunc)(std::forward<Args>(args)...);
			});
	}

	template<typename Tag, typename T, typename C, typename... Args>
	CSubscription Add_MemFunc(T* pObj, void(C::* memFunc)(Args...) const)
	{
		using Sig = typename Tag::Signature;
		static_assert(std::is_base_of_v<C, T>, "member function must belong to T or base");
		static_assert(std::is_same_v<Sig, void(Args...)>, "signature not match");
		return Subscribe<Tag>([pObj, memFunc](Args... args)
			{
				(pObj->*memFunc)(std::forward<Args>(args)...);
			});
	}

	// 해당 Handle에서 직접 호출하는 방식
	//template<typename Tag>
	//bool Unsubscribe(DelegateHandle handle)
	//{
	//	auto itr = m_channels.find(std::type_index(typeid(Tag)));
	//	if (itr == m_channels.end()) return false;

	//	auto* pChannel = static_cast<Channel<typename Tag::Signature>*>(itr->second);
	//	return pChannel->multicast.Unsubscribe(handle);
	//}

	template<typename Tag, typename... Arg>
	void Broadcast(Arg&&... a)
	{
		auto itr = m_channels.find(std::type_index(typeid(Tag)));
		if (itr == m_channels.end()) return;

		auto* pChannel = static_cast<Channel<typename Tag::Signature>*>(itr->second);
		pChannel->multicast.Broadcast(std::forward<Arg>(a)...);
	}

	template<class Tag>
	void Clear_Channel()
	{
		auto itr = m_channels.find(std::type_index(typeid(Tag)));
		if (itr == m_channels.end()) return;

		auto* pChannel = static_cast<Channel<typename Tag::Signature>*>(itr->second);
		pChannel->multicast.Clear();
	}
private:
	void Clear_All();
	template<typename Tag>
	CSubscription Subscribe(std::function<typename Tag::Signature> func)
	{
		auto* channel = GetOrCreate<Tag>();
		return channel->multicast.Subscribe(std::move(func));
	}

	template<typename Tag>
	Channel<typename Tag::Signature>* GetOrCreate()
	{
		const std::type_index key{ typeid(Tag) };
		auto itr = m_channels.find(key);
		if (itr != m_channels.end())
			return static_cast<Channel<typename Tag::Signature>*>(itr->second);

		auto* pChannel = new Channel<typename Tag::Signature>();
		m_channels.emplace(key, pChannel);
		return pChannel;
	}
private:
	std::unordered_map<std::type_index, IChannel*> m_channels;
public:
	static CEventBus* Create();
	virtual void Free() override;
};

NS_END
