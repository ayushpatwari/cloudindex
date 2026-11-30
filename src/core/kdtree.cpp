#include "cloudindex/kdtree.hpp"

#include <numeric>

namespace cloudindex
{
    void KDTree::build(std::span<const Point2d> points)
    {
        this->root_.reset();
        this->points_.assign(points.begin(), points.end());

        std::vector<std::size_t> indices(this->points_.size());
        std::iota(indices.begin(), indices.end(), std::size_t{0});
    }

    std::unique_ptr<KDNode> build_subtree(
        std::vector<std::size_t> indices,
        std::size_t begin,
        std::size_t end,
        std::size_t depth
    )
    {
        
    }

    const KDNode* KDTree::root() const
    {
        return root_.get();
    }
}
