#include "Async.hpp"

// How long a map change waits for work that was queued and not started, such as database writes.
#define ASYNC_DRAIN_TIME std::chrono::seconds(3)

namespace gsclib
{
	bool AsyncTask::IsCancelled() const
	{
		return CancelRequested;
	}

	// Work that is running keeps its status until the worker has let go of the request.
	void AsyncTask::Cancel()
	{
		CancelRequested = true;

		AsyncStatus pending = AsyncStatus::Pending;
		Status.compare_exchange_strong(pending, AsyncStatus::Cancelled);
	}

	void AsyncTask::Free()
	{
		Data.reset();
	}

	void Async::Initialize(size_t threadCount)
	{
		if (Running)
			return;

		// An engine error calls exit(), and destroying joinable workers there would std::terminate.
		static std::once_flag registered;
		std::call_once(registered, [] { std::atexit([] { Shutdown(); }); });

		Running = true;
		Workers.reserve(threadCount);

		for (size_t i = 0; i < threadCount; i++)
			Workers.emplace_back(&Async::WorkerThread);
	}

	void Async::Shutdown()
	{
		if (!Running)
			return;

		{
			// Flipped under the lock so a worker between its predicate check and wait() can't miss the wakeup.
			std::scoped_lock lock(QueueMutex);
			Running = false;
			Deadline = std::chrono::steady_clock::now() + ASYNC_DRAIN_TIME;

			for (auto& task : ActiveTasks)
				task->Cancel();
		}
		Condition.notify_all();

		for (auto& worker : Workers)
		{
			if (worker.get_id() == std::this_thread::get_id())
				worker.detach();
			else if (worker.joinable())
				worker.join();
		}
		Workers.clear();

		std::scoped_lock lock(QueueMutex);
		while (!Tasks.empty())
			Tasks.pop();

		ActiveTasks.clear();
	}

	std::shared_ptr<AsyncTask> Async::Create(std::shared_ptr<void> data)
	{
		auto task = std::make_shared<AsyncTask>();
		task->Data = std::move(data);
		{
			std::scoped_lock lock(QueueMutex);
			ActiveTasks.push_back(task);
		}
		return task;
	}

	// The work sets the task's status, once and last.
	void Async::Submit(AsyncTask* task, void (*work)(AsyncTask*))
	{
		task->CancelRequested = false;
		task->Status = AsyncStatus::Running;
		{
			std::scoped_lock lock(QueueMutex);
			Tasks.push({ task, work });
		}
		Condition.notify_one();
	}

	void Async::WorkerThread()
	{
		while (true)
		{
			AsyncWork work;
			{
				std::unique_lock lock(QueueMutex);
				Condition.wait(lock, [] { return !Tasks.empty() || !Running; });

				if (!Running && (Tasks.empty() || std::chrono::steady_clock::now() > Deadline))
					return;

				work = Tasks.front();
				Tasks.pop();
			}
			try
			{
				work.Run(work.Task);
			}
			catch (const std::exception& e)
			{
				work.Task->Error = e.what();
				Plugin_Printf("^1Async exception %s\n", e.what());
				work.Task->Status = AsyncStatus::Failure;
			}
		}
	}
}
