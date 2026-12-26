#include <doctest/doctest.h>

#include <stlab/forest.hpp>
#include <stlab/forest_algorithms.hpp>

#include <string>
#include <vector>

TEST_CASE("transform_forest preserves shape and insertion position") {
    stlab::forest<int> source;
    auto root = source.insert(source.end(), 1);
    source.insert(stlab::trailing_of(root), 2);
    source.push_back(3);

    stlab::forest<std::string> destination;
    destination.push_back("after");
    stlab::transform_forest(source.begin(), source.end(), destination, destination.begin(),
                            [](int x) -> std::string { return std::to_string(x); });

    auto values = stlab::preorder_range(destination);
    CHECK(std::vector<std::string>(values.begin(), values.end()) ==
          std::vector<std::string>{"1", "2", "3", "after"});
    auto first = destination.begin();
    CHECK(stlab::has_children(first));
    CHECK(*stlab::child_begin(first) == "2");
}

TEST_CASE("transform_forest leaves destination unchanged for an empty source") {
    stlab::forest<int> source;
    stlab::forest<int> destination;
    destination.push_back(42);

    stlab::transform_forest(source.begin(), source.end(), destination,
                            [](int x) -> int { return x; });
    CHECK(destination.size() == 1);
    CHECK(*destination.begin() == 42);
}
