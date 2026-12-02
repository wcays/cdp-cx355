// Desktop test of DiscByte. It needs no board:
//   c++ -std=c++17 -Wall -Wextra -I src test/desktop/disc_byte_test.cpp -o /tmp/disc_byte_test && /tmp/disc_byte_test
#include <cstdio>
#include "DiscByte.hpp"

static int failures = 0;

#define CHECK_EQ(actual, expected)                                                          \
    do                                                                                      \
    {                                                                                       \
        long a = (long)(actual), e = (long)(expected);                                      \
        if (a != e)                                                                         \
        {                                                                                   \
            std::printf("%s:%d: %s is %ld, expected %ld\n", __FILE__, __LINE__, #actual, a, e); \
            failures++;                                                                     \
        }                                                                                   \
    } while (0)

int main()
{
    // Discs 1-200: device 0x90, replies 0x98.
    CHECK_EQ(DiscByte::device(1), 0x90);
    CHECK_EQ(DiscByte::encode(1), 0x01);
    CHECK_EQ(DiscByte::encode(77), 0x77);
    CHECK_EQ(DiscByte::encode(99), 0x99);
    CHECK_EQ(DiscByte::encode(100), 0x9A);
    CHECK_EQ(DiscByte::encode(115), 0xA9); // Verified on hardware
    CHECK_EQ(DiscByte::encode(148), 0xCA); // 98 50 CA in the reverse-engineered notes
    CHECK_EQ(DiscByte::device(200), 0x90);
    CHECK_EQ(DiscByte::encode(200), 0xFE);
    CHECK_EQ(DiscByte::replyDevice(200), 0x98);

    // Discs 201-300: device 0x93, replies 0x9B, disc - 200 in binary.
    CHECK_EQ(DiscByte::device(201), 0x93);
    CHECK_EQ(DiscByte::replyDevice(201), 0x9B);
    CHECK_EQ(DiscByte::encode(201), 0x01);
    CHECK_EQ(DiscByte::encode(225), 0x19); // BCD 0x25 played disc 237
    CHECK_EQ(DiscByte::encode(237), 0x25);
    CHECK_EQ(DiscByte::encode(300), 0x64);

    CHECK_EQ(DiscByte::decode(0x98, 0x77), 77);
    CHECK_EQ(DiscByte::decode(0x98, 0xCA), 148);
    CHECK_EQ(DiscByte::decode(0x9B, 0x25), 237);

    // Every disc survives a round trip through its own reply device.
    for (int disc = 1; disc <= 300; disc++)
        CHECK_EQ(DiscByte::decode(DiscByte::replyDevice(disc), DiscByte::encode(disc)), disc);

    if (failures)
    {
        std::printf("%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("All DiscByte checks passed\n");
    return 0;
}
