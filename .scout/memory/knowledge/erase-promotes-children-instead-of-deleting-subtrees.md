---
title: "Erase Promotes Children Instead of Deleting Subtrees"
entity_type: observation
confidence: 0.80
created: 2026-12-26T02:35:44Z
last_accessed: 2026-12-26T02:36:10Z
last_reinforced: 2026-12-26T02:36:10Z
access_count: 2
sources:
  - "include/stlab/forest.hpp:954-959"
  - "include/stlab/forest.hpp:1099-1123"
relationships:
  - type: applies_to
    target: "Architecture Overview"
  - type: relates_to
    target: "Fullorder Iterators Encode Node Entry and Exit"
tags: ["forest-erase", "erase", "subtree-erasure", "child-promotion", "forest-iterator", "fullorder", "forest", "stlab-forest-erase", "non-recursive-erase", "subtree-preserving-erase"]
tier: knowledge
source: inferred
---

# Erase Promotes Children Instead of Deleting Subtrees

`forest::erase(position)` removes only the selected node: its former children remain in the forest as siblings immediately after that node's former position; it is not recursive subtree deletion. The implementation captures the four adjacent leading/trailing positions before performing any `unsafe::set_next` relink because the first relink temporarily violates the forest invariant, making edge orientation unsafe to infer by navigating through an affected node. Changes to erase or the relinking primitive must preserve this capture-before-mutate ordering.

Aliases / also known as: stlab::forest::erase, forest::erase, erase, child promotion, non-recursive erase, subtree-preserving erase
