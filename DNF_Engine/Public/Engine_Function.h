#pragma once

//#include "Engine_Define.h"

namespace Engine
{
	template<class T>
	void	Safe_Delete(T& Instance)
	{
		if (Instance)
		{
			delete Instance;
			Instance = nullptr;
		}
	}

	template<class T>
	void	Safe_Delete_Arr(T& Instance)
	{
		if (Instance)
		{
			delete[] Instance;
			Instance = nullptr;
		}
	}

	template<class T>
	uint32	Safe_AddRef(T& Instance)
	{
		uint32 Cnt = 0;

		if (Instance)
			Cnt = Instance->AddRef();

		return Cnt;
	}

	template<class T>
	uint32	Safe_Release(T& Instance)
	{
		uint32 Cnt = 0;

		if (Instance)
		{
			Cnt = Instance->Release();

			if (Cnt == 0)
				Instance = nullptr;
		}

		return Cnt;
	}


	inline std::string WString_To_String(const std::wstring& wstr)
	{
		int wstringsize = ::WideCharToMultiByte(CP_ACP, 0 , wstr.data() , (int)wstr.size() , nullptr ,0 ,nullptr , nullptr );

		std::string str(wstringsize,0);
		::WideCharToMultiByte(CP_ACP,0, wstr.data(), static_cast<int>(wstr.size()), &str[0] , wstringsize , nullptr , nullptr );

		return str;
	}

	inline std::wstring String_To_WString(const std::string& str)
	{
		int stringsize = ::MultiByteToWideChar(CP_ACP, 0, str.data(), (int)str.size(), nullptr, 0);

		std::wstring wstr(stringsize, 0);
		::MultiByteToWideChar(CP_ACP, 0, str.data(), static_cast<int>(str.size()), &wstr[0], stringsize);

		return wstr;
	}

	inline std::string NormalizePath(const std::filesystem::path& path)
	{
		std::string s = path.lexically_normal().string();  // ../, ./ 정리 + 문자열 변환
		std::replace(s.begin(), s.end(), '\\', '/');       // 윈도우 백슬래시 → 슬래시
		return s;
	}

	inline std::wstring NormalizePath_WString(const std::filesystem::path& path)
	{
		std::wstring s = path.lexically_normal().wstring();  // ../, ./ 정리 + 문자열 변환
		std::replace(s.begin(), s.end(), '\\', '/');       // 윈도우 백슬래시 → 슬래시
		return s;
	}

	inline XMFLOAT3 QuaternionToEulerDeg_Simple(const XMVECTOR& Quaternion)
	{
		XMFLOAT4 f;
		XMStoreFloat4(&f, Quaternion);

		// 참고: f = (x, y, z, w);

		// Pitch (X)
		float pitch = std::asin(2.f * (f.w * f.x - f.y * f.z));

		// Yaw (Y)
		float yaw = std::atan2(2.f * (f.w * f.y + f.z * f.x),
			1.f - 2.f * (f.x * f.x + f.y * f.y));

		// Roll (Z)
		float roll = std::atan2(2.f * (f.w * f.z + f.x * f.y),
			1.f - 2.f * (f.y * f.y + f.z * f.z));

		return {
			XMConvertToDegrees(pitch),
			XMConvertToDegrees(yaw),
			XMConvertToDegrees(roll)
		};
	}

}