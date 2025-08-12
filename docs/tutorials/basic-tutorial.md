# Basic Tutorial: Building Your First Reliable Message Queue

Welcome to the comprehensive tutorial for ReliableQueue++! In this tutorial, we'll build a complete message processing system step by step.

## 🎯 What We'll Build

By the end of this tutorial, you'll have created:
- A **message producer** that generates sensor data
- A **message consumer** with retry logic
- **Error handling** and dead letter queue management
- A **complete IoT data pipeline**

## 📋 Prerequisites

- Basic C++ knowledge (classes, STL containers)
- C++17 compatible compiler
- 15-20 minutes of your time

## Step 1: Setting Up the Project

First, let's create a new project and include ReliableQueue++:

```bash
mkdir my_message_queue && cd my_message_queue
```

Create `main.cpp`:

```cpp
#include "include/reliable_queue.hpp"
#include <iostream>
#include <thread>
#include <chrono>
#include <random>

// We'll build our application here
int main() {
    std::cout << "🚀 Building our first reliable queue!" << std::endl;
    return 0;
}
```

## Step 2: Understanding the Basics

Let's start with the simplest possible queue operations:

```cpp
#include "include/reliable_queue.hpp"
#include <iostream>

int main() {
    // Create a queue that can hold 10 messages
    ReliableQueue queue(10);
    
    std::cout << "=== Basic Queue Operations ===" << std::endl;
    
    // Enqueue a message with a unique key
    bool success = queue.enqueue("Hello, World!", "message_001");
    std::cout << "Enqueue result: " << (success ? "✅ Success" : "❌ Failed") << std::endl;
    
    // Try to enqueue the same key again (should fail due to duplicate)
    bool duplicate = queue.enqueue("Duplicate message", "message_001");
    std::cout << "Duplicate enqueue: " << (duplicate ? "✅ Success" : "❌ Failed (expected)") << std::endl;
    
    // Dequeue and process the message
    if (auto ctx = queue.dequeue()) {
        std::cout << "📨 Received: " << ctx->message << std::endl;
        std::cout << "🔑 Key: " << ctx->idempotency_key << std::endl;
        std::cout << "🔄 Attempt: " << (ctx->retry_count + 1) << std::endl;
        
        // Acknowledge successful processing
        queue.acknowledge(ctx->idempotency_key);
        std::cout << "✅ Message processed successfully!" << std::endl;
    }
    
    return 0;
}
```

**Run this code:**
```bash
g++ -std=c++17 -I path/to/ReliableQueue++ main.cpp -o tutorial
./tutorial
```

**Expected output:**
```
=== Basic Queue Operations ===
Enqueue result: ✅ Success
Duplicate enqueue: ❌ Failed (expected)
📨 Received: Hello, World!
🔑 Key: message_001
🔄 Attempt: 1
✅ Message processed successfully!
```

### 🔍 What Just Happened?

1. **Queue Creation**: `ReliableQueue queue(10)` creates a bounded queue
2. **Idempotency**: The second enqueue failed because the key was already used
3. **Dequeue**: We retrieved the message wrapped in a `DeliveryContext`
4. **Acknowledgment**: We marked the message as successfully processed

## Step 3: Simulating Real-World Failures

Now let's add failure handling and retries:

```cpp
#include "include/reliable_queue.hpp"
#include <iostream>
#include <random>

class MessageProcessor {
private:
    std::random_device rd;
    std::mt19937 gen{rd()};
    std::uniform_int_distribution<> failure_dist{1, 100};
    
public:
    // Simulates processing that fails 30% of the time
    bool process_message(const std::string& message) {
        std::cout << "🔄 Processing: " << message << std::endl;
        
        // Simulate processing time
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        
        // 30% chance of failure
        bool success = failure_dist(gen) > 30;
        
        if (success) {
            std::cout << "✅ Processing succeeded!" << std::endl;
        } else {
            std::cout << "❌ Processing failed!" << std::endl;
        }
        
        return success;
    }
};

int main() {
    ReliableQueue queue(50);
    MessageProcessor processor;
    
    std::cout << "=== Failure Handling Demo ===" << std::endl;
    
    // Enqueue some test messages
    for (int i = 1; i <= 5; ++i) {
        std::string message = "sensor_data_" + std::to_string(i);
        std::string key = "sensor_" + std::to_string(i);
        queue.enqueue(message, key);
        std::cout << "📨 Enqueued: " << message << std::endl;
    }
    
    std::cout << "\n=== Processing Messages ===" << std::endl;
    
    // Process all messages with retry logic
    int processed_count = 0;
    while (auto ctx = queue.dequeue()) {
        std::cout << "\n🎯 Processing attempt " << (ctx->retry_count + 1) 
                  << " for: " << ctx->message << std::endl;
        
        if (processor.process_message(ctx->message)) {
            // Success - acknowledge the message
            queue.acknowledge(ctx->idempotency_key);
            processed_count++;
        } else {
            // Failure - trigger retry or move to DLQ
            queue.fail(*ctx);
            std::cout << "🔄 Message queued for retry or moved to DLQ" << std::endl;
        }
    }
    
    // Check dead letter queue
    auto dead_letters = queue.get_dead_letters();
    std::cout << "\n=== Results ===" << std::endl;
    std::cout << "✅ Successfully processed: " << processed_count << " messages" << std::endl;
    std::cout << "💀 Dead letter queue: " << dead_letters.size() << " messages" << std::endl;
    
    if (!dead_letters.empty()) {
        std::cout << "Failed messages:" << std::endl;
        for (const auto& msg : dead_letters) {
            std::cout << "  - " << msg << std::endl;
        }
    }
    
    return 0;
}
```

### 🔍 Understanding Retries

When `queue.fail(*ctx)` is called:

1. **Check retry count**: Is it below the maximum (default: 5)?
2. **If yes**: Increment retry count and re-enqueue
3. **If no**: Move message to Dead Letter Queue

The retry policy uses **exponential backoff**:
- Attempt 1: ~100ms delay
- Attempt 2: ~200ms delay  
- Attempt 3: ~400ms delay
- And so on...

## Step 4: Building a Producer-Consumer System

Let's create a realistic multi-threaded system:

```cpp
#include "include/reliable_queue.hpp"
#include <iostream>
#include <thread>
#include <vector>
#include <chrono>
#include <random>
#include <atomic>

class IoTSensorProducer {
private:
    ReliableQueue& queue;
    std::atomic<bool> running{true};
    std::atomic<int> message_counter{0};
    
public:
    IoTSensorProducer(ReliableQueue& q) : queue(q) {}
    
    void start_producing() {
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> sensor_dist(1, 5);
        std::uniform_int_distribution<> value_dist(20, 100);
        
        while (running) {
            int sensor_id = sensor_dist(gen);
            int temperature = value_dist(gen);
            auto timestamp = std::chrono::system_clock::now().time_since_epoch().count();
            
            // Create message
            std::string message = "temperature:" + std::to_string(temperature) + 
                                "C,sensor:" + std::to_string(sensor_id);
            std::string key = "sensor_" + std::to_string(sensor_id) + "_" + std::to_string(timestamp);
            
            if (queue.enqueue(message, key)) {
                int count = ++message_counter;
                std::cout << "📡 [Producer] Sent message " << count << ": " << message << std::endl;
            } else {
                std::cout << "⚠️  [Producer] Failed to enqueue (queue full or duplicate)" << std::endl;
            }
            
            // Send data every 100-500ms
            std::this_thread::sleep_for(std::chrono::milliseconds(100 + value_dist(gen) * 4));
        }
    }
    
    void stop() { running = false; }
    int get_message_count() const { return message_counter; }
};

class IoTDataConsumer {
private:
    ReliableQueue& queue;
    std::atomic<bool> running{true};
    std::atomic<int> processed_counter{0};
    std::atomic<int> failed_counter{0};
    
    std::random_device rd;
    std::mt19937 gen{rd()};
    std::uniform_int_distribution<> failure_dist{1, 100};
    
public:
    IoTDataConsumer(ReliableQueue& q) : queue(q) {}
    
    void start_consuming() {
        while (running) {
            if (auto ctx = queue.dequeue()) {
                std::cout << "🔄 [Consumer] Processing: " << ctx->message 
                          << " (attempt " << (ctx->retry_count + 1) << ")" << std::endl;
                
                // Simulate processing with 20% failure rate
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                
                if (failure_dist(gen) > 20) {  // 80% success rate
                    queue.acknowledge(ctx->idempotency_key);
                    ++processed_counter;
                    std::cout << "✅ [Consumer] Processed successfully" << std::endl;
                } else {
                    queue.fail(*ctx);
                    ++failed_counter;
                    std::cout << "❌ [Consumer] Processing failed, queued for retry" << std::endl;
                }
            } else {
                // No messages available, wait a bit
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
        }
    }
    
    void stop() { running = false; }
    int get_processed_count() const { return processed_counter; }
    int get_failed_count() const { return failed_counter; }
};

int main() {
    std::cout << "🏭 Starting IoT Data Processing Pipeline" << std::endl;
    
    // Create queue with capacity for 100 messages
    ReliableQueue queue(100);
    
    // Create producer and consumer
    IoTSensorProducer producer(queue);
    IoTDataConsumer consumer(queue);
    
    // Start producer and consumer threads
    std::thread producer_thread([&producer]() { producer.start_producing(); });
    std::thread consumer_thread([&consumer]() { consumer.start_consuming(); });
    
    std::cout << "🚀 Pipeline started! Running for 5 seconds..." << std::endl;
    
    // Run for 5 seconds
    std::this_thread::sleep_for(std::chrono::seconds(5));
    
    // Stop the pipeline
    producer.stop();
    consumer.stop();
    
    // Wait for threads to finish
    producer_thread.join();
    consumer_thread.join();
    
    // Print statistics
    std::cout << "\n📊 Pipeline Statistics" << std::endl;
    std::cout << "========================" << std::endl;
    std::cout << "📨 Messages produced: " << producer.get_message_count() << std::endl;
    std::cout << "✅ Messages processed: " << consumer.get_processed_count() << std::endl;
    std::cout << "❌ Processing failures: " << consumer.get_failed_count() << std::endl;
    
    auto dead_letters = queue.get_dead_letters();
    std::cout << "💀 Dead letter queue: " << dead_letters.size() << " messages" << std::endl;
    
    if (!dead_letters.empty()) {
        std::cout << "\nMessages that couldn't be processed:" << std::endl;
        for (const auto& msg : dead_letters) {
            std::cout << "  - " << msg << std::endl;
        }
    }
    
    std::cout << "\n🎉 Tutorial completed successfully!" << std::endl;
    return 0;
}
```

## Step 5: Customizing Retry Behavior

Let's create a custom retry policy for temperature-critical messages:

```cpp
#include "include/reliable_queue.hpp"
#include "include/retry_policy.hpp"
#include <iostream>

class TemperatureProcessor {
private:
    ReliableQueue queue;
    RetryPolicy critical_retry{500, 10};  // 500ms base, 10 max retries
    RetryPolicy normal_retry{1000, 3};    // 1s base, 3 max retries
    
public:
    TemperatureProcessor() : queue(100) {}
    
    void process_sensor_data(const std::string& data, const std::string& key) {
        queue.enqueue(data, key);
        
        while (auto ctx = queue.dequeue()) {
            bool is_critical = is_critical_temperature(ctx->message);
            RetryPolicy& policy = is_critical ? critical_retry : normal_retry;
            
            std::cout << "🌡️  Processing " << (is_critical ? "CRITICAL" : "normal") 
                      << " temperature: " << ctx->message << std::endl;
            
            // Simulate processing
            if (simulate_processing()) {
                queue.acknowledge(ctx->idempotency_key);
                std::cout << "✅ Temperature data processed" << std::endl;
            } else {
                if (policy.should_retry(ctx->retry_count)) {
                    auto delay = policy.get_next_delay_ms(ctx->retry_count);
                    std::cout << "🔄 Retrying in " << delay << "ms" << std::endl;
                    queue.fail(*ctx);
                } else {
                    std::cout << "💀 Temperature data moved to DLQ" << std::endl;
                    queue.fail(*ctx);  // Will move to DLQ since max retries exceeded
                }
            }
        }
    }
    
private:
    bool is_critical_temperature(const std::string& data) {
        // Extract temperature from "temperature:XXC,sensor:Y" format
        size_t pos = data.find("temperature:");
        if (pos != std::string::npos) {
            int temp = std::stoi(data.substr(pos + 12));
            return temp > 80 || temp < 0;  // Critical if > 80°C or < 0°C
        }
        return false;
    }
    
    bool simulate_processing() {
        static int counter = 0;
        return (++counter % 3) != 0;  // Fail every 3rd processing attempt
    }
};

int main() {
    TemperatureProcessor processor;
    
    std::cout << "🌡️  Temperature Monitoring System" << std::endl;
    std::cout << "==================================" << std::endl;
    
    // Simulate various temperature readings
    processor.process_sensor_data("temperature:25C,sensor:1", "reading_1");
    processor.process_sensor_data("temperature:95C,sensor:2", "reading_2");  // Critical!
    processor.process_sensor_data("temperature:30C,sensor:3", "reading_3");
    processor.process_sensor_data("temperature:-5C,sensor:4", "reading_4");  // Critical!
    
    return 0;
}
```

## 🎯 Key Takeaways

Congratulations! You've learned:

1. **Basic Operations**: Enqueue, dequeue, acknowledge
2. **Duplicate Prevention**: Idempotency keys ensure exactly-once semantics
3. **Error Handling**: Failed messages are automatically retried
4. **Retry Policies**: Exponential backoff prevents system overload
5. **Dead Letter Queues**: Failed messages are preserved for inspection
6. **Thread Safety**: Multiple producers/consumers work safely together
7. **Custom Policies**: Retry behavior can be tailored to your needs

## 🚀 Next Steps

Now that you understand the basics, explore:

- **[Advanced Usage](advanced-usage.md)**: Complex patterns and optimizations
- **[IoT Integration](iot-integration.md)**: Real-world IoT use cases
- **[Performance Tuning](performance-tuning.md)**: Optimize for your workload
- **[Best Practices](../best-practices.md)**: Production-ready patterns

## 💡 Exercise Ideas

Try these challenges to deepen your understanding:

1. **Batch Processing**: Modify the consumer to process multiple messages at once
2. **Priority Queues**: Implement different queues for different message types
3. **Metrics Collection**: Add counters for success/failure rates
4. **Configuration**: Make retry policies configurable via JSON/YAML
5. **Persistence**: Store messages to disk for crash recovery

Happy coding! 🎉
