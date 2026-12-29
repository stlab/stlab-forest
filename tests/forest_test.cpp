/**************************************************************************************************/

// stdc++
#include <algorithm>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <exception>
#include <iterator>
#include <optional>

// boost
#include <doctest/doctest.h>

// stlab
#include <stlab/algorithm/config.hpp>
#include <stlab/forest.hpp>
#include <stlab/forest_algorithms.hpp>
#include <stlab/iterator/set_next.hpp>
#include <string>
#include <utility>
#include <vector>

/**************************************************************************************************/

using namespace stlab;

/**************************************************************************************************/

namespace incomplete_element_test {

struct payload;
using cursor = forest<payload>::iterator;
using const_cursor = forest<payload>::const_iterator;

void accept(cursor);
void accept(const_cursor);

static_assert(full_order_iterator<cursor>);
static_assert(full_order_iterator<const_cursor>);

} // namespace incomplete_element_test

namespace {

struct copy_error : std::exception {};

struct copy_tracker {
    int live{0};
    int copies_before_throw{-1};
};

struct throwing_value {
    throwing_value(copy_tracker& count, int value) : count(&count), value(value) { ++count.live; }
    throwing_value(const throwing_value& x) : count(x.count), value(x.value) {
        if (count->copies_before_throw > 0) {
            --count->copies_before_throw;
            if (count->copies_before_throw == 0) throw copy_error{};
        }
        ++count->live;
    }
    throwing_value(throwing_value&& x) noexcept : throwing_value(*x.count, x.value) {}
    auto operator=(const throwing_value&) -> throwing_value& = delete;
    auto operator=(throwing_value&&) -> throwing_value& = delete;
    ~throwing_value() { --count->live; }

    copy_tracker* count;
    int value;
};

struct value_without_address {
    int number;
    auto operator&() -> value_without_address* = delete;
    auto operator&() const -> const value_without_address* = delete;
};

template <class Mutable, class Const>
void check_mixed_positions(const forest_range<Mutable>& mut, const forest_range<Const>& cnst) {
    static_assert(std::convertible_to<Mutable, Const>);
    static_assert(!std::constructible_from<Mutable, Const>);
    CHECK((mut.begin() == cnst.begin()));
    CHECK((cnst.begin() == mut.begin()));
    CHECK((mut.begin() != cnst.end()));
    CHECK((cnst.end() != mut.begin()));
}

template <class I>
concept has_child_range = requires(I i) { child_range(i); };

template <class I>
concept can_flatten =
    requires(I i, std::back_insert_iterator<std::vector<std::optional<int>>> out) {
        forests::flatten(i, i, out);
    };

template <class I>
concept can_set_next =
    requires(const I& i) { stlab::STLAB_ALGORITHM_VERSION_NAMESPACE()::unsafe::set_next(i, i); };

using int_forest = forest<int>;
static_assert(full_order_iterator<int_forest::iterator>);
static_assert(full_order_iterator<int_forest::const_iterator>);
static_assert(full_order_iterator<int_forest::reverse_iterator>);
static_assert(full_order_iterator<int_forest::const_reverse_iterator>);
static_assert(full_order_iterator<depth_fullorder_iterator<int_forest::iterator>>);
static_assert(full_order_iterator<depth_fullorder_iterator<int_forest::const_iterator>>);
static_assert(!full_order_iterator<int_forest::child_iterator>);
static_assert(!full_order_iterator<std::vector<int>::iterator>);
static_assert(!has_child_range<int_forest::child_iterator>);
static_assert(!can_flatten<std::vector<int>::iterator>);
static_assert(can_set_next<int_forest::child_iterator>);
static_assert(!can_set_next<child_iterator<int_forest::reverse_iterator>>);

} // namespace

TEST_CASE("failed forest copies destroy partially copied nodes") {
    copy_tracker count;
    {
        forest<throwing_value> source;
        const auto parent = source.insert(source.end(), throwing_value{count, 17});
        source.insert(trailing_of(parent), throwing_value{count, 23});

        SUBCASE("construction") {
            count.copies_before_throw = 2;
            CHECK_THROWS_AS(forest<throwing_value>{source}, copy_error);
            CHECK(count.live == 2);
        }

        SUBCASE("assignment") {
            forest<throwing_value> destination;
            destination.push_back(throwing_value{count, 42});
            count.copies_before_throw = 2;
            CHECK_THROWS_AS(destination = source, copy_error);
            CHECK(count.live == 3);
            CHECK(destination.size() == 1);
            CHECK(destination.begin()->value == 42);
        }
    }
    CHECK(count.live == 0);
}

/**************************************************************************************************/

TEST_CASE("forest adaptor positions compare across constness") {
    forest<int> f;
    const auto root = f.insert(f.end(), 17);
    f.insert(trailing_of(root), 23);
    f.insert(trailing_of(root), 29);
    const auto& cf = f;
    const int omitted = *child_begin(root);
    const auto keep = [omitted](int x) -> bool { return x != omitted; };

    check_mixed_positions(child_range(root), child_range(cf.begin()));
    check_mixed_positions(preorder_range(f), preorder_range(cf));
    check_mixed_positions(postorder_range(f), postorder_range(cf));
    check_mixed_positions(reverse_fullorder_range(f), reverse_fullorder_range(cf));
    check_mixed_positions(depth_range(f), depth_range(cf));
    check_mixed_positions(filter_fullorder_range(f, keep), filter_fullorder_range(cf, keep));

    const auto mutable_depth = std::next(depth_range(f).begin());
    const decltype(depth_range(cf).begin()) const_depth(mutable_depth);
    CHECK(*const_depth == 23);
    CHECK(const_depth.depth() == 1);

    const auto filtered = filter_fullorder_range(f, keep);
    const auto const_filtered = filter_fullorder_range(cf, keep);
    auto mutable_filter = filtered.begin();
    ++mutable_filter;
    CHECK(*mutable_filter == 29);
    decltype(const_filtered.begin()) const_filter(mutable_filter);
    ++const_filter;
    CHECK(const_filter.edge() == forest_edge::trailing);
    CHECK(*const_filter == 29);
    ++const_filter;
    CHECK(*const_filter == 17);
    ++const_filter;
    CHECK(const_filter == const_filtered.end());
}

TEST_CASE("reverse fullorder edge changes preserve the node and forward position") {
    forest<int> f;
    const auto root = f.insert(f.end(), 17);
    f.insert(trailing_of(root), 23);
    const auto& cf = f;
    const auto reversed = reverse_fullorder_range(f);
    const auto leading = reversed.begin();
    const auto trailing = trailing_of(leading);
    const auto last = std::prev(reversed.end());
    CHECK(leading != trailing);
    CHECK(leading.equal_node(trailing));
    CHECK(trailing == last);
    CHECK(trailing.base() == std::next(root));
    const auto const_reversed = reverse_fullorder_range(cf);
    const decltype(const_reversed.begin()) converted(trailing);
    CHECK(converted == std::prev(const_reversed.end()));
}

TEST_CASE("forest iterator arrow does not invoke an overloaded address operator") {
    forest<value_without_address> f;
    const auto root = f.insert(f.end(), value_without_address{17});
    f.insert(trailing_of(root), value_without_address{23});
    const auto& cf = f;
    const auto keep = [](const value_without_address&) -> bool { return true; };

    f.begin()->number = 29;
    CHECK(cf.begin()->number == 29);
    CHECK(child_range(cf.begin()).begin()->number == 23);
    CHECK(preorder_range(cf).begin()->number == 29);
    CHECK(postorder_range(cf).begin()->number == 23);
    CHECK(reverse_fullorder_range(cf).begin()->number == 29);
    CHECK(depth_range(cf).begin()->number == 29);
    CHECK(filter_fullorder_range(cf, keep).begin()->number == 29);
}

TEST_CASE("fullorder edges identify the same node and support both child ranges") {
    forest<int> f;
    const auto root = f.insert(f.end(), 17);
    f.insert(trailing_of(root), 23);
    const auto& cf = f;
    const auto check_node = [](auto leading) -> void {
        const auto trailing = trailing_of(leading);
        CHECK(leading != trailing);
        CHECK(leading.equal_node(trailing));
        CHECK(*leading == *trailing);
        const auto children = child_range(leading);
        REQUIRE(children.begin() != children.end());
        CHECK(*children.begin() == 23);
        CHECK(std::next(children.begin()) == children.end());
    };
    check_node(root);
    check_node(cf.begin());
}

TEST_CASE("read-only forest algorithms accept a filter with a capturing predicate") {
    forest<int> f;
    const auto root = f.insert(f.end(), 17);
    const auto skipped = f.insert(trailing_of(root), 23);
    f.insert(trailing_of(skipped), 41);
    f.insert(trailing_of(root), 29);
    const int omitted = *skipped;
    const auto filtered =
        filter_fullorder_range(f, [omitted](int x) -> bool { return x != omitted; });
    static_assert(!full_order_iterator<decltype(filtered.begin())>);
    static_assert(can_flatten<decltype(filtered.begin())>);

    std::vector<std::optional<int>> flat;
    forests::flatten(filtered.begin(), filtered.end(), std::back_inserter(flat));
    const std::vector<std::optional<int>> expected{17, 29, std::nullopt, std::nullopt};
    CHECK(flat == expected);

    forest<int> transcribed;
    forests::transcribe(filtered, forests::transcriber(transcribed),
                        [](int x) -> int { return x + 1; });
    forest<int> transformed;
    transform_forest(filtered, transformed, [](int x) -> int { return x + 1; });
    std::vector<std::optional<int>> projected;
    forests::flatten(transcribed.begin(), transcribed.end(), std::back_inserter(projected));
    const std::vector<std::optional<int>> expected_projection{18, 30, std::nullopt, std::nullopt};
    CHECK(projected == expected_projection);
    CHECK(transformed == transcribed);
    CHECK(forests::equal_shape(filtered, transformed));
    CHECK_FALSE(forests::equal_shape(filtered, f));
}

/**************************************************************************************************/

TEST_CASE("const forest adaptor iterators dereference their nodes") {
    forest<int> f;
    auto root = f.insert(f.end(), 1);
    f.insert(trailing_of(root), 2);

    const auto child = child_begin(root);
    const auto preorder = preorder_range(f).begin();
    const auto reverse = reverse_fullorder_range(f).begin();
    const auto depth = depth_range(f).begin();
    const auto filtered = filter_fullorder_range(f, [](int) -> bool { return true; }).begin();
    CHECK(*child == 2);
    CHECK(*preorder == 1);
    CHECK(*reverse == 1);
    CHECK(*depth == 1);
    CHECK(*filtered == 1);
}

TEST_CASE("forest ranges compose with other range adaptors") {
    forest<int> f;
    f.push_back(1);
    f.push_back(2);

    auto depth = depth_range(reverse_fullorder_range(f));
    auto first = depth.begin();
    CHECK(*first == 2);
    ++first;
    ++first;
    CHECK(*first == 1);
}

TEST_CASE("empty_forest") {
    forest<int> f;
    REQUIRE(f.empty());
    REQUIRE(f.size() == 0);
    REQUIRE(f.begin() == f.end());
}

/**************************************************************************************************/

TEST_CASE("single_node_forest") {
    forest<int> f;

    auto il = f.insert(f.end(), 42);
    REQUIRE(il.edge() == forest_edge::leading);
    REQUIRE(*il == 42);
    REQUIRE(!f.empty());

    REQUIRE(f.begin() != f.end());
    REQUIRE(f.size() == 1);

    auto it = trailing_of(il);
    REQUIRE(it.edge() == forest_edge::trailing);
    REQUIRE(*it == *il);
}

/**************************************************************************************************/

namespace {

/**************************************************************************************************/

auto big_test_forest() {
    forest<std::string> f;

    auto a_iter = trailing_of(f.insert(f.end(), "A"));

    auto b_iter = trailing_of(f.insert(a_iter, "B"));

    auto c_iter = trailing_of(f.insert(b_iter, "C"));
    auto d_iter = trailing_of(f.insert(b_iter, "D"));
    auto e_iter = f.insert(b_iter, "E");

    f.insert(c_iter, "F");
    f.insert(c_iter, "G");
    f.insert(c_iter, "H");

    f.insert(d_iter, "I");
    f.insert(d_iter, "J");
    f.insert(d_iter, "K");

    REQUIRE(f.size() == 11);

    REQUIRE(has_children(a_iter));
    REQUIRE(has_children(b_iter));
    REQUIRE(has_children(c_iter));
    REQUIRE(has_children(d_iter));
    REQUIRE(!has_children(e_iter));

    return f;
}

/**************************************************************************************************/

namespace detail {

/**************************************************************************************************/

template <typename T>
auto to_string(const T& x) {
    return std::to_string(x);
}

template <>
auto to_string(const std::string& x) {
    return x;
}

template <>
auto to_string(const std::optional<std::string>& x) {
    return x ? to_string(*x) : "?";
}

/**************************************************************************************************/

} // namespace detail

/**************************************************************************************************/

template <typename R>
auto to_string(const R& r) {
    std::string result;
    for (const auto& x : r) {
        result += detail::to_string(x);
    }
    return result;
}

template <typename I>
auto to_string(I first, const I& last) {
    std::string result;
    while (first != last) {
        result += *first++;
    }
    return result;
}

/**************************************************************************************************/

template <typename Iterator>
void test_fullorder_traversal(const Iterator& first,
                              const Iterator& last,
                              const std::string& expected) {
    REQUIRE(to_string(first, last) == expected);
}

/**************************************************************************************************/

template <typename Iterator, forest_edge Edge, typename Forest>
auto test_edge_traversal(Forest& f, const Iterator& fi, const Iterator& li) {
    std::string expected;

    {
        Iterator first{fi};
        const Iterator& last{li};
        while (first != last) {
            if (first.edge() == Edge) expected += *first;
            ++first;
        }
        REQUIRE(expected.size() == f.size());
    }

    {
        edge_iterator<Iterator, Edge> first(fi);
        edge_iterator<Iterator, Edge> last(li);
        std::string result{to_string(first, last)};
        REQUIRE(result == expected);
    }

    return expected;
}

/**************************************************************************************************/

using iterator_t = forest<std::string>::iterator;
using const_iterator_t = forest<std::string>::const_iterator;
using reverse_iterator_t = forest<std::string>::reverse_iterator;
using const_reverse_iterator_t = forest<std::string>::const_reverse_iterator;

/**************************************************************************************************/

} // namespace

/**************************************************************************************************/

TEST_CASE("forward_traversal") {
    auto f{big_test_forest()};
    auto first{std::begin(f)};
    auto last{std::end(f)};

    /*fullorder*/ {
        static const auto expected{"ABCFFGGHHCDIIJJKKDEEBA"};
        test_fullorder_traversal<iterator_t>(first, last, expected);
        test_fullorder_traversal<const_iterator_t>(first, last, expected);

#if 0 // fullorder_range doesn't exist?
        REQUIRE(range_value(fullorder_range(f)) == expected);
#endif
    }

    /*preorder*/ {
        auto a = test_edge_traversal<iterator_t, forest_edge::leading>(f, first, last);
        auto b = test_edge_traversal<const_iterator_t, forest_edge::leading>(f, first, last);
        REQUIRE(a == b);
        REQUIRE(to_string(preorder_range(f)) == a);
    }

    /*postorder*/ {
        auto a = test_edge_traversal<iterator_t, forest_edge::trailing>(f, first, last);
        auto b = test_edge_traversal<const_iterator_t, forest_edge::trailing>(f, first, last);
        REQUIRE(a == b);
        REQUIRE(to_string(postorder_range(f)) == a);
    }
}

/**************************************************************************************************/

TEST_CASE("reverse_traversal") {
    auto f{big_test_forest()};
    auto rfirst{std::rbegin(f)};
    auto rlast{std::rend(f)};

    /*fullorder*/ {
        static const auto expected{"ABEEDKKJJIIDCHHGGFFCBA"};
        test_fullorder_traversal<reverse_iterator_t>(rfirst, rlast, expected);
        test_fullorder_traversal<const_reverse_iterator_t>(rfirst, rlast, expected);
        REQUIRE(to_string(reverse_fullorder_range(f)) == expected);
    }

    /*preorder*/ {
        auto a = test_edge_traversal<reverse_iterator_t, forest_edge::leading>(f, rfirst, rlast);
        auto b =
            test_edge_traversal<const_reverse_iterator_t, forest_edge::leading>(f, rfirst, rlast);
        REQUIRE(a == b);
    }

    /*postorder*/ {
        auto a = test_edge_traversal<reverse_iterator_t, forest_edge::trailing>(f, rfirst, rlast);
        auto b =
            test_edge_traversal<const_reverse_iterator_t, forest_edge::trailing>(f, rfirst, rlast);
        REQUIRE(a == b);
    }
}

/**************************************************************************************************/

template <typename Forest, typename T>
auto find_node(Forest& f, const T& x) {
    return std::find_if(f.begin(), f.end(), [&](const auto& v) -> bool { return v == x; });
}

/**************************************************************************************************/

TEST_CASE("child_traversal") {
    auto f{big_test_forest()};
    auto parent{find_node(f, "B")};
    std::string expected;

    REQUIRE(*parent == "B");

    {
        auto first{child_begin(parent)};
        auto last{child_end(parent)};
        expected = to_string(first, last);
    }

    REQUIRE(to_string(child_range(parent)) == expected);

#if 0
        // I'm not sure reverse_child_iterator ever worked.
        forest<std::string>::reverse_child_iterator first{child_begin(parent)};
        forest<std::string>::reverse_child_iterator last{child_end(parent)};
        std::string result{to_string(first, last)};
        REQUIRE(result == expected);
#endif
}

/**************************************************************************************************/

TEST_CASE("test_find_parent") {
    auto f{big_test_forest()};

    {
        auto child{find_node(f, "B")};
        REQUIRE(*child == "B");
        auto parent{find_parent(child)};
        REQUIRE(*parent == "A");
    }

    {
        auto child{find_node(f, "J")};
        REQUIRE(*child == "J");
        auto parent{find_parent(child)};
        REQUIRE(*parent == "D");
    }
}

/**************************************************************************************************/

TEST_CASE("test_has_children") {
    auto f{big_test_forest()};

    /*pass*/ {
        auto node{find_node(f, "B")};
        REQUIRE(*node == "B");
        REQUIRE(has_children(node));
    }

    /*fail*/ {
        auto node{find_node(f, "J")};
        REQUIRE(*node == "J");
        REQUIRE(!has_children(node));
    }
}

/**************************************************************************************************/

TEST_CASE("erase") {
    auto f{big_test_forest()};

    /*single node*/ {
        auto node{find_node(f, "J")};
        REQUIRE(*node == "J");
        auto erased_result = f.erase(node);
        std::string result{to_string(preorder_range(f))};
        REQUIRE(result == "ABCFGHDIKE");
        REQUIRE(*erased_result == "K");
    }

    /*multiple nodes*/ {
        auto node{find_node(f, "D")};
        REQUIRE(*node == "D");
        auto erased_result = f.erase(leading_of(node), std::next(trailing_of(node)));
        std::string result{to_string(preorder_range(f))};
        REQUIRE(result == "ABCFGHE");
        REQUIRE(*erased_result == "E");
    }
}

/**************************************************************************************************/

TEST_CASE("construction") {
    auto f{big_test_forest()};

    /* copy construction */ {
        auto f2{f};
        REQUIRE(f2 == f);
    }

    /* move construction */ {
        auto f_size{f.size()};
        auto f2 = std::move(f);
        REQUIRE(f.empty()); // NOLINT(bugprone-use-after-move): Verify the moved-from state.
        REQUIRE(f2 != decltype(f){});
        REQUIRE(f2.size() == f_size);
    }
}

/**************************************************************************************************/

TEST_CASE("assignment") {
    auto f{big_test_forest()};

    /* copy assignment */ {
        decltype(f) f2;
        REQUIRE(f2.empty());
        f2 = f;
        REQUIRE(f2 == f);
    }

    /* move assignment */ {
        auto f_size{f.size()};
        decltype(f) f2;
        f2 = std::move(f);
        REQUIRE(f.empty()); // NOLINT(bugprone-use-after-move): Verify the moved-from state.
        REQUIRE(f2 != decltype(f){});
        REQUIRE(f2.size() == f_size);
    }

    /* self-move assignment */ {
        f = big_test_forest();
        auto* pf{&f}; // We use a pointer here to get around a clang error when moving to self.
        auto f_size{f.size()};
        f = std::move(*pf);
        REQUIRE(f.size() == f_size);
    }
}

/**************************************************************************************************/

TEST_CASE("swap") {
    auto f1{big_test_forest()};
    auto f2{f1};
    f2.pop_back();
    f2.pop_front();
    auto f1_sz{f1.size()};
    auto f2_sz{f2.size()};

    REQUIRE(f1_sz != f2_sz);
    REQUIRE(f1 != f2);

    std::swap(f1, f2);

    REQUIRE(f2.size() == f1_sz);
    REQUIRE(f1.size() == f2_sz);

    f1.swap(f2);

    REQUIRE(f1.size() == f1_sz);
    REQUIRE(f2.size() == f2_sz);
}

/**************************************************************************************************/

TEST_CASE("test_equal_shape") {
    auto f1{big_test_forest()};
    auto f2{f1};

    for (auto& x : preorder_range(f2)) {
        x = "X";
    }

    REQUIRE(f1 != f2);
    REQUIRE(forests::equal_shape(f1, f2));
    REQUIRE(to_string(f2) == "XXXXXXXXXXXXXXXXXXXXXX");
}

/**************************************************************************************************/

TEST_CASE("equal_shape compares both ends after an unknown-count splice") {
    forest<int> empty;
    forest<int> one;
    one.push_back(1);
    forest<int> two;
    two.push_back(2);
    forest<int> source;
    source.push_back(3);
    two.splice(two.end(), source, forest<int>::child_iterator(source.begin()),
               forest<int>::child_iterator(source.end()));

    REQUIRE_FALSE(two.size_valid());
    CHECK_FALSE(forests::equal_shape(empty, two));
    CHECK_FALSE(forests::equal_shape(two, empty));
    CHECK_FALSE(forests::equal_shape(one, two));
    CHECK_FALSE(forests::equal_shape(two, one));

    forest<int> matching;
    matching.push_back(4);
    matching.push_back(5);
    CHECK(forests::equal_shape(matching, two));
    CHECK(forests::equal_shape(two, matching));
}

/**************************************************************************************************/

TEST_CASE("test_transcribe_forest") {
    auto f1{big_test_forest()};
    stlab::forest<std::size_t> f2;

    forests::transcribe(f1, forests::transcriber(f2), [](const std::string& x) -> std::size_t {
        assert(!x.empty());
        return static_cast<std::size_t>(x.front());
    });

    REQUIRE(forests::equal_shape(f1, f2));
    REQUIRE(to_string(f2) == "65666770707171727267687373747475756869696665");
}

/**************************************************************************************************/

TEST_CASE("test_flatten") {
    auto f1{big_test_forest()};
    std::vector<std::optional<std::string>> flat;

    forests::flatten(f1.begin(), f1.end(), std::back_inserter(flat));

    REQUIRE(to_string(flat) == "ABCF?G?H??DI?J?K??E???");

    decltype(f1) f2;

    forests::unflatten(flat.begin(), flat.end(), f2);

    REQUIRE(f1 == f2);
}

/**************************************************************************************************/
