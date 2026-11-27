#include "Common/Logger.hpp"

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <format>
#include <fstream>

void Logger::log(const LogLevel level, const std::string& origin, const char* format, ...)
{
	va_list arguments;
	va_start(arguments, format);

	va_list measureArguments;
	va_copy(measureArguments, arguments);
	const int length = std::vsnprintf(nullptr, 0, format, measureArguments);
	va_end(measureArguments);

	std::string message(length > 0 ? length : 0, '\0');

	if (length > 0)
		std::vsnprintf(message.data(), message.size() + 1, format, arguments);

	va_end(arguments);

	const std::tm time = Platform::localTime(std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()));
	const std::string originAndTime = std::format("[{:02}:{:02}:{:02} - {}]:", time.tm_hour, time.tm_min, time.tm_sec, origin);

#ifndef NDEBUG
	std::printf("%s %s\n", originAndTime.c_str(), message.c_str());
#endif

	const std::scoped_lock lock(logMutex);

	logs.push_back({ originAndTime, message, level });

	if (hasLogLevel(level, LogLevel::Normal))
		displayLogs.push_back(logs.back());
}

int Logger::getLogLevel()
{
	return logLevel == LogLevel::Normal ? 1 : 0;
}

std::string Logger::getLogLevelName()
{
	return logLevelNames[getLogLevel()];
}

void Logger::setLogLevel(const LogLevel level)
{
	logLevel = level;
}

int Logger::getEntryCount()
{
	const std::scoped_lock lock(logMutex);

	return static_cast<int>(getLogLevel() == 1 ? displayLogs.size() : logs.size());
}

Logger::Entry Logger::getEntry(const int index)
{
	const std::scoped_lock lock(logMutex);

	const auto& entries = getLogLevel() == 1 ? displayLogs : logs;

	if (index < 0 || index >= static_cast<int>(entries.size()))
		return {};

	return entries[index];
}

std::string Logger::getLastLogMessage()
{
	const std::scoped_lock lock(logMutex);

	return logs.empty() ? std::string() : logs.back().message;
}

bool Logger::exportToFile(const std::filesystem::path& path)
{
	std::ofstream file(path);
	if (!file)
		return false;

	const std::scoped_lock lock(logMutex);

	for (size_t index = 0; index < logs.size(); index++)
		file << index << " " << logs[index].originAndTime << " " << logs[index].message << '\n';

	return true;
}
