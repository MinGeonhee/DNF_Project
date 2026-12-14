#pragma once
#include <cstdint>
#include <optional>
#include "SharedLib_Macro.h"

NS_BEGIN(Shared)

enum class BOSS_STATE : uint8_t
{
	Combat,
	Groggy,
	Dead,
	END
};
enum class COMBAT_STATE : uint8_t
{
	Reposition,
	Execute,
	END
};

NS_END