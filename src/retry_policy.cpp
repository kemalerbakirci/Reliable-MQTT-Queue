#include "../include/retry_policy.hpp"

// This file is intentionally minimal since RetryPolicy is header-only for performance.
// Future extensions could include:
// - Configurable backoff strategies (linear, fibonacci, custom)
// - Retry statistics and metrics
// - Circuit breaker patterns
// - Integration with external configuration systems