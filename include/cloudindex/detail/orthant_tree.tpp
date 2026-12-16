#pragma once

#include <algorithm>
#include <cmath>
#include <queue>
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
    for (const auto index : node.indices)
        insert(*children[child_index(node, points_[index])], index, depth + 1);
    node.children = std::move(children);
    node.indices.clear();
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
template<std::size_t Dimensions>
std::size_t OrthantTree<Dimensions>::insert(const Point<Dimensions>& point)
{
    if (!root_) throw std::logic_error("Build the tree with root bounds before inserting");
    if (!box_contains(root_->bounds, point))
        throw std::invalid_argument("Inserted point must be finite and inside the root bounds");
    const auto index = points_.size();
    points_.push_back(point);
    try { insert(*root_, index, 0); }
    catch (...) { points_.pop_back(); throw; }
    return index;
}

namespace detail
{
template<std::size_t D>
double box_distance_squared(const Box<D>& box, const Point<D>& query)
{
    double squared = 0;
    for (std::size_t axis = 0; axis < D; ++axis)
    {
        const double delta = query[axis] - std::clamp(query[axis], box.min[axis], box.max[axis]);
        squared += delta * delta;
    }
    return squared;
}

template<std::size_t D, typename Limit, typename Visit>
void visit_near(const OrthantNode<D>* node, const Point<D>& query,
                const Limit& limit, const Visit& visit)
{
    if (!node || box_distance_squared(node->bounds, query) > limit()) return;
    if (node->is_leaf())
    {
        for (const auto index : node->indices) visit(index);
        return;
    }
    using Child = std::pair<double, std::size_t>;
    std::array<Child, OrthantNode<D>::child_count> ordered;
    for (std::size_t i = 0; i < ordered.size(); ++i)
        ordered[i] = {box_distance_squared(node->children[i]->bounds, query), i};
    std::sort(ordered.begin(), ordered.end());
    for (const auto& [distance, i] : ordered)
    {
        if (distance > limit()) break;
        visit_near(node->children[i].get(), query, limit, visit);
    }
}

template<std::size_t D>
void validate_query(const Point<D>& query)
{
    for (std::size_t axis = 0; axis < D; ++axis)
        if (!std::isfinite(query[axis])) throw std::invalid_argument("Query must be finite");
}
}

template<std::size_t D>
SearchResult OrthantTree<D>::nearest_neighbor(const Point<D>& query) const
{
    return k_nearest_neighbors(query, 1);
}

template<std::size_t D>
SearchResult OrthantTree<D>::k_nearest_neighbors(const Point<D>& query, std::size_t k) const
{
    detail::validate_query(query);
    SearchResult result;
    if (k == 0 || points_.empty()) return result;
    using Candidate = std::pair<double, std::size_t>;
    std::priority_queue<Candidate> nearest;
    const auto limit = [&] {
        return nearest.size() < k ? std::numeric_limits<double>::infinity() : nearest.top().first;
    };
    detail::visit_near(root_.get(), query, limit, [&](std::size_t index) {
        const Candidate candidate{result.stats.evaluate_distance(points_[index], query), index};
        if (nearest.size() < k) nearest.push(candidate);
        else if (candidate < nearest.top())
        {
            nearest.pop();
            nearest.push(candidate);
        }
    });
    result.points.resize(nearest.size());
    for (auto it = result.points.rbegin(); it != result.points.rend(); ++it)
    {
        *it = nearest.top().second;
        nearest.pop();
    }
    return result;
}

template<std::size_t D>
SearchResult OrthantTree<D>::radius_search(const Point<D>& query, double radius) const
{
    detail::validate_query(query);
    if (!std::isfinite(radius) || radius < 0)
        throw std::invalid_argument("Radius must be finite and nonnegative");
    SearchResult result;
    const double squared = radius * radius;
    detail::visit_near(root_.get(), query, [&] { return squared; }, [&](std::size_t index) {
        if (result.stats.evaluate_distance(points_[index], query) <= squared)
            result.points.push_back(index);
    });
    std::sort(result.points.begin(), result.points.end());
    return result;
}
} // namespace cloudindex
