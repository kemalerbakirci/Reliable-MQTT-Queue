# Best Practices for ReliableQueue++

This guide covers production-ready patterns and best practices for using ReliableQueue++ effectively.

## 🎯 Core Principles

### 1. Design for Idempotency

**Always use meaningful, unique keys:**

```cpp
// ✅ Good: Includes all relevant context
std::string key = "user_" + user_id + "_order_" + order_id + "_" + timestamp;

// ❌ Avoid: Generic counters (not unique across restarts)
std::string key = "message_" + std::to_string(counter++);

// ✅ Best: Use UUIDs for guaranteed uniqueness
std::string key = generate_uuid();  // "550e8400-e29b-41d4-a716-446655440000"
```

**Handle duplicate detection gracefully:**

```cpp
bool enqueue_with_retry(ReliableQueue& queue, const std::string& msg, const std::string& key) {
    if (!queue.enqueue(msg, key)) {
        // Could be duplicate or capacity issue
        // Log but don't treat as error
        std::cout << "Message already processed or queue full: " << key << std::endl;
        return false;
    }
    return true;
}
```

### 2. Implement Proper Error Handling

**Categorize failures appropriately:**

```cpp
class MessageProcessor {
public:
    enum class ProcessResult {
        SUCCESS,
        TRANSIENT_FAILURE,  // Network timeout, temporary DB issue
        PERMANENT_FAILURE   // Invalid data, authorization failure
    };
    
    ProcessResult process_message(const DeliveryContext& ctx) {
        try {
            // Your processing logic
            return ProcessResult::SUCCESS;
        } catch (const NetworkException& e) {
            return ProcessResult::TRANSIENT_FAILURE;  // Should retry
        } catch (const ValidationException& e) {
            return ProcessResult::PERMANENT_FAILURE;  // Don't retry
        }
    }
    
    void handle_result(ReliableQueue& queue, const DeliveryContext& ctx, ProcessResult result) {
        switch (result) {
            case ProcessResult::SUCCESS:
                queue.acknowledge(ctx.idempotency_key);
                break;
            case ProcessResult::TRANSIENT_FAILURE:
                queue.fail(ctx);  // Will retry
                break;
            case ProcessResult::PERMANENT_FAILURE:
                // Move directly to DLQ without retries
                log_permanent_failure(ctx);
                // Don't call queue.fail() - just ignore
                break;
        }
    }
};
```

### 3. Configure Appropriate Capacity

**Size queues based on your traffic patterns:**

```cpp
class QueueSizer {
public:
    static size_t calculate_capacity(
        double messages_per_second,
        double processing_time_seconds,
        double safety_factor = 2.0
    ) {
        // Queue capacity = (arrival rate × processing time) × safety factor
        return static_cast<size_t>(messages_per_second * processing_time_seconds * safety_factor);
    }
};

// Example: 1000 msg/s, 50ms processing time
size_t capacity = QueueSizer::calculate_capacity(1000, 0.05, 3.0);  // = 150
ReliableQueue queue(capacity);
```

## 🏗️ Architecture Patterns

### 1. Producer-Consumer with Health Monitoring

```cpp
class HealthMonitor {
private:
    std::atomic<size_t> enqueue_count{0};
    std::atomic<size_t> dequeue_count{0};
    std::atomic<size_t> failure_count{0};
    std::chrono::steady_clock::time_point start_time;
    
public:
    HealthMonitor() : start_time(std::chrono::steady_clock::now()) {}
    
    void record_enqueue() { ++enqueue_count; }
    void record_dequeue() { ++dequeue_count; }
    void record_failure() { ++failure_count; }
    
    struct Stats {
        double enqueue_rate;
        double dequeue_rate;
        double failure_rate;
        size_t queue_backlog;
    };
    
    Stats get_stats() const {
        auto now = std::chrono::steady_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::seconds>(now - start_time).count();
        
        return {
            .enqueue_rate = enqueue_count.load() / static_cast<double>(duration),
            .dequeue_rate = dequeue_count.load() / static_cast<double>(duration),
            .failure_rate = failure_count.load() / static_cast<double>(dequeue_count.load()),
            .queue_backlog = enqueue_count.load() - dequeue_count.load()
        };
    }
};

class MonitoredQueue {
private:
    ReliableQueue queue;
    HealthMonitor monitor;
    
public:
    MonitoredQueue(size_t capacity) : queue(capacity) {}
    
    bool enqueue(const std::string& msg, const std::string& key) {
        bool result = queue.enqueue(msg, key);
        if (result) monitor.record_enqueue();
        return result;
    }
    
    std::optional<DeliveryContext> dequeue() {
        auto result = queue.dequeue();
        if (result.has_value()) monitor.record_dequeue();
        return result;
    }
    
    void fail(const DeliveryContext& ctx) {
        monitor.record_failure();
        queue.fail(ctx);
    }
    
    HealthMonitor::Stats get_health() const {
        return monitor.get_stats();
    }
};
```

### 2. Batch Processing Pattern

```cpp
class BatchProcessor {
private:
    static constexpr size_t BATCH_SIZE = 100;
    static constexpr auto BATCH_TIMEOUT = std::chrono::milliseconds(500);
    
public:
    void process_batch(ReliableQueue& queue) {
        std::vector<DeliveryContext> batch;
        std::vector<std::string> success_keys;
        std::vector<DeliveryContext> failed_contexts;
        
        auto start_time = std::chrono::steady_clock::now();
        
        // Collect batch
        while (batch.size() < BATCH_SIZE) {
            auto ctx = queue.dequeue();
            if (!ctx.has_value()) {
                // Check timeout
                auto elapsed = std::chrono::steady_clock::now() - start_time;
                if (elapsed > BATCH_TIMEOUT || !batch.empty()) {
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
                continue;
            }
            batch.push_back(*ctx);
        }
        
        if (batch.empty()) return;
        
        // Process batch
        std::cout << "Processing batch of " << batch.size() << " messages" << std::endl;
        
        for (const auto& ctx : batch) {
            if (process_single_message(ctx.message)) {
                success_keys.push_back(ctx.idempotency_key);
            } else {
                failed_contexts.push_back(ctx);
            }
        }
        
        // Batch acknowledge successes
        for (const auto& key : success_keys) {
            queue.acknowledge(key);
        }
        
        // Handle failures
        for (const auto& ctx : failed_contexts) {
            queue.fail(ctx);
        }
        
        std::cout << "Batch complete: " << success_keys.size() << " success, " 
                  << failed_contexts.size() << " failed" << std::endl;
    }
    
private:
    bool process_single_message(const std::string& message) {
        // Your processing logic here
        return true;  // Simulate success
    }
};
```

### 3. Circuit Breaker Pattern

```cpp
class CircuitBreaker {
private:
    enum class State { CLOSED, OPEN, HALF_OPEN };
    
    State state = State::CLOSED;
    std::atomic<size_t> failure_count{0};
    std::atomic<size_t> success_count{0};
    std::chrono::steady_clock::time_point last_failure_time;
    
    static constexpr size_t FAILURE_THRESHOLD = 5;
    static constexpr auto RECOVERY_TIMEOUT = std::chrono::seconds(30);
    static constexpr size_t SUCCESS_THRESHOLD = 3;
    
public:
    bool can_execute() {
        switch (state) {
            case State::CLOSED:
                return true;
            case State::OPEN:
                if (std::chrono::steady_clock::now() - last_failure_time > RECOVERY_TIMEOUT) {
                    state = State::HALF_OPEN;
                    return true;
                }
                return false;
            case State::HALF_OPEN:
                return true;
        }
        return false;
    }
    
    void record_success() {
        failure_count = 0;
        ++success_count;
        
        if (state == State::HALF_OPEN && success_count >= SUCCESS_THRESHOLD) {
            state = State::CLOSED;
            success_count = 0;
        }
    }
    
    void record_failure() {
        success_count = 0;
        ++failure_count;
        last_failure_time = std::chrono::steady_clock::now();
        
        if (failure_count >= FAILURE_THRESHOLD) {
            state = State::OPEN;
        }
    }
    
    State get_state() const { return state; }
};

class ResilientProcessor {
private:
    CircuitBreaker breaker;
    
public:
    bool process_with_circuit_breaker(ReliableQueue& queue) {
        auto ctx = queue.dequeue();
        if (!ctx.has_value()) return false;
        
        if (!breaker.can_execute()) {
            std::cout << "Circuit breaker OPEN - failing fast" << std::endl;
            queue.fail(*ctx);
            return false;
        }
        
        try {
            bool success = process_message(ctx->message);
            
            if (success) {
                breaker.record_success();
                queue.acknowledge(ctx->idempotency_key);
            } else {
                breaker.record_failure();
                queue.fail(*ctx);
            }
            
            return success;
        } catch (const std::exception& e) {
            breaker.record_failure();
            queue.fail(*ctx);
            return false;
        }
    }
    
private:
    bool process_message(const std::string& message) {
        // Your processing logic
        return true;
    }
};
```

## 🔧 Configuration Best Practices

### 1. Environment-Specific Settings

```cpp
struct QueueConfig {
    size_t capacity = 1000;
    size_t max_retries = 5;
    std::chrono::milliseconds base_retry_delay{1000};
    bool enable_metrics = false;
    
    static QueueConfig from_environment() {
        QueueConfig config;
        
        if (auto env_capacity = std::getenv("QUEUE_CAPACITY")) {
            config.capacity = std::stoul(env_capacity);
        }
        
        if (auto env_retries = std::getenv("QUEUE_MAX_RETRIES")) {
            config.max_retries = std::stoul(env_retries);
        }
        
        if (auto env_delay = std::getenv("QUEUE_RETRY_DELAY_MS")) {
            config.base_retry_delay = std::chrono::milliseconds(std::stoul(env_delay));
        }
        
        config.enable_metrics = std::getenv("QUEUE_ENABLE_METRICS") != nullptr;
        
        return config;
    }
};

class ConfigurableQueue {
public:
    ConfigurableQueue(const QueueConfig& config) 
        : queue(config.capacity)
        , retry_policy(config.base_retry_delay.count(), config.max_retries)
        , metrics_enabled(config.enable_metrics) {}
        
private:
    ReliableQueue queue;
    RetryPolicy retry_policy;
    bool metrics_enabled;
};
```

### 2. Resource Management

```cpp
class ResourceManagedQueue {
private:
    ReliableQueue queue;
    std::thread worker_thread;
    std::atomic<bool> running{true};
    
public:
    ResourceManagedQueue(size_t capacity) : queue(capacity) {
        worker_thread = std::thread([this]() { this->worker_loop(); });
    }
    
    ~ResourceManagedQueue() {
        shutdown();
    }
    
    // Non-copyable, movable
    ResourceManagedQueue(const ResourceManagedQueue&) = delete;
    ResourceManagedQueue& operator=(const ResourceManagedQueue&) = delete;
    ResourceManagedQueue(ResourceManagedQueue&&) = default;
    ResourceManagedQueue& operator=(ResourceManagedQueue&&) = default;
    
    void shutdown() {
        if (running.exchange(false)) {
            if (worker_thread.joinable()) {
                worker_thread.join();
            }
        }
    }
    
private:
    void worker_loop() {
        while (running) {
            if (auto ctx = queue.dequeue()) {
                // Process message
            } else {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
        }
    }
};
```

## 📊 Performance Optimization

### 1. Memory Pool for Messages

```cpp
template<size_t PoolSize = 1000>
class PooledQueue {
private:
    struct MessageSlot {
        std::string message;
        std::string key;
        bool in_use = false;
    };
    
    std::array<MessageSlot, PoolSize> message_pool;
    std::queue<size_t> available_slots;
    ReliableQueue queue;
    std::mutex pool_mutex;
    
public:
    PooledQueue(size_t capacity) : queue(capacity) {
        // Initialize available slots
        for (size_t i = 0; i < PoolSize; ++i) {
            available_slots.push(i);
        }
    }
    
    bool enqueue(const std::string& msg, const std::string& key) {
        std::lock_guard<std::mutex> lock(pool_mutex);
        
        if (available_slots.empty()) {
            return false;  // Pool exhausted
        }
        
        size_t slot_id = available_slots.front();
        available_slots.pop();
        
        message_pool[slot_id].message = msg;
        message_pool[slot_id].key = key;
        message_pool[slot_id].in_use = true;
        
        // Use slot_id as the queue message
        return queue.enqueue(std::to_string(slot_id), key + "_slot_" + std::to_string(slot_id));
    }
    
    std::optional<std::pair<std::string, std::string>> dequeue() {
        auto ctx = queue.dequeue();
        if (!ctx.has_value()) return std::nullopt;
        
        size_t slot_id = std::stoul(ctx->message);
        
        std::lock_guard<std::mutex> lock(pool_mutex);
        auto& slot = message_pool[slot_id];
        
        if (!slot.in_use) {
            return std::nullopt;  // Slot already released
        }
        
        std::pair<std::string, std::string> result{slot.message, slot.key};
        
        // Release slot
        slot.in_use = false;
        available_slots.push(slot_id);
        
        return result;
    }
};
```

### 2. Lock-Free Alternative (Advanced)

```cpp
// For high-performance scenarios, consider lock-free alternatives
#include <atomic>

template<size_t Capacity>
class LockFreeRingBuffer {
private:
    struct alignas(64) Slot {  // Cache line aligned
        std::atomic<std::string*> message{nullptr};
        std::atomic<bool> ready{false};
    };
    
    std::array<Slot, Capacity> buffer;
    alignas(64) std::atomic<size_t> head{0};
    alignas(64) std::atomic<size_t> tail{0};
    
public:
    bool try_enqueue(std::unique_ptr<std::string> msg) {
        size_t current_tail = tail.load(std::memory_order_relaxed);
        size_t next_tail = (current_tail + 1) % Capacity;
        
        if (next_tail == head.load(std::memory_order_acquire)) {
            return false;  // Queue full
        }
        
        buffer[current_tail].message.store(msg.release(), std::memory_order_release);
        tail.store(next_tail, std::memory_order_release);
        return true;
    }
    
    std::unique_ptr<std::string> try_dequeue() {
        size_t current_head = head.load(std::memory_order_relaxed);
        
        if (current_head == tail.load(std::memory_order_acquire)) {
            return nullptr;  // Queue empty
        }
        
        std::string* msg = buffer[current_head].message.exchange(nullptr, std::memory_order_acquire);
        head.store((current_head + 1) % Capacity, std::memory_order_release);
        
        return std::unique_ptr<std::string>(msg);
    }
};
```

## 🔍 Monitoring and Debugging

### 1. Comprehensive Logging

```cpp
class LoggingQueue {
private:
    ReliableQueue queue;
    
    enum class LogLevel { DEBUG, INFO, WARN, ERROR };
    
    void log(LogLevel level, const std::string& message) {
        auto now = std::chrono::system_clock::now();
        auto time_t = std::chrono::system_clock::to_time_t(now);
        
        std::cout << "[" << std::put_time(std::localtime(&time_t), "%Y-%m-%d %H:%M:%S") << "] "
                  << level_to_string(level) << ": " << message << std::endl;
    }
    
    std::string level_to_string(LogLevel level) {
        switch (level) {
            case LogLevel::DEBUG: return "DEBUG";
            case LogLevel::INFO:  return "INFO ";
            case LogLevel::WARN:  return "WARN ";
            case LogLevel::ERROR: return "ERROR";
        }
        return "UNKNOWN";
    }
    
public:
    LoggingQueue(size_t capacity) : queue(capacity) {
        log(LogLevel::INFO, "Queue initialized with capacity " + std::to_string(capacity));
    }
    
    bool enqueue(const std::string& msg, const std::string& key) {
        bool result = queue.enqueue(msg, key);
        
        if (result) {
            log(LogLevel::DEBUG, "Enqueued message with key: " + key);
        } else {
            log(LogLevel::WARN, "Failed to enqueue message with key: " + key);
        }
        
        return result;
    }
    
    std::optional<DeliveryContext> dequeue() {
        auto result = queue.dequeue();
        
        if (result.has_value()) {
            log(LogLevel::DEBUG, "Dequeued message with key: " + result->idempotency_key);
        } else {
            log(LogLevel::DEBUG, "Queue is empty");
        }
        
        return result;
    }
    
    void fail(const DeliveryContext& ctx) {
        log(LogLevel::WARN, "Message failed, retry count: " + std::to_string(ctx.retry_count) 
                           + ", key: " + ctx.idempotency_key);
        queue.fail(ctx);
    }
};
```

## 🎯 Summary

These best practices will help you build robust, production-ready systems with ReliableQueue++:

1. **Design for idempotency** with meaningful keys
2. **Categorize failures** appropriately (transient vs permanent)
3. **Size queues** based on traffic patterns
4. **Implement monitoring** and health checks
5. **Use circuit breakers** for resilience
6. **Configure appropriately** for your environment
7. **Manage resources** properly (RAII, shutdown procedures)
8. **Optimize performance** when needed
9. **Add comprehensive logging** for debugging

Next: [Architecture Guide](architecture.md) | [API Reference](api-reference.md)
