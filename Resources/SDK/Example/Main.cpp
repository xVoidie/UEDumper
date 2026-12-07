#include "SDK.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <fstream>

namespace
{
	template <typename Library>
	void LogEngineVersion(std::ofstream& log)
	{
		if constexpr (requires { Library::GetEngineVersion(); })
		{
			const auto engineVersion = Library::GetEngineVersion();

			if (engineVersion.IsValid())
				log << "Engine version: " << engineVersion.ToString() << std::endl;
		}
	}

	DWORD WINAPI Run(LPVOID module)
	{
		std::ofstream log("SDKExample.log");

		log << "Objects: " << UObject::ObjectCount() << std::endl;

		for (int32_t index = 0; index < 8; index++)
		{
			if (const auto* object = UObject::ObjectAt(index))
				log << index << ": " << object->GetPathName() << std::endl;
		}

		LogEngineVersion<UKismetSystemLibrary>(log);

		log.close();

		FreeLibraryAndExitThread(static_cast<HMODULE>(module), 0);
	}
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID)
{
	if (reason != DLL_PROCESS_ATTACH)
		return TRUE;

	DisableThreadLibraryCalls(instance);

	if (const auto thread = CreateThread(nullptr, 0, Run, instance, 0, nullptr))
		CloseHandle(thread);

	return TRUE;
}
