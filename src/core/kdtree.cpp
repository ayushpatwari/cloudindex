#include "cloudindex/kdtree.hpp"

namespace cloudindex
{
// Compile the supported 2D/3D specializations once into CloudIndex::Core.
template class KDTreeT<2>;
template class KDTreeT<3>;
}
