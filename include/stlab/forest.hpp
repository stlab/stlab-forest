/*
    Copyright 2013 Adobe
    Distributed under the Boost Software License, Version 1.0.
    (See accompanying file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
*/
/**************************************************************************************************/

#ifndef STLAB_FOREST_HPP
#define STLAB_FOREST_HPP

/*! @file forest.hpp
 *  @brief Forest (tree-of-sequences) iterators, ranges, and algorithms.
 *
 *  @details
 *  Models an **ordered forest**: a rooted tree where each node’s children form a sequence. The
 *  primary abstraction is **fullorder** iteration—each node is visited twice, on its *leading* and
 *  *trailing* edge (see `forest_edge`). Preorder, postorder, reverse, depth, and filtered walks are
 *  built from that representation.
 *
 *  The main container is `forest<T>`. **Child** iterators adapt a fullorder iterator to walk only
 *  the immediate children of a node; `child_adaptor` exposes child sequences with sequence-like
 *  `push_front` / `push_back` / `pop_*` on a forest and parent iterator.
 *
 *  Background: [Tree traversal](https://en.wikipedia.org/wiki/Tree_traversal) (Wikipedia).
 */

/**************************************************************************************************/

#include <array>
#include <atomic>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <utility>

#include <stlab/algorithm/node_reverse.hpp>
#include <stlab/forest/config.hpp>
#include <stlab/iterator/set_next.hpp>

/**************************************************************************************************/

/// Forest containers, traversal adaptors, and algorithms.
namespace stlab {
STLAB_FOREST_VERSION_NAMESPACE_BEGIN()

/** @defgroup stlab_forest forest
 *  @brief Forest (tree-of-sequences) iterators, ranges, and algorithms.
 *
 *  @details
 *  Use this module for hierarchical data and algorithms that need **fullorder** iterators
 *  (leading/trailing edges), **child** views, and range helpers (`preorder_range`,
 * `postorder_range`, `depth_range`, `filter_fullorder_range`, etc.). Higher-level shape algorithms
 * live in `forest_algorithms.hpp` (`stlab::forests`).
 *  @{
 */

/**************************************************************************************************/

/// Leading and trailing visits in a fullorder walk of a node (see `forest` iterators).
enum class forest_edge : bool { trailing, leading };

/// The exit position of a node in a fullorder walk.
constexpr auto forest_trailing_edge{forest_edge::trailing};
/// The entry position of a node in a fullorder walk.
constexpr auto forest_leading_edge{forest_edge::leading};

/// @cond
namespace forest_detail {

/// An iterator that exposes its edge without changing position.
template <class I>
concept edge_readable = requires(const I& i) {
    { i.edge() } -> std::convertible_to<forest_edge>;
};

} // namespace forest_detail

/// @endcond

/// A bidirectional iterator whose position identifies a node and its leading or trailing edge.
///
/// Assigning to `edge()` changes the edge of the iterator, not the node, its value, or its links.
/// `equal_node` compares only node identity. Opposite edges compare unequal and, when
/// dereferenceable, refer to the same value.
/// A complete, unfiltered subtree traversal visits leading and trailing edges in nested pairs.
/// Both `forest<T>::iterator` and `forest<T>::const_iterator` model this concept.
/// See `trailing_of` and `child_range` for positioning and traversal.
template <class I>
concept full_order_iterator =
    std::bidirectional_iterator<I> && requires(I& i, const I& a, const I& b) {
        requires std::derived_from<typename std::iterator_traits<I>::iterator_category,
                                   std::bidirectional_iterator_tag>;
        { a.edge() } -> std::same_as<forest_edge>;
        { i.edge() } -> std::same_as<forest_edge&>;
        { a.equal_node(b) } -> std::same_as<bool>;
    };

/**************************************************************************************************/

/// Toggles a `forest_edge` between leading and trailing.
constexpr auto pivot(forest_edge e) { return forest_edge(static_cast<bool>(e) ^ 1U); }

/// Flips the edge on iterator `i` in place.
template <full_order_iterator I>
void pivot(I& i) {
    i.edge() = pivot(i.edge());
}

/// Returns a copy of `i` with its edge toggled (`pivot`).
template <full_order_iterator I>
auto pivot_of(I i) {
    pivot(i);
    return i;
}

/**************************************************************************************************/

/// Positions `i` on the **leading** edge of the same node.
template <full_order_iterator I>
auto leading_of(I i) {
    i.edge() = forest_edge::leading;
    return i;
}

/// Positions `i` on the **trailing** edge of the same node.
template <full_order_iterator I>
auto trailing_of(I i) {
    i.edge() = forest_edge::trailing;
    return i;
}

/**************************************************************************************************/

/// True if `e` is a leading-edge position.
constexpr auto is_leading(forest_edge e) { return e == forest_edge::leading; }

/// True if iterator `i` is on its node’s leading edge.
template <forest_detail::edge_readable I>
auto is_leading(const I& i) {
    return is_leading(static_cast<forest_edge>(i.edge()));
}

/// True if `e` is a trailing-edge position.
constexpr auto is_trailing(forest_edge e) { return e == forest_edge::trailing; }

/// True if iterator `i` is on its node’s trailing edge.
template <forest_detail::edge_readable I>
auto is_trailing(const I& i) {
    return is_trailing(static_cast<forest_edge>(i.edge()));
}

/**************************************************************************************************/

/// Returns the trailing-edge iterator of the parent of the subtree containing `i`.
///
/// @details
/// Walks forward from `i` until a trailing edge is found; cost is proportional to that walk (often
/// related to depth and subtree shape). In the worst case over arbitrary forests this is linear in
/// the size of the subtree being skipped.
///
/// @note Time complexity is linear in the number of fullorder steps along the search path.
template <full_order_iterator I>
auto find_parent(I i) -> I {
    do {
        i = std::next(trailing_of(i));
    } while (i.edge() != forest_edge::trailing);
    return i;
}

/**************************************************************************************************/

/// Returns whether the node at `i` has any immediate children.
template <full_order_iterator I>
auto has_children(const I& i) -> bool {
    return !i.equal_node(std::next(leading_of(i)));
}

/**************************************************************************************************/

/// Iterator over the **child sequence** of a node: adapts a fullorder iterator to visit only
/// immediate children (skipping descendants).
///
/// Use `child_range(parent)` to obtain the child sequence.
template <full_order_iterator I>
struct child_iterator {
    /// The underlying iterator's element type.
    using value_type = typename std::iterator_traits<I>::value_type;
    /// The underlying iterator's distance type.
    using difference_type = typename std::iterator_traits<I>::difference_type;
    /// Reference to the current child's value.
    using reference = typename std::iterator_traits<I>::reference;
    /// Pointer to the current child's value.
    using pointer = typename std::iterator_traits<I>::pointer;
    /// The underlying iterator's traversal category.
    using iterator_category = typename std::iterator_traits<I>::iterator_category;

    /// Creates a singular iterator.
    child_iterator() = default;
    /// Creates a child position from fullorder position `x`.
    explicit child_iterator(I x) : _x(std::move(x)) {}
    /// Converts another child iterator without changing its position.
    template <full_order_iterator U>
        requires std::convertible_to<U, I>
    child_iterator(const child_iterator<U>& u) : _x(u.base()) {}

    /// Returns the underlying fullorder position.
    [[nodiscard]] auto base() const -> I { return _x; }

    /// Returns a reference to the current child's value.
    auto operator*() const -> reference { return dereference(); }
    /// Returns a pointer to the current child's value.
    auto operator->() const -> pointer { return std::addressof(dereference()); }
    /// Advances to the next sibling, skipping the current child's descendants.
    auto operator++() -> auto& {
        increment();
        return *this;
    }
    /// Advances to the next sibling and returns the previous position.
    auto operator++(int) -> child_iterator {
        auto result{*this};
        increment();
        return result;
    }
    /// Retreats to the previous sibling, skipping its descendants.
    auto operator--() -> auto& {
        decrement();
        return *this;
    }
    /// Retreats to the previous sibling and returns the previous position.
    auto operator--(int) -> child_iterator {
        auto result{*this};
        decrement();
        return result;
    }

    /// Returns whether both iterators identify the same fullorder position.
    friend auto operator==(const child_iterator& a, const child_iterator& b) -> bool {
        return a.base() == b.base();
    }
    /// Returns whether the iterators identify different fullorder positions.
    friend auto operator!=(const child_iterator& a, const child_iterator& b) -> bool {
        return !(a == b);
    }

private:
    I _x;

    void increment() {
        pivot(_x);
        ++_x;
    }
    void decrement() {
        --_x;
        pivot(_x);
    }

    [[nodiscard]] auto dereference() const -> reference { return *_x; }
};

/**************************************************************************************************/

/// Advances `x` forward until `x.edge() == edge` (or returns last such position).
template <full_order_iterator I>
auto find_edge(I x, forest_edge edge) -> I {
    while (x.edge() != edge)
        ++x;
    return x;
}

/// Advances `x` backward until `x.edge() == edge`.
template <full_order_iterator I>
auto find_edge_reverse(I x, forest_edge edge) -> I {
    while (x.edge() != edge)
        --x;
    return x;
}

/**************************************************************************************************/

/// Fullorder iterator restricted to a single edge kind: visits only **leading** or **trailing**
/// positions (e.g. preorder vs. postorder when `Edge` is fixed).
///
/// Use `preorder_range(f)` or `postorder_range(f)` to select a traversal.
/// Advancing or retreating takes time linear in the fullorder positions skipped.
template <full_order_iterator I, forest_edge Edge>
struct edge_iterator {
    /// The underlying iterator's element type.
    using value_type = typename std::iterator_traits<I>::value_type;
    /// The underlying iterator's distance type.
    using difference_type = typename std::iterator_traits<I>::difference_type;
    /// Reference to the current node's value.
    using reference = typename std::iterator_traits<I>::reference;
    /// Pointer to the current node's value.
    using pointer = typename std::iterator_traits<I>::pointer;
    /// The underlying iterator's traversal category.
    using iterator_category = typename std::iterator_traits<I>::iterator_category;

    /// Creates a singular iterator.
    edge_iterator() = default;
    /// Finds the first position at or after `x` whose edge is `Edge`.
    ///
    /// Such a position must be reachable. Time is linear in the positions examined.
    explicit edge_iterator(const I& x) : _x(find_edge(x, Edge)) {}
    /// Converts another iterator without changing its position or selected edge.
    template <full_order_iterator U>
        requires std::convertible_to<U, I>
    edge_iterator(const edge_iterator<U, Edge>& u) : _x(u.base()) {}

    /// Returns the underlying fullorder position.
    [[nodiscard]] auto base() const -> I { return _x; }

    /// Returns a reference to the current node's value.
    auto operator*() const -> reference { return dereference(); }
    /// Returns a pointer to the current node's value.
    auto operator->() const -> pointer { return std::addressof(dereference()); }
    /// Advances to the next position with edge `Edge`.
    auto operator++() -> auto& {
        increment();
        return *this;
    }
    /// Advances to the next selected edge and returns the previous position.
    auto operator++(int) -> edge_iterator {
        auto result{*this};
        increment();
        return result;
    }
    /// Retreats to the previous position with edge `Edge`.
    auto operator--() -> auto& {
        decrement();
        return *this;
    }
    /// Retreats to the previous selected edge and returns the previous position.
    auto operator--(int) -> edge_iterator {
        auto result{*this};
        decrement();
        return result;
    }

    /// Returns whether both iterators identify the same fullorder position.
    friend auto operator==(const edge_iterator& a, const edge_iterator& b) -> bool {
        return a.base() == b.base();
    }
    /// Returns whether the iterators identify different fullorder positions.
    friend auto operator!=(const edge_iterator& a, const edge_iterator& b) -> bool {
        return !(a == b);
    }

private:
    I _x;

    void increment() { _x = find_edge(std::next(_x), Edge); }

    void decrement() { _x = find_edge_reverse(std::prev(_x), Edge); }

    [[nodiscard]] auto dereference() const -> reference { return *_x; }
};

/**************************************************************************************************/

/// Fullorder iterator that **visits** only positions whose values satisfy predicate `P` (skipping
/// others by advancing through the underlying fullorder sequence).
///
/// If `P` cannot be default constructed or assigned, this type does not model
/// `full_order_iterator`.
/// Rejected leading positions skip their subtrees; use `filter_fullorder_range(f, p)`.
/// Searching takes time linear in the positions examined, plus predicate evaluation costs.
template <full_order_iterator I, class P> // P models UnaryPredicate of value_type(I)
struct filter_fullorder_iterator {
    /// The underlying iterator's element type.
    using value_type = typename std::iterator_traits<I>::value_type;
    /// The underlying iterator's distance type.
    using difference_type = typename std::iterator_traits<I>::difference_type;
    /// Reference to the current retained node's value.
    using reference = typename std::iterator_traits<I>::reference;
    /// Pointer to the current retained node's value.
    using pointer = typename std::iterator_traits<I>::pointer;
    /// The underlying iterator's traversal category.
    using iterator_category = typename std::iterator_traits<I>::iterator_category;

    /// Creates a singular iterator with a default-constructed predicate.
    filter_fullorder_iterator() = default;

    /// Finds the first retained position in fullorder range `[f, l)` using `p`.
    filter_fullorder_iterator(I f, I l, P p) :
        _x(skip_forward(f, l, p)), _inside(true), _first(f), _last(l), _predicate(p) {}

    /// Finds the first retained position in `[f, l)` using a default-constructed predicate.
    filter_fullorder_iterator(I f, I l) :
        _x(skip_forward(f, l, P())), _inside(true), _first(f), _last(l) {}

    /// Converts another filtered iterator, preserving its bounds and predicate.
    template <full_order_iterator U>
        requires std::convertible_to<const U&, I>
    filter_fullorder_iterator(const filter_fullorder_iterator<U, P>& x) :
        _x(x._x), _inside(x._inside), _first(x._first), _last(x._last), _predicate(x._predicate) {}

    /// Returns a copy of the predicate.
    [[nodiscard]] auto predicate() const -> P { return _predicate; }

    /// Returns the current fullorder edge.
    [[nodiscard]] auto edge() const -> forest_edge { return this->base().edge(); }
    /// Returns the edge of the underlying position by reference.
    auto edge() -> forest_edge& { return this->base_reference().edge(); }

    /// Returns whether both positions identify the same node, ignoring their edges.
    [[nodiscard]] auto equal_node(const filter_fullorder_iterator& y) const -> bool {
        return this->base().equal_node(y.base());
    }

    /// Returns the underlying fullorder position.
    [[nodiscard]] auto base() const -> I { return _x; }
    /// Returns the underlying position by reference.
    auto base_reference() -> I& { return _x; }

    /// Returns a reference to the current retained node's value.
    auto operator*() const -> reference { return dereference(); }
    /// Returns a pointer to the current retained node's value.
    auto operator->() const -> pointer { return std::addressof(dereference()); }
    /// Advances to the next retained fullorder position.
    auto operator++() -> auto& {
        increment();
        return *this;
    }
    /// Advances to the next retained position and returns the previous position.
    auto operator++(int) -> filter_fullorder_iterator {
        auto result{*this};
        increment();
        return result;
    }
    /// Retreats to the previous retained fullorder position.
    auto operator--() -> auto& {
        decrement();
        return *this;
    }
    /// Retreats to the previous retained position and returns the previous position.
    auto operator--(int) -> filter_fullorder_iterator {
        auto result{*this};
        decrement();
        return result;
    }

    /// Returns whether both iterators identify the same fullorder position.
    friend auto operator==(const filter_fullorder_iterator& a, const filter_fullorder_iterator& b)
        -> bool {
        return a.base() == b.base();
    }
    /// Returns whether the iterators identify different fullorder positions.
    friend auto operator!=(const filter_fullorder_iterator& a, const filter_fullorder_iterator& b)
        -> bool {
        return !(a == b);
    }

private:
    template <full_order_iterator, class>
    friend struct filter_fullorder_iterator;

    I _x;
    bool _inside{false};
    I _first;
    I _last;
    P _predicate;

    void increment() {
        I i = this->base();

        if (i == _last) _inside = false;
        ++i;
        if (i == _first) _inside = true;
        if (_inside) i = skip_forward(i, _last, _predicate);
        this->base_reference() = i;
    }

    static auto skip_forward(I f, I l, P p) -> I
    // Precondition: l is on a leading edge
    {
        while ((f.edge() == forest_edge::leading) && (f != l) && !p(*f)) {
            f.edge() = forest_edge::trailing;
            ++f;
        }
        return f;
    }

    static auto skip_backward(I f, I l, P p) -> I
    // Precondition: f is on a trailing edge
    {
        while ((l.edge() == forest_edge::trailing) && (f != l) && !p(*l)) {
            l.edge() = forest_edge::leading;
            --l;
        }
        return l;
    }

    void decrement() {
        I i = this->base();

        if (i == _first) _inside = false;
        --i;
        if (i == _last) _inside = true;
        if (_inside) i = skip_backward(_first, i, _predicate);
        this->base_reference() = i;
    }

    [[nodiscard]] auto dereference() const -> reference { return *_x; }
};

/**************************************************************************************************/

/// Reverses the direction of a fullorder walk while preserving edge semantics (bidirectional).
///
/// Use `reverse_fullorder_range(f)` to traverse a forest backwards.
template <full_order_iterator I>
struct reverse_fullorder_iterator {
    /// The underlying fullorder iterator type.
    using iterator_type = I;

    /// The underlying iterator's element type.
    using value_type = typename std::iterator_traits<I>::value_type;
    /// The underlying iterator's distance type.
    using difference_type = typename std::iterator_traits<I>::difference_type;
    /// Reference to the current node's value.
    using reference = typename std::iterator_traits<I>::reference;
    /// Pointer to the current node's value.
    using pointer = typename std::iterator_traits<I>::pointer;
    /// The underlying iterator's traversal category.
    using iterator_category = typename std::iterator_traits<I>::iterator_category;

    /// Creates a singular iterator.
    reverse_fullorder_iterator() : _edge(forest_edge::trailing) {}
    /// Creates the reverse position immediately before forward position `x`.
    explicit reverse_fullorder_iterator(I x) : _base(--x), _edge(pivot(_base.edge())) {}
    /// Converts another reverse iterator without changing its node or reverse edge.
    template <full_order_iterator U>
        requires std::convertible_to<const U&, I>
    reverse_fullorder_iterator(const reverse_fullorder_iterator<U>& x) :
        _base(x._base), _edge(x._edge) {}

    /// Returns the forward position immediately after the represented position.
    [[nodiscard]] auto base() const -> iterator_type {
        auto x = _base;
        // The writable reverse edge can differ from the stored forward edge.
        x.edge() = pivot(_edge);
        ++x;
        return x;
    }

    /// Returns the edge in the reverse traversal.
    [[nodiscard]] auto edge() const -> forest_edge { return _edge; }
    /// Returns the reverse edge by reference without changing the node.
    auto edge() -> forest_edge& { return _edge; }

    /// Returns whether both positions identify the same node, ignoring their edges.
    [[nodiscard]] auto equal_node(const reverse_fullorder_iterator& y) const -> bool {
        return _base.equal_node(y._base);
    }

    /// Returns a reference to the current node's value.
    auto operator*() const -> reference { return dereference(); }
    /// Returns a pointer to the current node's value.
    auto operator->() const -> pointer { return std::addressof(dereference()); }
    /// Advances one position in the reverse fullorder traversal.
    auto operator++() -> auto& {
        increment();
        return *this;
    }
    /// Advances in reverse fullorder and returns the previous position.
    auto operator++(int) -> reverse_fullorder_iterator {
        auto result{*this};
        increment();
        return result;
    }
    /// Retreats one position in the reverse fullorder traversal.
    auto operator--() -> auto& {
        decrement();
        return *this;
    }
    /// Retreats in reverse fullorder and returns the previous position.
    auto operator--(int) -> reverse_fullorder_iterator {
        auto result{*this};
        decrement();
        return result;
    }

    /// Returns whether both iterators identify the same node and reverse edge.
    friend auto operator==(const reverse_fullorder_iterator& a, const reverse_fullorder_iterator& b)
        -> bool {
        return a.equal(b);
    }
    /// Returns whether the iterators differ in node or reverse edge.
    friend auto operator!=(const reverse_fullorder_iterator& a, const reverse_fullorder_iterator& b)
        -> bool {
        return !(a == b);
    }

private:
    template <full_order_iterator>
    friend struct reverse_fullorder_iterator;

    I _base;
    forest_edge _edge;

    void increment() {
        _base.edge() = pivot(_edge);
        --_base;
        _edge = pivot(_base.edge());
    }
    void decrement() {
        _base.edge() = pivot(_edge);
        ++_base;
        _edge = pivot(_base.edge());
    }
    [[nodiscard]] auto dereference() const -> reference { return *_base; }

    [[nodiscard]] auto equal(const reverse_fullorder_iterator& y) const -> bool {
        return (_edge == y._edge) && equal_node(y);
    }
};

/**************************************************************************************************/

/// Fullorder iterator that tracks **depth** in the tree as it advances or retreats.
///
/// Use `depth_range(f)` to start a traversal at depth zero.
/// Forward steps between leading edges increase depth; between trailing edges they decrease it.
/// Backward steps reverse these updates.
template <full_order_iterator I>
struct depth_fullorder_iterator {
    /// The underlying iterator's element type.
    using value_type = typename std::iterator_traits<I>::value_type;
    /// The type used for distances and depth.
    using difference_type = typename std::iterator_traits<I>::difference_type;
    /// Reference to the current node's value.
    using reference = typename std::iterator_traits<I>::reference;
    /// Pointer to the current node's value.
    using pointer = typename std::iterator_traits<I>::pointer;
    /// The underlying iterator's traversal category.
    using iterator_category = typename std::iterator_traits<I>::iterator_category;

    /// Creates a singular iterator with initial depth `d`.
    depth_fullorder_iterator(difference_type d = 0) : _depth(d) {}
    /// Creates position `x` with initial depth `d`.
    // Keep copy-only iterator types usable.
    // NOLINTNEXTLINE(performance-unnecessary-value-param,modernize-pass-by-value)
    explicit depth_fullorder_iterator(I x, difference_type d = 0) : _x(x), _depth(d) {}
    /// Converts another depth iterator without changing its position or depth.
    template <full_order_iterator U>
        requires std::convertible_to<U, I>
    depth_fullorder_iterator(const depth_fullorder_iterator<U>& x) :
        _x(x.base()), _depth(x.depth()) {}

    /// Returns the tracked depth, starting at the value supplied at construction.
    [[nodiscard]] auto depth() const -> difference_type { return _depth; }
    /// Returns the underlying position's edge.
    [[nodiscard]] auto edge() const -> forest_edge { return this->base().edge(); }
    /// Returns the underlying edge by reference without updating depth.
    auto edge() -> forest_edge& { return _x.edge(); }
    /// Returns whether both positions identify the same node, ignoring their edges and depths.
    [[nodiscard]] auto equal_node(depth_fullorder_iterator const& y) const -> bool {
        return this->base().equal_node(y.base());
    }

    /// Returns the underlying fullorder position.
    [[nodiscard]] auto base() const -> I { return _x; }

    /// Returns a reference to the current node's value.
    auto operator*() const -> reference { return dereference(); }
    /// Returns a pointer to the current node's value.
    auto operator->() const -> pointer { return std::addressof(dereference()); }
    /// Advances one fullorder position and updates depth.
    auto operator++() -> auto& {
        increment();
        return *this;
    }
    /// Advances, updates depth, and returns the previous position and depth.
    auto operator++(int) -> depth_fullorder_iterator {
        auto result{*this};
        increment();
        return result;
    }
    /// Retreats one fullorder position and updates depth.
    auto operator--() -> auto& {
        decrement();
        return *this;
    }
    /// Retreats, updates depth, and returns the previous position and depth.
    auto operator--(int) -> depth_fullorder_iterator {
        auto result{*this};
        decrement();
        return result;
    }

    /// Returns whether both iterators identify the same fullorder position, ignoring depth.
    friend auto operator==(const depth_fullorder_iterator& a, const depth_fullorder_iterator& b)
        -> bool {
        return a.base() == b.base();
    }
    /// Returns whether the iterators identify different fullorder positions, ignoring depth.
    friend auto operator!=(const depth_fullorder_iterator& a, const depth_fullorder_iterator& b)
        -> bool {
        return !(a == b);
    }

private:
    I _x;
    difference_type _depth;

    void increment() {
        forest_edge old_edge(edge());
        ++_x;
        if (old_edge == edge())
            _depth += difference_type(static_cast<std::size_t>(old_edge) << 1U) - 1;
    }

    void decrement() {
        forest_edge old_edge(edge());
        --_x;
        if (old_edge == edge())
            _depth -= difference_type(static_cast<std::size_t>(old_edge) << 1U) - 1;
    }

    [[nodiscard]] auto dereference() const -> reference { return *_x; }
};

/**************************************************************************************************/

template <class Forest>
class child_adaptor;
template <class T>
class forest;

/**************************************************************************************************/

/// @cond
namespace forest_detail {

/**************************************************************************************************/

template <class D> // derived class
struct node_base {
    enum next_prior_t : std::uint8_t { prior_s, next_s };

    using node_ptr = D*;
    using reference = node_ptr&;

    auto link(forest_edge edge, next_prior_t link) -> node_ptr& {
        return _nodes[static_cast<std::size_t>(edge)][static_cast<std::size_t>(link)];
    }

    [[nodiscard]] auto link(forest_edge edge, next_prior_t link) const -> node_ptr {
        return _nodes[static_cast<std::size_t>(edge)][static_cast<std::size_t>(link)];
    }

    std::array<std::array<node_ptr, 2>, 2> _nodes{nullptr};

    // The forest sentinel is a node_base without a derived node.
    node_base() : // NOLINT(bugprone-crtp-constructor-accessibility)
        _nodes{std::array{static_cast<node_ptr>(this), static_cast<node_ptr>(this)},
               std::array{static_cast<node_ptr>(this), static_cast<node_ptr>(this)}} {}
};

template <class T> // T models Regular
struct node : public node_base<node<T>> {
    using value_type = T;

    explicit node(value_type data) : _data(std::move(data)) {}

    value_type _data;
};

/**************************************************************************************************/

template <class T>
struct forest_const_iterator;

template <class T> // T is value_type
struct forest_iterator {
    using value_type = T;
    using difference_type = std::ptrdiff_t;
    using reference = T&;
    using pointer = T*;
    using iterator_category = std::bidirectional_iterator_tag;

    forest_iterator() = default;

    forest_iterator(const forest_iterator&) = default;

    auto operator=(const forest_iterator&) -> forest_iterator& = default;

    [[nodiscard]] auto edge() const -> forest_edge { return _edge; }
    auto edge() -> forest_edge& { return _edge; }

    [[nodiscard]] auto equal_node(forest_iterator const& y) const -> bool {
        return _node == y._node;
    }

    auto operator*() const -> reference { return dereference(); }
    auto operator->() const -> pointer { return std::addressof(dereference()); }
    auto operator++() -> forest_iterator& {
        increment();
        return *this;
    }
    auto operator++(int) -> forest_iterator {
        auto result{*this};
        increment();
        return result;
    }
    auto operator--() -> forest_iterator& {
        decrement();
        return *this;
    }
    auto operator--(int) -> forest_iterator {
        auto result{*this};
        decrement();
        return result;
    }

    friend auto operator==(const forest_iterator& a, const forest_iterator& b) -> bool {
        return a.equal(b);
    }
    friend auto operator!=(const forest_iterator& a, const forest_iterator& b) -> bool {
        return !(a == b);
    }

private:
    friend class stlab::forest<value_type>;
    template <class>
    friend struct forest_iterator;
    template <class>
    friend struct forest_const_iterator;
    friend struct stlab::unsafe::set_next_fn<forest_iterator>;

    using node_t = node<T>;

    [[nodiscard]] auto dereference() const -> reference { return _node->_data; }

    void increment() {
        node_t* next(_node->link(_edge, node_t::next_s));

        if (is_leading(_edge))
            _edge = forest_edge(next != _node);
        else
            _edge = forest_edge(next->link(forest_edge::leading, node_t::prior_s) == _node);

        _node = next;
    }

    void decrement() {
        node_t* next(_node->link(_edge, node_t::prior_s));

        if (is_leading(_edge))
            _edge = forest_edge(next->link(forest_edge::trailing, node_t::next_s) != _node);
        else
            _edge = forest_edge(next == _node);

        _node = next;
    }

    [[nodiscard]] auto equal(const forest_iterator& y) const -> bool {
        return (_node == y._node) && (_edge == y._edge);
    }

    node_t* _node{nullptr};
    forest_edge _edge{forest_edge::leading};

    forest_iterator(node_t* node, forest_edge edge) : _node(node), _edge(edge) {}
};

/**************************************************************************************************/

template <class T> // T is value_type
struct forest_const_iterator {
    using value_type = const T;
    using difference_type = std::ptrdiff_t;
    using reference = const T&;
    using pointer = const T*;
    using iterator_category = std::bidirectional_iterator_tag;

    forest_const_iterator() = default;

    forest_const_iterator(const forest_const_iterator&) = default;

    auto operator=(const forest_const_iterator&) -> forest_const_iterator& = default;

    forest_const_iterator(const forest_iterator<T>& x) : _node(x._node), _edge(x._edge) {}

    [[nodiscard]] auto edge() const -> forest_edge { return _edge; }
    auto edge() -> forest_edge& { return _edge; }
    [[nodiscard]] auto equal_node(forest_const_iterator const& y) const -> bool {
        return _node == y._node;
    }

    auto operator*() const -> reference { return dereference(); }
    auto operator->() const -> pointer { return std::addressof(dereference()); }
    auto operator++() -> forest_const_iterator& {
        increment();
        return *this;
    }
    auto operator++(int) -> forest_const_iterator {
        auto result{*this};
        increment();
        return result;
    }
    auto operator--() -> forest_const_iterator& {
        decrement();
        return *this;
    }
    auto operator--(int) -> forest_const_iterator {
        auto result{*this};
        decrement();
        return result;
    }

    friend auto operator==(const forest_const_iterator& a, const forest_const_iterator& b) -> bool {
        return a.equal(b);
    }
    friend auto operator!=(const forest_const_iterator& a, const forest_const_iterator& b) -> bool {
        return !(a == b);
    }

private:
    template <class>
    friend class stlab::forest;
    template <class>
    friend struct forest_const_iterator;
    friend struct stlab::unsafe::set_next_fn<forest_const_iterator>;

    using node_t = const node<T>;

    [[nodiscard]] auto dereference() const -> reference { return _node->_data; }

    void increment() {
        node_t* next(_node->link(_edge, node_t::next_s));

        if (is_leading(_edge))
            _edge = forest_edge(next != _node);
        else
            _edge = forest_edge(next->link(forest_edge::leading, node_t::prior_s) == _node);

        _node = next;
    }

    void decrement() {
        node_t* next(_node->link(_edge, node_t::prior_s));

        if (is_leading(_edge))
            _edge = forest_edge(next->link(forest_edge::trailing, node_t::next_s) != _node);
        else
            _edge = forest_edge(next == _node);

        _node = next;
    }

    [[nodiscard]] auto equal(const forest_const_iterator& y) const -> bool {
        return (_node == y._node) && (_edge == y._edge);
    }

    node_t* _node{nullptr};
    forest_edge _edge{forest_edge::leading};

    forest_const_iterator(node_t* node, forest_edge edge) : _node(node), _edge(edge) {}
};

/**************************************************************************************************/

} // namespace forest_detail

/// @endcond

/**************************************************************************************************/

STLAB_FOREST_VERSION_NAMESPACE_END()
STLAB_ALGORITHM_VERSION_NAMESPACE_BEGIN()

/// Low-level link customizations used by forest rewiring operations.
namespace unsafe {

/**************************************************************************************************/

/// Fullorder link customization for `stlab::algorithm`'s `unsafe::set_next`.
///
/// Used by `forest::splice` and `forest::erase` for multi-step rewiring.
template <class T> // T is node<T>
struct set_next_fn<stlab::forest_detail::forest_iterator<T>> {
    /// Connects `x`'s successor link to `y` and `y`'s predecessor link to `x`.
    ///
    /// \pre `x` and `y` identify live forest positions.
    /// \pre The caller restores valid traversal links before traversing affected nodes
    /// and keeps node ownership and forest size caches consistent.
    void operator()(stlab::forest_detail::forest_iterator<T> x,
                    stlab::forest_detail::forest_iterator<T> y) const {
        using node_t = typename stlab::forest_detail::node<T>;

        x._node->link(x.edge(), node_t::next_s) = y._node;
        y._node->link(y.edge(), node_t::prior_s) = x._node;
    }
};

/**************************************************************************************************/

} // namespace unsafe

STLAB_ALGORITHM_VERSION_NAMESPACE_END()
STLAB_FOREST_VERSION_NAMESPACE_BEGIN()

/**************************************************************************************************/

/**
 * @brief Hierarchical, node-based container: a **forest** (ordered sequence of trees) with
 *        fullorder iterators and child views.
 *
 * @details
 * Values are stored in a tree threaded for bidirectional **fullorder** traversal (each node appears
 * at a leading edge and again at a trailing edge). `begin()` / `end()` traverse that order;
 * typedefs such as `preorder_iterator` and `postorder_iterator` select `edge_iterator`
 * specializations. `size()` is \f$O(1)\f$ when `size_valid()` is true; otherwise it walks the
 * forest. Many mutating operations preserve the cached size; some splices can invalidate it on
 * source and/or destination.
 *
 * For example, for `forest<int> f`, `auto p = f.insert(f.end(), 1);`
 * followed by `f.insert(trailing_of(p), 2);` creates a root and its child.
 *
 * @par Erasing nodes
 * `erase(position)` removes that node. If it had children, those children become siblings inserted
 * after the removed node’s former position (half-open `erase(first, last)` removes a contiguous
 * fullorder range).
 */
template <class T>
class forest {
private:
    using node_t = forest_detail::node<T>;
    friend class child_adaptor<forest<T>>;

public:
    /// Mutable reference to a stored value.
    using reference = T&;
    /// Read-only reference to a stored value.
    using const_reference = const T&;
    /// Mutable fullorder iterator; may be named when `T` is incomplete.
    using iterator = forest_detail::forest_iterator<T>;
    /// Read-only fullorder iterator; may be named when `T` is incomplete.
    using const_iterator = forest_detail::forest_const_iterator<T>;
    /// Unsigned node-count type.
    using size_type = std::size_t;
    /// Signed iterator-distance type.
    using difference_type = std::ptrdiff_t;
    /// The stored element type.
    using value_type = T;
    /// Pointer to a stored value.
    using pointer = T*;
    /// Read-only pointer to a stored value.
    using const_pointer = const T*;
    /// Mutable reverse fullorder iterator.
    using reverse_iterator = reverse_fullorder_iterator<iterator>;
    /// Read-only reverse fullorder iterator.
    using const_reverse_iterator = reverse_fullorder_iterator<const_iterator>;

    /* qualification needed since: A name N used in a class S shall refer to the same declaration
       in its context and when re-evaluated in the completed scope of
       S. */
    /// Mutable iterator over immediate children or top-level roots.
    using child_iterator = stlab::child_iterator<iterator>;
    /// Read-only iterator over immediate children or top-level roots.
    using const_child_iterator = stlab::child_iterator<const_iterator>;
    /// Mutable iterator over children in reverse sibling order.
    using reverse_child_iterator = std::reverse_iterator<child_iterator>;

    /// Mutable iterator visiting each node at its leading edge.
    using preorder_iterator = edge_iterator<iterator, forest_edge::leading>;
    /// Read-only iterator visiting each node at its leading edge.
    using const_preorder_iterator = edge_iterator<const_iterator, forest_edge::leading>;
    /// Mutable iterator visiting each node at its trailing edge.
    using postorder_iterator = edge_iterator<iterator, forest_edge::trailing>;
    /// Read-only iterator visiting each node at its trailing edge.
    using const_postorder_iterator = edge_iterator<const_iterator, forest_edge::trailing>;

    /// Creates an empty forest.
    forest() = default;
    /// Destroys every node and its value.
    ///
    /// Time is linear in the node count, plus value destruction costs.
    ~forest() { clear(); }

    /// Copies `x`'s values and hierarchy into independent nodes.
    ///
    /// Time and result storage are linear in `x`'s node count, plus value copying costs.
    forest(const forest& x) : forest() {
        insert(end(), const_child_iterator(x.begin()), const_child_iterator(x.end()));
    }
    /// Takes ownership of `x`'s nodes, leaving `x` empty.
    forest(forest&& x) noexcept : forest() { splice(end(), x); }
    /// Replaces the forest with an independent copy of `x`.
    ///
    /// If copying fails, the forest is unchanged. Time is linear in both node counts,
    /// plus value copying and destruction costs; temporary storage is linear in `x`'s size.
    auto operator=(const forest& x) -> forest& {
        if (this != &x) *this = forest(x);
        return *this;
    }

    /// Replaces the forest with `x`'s nodes, leaving a distinct `x` empty.
    ///
    /// Time is linear in the old node count, plus value destruction costs.
    auto operator=(forest&& x) noexcept -> forest& {
        auto tmp{std::move(x)}; // this is `release()`
        clear();                // these two lines are `reset()`
        splice(end(), tmp);
        return *this;
    }

    /// Exchanges both forests' nodes without copying their values.
    void swap(forest& x) noexcept { std::swap(*this, x); }

    /// Returns the number of nodes; \f$O(1)\f$ when `size_valid()` is true, otherwise a linear
    /// walk.
    ///
    /// @details
    /// Most operations keep the cached count consistent. Some **splice** overloads (e.g. moving a
    /// range of child nodes when the moved count is unknown) can invalidate `size_valid()` on the
    /// source and/or destination until the next full recount.
    ///
    /// @note Some splices can invalidate cached sizes on source and destination forests.
    auto size() const -> size_type;
    /// Returns the largest node count representable by `size_type`.
    auto max_size() const -> size_type { return static_cast<size_type>(-1); }
    /// Returns whether the cached node count is valid.
    auto size_valid() const -> bool { return _size != 0 || empty(); }
    /// Returns whether there are no nodes, without recounting the forest.
    auto empty() const -> bool {
        return begin() == end();
    } // Don't test size which may be expensive

    /// Returns the sentinel's leading edge; this position is not dereferenceable.
    auto root() -> iterator { return iterator(tail(), forest_edge::leading); }
    /// Returns the sentinel's read-only leading edge; it is not dereferenceable.
    auto root() const -> const_iterator { return const_iterator(tail(), forest_edge::leading); }

    /// Returns the first fullorder position, or `end()` for an empty forest.
    auto begin() -> iterator { return ++root(); }
    /// Returns the past-the-end fullorder position.
    auto end() -> iterator { return iterator(tail(), forest_edge::trailing); }
    /// Returns the first read-only fullorder position, or `end()` for an empty forest.
    auto begin() const -> const_iterator { return ++root(); }
    /// Returns the read-only past-the-end fullorder position.
    auto end() const -> const_iterator { return const_iterator(tail(), forest_edge::trailing); }

    /// Returns the first reverse fullorder position, or `rend()` for an empty forest.
    auto rbegin() -> reverse_iterator { return reverse_iterator(end()); }
    /// Returns the past-the-end reverse fullorder position.
    auto rend() -> reverse_iterator { return reverse_iterator(begin()); }
    /// Returns the first read-only reverse position, or `rend()` for an empty forest.
    auto rbegin() const -> const_reverse_iterator { return const_reverse_iterator(end()); }
    /// Returns the read-only past-the-end reverse fullorder position.
    auto rend() const -> const_reverse_iterator { return const_reverse_iterator(begin()); }

    /// Returns a reference to the first top-level root's value.
    auto front() -> reference {
        assert(!empty());
        return *begin();
    }
    /// Returns a read-only reference to the first top-level root's value.
    auto front() const -> const_reference {
        assert(!empty());
        return *begin();
    }
    /// Returns a reference to the last top-level root's value.
    auto back() -> reference {
        assert(!empty());
        return *(--end());
    }
    /// Returns a read-only reference to the last top-level root's value.
    auto back() const -> const_reference {
        assert(!empty());
        return *(--end());
    }

    /// Destroys all nodes, leaving the forest empty and invalidating their handles.
    ///
    /// Time is linear in the node count, plus value destruction costs.
    void clear() {
        erase(begin(), end());
        assert(empty()); // Make sure our erase is correct
    }

    /// Erases the node at `position`.
    ///
    /// @details
    /// Removes `position` from the tree; **former children become siblings** immediately after that
    /// position (they are not recursively deleted).
    /// Returns the next surviving fullorder position after the removed edge.
    /// Only handles to the removed node are invalidated.
    auto erase(const iterator& position) -> iterator;

    /// Erases nodes whose leading and trailing positions both lie in `[first, last)`.
    ///
    /// @details
    /// Returns `last`. Only handles to erased nodes are invalidated.
    /// Time is linear in the fullorder positions visited, plus value destruction costs.
    auto erase(const iterator& first, const iterator& last) -> iterator;

    /// Inserts a new node with value `x` immediately before `position`.
    ///
    /// Returns its leading edge. A node's trailing `position` makes it a last child;
    /// a leading `position` makes it a preceding sibling; `end()` appends a top-level root.
    /// Existing handles remain valid.
    auto insert(const iterator& position, T x) -> iterator {
        iterator result(new node_t(std::move(x)), forest_edge::leading);

        if (size_valid()) ++_size;

        stlab::STLAB_ALGORITHM_VERSION_NAMESPACE()::unsafe::set_next(std::prev(position), result);
        stlab::STLAB_ALGORITHM_VERSION_NAMESPACE()::unsafe::set_next(std::next(result), position);

        return result;
    }

    /// Inserts a new first top-level root with value `x`.
    void push_front(const T& x) { insert(begin(), x); }
    /// Inserts a new last top-level root with value `x`.
    void push_back(const T& x) { insert(end(), x); }
    /// Erases the first top-level root, promoting its children to top-level roots.
    void pop_front() {
        assert(!empty());
        erase(begin());
    }
    /// Erases the last top-level root, promoting its children to top-level roots.
    void pop_back() {
        assert(!empty());
        erase(--end());
    }

    /// Copies the sibling subtrees in `[first, last)` immediately before `position`.
    ///
    /// Time and added storage are linear in the copied node count, plus value copying costs.
    /// When copying within this forest, `position` must be outside the source fullorder range
    /// and must differ from `last.base()`.
    auto insert(iterator position,
                const const_child_iterator& first,
                const const_child_iterator& last) -> iterator;

    /// Moves all of `x`'s trees immediately before `position`, leaving a distinct `x` empty.
    ///
    /// Returns the first moved position, or `position` if there are no nodes.
    /// Node handles remain valid. Unknown counts can invalidate both size caches.
    /// For self-splicing, `position` is `begin()` or `end()`.
    auto splice(const iterator& position, forest<T>& x) -> iterator;
    /// Moves the subtree rooted at `i` from `x` immediately before `position`.
    ///
    /// Returns the moved root's leading edge. Node handles remain valid.
    /// For self-splicing, `position` is outside the subtree or equals its leading edge.
    /// Moving a subtree with children can invalidate both size caches.
    auto splice(const iterator& position, forest<T>& x, iterator i) -> iterator;
    /// Moves sibling subtrees `[first, last)` from `x` immediately before `position`.
    ///
    /// Returns the first moved position, or `position` for an empty range.
    /// Node handles remain valid. For self-splicing, `position` is outside the range
    /// or equals its first position. Moving between forests invalidates both size caches.
    auto splice(const iterator& position, forest<T>& x, child_iterator first, child_iterator last)
        -> iterator;
    /// Moves sibling subtrees `[first, last)` while accounting for `count` nodes.
    ///
    /// A nonzero `count` is the number of moved nodes, including descendants; zero means unknown.
    /// Known counts preserve valid size caches. The position and handle rules match range splice.
    auto splice(const iterator& position,
                forest<T>& x,
                const child_iterator& first,
                const child_iterator& last,
                size_type count) -> iterator;

    /// Wraps sibling subtrees `[front, back)` in a new parent with value `x`.
    ///
    /// Returns the new parent's leading edge. Existing node handles remain valid.
    auto insert_parent(child_iterator front, child_iterator back, const T& x) -> iterator;
    /// Reverses sibling order in `[first, last)` without reversing their descendants.
    ///
    /// Time is linear in the number of siblings; node handles remain valid.
    void reverse(child_iterator first, child_iterator last);

private:
    friend struct forest_detail::forest_iterator<value_type>;
    friend struct forest_detail::forest_const_iterator<value_type>;
    friend struct stlab::unsafe::set_next_fn<iterator>;

    mutable std::atomic<size_type> _size{0};
    forest_detail::node_base<node_t> _tail;

    auto tail() -> node_t* { return static_cast<node_t*>(&_tail); }
    auto tail() const -> const node_t* { return static_cast<const node_t*>(&_tail); }
};

/**************************************************************************************************/

/// Returns whether both forests have equal values and hierarchy.
///
/// Time is linear in the compared node counts, plus value comparison costs.
template <class T>
auto operator==(const forest<T>& x, const forest<T>& y) -> bool {
    if (x.size() != y.size()) return false;

    for (auto first(x.begin()), last(x.end()), pos(y.begin()); first != last; ++first, ++pos) {
        if (first.edge() != pos.edge()) return false;
        if (is_leading(first) && (*first != *pos)) return false;
    }

    return true;
}

/// Returns the negation of forest equality, with the same comparison costs.
template <class T>
auto operator!=(const forest<T>& x, const forest<T>& y) -> bool {
    return !(x == y);
}

/**************************************************************************************************/

STLAB_FOREST_VERSION_NAMESPACE_END()
STLAB_ALGORITHM_VERSION_NAMESPACE_BEGIN()

namespace unsafe {

/**************************************************************************************************/

/// Child-iterator link customization for `stlab::algorithm`'s `unsafe::set_next`.
///
/// Used by `forest::splice` and `forest::reverse` to rewire sibling sequences.
template <stlab::full_order_iterator I>
    requires requires(const I& x, const I& y) { unsafe::set_next(x, y); }
struct set_next_fn<stlab::child_iterator<I>> {
    /// Connects the sibling positions `x` and `y` without changing node values.
    ///
    /// \pre `x` and `y` identify live child positions or sequence boundaries.
    /// \pre The caller restores valid traversal links before traversing affected nodes
    /// and keeps node ownership and forest size caches consistent.
    void operator()(const stlab::child_iterator<I>& x, const stlab::child_iterator<I>& y) {
        unsafe::set_next(stlab::pivot_of(x.base()), y.base());
    }
};

/**************************************************************************************************/

} // namespace unsafe

STLAB_ALGORITHM_VERSION_NAMESPACE_END()
STLAB_FOREST_VERSION_NAMESPACE_BEGIN()

/**************************************************************************************************/

template <class T>
auto forest<T>::size() const -> size_type {
    if (!size_valid()) {
        const_preorder_iterator first(begin());
        const_preorder_iterator last(end());

        _size = size_type(std::distance(first, last));
    }

    return _size;
}

/**************************************************************************************************/

template <class T>
auto forest<T>::erase(const iterator& first, const iterator& last) -> iterator {
    difference_type stack_depth(0);
    iterator position(first);

    while (position != last) {
        if (position.edge() == forest_edge::leading) {
            ++stack_depth;
            ++position;
        } else {
            if (stack_depth > 0)
                position = erase(position);
            else
                ++position;
            stack_depth = std::max<difference_type>(0, stack_depth - 1);
        }
    }
    return last;
}

/**************************************************************************************************/

template <class T>
auto forest<T>::erase(const iterator& position) -> iterator {
    /*
        NOTE (sparent) : After the first call to set_next() the invariants of the forest are
        violated and we can't determine leading/trailing if we navigate from the affected node.
        So we gather all the iterators up front then do the set_next calls.
    */

    if (size_valid()) --_size;

    iterator leading_prior(std::prev(leading_of(position)));
    iterator leading_next(std::next(leading_of(position)));
    iterator trailing_prior(std::prev(trailing_of(position)));
    iterator trailing_next(std::next(trailing_of(position)));

    if (has_children(position)) {
        stlab::STLAB_ALGORITHM_VERSION_NAMESPACE()::unsafe::set_next(leading_prior, leading_next);
        stlab::STLAB_ALGORITHM_VERSION_NAMESPACE()::unsafe::set_next(trailing_prior, trailing_next);
    } else {
        stlab::STLAB_ALGORITHM_VERSION_NAMESPACE()::unsafe::set_next(leading_prior, trailing_next);
    }

    delete position._node;

    return is_leading(position) ? std::next(leading_prior) : trailing_next;
}

/**************************************************************************************************/

template <class T>
auto forest<T>::splice(const iterator& position, forest<T>& x) -> iterator {
    return splice(position, x, child_iterator(x.begin()), child_iterator(x.end()),
                  x.size_valid() ? x.size() : 0);
}

/**************************************************************************************************/

template <class T>
auto forest<T>::splice(const iterator& position, forest<T>& x, iterator i) -> iterator {
    i.edge() = forest_edge::leading;
    return splice(position, x, child_iterator(i), ++child_iterator(i), has_children(i) ? 0 : 1);
}

/**************************************************************************************************/

template <class T>
auto forest<T>::insert(iterator pos,
                       const const_child_iterator& first,
                       const const_child_iterator& last) -> iterator {
    for (const_iterator current(first.base()), end(last.base()); current != end; ++current, ++pos) {
        if (is_leading(current)) pos = insert(pos, *current);
    }

    return pos;
}

/**************************************************************************************************/

template <class T>
auto forest<T>::splice(const iterator& position,
                       forest<T>& x,
                       const child_iterator& first,
                       const child_iterator& last,
                       size_type count) -> iterator {
    if (first == last || first.base() == position) return position;

    if (&x != this) {
        if (count) {
            if (size_valid()) _size += count;
            if (x.size_valid()) x._size -= count;
        } else {
            _size = 0;
            x._size = 0;
        }
    }

    iterator back(std::prev(last.base()));

    stlab::STLAB_ALGORITHM_VERSION_NAMESPACE()::unsafe::set_next(std::prev(first), last);

    stlab::STLAB_ALGORITHM_VERSION_NAMESPACE()::unsafe::set_next(std::prev(position), first.base());
    stlab::STLAB_ALGORITHM_VERSION_NAMESPACE()::unsafe::set_next(back, position);

    return first.base();
}

/**************************************************************************************************/

template <class T>
auto forest<T>::splice(const iterator& position,
                       forest<T>& x,
                       child_iterator first,
                       child_iterator last) -> iterator {
    return splice(position, x, first, last, 0);
}

/**************************************************************************************************/

template <class T>
auto forest<T>::insert_parent(child_iterator first, child_iterator last, const T& x) ->
    typename forest<T>::iterator {
    iterator result(insert(last.base(), x));
    if (first == last) return result;
    splice(trailing_of(result), *this, first, child_iterator(result));
    return result;
}

/**************************************************************************************************/

template <class T>
void forest<T>::reverse(child_iterator first, child_iterator last) {
    iterator prior(first.base());
    --prior;
    first = stlab::STLAB_ALGORITHM_VERSION_NAMESPACE()::unsafe::reverse_nodes(first, last);
    stlab::STLAB_ALGORITHM_VERSION_NAMESPACE()::unsafe::set_next(prior, first.base());
}

/**************************************************************************************************/

/// First child iterator for the node referenced by fullorder iterator `x` (may equal `child_end`).
template <full_order_iterator I>
auto child_begin(const I& x) -> child_iterator<I> {
    return child_iterator<I>(std::next(leading_of(x)));
}

/**************************************************************************************************/

/// One-past-last child iterator for the node referenced by `x` (half-open child sequence).
template <full_order_iterator I>
auto child_end(const I& x) -> child_iterator<I> {
    return child_iterator<I>(trailing_of(x));
}

/**************************************************************************************************/

/// Presents the **children** of a node (given by a fullorder iterator into `forest`) as a small
/// sequence-like interface: `front` / `back` / `push_front` / `push_back` / `pop_front` /
/// `pop_back`.
///
/// Borrows the forest and parent iterator; operations use the iterator's current node.
/// For example, `child_adaptor children(f, parent); children.push_back(value);` adds a child.
template <class Forest>
class child_adaptor {
public:
    /// The owning forest type.
    using forest_type = Forest;
    /// The forest's stored element type.
    using value_type = typename Forest::value_type;
    /// The fullorder iterator identifying the parent.
    using iterator_type = typename Forest::iterator;
    /// Mutable reference to a child's value.
    using reference = typename Forest::reference;
    /// Read-only reference to a child's value.
    using const_reference = typename Forest::const_reference;
    /// The forest's iterator-distance type.
    using difference_type = typename Forest::difference_type;
    /// Iterator over the parent's immediate children.
    using iterator = typename Forest::child_iterator;

    /// Cannot be constructed without a forest and parent iterator.
    child_adaptor() = delete; // not defined
    /// Borrows `f` and its parent position `i`.
    child_adaptor(forest_type& f, iterator_type& i) : _forest(f), _iterator(i) {}

    /// Returns a reference to the last immediate child's value.
    auto back() -> value_type& { return *(--child_end(_iterator)); }
    /// Returns a reference to the first immediate child's value.
    auto front() -> value_type& { return *(child_begin(_iterator)); }

    /// Inserts a new last child with value `x`.
    void push_back(const value_type& x) { _forest.insert(child_end(_iterator).base(), x); }
    /// Inserts a new first child with value `x`.
    void push_front(const value_type& x) { _forest.insert(child_begin(_iterator).base(), x); }

    /// Erases the last child, promoting its children into this child sequence.
    void pop_back() { _forest.erase(--child_end(_iterator).base()); }
    /// Erases the first child, promoting its children into this child sequence.
    void pop_front() { _forest.erase(child_begin(_iterator).base()); }

private:
    forest_type& _forest;
    iterator_type& _iterator;
};

/**************************************************************************************************/

/// Half-open range [`begin`, `end`) of forest iterators; used by `child_range`, `preorder_range`,
/// etc.
///
/// Stores positions without owning their nodes; iterator type `I` controls element mutability.
template <class I>
struct forest_range {
    /// The range's iterator type.
    using iterator = I;
    /// The iterator type returned from a read-only range object.
    using const_iterator = I;

    /// The first position in the range.
    I _f;
    /// The past-the-end position in the range.
    I _l;

    /// Returns the first position.
    [[nodiscard]] auto begin() const { return _f; }
    /// Returns the past-the-end position.
    [[nodiscard]] auto end() const { return _l; }
};

/**************************************************************************************************/

/// `forest_range` of `child_iterator` over the immediate children of the node at `x`.
template <full_order_iterator I>
auto child_range(const I& x) {
    return forest_range<child_iterator<I>>{child_begin(x), child_end(x)};
}

/**************************************************************************************************/

/// Range of `filter_fullorder_iterator` over `x` using predicate `p`.
template <class R, class P>
    requires full_order_iterator<typename R::iterator>
auto filter_fullorder_range(R& x, P p) {
    using iterator = filter_fullorder_iterator<typename R::iterator, P>;

    return forest_range<iterator>{iterator(std::begin(x), std::end(x), p),
                                  iterator(std::end(x), std::end(x), p)};
}

/// `const` overload: filters over `const_iterator`s.
template <class R, class P>
    requires full_order_iterator<typename R::const_iterator>
auto filter_fullorder_range(const R& x, P p) {
    using iterator = filter_fullorder_iterator<typename R::const_iterator, P>;

    return forest_range<iterator>{iterator(std::begin(x), std::end(x), p),
                                  iterator(std::end(x), std::end(x), p)};
}

/**************************************************************************************************/

/// Reverses the fullorder traversal of `x` (see `reverse_fullorder_iterator`).
template <class R>
    requires full_order_iterator<typename R::iterator>
auto reverse_fullorder_range(R& x) {
    using iterator = reverse_fullorder_iterator<typename R::iterator>;

    return forest_range<iterator>{iterator(std::end(x)), iterator(std::begin(x))};
}

/// `const` overload.
template <class R>
    requires full_order_iterator<typename R::const_iterator>
auto reverse_fullorder_range(const R& x) {
    using iterator = reverse_fullorder_iterator<typename R::const_iterator>;

    return forest_range<iterator>{iterator(std::end(x)), iterator(std::begin(x))};
}

/**************************************************************************************************/

/// Fullorder walk with **depth** tracking over `x` (`depth_fullorder_iterator`).
template <class R>
    requires full_order_iterator<typename R::iterator>
auto depth_range(R& x) {
    using iterator = depth_fullorder_iterator<typename R::iterator>;

    return forest_range<iterator>{iterator(std::begin(x)), iterator(std::end(x))};
}

/// `const` overload.
template <class R>
    requires full_order_iterator<typename R::const_iterator>
auto depth_range(const R& x) {
    using iterator = depth_fullorder_iterator<typename R::const_iterator>;

    return forest_range<iterator>{iterator(std::begin(x)), iterator(std::end(x))};
}

/**************************************************************************************************/

/// **Postorder** (trailing-edge) walk over `x`.
template <class R>
    requires full_order_iterator<typename R::iterator>
auto postorder_range(R& x) {
    using iterator = edge_iterator<typename R::iterator, forest_edge::trailing>;

    return forest_range<iterator>{iterator(std::begin(x)), iterator(std::end(x))};
}

/// `const` overload.
template <class R>
    requires full_order_iterator<typename R::const_iterator>
auto postorder_range(const R& x) {
    using iterator = edge_iterator<typename R::const_iterator, forest_edge::trailing>;

    return forest_range<iterator>{iterator(std::begin(x)), iterator(std::end(x))};
}

/**************************************************************************************************/

/// Preorder (leading-edge) walk over `x`.
template <class R>
    requires full_order_iterator<typename R::iterator>
auto preorder_range(R& x) {
    using iterator = edge_iterator<typename R::iterator, forest_edge::leading>;

    return forest_range<iterator>{iterator(std::begin(x)), iterator(std::end(x))};
}

/// `const` overload.
template <class R>
    requires full_order_iterator<typename R::const_iterator>
auto preorder_range(const R& x) {
    using iterator = edge_iterator<typename R::const_iterator, forest_edge::leading>;

    return forest_range<iterator>{iterator(std::begin(x)), iterator(std::end(x))};
}

/**************************************************************************************************/

/** @} */

STLAB_FOREST_VERSION_NAMESPACE_END()
} // namespace stlab

/**************************************************************************************************/

#endif // STLAB_FOREST_HPP

/**************************************************************************************************/
