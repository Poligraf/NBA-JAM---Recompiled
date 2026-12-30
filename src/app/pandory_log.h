// pandory_log.h - the log is on the card, which is mounted so that every write waits for it: a line can hold a picture up by
// two or three refreshes. So stderr goes into a pipe and a thread writes it to the card.
#pragma once
#include <fcntl.h>
#include <thread>
#include <unistd.h>

namespace pandory
{
class LogThread
{
public:
	LogThread()
	{
		int p[2];
		if (pipe2(p, O_CLOEXEC)) return;
		m_file = dup(2);
		if (m_file < 0) { close(p[0]); close(p[1]); return; }
		fcntl(p[1], F_SETFL, O_NONBLOCK);      // a card that hangs: lines are lost, the game goes on
		dup2(p[1], 2);
		close(p[1]);
		m_thread = std::thread([fd = p[0], out = m_file] {
			char b[4096];
			ssize_t n;
			while ((n = read(fd, b, sizeof b)) > 0) if (write(out, b, size_t(n)) < 0) break;
			close(fd);
		});
	}
	~LogThread()
	{
		if (!m_thread.joinable()) return;
		dup2(m_file, 2);                       // closes the pipe: the thread writes the rest and ends
		m_thread.join();
		close(m_file);
	}
private:
	int m_file = -1;
	std::thread m_thread;
};
}
