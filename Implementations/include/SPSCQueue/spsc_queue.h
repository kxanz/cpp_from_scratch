#pragma once

#include <condition_variable>
#include <queue>
#include <atomic>
#include <thread>
#include <mutex>

namespace kxanz
{
    template <typename T>
    struct DataWrapper
    {
        T data{ };
        bool is_last_chunk{ false };
    };

    template <typename T, typename Callback>
    class SPSC
    {
    public:
        //Constructor
        explicit SPSC(Callback callback) 
            : on_consume_( callback )
            , consumer_([this] { Consume(); })
        {  }
        //Destructor
        ~SPSC()
        {
            {
                std::scoped_lock lock(mutex_);
                shutdown_ = true;
            }
            cv_.notify_one();
            if (consumer_.joinable())
                consumer_.join();
        }
        //Copy Constructor
        SPSC(const SPSC& other) = delete;
        //Copy Assignment 
        SPSC& operator=(const SPSC& other) = delete;
        //Move Constructor
        SPSC(SPSC&& other) = delete;
        //Move Assignment
        SPSC& operator=(SPSC&& other) = delete;

        /**
         * @brief push() may throw an Exception, std::queue<T> guarantees it will be safe 
         *        Implementation->Two-phase lock
         */
        void PushWork(const DataWrapper<T>& wrapper)
        {
            {
                std::scoped_lock lock(mutex_);
                queue_.push(wrapper);
            }
            cv_.notify_one();
        }

    private:
        void Consume()
        {
            while (true)
            {
                wait_for_flag();
                std::unique_lock lk(mutex_);
                if (queue_.empty())
                {
                    cv_.wait(lk, [this] { return (!queue_.empty() || shutdown_); });
                }
                if ((shutdown_.load(std::memory_order_relaxed)) && queue_.empty()) 
                    break;
                auto value = std::move(queue_.front());
                queue_.pop();
                lk.unlock();
                on_consume_(value.data);
                if (value.is_last_chunk) 
                    break;
            }
        }
        void wait_for_flag()
        {
            std::unique_lock lk(mutex_);
            size_t spinsTries { kSpinsTries };
            while (queue_.empty() && spinsTries && !shutdown_.load(std::memory_order_relaxed))
            {
                lk.unlock();
                std::this_thread::yield();
                lk.lock();
                spinsTries--;
            }
        }

        Callback on_consume_;
        std::mutex mutex_{  };
        std::queue<DataWrapper<T>> queue_{  };
        std::atomic<bool> shutdown_{ false };
        std::condition_variable cv_{  };
        std::thread consumer_{  };
        static constexpr size_t kSpinsTries{ 100 };

    };
}


