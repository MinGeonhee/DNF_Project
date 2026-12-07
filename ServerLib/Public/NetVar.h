#pragma once
/* 이름(string)으로 등록해 두는 기초 타입 값 저장소 + 그 값을 int처럼 쓰는 래퍼
   - CVarStore : 값의 실제 보관소. 클라 / 엔진 / 서버 어디서든 같은 이름으로 같은 값을 꺼냄
   - NetVar<T> : 저장소 항목을 가리키는 손잡이. 대입하면 값이 바뀐 경우에만 dirty가 자동으로 찍힘
   - 동기화(isSync)는 등록할 때 정함. 보낼 때는 Consume_Dirty로 "sync + dirty"인 것만 꺼내감
   - static 없음 : 저장소 인스턴스를 하나만 만들면 DLL / EXE가 같이 링크해도 값이 갈라지지 않음
   - 락 없음 : 로직 스레드 하나에서만 사용 (수신 스레드에서 직접 건드리지 말 것) */
#include <cassert>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <variant>

namespace Net
{
	// VarValue = bool, int32_t,uint32_t,int64_t,float 총 5개중 1개
	// 정해진 타입 별로만 저장이 가능함
	using VarValue = std::variant<bool, int32_t, uint32_t, int64_t, float>;

	struct VarEntry
	{
		VarValue	Value{};
		bool		isSync{ false };	/* 네트워크로 보낼지 */
		bool		isDirty{ false };	/* 마지막으로 꺼내간 뒤에 바뀌었는지 */
	};

	class CVarStore
	{
	public:
		/* 이미 있는 이름이면 기존 항목을 그대로 돌려줌 (Init / isSync는 처음 등록한 쪽 기준)
		   sync 변수는 dirty 상태로 시작 → 한 번도 안 바뀐 초기값도 상대에게 한 번은 전달됨 */
		VarEntry& Register(const std::string& strKey, VarValue Init, bool isSync)
		{
			return m_umapVars.try_emplace(strKey, VarEntry{ Init, isSync, isSync }).first->second;
		}

		/* (재)접속 직후 : 지금 값을 전부 다시 보내도록 */
		void Mark_AllDirty()
		{
			for (auto& [strKey, tEntry] : m_umapVars) tEntry.isDirty = tEntry.isSync;
		}

		/* 이름이 strPrefix로 시작하는 항목 삭제 (나간 접속자의 값 정리).
		   지워지는 항목을 가리키는 NetVar가 있으면 안 됨 → 남의 값은 NetVar로 잡지 말고 Find로 읽을 것 */
		void Erase_Prefix(const std::string& strPrefix)
		{
			for (auto iter = m_umapVars.begin(); iter != m_umapVars.end(); )
				iter = iter->first.compare(0, strPrefix.size(), strPrefix) == 0 ? m_umapVars.erase(iter) : std::next(iter);
		}

		VarEntry* Find(const std::string& strKey)
		{
			auto iter = m_umapVars.find(strKey);
			return iter == m_umapVars.end() ? nullptr : &iter->second;
		}

		/* sync + dirty 인 항목마다 Fn(이름, 값)을 부르고 dirty를 내림. 프레임 끝에 한 번 호출 */
		template <typename F>
		void Consume_Dirty(F&& Fn)
		{
			/* ponytail: 매번 전체 순회. 변수가 수천 개가 되면 dirty 목록을 따로 관리 */
			for (auto& [strKey, tEntry] : m_umapVars)
			{
				if (!tEntry.isDirty) continue;
				tEntry.isDirty = false;
				if (tEntry.isSync) Fn(strKey, tEntry.Value);
			}
		}

		/* 목록 보기용 (디버그 화면 등) */
		const std::unordered_map<std::string, VarEntry>& Get_Vars() const { return m_umapVars; }

	private:
		/* unordered_map은 항목이 늘어도 기존 항목의 주소가 안 바뀜 → NetVar가 포인터로 들고 있어도 안전 */
		std::unordered_map<std::string, VarEntry>	m_umapVars;
	};

	template <typename T>
	class NetVar
	{
	public:
		/* 멤버로 먼저 선언해 두고 나중에 등록 결과를 대입하는 용도. 대입 전에는 사용 금지 */
		NetVar() = default;

		NetVar(CVarStore& Store, const std::string& strKey, T Init = T{}, bool isSync = false)
			: m_pEntry(&Store.Register(strKey, Init, isSync))
		{
			assert(std::holds_alternative<T>(m_pEntry->Value) && "같은 이름이 다른 타입으로 이미 등록됨");
		}

		T Get() const { return std::get<T>(m_pEntry->Value); }

		void Set(T value)
		{
			if (Get() == value) return;		/* 같은 값이면 dirty 안 찍음 */
			m_pEntry->Value = value;
			m_pEntry->isDirty = true;
		}

		/* int처럼 쓰기 : hp -= 10, if (hp > 0) ... */
		operator T() const				{ return Get(); }
		NetVar& operator=(T value)		{ Set(value); return *this; }
		NetVar& operator+=(T value)		{ Set(Get() + value); return *this; }
		NetVar& operator-=(T value)		{ Set(Get() - value); return *this; }

	private:
		VarEntry*	m_pEntry{ nullptr };	/* 문자열 조회는 등록할 때 한 번만 */
	};
}
