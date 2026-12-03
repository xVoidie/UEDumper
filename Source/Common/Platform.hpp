#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <string_view>

#if defined(_WIN32)
#define UEDUMPER_WINDOWS 1
#define UEDUMPER_LINUX   0
#elif defined(__linux__)
#define UEDUMPER_WINDOWS 0
#define UEDUMPER_LINUX   1
#else
#error "UEDumper supports Windows and Linux only"
#endif

#if defined(__GNUC__) || defined(__clang__)
#define UEDUMPER_PRINTF_FORMAT(formatIndex, firstArgument) __attribute__((format(printf, formatIndex, firstArgument)))
#else
#define UEDUMPER_PRINTF_FORMAT(formatIndex, firstArgument)
#endif

namespace Platform
{
	inline std::tm localTime(const std::time_t time)
	{
		std::tm result{};

#if UEDUMPER_WINDOWS
		localtime_s(&result, &time);
#else
		localtime_r(&time, &result);
#endif

		return result;
	}

	inline bool equalsIgnoreCase(const std::string_view left, const std::string_view right)
	{
		return std::ranges::equal(left, right, [](const unsigned char leftCharacter, const unsigned char rightCharacter)
		                          { return std::tolower(leftCharacter) == std::tolower(rightCharacter); });
	}

	template <size_t Size, typename... Arguments>
	int formatTo(char (&buffer)[Size], const char* format, Arguments... arguments)
	{
		if constexpr (sizeof...(Arguments) == 0)
			return std::snprintf(buffer, Size, "%s", format);
		else
			return std::snprintf(buffer, Size, format, arguments...);
	}
}
