#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

#if defined(__APPLE__)
#include <sys/sysctl.h>
#endif

namespace engine {
    class ThreadPool {
    public:
        static constexpr size_t kMaxWorkRingSize = 16;
        static constexpr uint8_t kMaxSpins = 30;

        using ChunkFn = std::function<void(size_t /*beginIdx*/, size_t /*endIdx*/, size_t /*chunkIdx*/)>;

        enum class ChunkTaskState : uint8_t {
            Empty = 0,
            Reading = 1,
            Ready = 2
        };

        static ThreadPool& global() {
            static ThreadPool instance;
            return instance;
        }

        size_t workerCount() const { return workers.size(); }

        size_t numChunks(size_t begin, size_t end, size_t minChunk) const {
            if (end <= begin) return 0;
            const size_t n = end - begin;
            const size_t maxChunks = workers.size() + 1;
            if (maxChunks <= 1 || minChunk == 0) return 1;
            const size_t byMin = (n + minChunk - 1) / minChunk;
            if (byMin <= 1) return 1;
            return std::min(byMin, maxChunks);
        }

        void asyncChunk(ChunkFn&& fn) {
            assert(!inParallel && "asyncChunk must be called from the main thread outside parallelForChunks");
            writeIdx = (writeIdx + 1) % kMaxWorkRingSize; // single-threaded writer, safe
            while (workFlags[writeIdx].load(std::memory_order_acquire) == ChunkTaskState::Ready) {
                notification.notify_all();
                std::this_thread::yield(); // spin until slot is free
            }
            workRing[writeIdx] = ChunkTask{std::move(fn), 0, 0, 0, nullptr};
            workFlags[writeIdx].store(ChunkTaskState::Ready, std::memory_order_release);
            { std::lock_guard<std::mutex> lock(sleeper); } // notify after lock to avoid lost wakeup
            notification.notify_one();
        }

        void parallelForChunks(size_t begin, size_t end, size_t minChunk, const ChunkFn& fn) {
            if (end <= begin) return;

            if (inParallel) {
                fn(begin, end, 0);
                return;
            }

            const size_t chunks = numChunks(begin, end, minChunk);
            if (chunks <= 1) {
                fn(begin, end, 0);
                return;
            }

            const size_t n = end - begin;
            const size_t chunkSize = (n + chunks - 1) / chunks;

            std::atomic<size_t> remaining{chunks - 1};
            inParallel = true;
            for (size_t c = 1; c < chunks; ++c) {
                const size_t b = begin + c * chunkSize;
                const size_t e = std::min(b + chunkSize, end);
                writeIdx = (writeIdx + 1) % kMaxWorkRingSize;
                while (workFlags[writeIdx].load(std::memory_order_acquire) == ChunkTaskState::Ready) {
                    notification.notify_all();
                    std::this_thread::yield(); // spin until slot is free
                }
                workRing[writeIdx] = ChunkTask{fn, b, e, c, &remaining};
                workFlags[writeIdx].store(ChunkTaskState::Ready, std::memory_order_release);
                notification.notify_one();
            }
            fn(begin, std::min(begin + chunkSize, end), 0);
            while (remaining.load(std::memory_order_acquire) > 0) {
                notification.notify_all();
                std::this_thread::yield(); // spin until task done
            }
            inParallel = false;
        }

        ~ThreadPool() {
            {
                std::lock_guard<std::mutex> lock(sleeper);
                isDestroyed.store(true, std::memory_order_release);
            }
            notification.notify_all();
            for (auto& t : workers) {
                if (t.joinable()) t.join();
            }
        }
        ThreadPool(const ThreadPool&) = delete;
        ThreadPool& operator=(const ThreadPool&) = delete;

    private:
        ThreadPool() {
            // caller thread runs chunk 0, workers handle the rest
            // reserve 2 cores on bigger machines for driver/audio threads
            const size_t cores = usableCores();
            const size_t reserved = cores >= 6 ? 2 : 1;
            const size_t workerN = cores > 1 ? std::clamp<size_t>(cores - reserved, 1, 6) : 1;
            workers.reserve(workerN);
            for (size_t i = 0; i < workerN; ++i) {
                workers.emplace_back([this] { workerLoop(); });
            }
        }
        static size_t usableCores() {
#if defined(__APPLE__)
            // performance cores only, efficiency cores would stall the slowest chunk
            int perfCores = 0;
            size_t size = sizeof(perfCores);
            if (sysctlbyname("hw.perflevel0.physicalcpu", &perfCores, &size, nullptr, 0) == 0 && perfCores > 0) {
                return static_cast<size_t>(perfCores);
            }
#endif
            const size_t hw = std::max<size_t>(1, std::thread::hardware_concurrency());
            // approximate physical cores
            return hw >= 4 ? hw / 2 : hw;
        }
        void workerLoop() {
            while (true) {
                inParallel = true;
                uint8_t spins = 0;
                while (spins < kMaxSpins) {
                    if (isDestroyed.load(std::memory_order_acquire)) {
                        return;
                    }
                    bool hadWork = false;
                    for (size_t readIdx{}; readIdx < kMaxWorkRingSize; ++readIdx) {
                        ChunkTaskState expected = ChunkTaskState::Ready;
                        if (workFlags[readIdx].compare_exchange_strong(expected, ChunkTaskState::Reading,
                                std::memory_order_acquire, std::memory_order_relaxed)) {
                            ChunkTask hold = std::move(workRing[readIdx]);
                            workRing[readIdx] = ChunkTask{};
                            workFlags[readIdx].store(ChunkTaskState::Empty, std::memory_order_release);
                            hold.fn(hold.begin, hold.end, hold.chunkIdx);
                            if (hold.remaining) {
                                hold.remaining->fetch_sub(1, std::memory_order_release);
                            }
                            hadWork = true;
                        }
                    }
                    if (hadWork) spins = 0;
                    else spins++;
                }
                std::unique_lock<std::mutex> lock(sleeper);
                notification.wait(lock, [this] {
                    if (isDestroyed.load(std::memory_order_acquire)) return true;
                    for (auto& flag : workFlags) {
                        if (flag.load(std::memory_order_acquire) != ChunkTaskState::Empty) return true;
                    }
                    return false;
                });
            }
        }

        struct ChunkTask {
            ChunkFn fn;
            size_t begin;
            size_t end;
            size_t chunkIdx;
            std::atomic<size_t>* remaining;
        };

        inline static thread_local bool inParallel = false;
        std::vector<std::thread> workers;
        std::array<std::atomic<ChunkTaskState>, kMaxWorkRingSize> workFlags{};
        std::array<ChunkTask, kMaxWorkRingSize> workRing{};
        size_t writeIdx{};
        std::mutex sleeper;
        std::condition_variable notification;
        std::atomic<bool> isDestroyed{false};
    };
}
