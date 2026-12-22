// Unit test of src/app/pandory_keys.h.   g++ -std=c++20 -I src/app ports/pandory/tests/keys_test.cpp -o /tmp/kt && /tmp/kt
#include "pandory_keys.h"
#include <cstdio>
#include <set>
using namespace pandory;
static int fails = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); fails++; } } while (0)

struct Pad {
    Hotkeys hk;
    std::set<int> h;
    Act down(int sc, bool playing) { h.insert(sc); return hk.down(sc, [&](int s) { return h.count(s) != 0; }, playing); }
    Act up(int sc, bool playing) { h.erase(sc); return hk.up(sc, [&](int s) { return h.count(s) != 0; }, playing); }
};

int main() {
    // the three menu chords, either order
    for (auto [a, b] : {std::pair{k1, k2}, {k2, k1}, {k1, kI}, {kI, k1}, {k2, k9}, {k9, k2}}) {
        Pad p;
        CHECK(p.down(a, true) == Act::none);
        CHECK(p.down(b, true) == Act::menu);
        CHECK(p.hk.latched());
        CHECK(p.up(a, false) == Act::none);   // letting go must not close the menu again
        CHECK(p.hk.latched());
        CHECK(p.up(b, false) == Act::none);
        CHECK(!p.hk.latched());
    }
    { Pad p; CHECK(p.down(kI, true) == Act::none); CHECK(p.down(k2, true) == Act::none); }   // other player's Select: no chord
    // alone in a menu: back, on release
    for (int k : {k1, k2, kI, k9}) { Pad p; CHECK(p.down(k, false) == Act::eat); CHECK(p.up(k, false) == Act::back); }
    { Pad p; p.down(k1, true); CHECK(p.up(k1, false) == Act::none); }   // pressed while playing: no back
    // quit: Start held + button 4 of the same player
    { Pad p; p.down(k1, true); CHECK(p.down(kD, true) == Act::quit); }
    { Pad p; p.down(k2, false); CHECK(p.down(kN, false) == Act::quit); }
    { Pad p; CHECK(p.down(kD, true) == Act::none); }
    { Pad p; p.down(k2, true); CHECK(p.down(kD, true) == Act::none); }

    // the Start filter: every press length, with and without the coin
    for (bool coin : {false, true})
        for (int len = 1; len <= 30; len++) {
            StartFilter f;
            int firstCoin = -1, firstStart = -1, nstart = 0, ncoin = 0;
            for (int t = 0; t < 80; t++) {
                StartOut o = f.step(t < len, coin);
                CHECK(!(o.coin && o.start));
                if (o.coin) { ncoin++; if (firstCoin < 0) firstCoin = t; }
                if (o.start) { nstart++; if (firstStart < 0) firstStart = t; }
            }
            CHECK(nstart >= StartFilter::kPulse);
            CHECK(firstStart >= StartFilter::kHoldBack);
            if (coin) { CHECK(ncoin == StartFilter::kCoin); CHECK(firstCoin < firstStart); }
            else CHECK(ncoin == 0);
        }
    // chord 3 frames apart: nothing for the game; dead until let go; works again afterwards
    {
        StartFilter f;
        for (int t = 0; t < 3; t++) { auto o = f.step(true, true); CHECK(!o.coin && !o.start); }
        f.cancel();
        for (int t = 0; t < 40; t++) { auto o = f.step(true, true); CHECK(!o.coin && !o.start); }
        f.step(false, true);
        int n = 0;
        for (int t = 0; t < 40; t++) n += f.step(true, true).start;
        CHECK(n > 0);
    }
    // cancel while the key is not yet seen (Start closed the menu): the held key does nothing
    { StartFilter f; f.cancel(); for (int t = 0; t < 30; t++) CHECK(!f.step(true, false).start); }

    std::printf(fails ? "keys test FAILED (%d)\n" : "keys test OK\n", fails);
    return fails != 0;
}
