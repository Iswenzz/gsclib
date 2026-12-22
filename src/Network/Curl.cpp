#include "Curl.hpp"

#include <filesystem>
#include <fstream>

// In seconds. A transfer may be long but not silent; a script can set its own limits with the opts.
#define CURL_CONNECT_TIMEOUT 10L
#define CURL_IDLE_TIMEOUT 60L

namespace gsclib
{
	// Requests hold a script lock that the map change waits for, so none may hang for ever.
	void Curl::SetDefaults(CURL* easy)
	{
		curl_easy_setopt(easy, CURLOPT_NOSIGNAL, 1L);
		curl_easy_setopt(easy, CURLOPT_NOPROGRESS, 1L);
		curl_easy_setopt(easy, CURLOPT_CONNECTTIMEOUT, CURL_CONNECT_TIMEOUT);
		curl_easy_setopt(easy, CURLOPT_LOW_SPEED_LIMIT, 1L);
		curl_easy_setopt(easy, CURLOPT_LOW_SPEED_TIME, CURL_IDLE_TIMEOUT);
		curl_easy_setopt(easy, CURLOPT_SSL_VERIFYPEER, 1L);
		curl_easy_setopt(easy, CURLOPT_SSL_OPTIONS, static_cast<long>(CURLSSLOPT_NATIVE_CA));

		if (const char* file = CertificateFile())
			curl_easy_setopt(easy, CURLOPT_CAINFO, file);
	}

	// The certificates of the machine: a static curl only knows the place they had where it was built. Windows has
	// a store instead, which the native option reads.
	const char* Curl::CertificateFile()
	{
#ifdef _WIN32
		return nullptr;
#else
		static const char* const file = []() -> const char*
		{
			for (const char* path : { "/etc/ssl/certs/ca-certificates.crt", "/etc/pki/tls/certs/ca-bundle.crt",
					 "/etc/ssl/ca-bundle.pem", "/etc/ssl/cert.pem" })
			{
				std::error_code error;
				if (std::filesystem::exists(path, error))
					return path;
			}
			return nullptr;
		}();
		return file;
#endif
	}

	void Curl::ApplyOpts(CURL* easy, const CurlOpts& opts)
	{
		for (const auto& [opt, param] : opts)
		{
			switch (param.type)
			{
			case VAR_INTEGER:
				curl_easy_setopt(easy, opt, static_cast<long>(param.u.intValue));
				break;
			case VAR_FLOAT:
				curl_easy_setopt(easy, opt, static_cast<long>(param.u.floatValue));
				break;
			case VAR_ISTRING:
			case VAR_STRING:
				curl_easy_setopt(easy, opt, Plugin_SL_ConvertToString(param.u.stringValue));
				break;
			}
		}
	}

	// Runs the transfer on a worker, then what is left to finish it. The status is set once and last: the script
	// reads the file and frees the request as soon as it sees the end of it.
	void Curl::Perform(CURLM* multi, CURL* easy, AsyncTask* task, const std::function<void()>& finish)
	{
		// A handle that already ran only runs again once it is added again
		curl_multi_remove_handle(multi, easy);
		curl_multi_add_handle(multi, easy);
		CURLMcode code = CURLM_OK;
		int running = 0;

		do
		{
			code = curl_multi_perform(multi, &running);
			if (code == CURLM_OK && running > 0)
				curl_multi_wait(multi, nullptr, 0, 100, nullptr);
		} while (code == CURLM_OK && running > 0 && !task->IsCancelled());

		CURLcode result = CURLE_OK;
		int left = 0;
		while (const CURLMsg* message = curl_multi_info_read(multi, &left))
		{
			if (message->msg == CURLMSG_DONE && message->data.result != CURLE_OK)
				result = message->data.result;
		}
		if (finish)
			finish();

		if (code != CURLM_OK)
			Fail(task, curl_multi_strerror(code));
		else if (result != CURLE_OK)
			Fail(task, curl_easy_strerror(result));
		else if (running > 0)
			task->Status = AsyncStatus::Cancelled;
		else
			task->Status = AsyncStatus::Successful;
	}

	void Curl::Fail(AsyncTask* task, const std::string& error)
	{
		task->Error = error;
		Plugin_Printf("^1%s\n", error.c_str());
		task->Status = AsyncStatus::Failure;
	}

	size_t Curl::WriteFile(void* ptr, size_t size, size_t nmemb, void* userdata)
	{
		auto* file = static_cast<std::ofstream*>(userdata);
		const size_t total = size * nmemb;
		file->write(static_cast<char*>(ptr), total);
		return file->good() ? total : 0;
	}
}
