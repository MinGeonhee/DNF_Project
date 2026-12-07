#pragma once
#define DIRECTINPUT_VERSION 0x0800
#pragma warning(disable:4251)
#pragma warning(disable:4275)

//DirectX_11
#include <d3d11.h>
#include <DirectXMath.h>
#include <DirectXCollision.h>
#pragma comment(lib, "dinput8.lib")
#pragma comment(lib, "dxguid.lib") 
#pragma comment(lib,"d3d11.lib")

#include <dinput.h>


//#include <normal>
#pragma push_macro("new")
#undef new
#include "json.hpp"
using json = nlohmann::json;
#pragma pop_macro("new")

#include <Fx11/d3dx11effect.h>
#include <DDSTextureLoader.h>
#include <WICTextureLoader.h>
#include <PrimitiveBatch.h>
#include <Effects.h>
#include <VertexTypes.h>

#include <SpriteBatch.h>
#include <SpriteFont.h>

#include <d3dcompiler.h>
using namespace DirectX;


//ImGui
#ifdef _DEBUG
#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"
#endif


#include <vector>
#include <list>
#include <map>
#include <algorithm>
#include <functional>
#include <string>
#include <unordered_map>
#include <stack>
#include <queue>
#include <array>
#include <ctime>
#include <set>

#include <type_traits>
#include <typeindex>

#include <filesystem>
#include <iostream>
#include <fstream>
#include <ostream>

using namespace std::filesystem;


//Smart Pointer
#include <memory>
#include <wrl.h>

//Thread
#include <process.h>

// My Define Include Header
#include "Engine_Enum.h"
#include "Engine_Macro.h"
#include "Engine_Struct.h"
#include "Engine_Typedef.h"
#include "Engine_Function.h"

// Using Namespace
using namespace std;
//using namespace Engine;
//using namespace DirectX;
using namespace Microsoft::WRL;
#pragma once
#define DIRECTINPUT_VERSION 0x0800
#pragma warning(disable:4251)
#pragma warning(disable:4275)


#pragma region DeBug Leak Code
//Debug Leak

#ifdef _DEBUG

#define _CRTDBG_MAP_ALLOC
#include <stdlib.h>
#include <crtdbg.h>

#ifndef DBG_NEW 

#define DBG_NEW new ( _NORMAL_BLOCK , __FILE__ , __LINE__ ) 
#define new DBG_NEW 

#endif
#endif

#pragma endregion

