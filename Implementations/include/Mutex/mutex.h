#pragma once

#include <atomic>
#include <thread>

namespace kxanz
{
    class Mutex
    {
    public:
        void lock()
        {
            // Implement...
        }

        void unlock()
        {
            // Implement...
        }

    private:

    };
}

// Problem: a hybrid mutex
//   lock() spins for a few tries when the lock isn't free right away, then yields
//   back to the scheduler instead of burning CPU.
//   Rules: no std::mutex (build it on std::atomic), no std::memory_order_seq_cst,
//          at most 4 bytes, no recursive locking (a thread that holds it never calls lock() again).
//   Scoring favors cheap early-exit checks (plain loads) before expensive read-modify-writes.
//
// Comment key:
//   EC++  = Effective C++, 3rd ed. (Meyers)      — pre-C++11, design/RAII/assignment
//   EMC++ = Effective Modern C++ (Meyers)         — C++11/14, move semantics, noexcept, concurrency
//   CCiA  = C++ Concurrency in Action, 2nd ed. (Williams)
//   OSTEP = Operating Systems: Three Easy Pieces
// "(covered)" = an item already used in an earlier project; "(new)" = first appearing here.
//
// Items used (by function):
//   Mutex (class)
//       EC++ Item 14 (covered); EMC++ Item 11 (covered)
//       GOAL: the whole object fits in 4 bytes
//       GOAL: decide what copying or moving a lock should mean, and make the compiler enforce it
//   data members
//       EMC++ Item 40 (covered)
//       GOAL: one piece of shared state that every thread agrees on, without a data race
//   lock()
//       EMC++ Item 40 (covered)
//       GOAL: when the lock is free, take it with a single atomic step that only one thread can win
//       GOAL: while it's held, wait using cheap reads, and only retry the expensive step once it looks free
//       GOAL: after a few failed tries, give the CPU back instead of spinning forever
//       GOAL: everything the previous owner wrote before unlock() is visible after lock() returns
//   unlock()
//       EMC++ Item 14 (covered)
//       GOAL: release the lock so a waiting thread can take it, publishing this thread's writes
//       GOAL: pick the weakest memory ordering that is still correct for both functions
//
// Resources (by section):
//   Building a lock from one atomic operation
//       OSTEP 28.6, 28.7 — test-and-set (atomic exchange) and a working spin lock
//       OSTEP 28.8 — judging a spin lock: correctness, fairness, performance
//       CCiA 5.2.2 — Listing 5.1, spinlock_mutex with std::atomic_flag
//       CCiA 5.2.3 — std::atomic<bool>: load, store, exchange, compare_exchange
//   Spinning less: cheap checks first
//       CCiA 8.2.2 — cache ping-pong (test-and-test-and-set)
//   Spinning, then giving up the CPU
//       OSTEP 28.12, 28.13 — too much spinning, and yield
//   Memory ordering without seq_cst
//       CCiA 5.3 — 5.3.1 synchronizes-with, 5.3.2 happens-before,
//                  5.3.3 "Acquire-release ordering", 5.3.7 lock = acquire, unlock = release
//   Testing threaded code
//       CCiA 11.2.2–11.2.5 (Listing 11.1)
