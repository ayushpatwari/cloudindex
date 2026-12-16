#pragma once

#include "point.hpp"
#include "search_result.hpp"
#include "box.hpp"

#include <queue>
#include <memory>
#include <cstddef>
#include <span>
#include <vector>

namespace cloudindex
{
    struct KDNode {
        std::size_t index;
        std::size_t axis;
        std::unique_ptr<KDNode> left;
        std::unique_ptr<KDNode> right;
    };

    template<std::size_t Dimensions>
    class KDTreeT
    {
        static_assert(Dimensions > 0);
        public:
            void build(std::span<const Point<Dimensions>> points);
            std::size_t insert(const Point<Dimensions>& point);
            const KDNode* root() const;
            SearchResult nearest_neighbor(const Point<Dimensions>& query) const;
            SearchResult radius_search(const Point<Dimensions>& query, double radius) const;
            SearchResult k_nearest_neighbors(
                const Point<Dimensions>& query,
                std::size_t k
            ) const;
            SearchResult range_search(const Box<Dimensions>& bounds) const;
        private:
            struct Candidate
            {
                double distance_squared;
                std::size_t index;
            };

            // True when a is better than b; priority_queue puts the worst on top.
            struct CandidateLess
            {
                bool operator()(const Candidate& a, const Candidate& b) const
                {
                    if (a.distance_squared != b.distance_squared)
                        return a.distance_squared < b.distance_squared;
                    return a.index < b.index;
                }
            };

            using CandidateHeap = std::priority_queue<
                Candidate, std::vector<Candidate>, CandidateLess>;

            std::vector<Point<Dimensions>> points_;
            std::unique_ptr<KDNode> root_;
            std::unique_ptr<KDNode> build_subtree(
                std::vector<std::size_t>& indices,
                std::size_t begin,
                std::size_t end,
                std::size_t depth
            );
            void search_nearest(
                const KDNode* node,
                const Point<Dimensions>& query,
                std::size_t& best_index,
                double& best_distance_squared,
                SearchStats& stats
            ) const;
            void search_radius(
                const KDNode* node,
                const Point<Dimensions>& query,
                double radius_squared,
                SearchResult& result
            ) const;
            void search_k_nearest(
                const KDNode* node,
                const Point<Dimensions>& query,
                std::size_t k,
                CandidateHeap& candidates,
                SearchStats& stats
            ) const;
            void search_range(
                const KDNode* node,
                const Box<Dimensions>& bounds,
                SearchResult& result
            ) const;
    };
    using KDTree = KDTreeT<2>;
    using KDTree2d = KDTreeT<2>;
    using KDTree3d = KDTreeT<3>;

    extern template class KDTreeT<2>;
    extern template class KDTreeT<3>;

}

#include "detail/kdtree.tpp"
