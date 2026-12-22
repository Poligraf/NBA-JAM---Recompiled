// Pandory DX cabinet keys: what Start and Select do besides the game's own use of them. Pure (no SDL): the caller passes
// scancodes and what is held, so it can be unit-tested (ports/pandory/tests/keys_test.cpp).
//
//  * Start 1 + Start 2, or Start + Select of one player: open / close the pause menu.
//  * Start held, then button 4 (D, or N for player 2): quit the program.
//  * In the menus, Start or Select alone go back (on release, so that it cannot collide with the two chords).
//  * In the game, Start is held back 100 ms, so that the first key of a chord does nothing; with free play off it
//    also puts in a coin first (the cabinet may have no coin button).
#pragma once

namespace pandory {

// SDL scancode numbers (USB HID)
constexpr int kD = 7, kN = 17, kI = 12, k1 = 30, k2 = 31, k9 = 38;

enum class Act { none, eat, menu, quit, back };

class Hotkeys {
public:
    // a key went down (no repeats). `held(sc)`: that key is down now. `playing`: the game has the controls.
    template <class Held> Act down(int sc, Held held, bool playing) {
        if (sc == kD && held(k1)) { m_latched = true; return Act::quit; }
        if (sc == kN && held(k2)) { m_latched = true; return Act::quit; }
        if (!is_shortcut_key(sc)) return Act::none;
        if (m_latched) return Act::eat;
        const bool chord = (sc == k1 && (held(k2) || held(kI))) || (sc == k2 && (held(k1) || held(k9))) ||
                           (sc == kI && held(k1)) || (sc == k9 && held(k2));
        if (chord) { m_latched = true; m_armed = 0; return Act::menu; }
        if (playing) return Act::none;
        m_armed = sc;
        return Act::eat;
    }
    // a key went up; `held` is the state after it
    template <class Held> Act up(int sc, Held held, bool playing) {
        if (!is_shortcut_key(sc)) return Act::none;
        const bool back = !playing && m_armed == sc && !m_latched;
        if (m_armed == sc) m_armed = 0;
        if (!held(k1) && !held(k2) && !held(kI) && !held(k9)) m_latched = false;
        return back ? Act::back : Act::none;
    }
    bool latched() const { return m_latched; }   // a chord is still held: nothing of it goes to the game

private:
    static bool is_shortcut_key(int sc) { return sc == k1 || sc == k2 || sc == kI || sc == k9; }
    bool m_latched = false;
    int m_armed = 0;
};

struct StartOut { bool coin = false, start = false; };

// One player's Start key, stepped once per emulated frame.
class StartFilter {
public:
    static constexpr int kHoldBack = 6, kCoin = 4, kGap = 2, kPulse = 5;

    StartOut step(bool down, bool coin_first) {
        const bool pressed = down && !m_was;
        m_was = down;
        if (m_blocked) { m_blocked = down; return {}; }
        if (m_age < 0) {
            if (!pressed) return {};
            m_age = 0;
        }
        const int age = m_age++;
        const int start_at = coin_first ? kHoldBack + kCoin + kGap : kHoldBack;
        StartOut out;
        out.coin = coin_first && age >= kHoldBack && age < kHoldBack + kCoin;
        if (age >= start_at) {
            out.start = down || age < start_at + kPulse;
            if (!out.start) m_age = -1;
        }
        return out;
    }
    // chord or menu: what was pressed comes to nothing, and nothing more until the key is let go
    void cancel() { m_age = -1; m_blocked = true; }

private:
    int m_age = -1;
    bool m_was = false, m_blocked = false;
};

} // namespace pandory
