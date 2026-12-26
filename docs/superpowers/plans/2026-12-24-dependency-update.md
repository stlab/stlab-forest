# Dependency update Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Fix PR CI dependency resolution and update forest to the requested dependency revisions.

**Architecture:** Pin cpp-library to its 7.3.0 release and pin stlab-algorithm to the exact current `main` commit. Update the renamed target, dependency mapping, and version namespace macro; retain the node-reversal header include and regenerate cpp-library-owned files only when the 7.3.0 templates change them.

**Tech Stack:** CMake, CPM.cmake, C++20, CTest, clang-tidy.

**Spec:** `docs/superpowers/specs/2026-12-24-update-dependencies-design.md`

## Global Constraints

- Pin cpp-library to `7.3.0`.
- Pin `stlab/stlab-algorithm` to its `main` commit `0b3caf8df2d8c4ead076a3bcc3b5179a138d628b`.
- Include `stlab/algorithm/node_reverse.hpp` from `include/stlab/forest.hpp`.
- Use `STLAB_ALGORITHM_VERSION_NAMESPACE` for algorithm namespace references in `include/stlab/forest.hpp`.
- Do not run installation tests or push changes.

## Review Focus

- The algorithm dependency ref must resolve to the pinned commit; `cmake --preset=test` verifies dependency checkout.
- The renamed target and dependency mapping must resolve; CMake configure and build verify both.
- `forest.hpp` must include the header exported by the pinned commit; the test build verifies the include.
- `forest.hpp` must use the renamed algorithm version namespace macro; the test build verifies the namespace references.
- cpp-library-generated files must reflect the 7.3.0 templates without unrelated changes; inspect the `init` preset diff.
- Test and clang-tidy workflows must still pass; run their configure, build, and test presets.

---

### Task 1: Update dependency pins and forest include

**Files:**
- Modify: `CMakeLists.txt`
- Modify: `include/stlab/forest.hpp` (existing unstaged include edit and stale namespace macro references)
- Regenerate only if changed by the cpp-library 7.3.0 `init` preset:
  `CMakePresets.json`, `.github/workflows/ci.yml`, and other cpp-library-owned
  generated files.

**Interfaces:**
- Consumes: `stlab/stlab-algorithm` at `0b3caf8df2d8c4ead076a3bcc3b5179a138d628b`.
- Produces: CMake target `stlab::algorithm`, mapped as `stlab-algorithm 0.0.0`.

- [x] **Step 1: Set exact dependency refs and target mapping**

In `CMakeLists.txt`, set cpp-library to `7.3.0`, use
`CPMAddPackage("gh:stlab/stlab-algorithm#0b3caf8df2d8c4ead076a3bcc3b5179a138d628b")`,
link `stlab::algorithm`, and map that dependency as `stlab-algorithm 0.0.0`.
Use `#` because CPM parses it as `GIT_TAG`; `@` would parse the SHA as a
version and prefix it with `v`.

- [x] **Step 2: Update forest algorithm references**

Ensure `include/stlab/forest.hpp` includes
`<stlab/algorithm/node_reverse.hpp>`. Replace all
`STLAB_NODE_ALGORITHMS_VERSION_NAMESPACE` references with
`STLAB_ALGORITHM_VERSION_NAMESPACE`, including the begin/end macros and
qualified `unsafe` references.

- [x] **Step 3: Regenerate cpp-library-owned files**

Run `cmake --preset=init -B build/verify-init`. Review the diff and retain only
changes generated from cpp-library 7.3.0 templates.

- [x] **Step 4: Verify configure, build, and tests**

Run `cmake --preset=test -B build/verify-test`,
`cmake --build build/verify-test`, and
`ctest --test-dir build/verify-test --output-on-failure`. Expected: configure
and build succeed, and all tests pass.

- [/] **Step 5: Verify clang-tidy**

Run `cmake --preset=clang-tidy -B build/verify-clang-tidy`,
`cmake --build build/verify-clang-tidy`, and
`ctest --test-dir build/verify-clang-tidy --output-on-failure`. Expected:
configure and build succeed, and all tests pass.

- [ ] **Step 6: Review and commit the scoped changes**

Confirm the diff preserves no unrelated changes, then commit the dependency
update, generated template changes, and `forest.hpp` include. Do not push.
