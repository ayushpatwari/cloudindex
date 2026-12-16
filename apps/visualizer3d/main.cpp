#include "cloudindex/dataset.hpp"
#include "cloudindex/csv.hpp"
#include "cloudindex/kitti.hpp"
#include "cloudindex/octree.hpp"
#include "orbit_camera.hpp"

#include <SFML/Graphics.hpp>
#include <SFML/OpenGL.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <numbers>
#include <numeric>
#include <limits>
#include <exception>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>
#include <utility>

namespace
{
constexpr unsigned int scene_width = 880;
constexpr unsigned int window_width = 1200;
constexpr unsigned int window_height = 800;
constexpr std::array<std::size_t,4> point_counts{100,1000,10000,100000};

struct RenderPoint { GLfloat x, y, z, r, g, b; };

constexpr std::size_t leaf_capacity = 16;
constexpr std::size_t max_tree_depth = 20;

struct Cloud
{
    std::vector<cloudindex::Point3d> points;
    cloudindex::Octree tree{leaf_capacity, max_tree_depth};
    std::vector<RenderPoint> rendered;
    std::vector<std::array<GLfloat, 3>> cell_lines;
    cloudindex::Box3d bounds{{-100,-100,-100}, {100,100,100}};
    cloudindex::Point3d center{};
    long double units_per_scene_unit = 1.0L;

    GLfloat scene_coordinate(double value, std::size_t axis) const
    {
        return static_cast<GLfloat>((static_cast<long double>(value) - center[axis]) / units_per_scene_unit);
    }

    double world_coordinate(double value, std::size_t axis) const
    {
        constexpr long double limit = std::numeric_limits<double>::max();
        return static_cast<double>(std::clamp(center[axis] + value * units_per_scene_unit, -limit, limit));
    }

    std::size_t leaf_count = 0;
    std::size_t observed_depth = 0;
};

// Cache wireframe geometry when the dataset changes, never during rendering.
void collect_cells(const cloudindex::OctNode* node, std::size_t depth, Cloud& cloud)
{
    if (!node) return;
    cloud.observed_depth = std::max(cloud.observed_depth, depth);
    if (!node->is_leaf())
    {
        for (const auto& child : node->children)
            collect_cells(child.get(), depth + 1, cloud);
        return;
    }
    ++cloud.leaf_count;
    for (std::size_t corner = 0; corner < 8; ++corner)
        for (std::size_t axis = 0; axis < 3; ++axis)
        {
            const auto bit = std::size_t{1} << axis;
            if (corner & bit) continue;
            for (const auto endpoint : {corner, corner | bit})
                cloud.cell_lines.push_back({
                    cloud.scene_coordinate(endpoint & 1 ? node->bounds.max.x : node->bounds.min.x, 0),
                    cloud.scene_coordinate(endpoint & 2 ? node->bounds.max.y : node->bounds.min.y, 1),
                    cloud.scene_coordinate(endpoint & 4 ? node->bounds.max.z : node->bounds.min.z, 2)});
        }
}

Cloud make_cloud(std::vector<cloudindex::Point3d> points, bool fit)
{
    Cloud cloud;
    cloud.points = std::move(points);
    if (fit && !cloud.points.empty())
    {
        cloud.bounds = {cloud.points.front(), cloud.points.front()};
        for (const auto& point : cloud.points)
            for (std::size_t axis = 0; axis < 3; ++axis)
            {
                cloud.bounds.min[axis] = std::min(cloud.bounds.min[axis], point[axis]);
                cloud.bounds.max[axis] = std::max(cloud.bounds.max[axis], point[axis]);
            }
        long double extent = 0.0L;
        for (std::size_t axis = 0; axis < 3; ++axis)
        {
            cloud.center[axis] = std::midpoint(cloud.bounds.min[axis], cloud.bounds.max[axis]);
            extent = std::max(extent, std::max(
                static_cast<long double>(cloud.bounds.max[axis]) - cloud.center[axis],
                static_cast<long double>(cloud.center[axis]) - cloud.bounds.min[axis]));
        }
        if (extent > 0) cloud.units_per_scene_unit = extent / 100;
    }
    cloud.tree.build(cloud.points, cloud.bounds);
    collect_cells(cloud.tree.root(), 0, cloud);
    cloud.rendered.reserve(cloud.points.size());
    for (const auto& point : cloud.points)
    {
        const auto height = (cloud.scene_coordinate(point.y, 1) + 100.f) / 200.f;
        cloud.rendered.push_back({cloud.scene_coordinate(point.x, 0), cloud.scene_coordinate(point.y, 1), cloud.scene_coordinate(point.z, 2),
                            0.22f + height * 0.25f, 0.60f + height * 0.28f, 0.95f - height * 0.20f});
    }
    return cloud;
}

std::string decimal(double value)
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(1) << value;
    return out.str();
}

struct BoxQuery
{
    cloudindex::Point3d center{};
    double half_size = 40.0;
    bool visible = true;
    cloudindex::SearchResult result;
    std::vector<RenderPoint> highlights;

    cloudindex::Box3d bounds() const
    {
        return {{center.x - half_size, center.y - half_size, center.z - half_size},
                {center.x + half_size, center.y + half_size, center.z + half_size}};
    }

    void refresh(const Cloud& cloud)
    {
        const auto scene_box = bounds();
        cloudindex::Box3d world_box;
        for (std::size_t axis = 0; axis < 3; ++axis)
        {
            world_box.min[axis] = cloud.world_coordinate(scene_box.min[axis], axis);
            world_box.max[axis] = cloud.world_coordinate(scene_box.max[axis], axis);
        }
        result = cloud.tree.range_search(world_box);
        highlights.clear();
        highlights.reserve(result.points.size());
        for (const auto index : result.points)
        {
            const auto& point = cloud.rendered[index];
            highlights.push_back({point.x, point.y, point.z, 1.f, 0.68f, 0.26f});
        }
    }
};

void draw_points(const std::vector<RenderPoint>& points, float size)
{
    if (points.empty()) return;
    glPointSize(size);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(3, GL_FLOAT, static_cast<GLsizei>(sizeof(RenderPoint)), &points.front().x);
    glColorPointer(3, GL_FLOAT, static_cast<GLsizei>(sizeof(RenderPoint)), &points.front().r);
    glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(points.size()));
    glDisableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
}

void draw_box(const cloudindex::Box3d& bounds)
{
    glBegin(GL_LINES);
    for (std::size_t corner = 0; corner < 8; ++corner)
        for (std::size_t axis = 0; axis < 3; ++axis)
        {
            const auto bit = std::size_t{1} << axis;
            if (corner & bit) continue;
            for (const auto endpoint : {corner, corner | bit})
                glVertex3d(endpoint & 1 ? bounds.max.x : bounds.min.x,
                           endpoint & 2 ? bounds.max.y : bounds.min.y,
                           endpoint & 4 ? bounds.max.z : bounds.min.z);
        }
    glEnd();
}

void draw_world(const Cloud& cloud, const BoxQuery& query,
                const cloudindex::viewer::OrbitCamera& camera, bool show_grid, bool show_cells)
{
    glViewport(0,0,static_cast<GLsizei>(scene_width),static_cast<GLsizei>(window_height));
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    const double top = std::tan(26.0 * std::numbers::pi / 180.0);
    const double right = top * static_cast<double>(scene_width) / window_height;
    glFrustum(-right,right,-top,top,1.0,2000.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glTranslated(0.0,0.0,-camera.distance);
    glRotated(camera.pitch,1.0,0.0,0.0);
    glRotated(camera.yaw,0.0,1.0,0.0);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_LIGHTING);
    glDisable(GL_BLEND);
    glLineWidth(1.f);

    if (show_grid)
    {
        glColor3f(0.13f,0.20f,0.25f);
        glBegin(GL_LINES);
        for (int coordinate = -140; coordinate <= 140; coordinate += 20)
        {
            glVertex3d(coordinate,-100.0,-140.0); glVertex3d(coordinate,-100.0,140.0);
            glVertex3d(-140.0,-100.0,coordinate); glVertex3d(140.0,-100.0,coordinate);
        }
        glEnd();
    }

    // Bounding cube and RGB orientation axes.
    glColor3f(0.20f,0.34f,0.39f);
    cloudindex::Box3d scene_bounds;
    for (std::size_t axis = 0; axis < 3; ++axis)
    {
        scene_bounds.min[axis] = cloud.scene_coordinate(cloud.bounds.min[axis], axis);
        scene_bounds.max[axis] = cloud.scene_coordinate(cloud.bounds.max[axis], axis);
    }
    draw_box(scene_bounds);
    glLineWidth(2.f);
    glBegin(GL_LINES);
    glColor3f(0.95f,0.40f,0.37f); glVertex3f(0,0,0); glVertex3f(130,0,0);
    glColor3f(0.48f,0.84f,0.50f); glVertex3f(0,0,0); glVertex3f(0,130,0);
    glColor3f(0.45f,0.62f,1.00f); glVertex3f(0,0,0); glVertex3f(0,0,130);
    glEnd();
    glLineWidth(1.f);

    if (show_cells && !cloud.cell_lines.empty())
    {
        glColor3f(0.19f, 0.39f, 0.35f);
        glEnableClientState(GL_VERTEX_ARRAY);
        glVertexPointer(3, GL_FLOAT, static_cast<GLsizei>(sizeof(cloud.cell_lines.front())),
                        cloud.cell_lines.data());
        glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(cloud.cell_lines.size()));
        glDisableClientState(GL_VERTEX_ARRAY);
    }

    draw_points(cloud.rendered, cloud.rendered.size() > 10000 ? 1.6f : 2.5f);
    if (query.visible)
    {
        draw_points(query.highlights, 4.f);
        glColor3f(1.f, 0.68f, 0.26f);
        glLineWidth(2.f);
        draw_box(query.bounds());
        glLineWidth(1.f);
    }
}
} // namespace

int main(int argc, char* argv[])
{
    bool smoke = false;
    std::optional<std::filesystem::path> import_path;
    bool kitti = false;
    bool clustered = false;
    for (int i = 1; i < argc; ++i)
    {
        const std::string_view argument(argv[i]);
        if (argument == "--smoke-test") smoke = true;
        else if (argument == "--clustered" && !import_path && !clustered) clustered = true;
        else if ((argument == "--csv" || argument == "--kitti") && !import_path
                 && !clustered && i + 1 < argc && argv[i + 1][0] != '-')
        {
            kitti = argument == "--kitti";
            import_path = argv[++i];
        }
        else
        {
            std::cerr << "Usage: cloudindex_visualizer_3d [--csv <path> | --kitti <path> | --clustered] [--smoke-test]\n";
            return 1;
        }
    }
    std::size_t count_index = 2;
    const auto make_seeded_cloud = [clustered](std::size_t count)
    {
        if (clustered)
        {
            constexpr std::array<cloudindex::Point3d, 3> centers{{{-50,-30,30}, {40,40,40}, {30,-40,-45}}};
            return make_cloud(cloudindex::generate_clustered_points<3>(count, centers, 9.0, 42), true);
        }
        return make_cloud(cloudindex::generate_uniform_points<3>(count, -100.0, 100.0, 42), false);
    };
    Cloud cloud;
    try
    {
        if (kitti)
        {
            const auto scan = cloudindex::load_kitti_scan(*import_path);
            std::vector<cloudindex::Point3d> points;
            points.reserve(scan.size());
            for (const auto& sample : scan) points.push_back(sample.position);
            cloud = make_cloud(std::move(points), true);
            for (std::size_t i = 0; i < scan.size(); ++i)
            {
                const float brightness = 0.25f + 0.75f * std::clamp(scan[i].intensity, 0.f, 1.f);
                cloud.rendered[i].r = brightness;
                cloud.rendered[i].g = brightness;
                cloud.rendered[i].b = brightness;
            }
        }
        else if (import_path) cloud = make_cloud(cloudindex::load_point_cloud_csv(*import_path), true);
        else cloud = make_seeded_cloud(point_counts[count_index]);
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    sf::ContextSettings settings;
    settings.depthBits = 24;
    settings.majorVersion = 2;
    settings.minorVersion = 1;
    sf::RenderWindow window(sf::VideoMode({window_width,window_height}),"CloudIndex | 3D explorer",
        sf::Style::Titlebar | sf::Style::Close, sf::State::Windowed,settings);
    window.setFramerateLimit(60);
    if (window.getSettings().depthBits < 16)
    {
        std::cerr << "The 3D viewer requires an OpenGL depth buffer.\n";
        return 1;
    }

    sf::Font font;
    if (!font.openFromFile(std::string(CLOUDINDEX_ASSET_DIR) + "/tuffy.ttf"))
    {
        std::cerr << "Could not load the bundled viewer font.\n";
        return 1;
    }
    const sf::Color bright(231,238,247), muted(151,166,187), cyan(99,210,225);
    const auto text = [&](const std::string& value, unsigned int size, float x, float y, sf::Color color)
    {
        sf::Text label(font,value,size);
        label.setPosition({x,y}); label.setFillColor(color); return label;
    };
    auto scene_label = text("POINT CLOUD / 3D",16,24,20,muted);
    auto scene_hint = text("Drag to orbit  /  Scroll to zoom",16,24,754,muted);
    auto title = text("CloudIndex",32,904,32,bright);
    auto subtitle = text("3D EXPLORER",16,904,80,cyan);
    auto count_label = text(kitti ? "KITTI POINT CLOUD" : import_path ? "CSV POINT CLOUD" : "SEEDED POINT CLOUD  [ / ]",15,904,142,muted);
    auto count_value = text(std::to_string(cloud.points.size()),36,904,170,cyan);
    auto distribution = text(kitti ? "Reflectance shading / fitted view" : import_path ? "Imported XYZ / fitted view"
                             : clustered ? "Clustered / seed 42 / fitted view" : "Uniform / seed 42 / 3 dimensions",15,904,222,muted);
    auto camera_label = text("ORBIT CAMERA",15,904,284,muted);
    auto camera_value = text("",21,904,314,bright);
    auto axis_legend = text("X  red     Y  green     Z  blue",15,904,400,muted);
    auto reset_text = text("Reset view  [R]",17,920,449,bright);
    auto auto_text = text("Auto orbit: off  [Space]",17,920,493,bright);
    auto octree_label = text("OCTREE CELLS  [V]",15,904,540,cyan);
    auto octree_value = text("",17,904,568,bright);
    auto query_label = text("BOX SEARCH  [B]",15,904,630,sf::Color(255,174,66));
    auto query_value = text("",16,904,650,bright);
    auto instructions = text("A/D: X  |  S/W: Y  |  Q/E: Z\n"
                             "J/U: resize  |  Home: reset box\n"
                             "G: grid  |  Esc: close",15,904,728,muted);
    sf::RectangleShape panel({320.f,800.f}); panel.setPosition({880.f,0}); panel.setFillColor(sf::Color(22,30,43));
    sf::RectangleShape reset_button({272.f,34.f}); reset_button.setPosition({904,444}); reset_button.setFillColor(sf::Color(42,58,77));
    sf::RectangleShape auto_button({272.f,34.f}); auto_button.setPosition({904,488}); auto_button.setFillColor(sf::Color(42,58,77));
    sf::RectangleShape fewer_button({28.f,28.f}); fewer_button.setPosition({1104,182}); fewer_button.setFillColor(sf::Color(42,58,77));
    sf::RectangleShape more_button({28.f,28.f}); more_button.setPosition({1148,182}); more_button.setFillColor(sf::Color(42,58,77));
    auto fewer_text = text("-",21,1112,181,bright);
    auto more_text = text("+",21,1153,181,bright);

    cloudindex::viewer::OrbitCamera camera;
    BoxQuery query;
    const auto refresh_query = [&]()
    {
        query.refresh(cloud);
        query_label.setString(query.visible ? "BOX SEARCH  [B]" : "BOX SEARCH OFF  [B]");
        query_value.setString(query.visible
            ? "Matches: " + std::to_string(query.result.points.size())
                + "  |  Checked: " + std::to_string(query.result.stats.point_checks)
                + ((import_path || clustered) ? "\nView center: " : "\nCenter: ") + decimal(query.center.x) + ", " + decimal(query.center.y)
                + ", " + decimal(query.center.z)
                + ((import_path || clustered) ? "\nView side: " : "\nSide: ") + decimal(2.0 * query.half_size)
            : "Press B to show the query.");
    };
    refresh_query();
    bool show_grid = true, auto_orbit = false, show_cells = true;
    std::optional<sf::Vector2i> drag_position;
    const auto change_count = [&](int direction)
    {
        if (import_path || (direction < 0 && count_index == 0)
            || (direction > 0 && count_index + 1 == point_counts.size())) return;
        count_index = direction < 0 ? count_index - 1 : count_index + 1;
        cloud = make_seeded_cloud(point_counts[count_index]);
        refresh_query();
        count_value.setString(std::to_string(cloud.points.size()));
    };
    const auto set_auto = [&]()
    {
        auto_orbit = !auto_orbit;
        auto_text.setString(auto_orbit ? "Auto orbit: on  [Space]" : "Auto orbit: off  [Space]");
    };
    sf::Clock frame_clock;
    unsigned int frames = 0;
    while (window.isOpen())
    {
        const float dt = std::min(frame_clock.restart().asSeconds(),0.1f);
        while (const auto event = window.pollEvent())
        {
            if (event->is<sf::Event::Closed>()) window.close();
            if (const auto* key = event->getIf<sf::Event::KeyPressed>())
            {
                using Key = sf::Keyboard::Key;
                if (key->code == Key::Escape) window.close();
                if (key->code == Key::R) camera.reset();
                if (key->code == Key::G) show_grid = !show_grid;
                if (key->code == Key::V) show_cells = !show_cells;
                if (key->code == Key::Space) set_auto();
                if (key->code == Key::Left) camera.orbit(-5,0);
                if (key->code == Key::Right) camera.orbit(5,0);
                if (key->code == Key::Up) camera.orbit(0,-5);
                if (key->code == Key::Down) camera.orbit(0,5);
                if (key->code == Key::Equal || key->code == Key::Add) camera.zoom(1);
                if (key->code == Key::Hyphen || key->code == Key::Subtract) camera.zoom(-1);
                if (key->code == Key::LBracket) change_count(-1);
                if (key->code == Key::RBracket) change_count(1);

                // Change the query in world coordinates, independently of the camera.
                bool query_changed = true;
                switch (key->code)
                {
                    case Key::B: query.visible = !query.visible; break;
                    case Key::A: query.center.x -= 5.0; break;
                    case Key::D: query.center.x += 5.0; break;
                    case Key::S: query.center.y -= 5.0; break;
                    case Key::W: query.center.y += 5.0; break;
                    case Key::Q: query.center.z -= 5.0; break;
                    case Key::E: query.center.z += 5.0; break;
                    case Key::J: query.half_size = std::max(5.0, query.half_size - 5.0); break;
                    case Key::U: query.half_size = std::min(200.0, query.half_size + 5.0); break;
                    case Key::Home: query.center = {}; query.half_size = 40.0; break;
                    default: query_changed = false; break;
                }
                if (query_changed) refresh_query();
            }
            if (const auto* click = event->getIf<sf::Event::MouseButtonPressed>();
                click && click->button == sf::Mouse::Button::Left)
            {
                const auto position = window.mapPixelToCoords(click->position);
                if (position.x < static_cast<float>(scene_width)) drag_position = click->position;
                else if (reset_button.getGlobalBounds().contains(position)) camera.reset();
                else if (auto_button.getGlobalBounds().contains(position)) set_auto();
                else if (fewer_button.getGlobalBounds().contains(position)) change_count(-1);
                else if (more_button.getGlobalBounds().contains(position)) change_count(1);
            }
            if (const auto* moved = event->getIf<sf::Event::MouseMoved>(); moved && drag_position)
            {
                camera.orbit(static_cast<double>(moved->position.x - drag_position->x)*0.35,
                             static_cast<double>(moved->position.y - drag_position->y)*0.35);
                drag_position = moved->position;
            }
            if (const auto* released = event->getIf<sf::Event::MouseButtonReleased>();
                released && released->button == sf::Mouse::Button::Left) drag_position.reset();
            if (const auto* wheel = event->getIf<sf::Event::MouseWheelScrolled>();
                wheel && wheel->wheel == sf::Mouse::Wheel::Vertical && wheel->position.x < static_cast<int>(scene_width))
                camera.zoom(wheel->delta);
            if (event->is<sf::Event::FocusLost>()) drag_position.reset();
        }
        if (!window.isOpen()) break;
        if (auto_orbit) camera.orbit(15.0*dt,0);
        glClearColor(0.045f,0.065f,0.09f,1.f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        draw_world(cloud,query,camera,show_grid,show_cells);
        if (smoke && glGetError() != GL_NO_ERROR)
        {
            std::cerr << "OpenGL drawing error during 3D smoke test.\n";
            return 2;
        }
        window.pushGLStates();
        camera_value.setString("Yaw    " + decimal(camera.yaw) + " deg\nPitch   " + decimal(camera.pitch)
            + " deg\nZoom  " + decimal(camera.distance));
        octree_label.setString(show_cells ? "OCTREE CELLS: ON  [V]" : "OCTREE CELLS: OFF  [V]");
        octree_value.setString("Leaves: " + std::to_string(cloud.leaf_count)
            + "\nCapacity: " + std::to_string(leaf_capacity)
            + "\nDepth: " + std::to_string(cloud.observed_depth)
            + " / " + std::to_string(max_tree_depth));
        window.draw(panel);
        window.draw(reset_button); window.draw(auto_button);
        if (!import_path)
        {
            window.draw(fewer_button); window.draw(more_button);
            window.draw(fewer_text); window.draw(more_text);
        }
        for (const auto* label : {&scene_label,&scene_hint,&title,&subtitle,&count_label,&count_value,
            &distribution,&camera_label,&camera_value,&axis_legend,&reset_text,&auto_text,
            &instructions,&octree_label,&octree_value,&query_label,&query_value}) window.draw(*label);
        window.popGLStates();
        window.display();
        if (smoke && ++frames == 60) window.close();
    }
    if (smoke) std::cout << "3D window smoke completed: " << frames << " frames rendered.\n";
}
