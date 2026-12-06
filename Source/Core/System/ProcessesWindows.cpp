#include "Core/Base/Platform.hpp"

#if UEDUMPER_WINDOWS

#include "Core/System/Processes.hpp"

#include <windows.h>

#include <tlhelp32.h>

namespace
{
	std::string toUtf8(const wchar_t* wideText)
	{
		const int size = WideCharToMultiByte(CP_UTF8, 0, wideText, -1, nullptr, 0, nullptr, nullptr);
		if (size <= 1)
			return {};

		std::string text(static_cast<size_t>(size - 1), '\0');
		WideCharToMultiByte(CP_UTF8, 0, wideText, -1, text.data(), size, nullptr, nullptr);

		return text;
	}
}

std::vector<Processes::RunningProcess> Processes::list()
{
	std::vector<RunningProcess> processes;

	const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if (snapshot == INVALID_HANDLE_VALUE)
		return processes;

	const DWORD ownProcessId = GetCurrentProcessId();

	PROCESSENTRY32W entry{};
	entry.dwSize = sizeof(entry);

	if (Process32FirstW(snapshot, &entry))
	{
		do
		{
			if (entry.th32ProcessID == 0 || entry.th32ProcessID == ownProcessId)
				continue;

			processes.push_back({ entry.th32ProcessID, toUtf8(entry.szExeFile), static_cast<int>(entry.cntThreads), {} });
		} while (Process32NextW(snapshot, &entry));
	}

	CloseHandle(snapshot);
	return processes;
}

#endif
