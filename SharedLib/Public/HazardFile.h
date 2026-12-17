#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <vector>
#include "HazardData.h"

// 장판 프리셋 파일 (Data/Hazard/<보스>.hazard.json). 툴 Boss 탭이 저장하고 서버·클라·툴 Simulation 이 읽는다.
// 형식은 Docs/FORMAT.md 6절. 순서 = 툴 목록 순서

NS_BEGIN(Shared)

std::optional<std::vector<HAZARD_PRESET>>	Load_HazardFile(const std::filesystem::path& Path, std::string* pOutError = nullptr);
bool										Save_HazardFile(const std::filesystem::path& Path, const std::vector<HAZARD_PRESET>& vecPresets, std::string* pOutError = nullptr);

NS_END
