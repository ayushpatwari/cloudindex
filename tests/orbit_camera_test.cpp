#include "orbit_camera.hpp"
#include <gtest/gtest.h>
#include <limits>
using cloudindex::viewer::OrbitCamera;
TEST(OrbitCamera, ResetRestoresHomeView)
{
    OrbitCamera camera;
    camera.orbit(80,20); camera.zoom(3); camera.reset();
    EXPECT_DOUBLE_EQ(camera.yaw,-35);
    EXPECT_DOUBLE_EQ(camera.pitch,22);
    EXPECT_DOUBLE_EQ(camera.distance,440);
}
TEST(OrbitCamera, OrbitWrapsYawAndClampsPitch)
{
    OrbitCamera camera;
    camera.orbit(360,1000);
    EXPECT_DOUBLE_EQ(camera.yaw,-35);
    EXPECT_DOUBLE_EQ(camera.pitch,85);
    camera.orbit(-720,-2000);
    EXPECT_DOUBLE_EQ(camera.yaw,-35);
    EXPECT_DOUBLE_EQ(camera.pitch,-85);
}
TEST(OrbitCamera, ZoomDirectionAndLimits)
{
    OrbitCamera camera;
    camera.zoom(1); EXPECT_LT(camera.distance,440);
    camera.zoom(-1); EXPECT_NEAR(camera.distance,440,1e-10);
    camera.zoom(10000); EXPECT_EQ(camera.distance,140);
    camera.zoom(-10000); EXPECT_EQ(camera.distance,1500);
}
TEST(OrbitCamera, NonfiniteInputLeavesViewUnchanged)
{
    OrbitCamera camera;
    camera.orbit(std::numeric_limits<double>::quiet_NaN(),0);
    camera.zoom(std::numeric_limits<double>::infinity());
    EXPECT_EQ(camera.yaw,-35);
    EXPECT_EQ(camera.pitch,22);
    EXPECT_EQ(camera.distance,440);
}
