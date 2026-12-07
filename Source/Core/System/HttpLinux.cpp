#include "Core/Base/Platform.hpp"

#if UEDUMPER_LINUX

#include "Core/System/Http.hpp"

#include <curl/curl.h>

#include <memory>

namespace
{
	constexpr long requestTimeoutSeconds = 30;
	constexpr long httpOk = 200;

	size_t AppendResponse(char* data, const size_t size, const size_t count, void* response)
	{
		static_cast<std::string*>(response)->append(data, size * count);

		return size * count;
	}
}

std::expected<std::string, std::string> Http::Get(const std::string& url)
{
	const std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), curl_easy_cleanup);
	if (!curl)
		return std::unexpected("curl couldn't be initialized");

	std::string response;

	curl_easy_setopt(curl.get(), CURLOPT_URL, url.c_str());
	curl_easy_setopt(curl.get(), CURLOPT_FOLLOWLOCATION, 1L);
	curl_easy_setopt(curl.get(), CURLOPT_TIMEOUT, requestTimeoutSeconds);
	curl_easy_setopt(curl.get(), CURLOPT_USERAGENT, "UEDumper");
	curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION, AppendResponse);
	curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, &response);

	const auto result = curl_easy_perform(curl.get());
	if (result != CURLE_OK)
		return std::unexpected("Downloading " + url + " failed: " + curl_easy_strerror(result));

	long statusCode = 0;
	curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &statusCode);

	if (statusCode != httpOk)
		return std::unexpected("Downloading " + url + " failed with HTTP status " + std::to_string(statusCode));

	return response;
}

#endif
