#pragma once

#include <cmath>
#include <numeric>
#include <stdexcept>
#include <utility>

namespace cloudindex
{
namespace detail
{
template<std::size_t Dimensions>
Point<Dimensions> region_midpoint(const Box<Dimensions>& bounds)
{
    Point<Dimensions> middle;
    for (std::size_t axis = 0; axis < Dimensions; ++axis)
        middle[axis] = std::midpoint(bounds.min[axis], bounds.max[axis]);
    return middle;
}

template<std::size_t Dimensions>
bool regions_overlap(const Box<Dimensions>& a, const Box<Dimensions>& b)
{
    for (std::size_t axis = 0; axis < Dimensions; ++axis)
        if (a.max[axis] < b.min[axis] || b.max[axis] < a.min[axis])
            return false;
    return true;
}
} // namespace detail

template<std::size_t Dimensions>
bool OrthantNode<Dimensions>::is_leaf() const
{
    // Splitting creates all children together, even for empty child regions.
    return !children[0];
}

template<std::size_t Dimensions>
OrthantTree<Dimensions>::OrthantTree(std::size_t leaf_capacity, std::size_t max_depth)
    : leaf_capacity_(leaf_capacity), max_depth_(max_depth)
{
    if (leaf_capacity == 0)
        throw std::invalid_argument("Leaf capacity must be positive");
}

template<std::size_t Dimensions>
void OrthantTree<Dimensions>::build(std::span<const Point<Dimensions>> points,
                                   const Box<Dimensions>& bounds)
{
    validate_box(bounds);
    for (const auto& point : points)
    {
        for (std::size_t axis = 0; axis < Dimensions; ++axis)
            if (!std::isfinite(point[axis]))
                throw std::invalid_argument("Tree points must be finite");
        if (!box_contains(bounds, point))
            throw std::invalid_argument("Tree points must lie inside the root bounds");
    }

    // Retain the previous tree if validation, allocation, or construction fails.
    OrthantTree replacement(leaf_capacity_, max_depth_);
    replacement.points_.assign(points.begin(), points.end());
    replacement.root_ = std::make_unique<OrthantNode<Dimensions>>();
    replacement.root_->bounds = bounds;
    for (std::size_t index = 0; index < replacement.points_.size(); ++index)
        replacement.insert(*replacement.root_, index, 0);
    points_ = std::move(replacement.points_);
    root_ = std::move(replacement.root_);
}

template<std::size_t Dimensions>
const OrthantNode<Dimensions>* OrthantTree<Dimensions>::root() const
{
    return root_.get();
}

template<std::size_t Dimensions>
std::size_t OrthantTree<Dimensions>::child_index(const OrthantNode<Dimensions>& node,
                                               const Point<Dimensions>& point) const
{
    const auto middle = detail::region_midpoint(node.bounds);
    std::size_t index = 0;
    for (std::size_t axis = 0; axis < Dimensions; ++axis)
        if (point[axis] >= middle[axis])
            index |= std::size_t{1} << axis;
    return index;
}

template<std::size_t Dimensions>
void OrthantTree<Dimensions>::insert(OrthantNode<Dimensions>& node, std::size_t index,
                                    std::size_t depth)
{
    if (!node.is_leaf())
    {
        insert(*node.children[child_index(node, points_[index])], index, depth + 1);
        return;
    }
    const auto middle = detail::region_midpoint(node.bounds);
    bool can_split = true;
    for (std::size_t axis = 0; axis < Dimensions; ++axis)
        can_split = can_split && node.bounds.min[axis] < middle[axis]
                              && middle[axis] < node.bounds.max[axis];
    if (node.indices.size() < leaf_capacity_ || depth >= max_depth_ || !can_split)
    {
        node.indices.push_back(index);
        return;
    }
    subdivide(node, depth);
    insert(*node.children[child_index(node, points_[index])], index, depth + 1);
}

template<std::size_t Dimensions>
void OrthantTree<Dimensions>::subdivide(OrthantNode<Dimensions>& node, std::size_t depth)
{
    const auto middle = detail::region_midpoint(node.bounds);
    std::array<std::unique_ptr<OrthantNode<Dimensions>>, OrthantNode<Dimensions>::child_count> children;
    for (std::size_t index = 0; index < children.size(); ++index)
    {
        children[index] = std::make_unique<OrthantNode<Dimensions>>();
        auto& bounds = children[index]->bounds;
        bounds = node.bounds;
        for (std::size_t axis = 0; axis < Dimensions; ++axis)
        {
            if (index & (std::size_t{1} << axis)) bounds.min[axis] = middle[axis];
            else bounds.max[axis] = middle[axis];
        }
    }
    node.children = std::move(children);
    auto previous_indices = std::move(node.indices);
    node.indices.clear();
    for (const auto index : previous_indices)
        insert(*node.children[child_index(node, points_[index])], index, depth + 1);
}

template<std::size_t Dimensions>
SearchResult OrthantTree<Dimensions>::range_search(const Box<Dimensions>& bounds) const
{
    validate_box(bounds);
    SearchResult result;
    search_range(root_.get(), bounds, result);
    return result;
}

template<std::size_t Dimensions>
void OrthantTree<Dimensions>::search_range(const OrthantNode<Dimensions>* node,
                                          const Box<Dimensions>& bounds, SearchResult& result) const
{
    if (!node || !detail::regions_overlap(node->bounds, bounds)) return;
    if (node->is_leaf())
    {
        for (const auto index : node->indices)
        {
            ++result.stats.point_checks;
            if (box_contains(bounds, points_[index])) result.points.push_back(index);
        }
        return;
    }
    for (const auto& child : node->children) search_range(child.get(), bounds, result);
}
} // namespace cloudindex
