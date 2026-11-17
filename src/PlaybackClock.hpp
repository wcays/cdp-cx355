#ifndef PLAYBACK_CLOCK_HPP
#define PLAYBACK_CLOCK_HPP

#include <stdint.h>

// Estimates the elapsed time of the current track from the status frames the
// player already broadcasts, without asking the player for it.
//
// The player can report the position itself once a second ("98 51", after
// command 0x25), but that puts a frame on the bus every second: inside the
// 0.2 s capture window of a title query and next to transport commands that
// are sent once with no retry. This clock adds no bus traffic instead. It
// starts at a "98 50" track-start frame, holds while paused, and is cleared
// whenever the position can no longer be trusted (stop, power off, disc
// change, or a skip sent by this device). Until the next track start it then
// reports "unknown" rather than a wrong time.
//
// Limits: unknown after a reboot until the next track starts, wrong after a
// fast-forward/rewind on the front panel or remote, and accurate only to a
// few seconds because a frame is timestamped when loop() decodes it.
//
// No Arduino dependencies: the caller passes millis(), so this compiles and
// is testable on a desktop. Unsigned subtraction keeps the durations correct
// across the 49-day millis() rollover.
class PlaybackClock
{
public:
    // "98 50": a track started playing from 0:00.
    void trackStarted(uint32_t nowMs)
    {
        _known = true;
        _running = true;
        _baseMs = 0;
        _sinceMs = nowMs;
    }

    // "98 02". Ignored unless the clock is running.
    void paused(uint32_t nowMs)
    {
        if (_known && _running)
        {
            _baseMs += nowMs - _sinceMs;
            _running = false;
        }
    }

    // "98 00". Only resumes a paused clock; a play frame on its own says
    // nothing about the position, so it never starts an unknown clock.
    void resumed(uint32_t nowMs)
    {
        if (_known && !_running)
        {
            _running = true;
            _sinceMs = nowMs;
        }
    }

    // The player reported a position (e.g. "98 0C", 29 seconds left). Only
    // corrects a clock that is already known, because the track length the
    // caller derived the position from may be stale otherwise.
    void syncTo(uint32_t positionMs, uint32_t nowMs)
    {
        if (!_known)
            return;
        _baseMs = positionMs;
        _sinceMs = nowMs;
        _running = true; // The player only reports a position while playing
    }

    void clear()
    {
        _known = false;
        _running = false;
        _baseMs = 0;
    }

    // Elapsed seconds, or -1 if unknown. Capped at lengthSec when that is
    // non-zero, so a missed track-start frame cannot run past the track end.
    int32_t seconds(uint32_t nowMs, uint32_t lengthSec) const
    {
        if (!_known)
            return -1;
        uint32_t ms = _baseMs + (_running ? nowMs - _sinceMs : 0);
        uint32_t sec = ms / 1000;
        if (lengthSec > 0 && sec > lengthSec)
            sec = lengthSec;
        return (int32_t)sec;
    }

private:
    bool _known = false;
    bool _running = false;
    uint32_t _baseMs = 0;  // Elapsed up to the last start/resume/sync
    uint32_t _sinceMs = 0; // millis() at the last start/resume/sync
};

#endif // PLAYBACK_CLOCK_HPP
