#pragma once
#include <string>
#include <chrono>

struct DeliveryContext {
    std::string message;
    std::string idempotency_key;
    int retry_count;
    std::chrono::steady_clock::time_point enqueue_time;

    DeliveryContext(const std::string& msg, const std::string& key)
        : message(msg), idempotency_key(key), retry_count(0),
          enqueue_time(std::chrono::steady_clock::now()) {}
};
