#include "cloudindex/orthant_tree.hpp"

namespace cloudindex
{
// The quad/octree APIs share the same region-subdivision implementation.
template struct OrthantNode<2>;
template struct OrthantNode<3>;
template class OrthantTree<2>;
template class OrthantTree<3>;
}
