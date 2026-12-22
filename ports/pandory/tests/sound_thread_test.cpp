// sound_thread_test.cpp - the T-unit sound board on its own thread must give the same samples as on the caller's thread.
// Uses a small 6809 program written here (no game data): FM notes, a timer interrupt, DAC writes and ADPCM voices.
#include "williams_adpcm.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

static std::vector<u8> u3(0x20000, 0x12), u12(0x80000), u13(0x80000);   // 0x12 = NOP

static void put(u16 a, std::initializer_list<int> b) { for (int v : b) u3[0x1c000 + (a++ - 0xc000)] = u8(v); }

static void make_roms()
{
	u32 r = 1;
	for (auto *v : { &u12, &u13 }) for (u8 &b : *v) { r = r * 1103515245u + 12345u; b = u8(r >> 16); }
	for (int i = 1; i < 128; i++)   // ADPCM table, in the bank selected at reset
	{
		u8 *t = &u12[0x40000 + i * 8];
		u32 a = 0x800 + i * 0x200, e = a + 0x600;
		t[0] = u8(a >> 16); t[1] = u8(a >> 8); t[2] = u8(a); t[3] = u8(e >> 16); t[4] = u8(e >> 8); t[5] = u8(e);
	}
	// reset: stack, FM registers from the table at c300, interrupts on, then a DAC ramp for ever
	put(0xc000, { 0x10, 0xce, 0x10, 0x00, 0x8e, 0xc3, 0x00,
	              0xa6, 0x80, 0x81, 0xff, 0x27, 0x0a, 0xb7, 0x24, 0x00, 0xa6, 0x80, 0xb7, 0x24, 0x01, 0x20, 0xf0,
	              0x1c, 0xaf, 0x4c, 0xb7, 0x28, 0x00, 0x20, 0xfa });
	// IRQ: the command goes to the ADPCM chip, then key off / key on with a new pitch
	put(0xc100, { 0xb6, 0x30, 0x00, 0xb7, 0x2c, 0x00, 0xc6, 0x28, 0xf7, 0x24, 0x00, 0xb7, 0x24, 0x01,
	              0xc6, 0x08, 0xf7, 0x24, 0x00, 0x7f, 0x24, 0x01, 0xf7, 0x24, 0x00, 0xc6, 0x78, 0xf7, 0x24, 0x01, 0x3b });
	// FIRQ: acknowledge FM timer A
	put(0xc200, { 0x34, 0x02, 0x86, 0x14, 0xb7, 0x24, 0x00, 0x86, 0x15, 0xb7, 0x24, 0x01, 0x35, 0x02, 0x3b });
	u16 a = 0xc300;
	auto reg = [&](int n, int v) { put(a, { n, v }); a += 2; };
	reg(0x20, 0xc7); reg(0x28, 0x4a);
	for (int o = 0; o < 4; o++) { reg(0x40 + o * 8, 1 + o); reg(0x60 + o * 8, 0x10); reg(0x80 + o * 8, 0x1f); reg(0xe0 + o * 8, 0x0f); }
	reg(0x10, 0xc0); reg(0x11, 0); reg(0x14, 0x15);
	put(a, { 0xff });
	put(0xfff6, { 0xc2, 0x00, 0xc1, 0x00 });   // FIRQ, IRQ
	put(0xfffe, { 0xc0, 0x00 });
}

static std::vector<float> play(bool thread, bool fm_thread, u32 &fm_writes)
{
	setenv("NBA_SOUND_THREAD", thread ? "1" : "0", 1);
	setenv("NBA_THREADS", fm_thread ? "1" : "0", 1);
	williams_adpcm_runner s;
	s.start(u3.data(), u12.data(), u13.data(), 48000);
	if (s.threaded() != thread) { printf("FAIL: thread switch\n"); exit(1); }
	attotime t = attotime::zero;
	s.reset(t); s.reset_write(t, 1); s.reset_write(t, 0);
	std::vector<float> out;
	u32 r = 7;
	for (int f = 0; f < 400; f++)
	{
		attotime end = t + attotime::from_usec(18283);
		for (int i = 0; i < f % 4; i++)
		{
			r = r * 1103515245u + 12345u;
			s.write(t + attotime::from_usec(i * 4500 + (r >> 16) % 4000), u16((r >> 8) & 0xff));
		}
		if (f == 200) { s.reset(end); s.reset_write(end, 1); s.reset_write(end, 0); }
		s.end_frame(end);
		s.take_audio(out);
		t = end;
	}
	s.finish();
	fm_writes = s.board().m_ym_writes;
	return out;
}

int main()
{
	make_roms();
	u32 w0, w1;
	int bad = 0;
	for (bool fm : { false, true })
	{
		std::vector<float> a = play(false, fm, w0), b = play(true, fm, w1);
		float peak = 0; for (float v : a) peak = std::max(peak, std::fabs(v));
		bool same = a.size() == b.size() && !std::memcmp(a.data(), b.data(), a.size() * sizeof(float));
		printf("fm thread %d: %zu / %zu samples, peak %.3f, %u / %u FM writes: %s\n", fm, a.size(), b.size(), peak, w0, w1, same ? "same" : "DIFFERENT");
		if (!same || w0 != w1 || w0 < 1000 || peak < 0.01f || a.size() < 48000 * 7) bad = 1;
	}
	printf(bad ? "sound thread test FAILED\n" : "sound thread test OK\n");
	return bad;
}
