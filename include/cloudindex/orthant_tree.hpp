#pragma once

#include "box.hpp"
#include "search_result.hpp"

#include <array>
#include <cstddef>
#include <limits>
#include <memory>
#include <span>
#include <vector>

namespace cloudindex
{
template<std::size_t Dimensions>
struct OrthantNode
{
    static_assert(Dimensions > 0 && Dimensions < std::numeric_limits<std::size_t>::digits);
    static constexpr std::size_t child_count = std::size_t{1} << Dimensions;
    Box<Dimensions> bounds;
    std::vector<std::size_t> indices;
    std::array<std::unique_ptr<OrthantNode<Dimensions>>, child_count> children;

    bool is_leaf() const;
};

template<std::size_t Dimensions>
class OrthantTree
{
public:
    explicit OrthantTree(std::size_t leaf_capacity = 16, std::size_t max_depth = 20);
    void build(std::span<const Point<Dimensions>> points, const Box<Dimensions>& bounds);
    const OrthantNode<Dimensions>* root() const;
    std::size_t insert(const Point<Dimensions>& point);
    SearchResult nearest_neighbor(const Point<Dimensions>& query) const;
    SearchResult k_nearest_neighbors(const Point<Dimensions>& query, std::size_t k) const;
    SearchResult radius_search(const Point<Dimensions>& query, double radius) const;
    SearchResult range_search(const Box<Dimensions>& bounds) const;

private:
    std::vector<Point<Dimensions>> points_;
    std::unique_ptr<OrthantNode<Dimensions>> root_;
    std::size_t leaf_capacity_;
    std::size_t max_depth_;

    void insert(OrthantNode<Dimensions>& node, std::size_t index, std::size_t depth);
    void subdivide(OrthantNode<Dimensions>& node, std::size_t depth);
    std::size_t child_index(const OrthantNode<Dimensions>& node, const Point<Dimensions>& point) const;
    void search_range(const OrthantNode<Dimensions>* node, const Box<Dimensions>& bounds,
                      SearchResult& result) const;
};

using QuadNode = OrthantNode<2>;
using OctNode = OrthantNode<3>;
using QuadTree = OrthantTree<2>;
using Octree = OrthantTree<3>;

extern template struct OrthantNode<2>;
extern template struct OrthantNode<3>;
extern template class OrthantTree<2>;
extern template class OrthantTree<3>;
} // namespace cloudindex

#include "detail/orthant_tree.tpp"
