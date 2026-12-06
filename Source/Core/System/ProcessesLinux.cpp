#include "Core/Base/Platform.hpp"

#if UEDUMPER_LINUX

#include "Core/System/Processes.hpp"

#include <charconv>
#include <filesystem>
#include <fstream>
#include <sstream>

#include <unistd.h>

namespace
{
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
}

std::vector<Processes::RunningProcess> Processes::list()
{
	const auto ownProcessId = static_cast<uint32_t>(getpid());

	std::vector<RunningProcess> processes;
	std::error_code error;

	for (const auto& entry : std::filesystem::directory_iterator("/proc", error))
	{
		const auto directoryName = entry.path().filename().string();

		uint32_t processId = 0;
		const auto [end, parseError] = std::from_chars(directoryName.data(), directoryName.data() + directoryName.size(), processId);

		if (parseError != std::errc() || end != directoryName.data() + directoryName.size() || processId == ownProcessId)
			continue;

		const auto argumentZero = readArgumentZero(processId);
		if (argumentZero.empty())
			continue;

		const auto comm = readComm(processId);

		processes.push_back({ processId, readProcessName(processId, comm, argumentZero), readThreadCount(processId), comm });
	}

	return processes;
}

#endif
