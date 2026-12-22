#include "HTTP.hpp"

namespace gsclib
{
	HttpRequest::HttpRequest()
	{
		Easy = curl_easy_init();
		Multi = curl_multi_init();

		if (Easy && Multi)
			curl_multi_add_handle(Multi, Easy);
	}

	HttpRequest::~HttpRequest()
	{
		if (Headers)
			curl_slist_free_all(Headers);
		if (Multi && Easy)
			curl_multi_remove_handle(Multi, Easy);
		if (Multi)
			curl_multi_cleanup(Multi);
		if (Easy)
			curl_easy_cleanup(Easy);
	}

	size_t Http::WriteCallback(void* ptr, size_t size, size_t nmemb, void* userdata)
	{
		auto* response = static_cast<std::string*>(userdata);
		size_t totalSize = size * nmemb;
		response->append(static_cast<char*>(ptr), totalSize);
		return totalSize;
	}

	void Http::Initialize()
	{
		CHECK_PARAMS(0, "Usage: HTTP_Init()\n");

		auto request = std::make_shared<HttpRequest>();
		auto task = Async::Create(request);
		Plugin_Scr_AddInt(reinterpret_cast<uintptr_t>(task.get()));
	}

	void Http::Free()
	{
		CHECK_PARAMS(1, "Usage: HTTP_Free(<request>)\n");

		auto task = reinterpret_cast<AsyncTask*>(Plugin_Scr_GetInt(0));
		if (!task)
		{
			Plugin_Scr_Error("HTTP request not found.\n");
			return;
		}
		if (task->Status == AsyncStatus::Running)
		{
			Plugin_Scr_Error("HTTP request is running.\n");
			return;
		}
		task->Free();
		Plugin_Scr_AddBool(qtrue);
	}

	void Http::Get()
	{
		CHECK_PARAMS(2, "Usage: HTTP_Get(<request>, <url>)\n");

		auto task = reinterpret_cast<AsyncTask*>(Plugin_Scr_GetInt(0));
		const char* url = Plugin_Scr_GetString(1);

		if (!task)
		{
			Plugin_Scr_Error("HTTP request not found.\n");
			return;
		}
		if (task->Status == AsyncStatus::Running)
		{
			Plugin_Scr_Error("HTTP request is running.\n");
			return;
		}
		auto request = task->GetData<HttpRequest>();

		Prepare(request);
		curl_easy_setopt(request->Easy, CURLOPT_URL, url);
		curl_easy_setopt(request->Easy, CURLOPT_WRITEFUNCTION, WriteCallback);
		curl_easy_setopt(request->Easy, CURLOPT_WRITEDATA, &request->Response);
		Curl::ApplyOpts(request->Easy, request->Opts);

		Async::Submit(task, Execute);

		Plugin_Scr_AddBool(qtrue);
	}

	void Http::GetFile()
	{
		CHECK_PARAMS(3, "Usage: HTTP_GetFile(<request>, <filepath>, <url>)\n");

		auto task = reinterpret_cast<AsyncTask*>(Plugin_Scr_GetInt(0));
		const char* url = Plugin_Scr_GetString(2);

		if (!task)
		{
			Plugin_Scr_Error("HTTP request not found.\n");
			return;
		}
		if (task->Status == AsyncStatus::Running)
		{
			Plugin_Scr_Error("HTTP request is running.\n");
			return;
		}
		auto request = task->GetData<HttpRequest>();
		request->Filepath = Plugin_Scr_GetString(1);

		Prepare(request);
		curl_easy_setopt(request->Easy, CURLOPT_URL, url);
		Curl::ApplyOpts(request->Easy, request->Opts);

		Async::Submit(task, ExecuteGetFile);

		Plugin_Scr_AddBool(qtrue);
	}

	void Http::Post()
	{
		CHECK_PARAMS(3, "Usage: HTTP_Post(<request>, <data>, <url>)\n");

		auto task = reinterpret_cast<AsyncTask*>(Plugin_Scr_GetInt(0));
		const char* url = Plugin_Scr_GetString(2);

		if (!task)
		{
			Plugin_Scr_Error("HTTP request not found.\n");
			return;
		}
		if (task->Status == AsyncStatus::Running)
		{
			Plugin_Scr_Error("HTTP request is running.\n");
			return;
		}
		auto request = task->GetData<HttpRequest>();
		request->Data = Plugin_Scr_GetString(1);

		Prepare(request);
		curl_easy_setopt(request->Easy, CURLOPT_URL, url);
		curl_easy_setopt(request->Easy, CURLOPT_POSTFIELDSIZE, static_cast<long>(request->Data.size()));
		curl_easy_setopt(request->Easy, CURLOPT_POSTFIELDS, request->Data.data());
		curl_easy_setopt(request->Easy, CURLOPT_WRITEFUNCTION, WriteCallback);
		curl_easy_setopt(request->Easy, CURLOPT_WRITEDATA, &request->Response);
		Curl::ApplyOpts(request->Easy, request->Opts);

		Async::Submit(task, Execute);

		Plugin_Scr_AddBool(qtrue);
	}

	void Http::PostFile()
	{
		CHECK_PARAMS(3, "Usage: HTTP_PostFile(<request>, <filepath>, <url>)\n");

		auto task = reinterpret_cast<AsyncTask*>(Plugin_Scr_GetInt(0));
		const char* filepath = Plugin_Scr_GetString(1);
		const char* url = Plugin_Scr_GetString(2);

		if (!task)
		{
			Plugin_Scr_Error("HTTP request not found.\n");
			return;
		}
		if (task->Status == AsyncStatus::Running)
		{
			Plugin_Scr_Error("HTTP request is running.\n");
			return;
		}
		std::ifstream file(filepath, std::ios::binary | std::ios::ate);

		if (!file.is_open())
		{
			Plugin_Scr_Error("File not found.\n");
			Plugin_Scr_AddBool(qfalse);
			return;
		}
		auto size = static_cast<size_t>(file.tellg());
		file.seekg(0, std::ios::beg);

		auto request = task->GetData<HttpRequest>();
		request->Data.resize(size);
		file.read(request->Data.data(), static_cast<std::streamsize>(size));

		Prepare(request);
		curl_easy_setopt(request->Easy, CURLOPT_URL, url);
		curl_easy_setopt(request->Easy, CURLOPT_POSTFIELDSIZE, static_cast<long>(request->Data.size()));
		curl_easy_setopt(request->Easy, CURLOPT_POSTFIELDS, request->Data.data());
		curl_easy_setopt(request->Easy, CURLOPT_WRITEFUNCTION, WriteCallback);
		curl_easy_setopt(request->Easy, CURLOPT_WRITEDATA, &request->Response);
		Curl::ApplyOpts(request->Easy, request->Opts);

		Async::Submit(task, Execute);

		Plugin_Scr_AddBool(qtrue);
	}

	void Http::GetResponse()
	{
		const int argCount = Plugin_Scr_GetNumParam();
		if (argCount < 1 || argCount > 2)
		{
			Plugin_Scr_Error("Usage: HTTP_Response(<request>, <?chunkIndex>)\n");
			return;
		}
		auto task = reinterpret_cast<AsyncTask*>(Plugin_Scr_GetInt(0));
		if (!task)
		{
			Plugin_Scr_Error("HTTP request not found.\n");
			return;
		}
		auto request = task->GetData<HttpRequest>();
		auto& response = request->Response;
		size_t size = response.size();

		int chunkIndex = argCount == 2 ? Plugin_Scr_GetInt(1) : 0;
		size_t offset = static_cast<size_t>(chunkIndex) * MAX_STRING_CHARS;

		if (chunkIndex < 0 || offset >= size)
		{
			Plugin_Scr_AddUndefined();
			return;
		}
		size_t chunkSize = std::min(static_cast<size_t>(MAX_STRING_CHARS), size - offset);
		std::string chunk = response.substr(offset, chunkSize);
		Plugin_Scr_AddString(chunk.c_str());
	}

	void Http::AddHeader()
	{
		CHECK_PARAMS(2, "Usage: HTTP_AddHeader(<request>, <header>)\n");

		auto task = reinterpret_cast<AsyncTask*>(Plugin_Scr_GetInt(0));
		if (!task)
		{
			Plugin_Scr_Error("HTTP request not found.\n");
			return;
		}
		auto request = task->GetData<HttpRequest>();
		request->HeaderList.push_back(Plugin_Scr_GetString(1));
	}

	void Http::AddOpt()
	{
		CHECK_PARAMS(3, "Usage: HTTP_AddOpt(<request>, <opt>, <value>)\n");

		auto task = reinterpret_cast<AsyncTask*>(Plugin_Scr_GetInt(0));
		if (!task)
		{
			Plugin_Scr_Error("HTTP request not found.\n");
			return;
		}
		auto request = task->GetData<HttpRequest>();
		auto opt = static_cast<CURLoption>(Plugin_Scr_GetInt(1));
		VariableValue param = *Plugin_Scr_SelectParam(2);
		request->Opts.push_back({ opt, param });
	}

	void Http::HeaderCleanup()
	{
		CHECK_PARAMS(1, "Usage: HTTP_HeaderCleanup(<request>)\n");

		auto task = reinterpret_cast<AsyncTask*>(Plugin_Scr_GetInt(0));
		if (!task)
		{
			Plugin_Scr_Error("HTTP request not found.\n");
			return;
		}
		auto request = task->GetData<HttpRequest>();
		request->HeaderList.clear();
		if (request->Headers)
		{
			curl_slist_free_all(request->Headers);
			request->Headers = nullptr;
		}
	}

	void Http::OptCleanup()
	{
		CHECK_PARAMS(1, "Usage: HTTP_OptCleanup(<request>)\n");

		auto task = reinterpret_cast<AsyncTask*>(Plugin_Scr_GetInt(0));
		if (!task)
		{
			Plugin_Scr_Error("HTTP request not found.\n");
			return;
		}
		auto request = task->GetData<HttpRequest>();
		request->Opts.clear();
	}

	// What a request sends and keeps from one use to the next, before the settings of this one.
	void Http::Prepare(HttpRequest* request)
	{
		curl_easy_reset(request->Easy);
		Curl::SetDefaults(request->Easy);
		request->Response.clear();

		curl_slist_free_all(request->Headers);
		request->Headers = nullptr;
		for (const auto& header : request->HeaderList)
			request->Headers = curl_slist_append(request->Headers, header.c_str());

		curl_easy_setopt(request->Easy, CURLOPT_HTTPHEADER, request->Headers);
	}

	void Http::Execute(AsyncTask* task)
	{
		auto request = task->GetData<HttpRequest>();
		Curl::Perform(request->Multi, request->Easy, task);
	}

	void Http::ExecuteGetFile(AsyncTask* task)
	{
		auto request = task->GetData<HttpRequest>();
		std::ofstream file(request->Filepath, std::ios::binary);

		if (!file.is_open())
		{
			Curl::Fail(task, "Failed to open file for writing");
			return;
		}
		curl_easy_setopt(request->Easy, CURLOPT_WRITEFUNCTION, Curl::WriteFile);
		curl_easy_setopt(request->Easy, CURLOPT_WRITEDATA, &file);
		Curl::Perform(request->Multi, request->Easy, task, [&file] { file.close(); });
	}
}
