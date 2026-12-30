// Host test build only (-DNBA_TEST, never on the device): scripted cabinet keys pushed through the app's own event
// loop, a state probe, a stand-in machine (no ROMs needed) and a window picture. Included by src/app/main.cpp.
//   NBA_TEST_KEYS="pass:scancode:d;pass:scancode:u"   NBA_TEST_EXIT=pass   NBA_TEST_FAKE=1   NBA_TEST_PROBE=1
//   NBA_TEST_SIZE=WxH   NBA_TEST_SHOT=pass:file.ppm
#pragma once
#include <map>
#include <sstream>
namespace nbatest {
static Uint8 keys[SDL_NUM_SCANCODES];
static int pass = 0;
static void feed()
{
	static std::multimap<int, std::pair<int, bool>> script;
	static bool parsed = false;
	if (!parsed)
	{
		parsed = true;
		if (const char *s = getenv("NBA_TEST_KEYS"))
		{
			std::stringstream ss(s); std::string t;
			while (std::getline(ss, t, ';'))
			{
				int f = 0, sc = 0; char d = 0;
				if (std::sscanf(t.c_str(), "%d:%d:%c", &f, &sc, &d) == 3) script.insert({ f, { sc, d == 'd' } });
			}
		}
	}
	auto r = script.equal_range(++pass);
	for (auto it = r.first; it != r.second; ++it)
	{
		SDL_Event e{};
		e.type = it->second.second ? SDL_KEYDOWN : SDL_KEYUP;
		e.key.state = it->second.second ? SDL_PRESSED : SDL_RELEASED;
		e.key.keysym.scancode = SDL_Scancode(it->second.first);
		e.key.keysym.sym = SDL_GetKeyFromScancode(e.key.keysym.scancode);
		keys[it->second.first] = it->second.second;
		SDL_PushEvent(&e);
	}
}
// overlap_test.sh: NBA_TEST_FRAMES=n plays n frames of the real game by script (inputs depend on the frame number only) and quits;
// NBA_TEST_HASH=file gets one line a frame; NBA_TEST_HZ=pace, NBA_TEST_DRAW_MS / NBA_TEST_EMU_MS slow one side down.
static int env_int(const char *n, int d) { const char *e = getenv(n); return e ? atoi(e) : d; }
static const int g_frames = env_int("NBA_TEST_FRAMES", 0), g_draw_ms = env_int("NBA_TEST_DRAW_MS", 0), g_emu_ms = env_int("NBA_TEST_EMU_MS", 0), g_hz = env_int("NBA_TEST_HZ", 0);
static int g_kicked = 0, g_torn = 0;
static cabinet_inputs play(int f)
{
	cabinet_inputs in{};
	if (f >= 600 && f < 606) in.p[0].shoot = true;
	if (f >= 900 && f < 906) in.p[0].start = true;
	if (f > 960 && (f % 50) < 4) in.p[0].shoot = true;
	if (f > 1400 && (f % 200) < 60) in.p[0].right = true;
	if (f > 1400 && (f % 90) < 5) in.p[0].turbo = true;
	return in;
}
static u64 pic_hash(const u32 *p, int n) { u64 h = 1469598103934665603ull; for (int i = 0; i < n; i++) h = (h ^ p[i]) * 1099511628211ull; return h; }
static void frame_done(arcade_machine &m, int n, bool drawn)
{
	static FILE *f = getenv("NBA_TEST_HASH") ? fopen(getenv("NBA_TEST_HASH"), "w") : nullptr;
	if (!f) return;
	fprintf(f, "%d %08x %016llx\n", n, m.state_hash(), drawn ? (unsigned long long)pic_hash(m.frame(), m.width() * m.height()) : 0ull);
	if (n == g_frames) fflush(f);
}
struct fake_machine : arcade_machine
{
	std::vector<u32> px = std::vector<u32>(400 * 254);
	cabinet_inputs in{};
	int n = 0;
	fake_machine() { for (int y = 0; y < 254; y++) for (int x = 0; x < 400; x++) px[y * 400 + x] = (x == 0 || y == 0 || x == 399 || y == 253) ? 0xffffffu : ((x ^ y) & 8) ? 0x2040a0u : 0x802010u; }
	void reset() override {}
	void run_frame() override
	{
		n++;
		if (const char *s = getenv("NBA_TEST_SLOW")) SDL_Delay(atoi(s));
		if (!getenv("NBA_TEST_PROBE")) return;
		std::fprintf(stderr, "IN %d", pass);
		for (int p = 0; p < 2; p++)
		{
			const auto &q = in.p[p];
			std::fprintf(stderr, " p%d=%s%s%s%s%s%s%s%s%s", p + 1, q.up ? "U" : "", q.down ? "D" : "", q.left ? "L" : "", q.right ? "R" : "",
			             q.shoot ? "s" : "", q.pass ? "p" : "", q.turbo ? "t" : "", q.start ? "S" : "", q.coin ? "c" : "");
		}
		std::fprintf(stderr, " test=%d service=%d\n", in.test, in.service);
	}
	int width() const override { return 400; }
	int height() const override { return 254; }
	const u32 *frame() const override { return px.data(); }
	double refresh_hz() const override { return 54.7; }
	void set_inputs(const cabinet_inputs &i) override { in = i; }
	void set_dips(const dip_settings &) override {}
	void take_audio(std::vector<float> &out) override { out.insert(out.end(), 877, 0.25f); }
	std::vector<u8> nvram() const override { return std::vector<u8>(16, 0x5a); }
	void set_nvram(const std::vector<u8> &) override {}
};
}
