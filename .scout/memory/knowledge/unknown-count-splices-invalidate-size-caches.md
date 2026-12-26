---
title: "Unknown-Count Splices Invalidate Size Caches"
entity_type: observation
confidence: 0.80
created: 2026-12-26T02:36:25Z
last_accessed: 2026-12-26T02:36:25Z
last_reinforced: 2026-12-26T02:36:25Z
access_count: 1
sources:
  - "include/stlab/forest.hpp:901-910"
  - "include/stlab/forest.hpp:1063-1073"
  - "include/stlab/forest.hpp:1128-1131"
  - "include/stlab/forest.hpp:1158-1192"
  - "tests/forest_test.cpp:454-475"
  - "include/stlab/forest_algorithms.hpp:43-59"
relationships:
  - type: applies_to
    target: "Architecture Overview"
  - type: relates_to
    target: "Fullorder Iterators Encode Node Entry and Exit"
tags: ["forest-splice", "splice", "unknown-count-splice", "size-cache-invalidation", "size-valid", "forest-size", "cross-forest-range-splice"]
tier: knowledge
source: inferred
---

# Unknown-Count Splices Invalidate Size Caches

For a cross-forest `splice`, a known nonzero moved-node count updates valid cached sizes; an unknown count (`0`) invalidates both source and destination caches by setting `_size` to zero. The child-range overload without an explicit count forwards `0`, and moving an entire forest can only pass a known count when the source cache is already valid. `size()` then recounts through preorder traversal. This is observable API state (`size_valid()` becomes false), not merely a performance detail; algorithms must not trust cached cardinality after an unknown-count splice. `equal_shape` uses the size fast-fail only when both sizes are valid, then compares the full edge sequence; tests exercise unequal and equal forests with invalid caches in both argument orders.

Aliases / also known as: forest::splice, splice, unknown-count splice, unknown count splice, size_valid, size cache invalidation, cross-forest range splice
