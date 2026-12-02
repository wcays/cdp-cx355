#ifndef DISC_BYTE_HPP
#define DISC_BYTE_HPP

// How a disc number (1-300) is written on the S-Link bus. No Arduino
// includes, so it can be compiled and tested on a desktop.
//
// Commands for discs 1-200 go to device 0x90, and the player answers from
// 0x98. The disc byte is BCD for 1-99 and value + 54 for 100-200
// (100 -> 0x9A, 115 -> 0xA9, 200 -> 0xFE). Plain BCD addresses the wrong
// slot above 99. Verified on hardware with disc 115.
//
// Commands for discs 201-300 go to device 0x93, and the player answers from
// 0x9B. The disc byte is disc - 200 as a plain binary number (225 -> 0x19,
// 300 -> 0x64), not BCD. Seen on hardware 2026-12-02: BCD 0x25 for disc 225
// played disc 237; the fixed byte played disc 225, and the 0x9B status
// frames gave the disc and track. A title query for disc 234 was answered
// with "98 10" (no memo), not "9B 10", so a title reply may start with 0x98.

#include <stdint.h>

namespace DiscByte
{
    static const uint8_t DEVICE_LOW = 0x90;   // Commands for discs 1-200
    static const uint8_t DEVICE_HIGH = 0x93;  // Commands for discs 201-300
    static const uint8_t REPLY_LOW = 0x98;    // Frames about discs 1-200
    static const uint8_t REPLY_HIGH = 0x9B;   // Frames about discs 201-300

    inline uint8_t device(int disc)
    {
        return disc > 200 ? DEVICE_HIGH : DEVICE_LOW;
    }

    // The device the player answers from: command device + 8.
    inline uint8_t replyDevice(int disc)
    {
        return disc > 200 ? REPLY_HIGH : REPLY_LOW;
    }

    // Disc byte for a disc number 1-300; pair it with device(disc).
    inline uint8_t encode(int disc)
    {
        if (disc > 200)
            return (uint8_t)(disc - 200);
        if (disc >= 100)
            return (uint8_t)(disc + 54);
        return (uint8_t)(((disc / 10) << 4) | (disc % 10));
    }

    // Disc number from the first byte of a frame (0x98 or 0x9B) and its
    // disc byte. Inverse of encode().
    inline uint16_t decode(uint8_t header, uint8_t b)
    {
        if (header == REPLY_HIGH)
            return 200 + b;
        uint8_t hi = b >> 4, lo = b & 0x0F;
        return hi > 9 ? (uint16_t)(b - 54) : (uint16_t)(hi * 10 + lo);
    }
}

#endif // DISC_BYTE_HPP
