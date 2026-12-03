/* =========================================================
 * Module  : buzzer (driver)
 * Purpose : Plays beep patterns without blocking.
 * Hardware: Active buzzer on pins::BUZZER (HIGH = sound).
 * Notes   : - play() returns immediately; update() advances the
 *             pattern. Call update() every ~10 ms.
 *           - TaskAlert repeats the v1 pattern exactly:
 *             beep 200, gap 200, beep 200, silence 3000, repeat.
 *           - A new play() replaces whatever is playing.
 * ========================================================= */
#pragma once

namespace buzzer {

enum class Pattern {
    None,
    Confirm,     // one short beep: action accepted
    Error,       // three quick beeps: action refused / failed
    TaskAlert,   // repeating double beep until stop(): new task waiting
};

bool init();
void update();

void play(Pattern p);
void stop();

bool is_playing();
Pattern current();

// DIAGNOSTIC: hold the buzzer pin steadily HIGH/LOW (stops any pattern).
// Logs the level read back from the pin, so a multimeter can confirm it.
void force(bool on);

} // namespace buzzer
