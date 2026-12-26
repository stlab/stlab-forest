# STLab Forest

## Build and test

The project is a C++20 header-only library built with CMake and Ninja. CPM
fetches `cpp-library` and `stlab-algorithm`; their pins are in
`CMakeLists.txt`. On Windows, run CMake in a Visual Studio developer shell.

Configure, build, and run the test suite:

```shell
cmake --preset=test
cmake --build --preset=test
ctest --preset=test
```

Run one CTest test executable:

```shell
ctest --preset=test -R "^forest_test$" --output-on-failure
```

To select one doctest case on Windows, after building the test preset:

```powershell
.\build\test\forest_test.exe --test-case=test_equal_shape
```

Run the clang-tidy configuration, including its tests:

```shell
cmake --preset=clang-tidy
cmake --build --preset=clang-tidy
ctest --preset=clang-tidy
```

The clang-tidy build treats warnings as errors; enabled checks are in
`.clang-tidy`. CI tests GCC, Clang, macOS, and Windows. Do not add or run
installation or installed-package consumption tests; validate source builds
instead.

## Architecture and invariants

- `stlab::forest<T>` in `include\stlab\forest.hpp` owns an ordered hierarchy.
  Its bidirectional fullorder traversal visits each node at a leading and a
  trailing edge. Preorder, postorder, child, reverse, depth, and filter
  iterators adapt that traversal.
- `include\stlab\forest_algorithms.hpp` builds on fullorder edge events:
  `equal_shape` compares structure, `flatten` and `unflatten` encode and
  reconstruct it, and `transform_forest` inserts projected nodes while
  preserving nesting.
- Erasing one node promotes its children rather than deleting the subtree.
  Range erase deletes nodes whose leading and trailing visits fall in the
  range. Splicing an unknown number of nodes can invalidate cached sizes;
  `size()` recounts when needed. Algorithms must work with invalid caches.
- Forest rewiring uses `stlab::algorithm`'s `unsafe::set_next`; gather needed
  iterators before rewiring because intermediate links can violate traversal
  invariants.

## Repository conventions

- Public forest declarations use the generated
  `STLAB_FOREST_VERSION_NAMESPACE` macros. References to algorithm internals
  use `STLAB_ALGORITHM_VERSION_NAMESPACE`; CMake generates
  `stlab\forest\config.hpp` from `include\stlab\forest\config.hpp.in`.
- `cpp-library` manages shared configuration, including CMake presets and CI
  templates. Regenerate its files through the `init` preset when updating
  templates rather than editing generated files directly.
- Tests use doctest with the shared test main configured by `cpp_library_setup`.
  The Adobe material under `docs\legacy` describes the historical API; use the
  current headers for STLab signatures.
