#include "point2d.hpp"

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

    class KDTree
    {
        public:
            void build(std::span<const Point2d> points);
            const KDNode* root() const;
        private:
            std::vector<Point2d> points_;
            std::unique_ptr<KDNode> root_;

            std::unique_ptr<KDNode> build_subtree(
                std::vector<std::size_t> 
            )
    };
}
