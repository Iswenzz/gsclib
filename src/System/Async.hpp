#pragma once
#include <atomic>
#include <chrono>
#include <condition_variable>

#include <future>
#include <memory>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <vector>

namespace gsclib
{
	enum class AsyncStatus
	{
		Pending = 0,
		Running = 1,
		Successful = 2,
		Failure = -1,
		Cancelled = -2
	};

	struct AsyncTask
	{
		std::atomic<AsyncStatus> Status{ AsyncStatus::Pending };
		std::atomic<bool> CancelRequested{ false };
		std::string Error;
		std::shared_ptr<void> Data;

		template <typename T>
		T* GetData()
		{
			return static_cast<T*>(Data.get());
		}

		bool IsCancelled() const;
		void Cancel();
		void Free();
	};

	struct AsyncWork
	{
		AsyncTask* Task;
		void (*Run)(AsyncTask*);
	};

	class Async
	{
	public:
		static void Initialize(size_t threadCount = 4);
		static void Shutdown();

		static std::shared_ptr<AsyncTask> Create(std::shared_ptr<void> data = nullptr);
		static void Submit(AsyncTask* task, void (*work)(AsyncTask*));

	private:

		static inline std::vector<std::thread> Workers;
		static inline std::queue<AsyncWork> Tasks;
		static inline std::vector<std::shared_ptr<AsyncTask>> ActiveTasks;
		static inline std::mutex QueueMutex;
		static inline std::condition_variable Condition;
		static inline std::atomic<bool> Running{ false };
		static inline std::chrono::steady_clock::time_point Deadline;

		static void WorkerThread();
	};
}
