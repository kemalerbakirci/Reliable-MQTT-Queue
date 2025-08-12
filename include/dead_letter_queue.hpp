#pragma once
#include <vector>
#include <string>
#include <mutex>

class DeadLetterQueue {
public:
    void add(const std::string& msg) {
        std::lock_guard<std::mutex> lock(mtx);
        dead_messages.push_back(msg);
    }

    std::vector<std::string> get_all() const {
        return dead_messages;
    }

private:
    std::vector<std::string> dead_messages;
    mutable std::mutex mtx;
};
