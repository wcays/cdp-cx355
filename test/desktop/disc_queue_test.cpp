// Desktop test of DiscQueue. It needs no board:
//   c++ -std=c++17 -Wall -Wextra -I src test/desktop/disc_queue_test.cpp -o /tmp/disc_queue_test && /tmp/disc_queue_test
#include <cstdio>
#include <cstdlib>
#include "DiscQueue.hpp"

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

// The player plays disc 4; the queue has 12 and 40.
static DiscQueue playingFourWithQueue()
{
    DiscQueue q;
    q.update(4, 1, true, 0);
    q.add(12);
    q.add(40);
    return q;
}

static void testEditing()
{
    DiscQueue q;
    CHECK_EQ(q.add(0), false);
    CHECK_EQ(q.add(5), true);
    CHECK_EQ(q.add(7), true);
    CHECK_EQ(q.add(9), true);
    CHECK_EQ(q.removeAt(1, 9), false); // Item 1 is 7, not 9
    CHECK_EQ(q.removeAt(1, 7), true);
    CHECK_EQ(q.size(), 2);
    CHECK_EQ(q.at(0), 5);
    CHECK_EQ(q.at(1), 9);
    CHECK_EQ(q.at(2), 0);
    CHECK_EQ(q.removeAt(5, 5), false);
    CHECK_EQ(q.popFront(), 5);
    CHECK_EQ(q.popFront(), 9);
    CHECK_EQ(q.popFront(), 0);

    for (int i = 1; i <= DiscQueue::CAPACITY; i++)
        CHECK_EQ(q.add(i), true);
    CHECK_EQ(q.add(99), false);
    q.clear();
    CHECK_EQ(q.size(), 0);
}

static void testDiscEndPlaysQueuedDisc()
{
    DiscQueue q = playingFourWithQueue();
    CHECK_EQ(q.update(4, 1, true, 1000), 0); // Same disc: nothing
    CHECK_EQ(q.update(5, 1, true, 2000), 12); // Disc 4 ended, player went to 5
    q.playDiscSent(12, 2000);
    CHECK_EQ(q.update(12, 1, true, 9000), 0); // The disc this device asked for
    CHECK_EQ(q.size(), 1);
    CHECK_EQ(q.update(13, 1, true, 60000), 40);
    CHECK_EQ(q.size(), 0);
}

static void testEmptyQueueDoesNothing()
{
    DiscQueue q;
    q.update(4, 1, true, 0);
    CHECK_EQ(q.update(5, 1, true, 1000), 0);
}

static void testFirstDiscAfterBootIsNotAnEnd()
{
    DiscQueue q;
    q.add(12);
    CHECK_EQ(q.update(4, 1, true, 0), 0);
    CHECK_EQ(q.size(), 1);
}

static void testStoppedPlayerDoesNotAdvance()
{
    DiscQueue q = playingFourWithQueue();
    CHECK_EQ(q.update(5, 1, false, 1000), 0);
    CHECK_EQ(q.size(), 2);
}

static void testUserPlayDiscIsNotAnEnd()
{
    DiscQueue q = playingFourWithQueue();
    q.playDiscSent(80, 1000);
    CHECK_EQ(q.update(30, 1, true, 3000), 0); // A disc on the way to 80
    CHECK_EQ(q.update(80, 1, true, 8000), 0);
    CHECK_EQ(q.size(), 2);
    CHECK_EQ(q.update(81, 1, true, 900000), 12); // Disc 80 ended
}

static void testPlayDiscOfCurrentDiscExpectsNothing()
{
    DiscQueue q = playingFourWithQueue();
    q.playDiscSent(4, 1000); // Play disc 4 again from track 1
    CHECK_EQ(q.update(5, 1, true, 5000), 12);
}

static void testPlayDiscToEmptySlotTimesOut()
{
    DiscQueue q = playingFourWithQueue();
    q.playDiscSent(80, 1000); // Slot 80 is empty; the player never reports it
    CHECK_EQ(q.update(5, 1, true, 2000), 0);
    CHECK_EQ(q.update(6, 1, true, 1000 + DiscQueue::EXPECT_TIMEOUT_MS + 1), 12);
}

static void testPrevToPreviousDiscIsNotAnEnd()
{
    DiscQueue q = playingFourWithQueue();
    q.prevSent(1000);
    CHECK_EQ(q.update(3, 1, true, 2000), 0);
    CHECK_EQ(q.size(), 2);
    CHECK_EQ(q.update(4, 1, true, 600000), 12); // Disc 3 ended
}

static void testPrevInSameDiscExpiresOnTime()
{
    DiscQueue q = playingFourWithQueue();
    q.prevSent(1000); // Went back one track; the disc stays 4
    CHECK_EQ(q.update(5, 1, true, 1000 + DiscQueue::EXPECT_TIMEOUT_MS + 1), 12);
}

static void testPrevDoesNotCancelAPlayDisc()
{
    DiscQueue q = playingFourWithQueue();
    q.playDiscSent(80, 1000);
    q.prevSent(1500);
    CHECK_EQ(q.update(30, 1, true, 3000), 0);
    CHECK_EQ(q.update(80, 1, true, 8000), 0);
    CHECK_EQ(q.update(81, 1, true, 900000), 12);
}

static void testPlayerGoesToQueuedDiscByItself()
{
    DiscQueue q;
    q.update(4, 1, true, 0);
    q.add(5);
    q.add(40);
    CHECK_EQ(q.update(5, 1, true, 1000), 0); // Disc 5 plays already
    CHECK_EQ(q.size(), 1);
    CHECK_EQ(q.at(0), 40);
}

static void testWaitsForTheFirstTrackOfTheNewDisc()
{
    DiscQueue q = playingFourWithQueue();
    // The carousel turns: the player reports disc 5 with no track, maybe a stop.
    CHECK_EQ(q.update(5, 0, true, 1000), 0);
    CHECK_EQ(q.update(5, 0, false, 2000), 0);
    CHECK_EQ(q.size(), 2);
    // Track 1 of disc 5 starts.
    CHECK_EQ(q.update(5, 1, true, 8000), 12);
}

static void testMillisRollover()
{
    DiscQueue q;
    q.update(4, 1, true, 0xFFFFF000u);
    q.add(12);
    q.playDiscSent(80, 0xFFFFF000u);
    // 0x2000 ms later, after the rollover: still waiting for 80
    CHECK_EQ(q.update(30, 1, true, 0x1000u), 0);
    CHECK_EQ(q.update(80, 1, true, 0x2000u), 0);
    CHECK_EQ(q.update(81, 1, true, 0x3000u), 12);
}

int main()
{
    testEditing();
    testDiscEndPlaysQueuedDisc();
    testEmptyQueueDoesNothing();
    testFirstDiscAfterBootIsNotAnEnd();
    testStoppedPlayerDoesNotAdvance();
    testUserPlayDiscIsNotAnEnd();
    testPlayDiscOfCurrentDiscExpectsNothing();
    testPlayDiscToEmptySlotTimesOut();
    testPrevToPreviousDiscIsNotAnEnd();
    testPrevInSameDiscExpiresOnTime();
    testPrevDoesNotCancelAPlayDisc();
    testPlayerGoesToQueuedDiscByItself();
    testWaitsForTheFirstTrackOfTheNewDisc();
    testMillisRollover();
    if (failures == 0)
        std::printf("All DiscQueue tests passed\n");
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
