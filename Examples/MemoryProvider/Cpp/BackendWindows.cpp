#include "Backend.hpp"

#include <windows.h>

#include <psapi.h>
#include <tlhelp32.h>

constexpr DWORD ProcessAccess = PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION | PROCESS_QUERY_LIMITED_INFORMATION;

static std::string toUtf8(const wchar_t* wideText)
{
	const int requiredSize = WideCharToMultiByte(CP_UTF8, 0, wideText, -1, nullptr, 0, nullptr, nullptr);
	if (requiredSize <= 1)
		return {};

	std::string utf8Text(static_cast<std::size_t>(requiredSize - 1), '\0');
	WideCharToMultiByte(CP_UTF8, 0, wideText, -1, utf8Text.data(), requiredSize, nullptr, nullptr);
	return utf8Text;
}

static std::string protectionText(DWORD protection)
{
	switch (protection & 0xFF)
	{
	case PAGE_READONLY:
		return "r--";
	case PAGE_READWRITE:
	case PAGE_WRITECOPY:
		return "rw-";
	case PAGE_EXECUTE:
		return "--x";
	case PAGE_EXECUTE_READ:
		return "r-x";
	case PAGE_EXECUTE_READWRITE:
	case PAGE_EXECUTE_WRITECOPY:
		return "rwx";
	default:
		return "---";
	}
}

static std::vector<ModuleEntry> snapshotModules(std::uint32_t processId)
{
	std::vector<ModuleEntry> modules;

	const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, processId);
	if (snapshot == INVALID_HANDLE_VALUE)
		return modules;

	MODULEENTRY32W moduleEntry = {};
	moduleEntry.dwSize = sizeof(moduleEntry);

	if (Module32FirstW(snapshot, &moduleEntry))
	{
		do
		{
			modules.push_back({ toUtf8(moduleEntry.szModule), toUtf8(moduleEntry.szExePath), reinterpret_cast<std::uint64_t>(moduleEntry.modBaseAddr), moduleEntry.modBaseSize });
		} while (Module32NextW(snapshot, &moduleEntry));
	}

	CloseHandle(snapshot);
	return modules;
}

Backend::~Backend()
{
	detach();
}

std::vector<ProcessEntry> Backend::listProcesses()
{
	std::vector<ProcessEntry> processes;

	const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if (snapshot == INVALID_HANDLE_VALUE)
		return processes;

	const DWORD ownProcessId = GetCurrentProcessId();
	PROCESSENTRY32W processEntry = {};
	processEntry.dwSize = sizeof(processEntry);

	if (Process32FirstW(snapshot, &processEntry))
	{
		do
		{
			if (processEntry.th32ProcessID == 0 || processEntry.th32ProcessID == ownProcessId)
				continue;

			processes.push_back({ processEntry.th32ProcessID, processEntry.cntThreads, toUtf8(processEntry.szExeFile) });
		} while (Process32NextW(snapshot, &processEntry));
	}

	CloseHandle(snapshot);
	return processes;
}

Status Backend::attach(std::uint32_t processId, AttachResult& attachResult)
{
	detach();

	if (processId == 0)
		return Status::NotFound;

	const HANDLE openedProcess = OpenProcess(ProcessAccess, FALSE, processId);
	if (!openedProcess)
		return GetLastError() == ERROR_ACCESS_DENIED ? Status::AccessDenied : Status::NotFound;

	const std::vector<ModuleEntry> modules = snapshotModules(processId);
	if (modules.empty())
	{
		CloseHandle(openedProcess);
		return Status::NoMainModule;
	}

	for (const ProcessEntry& process : listProcesses())
	{
		if (process.processId == processId)
			attachResult.processName = process.name;
	}

	attachResult.mainModule = modules.front();
	attachedProcessId = processId;
	processHandle = openedProcess;
	return Status::Ok;
}

void Backend::detach()
{
	if (processHandle)
		CloseHandle(processHandle);

	processHandle = nullptr;
	attachedProcessId = 0;
}

bool Backend::isAttached() const
{
	return processHandle != nullptr;
}

std::vector<ModuleEntry> Backend::modules() const
{
	return snapshotModules(attachedProcessId);
}

std::vector<RegionEntry> Backend::regions() const
{
	std::vector<RegionEntry> regions;
	MEMORY_BASIC_INFORMATION information = {};
	std::uint64_t address = 0;

	while (VirtualQueryEx(processHandle, reinterpret_cast<LPCVOID>(address), &information, sizeof(information)) == sizeof(information))
	{
		const std::uint64_t regionBase = reinterpret_cast<std::uint64_t>(information.BaseAddress);

		if (information.State == MEM_COMMIT)
		{
			std::string path;
			if (information.Type != MEM_PRIVATE)
			{
				wchar_t mappedPath[MAX_PATH] = {};
				if (K32GetMappedFileNameW(processHandle, information.BaseAddress, mappedPath, MAX_PATH))
					path = toUtf8(mappedPath);
			}

			regions.push_back({ regionBase, information.RegionSize, protectionText(information.Protect), std::move(path) });
		}

		const std::uint64_t nextAddress = regionBase + information.RegionSize;
		if (nextAddress <= address)
			break;

		address = nextAddress;
	}

	return regions;
}

bool Backend::read(std::uint64_t address, std::span<std::uint8_t> destination) const
{
	if (destination.empty())
		return true;

	SIZE_T bytesRead = 0;
	return ReadProcessMemory(processHandle, reinterpret_cast<LPCVOID>(address), destination.data(), destination.size(), &bytesRead) && bytesRead == destination.size();
}

bool Backend::write(std::uint64_t address, std::span<const std::uint8_t> source) const
{
	if (source.empty())
		return true;

	SIZE_T bytesWritten = 0;
	return WriteProcessMemory(processHandle, reinterpret_cast<LPVOID>(address), source.data(), source.size(), &bytesWritten) && bytesWritten == source.size();
}
