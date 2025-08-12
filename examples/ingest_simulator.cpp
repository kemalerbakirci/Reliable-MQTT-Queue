#include <iostream>
#include <random>
#include <thread>
#include <chrono>
#include "../include/reliable_queue.hpp"

class IngestSimulator {
public:
    IngestSimulator() : queue(50), gen(rd()) {}

    void simulate_ingestion() {
        std::cout << "=== ReliableQueue++ Ingestion Simulator ===" << std::endl;
        
        // Simulate message ingestion
        for (int i = 1; i <= 10; ++i) {
            std::string message = "IoT_DATA_" + std::to_string(i);
            std::string key = "sensor_" + std::to_string(i % 5); // Some duplicates
            
            bool enqueued = queue.enqueue(message, key);
            std::cout << "📨 Enqueue [" << message << "] with key [" << key << "]: " 
                      << (enqueued ? "✅ SUCCESS" : "❌ DUPLICATE/FULL") << std::endl;
        }
        
        std::cout << "\n=== Processing Messages ===" << std::endl;
        
        // Process messages with simulated failures
        while (auto ctx_opt = queue.dequeue()) {
            auto ctx = *ctx_opt;
            std::cout << "🔄 Processing: " << ctx.message 
                      << " (attempt " << (ctx.retry_count + 1) << ")" << std::endl;
            
            // Simulate processing with 30% failure rate
            if (should_fail()) {
                std::cout << "❌ Processing failed for: " << ctx.message << std::endl;
                queue.fail(ctx);
            } else {
                std::cout << "✅ Processing succeeded for: " << ctx.message << std::endl;
                queue.acknowledge(ctx.idempotency_key);
            }
            
            // Small delay to simulate processing time
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        
        // Check dead letter queue
        auto dead_letters = queue.get_dead_letters();
        if (!dead_letters.empty()) {
            std::cout << "\n💀 Dead Letter Queue (" << dead_letters.size() << " messages):" << std::endl;
            for (const auto& msg : dead_letters) {
                std::cout << "   - " << msg << std::endl;
            }
        } else {
            std::cout << "\n✨ No messages in Dead Letter Queue - All processed successfully!" << std::endl;
        }
    }

private:
    ReliableQueue queue;
    std::random_device rd;
    std::mt19937 gen;
    
    bool should_fail() {
        std::uniform_int_distribution<> dist(1, 100);
        return dist(gen) <= 30; // 30% failure rate
    }
};

int main() {
    try {
        IngestSimulator simulator;
        simulator.simulate_ingestion();
        
        std::cout << "\n🎉 Simulation completed!" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "❌ Error: " << e.what() << std::endl;
        return 1;
    }
}