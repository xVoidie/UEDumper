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
#include <sys/stat.h>
#include <sys/uio.h>
#include <unistd.h>

namespace
{
	constexpr uint64_t pageSize = 0x1000;
	constexpr size_t commLength = 15;
	constexpr std::string_view androidPackageExtension = ".apk";

	struct Mapping
	{
		uint64_t start = 0;
		uint64_t end = 0;
		uint64_t fileOffset = 0;
		std::string permissions;
		std::string path;
	};

	std::string ToLower(std::string text)
	{
		std::ranges::transform(text, text.begin(), [](const unsigned char character)
		                       { return static_cast<char>(std::tolower(character)); });

		return text;
	}

	std::string BaseName(const std::string& path)
	{
		const size_t separator = path.find_last_of("/\\");

		return separator == std::string::npos ? path : path.substr(separator + 1);
	}

	std::filesystem::path ProcPath(const uint32_t processId, const char* entry)
	{
		return std::filesystem::path("/proc") / std::to_string(processId) / entry;
	}

	std::string ReadArgumentZero(const uint32_t processId)
	{
		std::ifstream file(ProcPath(processId, "cmdline"), std::ios::binary);

		std::string argument;
		std::getline(file, argument, '\0');

		return argument;
	}

	std::string ReadComm(const uint32_t processId)
	{
		std::ifstream file(ProcPath(processId, "comm"));

		std::string comm;
		std::getline(file, comm);

		return comm;
	}

	uint64_t ReadResidentPages(const uint32_t processId)
	{
		std::ifstream file(ProcPath(processId, "statm"));

		uint64_t totalPages = 0;
		uint64_t residentPages = 0;
		file >> totalPages >> residentPages;

		return residentPages;
	}

	std::string ReadExecutablePath(const uint32_t processId)
	{
		std::error_code error;
		const auto path = std::filesystem::read_symlink(ProcPath(processId, "exe"), error);

		return error ? std::string() : path.string();
	}

	bool IsSystemProcess(const uint32_t processId)
	{
		constexpr uid_t firstUserId = 1000;

		struct stat information{};

		if (stat(ProcPath(processId, "").c_str(), &information) != 0)
			return true;

		return information.st_uid < firstUserId;
	}

	int ReadThreadCount(const uint32_t processId)
	{
		constexpr std::string_view threadsLabel = "Threads:";

		std::ifstream file(ProcPath(processId, "status"));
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

	std::string ReadProcessName(const uint32_t processId, const std::string& comm, const std::string& argumentZero)
	{
		const auto lowerComm = ToLower(comm);

		const auto executableName = BaseName(ReadExecutablePath(processId));
		const auto argumentName = BaseName(argumentZero);

		if (executableName.starts_with("app_process") && argumentName.contains('.'))
			return argumentName + std::string(androidPackageExtension);

		if (!executableName.empty() && ToLower(executableName).starts_with(lowerComm))
			return executableName;

		if (!argumentName.empty() && ToLower(argumentName).starts_with(lowerComm))
			return argumentName;

		if (comm.size() >= commLength && ToLower(argumentName).ends_with(lowerComm))
			return argumentName;

		if (ToLower(argumentName).ends_with(".exe"))
			return argumentName;

		return comm;
	}

	std::vector<uint32_t> ListProcessIds()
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

	bool NameMatches(const std::string& candidate, const std::string& wantedLower)
	{
		if (candidate.empty())
			return false;

		const auto candidateLower = ToLower(candidate);

		return candidateLower == wantedLower || candidateLower == wantedLower + ".exe" ||
		       candidateLower + ".exe" == wantedLower;
	}

	bool ProcessMatches(const uint32_t processId, const std::string& wantedLower)
	{
		if (NameMatches(BaseName(ReadArgumentZero(processId)), wantedLower))
			return true;

		if (NameMatches(BaseName(ReadExecutablePath(processId)), wantedLower))
			return true;

		const auto comm = ToLower(ReadComm(processId));

		return comm.size() >= commLength && wantedLower.starts_with(comm);
	}

	std::vector<Mapping> ReadMappings(const uint32_t processId, const bool includeAnonymous = false)
	{
		std::ifstream maps(ProcPath(processId, "maps"));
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

			const bool isAnonymous = path.empty() || path.front() == '[';

			if (isAnonymous && !includeAnonymous)
				continue;

			const size_t dash = range.find('-');

			mappings.push_back({
			    std::stoull(range.substr(0, dash), nullptr, 16),
			    std::stoull(range.substr(dash + 1), nullptr, 16),
			    std::stoull(fileOffset, nullptr, 16),
			    permissions,
			    path,
			});
		}

		return mappings;
	}

	bool ReadChunk(const uint32_t processId, const uint64_t address, void* buffer, const size_t size)
	{
		iovec local{ buffer, size };
		iovec remote{ reinterpret_cast<void*>(address), size };

		return process_vm_readv(static_cast<pid_t>(processId), &local, 1, &remote, 1, 0) == static_cast<ssize_t>(size);
	}

	bool HasImageHeader(const uint32_t processId, const uint64_t address)
	{
		uint32_t signature = 0;

		if (!ReadChunk(processId, address, &signature, sizeof(signature)))
			return false;

		return (signature & 0xFFFF) == 0x5A4D || signature == 0x464C457F;
	}

	bool IsWineExecutableImage(const uint32_t processId, const Mapping& mapping)
	{
		constexpr uint32_t peSignature = 0x4550;
		constexpr uint16_t dllCharacteristic = 0x2000;
		constexpr uint16_t pe32PlusMagic = 0x20B;

		if (!mapping.path.starts_with("/memfd:") || mapping.fileOffset != 0)
			return false;

		uint16_t dosSignature = 0;
		uint32_t peOffset = 0;

		if (!ReadChunk(processId, mapping.start, &dosSignature, sizeof(dosSignature)) || dosSignature != 0x5A4D)
			return false;

		if (!ReadChunk(processId, mapping.start + 0x3C, &peOffset, sizeof(peOffset)))
			return false;

		const uint64_t peHeader = mapping.start + peOffset;

		uint32_t signature = 0;
		uint16_t characteristics = 0;
		uint16_t optionalMagic = 0;
		uint64_t imageBase = 0;

		const bool headerRead = ReadChunk(processId, peHeader, &signature, sizeof(signature)) &&
		                        ReadChunk(processId, peHeader + 22, &characteristics, sizeof(characteristics)) &&
		                        ReadChunk(processId, peHeader + 24, &optionalMagic, sizeof(optionalMagic)) &&
		                        ReadChunk(processId, peHeader + 48, &imageBase, sizeof(imageBase));

		if (!headerRead || signature != peSignature || optionalMagic != pe32PlusMagic)
			return false;

		return !(characteristics & dllCharacteristic) && imageBase == mapping.start;
	}

	uint64_t FindMainModuleBase(
	    const uint32_t processId, const std::vector<Mapping>& mappings, const std::string& processName)
	{
		const auto wantedLower = ToLower(processName);
		const auto executablePath = ReadExecutablePath(processId);

		const auto lowestImage = [&](const auto& matches)
		{
			uint64_t lowest = 0;

			for (const auto& mapping : mappings)
			{
				if (mapping.fileOffset != 0 || !matches(mapping))
					continue;

				if ((!lowest || mapping.start < lowest) && HasImageHeader(processId, mapping.start))
					lowest = mapping.start;
			}

			return lowest;
		};

		const uint64_t wineImage = lowestImage([&](const Mapping& mapping)
		                                       { return IsWineExecutableImage(processId, mapping); });

		if (wineImage)
			return wineImage;

		if (BaseName(executablePath).starts_with("app_process"))
		{
			const uint64_t androidGameLibrary = lowestImage([](const Mapping& mapping)
			                                                { return mapping.path.ends_with("/libUE4.so") || mapping.path.ends_with("/libUnreal.so"); });

			if (androidGameLibrary)
				return androidGameLibrary;
		}

		const uint64_t namedImage = lowestImage([&](const Mapping& mapping)
		                                        { return NameMatches(BaseName(mapping.path), wantedLower); });

		if (namedImage)
			return namedImage;

		return lowestImage([&](const Mapping& mapping)
		                   { return mapping.path == executablePath; });
	}
}

std::vector<RunningProcess> Process::NativeList()
{
	std::vector<RunningProcess> processes;

	for (const uint32_t processId : ListProcessIds())
	{
		const auto argumentZero = ReadArgumentZero(processId);
		if (argumentZero.empty())
			continue;

		const auto comm = ReadComm(processId);

		processes.push_back({ processId, ReadProcessName(processId, comm, argumentZero), ReadThreadCount(processId), comm, IsSystemProcess(processId) });
	}

	return processes;
}

uint32_t Process::NativeFind(const std::string& processName)
{
	auto wantedLower = ToLower(processName);

	if (wantedLower.ends_with(androidPackageExtension))
		wantedLower.resize(wantedLower.size() - androidPackageExtension.size());

	uint32_t foundProcessId = 0;
	uint64_t foundResidentPages = 0;

	for (const uint32_t processId : ListProcessIds())
	{
		if (!ProcessMatches(processId, wantedLower))
			continue;

		const uint64_t residentPages = ReadResidentPages(processId);

		if (!foundProcessId || residentPages > foundResidentPages)
		{
			foundProcessId = processId;
			foundResidentPages = residentPages;
		}
	}

	return foundProcessId;
}

std::expected<Process, AttachError> Process::NativeAttach(const uint32_t processId)
{
	if (!processId || !std::filesystem::exists(ProcPath(processId, "maps")))
		return std::unexpected(AttachError::NotFound);

	const auto mappings = ReadMappings(processId);
	if (mappings.empty())
		return std::unexpected(AttachError::AccessDenied);

	uint8_t probe = 0;
	errno = 0;

	if (!ReadChunk(processId, mappings.front().start, &probe, sizeof(probe)) && (errno == EPERM || errno == EACCES))
		return std::unexpected(AttachError::AccessDenied);

	Process process;
	process.processId = processId;
	process.processName = ReadProcessName(processId, ReadComm(processId), ReadArgumentZero(processId));

	const uint64_t mainModuleBase = FindMainModuleBase(processId, mappings, process.processName);
	if (!mainModuleBase)
		return std::unexpected(AttachError::NoMainModule);

	process.handle = open(ProcPath(processId, "mem").c_str(), O_RDWR | O_CLOEXEC);

	for (const auto& module : process.Modules())
	{
		if (mainModuleBase < module.baseAddress || mainModuleBase >= module.baseAddress + module.size)
			continue;

		process.mainImage = module;
		break;
	}

	process.mainImage.baseAddress = mainModuleBase;

	if (process.mainImage.path.starts_with("/memfd:"))
		process.mainImage.name = process.processName;

	const uint64_t imageSize = process.ReadImageSize(mainModuleBase);

	if (imageSize)
		process.mainImage.size = imageSize;

	return process;
}

void Process::Close()
{
	if (handle >= 0)
		::close(static_cast<int>(handle));

	handle = -1;
}

std::vector<Module> Process::NativeModules() const
{
	std::map<std::string, Module> modulesByPath;

	for (const auto& mapping : ReadMappings(processId))
	{
		auto& module = modulesByPath[mapping.path];

		if (module.path.empty())
		{
			module.name = BaseName(mapping.path);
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
	{
		module.size = std::max(module.size, ReadImageSize(module.baseAddress));
		modules.push_back(std::move(module));
	}

	std::ranges::sort(modules, {}, &Module::baseAddress);

	return modules;
}

std::vector<MemoryRegion> Process::NativeRegions() const
{
	std::vector<MemoryRegion> regions;

	for (const auto& mapping : ReadMappings(processId, true))
		regions.push_back({ mapping.start, mapping.end - mapping.start, mapping.permissions.substr(0, 3), mapping.path });

	return regions;
}

bool Process::NativeRead(const uint64_t address, void* buffer, const size_t size) const
{
	if (ReadChunk(processId, address, buffer, size))
		return true;

	auto* bytes = static_cast<uint8_t*>(buffer);
	bool complete = true;

	for (size_t done = 0; done < size;)
	{
		const uint64_t current = address + done;
		const size_t chunk = std::min<size_t>(size - done, pageSize - (current & (pageSize - 1)));

		if (!ReadChunk(processId, current, bytes + done, chunk))
		{
			std::memset(bytes + done, 0, chunk);
			complete = false;
		}

		done += chunk;
	}

	return complete;
}

bool Process::NativeWrite(const uint64_t address, const void* buffer, const size_t size) const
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
