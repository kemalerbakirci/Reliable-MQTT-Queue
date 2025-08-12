# Getting Started with ReliableQueue++

This guide will help you get up and running with ReliableQueue++ quickly.

## Prerequisites

- **C++17** compatible compiler (GCC 7+, Clang 5+, MSVC 2017+)
- **CMake 3.16+** (for building examples and tests)
- **Git** (for cloning the repository)

## Installation

### Option 1: Header-Only Integration

The simplest way to use ReliableQueue++ is as a header-only library:

```bash
# Clone the repository
git clone https://github.com/your-username/ReliableQueue++.git

# Copy headers to your project
cp -r ReliableQueue++/include/ your-project/
```

Then include in your code:

```cpp
#include "include/reliable_queue.hpp"
```

### Option 2: CMake Integration

Add ReliableQueue++ as a subdirectory in your CMakeLists.txt:

```cmake
add_subdirectory(path/to/ReliableQueue++)
target_link_libraries(your_target ReliableQueue)
```

### Option 3: System Installation

```bash
cd ReliableQueue++
mkdir build && cd build
cmake ..
make
sudo make install
```

Then in your CMakeLists.txt:

```cmake
find_package(ReliableQueue REQUIRED)
target_link_libraries(your_target ReliableQueue)
```

## Quick Example

Here's a minimal example to get you started:

```cpp
#include "include/reliable_queue.hpp"
#include <iostream>

int main() {
    // Create a queue with capacity of 100 messages
    ReliableQueue queue(100);
    
    // Enqueue a message with a unique key
    bool success = queue.enqueue("Hello, World!", "msg_001");
    if (!success) {
        std::cout << "Failed to enqueue (duplicate or queue full)" << std::endl;
        return 1;
    }
    
    // Dequeue and process the message
    if (auto ctx = queue.dequeue()) {
        std::cout << "Processing: " << ctx->message << std::endl;
        std::cout << "Attempt: " << (ctx->retry_count + 1) << std::endl;
        
        // Simulate processing success
        queue.acknowledge(ctx->idempotency_key);
        std::cout << "Message processed successfully!" << std::endl;
    }
    
    return 0;
}
```

## Building the Example

```bash
g++ -std=c++17 -I. example.cpp -o example
./example
```

Expected output:
```
Processing: Hello, World!
Attempt: 1
Message processed successfully!
```

## Key Concepts

### 1. **Idempotency Keys**
Every message must have a unique key to prevent duplicates:

```cpp
queue.enqueue("sensor_data", "sensor_123_timestamp_456");
```

### 2. **Delivery Context**
Messages are wrapped in `DeliveryContext` with metadata:

```cpp
struct DeliveryContext {
    std::string message;           // Your payload
    std::string idempotency_key;   // Unique identifier
    int retry_count;               // Current attempt number
    std::chrono::steady_clock::time_point enqueue_time;
};
```

### 3. **Error Handling**
Use `fail()` to trigger retries or move to dead letter queue:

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

## Common Patterns

### Producer-Consumer

```cpp
// Producer thread
void producer(ReliableQueue& queue) {
    for (int i = 0; i < 100; ++i) {
        std::string message = "data_" + std::to_string(i);
        std::string key = "key_" + std::to_string(i);
        queue.enqueue(message, key);
    }
}

// Consumer thread
void consumer(ReliableQueue& queue) {
    while (auto ctx = queue.dequeue()) {
        // Process message...
        queue.acknowledge(ctx->idempotency_key);
    }
}
```

### Retry with Custom Policy

```cpp
#include "include/retry_policy.hpp"

// Custom retry: 500ms base delay, max 3 attempts
RetryPolicy custom_retry(500, 3);

// Use in your error handling logic
if (ctx->retry_count < 3) {
    auto delay = custom_retry.get_next_delay_ms(ctx->retry_count);
    std::this_thread::sleep_for(std::chrono::milliseconds(delay));
    queue.fail(*ctx);
}
```

## Next Steps

- **[Architecture Guide](architecture.md)** - Understand the internal design
- **[Basic Tutorial](tutorials/basic-tutorial.md)** - Complete step-by-step tutorial
- **[API Reference](api-reference.md)** - Full API documentation
- **[Best Practices](best-practices.md)** - Production-ready patterns

## Troubleshooting

### Common Issues

**Q: Messages not being processed**
- Check if `dequeue()` returns `std::nullopt` (empty queue)
- Verify messages were successfully enqueued

**Q: Duplicate messages**
- Ensure idempotency keys are truly unique
- Check for race conditions in key generation

**Q: Build errors**
- Verify C++17 support: `g++ --version`
- Check include paths are correct

### Getting Help

- Check the [FAQ](faq.md)
- Browse [GitHub Issues](https://github.com/your-username/ReliableQueue++/issues)
- Read the [API Reference](api-reference.md)

---

Ready to dive deeper? Continue with the [Basic Tutorial](tutorials/basic-tutorial.md)!
