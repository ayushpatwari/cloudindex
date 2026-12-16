#pragma once

#include "search_result.hpp"
#include <algorithm>
#include <atomic>
#include <exception>
#include <functional>
#include <mutex>
#include <stdexcept>
#include <span>
#include <thread>

namespace cloudindex
{
// Query must be safe to call concurrently. Results retain input order.
template<std::size_t D, typename Query>
std::vector<SearchResult> query_batch(std::span<const Point<D>> inputs,
                                      const Query& query, std::size_t workers)
{
    if (workers == 0) throw std::invalid_argument("Batch worker count must be positive");
    std::vector<SearchResult> results(inputs.size());
    if (inputs.empty()) return results;
    workers = std::min(workers, inputs.size());
    if (workers == 1)
    {
        for (std::size_t i = 0; i < inputs.size(); ++i) results[i] = std::invoke(query, inputs[i]);
        return results;
    }

    std::atomic_size_t next{0};
    std::atomic_bool failed{false};
    std::mutex lock;
    std::exception_ptr error;
    {
        std::vector<std::jthread> threads;
        threads.reserve(workers);
        for (std::size_t i = 0; i < workers; ++i)
            threads.emplace_back([&] {
                try
                {
                    while (!failed.load())
                    {
                        const auto index = next.fetch_add(1);
                        if (index >= inputs.size()) break;
                        results[index] = std::invoke(query, inputs[index]);
                    }
                }
                catch (...)
                {
                    const std::lock_guard guard(lock);
                    if (!error) error = std::current_exception();
                    failed.store(true);
                }
            });
    }
    if (error) std::rethrow_exception(error);
    return results;
}
}
