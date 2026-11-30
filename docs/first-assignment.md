# Assignment 1: a 2D point value

Objective: write a small `cloudindex::Point2D` representation yourself in
`include/cloudindex/point2d.hpp`. This will be the basic value stored by later indexes.

C++ concepts: a struct, member initialization, namespaces, aggregate initialization,
const objects, and ordinary value copying. No inheritance or dynamic allocation is needed.

Mathematical foundation: an ordered pair (x, y) identifies a location in a Cartesian plane.
The coordinate order matters. Distances are a separate future assignment.

Requirements: use two double coordinates named x and y. Default construction must
produce (0, 0); construction with two values must preserve those values. Use a header
guard or pragma once. Keep the representation independent of SFML.

Expected behavior and acceptance criteria:
- A default point has two zero coordinates.
- A point can represent positive, negative, fractional, and zero coordinates.
- A const point can be read.
- Copying a point creates an independent value: changing the copy leaves the original unchanged.
- A consumer can include the header and compile as C++20 without SFML.

Test cases to add to the existing GoogleTest target: default values; (3.5, -2.0);
(0.0, 0.0); and copy independence. Include a const point in a test.
For user-defined future numeric computations, use floating-point assertions appropriately.

Independent work: create only the header and your tests. Do not implement distances,
dataset generation, or searches yet. Send your implementation for review; we will
compile it, inspect edge cases, and run tests before moving to the next assignment.
