#pragma once

#include <array>
#include <cassert>
#include <cstddef>

namespace cloudindex {
    // Algorithms access coordinates by axis; specializations retain named 2D/3D fields.
    template<std::size_t Dimensions>
    struct Point {
        static_assert(Dimensions > 0);
        static constexpr std::size_t dimensions = Dimensions;
        std::array<double, Dimensions> coordinates{};
        constexpr double &operator[](std::size_t axis) { return coordinates[axis]; }
        constexpr const double &operator[](std::size_t axis) const { return coordinates[axis]; }
    };

    template<>
    struct Point<2> {
        static constexpr std::size_t dimensions = 2;
        double x = 0.0;
        double y = 0.0;

        constexpr double &operator[](std::size_t axis) {
            assert(axis < dimensions);
            return axis == 0 ? x : y;
        }

        constexpr const double &operator[](std::size_t axis) const {
            assert(axis < dimensions);
            return axis == 0 ? x : y;
        }
    };

    template<>
    struct Point<3> {
        static constexpr std::size_t dimensions = 3;
        double x = 0.0;
        double y = 0.0;
        double z = 0.0;

        constexpr double &operator[](std::size_t axis) {
            assert(axis < dimensions);
            return axis == 0 ? x : axis == 1 ? y : z;
        }

        constexpr const double &operator[](std::size_t axis) const {
            assert(axis < dimensions);
            return axis == 0 ? x : axis == 1 ? y : z;
        }
    };

    using Point2d = Point<2>;
    using Point3d = Point<3>;
} // namespace cloudindex
