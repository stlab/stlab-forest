---
title: "Strict Forest Documentation Publishes Unsafe and Excludes Details"
entity_type: decision
confidence: 0.99
created: 2026-12-29T07:01:19Z
last_accessed: 2026-12-29T07:01:19Z
last_reinforced: 2026-12-29T07:01:19Z
access_count: 1
sources:
  - "include\\stlab\\forest.hpp:70-81"
  - "include\\stlab\\forest.hpp:827-832"
  - "include\\stlab\\forest.hpp:976-998"
  - "include\\stlab\\forest_algorithms.hpp:30-31"
  - "CMakeLists.txt:11-21"
supersedes: "[[Strict Forest Documentation Uses Inline Namespace Lookup and Private Blocks]]"
tags: ["doxygen", "inline-namespaces", "unsafe", "documentation", "cpp-library"]
tier: knowledge
source: Verified strict documentation builds, generated API indexes, and source-build namespace experiments
relationships:
  - type: relates_to
    target: "Strict Forest Documentation Uses Inline Namespace Lookup and Private Blocks"
---

# Strict Forest Documentation Publishes Unsafe and Excludes Details

Exclude only `forest_detail`; `stlab::unsafe` is public and its link customizations must be documented with caller obligations for traversal links, node ownership, and size-cache consistency. The exact cpp-library setting `DOCS_EXCLUDE_SYMBOLS "stlab::forest_detail::*"` hides detail members but leaves an undocumented-namespace warning in the strict docs build. Retain `@cond` / `@endcond` around the detail blocks only; leave both unsafe specializations visible.

Qualify friend declarations through `stlab::forest` and `stlab::unsafe::set_next_fn` rather than function-like namespace macros. The enclosing namespace exposes inline-namespace members without aliases or Doxygen preprocessing overrides.

Do not replace forest_algorithms.hpp's wrapper with `namespace stlab::inline STLAB_FOREST_VERSION_NAMESPACE() {` based only on compiler success or Doxygen's exit status. That C++20 spelling passed MSVC and Clang, and Doxygen exited successfully, but the generated namespace/class indexes lost `forests` and `transcribe_iterator`. The wrapper restores those APIs. Validate extracted API indexes as well as strict build status.

Keep cpp_library_setup before the Algorithm CPM declaration and use the ordinary interface target link; deferred install-interface generator expressions obstruct cpp-library's automatic dependency detection.

Evidence: `include\stlab\forest.hpp:70-81`, `include\stlab\forest.hpp:827-832`, `include\stlab\forest.hpp:976-998`, `include\stlab\forest_algorithms.hpp:30-31`, and `CMakeLists.txt:11-21`. The strict docs build and rendered unsafe contracts passed with only detail blocks hidden.
