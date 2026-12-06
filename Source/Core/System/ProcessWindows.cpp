#include "Core/Base/Platform.hpp"

#if UEDUMPER_WINDOWS

#include "Core/System/Process.hpp"

#include <algorithm>
#include <cstring>

#include <windows.h>

#include <tlhelp32.h>

namespace
{
	constexpr uint64_t pageSize = 0x1000;

	constexpr DWORD processAccess =
	    PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION | PROCESS_QUERY_LIMITED_INFORMATION;

	std::string toUtf8(const wchar_t* wideText)
	{
		const int size = WideCharToMultiByte(CP_UTF8, 0, wideText, -1, nullptr, 0, nullptr, nullptr);
		if (size <= 1)
			return {};

		std::string text(static_cast<size_t>(size - 1), '\0');
		WideCharToMultiByte(CP_UTF8, 0, wideText, -1, text.data(), size, nullptr, nullptr);

		return text;
	}

	std::string toLower(std::string text)
	{
		std::ranges::transform(text, text.begin(), [](const unsigned char character)
		                       { return static_cast<char>(std::tolower(character)); });

		return text;
	}

	HANDLE processHandle(const intptr_t handle)
	{
		return reinterpret_cast<HANDLE>(handle);
	}

	bool readChunk(const HANDLE process, const uint64_t address, void* buffer, const size_t size)
	{
		SIZE_T bytesRead = 0;

		return ReadProcessMemory(process, reinterpret_cast<LPCVOID>(address), buffer, size, &bytesRead) &&
		       bytesRead == size;
	}
}

std::vector<RunningProcess> Process::list()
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

uint32_t Process::find(const std::string& processName)
{
	const auto wantedLower = toLower(processName);

	for (const auto& process : list())
	{
		const auto candidateLower = toLower(process.name);

		if (candidateLower == wantedLower || candidateLower == wantedLower + ".exe")
			return process.processId;
	}

	return 0;
}

std::expected<Process, AttachError> Process::attach(const uint32_t processId)
{
	if (!processId)
		return std::unexpected(AttachError::NotFound);

	const HANDLE openedProcess = OpenProcess(processAccess, FALSE, processId);

	if (!openedProcess)
	{
		const bool denied = GetLastError() == ERROR_ACCESS_DENIED;

		return std::unexpected(denied ? AttachError::AccessDenied : AttachError::NotFound);
	}

	Process process;
	process.processId = processId;
	process.handle = reinterpret_cast<intptr_t>(openedProcess);

	for (const auto& running : list())
	{
		if (running.processId != processId)
			continue;

		process.processName = running.name;
		break;
	}

	const auto modules = process.modules();
	if (modules.empty())
		return std::unexpected(AttachError::NoMainModule);

	process.mainImage = modules.front();

	return process;
}

void Process::close()
{
	if (handle != -1)
		CloseHandle(processHandle(handle));

	handle = -1;
}

std::vector<Module> Process::modules() const
{
	std::vector<Module> modules;

	const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, processId);
	if (snapshot == INVALID_HANDLE_VALUE)
		return modules;

	MODULEENTRY32W entry{};
	entry.dwSize = sizeof(entry);

	if (Module32FirstW(snapshot, &entry))
	{
		do
		{
			modules.push_back({
			    toUtf8(entry.szModule),
			    toUtf8(entry.szExePath),
			    reinterpret_cast<uint64_t>(entry.modBaseAddr),
			    entry.modBaseSize,
			});
		} while (Module32NextW(snapshot, &entry));
	}

	CloseHandle(snapshot);
	return modules;
}

bool Process::read(const uint64_t address, void* buffer, const size_t size) const
{
	const HANDLE process = processHandle(handle);

	if (readChunk(process, address, buffer, size))
		return true;

	auto* bytes = static_cast<uint8_t*>(buffer);
	bool complete = true;

	for (size_t done = 0; done < size;)
	{
		const uint64_t current = address + done;
		const size_t chunk = std::min<size_t>(size - done, pageSize - (current & (pageSize - 1)));

		if (!readChunk(process, current, bytes + done, chunk))
		{
			std::memset(bytes + done, 0, chunk);
			complete = false;
		}

		done += chunk;
	}

	return complete;
}

bool Process::write(const uint64_t address, const void* buffer, const size_t size) const
{
	SIZE_T bytesWritten = 0;

	return WriteProcessMemory(processHandle(handle), reinterpret_cast<LPVOID>(address), buffer, size, &bytesWritten) &&
	       bytesWritten == size;
}

#endif
