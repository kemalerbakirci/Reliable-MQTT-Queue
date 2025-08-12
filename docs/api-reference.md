# API Reference

Complete API documentation for ReliableQueue++.

## Core Classes

### ReliableQueue

The main queue class that orchestrates reliable message delivery.

```cpp
class ReliableQueue {
public:
    explicit ReliableQueue(size_t max_size = 100);
    
    bool enqueue(const std::string& message, const std::string& key);
    std::optional<DeliveryContext> dequeue();
    void acknowledge(const std::string& key);
    void fail(const DeliveryContext& ctx);
    std::vector<std::string> get_dead_letters() const;
};
```

#### Constructor

```cpp
explicit ReliableQueue(size_t max_size = 100);
```

Creates a new queue with the specified capacity.

**Parameters:**
- `max_size`: Maximum number of messages the queue can hold (default: 100)

**Example:**
```cpp
ReliableQueue queue(1000);  // Queue with capacity for 1000 messages
```

#### enqueue()

```cpp
bool enqueue(const std::string& message, const std::string& key);
```

Adds a message to the queue if the key is unique and capacity allows.

**Parameters:**
- `message`: The message payload to enqueue
- `key`: Unique idempotency key to prevent duplicates

**Returns:**
- `true`: Message successfully enqueued
- `false`: Failed due to duplicate key or capacity limit

**Thread Safety:** ✅ Thread-safe

**Example:**
```cpp
bool success = queue.enqueue("sensor_data", "sensor_123_2023");
if (!success) {
    // Handle duplicate or capacity issue
}
```

#### dequeue()

```cpp
std::optional<DeliveryContext> dequeue();
```

Retrieves the next message from the queue for processing.

**Returns:**
- `DeliveryContext`: Message with metadata if available
- `std::nullopt`: Queue is empty

**Thread Safety:** ✅ Thread-safe

**Example:**
```cpp
if (auto ctx = queue.dequeue()) {
    std::cout << "Processing: " << ctx->message << std::endl;
    // Process message...
}
```

#### acknowledge()

```cpp
void acknowledge(const std::string& key);
```

Marks a message as successfully processed, preventing future duplicates.

**Parameters:**
- `key`: The idempotency key of the processed message

**Thread Safety:** ✅ Thread-safe

**Example:**
```cpp
if (auto ctx = queue.dequeue()) {
    if (process_message(ctx->message)) {
        queue.acknowledge(ctx->idempotency_key);
    }
}
```

#### fail()

```cpp
void fail(const DeliveryContext& ctx);
```

Marks a message as failed, triggering retry logic or dead letter queue placement.

**Parameters:**
- `ctx`: The delivery context of the failed message

**Behavior:**
- If retry count < max retries: Re-enqueues with incremented count
- If retry count ≥ max retries: Moves to dead letter queue

**Thread Safety:** ✅ Thread-safe

**Example:**
```cpp
if (auto ctx = queue.dequeue()) {
    try {
        process_message(ctx->message);
        queue.acknowledge(ctx->idempotency_key);
    } catch (const std::exception& e) {
        queue.fail(*ctx);  // Will retry or move to DLQ
    }
}
```

#### get_dead_letters()

```cpp
std::vector<std::string> get_dead_letters() const;
```

Retrieves all messages that exceeded retry limits.

**Returns:**
- Vector of message strings that couldn't be processed

**Thread Safety:** ✅ Thread-safe

**Example:**
```cpp
auto failed_messages = queue.get_dead_letters();
for (const auto& msg : failed_messages) {
    log_failed_message(msg);
}
```

---

### DeliveryContext

Message wrapper that includes processing metadata.

```cpp
struct DeliveryContext {
    std::string message;
    std::string idempotency_key;
    int retry_count;
    std::chrono::steady_clock::time_point enqueue_time;
    
    DeliveryContext(const std::string& msg, const std::string& key);
};
```

#### Fields

**`message`** (`std::string`)
- The actual message payload
- Immutable during retries

**`idempotency_key`** (`std::string`)  
- Unique identifier for duplicate prevention
- Used for acknowledgment

**`retry_count`** (`int`)
- Number of processing attempts (0 = first attempt)
- Incremented on each failure

**`enqueue_time`** (`std::chrono::steady_clock::time_point`)
- Timestamp when message was first enqueued
- Uses monotonic clock for reliability

#### Constructor

```cpp
DeliveryContext(const std::string& msg, const std::string& key);
```

Creates a new delivery context with retry_count = 0 and current timestamp.

**Example:**
```cpp
// Usually created internally by ReliableQueue
DeliveryContext ctx("my_message", "unique_key_123");
std::cout << "Attempt: " << (ctx.retry_count + 1) << std::endl;
```

---

### RetryPolicy

Configures retry behavior with exponential backoff.

```cpp
class RetryPolicy {
public:
    RetryPolicy(int base_delay_ms = 1000, int max_attempts = 5);
    
    int get_next_delay_ms(int attempt) const;
    bool should_retry(int attempt) const;
};
```

#### Constructor

```cpp
RetryPolicy(int base_delay_ms = 1000, int max_attempts = 5);
```

**Parameters:**
- `base_delay_ms`: Starting delay in milliseconds (default: 1000)
- `max_attempts`: Maximum retry attempts (default: 5)

#### get_next_delay_ms()

```cpp
int get_next_delay_ms(int attempt) const;
```

Calculates delay for the given attempt using exponential backoff with jitter.

**Algorithm:** `delay = base_delay * 2^attempt + random(0, 250ms)`

**Parameters:**
- `attempt`: Current attempt number (0 = first attempt)

**Returns:**
- Delay in milliseconds

**Example:**
```cpp
RetryPolicy policy(500, 3);
int delay1 = policy.get_next_delay_ms(1);  // ~1000ms + jitter
int delay2 = policy.get_next_delay_ms(2);  // ~2000ms + jitter
```

#### should_retry()

```cpp
bool should_retry(int attempt) const;
```

Determines if another retry should be attempted.

**Parameters:**
- `attempt`: Current attempt number

**Returns:**
- `true`: Should retry
- `false`: Max attempts reached

---

### IdempotencyStore

Thread-safe storage for processed message keys.

```cpp
class IdempotencyStore {
public:
    bool is_duplicate(const std::string& key);
    void mark_processed(const std::string& key);
};
```

#### is_duplicate()

```cpp
bool is_duplicate(const std::string& key);
```

Checks if a key has been processed and atomically marks it as processed.

**Parameters:**
- `key`: Message idempotency key

**Returns:**
- `true`: Key already exists (duplicate)
- `false`: New key, now marked as processed

**Thread Safety:** ✅ Thread-safe
**Time Complexity:** O(1) average, O(n) worst case

#### mark_processed()

```cpp
void mark_processed(const std::string& key);
```

Explicitly marks a key as processed.

**Parameters:**
- `key`: Message idempotency key

**Thread Safety:** ✅ Thread-safe

---

### DeadLetterQueue

Thread-safe storage for failed messages.

```cpp
class DeadLetterQueue {
public:
    void add(const std::string& msg);
    std::vector<std::string> get_all() const;
};
```

#### add()

```cpp
void add(const std::string& msg);
```

Adds a failed message to the dead letter queue.

**Parameters:**
- `msg`: Failed message content

**Thread Safety:** ✅ Thread-safe

#### get_all()

```cpp
std::vector<std::string> get_all() const;
```

Retrieves all dead letter messages.

**Returns:**
- Vector of all failed messages

**Thread Safety:** ✅ Thread-safe

---

## Usage Patterns

### Basic Producer-Consumer

```cpp
ReliableQueue queue(1000);

// Producer
queue.enqueue("data", "key_123");

// Consumer
if (auto ctx = queue.dequeue()) {
    if (process(ctx->message)) {
        queue.acknowledge(ctx->idempotency_key);
    } else {
        queue.fail(*ctx);
    }
}
```

### Custom Retry Policy

```cpp
RetryPolicy fast_retry(100, 10);  // 100ms base, 10 attempts

if (auto ctx = queue.dequeue()) {
    try {
        process(ctx->message);
        queue.acknowledge(ctx->idempotency_key);
    } catch (const TransientException& e) {
        if (fast_retry.should_retry(ctx->retry_count)) {
            auto delay = fast_retry.get_next_delay_ms(ctx->retry_count);
            std::this_thread::sleep_for(std::chrono::milliseconds(delay));
            queue.fail(*ctx);
        }
    }
}
```

### Batch Processing

```cpp
std::vector<DeliveryContext> batch;
while (batch.size() < 100 && auto ctx = queue.dequeue()) {
    batch.push_back(*ctx);
}

auto results = process_batch(batch);
for (size_t i = 0; i < batch.size(); ++i) {
    if (results[i].success) {
        queue.acknowledge(batch[i].idempotency_key);
    } else {
        queue.fail(batch[i]);
    }
}
```

## Error Handling

### Return Value Checking

```cpp
// Always check enqueue results
if (!queue.enqueue(message, key)) {
    // Handle duplicate or capacity issue
    if (queue.get_dead_letters().size() > 1000) {
        alert_operators("Queue capacity exceeded");
    }
}

// Always check dequeue results
auto ctx = queue.dequeue();
if (!ctx.has_value()) {
    // Queue is empty, wait or return
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    return;
}
```

### Exception Safety

All ReliableQueue++ operations provide **strong exception guarantee**:
- Operations either succeed completely or have no effect
- No resource leaks on exceptions
- Queue state remains consistent

```cpp
try {
    // These operations are exception-safe
    queue.enqueue(message, key);
    auto ctx = queue.dequeue();
    queue.acknowledge(key);
    queue.fail(*ctx);
} catch (const std::exception& e) {
    // Queue state is still consistent
    // Safe to continue operations
}
```

---

## Performance Characteristics

| Operation | Time Complexity | Space Complexity | Thread Safety |
|-----------|----------------|------------------|---------------|
| `enqueue()` | O(1) average | O(1) | ✅ Mutex |
| `dequeue()` | O(1) | O(1) | ✅ Mutex |
| `acknowledge()` | O(1) average | O(1) | ✅ Mutex |
| `fail()` | O(1) | O(1) | ✅ Mutex |
| `get_dead_letters()` | O(n) | O(n) | ✅ Mutex |

**Memory Usage:**
- Base overhead: ~64 bytes per queue instance
- Per message: ~64 bytes + message size + key size
- Idempotency store: ~32 bytes per unique key

---

Next: [Architecture Guide](architecture.md) | [Best Practices](best-practices.md)
