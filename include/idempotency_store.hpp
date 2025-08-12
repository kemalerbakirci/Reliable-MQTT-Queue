#pragma once
#include <unordered_set>
#include <mutex>
#include <string>

class IdempotencyStore {
public:
    bool is_duplicate(const std::string& key) {
        std::lock_guard<std::mutex> lock(mtx);
        return !processed_keys.insert(key).second;
    }

    void mark_processed(const std::string& key) {
        std::lock_guard<std::mutex> lock(mtx);
        processed_keys.insert(key);
    }

private:
    std::unordered_set<std::string> processed_keys;
    std::mutex mtx;
};
