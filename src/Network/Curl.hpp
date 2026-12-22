#pragma once
#include "Base.hpp"

#include <functional>
#include <string>
#include <vector>

#include <curl/curl.h>

namespace gsclib
{
	using CurlOpts = std::vector<std::pair<CURLoption, VariableValue>>;

	// What the HTTP and FTP requests share.
	class Curl
	{
	public:
		static void SetDefaults(CURL* easy);
		static void ApplyOpts(CURL* easy, const CurlOpts& opts);
		static void Perform(CURLM* multi, CURL* easy, AsyncTask* task, const std::function<void()>& finish = nullptr);
		static void Fail(AsyncTask* task, const std::string& error);
		static size_t WriteFile(void* ptr, size_t size, size_t nmemb, void* userdata);

	private:
		static const char* CertificateFile();
	};
}
