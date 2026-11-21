#ifndef DISC_QUEUE_HPP
#define DISC_QUEUE_HPP

#include <stdint.h>

// A list of discs to play after the current disc, in order.
//
// The player itself has no disc queue. In ALL DISCS mode it plays the next
// full slot when a disc ends. This class watches the disc number the player
// reports with each track start. When a track starts on a different disc and
// this device did not ask for it, the previous disc has ended: update() gives
// the first queued disc, and the caller sends playDisc for it. The player
// plays the first seconds of the next slot before it loads the queued disc.
//
// Only a track start counts. While the carousel turns, the player reports the
// new disc with no track ("98 06", "98 52", "98 58"), and the state between
// two discs is not known. Waiting for the track start means the player plays
// when the queued disc is sent, as when the user plays a disc from the app.
//
// A disc change that this device caused is not the end of a disc. After a
// playDisc, all changes are ignored until the player reports that disc (or
// until EXPECT_TIMEOUT_MS, because the slot can be empty). After a prev, the
// next change is ignored. A next on the last track counts as the end of the
// disc, because the user skipped past it.
//
// Limits: the queue is in RAM and is lost on a reboot. A disc change from the
// front panel or the IR remote looks like the end of a disc, so it also
// starts the next queued disc. In 1 DISC mode the player stops at the end of
// a disc, which looks like a stop from the front panel, so the queue waits.
// In shuffle mode across discs, each track can be on a new disc, so the queue
// advances after each track.
//
// No Arduino dependencies: the caller passes millis(), so this compiles and
// is testable on a desktop (see test/desktop). Unsigned subtraction keeps the
// durations correct across the 49-day millis() rollover.
class DiscQueue
{
public:
    static const uint8_t CAPACITY = 20;
    // A full turn of the 300-disc carousel takes less than this.
    static const uint32_t EXPECT_TIMEOUT_MS = 60000;

    // Adds a disc at the end. False when the queue is full or the disc is 0.
    bool add(uint16_t disc)
    {
        if (disc == 0 || _count >= CAPACITY)
            return false;
        _items[_count++] = disc;
        return true;
    }

    // Removes the item at index, but only when it is still that disc. The
    // queue can move on between the moment the user saw the list and the
    // moment the command arrives; then the wrong item must not go.
    bool removeAt(uint8_t index, uint16_t disc)
    {
        if (index >= _count || _items[index] != disc)
            return false;
        for (uint8_t i = index; i + 1 < _count; i++)
            _items[i] = _items[i + 1];
        _count--;
        return true;
    }

    void clear() { _count = 0; }

    // Removes and gives the first disc, or 0 when the queue is empty.
    uint16_t popFront()
    {
        if (_count == 0)
            return 0;
        uint16_t first = _items[0];
        removeAt(0, first);
        return first;
    }

    uint8_t size() const { return _count; }
    uint16_t at(uint8_t index) const { return index < _count ? _items[index] : 0; }

    // This device sent playDisc for this disc.
    void playDiscSent(uint16_t disc, uint32_t nowMs)
    {
        if (disc == _lastDisc)
        {
            // The player is on this disc already, so no change will come.
            _expecting = false;
            return;
        }
        _expecting = true;
        _expectedDisc = disc;
        _expectSinceMs = nowMs;
    }

    // This device sent prev. It can go back to the previous disc.
    void prevSent(uint32_t nowMs)
    {
        if (_expecting)
            return; // A playDisc is still on its way; keep waiting for that disc
        _expecting = true;
        _expectedDisc = 0; // Any disc
        _expectSinceMs = nowMs;
    }

    // Call this after each status update with the disc and the track that the
    // player reported. Track 0 means that no track of this disc started yet.
    // Gives the disc to play now, or 0. The caller must send playDisc for it
    // and then call playDiscSent().
    uint16_t update(uint16_t disc, uint8_t track, bool isPlaying, uint32_t nowMs)
    {
        if (_expecting && nowMs - _expectSinceMs > EXPECT_TIMEOUT_MS)
            _expecting = false;

        if (disc == 0 || track == 0 || disc == _lastDisc)
            return 0;
        uint16_t previous = _lastDisc;
        _lastDisc = disc;

        if (_expecting)
        {
            // The player can start a track on another disc first, for
            // example when the requested slot is empty.
            if (_expectedDisc == 0 || disc == _expectedDisc)
                _expecting = false;
            return 0;
        }
        // The first disc after a reboot is not the end of a disc. A track
        // start sets the state to playing, so isPlaying is false only when
        // a pause or stop came in the same loop.
        if (previous == 0 || !isPlaying)
            return 0;

        uint16_t next = popFront();
        // The player went to the queued disc by itself; it plays already.
        return next == disc ? 0 : next;
    }

private:
    uint16_t _items[CAPACITY] = {};
    uint8_t _count = 0;
    uint16_t _lastDisc = 0;
    bool _expecting = false;
    uint16_t _expectedDisc = 0; // 0 = any disc
    uint32_t _expectSinceMs = 0;
};

#endif // DISC_QUEUE_HPP
