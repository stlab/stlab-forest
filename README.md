# STLab Forest

`stlab::forest<T>` stores an ordered hierarchy and supports fullorder, preorder,
postorder, and child traversal. Include `<stlab/forest.hpp>` for the container
and `<stlab/forest_algorithms.hpp>` for forest algorithms.

The CMake target is `stlab::forest`. It depends on
`stlab::node-algorithms`. The `0.0.0` dependency version is a placeholder until
the node-algorithms library is released; local builds need a CPM source override.

The [historical Adobe forest documentation](docs/legacy/adobe/README.md)
preserves additional examples and illustrations. It describes the former Adobe
API, not the current STLab signatures.
