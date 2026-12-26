# Dependency update design

## Intent

Restore the pull request's CI by replacing the nonexistent algorithm dependency
tag and align the project with the requested cpp-library and algorithm
dependency revisions.

## Goals and constraints

- Pin cpp-library to `7.3.0`.
- Pin `stlab/stlab-algorithm` to its `main` commit
  `0b3caf8df2d8c4ead076a3bcc3b5179a138d628b`.
- Use the renamed dependency target, version namespace macro, and dependency
  mapping.
- Include `stlab/algorithm/node_reverse.hpp` from `include/stlab/forest.hpp`.
- Do not run installation tests or push changes.

## Approaches

- Keep `stlab-node-algorithms@0.0.0`: rejected because that tag does not exist,
  which causes CI configuration to fail.
- Track the dependency's `main` branch: rejected because builds would not be
  reproducible.
- Pin the requested repository to its current `main` commit: selected because
  it is immutable and the repository has no release tags.

## Implementation and verification

Update the dependency declarations and CMake target/mapping in `CMakeLists.txt`.
Run the `init` preset to refresh cpp-library-generated files, retaining only
changes needed for the 7.3.0 templates. Update `forest.hpp` to include the correct node-reversal header and use the
renamed dependency's version namespace macro. Commit those changes with the
dependency update. Verify with the test and clang-tidy configure, build, and
test presets.
