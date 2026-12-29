---
title: "Explicit Prefix Return Types Preserve Incomplete Element Iterators"
entity_type: discovery
confidence: 0.99
created: 2026-12-29T06:29:48Z
last_accessed: 2026-12-29T06:29:48Z
last_reinforced: 2026-12-29T06:29:48Z
access_count: 1
sources:
  - "include\\stlab\\forest.hpp:800-812"
  - "include\\stlab\\forest.hpp:896-908"
  - "tests\\forest_test.cpp:32-40"
relationships:
  - type: applies_to
    target: "Fullorder Iterators Encode Node Entry and Exit"
tags: ["incomplete-types", "iterator-concepts", "msvc", "regression"]
tier: knowledge
source: Verified issue #12 reproduction and source-build regression
---

# Explicit Prefix Return Types Preserve Incomplete Element Iterators

Keep explicit iterator-reference return types on mutable and const fullorder prefix `++` and `--`. Deduced `auto&` requires instantiating their bodies to determine the return type; MSVC's concept checking of forest's constrained reverse-iterator aliases then reaches `node<T>` and its stored value before `T` is complete. This caused issue #12 when merely naming `forest<payload>::iterator` for a forward-declared payload.

The repair changes return-type declarations, not traversal behavior. Preserve the compile-time regression that names both iterator aliases, declares functions accepting them, and checks `full_order_iterator` without completing the payload.

Evidence: `include\stlab\forest.hpp:800-812`, `include\stlab\forest.hpp:896-908`, and `tests\forest_test.cpp:32-40`. The original MSVC failure was reproduced before the repair; MSVC and Clang source builds passed afterward.
