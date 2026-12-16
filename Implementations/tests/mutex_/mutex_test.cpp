#include "Mutex/mutex.h"
#include <gtest/gtest.h>
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>

// GTest::gtest_main supplies main() — no main() needed here.
//
// One TEST per requirement, plus the example from the problem. Fill each one in yourself.
//   EXPECT_EQ(a, b)    — records the failure and keeps going
//   ASSERT_EQ(a, b)    — stops this test on failure
//   EXPECT_TRUE(x) / EXPECT_FALSE(x), EXPECT_NE, EXPECT_LE, EXPECT_LT
// Run one test:    ./build/tests/mutex_/mutex_test --gtest_filter='*WaitTest*'
// Run them all:    cmakerun mutex_test     (ASan + UBSan)
//                  cmaketsan mutex_test    (TSan + UBSan)

TEST(MutexTest, ExampleTest)
{
    kxanz::Mutex m;
    int shared = 0;

    auto work = [&m, &shared]
    {
        for (int i = 0; i < 1000; ++i)
        {
            m.lock();
            ++shared;
            m.unlock();
        }
    };

    std::thread a(work);
    std::thread b(work);
    a.join();
    b.join();

    EXPECT_EQ(shared, 2000);

    {
        std::lock_guard<kxanz::Mutex> guard(m);
        ++shared;
    }
    EXPECT_EQ(shared, 2001);
}

TEST(MutexTest, WaitTest)
{
}

TEST(MutexTest, SmallTest)
{
}

TEST(MutexTest, SingleThreadNoDeadlockTest)
{
}

TEST(MutexTest, MutualExclusionTest)
{
}
