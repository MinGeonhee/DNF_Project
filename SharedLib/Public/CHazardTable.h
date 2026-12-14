#pragma once
#include <optional>
#include <unordered_map>
#include <vector>
#include <string>
#include <algorithm>
#include "PatternData.h"
#include "HazardData.h"
#include "SharedMath.h"

NS_BEGIN(Shared)

class CHazardTable
{
public:
	static std::optional<CHazardTable> Create(const std::vector<HAZARD_PRESET>& vecPresets, uint32_t iTickMs, std::string* pOutError = nullptr);
	const COMPILED_HAZARD* Find(const std::string& strId) const {
		auto itr = m_umapPresets.find(strId);
		if (itr == m_umapPresets.end())
			return nullptr;
		return &itr->second;
	}
private:
	std::unordered_map<std::string, COMPILED_HAZARD> m_umapPresets;
};

NS_END