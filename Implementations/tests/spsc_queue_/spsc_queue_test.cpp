#include "SPSCQueue/spsc_queue.h"
#include <gtest/gtest.h>
#include <atomic>
#include <chrono>
#include <iostream>
#include <numeric>
#include <thread>
#include <type_traits>
#include <vector>

// GTest::gtest_main supplies main() — no main() needed here.
//
// The callback runs on the consumer thread. Every test reads what the callback
// recorded only after the queue is destroyed: the destructor joins the consumer,
// so everything the callback wrote happens-before those reads.
//
// Run one test:    ./build/tests/spsc_queue_/spsc_queue_test --gtest_filter='*OrderTest*'
// Run them all:    cmakerun spsc_queue_test     (ASan + UBSan)
//                  cmaketsan spsc_queue_test    (TSan + UBSan)

TEST(SPSCTest, ExampleTest)
{
    std::atomic<bool> called{ false };
    auto callback = [&called](int)
    {
        std::cout << "Hello!" << std::endl;
        called.store(true, std::memory_order_relaxed);
    };

    {
        kxanz::SPSC<int, decltype(callback)> q(callback);
        q.PushWork({42, false});
        q.PushWork({0,  true});
    }

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{ 5 };
    while (!called.load(std::memory_order_relaxed) &&
           std::chrono::steady_clock::now() < deadline)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds{ 500 });
    }

    EXPECT_TRUE(called.load(std::memory_order_relaxed));
}

TEST(SPSCTest, CallbackTest)
{
    std::vector<int> received;
    auto callback = [&received](int value) { received.push_back(value); };

    {
        kxanz::SPSC<int, decltype(callback)> q(callback);
        q.PushWork({7, false});
        q.PushWork({8, true});
    }

    EXPECT_EQ(received, (std::vector<int>{ 7, 8 }));
}

TEST(SPSCTest, OrderTest)
{
    constexpr int count = 1000;
    std::vector<int> received;
    auto callback = [&received](int value) { received.push_back(value); };

    {
        kxanz::SPSC<int, decltype(callback)> q(callback);
        for (int i = 0; i < count; ++i)
            q.PushWork({i, i == count - 1});
    }

    std::vector<int> expected(count);
    std::iota(expected.begin(), expected.end(), 0);
    EXPECT_EQ(received, expected);
}

TEST(SPSCTest, LastChunkTest)
{
    std::vector<int> received;
    auto callback = [&received](int value) { received.push_back(value); };

    {
        kxanz::SPSC<int, decltype(callback)> q(callback);
        q.PushWork({1, false});
        q.PushWork({2, true});
        q.PushWork({3, false});
        q.PushWork({4, false});
    }

    EXPECT_EQ(received, (std::vector<int>{ 1, 2 }));
}

TEST(SPSCTest, UnboundedTest)
{
    constexpr int count = 100'000;
    long long sum = 0;
    int calls = 0;
    auto callback = [&sum, &calls](int value) { sum += value; ++calls; };

    {
        kxanz::SPSC<int, decltype(callback)> q(callback);
        for (int i = 1; i <= count; ++i)
            q.PushWork({i, i == count});
    }

    EXPECT_EQ(calls, count);
    EXPECT_EQ(sum, static_cast<long long>(count) * (count + 1) / 2);
}

TEST(SPSCTest, BurstTest)
{
    constexpr int bursts = 50;
    constexpr int burst_size = 1000;
    constexpr int total = bursts * burst_size;
    std::vector<int> received;
    received.reserve(total);
    auto callback = [&received](int value) { received.push_back(value); };

    {
        kxanz::SPSC<int, decltype(callback)> q(callback);
        std::thread producer([&q]
        {
            int next = 0;
            for (int burst = 0; burst < bursts; ++burst)
            {
                for (int i = 0; i < burst_size; ++i, ++next)
                    q.PushWork({next, next == total - 1});

                if (burst % 2 == 0)
                    std::this_thread::yield();
                else
                    std::this_thread::sleep_for(std::chrono::milliseconds{ 2 });
            }
        });
        producer.join();
    }

    std::vector<int> expected(total);
    std::iota(expected.begin(), expected.end(), 0);
    EXPECT_EQ(received, expected);
}

TEST(SPSCTest, CleanupTest)
{
    {
        int calls = 0;
        auto callback = [&calls](int) { ++calls; };
        {
            kxanz::SPSC<int, decltype(callback)> q(callback);
        }
        EXPECT_EQ(calls, 0);
    }
    {
        std::vector<int> received;
        auto callback = [&received](int value) { received.push_back(value); };
        {
            kxanz::SPSC<int, decltype(callback)> q(callback);
            q.PushWork({1, false});
            q.PushWork({2, false});
            q.PushWork({3, false});
        }
        EXPECT_EQ(received, (std::vector<int>{ 1, 2, 3 }));
    }
    {
        std::vector<int> received;
        auto callback = [&received](int value) { received.push_back(value); };
        {
            kxanz::SPSC<int, decltype(callback)> q(callback);
            q.PushWork({1, false});
            q.PushWork({2, false});
            std::this_thread::sleep_for(std::chrono::milliseconds{ 50 });
        }
        EXPECT_EQ(received, (std::vector<int>{ 1, 2 }));
    }
}

TEST(SPSCTest, CopyMoveTest)
{
    auto callback = [](int) {};
    using Queue = kxanz::SPSC<int, decltype(callback)>;

    EXPECT_FALSE(std::is_copy_constructible_v<Queue>);
    EXPECT_FALSE(std::is_copy_assignable_v<Queue>);
    EXPECT_FALSE(std::is_move_constructible_v<Queue>);
    EXPECT_FALSE(std::is_move_assignable_v<Queue>);
}
