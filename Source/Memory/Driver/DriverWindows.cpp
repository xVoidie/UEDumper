#include "Memory/Driver/Driver.hpp"

#include <windows.h>
#include <tlhelp32.h>

namespace
{
	HANDLE processHandle = nullptr;

	std::string toUtf8(const wchar_t* wideText)
	{
		const int size = WideCharToMultiByte(CP_UTF8, 0, wideText, -1, nullptr, 0, nullptr, nullptr);
		if (size <= 1)
			return {};

		std::string text(static_cast<size_t>(size - 1), '\0');
		WideCharToMultiByte(CP_UTF8, 0, wideText, -1, text.data(), size, nullptr, nullptr);

		return text;
	}

	int findProcessId(const std::wstring& processName)
	{
		const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
		if (snapshot == INVALID_HANDLE_VALUE)
			return 0;

		PROCESSENTRY32W entry{};
		entry.dwSize = sizeof(entry);

		int processId = 0;

		if (Process32FirstW(snapshot, &entry))
		{
			do
			{
				if (_wcsicmp(entry.szExeFile, processName.c_str()) == 0)
				{
					processId = static_cast<int>(entry.th32ProcessID);
					break;
				}
			} while (Process32NextW(snapshot, &entry));
		}

		CloseHandle(snapshot);
		return processId;
	}

	uint64_t findBaseAddress(const int processId)
	{
		const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, static_cast<DWORD>(processId));
		if (snapshot == INVALID_HANDLE_VALUE)
			return 0;

		MODULEENTRY32W module{};
		module.dwSize = sizeof(module);

		uint64_t baseAddress = 0;

		if (Module32FirstW(snapshot, &module))
			baseAddress = reinterpret_cast<uint64_t>(module.modBaseAddr);

		CloseHandle(snapshot);
		return baseAddress;
	}
}

void Driver::init()
{
}

Driver::ProcessInfo Driver::attach(const std::string& processName)
{
	const std::wstring wideName(processName.begin(), processName.end());

	return attach(findProcessId(wideName));
}

Driver::ProcessInfo Driver::attach(const int processId)
{
	if (!processId)
		return {};

	if (processHandle)
		CloseHandle(processHandle);

	processHandle = OpenProcess(PROCESS_ALL_ACCESS, FALSE, static_cast<DWORD>(processId));

	return { processId, findBaseAddress(processId) };
}

std::vector<Driver::RunningProcess> Driver::listProcesses()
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

			processes.push_back({ static_cast<int>(entry.th32ProcessID), toUtf8(entry.szExeFile) });
		} while (Process32NextW(snapshot, &entry));
	}

	CloseHandle(snapshot);
	return processes;
}

void Driver::read(const uint64_t address, void* buffer, const uint64_t size)
{
	BOOL success = ReadProcessMemory(processHandle, reinterpret_cast<LPCVOID>(address), buffer, size, nullptr);

	for (uint64_t shrink = 1; !success && shrink < size; shrink += 10)
		success = ReadProcessMemory(processHandle, reinterpret_cast<LPCVOID>(address), buffer, size - shrink, nullptr);
}

void Driver::write(const uint64_t address, const void* buffer, const uint64_t size)
{
	WriteProcessMemory(processHandle, reinterpret_cast<LPVOID>(address), buffer, size, nullptr);
}
