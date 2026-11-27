#pragma once

#include "Common/Platform.hpp"

#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

enum class LogLevel : int
{
	Debug = 2 << 0,
	Info = 2 << 1,
	Warning = 2 << 2,
	Error = 2 << 3,
	Normal = Info | Warning | Error,
	All = Debug | Normal,
};

constexpr bool hasLogLevel(const LogLevel level, const LogLevel mask)
{
	return (static_cast<int>(level) & static_cast<int>(mask)) != 0;
}

class Logger
{
public:
	struct Entry
	{
		std::string originAndTime;
		std::string message;
		LogLevel level = LogLevel::Info;
	};

	static inline const char* logLevelNames[] = {
		"Everything",
		"Infos, warnings and errors",
	};

private:
	static inline std::mutex logMutex{};
	static inline std::vector<Entry> logs{};
	static inline std::vector<Entry> displayLogs{};
	static inline LogLevel logLevel = LogLevel::Normal;

public:
	static void log(LogLevel level, const std::string& origin, const char* format, ...) UEDUMPER_PRINTF_FORMAT(3, 4);

	static int getLogLevel();

	static std::string getLogLevelName();

	static void setLogLevel(LogLevel level);

	static int getEntryCount();

	static Entry getEntry(int index);

	static std::string getLastLogMessage();

	static bool exportToFile(const std::filesystem::path& path);
};
