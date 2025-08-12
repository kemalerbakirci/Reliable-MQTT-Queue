# ReliableQueue++ 🚀

A high-performance, header-only C++ library providing reliable message queuing with at-least-once delivery semantics, automatic retry with exponential backoff, deduplication, and dead-letter queue support.

![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)
![Thread Safe](https://img.shields.io/badge/Thread-Safe-green.svg)
![Header Only](https://img.shields.io/badge/Header-Only-orange.svg)

## ✨ Features

- **At-Least-Once Delivery**: Guarantees message delivery with automatic retry mechanisms
- **Idempotency**: Built-in duplicate detection and prevention using configurable keys
- **Exponential Backoff**: Intelligent retry policy with configurable delays and jitter
- **Dead Letter Queue**: Failed messages are moved to DLQ after exceeding retry limits
- **Thread-Safe**: All operations are thread-safe with minimal lock contention
- **Header-Only**: Easy integration with no compilation dependencies
- **High Performance**: Optimized for low-latency, high-throughput scenarios
- **Memory Bounded**: Configurable queue capacity to prevent memory exhaustion

## 🏗️ Architecture

```
┌─────────────────┐    ┌──────────────────┐    ┌─────────────────┐
│  Application    │────│  ReliableQueue   │────│ Message Handler │
└─────────────────┘    └──────────────────┘    └─────────────────┘
                              │
                    ┌─────────┼─────────┐
                    │         │         │
            ┌───────▼──┐ ┌────▼────┐ ┌──▼──────┐
            │Idempotency│ │ Retry   │ │   DLQ   │
            │   Store   │ │ Policy  │ │ Handler │
            └───────────┘ └─────────┘ └─────────┘
```

### Core Components

- **`DeliveryContext`**: Wraps messages with metadata (retry count, timestamp, idempotency key)
- **`RetryPolicy`**: Implements exponential backoff with jitter for failed deliveries
- **`IdempotencyStore`**: Thread-safe duplicate detection using message keys
- **`DeadLetterQueue`**: Stores messages that exceeded retry limits
- **`ReliableQueue`**: Main orchestrator providing the public API

## 🚀 Quick Start

### Basic Usage

```cpp
#include "include/reliable_queue.hpp"

int main() {
    // Create queue with capacity of 1000 messages
    ReliableQueue queue(1000);
    
    // Enqueue messages with unique keys
    queue.enqueue("sensor_data_123", "sensor_1_msg_123");
    queue.enqueue("iot_telemetry_456", "device_2_msg_456");
    
    // Process messages
    while (auto ctx = queue.dequeue()) {
        try {
            // Process your message
            process_message(ctx->message);
            
            // Acknowledge successful processing
            queue.acknowledge(ctx->idempotency_key);
            
        } catch (const std::exception& e) {
            // Mark as failed - will retry or move to DLQ
            queue.fail(*ctx);
        }
    }
    
    return 0;
}
```

### Advanced Configuration

```cpp
#include "include/reliable_queue.hpp"
#include "include/retry_policy.hpp"

int main() {
    ReliableQueue queue(500);  // 500 message capacity
    
    // Custom retry policy: 2000ms base delay, max 3 retries
    RetryPolicy custom_retry(2000, 3);
    
    // Your processing logic here...
    
    return 0;
}
```

## 🔧 Building

### Requirements

- C++17 compatible compiler (GCC 7+, Clang 5+, MSVC 2017+)
- CMake 3.16+

### Build Instructions

```bash
# Clone the repository
git clone https://github.com/your-username/ReliableQueue++.git
cd ReliableQueue++

# Create build directory
mkdir build && cd build

# Configure and build
cmake ..
make

# Run example
./ingest_simulator

# Run tests
make run_tests
```

### Integration

Since this is a header-only library, you can simply:

1. **Copy headers**: Copy the `include/` folder to your project
2. **CMake integration**: Use `add_subdirectory()` or `find_package()`
3. **Direct include**: Add the include path to your compiler

#### CMake Integration

```cmake
# Option 1: Add as subdirectory
add_subdirectory(path/to/ReliableQueue++)
target_link_libraries(your_target ReliableQueue)

# Option 2: Install and find package
find_package(ReliableQueue REQUIRED)
target_link_libraries(your_target ReliableQueue)
```

## 📚 Documentation

For comprehensive documentation, tutorials, and guides:

- **[📖 Documentation Index](docs/index.md)** - Start here for all documentation
- **[🚀 Getting Started](docs/getting-started.md)** - Quick setup and first steps  
- **[🏗️ Architecture Guide](docs/architecture.md)** - Deep dive into system design
- **[🎓 Basic Tutorial](docs/tutorials/basic-tutorial.md)** - Step-by-step tutorial
- **[⚡ Best Practices](docs/best-practices.md)** - Production-ready patterns
- **[❓ FAQ](docs/faq.md)** - Frequently asked questions

## 📚 API Reference

### ReliableQueue

```cpp
class ReliableQueue {
public:
    // Constructor with optional capacity limit
    ReliableQueue(size_t max_size = 100);
    
    // Enqueue message with idempotency key
    bool enqueue(const std::string& message, const std::string& key);
    
    // Dequeue next available message
    std::optional<DeliveryContext> dequeue();
    
    // Acknowledge successful processing
    void acknowledge(const std::string& key);
    
    // Mark message as failed (triggers retry or DLQ)
    void fail(const DeliveryContext& ctx);
    
    // Get all dead letter messages
    std::vector<std::string> get_dead_letters() const;
};
```

### DeliveryContext

```cpp
struct DeliveryContext {
    std::string message;           // The actual message payload
    std::string idempotency_key;   // Unique identifier for deduplication
    int retry_count;               // Current retry attempt (0 = first attempt)
    std::chrono::steady_clock::time_point enqueue_time;  // When message was enqueued
};
```

### RetryPolicy

```cpp
class RetryPolicy {
public:
    RetryPolicy(int base_delay_ms = 1000, int max_attempts = 5);
    
    // Calculate delay for given attempt (with jitter)
    int get_next_delay_ms(int attempt) const;
    
    // Check if retry should be attempted
    bool should_retry(int attempt) const;
};
```

## 🧪 Testing

The project includes comprehensive test suites:

```bash
# Run individual test suites
./test_queue        # Core queue functionality
./test_idempotency  # Duplicate detection
./test_retry        # Retry policy behavior  
./test_dlq          # Dead letter queue

# Run all tests
make run_tests
```

### Test Coverage

- ✅ Basic enqueue/dequeue operations
- ✅ Duplicate message detection
- ✅ Retry mechanisms and backoff
- ✅ Dead letter queue behavior
- ✅ Thread safety and concurrent access
- ✅ Capacity limits and boundary conditions
- ✅ Large-scale operations

## 📊 Performance Characteristics

| Operation | Time Complexity | Thread Safety | Notes |
|-----------|----------------|---------------|-------|
| `enqueue()` | O(1) average | ✅ | Lock-based synchronization |
| `dequeue()` | O(1) | ✅ | Lock-based synchronization |
| `acknowledge()` | O(1) average | ✅ | Hash-based idempotency store |
| `fail()` | O(1) | ✅ | Re-enqueue or DLQ operation |

### Memory Usage

- **Queue Storage**: O(n) where n = number of enqueued messages
- **Idempotency Store**: O(k) where k = number of unique keys processed
- **Dead Letter Queue**: O(d) where d = number of failed messages

## 🎯 Use Cases

### IoT Data Ingestion

```cpp
ReliableQueue iot_queue(10000);

// Sensor data with device-specific keys
iot_queue.enqueue(sensor_json, "device_123_timestamp_456");
```

### Microservices Communication

```cpp
ReliableQueue service_queue(5000);

// API requests with correlation IDs
service_queue.enqueue(api_request, "correlation_id_789");
```

### Event Processing

```cpp
ReliableQueue event_queue(2000);

// Domain events with unique identifiers
event_queue.enqueue(event_payload, "event_user_created_uuid");
```

## 🔒 Thread Safety

All operations are thread-safe and designed for concurrent access:

- **Multiple Producers**: Safe concurrent `enqueue()` operations
- **Multiple Consumers**: Safe concurrent `dequeue()` operations  
- **Mixed Access**: Producers and consumers can operate simultaneously
- **Internal Synchronization**: Uses fine-grained locking for minimal contention

## 🚨 Error Handling

The library uses modern C++ error handling patterns:

```cpp
// Optional-based returns (no exceptions for normal flow)
auto ctx = queue.dequeue();
if (ctx.has_value()) {
    // Process message
}

// Boolean returns for simple operations
if (!queue.enqueue(msg, key)) {
    // Handle capacity or duplicate
}
```

## 🤝 Contributing

1. Fork the repository
2. Create a feature branch (`git checkout -b feature/amazing-feature`)
3. Commit your changes (`git commit -m 'Add amazing feature'`)
4. Push to the branch (`git push origin feature/amazing-feature`)
5. Open a Pull Request

### Development Guidelines

- Follow C++17 standards
- Maintain thread safety
- Add comprehensive tests
- Update documentation
- Ensure header-only design

## 📄 License

This project is licensed under the MIT License - see the [LICENSE](LICENSE) file for details.

## 🙏 Acknowledgments

- Inspired by enterprise message queue systems
- Designed for high-performance IoT and microservices architectures
- Built with modern C++ best practices

---

**Made with ❤️ for reliable distributed systems**