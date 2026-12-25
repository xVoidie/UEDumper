#include "Backend.hpp"
#include "WindowsQueries.hpp"

#include <windows.h>

#include <tlhelp32.h>

constexpr DWORD ProcessAccess = PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION | PROCESS_QUERY_LIMITED_INFORMATION;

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

bool Backend::initialize()
{
	return true;
}

bool Backend::canWrite()
{
	return true;
}

std::vector<ProcessEntry> Backend::listProcesses()
{
	return runningProcesses();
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

	attachResult.processName = runningProcessName(processId);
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
	return memoryRegions(processHandle);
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
