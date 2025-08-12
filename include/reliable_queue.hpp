#pragma once
#include <queue>
#include <optional>
#include <mutex>
#include "delivery_context.hpp"
#include "idempotency_store.hpp"
#include "retry_policy.hpp"
#include "dead_letter_queue.hpp"

class ReliableQueue {
public:
    ReliableQueue(size_t max_size = 100)
        : max_capacity(max_size) {}

    bool enqueue(const std::string& msg, const std::string& id_key) {
        std::lock_guard<std::mutex> lock(mtx);
        if (queue.size() >= max_capacity || store.is_duplicate(id_key)) {
            return false;
        }
        queue.emplace(msg, id_key);
        return true;
    }

    std::optional<DeliveryContext> dequeue() {
        std::lock_guard<std::mutex> lock(mtx);
        if (queue.empty()) return std::nullopt;
        DeliveryContext ctx = queue.front();
        queue.pop();
        return ctx;
    }

    void acknowledge(const std::string& id_key) {
        store.mark_processed(id_key);
    }

    void fail(const DeliveryContext& ctx) {
        if (retry.should_retry(ctx.retry_count)) {
            DeliveryContext retried = ctx;
            retried.retry_count++;
            queue.push(retried);
        } else {
            dlq.add(ctx.message);
        }
    }

    std::vector<std::string> get_dead_letters() const {
        return dlq.get_all();
    }

private:
    size_t max_capacity;
    std::queue<DeliveryContext> queue;
    std::mutex mtx;

    IdempotencyStore store;
    RetryPolicy retry;
    DeadLetterQueue dlq;
};
