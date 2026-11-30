#include <gtest/gtest.h>
#include <span>
#include <array>

// Infrastructure only: confirms C++20 compilation and GoogleTest execution.
TEST(Infrastructure, Cxx20Consumer)
{
    const std::array values{1, 2, 3};
    const std::span<const int> view(values);
    EXPECT_EQ(view.size(), 3u);
    EXPECT_EQ(view.front(), 1);
}
