/**************************************************************************************************/

#ifndef STLAB_FOREST_ALGORITHMS_HPP
#define STLAB_FOREST_ALGORITHMS_HPP

/*! @file forest_algorithms.hpp
 *  @brief Forest utilities in namespace `stlab::forests` (shape checks, flatten/transcribe, etc.).
 *
 *  @details
 *  Algorithms that operate on @ref stlab_forest "forest" full-order iterators: compare tree shape
 *  without comparing values (`equal_shape`), copy structure with a projection (`transcribe`),
 *  serialize leading nodes to a flat sequence with placeholders for trailing edges (`flatten`),
 *  and rebuild a forest from that representation (`unflatten`).
 */

/**************************************************************************************************/

// stdc++
#include <concepts>
#include <optional>
#include <stack>
#include <type_traits>

// stlab
#include <stlab/forest.hpp>

/**************************************************************************************************/

// The inline version namespace is supplied by the configuration macro.
namespace stlab { // NOLINT(modernize-concat-nested-namespaces)
STLAB_FOREST_VERSION_NAMESPACE_BEGIN()

/// @cond
namespace forest_detail {

/// A cursor that reads edges and advances towards an end position.
template <class I, class S = I>
concept edge_traversal = edge_readable<I> && requires(I& i, const S& end) {
    ++i;
    { i != end } -> std::convertible_to<bool>;
};

/// An edge traversal that also reads element values.
template <class I>
concept edge_input = edge_traversal<I> && requires(I& i) { *i; };

/// A range whose positions can be compared and advanced while reading edges.
template <class R>
concept edge_traversal_range = requires(R& r) {
    requires edge_traversal<std::remove_cvref_t<decltype(r.begin())>,
                            std::remove_cvref_t<decltype(r.end())>>;
};

/// A range of readable edge cursors with the same iterator and end types.
template <class R>
concept edge_input_range = requires(R& r) {
    requires edge_input<std::remove_cvref_t<decltype(r.begin())>>;
    requires std::same_as<std::remove_cvref_t<decltype(r.begin())>,
                          std::remove_cvref_t<decltype(r.end())>>;
};

} // namespace forest_detail

/// @endcond

/// Shape comparison, transcription, and serialization of forest traversals.
namespace forests {

/** @defgroup stlab_forest_algorithms forest_algorithms
 *  @brief Higher-level forest algorithms (`stlab::forests`).
 *
 *  @details
 *  Declarations live in this header; see the `@file` description for an overview of
 *  `equal_shape`, `transcribe`, `flatten`, and `unflatten`.
 *  @{
 */

/**************************************************************************************************/

/// Returns `true` if `x` and `y` have the same full-order edge sequence (values may differ).
///
/// @details
/// ("Congruent" would be a nice name here, but in geometry that also implies reflection.)
/// If both ranges expose valid cached sizes and the sizes differ, returns `false` immediately.
/// Otherwise, time is linear in the edge visits compared.
template <class Forest1, class Forest2>
    requires forest_detail::edge_traversal_range<const Forest1> &&
             forest_detail::edge_traversal_range<const Forest2>
auto equal_shape(const Forest1& x, const Forest2& y) -> bool {
    if constexpr (requires {
                      {
                          x.size_valid() && y.size_valid() && x.size() != y.size()
                      } -> std::convertible_to<bool>;
                  }) {
        if (x.size_valid() && y.size_valid() && x.size() != y.size()) return false;
    }
    auto pos{y.begin()};
    const auto end{y.end()};
    auto first{x.begin()};
    const auto last{x.end()};
    for (; first != last && pos != end; ++first, ++pos) {
        if (stlab::is_leading(first) != stlab::is_leading(pos)) return false;
    }
    return !(first != last || pos != end);
}

/**************************************************************************************************/

/// Output iterator that inserts projected values into a forest (or similar container).
///
/// @details
/// Assignment inserts at the current position; `trailing()` advances past a trailing edge without
/// inserting a node value.
/// Use `transcriber(f)` with `transcribe` or `unflatten` to build a forest.
/// Insertion costs match the container's `insert` operation.
template <class Container>
struct transcribe_iterator {
    /// Identifies this adaptor as an output iterator.
    using iterator_category = std::output_iterator_tag;
    /// No readable element type is supplied.
    using value_type = void;
    /// No iterator-distance type is supplied.
    using difference_type = void;
    /// No element pointer type is supplied.
    using pointer = void;
    /// No element reference type is supplied.
    using reference = void;
    /// The forest-like destination container.
    using container_type = Container;

    /// Borrows `c` and starts inserting at fullorder position `i`.
    transcribe_iterator(Container& c, const typename Container::iterator& i) : _c{&c}, _i{i} {}

    /// Returns this output iterator for assignment.
    constexpr auto operator*() -> auto& { return *this; }
    /// Advances the insertion position by one fullorder step.
    constexpr auto operator++() -> auto& {
        ++_i;
        return *this;
    }
    /// Advances the insertion position and returns the previous position.
    constexpr auto operator++(int) -> auto {
        auto result{*this};
        ++_i;
        return result;
    }

    /// Inserts a copy of `value` and selects the new node's leading edge.
    constexpr auto operator=(const typename Container::value_type& value) -> auto& {
        _i = _c->insert(_i, value);
        return *this;
    }

    /// Inserts `value` by move and selects the new node's leading edge.
    constexpr auto operator=(typename Container::value_type&& value) -> auto& {
        _i = _c->insert(_i, std::move(value));
        return *this;
    }

    /// Selects the current node's trailing edge without inserting a value.
    constexpr auto trailing() { _i.edge() = forest_edge::trailing; }

private:
    Container* _c;
    typename Container::iterator _i;
};

/// Returns a `transcribe_iterator` starting at `c.begin()` for building `c` from a walk.
template <class Container>
auto transcriber(Container& c) {
    return transcribe_iterator<Container>(c, c.begin());
}

/**************************************************************************************************/

/// Walks `[first, last)`; for positions where `pred` is true, assigns `proj(*first)` to `out`,
/// otherwise calls `out.trailing()`.
template <class I, class O, class P, class UP>
auto transcribe(I first, const I& last, O out, P proj, UP pred) {
    for (; first != last; ++first, ++out) {
        if (pred(first)) {
            out = proj(*first);
        } else {
            out.trailing();
        }
    }
    return out;
}

/// Range overload of `transcribe` with explicit leading/trailing predicate `pred`.
template <class R, class O, class P, class UP>
auto transcribe(const R& range, O out, P proj, UP pred) {
    return transcribe(std::cbegin(range), std::cend(range), std::move(out), std::move(proj),
                      std::move(pred));
}

/// Walks `[first, last)` using `is_leading` as the predicate (default transcribe behavior).
template <forest_detail::edge_input I, class O, class P>
auto transcribe(const I& first, const I& last, O out, P proj) {
    return transcribe(first, last, std::move(out), std::move(proj),
                      [](const auto& p) -> auto { return is_leading(p); });
}

/// Range overload of `transcribe` with `is_leading` as the predicate.
template <class R, class O, class P>
    requires forest_detail::edge_input_range<const R>
auto transcribe(const R& range, O out, P proj) {
    return transcribe(std::cbegin(range), std::cend(range), std::move(out), std::move(proj));
}

/**************************************************************************************************/

/// Writes each leading node's value to `out`; writes `std::nullopt` at trailing edges.
///
/// @details
/// The result is a lossless encoding of forest shape plus leading values (see `unflatten`).
template <forest_detail::edge_input I,
          class O> // models OutputIterator
auto flatten(I first, const I& last, O out) {
    for (; first != last; ++first) {
        if (is_leading(first)) {
            *out++ = *first;
        } else {
            *out++ = std::nullopt;
        }
    }
    return out;
}

/**************************************************************************************************/

/// Rebuilds forest `f` from a flattened `std::optional` sequence (inverse of `flatten`).
template <class I, // I models ForwardIterator; I::value_type == std::optional<T>
          class F> // F models Forest
// Preserve the by-value iterator interface and support copy-only iterators.
auto unflatten(I first, I last, F& f) { // NOLINT(performance-unnecessary-value-param)
    return forests::transcribe(
        // NOLINTNEXTLINE(performance-unnecessary-value-param)
        first, last, transcriber(f), [](const auto& x) -> auto { return *x; },
        [](const auto& p) -> auto { return *p; });
}

/**************************************************************************************************/

/** @} */

} // namespace forests

/// Inserts projected values from a fullorder range at `position`, preserving their nesting.
///
/// Time and auxiliary space are linear in the number of input positions.
/// For example, `transform_forest(f.begin(), f.end(), g, g.end(), projection)` appends to `g`.
template <forest_detail::edge_input I, class Forest, class Projection>
void transform_forest(I first,
                      I last,
                      Forest& destination,
                      typename Forest::iterator position,
                      Projection projection) {
    std::stack<typename Forest::iterator> positions;
    positions.push(position);
    while (first != last) {
        if (is_leading(first)) {
            auto inserted = destination.insert(positions.empty() ? position : positions.top(),
                                               projection(*first));
            inserted.edge() = forest_edge::trailing;
            positions.push(inserted);
        } else if (!positions.empty()) {
            positions.pop();
        }
        ++first;
    }
}

/// Appends projected values from a fullorder range, preserving their nesting.
///
/// Time and auxiliary space are linear in the number of input positions.
/// See the position-taking `transform_forest` overload for an example.
template <forest_detail::edge_input I, class Forest, class Projection>
void transform_forest(I first, I last, Forest& destination, Projection projection) {
    transform_forest(first, last, destination, destination.end(), std::move(projection));
}

/// Inserts projected values from a forest at `position`, preserving their nesting.
///
/// Time and auxiliary space are linear in the source forest's size.
/// See the iterator-taking `transform_forest` overload for an example.
template <forest_detail::edge_input_range Source, class Forest, class Projection>
void transform_forest(Source source,
                      Forest& destination,
                      typename Forest::iterator position,
                      Projection projection) {
    transform_forest(source.begin(), source.end(), destination, position, std::move(projection));
}

/// Appends projected values from a forest, preserving their nesting.
///
/// Time and auxiliary space are linear in the source forest's size.
/// See the iterator-taking `transform_forest` overload for an example.
template <forest_detail::edge_input_range Source, class Forest, class Projection>
void transform_forest(Source source, Forest& destination, Projection projection) {
    transform_forest(source.begin(), source.end(), destination, destination.end(),
                     std::move(projection));
}

STLAB_FOREST_VERSION_NAMESPACE_END()
} // namespace stlab

/**************************************************************************************************/

#endif // STLAB_FOREST_ALGORITHMS_HPP

/**************************************************************************************************/
