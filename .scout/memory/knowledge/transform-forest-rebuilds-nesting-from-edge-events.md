---
title: "transform_forest Rebuilds Nesting from Edge Events"
entity_type: observation
confidence: 0.80
created: 2026-12-26T02:36:38Z
last_accessed: 2026-12-26T02:36:38Z
last_reinforced: 2026-12-26T02:36:38Z
access_count: 1
sources:
  - "include/stlab/forest_algorithms.hpp:187-209"
  - "include/stlab/forest_algorithms.hpp:211-239"
  - "tests/transform_forest_test.cpp:9-26"
relationships:
  - type: applies_to
    target: "Architecture Overview"
  - type: relates_to
    target: "Fullorder Iterators Encode Node Entry and Exit"
tags: ["stlab-transform-forest", "transform-forest", "forest-transform", "shape-preserving-projection", "fullorder-structural-copy", "position-taking-transform-forest", "forest-iterator", "forest"]
tier: knowledge
source: inferred
---

# transform_forest Rebuilds Nesting from Edge Events

`transform_forest(first, last, destination, position, projection)` preserves nesting by consuming fullorder edge events with a stack of destination trailing iterators. It seeds the stack with the requested insertion position; each leading edge projects and inserts that node at the current stack position, then pushes the new node's trailing iterator so subsequent descendants insert inside it. Each trailing edge pops one level. Thus projection runs once per node (on leading edges), and the iterator/position overload inserts a shape-preserving subtree at the requested destination position. The focused test checks both the resulting preorder values and the child relation after insertion. The convenience overloads delegate to this implementation.

Aliases / also known as: stlab::transform_forest, transform_forest, forest transform, shape-preserving projection, fullorder structural copy, position-taking transform_forest
