# STLab Forest

`stlab::forest<T>` stores an ordered hierarchy and supports fullorder, preorder,
postorder, and child traversal. Include `<stlab/forest.hpp>` for the container
and `<stlab/forest_algorithms.hpp>` for forest algorithms.

The CMake target is `stlab::forest`. It depends on `stlab::algorithm`, which
CMake fetches from the released `stlab-algorithm` package.

The [historical Adobe forest documentation](docs/legacy/adobe/README.md)
preserves additional examples and illustrations. It describes the former Adobe
API, not the current STLab signatures.
