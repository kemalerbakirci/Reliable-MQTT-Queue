#include "../include/idempotency_store.hpp"

// This file is intentionally minimal since IdempotencyStore is header-only.
// Future extensions could include:
// - Persistent storage backends (Redis, SQLite, etc.)
// - TTL-based key expiration
// - Memory-bounded LRU cache
// - Distributed consensus for multi-node deployments