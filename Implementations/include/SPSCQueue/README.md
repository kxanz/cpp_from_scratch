# kxanz::SPSC

A **single-producer, single-consumer (SPSC) queue** written from scratch in C++. One thread pushes work in, and the queue's own consumer thread takes it out and hands each item to a callback. It's based on *C++ Concurrency in Action* (CCiA ch. 2–4, 6) and *Operating Systems: Three Easy Pieces* (OSTEP ch. 28 and 30).

## How It Works

The queue owns four things: a `std::queue` of items, a `std::mutex` that guards it, a `std::condition_variable` for sleeping and waking, and a `std::thread` that runs the consumer loop. A `std::atomic<bool>` shutdown flag tells the consumer to stop.

Each item is a `DataWrapper<T>`: the data, plus an `is_last_chunk` flag. The producer sets the flag on its final item, a "poison pill" that tells the consumer it's done.

```
Producer ──PushWork──▶ [ mutex_ ── queue_ ] ──▶ consumer thread ──▶ on_consume_(data)
                                cv_  (wakes the consumer when it's asleep)
```

**Construction** stores the callback and starts the consumer thread. The thread is declared last, so every other member exists before it starts running (EC++ Item 4).

**PushWork** locks the mutex, pushes the item, unlocks, then calls `notify_one()`. It notifies *after* unlocking, so a consumer that wakes up doesn't immediately block on a mutex the producer still holds (CCiA 4.1.2).

**The consumer** waits for work in two phases. This is a **two-phase (spin-then-block) wait**, OSTEP 28.16:

1. **Spin:** up to `kSpinsTries` (100) times, lock, check for an item, unlock, and `std::this_thread::yield()`. If items arrive in quick bursts, the consumer picks up the next one without ever going to sleep.
2. **Block:** if spinning found nothing, sleep on the condition variable until there's data or shutdown is requested.

Then it moves the item out of the queue, pops it, **unlocks**, and calls the callback. The callback runs without the lock, so a slow callback never blocks the producer (CCiA 3.2.3). Every read of the queue happens under the mutex.

**Stopping** happens in one of two ways:
- **The last chunk:** the consumer delivers its data to the callback, then stops. Anything pushed after it is never consumed.
- **Destruction:** the destructor sets the shutdown flag (under the mutex, so the consumer can't miss the wakeup), notifies, and `join()`s. The consumer **drains** whatever is still queued before it stops, so nothing already pushed is lost.

## Design Choices

**Spin-then-block instead of spin-only.** The original problem statement says the consumer must spin. Spinning reacts fastest but burns a full core while idle; a condition variable uses no CPU while idle but costs an OS wakeup. Spinning briefly and then blocking gets fast reactions to bursts without wasting a core when the queue is quiet. Whether the extra spin pays off depends on the workload (OSTEP 28.16), and 100 tries is a starting point to tune, not a measured optimum.

**Drain on shutdown.** The shutdown flag means "stop once you're done," not "stop now." The consumer only stops for shutdown when the flag is set **and** the queue is empty.

**Unbounded.** `std::queue` (on `std::deque`) grows as needed, so `PushWork` never blocks or fails for lack of space. A bounded ring buffer is a separate, lock-free project.

## Operations

| Method | Description |
|---|---|
| `explicit SPSC(Callback callback)` | Stores the callback and starts the consumer thread |
| `~SPSC()` | Requests shutdown, wakes the consumer, waits for it to drain the queue and finish |
| Copy / move | Deleted: the queue owns a running thread that points back at it |
| `PushWork(const DataWrapper<T>& wrapper)` | Adds an item and wakes the consumer if it's asleep. If `push` throws, `std::queue` is left unchanged and the lock is released (CCiA 6.2.1) |

The callback is called on the consumer thread, once per item, in push order, with the item's `data`.

## Build & Run

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug                                  # ASan + UBSan
cmake -B build-tsan -DCMAKE_BUILD_TYPE=Debug -DSANITIZER=thread          # TSan + UBSan
cmake --build build --target spsc_queue_test && ./build/tests/spsc_queue_/spsc_queue_test
cmake --build build-tsan --target spsc_queue_test && ./build-tsan/tests/spsc_queue_/spsc_queue_test
```

ThreadSanitizer and AddressSanitizer can't be combined in one binary, so there are two build directories. Run a single test with `--gtest_filter=SPSCTest.OrderTest`, or repeat the suite with `--gtest_repeat=50` to shake out timing bugs. The 8 GoogleTest tests cover:
- the callback receiving each item's data, once per item;
- 1,000 items arriving in push order;
- the last chunk being delivered, and nothing after it;
- 100,000 items with no losses (unbounded growth);
- 50,000 items pushed in bursts from a separate producer thread, with short gaps (the consumer is still spinning) alternating with long gaps (it has gone to sleep on the condition variable), all arriving in order;
- destruction with no items, with items still queued (drain), and with an idle, sleeping consumer (no hang);
- the queue being neither copyable nor movable.

## Notes

Educational implementation for practicing `std::thread`, mutexes, RAII locks, condition variables, shutdown without lost wakeups, and testing concurrent code under ThreadSanitizer.

Not yet done: measuring push-to-callback latency for different spin counts to tune `kSpinsTries`. A lock-free SPSC ring buffer (CCiA 7.2.6, Listing 7.14) is a separate project.
