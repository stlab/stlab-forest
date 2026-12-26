---
title: "Fullorder Iterators Encode Node Entry and Exit"
entity_type: concept
confidence: 0.75
created: 2026-12-26T02:35:34Z
last_accessed: 2026-12-26T02:35:34Z
last_reinforced: 2026-12-26T02:35:34Z
access_count: 1
sources:
  - "include/stlab/forest.hpp:570-590"
  - "include/stlab/forest.hpp:621-695"
  - "include/stlab/forest.hpp:830-840"
  - "include/stlab/forest.hpp:875-878"
  - "include/stlab/forest.hpp:1218-1287"
relationships:
  - type: applies_to
    target: "Architecture Overview"
tags: ["stlab-forest", "forest", "forest-iterator", "forest-edge", "fullorder", "fullorder-iterator", "entry-exit-traversal", "preorder-iterator", "postorder-iterator", "child-iterator"]
tier: knowledge
source: inferred
---

# Fullorder Iterators Encode Node Entry and Exit

A `stlab::forest<T>` iterator is an edge-position iterator, not a conventional one-position-per-value iterator: each node participates in fullorder at both a leading (entry) edge and a trailing (exit) edge, and dereference yields that node's value at either edge. The threaded node links store neighboring positions for each edge; increment/decrement therefore update both node and edge state. `preorder_iterator` fixes traversal to leading edges and `postorder_iterator` to trailing edges, while `child_begin`/`child_end` project a node's immediate children into a half-open child range. When implementing traversal or algorithms over raw `forest::iterator`, process only the edge events relevant to the operation (for example, do not transform the value twice).

Aliases / also known as: stlab::forest, forest, forest_iterator, forest_edge, fullorder iterator, entry/exit traversal, preorder_iterator, postorder_iterator, child_iterator
