#include <cloudindex/dataset.hpp>
#include <cloudindex/octree.hpp>
#include <iostream>

int main()
{
    const auto points = cloudindex::generate_uniform_points<3>(10000, -100, 100, 42);
    cloudindex::Octree tree;
    tree.build(points, {{-100,-100,-100}, {100,100,100}});
    const auto result = tree.radius_search({0,0,0}, 25);
    std::cout << result.points.size() << " matches from "
              << result.stats.distance_evaluations << " distance evaluations\n";
}
