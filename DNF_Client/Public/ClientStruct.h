#pragma once
namespace Engine
{
	class CTexture;
}

namespace Client
{
	struct Avatar_Layer
	{
		CTexture*		pTexutre{nullptr};
		unsigned int	iDepth{0};
	};
	using AVATAR_LAYER = Avatar_Layer;
}
