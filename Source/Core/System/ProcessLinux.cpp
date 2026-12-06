#include "Core/Base/Platform.hpp"

#if UEDUMPER_LINUX

#include "Core/System/Process.hpp"

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <ranges>

#include <fcntl.h>
#include <sys/uio.h>
#include <unistd.h>

namespace
{
	constexpr uint64_t pageSize = 0x1000;
	constexpr size_t commLength = 15;

	struct Mapping
	{
		uint64_t start = 0;
		uint64_t end = 0;
		uint64_t fileOffset = 0;
		std::string path;
	};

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

	std::filesystem::path procPath(const uint32_t processId, const char* entry)
	{
		return std::filesystem::path("/proc") / std::to_string(processId) / entry;
	}

	std::string readArgumentZero(const uint32_t processId)
	{
		std::ifstream file(procPath(processId, "cmdline"), std::ios::binary);

		std::string argument;
		std::getline(file, argument, '\0');

		return argument;
	}

	std::string readComm(const uint32_t processId)
	{
		std::ifstream file(procPath(processId, "comm"));

		std::string comm;
		std::getline(file, comm);

		return comm;
	}

	std::string readExecutablePath(const uint32_t processId)
	{
		std::error_code error;
		const auto path = std::filesystem::read_symlink(procPath(processId, "exe"), error);

		return error ? std::string() : path.string();
	}

	int readThreadCount(const uint32_t processId)
	{
		constexpr std::string_view threadsLabel = "Threads:";

		std::ifstream file(procPath(processId, "status"));
		std::string line;

		while (std::getline(file, line))
		{
			if (!line.starts_with(threadsLabel))
				continue;

			int threadCount = 0;
			std::istringstream(line.substr(threadsLabel.size())) >> threadCount;

			return threadCount;
		}

		return 0;
	}

	std::string readProcessName(const uint32_t processId, const std::string& comm, const std::string& argumentZero)
	{
		const auto lowerComm = toLower(comm);

		const auto executableName = baseName(readExecutablePath(processId));
		if (!executableName.empty() && toLower(executableName).starts_with(lowerComm))
			return executableName;

		const auto argumentName = baseName(argumentZero);
		if (!argumentName.empty() && toLower(argumentName).starts_with(lowerComm))
			return argumentName;

		return comm;
	}

	std::vector<uint32_t> listProcessIds()
	{
		const auto ownProcessId = static_cast<uint32_t>(getpid());

		std::vector<uint32_t> processIds;
		std::error_code error;

		for (const auto& entry : std::filesystem::directory_iterator("/proc", error))
		{
			const auto directoryName = entry.path().filename().string();
			const char* nameEnd = directoryName.data() + directoryName.size();

			uint32_t processId = 0;
			const auto [end, parseError] = std::from_chars(directoryName.data(), nameEnd, processId);

			if (parseError != std::errc() || end != nameEnd || processId == ownProcessId)
				continue;

			processIds.push_back(processId);
		}

		return processIds;
	}

	bool nameMatches(const std::string& candidate, const std::string& wantedLower)
	{
		if (candidate.empty())
			return false;

		const auto candidateLower = toLower(candidate);

		return candidateLower == wantedLower || candidateLower == wantedLower + ".exe" ||
		       candidateLower + ".exe" == wantedLower;
	}

	bool processMatches(const uint32_t processId, const std::string& wantedLower)
	{
		if (nameMatches(baseName(readArgumentZero(processId)), wantedLower))
			return true;

		if (nameMatches(baseName(readExecutablePath(processId)), wantedLower))
			return true;

		const auto comm = toLower(readComm(processId));

		return comm.size() >= commLength && wantedLower.starts_with(comm);
	}

	std::vector<Mapping> readMappings(const uint32_t processId)
	{
		std::ifstream maps(procPath(processId, "maps"));
		std::vector<Mapping> mappings;

		std::string line;

		while (std::getline(maps, line))
		{
			std::istringstream stream(line);

			std::string range;
			std::string permissions;
			std::string fileOffset;
			std::string device;
			std::string inode;
			stream >> range >> permissions >> fileOffset >> device >> inode;

			std::string path;
			std::getline(stream >> std::ws, path);

			if (path.empty() || path.front() == '[')
				continue;

			const size_t dash = range.find('-');

			mappings.push_back({
			    std::stoull(range.substr(0, dash), nullptr, 16),
			    std::stoull(range.substr(dash + 1), nullptr, 16),
			    std::stoull(fileOffset, nullptr, 16),
			    path,
			});
		}

		return mappings;
	}

	bool readChunk(const uint32_t processId, const uint64_t address, void* buffer, const size_t size)
	{
		iovec local{ buffer, size };
		iovec remote{ reinterpret_cast<void*>(address), size };

		return process_vm_readv(static_cast<pid_t>(processId), &local, 1, &remote, 1, 0) == static_cast<ssize_t>(size);
	}

	bool hasImageHeader(const uint32_t processId, const uint64_t address)
	{
		uint32_t signature = 0;

		if (!readChunk(processId, address, &signature, sizeof(signature)))
			return false;

		return (signature & 0xFFFF) == 0x5A4D || signature == 0x464C457F;
	}

	uint64_t findMainModuleBase(
	    const uint32_t processId, const std::vector<Mapping>& mappings, const std::string& processName)
	{
		const auto wantedLower = toLower(processName);
		const auto executablePath = readExecutablePath(processId);

		const auto lowestImage = [&](const auto& matches)
		{
			uint64_t lowest = 0;

			for (const auto& mapping : mappings)
			{
				if (mapping.fileOffset != 0 || !matches(mapping))
					continue;

				if ((!lowest || mapping.start < lowest) && hasImageHeader(processId, mapping.start))
					lowest = mapping.start;
			}

			return lowest;
		};

		const uint64_t namedImage = lowestImage([&](const Mapping& mapping)
		                                        { return nameMatches(baseName(mapping.path), wantedLower); });

		if (namedImage)
			return namedImage;

		return lowestImage([&](const Mapping& mapping)
		                   { return mapping.path == executablePath; });
	}
}

std::vector<RunningProcess> Process::list()
{
	std::vector<RunningProcess> processes;

	for (const uint32_t processId : listProcessIds())
	{
		const auto argumentZero = readArgumentZero(processId);
		if (argumentZero.empty())
			continue;

		const auto comm = readComm(processId);

		processes.push_back({ processId, readProcessName(processId, comm, argumentZero), readThreadCount(processId), comm });
	}

	return processes;
}

uint32_t Process::find(const std::string& processName)
{
	const auto wantedLower = toLower(processName);

	for (const uint32_t processId : listProcessIds())
	{
		if (processMatches(processId, wantedLower))
			return processId;
	}

	return 0;
}

std::expected<Process, AttachError> Process::attach(const uint32_t processId)
{
	if (!processId || !std::filesystem::exists(procPath(processId, "maps")))
		return std::unexpected(AttachError::NotFound);

	const auto mappings = readMappings(processId);
	if (mappings.empty())
		return std::unexpected(AttachError::AccessDenied);

	uint8_t probe = 0;
	errno = 0;

	if (!readChunk(processId, mappings.front().start, &probe, sizeof(probe)) && (errno == EPERM || errno == EACCES))
		return std::unexpected(AttachError::AccessDenied);

	Process process;
	process.processId = processId;
	process.processName = readProcessName(processId, readComm(processId), readArgumentZero(processId));

	const uint64_t mainModuleBase = findMainModuleBase(processId, mappings, process.processName);
	if (!mainModuleBase)
		return std::unexpected(AttachError::NoMainModule);

	process.handle = open(procPath(processId, "mem").c_str(), O_RDWR | O_CLOEXEC);

	for (const auto& module : process.modules())
	{
		if (mainModuleBase < module.baseAddress || mainModuleBase >= module.baseAddress + module.size)
			continue;

		process.mainImage = module;
		break;
	}

	process.mainImage.baseAddress = mainModuleBase;

	const uint64_t imageSize = process.readImageSize(mainModuleBase);

	if (imageSize)
		process.mainImage.size = imageSize;

	return process;
}

void Process::close()
{
	if (handle >= 0)
		::close(static_cast<int>(handle));

	handle = -1;
}

std::vector<Module> Process::modules() const
{
	std::map<std::string, Module> modulesByPath;

	for (const auto& mapping : readMappings(processId))
	{
		auto& module = modulesByPath[mapping.path];

		if (module.path.empty())
		{
			module.name = baseName(mapping.path);
			module.path = mapping.path;
			module.baseAddress = mapping.start;
		}

		const uint64_t moduleEnd = std::max(module.baseAddress + module.size, mapping.end);

		module.baseAddress = std::min(module.baseAddress, mapping.start);
		module.size = moduleEnd - module.baseAddress;
	}

	std::vector<Module> modules;
	modules.reserve(modulesByPath.size());

	for (auto& module : modulesByPath | std::views::values)
		modules.push_back(std::move(module));

	std::ranges::sort(modules, {}, &Module::baseAddress);

	return modules;
}

bool Process::read(const uint64_t address, void* buffer, const size_t size) const
{
	if (readChunk(processId, address, buffer, size))
		return true;

	auto* bytes = static_cast<uint8_t*>(buffer);
	bool complete = true;

	for (size_t done = 0; done < size;)
	{
		const uint64_t current = address + done;
		const size_t chunk = std::min<size_t>(size - done, pageSize - (current & (pageSize - 1)));

		if (!readChunk(processId, current, bytes + done, chunk))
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
	iovec local{ const_cast<void*>(buffer), size };
	iovec remote{ reinterpret_cast<void*>(address), size };

	if (process_vm_writev(static_cast<pid_t>(processId), &local, 1, &remote, 1, 0) == static_cast<ssize_t>(size))
		return true;

	if (handle < 0)
		return false;

	return pwrite(static_cast<int>(handle), buffer, size, static_cast<off_t>(address)) == static_cast<ssize_t>(size);
}

#endif
