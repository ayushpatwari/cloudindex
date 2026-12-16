#pragma once

#include <numeric>
#include <limits>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace cloudindex {
    template<std::size_t Dimensions>
    std::size_t KDTreeT<Dimensions>::insert(const Point<Dimensions>& point)
    {
        auto updated = points_;
        updated.push_back(point);
        build(updated);
        return updated.size() - 1;
    }

    template<std::size_t Dimensions>
    void KDTreeT<Dimensions>::build(std::span<const Point<Dimensions>> points) {
        KDTreeT replacement;
        replacement.points_.assign(points.begin(), points.end());
        std::vector<std::size_t> indices(replacement.points_.size());
        std::iota(indices.begin(), indices.end(), std::size_t{0});
        replacement.root_ = replacement.build_subtree(indices, 0, indices.size(), 0);
        *this = std::move(replacement);
    }

    template<std::size_t Dimensions>
    std::unique_ptr<KDNode> KDTreeT<Dimensions>::build_subtree(
        std::vector<std::size_t> &indices,
        std::size_t begin,
        std::size_t end,
        std::size_t depth
    ) {
        if (begin == end) return nullptr;

        std::size_t axis{depth % Dimensions};
        std::size_t middle{begin + (end - begin) / 2};

        auto compare = [this, axis](std::size_t a, std::size_t b) {
            double coordinate_a = points_[a][axis];
            double coordinate_b = points_[b][axis];

            if (coordinate_a == coordinate_b)
                return a < b;

            return coordinate_a < coordinate_b;
        };

        using Difference = std::vector<std::size_t>::difference_type;
        std::nth_element(
            indices.begin() + static_cast<Difference>(begin),
            indices.begin() + static_cast<Difference>(middle),
            indices.begin() + static_cast<Difference>(end),
            compare
        );

        std::unique_ptr<KDNode> node = std::make_unique<KDNode>();
        node->index = indices[middle];
        node->axis = axis;

        node->left = build_subtree(
            indices,
            begin,
            middle,
            depth + 1
        );

        node->right = build_subtree(
            indices,
            middle + 1,
            end,
            depth + 1
        );

        return node;
    }

    template<std::size_t Dimensions>
    const KDNode *KDTreeT<Dimensions>::root() const {
        return root_.get();
    }

    template<std::size_t Dimensions>
    SearchResult KDTreeT<Dimensions>::nearest_neighbor(const Point<Dimensions> &query) const {
        SearchResult result;
        if (root_ == nullptr)
            return result;

        std::size_t best_index = root_->index;
        double best_distance_squared = std::numeric_limits<double>::infinity();

        search_nearest(root_.get(), query, best_index, best_distance_squared, result.stats);

        result.points.push_back(best_index);
        return result;
    }

    template<std::size_t Dimensions>
    void KDTreeT<Dimensions>::search_nearest(
        const KDNode *node,
        const Point<Dimensions> &query,
        std::size_t &best_index,
        double &best_distance_squared,
        SearchStats &stats
    ) const {
        if (node == nullptr)
            return;

        double candidate_distance = stats.evaluate_distance(points_[node->index], query);

        if (candidate_distance < best_distance_squared
            || (candidate_distance == best_distance_squared && node->index < best_index)) {
            best_index = node->index;
            best_distance_squared = candidate_distance;
        }

        const double difference = query[node->axis] - points_[node->index][node->axis];

        const KDNode *nearChild;
        const KDNode *farChild;

        if (difference < 0) {
            nearChild = node->left.get();
            farChild = node->right.get();
        } else {
            nearChild = node->right.get();
            farChild = node->left.get();
        }

        search_nearest(nearChild, query, best_index, best_distance_squared, stats);

        if (difference * difference <= best_distance_squared)
            search_nearest(farChild, query, best_index, best_distance_squared, stats);
    }

    template<std::size_t Dimensions>
    SearchResult KDTreeT<Dimensions>::radius_search(const Point<Dimensions> &query, double radius) const {
        if (radius < 0 || !std::isfinite(radius))
            throw std::invalid_argument("Radius cannot be negative or infinite");

        SearchResult result;
        double radiusSquared = radius * radius;

        search_radius(root_.get(), query, radiusSquared, result);

        return result;
    }

    template<std::size_t Dimensions>
    void KDTreeT<Dimensions>::search_radius(
        const KDNode *node,
        const Point<Dimensions> &query,
        double radius_squared,
        SearchResult &result
    ) const {
        if (node == nullptr)
            return;

        double distance_squared = result.stats.evaluate_distance(points_[node->index], query);

        if (distance_squared <= radius_squared)
            result.points.push_back(node->index);

        const double difference = query[node->axis] - points_[node->index][node->axis];

        const KDNode *near_child;
        const KDNode *far_child;

        if (difference < 0) {
            near_child = node->left.get();
            far_child = node->right.get();
        } else {
            near_child = node->right.get();
            far_child = node->left.get();
        }

        search_radius(near_child, query, radius_squared, result);

        if (difference * difference <= radius_squared)
            search_radius(far_child, query, radius_squared, result);
    }

    template<std::size_t Dimensions>
    SearchResult KDTreeT<Dimensions>::k_nearest_neighbors(
        const Point<Dimensions> &query,
        std::size_t k
    ) const {
        SearchResult result;

        if (root_ == nullptr || k == 0)
            return result;

        std::size_t limit = std::min(k, points_.size());
        CandidateHeap candidates;

        search_k_nearest(root_.get(), query, limit, candidates, result.stats);

        result.points.reserve(limit);
        while (!candidates.empty()) {
            result.points.push_back(candidates.top().index);
            candidates.pop();
        }
        std::reverse(result.points.begin(), result.points.end());
        return result;
    }

    template<std::size_t Dimensions>
    void KDTreeT<Dimensions>::search_k_nearest(
        const KDNode *node,
        const Point<Dimensions> &query,
        std::size_t k,
        CandidateHeap &candidates,
        SearchStats &stats
    ) const {
        if (node == nullptr)
            return;

        Candidate candidate{
            stats.evaluate_distance(points_[node->index], query),
            node->index
        };

        if (candidates.size() < k)
            candidates.push(candidate);
        else if (CandidateLess{}(candidate, candidates.top())) {
            candidates.pop();
            candidates.push(candidate);
        }

        const double difference = query[node->axis] - points_[node->index][node->axis];

        const KDNode *near_child;
        const KDNode *far_child;
        if (difference < 0) {
            near_child = node->left.get();
            far_child = node->right.get();
        } else {
            near_child = node->right.get();
            far_child = node->left.get();
        }

        search_k_nearest(near_child, query, k, candidates, stats);

        if (candidates.size() < k || difference * difference <= candidates.top().distance_squared)
            search_k_nearest(far_child, query, k, candidates, stats);
    }

    template<std::size_t Dimensions>
    SearchResult KDTreeT<Dimensions>::range_search(const Box<Dimensions> &bounds) const {
        validate_box(bounds);

        SearchResult result;

        search_range(root_.get(), bounds, result);

        return result;
    }

    template<std::size_t Dimensions>
    void KDTreeT<Dimensions>::search_range(const KDNode *node, const Box<Dimensions> &bounds, SearchResult &result) const {
        if (node == nullptr)
            return;

        const auto& point = points_[node->index];
        ++result.stats.point_checks;

        if (box_contains(bounds, point)) {
            result.points.push_back(node->index);
        }

        const double split = point[node->axis];
        const double lower = bounds.min[node->axis];
        const double upper = bounds.max[node->axis];

        if (lower <= split) {
            search_range(node->left.get(), bounds, result);
        }

        if (upper >= split) {
            search_range(node->right.get(), bounds, result);
        }
    }
}
