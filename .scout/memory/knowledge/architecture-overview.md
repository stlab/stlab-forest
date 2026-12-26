---
title: "Architecture Overview"
entity_type: project
confidence: 0.75
created: 2026-12-26T02:35:16Z
last_accessed: 2026-12-26T02:37:22Z
last_reinforced: 2026-12-26T02:37:22Z
access_count: 4
sources:
  - "include/stlab/forest.hpp:46-53"
  - "include/stlab/forest.hpp:830-840"
  - "include/stlab/forest_algorithms.hpp:6-14"
  - "include/stlab/forest_algorithms.hpp:187-209"
  - "CMakeLists.txt:11-25"
  - "README.md:7-12"
  - "tests/forest_test.cpp:439-449"
  - "tests/transform_forest_test.cpp:9-26"
relationships:
  - type: relates_to
    target: "transform_forest Rebuilds Nesting from Edge Events"
tags: ["stlab-forest", "forest", "forest-container", "forest-algorithms", "stlab-forests", "ordered-forest", "forest-test", "transform-forest-test", "transform-forest"]
tier: knowledge
source: inferred
---

# Architecture Overview

STLab Forest is a C++ ordered-forest container with a deliberate split between core traversal/mutation and higher-level shape operations. `include/stlab/forest.hpp` owns the threaded node representation, fullorder iterators, traversal adaptors, child ranges, and container mutations; `include/stlab/forest_algorithms.hpp` provides structure-oriented algorithms such as `equal_shape`, `transcribe`, `flatten`, `unflatten`, and `transform_forest` (the latter is declared in the outer forest namespace). CMake exposes the `stlab::forest` target and links `stlab::algorithm`. Core container coverage is in `tests/forest_test.cpp`; projection-and-shape insertion is separately exercised in `tests/transform_forest_test.cpp`. `docs/legacy/adobe/README.md` is explicitly historical and describes former Adobe signatures, so use current headers and tests for the current API. This boundary helps place future changes and find the right regression suite.

Aliases / also known as: stlab-forest, forest, forest container, ordered forest, forest algorithms, stlab::forests, transform_forest
