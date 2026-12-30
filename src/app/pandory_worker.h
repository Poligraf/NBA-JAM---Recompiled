// pandory_worker.h - one thread that runs one job at a time (Pandory DX: the emulated board, so that a picture can still be
// drawn while the next frame is already being emulated). The caller and the job never touch the board at the same time:
// between kick() and finish() it belongs to the thread.
#pragma once
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>

namespace pandory
{
class Worker
{
public:
	~Worker()
	{
		if (!m_thread.joinable()) return;
		{ std::lock_guard<std::mutex> lk(m_mtx); m_quit = true; }
		m_cv.notify_all();
		m_thread.join();
	}
	void kick(std::function<void()> job)
	{
		if (!m_thread.joinable()) m_thread = std::thread([this] { run(); });
		finish();
		{ std::lock_guard<std::mutex> lk(m_mtx); m_job = std::move(job); m_busy = true; }
		m_cv.notify_all();
	}
	void finish()
	{
		std::unique_lock<std::mutex> lk(m_mtx);
		m_cv.wait(lk, [this] { return !m_busy; });
	}
private:
	void run()
	{
		std::unique_lock<std::mutex> lk(m_mtx);
		for (;;)
		{
			m_cv.wait(lk, [this] { return m_busy || m_quit; });
			if (!m_busy) return;
			std::function<void()> job = std::move(m_job);
			lk.unlock();
			job();
			lk.lock();
			m_busy = false;
			m_cv.notify_all();
		}
	}
	std::mutex m_mtx;
	std::condition_variable m_cv;
	std::function<void()> m_job;
	bool m_busy = false, m_quit = false;
	std::thread m_thread;
};
}
