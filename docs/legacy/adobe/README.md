# Historical Adobe forest documentation

The original [forest reference](forest.dox) and [tutorial](forest_tutorial.dox)
are preserved here with their [illustrations](images/). They describe the
historical `adobe::forest` implementation, not the current STLab API.

For the current implementation, use the declarations in
`<stlab/forest.hpp>` and `<stlab/forest_algorithms.hpp>`. In particular,
`stlab::forest_edge` is a scoped enum rather than the historical integer edge
type. The tutorial's Adobe algorithms and Boost range examples require
adaptation. Links to other Adobe documentation refer to the original project.

The source documentation is from Adobe Source Libraries and is distributed
under the Boost Software License, Version 1.0; see the repository's `LICENSE`.
