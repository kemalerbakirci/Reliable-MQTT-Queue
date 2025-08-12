#pragma once
#include <cmath>
#include <random>

class RetryPolicy {
public:
    RetryPolicy(int base_delay_ms = 1000, int max_attempts = 5)
        : base_delay(base_delay_ms), max_retries(max_attempts) {}

    int get_next_delay_ms(int attempt) const {
        if (attempt <= 0) return base_delay + get_jitter();
        int delay = base_delay * std::pow(2, attempt);
        return delay + get_jitter();
    }

    bool should_retry(int attempt) const {
        return attempt < max_retries;
    }

private:
    int base_delay;
    int max_retries;

    int get_jitter() const {
        static std::random_device rd;
        static std::mt19937 gen(rd());
        std::uniform_int_distribution<> dist(0, 250);
        return dist(gen);
    }
};
