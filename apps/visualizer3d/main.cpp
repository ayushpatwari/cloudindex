#include "cloudindex/dataset.hpp"
#include "orbit_camera.hpp"

#include <SFML/Graphics.hpp>
#include <SFML/OpenGL.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <numbers>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace
{
constexpr unsigned int scene_width = 880;
constexpr unsigned int window_width = 1200;
constexpr unsigned int window_height = 800;
constexpr std::array<std::size_t,4> point_counts{100,1000,10000,100000};

struct RenderPoint { GLfloat x, y, z, r, g, b; };

std::vector<RenderPoint> make_cloud(std::size_t count)
{
    const auto points = cloudindex::generate_uniform_points<3>(count,-100.0,100.0,42);
    std::vector<RenderPoint> rendered;
    rendered.reserve(points.size());
    for (const auto& point : points)
    {
        const auto height = static_cast<float>((point.y + 100.0) / 200.0);
        rendered.push_back({static_cast<float>(point.x),static_cast<float>(point.y),static_cast<float>(point.z),
                            0.22f + height * 0.25f, 0.60f + height * 0.28f, 0.95f - height * 0.20f});
    }
    return rendered;
}

std::string decimal(double value)
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(1) << value;
    return out.str();
}

void draw_world(const std::vector<RenderPoint>& points,
                const cloudindex::viewer::OrbitCamera& camera, bool show_grid)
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
    glBegin(GL_LINES);
    for (std::size_t corner = 0; corner < 8; ++corner)
        for (std::size_t axis = 0; axis < 3; ++axis)
        {
            const auto bit = std::size_t{1} << axis;
            if (corner & bit) continue;
            for (const auto endpoint : {corner,corner | bit})
                glVertex3d(endpoint & 1 ? 100.0 : -100.0,
                           endpoint & 2 ? 100.0 : -100.0,
                           endpoint & 4 ? 100.0 : -100.0);
        }
    glEnd();
    glLineWidth(2.f);
    glBegin(GL_LINES);
    glColor3f(0.95f,0.40f,0.37f); glVertex3f(0,0,0); glVertex3f(130,0,0);
    glColor3f(0.48f,0.84f,0.50f); glVertex3f(0,0,0); glVertex3f(0,130,0);
    glColor3f(0.45f,0.62f,1.00f); glVertex3f(0,0,0); glVertex3f(0,0,130);
    glEnd();
    glLineWidth(1.f);

    // One point draw call, with per-point height colors and depth testing.
    glPointSize(points.size() > 10000 ? 1.6f : 2.5f);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(3,GL_FLOAT,static_cast<GLsizei>(sizeof(RenderPoint)), &points.front().x);
    glColorPointer(3,GL_FLOAT,static_cast<GLsizei>(sizeof(RenderPoint)), &points.front().r);
    glDrawArrays(GL_POINTS,0,static_cast<GLsizei>(points.size()));
    glDisableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
}
} // namespace

int main(int argc, char* argv[])
{
    const bool smoke = argc == 2 && std::string_view(argv[1]) == "--smoke-test";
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
    auto count_label = text("SEEDED POINT CLOUD  [ / ]",15,904,142,muted);
    auto count_value = text("10000",36,904,170,cyan);
    auto distribution = text("Uniform / seed 42 / 3 dimensions",15,904,222,muted);
    auto camera_label = text("ORBIT CAMERA",15,904,284,muted);
    auto camera_value = text("",21,904,314,bright);
    auto axis_legend = text("X  red     Y  green     Z  blue",15,904,400,muted);
    auto reset_text = text("Reset view  [R]",17,920,449,bright);
    auto auto_text = text("Auto orbit: off  [Space]",17,920,493,bright);
    auto instructions = text("Drag: orbit the point cloud\nScroll / +/-: zoom\nArrows: rotate view\nR: reset camera\nSpace: toggle auto orbit\nG: toggle ground grid\n[ / ]: change point count\nEsc: close viewer",16,904,555,muted);
    sf::RectangleShape panel({320.f,800.f}); panel.setPosition({880.f,0}); panel.setFillColor(sf::Color(22,30,43));
    sf::RectangleShape reset_button({272.f,34.f}); reset_button.setPosition({904,444}); reset_button.setFillColor(sf::Color(42,58,77));
    sf::RectangleShape auto_button({272.f,34.f}); auto_button.setPosition({904,488}); auto_button.setFillColor(sf::Color(42,58,77));
    sf::RectangleShape fewer_button({28.f,28.f}); fewer_button.setPosition({1104,182}); fewer_button.setFillColor(sf::Color(42,58,77));
    sf::RectangleShape more_button({28.f,28.f}); more_button.setPosition({1148,182}); more_button.setFillColor(sf::Color(42,58,77));
    auto fewer_text = text("-",21,1112,181,bright);
    auto more_text = text("+",21,1153,181,bright);

    cloudindex::viewer::OrbitCamera camera;
    std::size_t count_index = 2;
    auto cloud = make_cloud(point_counts[count_index]);
    bool show_grid = true, auto_orbit = false;
    std::optional<sf::Vector2i> drag_position;
    const auto change_count = [&](int direction)
    {
        if ((direction < 0 && count_index == 0)
            || (direction > 0 && count_index + 1 == point_counts.size())) return;
        count_index = direction < 0 ? count_index - 1 : count_index + 1;
        cloud = make_cloud(point_counts[count_index]);
        count_value.setString(std::to_string(cloud.size()));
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
                if (key->code == Key::Space) set_auto();
                if (key->code == Key::Left) camera.orbit(-5,0);
                if (key->code == Key::Right) camera.orbit(5,0);
                if (key->code == Key::Up) camera.orbit(0,-5);
                if (key->code == Key::Down) camera.orbit(0,5);
                if (key->code == Key::Equal || key->code == Key::Add) camera.zoom(1);
                if (key->code == Key::Hyphen || key->code == Key::Subtract) camera.zoom(-1);
                if (key->code == Key::LBracket) change_count(-1);
                if (key->code == Key::RBracket) change_count(1);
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
        draw_world(cloud,camera,show_grid);
        if (smoke && glGetError() != GL_NO_ERROR)
        {
            std::cerr << "OpenGL drawing error during 3D smoke test.\n";
            return 2;
        }
        window.pushGLStates();
        camera_value.setString("Yaw    " + decimal(camera.yaw) + " deg\nPitch   " + decimal(camera.pitch)
            + " deg\nZoom  " + decimal(camera.distance));
        window.draw(panel);
        window.draw(reset_button); window.draw(auto_button);
        window.draw(fewer_button); window.draw(more_button);
        for (const auto* label : {&scene_label,&scene_hint,&title,&subtitle,&count_label,&count_value,
            &distribution,&camera_label,&camera_value,&axis_legend,&reset_text,&auto_text,
            &instructions,&fewer_text,&more_text}) window.draw(*label);
        window.popGLStates();
        window.display();
        if (smoke && ++frames == 60) window.close();
    }
    if (smoke) std::cout << "3D window smoke completed: " << frames << " frames rendered.\n";
}
