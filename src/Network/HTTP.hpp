#pragma once
#include "Curl.hpp"

#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace gsclib
{
	struct HttpRequest
	{
		CURL* Easy = nullptr;
		CURLM* Multi = nullptr;
		curl_slist* Headers = nullptr;
		std::string Response;
		std::string Filepath;
		std::string Data;
		std::vector<std::string> HeaderList;
		CurlOpts Opts;

		HttpRequest();
		~HttpRequest();
	};

	class Http
	{
	public:
		static void Initialize();
		static void Free();
		static void Get();
		static void GetFile();
		static void Post();
		static void PostFile();
		static void GetResponse();
		static void AddHeader();
		static void AddOpt();
		static void HeaderCleanup();
		static void OptCleanup();

	private:
		static void Prepare(HttpRequest* request);
		static void Execute(AsyncTask* task);
		static void ExecuteGetFile(AsyncTask* task);
		static size_t WriteCallback(void* ptr, size_t size, size_t nmemb, void* userdata);
	};
}
