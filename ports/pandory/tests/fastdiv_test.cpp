// fastdiv_test.cpp - emu_div64 (emu.h) against the plain division: random numbers, and both sides of every kind of edge.
// Host: g++ -std=c++20 -O2 -DEMU_FASTDIV -Isrc/emu ports/pandory/tests/fastdiv_test.cpp; also run it cross-compiled under qemu-arm.
#include "emu.h"
#include <cstdio>
int main()
{
	const u32 divs[] = { 1000000000u, 50000000u, 2000000u, 3579545u, 10000000u, 16000000u, 4000000u, 8000000u, 48000u, 7u, 1u };
	u64 x = 88172645463325252ull, n = 0;
	auto rnd = [&] { x ^= x << 13; x ^= x >> 7; x ^= x << 17; return x; };
	for (u32 d : divs)
	{
		const u64 top = std::min<u64>(u64(d) * 0xfffffffeull, 0x7fffffffffffffffull);
		auto check = [&](u64 v) {
			if (v > top) return;
			u32 r, q = emu_div64(v, d, 1.0 / d, r); n++;
			if (q != u32(v / d) || r != u32(v % d)) { printf("FAIL %llu / %u: %u rest %u\n", (unsigned long long)v, d, q, r); exit(1); }
		};
		for (int i = 0; i < 1500000; i++)
		{
			u64 v = rnd() >> (i % 63 + 1); check(v % (top + 1));
			u64 m = u64(u32(rnd())) * d; check(m); check(m + 1); check(m + d - 1); if (m) check(m - 1);
		}
		check(0); check(top);
	}
	for (int i = 0; i < 1000000; i++)
	{
		attotime t(s32(rnd() % 100000), attoseconds_t(rnd() % 1000000000000000000ull));
		const u32 f = divs[i % 10];
		if (t.as_ticks(f) != u64(t.seconds()) * f + u64(t.attoseconds() / 1000000000LL) * f / 1000000000ULL) { printf("FAIL as_ticks\n"); return 1; }
		const u64 ticks = rnd() % (u64(f) * 100000);
		if (attotime::from_ticks(ticks, f, ATTOSECONDS_PER_SECOND / f, 1.0 / f) != attotime::from_ticks(ticks, f)) { printf("FAIL from_ticks\n"); return 1; }
	}
	printf("fast division test OK (%llu divisions)\n", (unsigned long long)n);
}
