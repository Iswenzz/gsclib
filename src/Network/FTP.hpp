#pragma once
#include "Curl.hpp"

#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace gsclib
{
	struct FtpConnection
	{
		std::string Url;
		std::string Password;
		unsigned short Port = 21;
	};

	struct FtpRequest
	{
		CURL* Easy = nullptr;
		CURLM* Multi = nullptr;
		curl_slist* Headers = nullptr;
		std::string Filepath;
		std::vector<std::string> HeaderList;
		CurlOpts Opts;

		FtpRequest();
		~FtpRequest();
	};

	class Ftp
	{
	public:
		static void Initialize();
		static void Free();
		static void Connect();
		static void SftpConnect();
		static void Close();
		static void Shell();
		static void PostFile();
		static void GetFile();
		static void AddHeader();
		static void AddOpt();
		static void HeaderCleanup();
		static void OptCleanup();

	private:
		static inline std::unique_ptr<FtpConnection> Connection;

		static bool DoConnect(const std::string& protocol, const std::string& hostname, const std::string& username,
			const std::string& password, unsigned short port);
		static void Prepare(FtpRequest* request, CURLoption headerType);
		static void Execute(AsyncTask* task);
		static void ExecuteGetFile(AsyncTask* task);
		static void ExecutePostFile(AsyncTask* task);
		static size_t ReadCallback(void* ptr, size_t size, size_t nmemb, void* userdata);
	};
}
