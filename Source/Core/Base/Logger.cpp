#include "Core/Base/Logger.hpp"

#include <algorithm>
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

	const std::tm now = Platform::localTime(std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()));
	const std::string time = std::format("{:02}:{:02}:{:02}", now.tm_hour, now.tm_min, now.tm_sec);

#ifndef NDEBUG
	std::printf("[%s - %s]: %s\n", time.c_str(), origin.c_str(), message.c_str());
#endif

	const std::scoped_lock lock(logMutex);

	logs.push_back({ static_cast<int>(logs.size()), time, origin, std::move(message), level });

	if (hasLogLevel(level, LogLevel::Normal))
		displayLogs.push_back(logs.back());

	revision++;
}

int Logger::getRevision()
{
	const std::scoped_lock lock(logMutex);

	return revision;
}

LogLevel Logger::getLogLevel()
{
	return logLevel;
}

void Logger::setLogLevel(const LogLevel level)
{
	logLevel = level;

	const std::scoped_lock lock(logMutex);

	revision++;
}

int Logger::getEntryCount()
{
	const std::scoped_lock lock(logMutex);

	return static_cast<int>(logLevel == LogLevel::Normal ? displayLogs.size() : logs.size());
}

std::vector<Logger::Entry> Logger::getEntries(const int first, const int count)
{
	const std::scoped_lock lock(logMutex);

	const auto& entries = logLevel == LogLevel::Normal ? displayLogs : logs;

	const int begin = std::clamp(first, 0, static_cast<int>(entries.size()));
	const int end = std::clamp(first + count, begin, static_cast<int>(entries.size()));

	return { entries.begin() + begin, entries.begin() + end };
}

Logger::Entry Logger::getLastEntry()
{
	const std::scoped_lock lock(logMutex);

	return logs.empty() ? Entry{} : logs.back();
}

bool Logger::exportToFile(const std::filesystem::path& path)
{
	std::ofstream file(path);
	if (!file)
		return false;

	const std::scoped_lock lock(logMutex);

	for (const auto& entry : logs)
		file << entry.index << " [" << entry.time << " - " << entry.origin << "]: " << entry.message << '\n';

	return true;
}
