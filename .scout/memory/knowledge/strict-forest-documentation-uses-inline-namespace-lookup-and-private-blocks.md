---
title: "Strict Forest Documentation Uses Inline Namespace Lookup and Private Blocks"
entity_type: decision
confidence: 0.10
created: 2026-12-29T06:29:57Z
last_accessed: 2026-12-29T06:45:37Z
last_reinforced: 2026-12-29T06:29:57Z
access_count: 2
sources:
  - "include\\stlab\\forest.hpp:70-81"
  - "include\\stlab\\forest.hpp:827-832"
  - "include\\stlab\\forest.hpp:924-927"
  - "CMakeLists.txt:11-24"
tags: ["doxygen", "inline-namespaces", "documentation", "cpp-library"]
tier: knowledge
source: Verified strict documentation repair and public API-index validation
superseded_by: "[[Strict Forest Documentation Publishes Unsafe and Excludes Details]]"
---

# Strict Forest Documentation Uses Inline Namespace Lookup and Private Blocks

Retain version macros at namespace boundaries, but qualify friend declarations and specialization signatures through the enclosing `stlab` namespace. Inline namespace lookup makes `stlab::forest` and `stlab::unsafe::set_next_fn` name the intended versioned declarations without exposing function-like namespace macros to Doxygen's declaration parser. No library-specific namespace aliases are needed.

Wrap implementation namespace blocks (`forest_detail` and Forest's Algorithm `unsafe` specializations) with Doxygen `@cond` / `@endcond`. `EXCLUDE_SYMBOLS` alone hid members but still produced undocumented-namespace warnings. Document public declarations instead of enabling `EXTRACT_ALL` or relaxing warnings. This approach passes the strict docs build with default macro expansion disabled.

Keep `cpp_library_setup` before the Algorithm CPM dependency and rely on automatic dependency mapping. The documentation repair needs no explicit CPM binary directory, dependency include paths, Doxygen overrides, or cpp-library changes.

Evidence: `include\stlab\forest.hpp:70-81`, `include\stlab\forest.hpp:827-832`, `include\stlab\forest.hpp:924-927`, and `CMakeLists.txt:11-24`. MSVC, Clang 23, strict Doxygen, and generated API-index checks passed.
