// williams_adpcm.h - Williams/Midway ADPCM sound board (6809E + YM2151 + DAC + OKI6295)
// as used by the T-unit NBA Jam games. Logic follows MAME williamssound.cpp
// (BSD-3-Clause, Aaron Giles) and okim6295.cpp.
#pragma once
#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#include "emu.h"
#include "audio.h"
#include "cpu/m6809/m6809.h"
#include "sound/okiadpcm.h"
#include "ymfm/ymfm_opm.h"

class okim6295_source : public stream_source
{
public:
	std::function<u8(offs_t)> read_byte;
	u8 read();
	void write(u8 command);
	void reset() { update(); for (auto &v : m_voice) v.playing = false; m_command = -1; }
protected:
	void generate(float *out, int n) override;
private:
	struct voice
	{
		bool playing = false;
		offs_t base_offset = 0;
		u32 sample = 0, count = 0;
		float volume = 0;
		oki_adpcm_state adpcm;
	};
	voice m_voice[4];
	int m_command = -1;
};

// The YM2151. Its timers, status and interrupt come from the machine's own timers and the register file, never from the
// sample generation, so the sample generation (the expensive part) can run on a worker thread: the main thread keeps the
// real chip (writes, status, timers, IRQ), a second chip on the worker gets the same writes, in the same order and at the
// same sample positions, and renders the audio. The sound arrives two frames late; the notes are the same, bit for bit.
class ym2151_source : public stream_source, public ymfm::ymfm_interface
{
public:
	ym2151_source();
	~ym2151_source();
	void start(running_machine &m, u32 clock, float gain);
	u8 read(offs_t offset) { update(); return m_chip.read(offset & 1); }
	void write(offs_t offset, u8 data) { update(); m_chip.write(offset & 1, data); if (m_threaded) push_op(OP_WRITE, u8(offset & 1), data, 0); }
	void reset() { m_chip.reset(); if (m_threaded) push_op(OP_RESET, 0, 0, 0); }
	std::function<void(int)> irq_cb;
	u32 debug_hash() const { return m_hash; }   // hash of the first samples delivered (NBA_YMHASH=count), for tests
	bool threaded() const { return m_threaded; }
	// ymfm_interface
	void ymfm_set_timer(uint32_t tnum, int32_t duration_in_clocks) override;
	void ymfm_update_irq(bool asserted) override { if (irq_cb) irq_cb(asserted ? ASSERT_LINE : CLEAR_LINE); }
	void ymfm_sync_mode_write(uint8_t data) override { m_engine->engine_mode_write(data); }
	void ymfm_sync_check_interrupts() override { m_engine->engine_check_interrupts(); }
	void frame_flush() override;
protected:
	void generate(float *out, int n) override;
private:
	enum { OP_WRITE = 0, OP_GEN = 1, OP_RESET = 2 };
	struct op { u8 kind, a, b; u32 n; };
	void push_op(u8 kind, u8 a, u8 b, u32 n);
	void worker_main();
	void ring_push(const float *v, u32 n);
	ymfm::ym2151 m_chip;
	emu_timer *m_timer[2] = {};
	u32 m_clock = 0;
	// worker (NBA_THREADS=0 turns it off)
	bool m_threaded = false;
	struct shadow_if : ymfm::ymfm_interface {};   // no timers, no interrupt: it only makes sound
	std::unique_ptr<shadow_if> m_sif;
	std::unique_ptr<ymfm::ym2151> m_shadow;
	std::vector<op> m_pending;                     // main thread: the ops of the frame in progress
	std::mutex m_mtx;                              // guards m_jobs and m_quit
	std::condition_variable m_job_cv;
	std::deque<std::vector<op>> m_jobs;
	std::atomic<bool> m_quit{false};
	std::thread m_thread;
	std::vector<float> m_ring;                     // worker -> main, single producer / single consumer
	std::atomic<u32> m_rpos{0}, m_wpos{0};
	std::mutex m_out_mtx;
	std::condition_variable m_out_cv;
	u32 m_hash = 0, m_hash_skip = 0, m_hash_limit = 0, m_delivered = 0;
};

class williams_adpcm_sound
{
public:
	explicit williams_adpcm_sound(running_machine &m);
	void start(const u8 *cpu_rom /*0x20000 u3*/, const u8 *u12, const u8 *u13, audio_mixer &mixer);
	void reset();
	u32 ym_hash() const { return m_ym.debug_hash(); }   // tests: hash of the first YM samples delivered (NBA_YMHASH)
	bool ym_threaded() const { return m_ym.threaded(); }

	// interface to the main board
	void write(u16 data);
	void reset_write(int state);
	int irq_read() { return m_sound_int_state; }

	// sound-CPU-side protection RAM (hidden RAM) range
	void install_hidden_ram(u16 start, u16 end) { m_hidden_start = start; m_hidden_end = end; }

	mc6809e_device &cpu() { return m_cpu; }
	u32 m_cmds = 0, m_oki_cmds = 0, m_ym_writes = 0, m_dac_writes = 0;

private:
	struct bus_t : mem_bus
	{
		williams_adpcm_sound *s;
		u64 read(offs_t a, u64) override { return s->cpu_read(u16(a)); }
		void write(offs_t a, u64 d, u64) override { s->cpu_write(u16(a), u8(d)); }
	} m_bus;
	u8 cpu_read(u16 a);
	void cpu_write(u16 a, u8 d);

	running_machine &m_machine;
	mc6809e_device m_cpu;
	ym2151_source m_ym;
	okim6295_source m_oki;
	dac8_source m_dac;

	std::vector<u8> m_rom;    // 0x50000 region like MAME "cpu"
	std::vector<u8> m_okirom; // 0x100000
	u8 m_ram[0x2000] = {};
	u8 m_hidden[0x100] = {};
	u16 m_hidden_start = 0, m_hidden_end = 0;
	int m_rombank = 0, m_okibank = 0;
	u8 m_latch = 0, m_talkback = 0;
	int m_sound_int_state = 0;
	emu_timer *m_sync_command_timer = nullptr;
	emu_timer *m_irq_clear_timer = nullptr;
	u32 m_okibank_base[8] = {};
};

// The sound board on its own clock. The T-unit main CPU never reads anything back from it (it only sees a fake busy flag),
// so the board can run a frame at a time, on another core, from the main CPU's time-stamped commands. The result does not
// depend on the thread: NBA_SOUND_THREAD=0 runs the same jobs on the caller's thread and gives the same samples, one frame late
// in both cases.
class williams_adpcm_runner
{
public:
	williams_adpcm_runner() : m_board(m_machine) { m_machine.m_max_slice = attotime::from_usec(1000); }
	~williams_adpcm_runner();
	void start(const u8 *u3, const u8 *u12, const u8 *u13, int out_rate);
	williams_adpcm_sound &board() { return m_board; }   // before the first frame, or after finish()

	void write(const attotime &t, u16 data) { m_events.push_back({ t, EV_WRITE, data }); }
	void reset_write(const attotime &t, int state) { m_events.push_back({ t, EV_RESET_LINE, u16(state ? 1 : 0) }); }
	void reset(const attotime &t) { m_events.push_back({ t, EV_RESET, 0 }); }
	void end_frame(const attotime &t);              // hands the frame's commands over
	void take_audio(std::vector<float> &out);       // appends what is ready; at most one frame stays behind
	void finish();                                  // waits until every frame handed over is done
	bool threaded() const { return m_thread.joinable(); }

private:
	enum : u8 { EV_WRITE, EV_RESET_LINE, EV_RESET };
	struct event { attotime t; u8 kind; u16 data; };
	struct job { std::vector<event> events; attotime end; };
	void run_job(const job &j, std::vector<float> &out);
	void worker_main();
	void wait_pending(size_t most);

	running_machine m_machine;
	williams_adpcm_sound m_board;
	audio_mixer m_mixer;
	std::vector<event> m_events;
	std::deque<std::vector<float>> m_done;
	std::deque<job> m_jobs;                         // the front one stays here while it runs
	std::mutex m_mtx;                               // guards m_jobs, m_done and m_quit
	std::condition_variable m_job_cv, m_done_cv;
	bool m_quit = false;
	std::thread m_thread;
};
