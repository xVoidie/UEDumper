#include "Memory/Driver/Driver.hpp"

#include "Common/Logger.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

#include <fcntl.h>
#include <sys/uio.h>
#include <unistd.h>

namespace
{
	int targetProcessId = 0;
	int memoryFile = -1;

	constexpr uint64_t PAGE_SIZE = 0x1000;

	std::string toLower(std::string text)
	{
		std::ranges::transform(text, text.begin(), [](const unsigned char character)
		                       { return static_cast<char>(std::tolower(character)); });
		return text;
	}

	std::string baseName(const std::string& path)
	{
		const size_t separator = path.find_last_of("/\\");

		return separator == std::string::npos ? path : path.substr(separator + 1);
	}

	std::filesystem::path procPath(const int processId, const char* entry)
	{
		return std::filesystem::path("/proc") / std::to_string(processId) / entry;
	}

	std::string readArgumentZero(const int processId)
	{
		std::ifstream file(procPath(processId, "cmdline"), std::ios::binary);

		std::string argument;
		std::getline(file, argument, '\0');

		return argument;
	}

	std::string readComm(const int processId)
	{
		std::ifstream file(procPath(processId, "comm"));

		std::string comm;
		std::getline(file, comm);

		return comm;
	}

	std::string readExecutablePath(const int processId)
	{
		std::error_code error;
		const auto path = std::filesystem::read_symlink(procPath(processId, "exe"), error);

		return error ? std::string() : path.string();
	}

	int readThreadCount(const int processId)
	{
		std::ifstream file(procPath(processId, "status"));

		std::string line;

		while (std::getline(file, line))
		{
			if (!line.starts_with("Threads:"))
				continue;

			int threadCount = 0;
			std::istringstream(line.substr(std::strlen("Threads:"))) >> threadCount;

			return threadCount;
		}

		return 0;
	}

	std::string readProcessName(const int processId)
	{
		const std::string comm = readComm(processId);
		const std::string lowerComm = toLower(comm);

		const std::string executableName = baseName(readExecutablePath(processId));
		if (!executableName.empty() && toLower(executableName).starts_with(lowerComm))
			return executableName;

		const std::string argumentName = baseName(readArgumentZero(processId));
		if (!argumentName.empty() && toLower(argumentName).starts_with(lowerComm))
			return argumentName;

		return comm;
	}

	bool nameMatches(const std::string& candidate, const std::string& wanted)
	{
		if (candidate.empty())
			return false;

		const std::string lowerCandidate = toLower(candidate);

		return lowerCandidate == wanted || lowerCandidate == wanted + ".exe" || lowerCandidate + ".exe" == wanted;
	}

	bool processMatches(const int processId, const std::string& wanted)
	{
		if (nameMatches(baseName(readArgumentZero(processId)), wanted))
			return true;

		if (nameMatches(baseName(readExecutablePath(processId)), wanted))
			return true;

		const std::string comm = toLower(readComm(processId));

		return !comm.empty() && comm.size() >= 15 && wanted.starts_with(comm);
	}

	std::vector<int> listProcessIds()
	{
		const int ownProcessId = static_cast<int>(getpid());

		std::vector<int> processIds;
		std::error_code error;

		for (const auto& entry : std::filesystem::directory_iterator("/proc", error))
		{
			const std::string name = entry.path().filename().string();

			int processId = 0;
			const auto [end, parseError] = std::from_chars(name.data(), name.data() + name.size(), processId);

			if (parseError != std::errc() || end != name.data() + name.size() || processId == ownProcessId)
				continue;

			processIds.push_back(processId);
		}

		return processIds;
	}

	int findProcessId(const std::string& processName)
	{
		const std::string wanted = toLower(processName);

		for (const int processId : listProcessIds())
		{
			if (processMatches(processId, wanted))
				return processId;
		}

		return 0;
	}

	struct Mapping
	{
		uint64_t start = 0;
		uint64_t offset = 0;
		std::string path;
	};

	std::vector<Mapping> readMappings(const int processId)
	{
		std::ifstream maps(procPath(processId, "maps"));
		std::vector<Mapping> mappings;

		std::string line;

		while (std::getline(maps, line))
		{
			std::istringstream stream(line);

			std::string range;
			std::string permissions;
			std::string offset;
			std::string device;
			std::string inode;
			stream >> range >> permissions >> offset >> device >> inode;

			std::string path;
			std::getline(stream >> std::ws, path);

			if (path.empty() || path.front() == '[')
				continue;

			mappings.push_back({ std::stoull(range.substr(0, range.find('-')), nullptr, 16), std::stoull(offset, nullptr, 16), path });
		}

		return mappings;
	}

	bool hasImageHeader(const uint64_t address)
	{
		uint32_t magic = 0;
		Driver::read(address, &magic, sizeof(magic));

		return (magic & 0xFFFF) == 0x5A4D || magic == 0x464C457F;
	}

	uint64_t findModuleBase(const int processId, const std::string& moduleName)
	{
		const auto mappings = readMappings(processId);
		const std::string wanted = toLower(moduleName);
		const std::string executablePath = readExecutablePath(processId);

		const auto lowestMatching = [&](const auto& predicate)
		{
			uint64_t lowest = 0;

			for (const auto& mapping : mappings)
			{
				if (mapping.offset != 0 || !predicate(mapping))
					continue;

				if ((!lowest || mapping.start < lowest) && hasImageHeader(mapping.start))
					lowest = mapping.start;
			}

			return lowest;
		};

		const uint64_t namedModule = lowestMatching([&](const Mapping& mapping)
		                                            { return nameMatches(baseName(mapping.path), wanted); });

		if (namedModule)
			return namedModule;

		return lowestMatching([&](const Mapping& mapping)
		                      { return mapping.path == executablePath; });
	}

	Driver::ProcessInfo attachProcess(const int processId, const std::string& moduleName)
	{
		targetProcessId = processId;

		if (memoryFile >= 0)
			close(memoryFile);

		memoryFile = open(procPath(processId, "mem").c_str(), O_RDWR);

		return { processId, findModuleBase(processId, moduleName) };
	}

	void reportAccessError(const char* operation)
	{
		static bool reported = false;

		if (reported || (errno != EPERM && errno != EACCES))
			return;

		reported = true;
		Logger::log(LogLevel::Error, "DRIVER", "Permission denied while %s process %d. Run UEDumper as root, grant it CAP_SYS_PTRACE (setcap cap_sys_ptrace=eip), or set kernel.yama.ptrace_scope to 0.", operation, targetProcessId);
	}

	bool readChunk(const uint64_t address, void* buffer, const uint64_t size)
	{
		iovec local{ buffer, size };
		iovec remote{ reinterpret_cast<void*>(address), size };

		return process_vm_readv(targetProcessId, &local, 1, &remote, 1, 0) == static_cast<ssize_t>(size);
	}
}

void Driver::init()
{
}

Driver::ProcessInfo Driver::attach(const std::string& processName)
{
	const int processId = findProcessId(processName);

	if (!processId)
		return {};

	return attachProcess(processId, processName);
}

Driver::ProcessInfo Driver::attach(const int processId)
{
	if (!processId || !std::filesystem::exists(procPath(processId, "maps")))
		return {};

	return attachProcess(processId, readProcessName(processId));
}

std::vector<Driver::RunningProcess> Driver::listProcesses()
{
	std::vector<RunningProcess> processes;

	for (const int processId : listProcessIds())
	{
		if (readArgumentZero(processId).empty())
			continue;

		processes.push_back({ processId, readProcessName(processId), readThreadCount(processId), readComm(processId) });
	}

	return processes;
}

void Driver::read(const uint64_t address, void* buffer, const uint64_t size)
{
	if (readChunk(address, buffer, size))
		return;

	reportAccessError("reading");

	auto* bytes = static_cast<uint8_t*>(buffer);

	for (uint64_t done = 0; done < size;)
	{
		const uint64_t current = address + done;
		const uint64_t chunk = std::min(size - done, PAGE_SIZE - (current & (PAGE_SIZE - 1)));

		if (!readChunk(current, bytes + done, chunk))
			std::memset(bytes + done, 0, chunk);

		done += chunk;
	}
}

void Driver::write(const uint64_t address, const void* buffer, const uint64_t size)
{
	iovec local{ const_cast<void*>(buffer), size };
	iovec remote{ reinterpret_cast<void*>(address), size };

	if (process_vm_writev(targetProcessId, &local, 1, &remote, 1, 0) == static_cast<ssize_t>(size))
		return;

	if (memoryFile >= 0 && pwrite(memoryFile, buffer, size, static_cast<off_t>(address)) == static_cast<ssize_t>(size))
		return;

	reportAccessError("writing to");
}
