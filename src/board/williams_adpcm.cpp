// williams_adpcm.cpp - see header
#include "williams_adpcm.h"
#include <chrono>
#include <cstdlib>
#include <cstring>

static constexpr XTAL ADPCM_MASTER_CLOCK = XTAL(8000000.0);
static constexpr XTAL ADPCM_FM_CLOCK = XTAL(3579545.0);

// ---------------------------------------------------------------------------
// OKI MSM6295 (MAME okim6295.cpp logic)
// ---------------------------------------------------------------------------
static const float s_oki_volume[16] = {
	0x20 / 32.0f, 0x16 / 32.0f, 0x10 / 32.0f, 0x0b / 32.0f, 0x08 / 32.0f, 0x06 / 32.0f, 0x04 / 32.0f, 0x03 / 32.0f,
	0x02 / 32.0f, 0, 0, 0, 0, 0, 0, 0 };

u8 okim6295_source::read()
{
	update();
	u8 result = 0xf0;
	for (int v = 0; v < 4; v++)
		if (m_voice[v].playing) result |= 1 << v;
	return result;
}

void okim6295_source::write(u8 command)
{
	if (m_command != -1)
	{
		int voicemask = command >> 4;
		update();
		for (int v = 0; v < 4; v++, voicemask >>= 1)
		{
			if (!(voicemask & 1)) continue;
			voice &vc = m_voice[v];
			if (vc.playing) continue;
			offs_t base = m_command * 8;
			offs_t start = (read_byte(base + 0) << 16) | (read_byte(base + 1) << 8) | read_byte(base + 2);
			start &= 0x3ffff;
			offs_t stop = (read_byte(base + 3) << 16) | (read_byte(base + 4) << 8) | read_byte(base + 5);
			stop &= 0x3ffff;
			if (start < stop)
			{
				vc.playing = true;
				vc.base_offset = start;
				vc.sample = 0;
				vc.count = 2 * (stop - start + 1);
				vc.adpcm.reset();
				vc.volume = s_oki_volume[command & 0x0f];
			}
		}
		m_command = -1;
	}
	else if (command & 0x80)
		m_command = command & 0x7f;
	else
	{
		update();
		int voicemask = command >> 3;
		for (int v = 0; v < 4; v++, voicemask >>= 1)
			if (voicemask & 1) m_voice[v].playing = false;
	}
}

void okim6295_source::generate(float *out, int n)
{
	std::fill_n(out, n, 0.0f);
	for (auto &vc : m_voice)
	{
		if (!vc.playing) continue;
		for (int i = 0; i < n; i++)
		{
			int nibble = read_byte(vc.base_offset + vc.sample / 2) >> (((vc.sample & 1) << 2) ^ 4);
			out[i] += float(vc.adpcm.clock(u8(nibble))) * vc.volume / 2048.0f;
			if (++vc.sample >= vc.count) { vc.playing = false; break; }
		}
	}
}

// ---------------------------------------------------------------------------
// YM2151 via ymfm
// ---------------------------------------------------------------------------
static const u32 kRingSize = 16384;   // samples, a power of two

ym2151_source::ym2151_source() : m_chip(*this) {}

ym2151_source::~ym2151_source()
{
	if (m_thread.joinable())
	{
		{ std::lock_guard<std::mutex> lk(m_mtx); m_quit = true; }
		m_job_cv.notify_all();
		m_thread.join();
	}
}

void ym2151_source::start(running_machine &m, u32 clock, float gain)
{
	m_clock = clock;
	init(m, double(m_chip.sample_rate(clock)), gain);
	for (int i = 0; i < 2; i++)
		m_timer[i] = m.timer_alloc([this, i](s32) { m_engine->engine_timer_expired(i); });
	// NBA_YMHASH=count: hash of the first <count> samples delivered (the test tool compares the two modes)
	m_hash_limit = getenv("NBA_YMHASH") ? u32(atoi(getenv("NBA_YMHASH"))) : 0;
	m_hash = 2166136261u;
#if defined(PANDORY_CABINET)
	bool want = true;
#else
	bool want = false;
#endif
	if (const char *e = getenv("NBA_THREADS")) want = atoi(e) != 0;
	m_chip.reset();
	if (want && !m_thread.joinable())
	{
		m_sif.reset(new shadow_if);
		m_shadow.reset(new ymfm::ym2151(*m_sif));
		m_ring.assign(kRingSize, 0.0f);
		// two frames of silence in front: the worker has a whole frame of slack
		std::vector<float> lead(size_t(2 * (m_rate / 54.0 + 2.0)), 0.0f);
		m_hash_skip = u32(lead.size());
		ring_push(lead.data(), u32(lead.size()));
		m_threaded = true;
		m_pending.reserve(4096);
		m_thread = std::thread([this] { worker_main(); });
		push_op(OP_RESET, 0, 0, 0);
	}
}

void ym2151_source::push_op(u8 kind, u8 a, u8 b, u32 n)
{
	m_pending.push_back(op{kind, a, b, n});
	if (m_pending.size() >= 60000) frame_flush();   // no mixer calling: never let it grow without end
}

void ym2151_source::frame_flush()
{
	if (!m_threaded || m_pending.empty()) return;
	{
		std::lock_guard<std::mutex> lk(m_mtx);
		m_jobs.emplace_back();
		m_jobs.back().swap(m_pending);
	}
	m_job_cv.notify_one();
	m_pending.reserve(4096);
}

void ym2151_source::ring_push(const float *v, u32 n)
{
	u32 w = m_wpos.load(std::memory_order_relaxed);
	for (u32 i = 0; i < n; i++) m_ring[(w + i) & (kRingSize - 1)] = v[i];
	m_wpos.store(w + n, std::memory_order_release);
}

void ym2151_source::worker_main()
{
	std::vector<op> job;
	std::vector<float> out;
	for (;;)
	{
		{
			std::unique_lock<std::mutex> lk(m_mtx);
			m_job_cv.wait(lk, [this] { return m_quit || !m_jobs.empty(); });
			if (m_jobs.empty()) return;   // quitting
			job.swap(m_jobs.front());
			m_jobs.pop_front();
		}
		for (const op &o : job)
		{
			if (o.kind == OP_WRITE) m_shadow->write(o.a, o.b);
			else if (o.kind == OP_RESET) m_shadow->reset();
			else
			{
				out.resize(o.n);
				ymfm::ym2151::output_data od;
				for (u32 i = 0; i < o.n; i++)
				{
					m_shadow->generate(&od, 1);
					out[i] = float(od.data[0] + od.data[1]) * (0.5f / 32768.0f);
				}
				// room in the ring? (the main thread empties it as it goes; it holds more than three frames)
				while (kRingSize - (m_wpos.load(std::memory_order_relaxed) - m_rpos.load(std::memory_order_acquire)) < o.n)
				{
					if (m_quit) return;
					std::this_thread::yield();
				}
				ring_push(out.data(), o.n);
				{ std::lock_guard<std::mutex> lk(m_out_mtx); }
				m_out_cv.notify_one();
			}
		}
		job.clear();
	}
}

void ym2151_source::ymfm_set_timer(uint32_t tnum, int32_t duration_in_clocks)
{
	if (tnum > 1) return;
	if (duration_in_clocks >= 0)
		m_timer[tnum]->adjust(attotime::from_ticks(u64(duration_in_clocks), m_clock));
	else
		m_timer[tnum]->enable(false);
}

void ym2151_source::generate(float *out, int n)
{
	if (m_threaded)
	{
		// the worker makes these samples; here we take the ones it has made (two frames' worth are always ahead)
		push_op(OP_GEN, 0, 0, u32(n));
		for (int got = 0; got < n;)
		{
			u32 r = m_rpos.load(std::memory_order_relaxed);
			u32 avail = m_wpos.load(std::memory_order_acquire) - r;
			if (avail == 0)
			{
				// not made yet: hand over what we have, then wait for the worker
				frame_flush();
				std::unique_lock<std::mutex> lk(m_out_mtx);
				m_out_cv.wait_for(lk, std::chrono::milliseconds(2), [this, r] { return m_wpos.load(std::memory_order_acquire) != r; });
				continue;
			}
			u32 take = std::min<u32>(avail, u32(n - got));
			for (u32 i = 0; i < take; i++) out[got + i] = m_ring[(r + i) & (kRingSize - 1)];
			m_rpos.store(r + take, std::memory_order_release);
			got += int(take);
		}
	}
	else
	{
		ymfm::ym2151::output_data o;
		for (int i = 0; i < n; i++)
		{
			m_chip.generate(&o, 1);
			out[i] = float(o.data[0] + o.data[1]) * (0.5f / 32768.0f);
		}
	}
	if (m_hash_limit)
	{
		for (int i = 0; i < n; i++, m_delivered++)
			if (m_delivered >= m_hash_skip && m_delivered < m_hash_skip + m_hash_limit)
			{
				u32 bits; std::memcpy(&bits, &out[i], 4);
				m_hash = (m_hash ^ bits) * 16777619u;
			}
	}
}

// ---------------------------------------------------------------------------
// the board
// ---------------------------------------------------------------------------
williams_adpcm_sound::williams_adpcm_sound(running_machine &m)
	: m_machine(m), m_cpu(machine_config(), "adpcm:cpu", nullptr, ADPCM_MASTER_CLOCK.value() / 4)
{
	m_bus.s = this;
}

void williams_adpcm_sound::start(const u8 *u3, const u8 *u12, const u8 *u13, audio_mixer &mixer)
{
	m_rom.assign(0x50000, 0xff);
	std::memcpy(&m_rom[0x10000], u3, 0x20000);
	std::memcpy(&m_rom[0x30000], u3, 0x20000);
	m_okirom.assign(0x100000, 0);
	std::memcpy(&m_okirom[0x00000], u12, 0x80000);
	std::memcpy(&m_okirom[0x80000], u13, 0x80000);
	// MAME bank layout ("U12 @ 0x00000, U13 @ 0x80000")
	static const u32 bases[8] = { 0x40000, 0x40000, 0x20000, 0x00000, 0xe0000, 0xc0000, 0xa0000, 0x80000 };
	std::copy(bases, bases + 8, m_okibank_base);

	m_machine.add_cpu(m_cpu);
	m_cpu.set_bus(AS_PROGRAM, &m_bus);
	m_cpu.start();

	m_ym.start(m_machine, ADPCM_FM_CLOCK.value(), 0.10f * 1.0f);
	m_ym.irq_cb = [this](int state) { m_cpu.set_input_line(M6809_FIRQ_LINE, state); };
	m_dac.init(m_machine, 32000, 0.10f);
	m_oki.init(m_machine, ADPCM_MASTER_CLOCK.value() / 8 / 132.0, 0.15f);
	m_oki.read_byte = [this](offs_t a) -> u8 {
		a &= 0x3ffff;
		if (a < 0x20000) return m_okirom[m_okibank_base[m_okibank] + a];
		return m_okirom[0x60000 + (a - 0x20000)];
	};
	mixer.add(m_ym);
	mixer.add(m_dac);
	mixer.add(m_oki);

	m_sync_command_timer = m_machine.timer_alloc([this](s32 param) {
		m_latch = param & 0xff;
		if (!(param & 0x200))
		{
			m_cpu.set_input_line(M6809_IRQ_LINE, ASSERT_LINE);
			m_sound_int_state = 1;
		}
	});
	m_irq_clear_timer = m_machine.timer_alloc([this](s32) { m_sound_int_state = 0; });
}

void williams_adpcm_sound::reset()
{
	m_sound_int_state = 0;
	m_cpu.reset();
	m_cpu.set_input_line(M6809_FIRQ_LINE, CLEAR_LINE);
	m_cpu.set_input_line(M6809_IRQ_LINE, CLEAR_LINE);
	m_cpu.set_input_line(INPUT_LINE_NMI, CLEAR_LINE);
	m_sync_command_timer->adjust(attotime::never);
	m_irq_clear_timer->adjust(attotime::never);
	m_ym.reset();
	m_oki.reset();
}

void williams_adpcm_sound::write(u16 data)
{
	m_cmds++;
	m_sync_command_timer->adjust(attotime::zero, data);
}

void williams_adpcm_sound::reset_write(int state)
{
	if (state)
	{
		m_rombank = 0;
		m_sound_int_state = 0;
		m_cpu.set_input_line(M6809_FIRQ_LINE, CLEAR_LINE);
		m_cpu.set_input_line(M6809_IRQ_LINE, CLEAR_LINE);
		m_cpu.set_input_line(INPUT_LINE_NMI, CLEAR_LINE);
		m_sync_command_timer->adjust(attotime::never);
		m_irq_clear_timer->adjust(attotime::never);
		m_cpu.set_input_line(INPUT_LINE_RESET, ASSERT_LINE);
	}
	else
		m_cpu.set_input_line(INPUT_LINE_RESET, CLEAR_LINE);
}

u8 williams_adpcm_sound::cpu_read(u16 a)
{
	if (m_hidden_end && a >= m_hidden_start && a <= m_hidden_end)
		return m_hidden[a - m_hidden_start];
	if (a < 0x2000) return m_ram[a];
	if (a >= 0x4000 && a < 0xc000) return m_rom[0x10000 + m_rombank * 0x8000 + (a - 0x4000)];
	if (a >= 0xc000) return m_rom[0x10000 + 0x4000 + 7 * 0x8000 + (a - 0xc000)];
	switch (a & 0xfc00)
	{
		case 0x2400: return m_ym.read(a & 1);
		case 0x2c00: return m_oki.read();
		case 0x3000:
			m_cpu.set_input_line(M6809_IRQ_LINE, CLEAR_LINE);
			m_irq_clear_timer->adjust(attotime::from_usec(10));
			return m_latch;
	}
	return 0xff;
}

void williams_adpcm_sound::cpu_write(u16 a, u8 d)
{
	if (m_hidden_end && a >= m_hidden_start && a <= m_hidden_end)
	{
		m_hidden[a - m_hidden_start] = d;
		return;
	}
	if (a < 0x2000) { m_ram[a] = d; return; }
	switch (a & 0xfc00)
	{
		case 0x2000: m_rombank = d & 7; break;
		case 0x2400: m_ym_writes++; m_ym.write(a & 1, d); break;
		case 0x2800: m_dac_writes++; m_dac.write(d); break;
		case 0x2c00: m_oki_cmds++; m_oki.write(d); break;
		case 0x3400: m_oki.update(); m_okibank = d & 7; break;
		case 0x3c00: m_talkback = d; break;
	}
}

// ---------------------------------------------------------------------------
// the board on its own clock (and core)
// ---------------------------------------------------------------------------
williams_adpcm_runner::~williams_adpcm_runner()
{
	if (!m_thread.joinable()) return;
	{ std::lock_guard<std::mutex> lk(m_mtx); m_quit = true; }
	m_job_cv.notify_all();
	m_thread.join();
}

void williams_adpcm_runner::start(const u8 *u3, const u8 *u12, const u8 *u13, int out_rate)
{
	m_mixer.init(m_machine, out_rate);
	m_board.start(u3, u12, u13, m_mixer);
#if defined(PANDORY_CABINET)
	bool want = true;
#else
	bool want = false;
#endif
	if (const char *e = getenv("NBA_SOUND_THREAD")) want = atoi(e) != 0;
	if (want) m_thread = std::thread([this] { worker_main(); });
}

void williams_adpcm_runner::run_job(const job &j, std::vector<float> &out)
{
	for (const event &e : j.events)
	{
		m_machine.run_until(e.t);
		switch (e.kind)
		{
			case EV_WRITE: m_board.write(e.data); break;
			case EV_RESET_LINE: m_board.reset_write(e.data); break;
			case EV_RESET: m_board.reset(); break;
		}
	}
	m_machine.run_until(j.end);
	m_mixer.render(out);
}

void williams_adpcm_runner::end_frame(const attotime &t)
{
	job j{ std::move(m_events), t };
	m_events.clear();
	if (!threaded())
	{
		m_done.emplace_back();
		run_job(j, m_done.back());
		if (m_done.size() > 8) m_done.pop_front();   // nobody takes the sound (tests)
		return;
	}
	wait_pending(1);
	{ std::lock_guard<std::mutex> lk(m_mtx); m_jobs.push_back(std::move(j)); }
	m_job_cv.notify_one();
}

void williams_adpcm_runner::worker_main()
{
	std::unique_lock<std::mutex> lk(m_mtx);
	for (;;)
	{
		m_job_cv.wait(lk, [this] { return m_quit || !m_jobs.empty(); });
		if (m_quit) return;
		const job &j = m_jobs.front();               // a deque: push_back leaves it where it is
		lk.unlock();
		std::vector<float> out;
		run_job(j, out);
		lk.lock();
		m_jobs.pop_front();
		m_done.push_back(std::move(out));
		if (m_done.size() > 8) m_done.pop_front();
		m_done_cv.notify_all();
	}
}

void williams_adpcm_runner::wait_pending(size_t most)
{
	std::unique_lock<std::mutex> lk(m_mtx);
	m_done_cv.wait(lk, [&] { return m_jobs.size() <= most; });
}

void williams_adpcm_runner::finish() { if (threaded()) wait_pending(0); }

void williams_adpcm_runner::take_audio(std::vector<float> &out)
{
	// always hand over all but the newest frame, whether or not that one is ready: the same samples at the same call every time
	if (threaded()) wait_pending(1);
	std::lock_guard<std::mutex> lk(m_mtx);
	while (m_done.size() + m_jobs.size() > 1)
	{
		out.insert(out.end(), m_done.front().begin(), m_done.front().end());
		m_done.pop_front();
	}
}
