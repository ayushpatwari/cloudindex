#include "cloudindex/dataset.hpp"
#include "cloudindex/brute_force.hpp"

#include <SFML/Graphics.hpp>
#include <iostream>
#include <optional>
#include <string_view>
#include <vector>
#include <string>
#include <utility>

using namespace cloudindex;

int main(int argc, char* argv[])
{
    const bool smoke = argc == 2 && std::string_view(argv[1]) == "--smoke-test";
    sf::RenderWindow window(sf::VideoMode({1120u, 800u}),
        "CloudIndex | Spatial search",
        sf::Style::Titlebar | sf::Style::Close);
    window.setFramerateLimit(60u);
    unsigned int frames = 0;

    const std::size_t pointCount = 1000;
    const double lowerBound = 50.0;
    const double upperBound = 750.0;
    const unsigned int seed = 42;
    const sf::Color background(15, 21, 31);
    const sf::Color pointColor(99, 210, 225);
    const sf::Color selectionColor(255, 191, 92);

    const std::vector<Point2d> points = generate_uniform_points(
        pointCount, lowerBound, upperBound, seed);

    // Circle markers stay readable instead of occupying just one pixel.
    constexpr float pointRadius = 2.5f;
    std::vector<sf::CircleShape> markers;
    markers.reserve(points.size());
    for (const auto& point : points)
    {
        sf::CircleShape marker(pointRadius, 12u);
        marker.setOrigin({pointRadius, pointRadius});
        marker.setPosition({static_cast<float>(point.x), static_cast<float>(point.y)});
        marker.setFillColor(pointColor);
        markers.push_back(marker);
    }

    sf::VertexArray grid(sf::PrimitiveType::Lines);
    const sf::Color gridColor(29, 40, 55);
    for (float coordinate = 50.f; coordinate <= 750.f; coordinate += 100.f)
    {
        grid.append(sf::Vertex{{coordinate, 50.f}, gridColor});
        grid.append(sf::Vertex{{coordinate, 750.f}, gridColor});
        grid.append(sf::Vertex{{50.f, coordinate}, gridColor});
        grid.append(sf::Vertex{{750.f, coordinate}, gridColor});
    }

    sf::CircleShape selectionRing(9.f, 32u);
    selectionRing.setOrigin({9.f, 9.f});
    selectionRing.setFillColor(sf::Color::Transparent);
    selectionRing.setOutlineColor(selectionColor);
    selectionRing.setOutlineThickness(2.f);

    sf::CircleShape selectedMarker(4.f, 20u);
    selectedMarker.setOrigin({4.f, 4.f});
    selectedMarker.setFillColor(selectionColor);

    // The font outlives every text object that refers to it.
    sf::Font font;
    if (!font.openFromFile(std::string(CLOUDINDEX_ASSET_DIR) + "/tuffy.ttf"))
    {
        std::cerr << "Could not load the bundled UI font.\n";
        return 1;
    }

    const auto makeText = [&font](const std::string& text, unsigned int size,
                                  float y, sf::Color color)
    {
        sf::Text label(font, text, size);
        label.setPosition({826.f, y});
        label.setFillColor(color);
        return label;
    };
    const sf::Color muted(151, 166, 187);
    const sf::Color bright(231, 238, 247);
    auto heading = makeText("QUERY INSPECTOR", 23u, 32.f, bright);
    auto algorithm = makeText("Brute-force nearest neighbor", 18u, 70.f, muted);
    auto evaluationLabel = makeText("DISTANCE EVALUATIONS", 17u, 144.f, muted);
    auto evaluationValue = makeText("--", 54u, 173.f, selectionColor);
    auto evaluationHint = makeText("Point-to-query distances checked", 16u, 247.f, muted);
    auto nearestLabel = makeText("MATCH COUNT", 17u, 322.f, muted);
    auto nearestValue = makeText("--", 38u, 351.f, bright);
    auto queryDetail = makeText("Nearest index: --", 18u, 405.f, muted);
    auto radiusDetail = makeText("Radius: --", 18u, 536.f, muted);
    auto datasetLabel = makeText("DATASET", 17u, 448.f, muted);
    auto datasetValue = makeText(std::to_string(points.size()) + " points", 28u, 477.f, pointColor);
    auto guidance = makeText("Left click: nearest neighbor.\n"
                             "Shift + left click: k-nearest.\n"
                             "Up / Down: change k.\n"
                             "Right click: radius search (75).\n\n"
                             "Orange marks matching points.", 17u, 602.f, muted);

    sf::RectangleShape panel({320.f, 800.f});
    panel.setPosition({800.f, 0.f});
    panel.setFillColor(sf::Color(22, 30, 43));
    sf::RectangleShape divider({1.f, 800.f});
    divider.setPosition({800.f, 0.f});
    divider.setFillColor(sf::Color(47, 61, 80));
    sf::RectangleShape evaluationCard({288.f, 154.f});
    evaluationCard.setPosition({816.f, 130.f});
    evaluationCard.setFillColor(sf::Color(31, 41, 57));

    constexpr double queryRadius = 75.0;
    sf::CircleShape radiusCircle(static_cast<float>(queryRadius), 96u);
    radiusCircle.setOrigin({static_cast<float>(queryRadius), static_cast<float>(queryRadius)});
    radiusCircle.setFillColor(sf::Color::Transparent);
    radiusCircle.setOutlineColor(selectionColor);
    radiusCircle.setOutlineThickness(2.f);

    Nearest nearestPoint;
    bool radiusMode = false;
    bool kNearestMode = false;
    std::size_t k = 10;
    std::optional<sf::Vector2f> lastQuery;
    std::vector<std::size_t> kSelected;
    radiusDetail.setString("k: " + std::to_string(k) + " | Radius: 75");

    // Keep query execution shared by clicks and live changes to k.
    const auto runQuery = [&]()
    {
        if (!lastQuery)
            return;
        const Point2d query{lastQuery->x, lastQuery->y};
        for (auto& marker : markers)
            marker.setFillColor(pointColor);
        nearestPoint = {};
        kSelected.clear();
        radiusDetail.setString("k: " + std::to_string(k) + " | Radius: 75");

        if (radiusMode)
        {
            const auto result = radius_search(points, query, queryRadius);
            for (const auto index : result.points)
                markers[index].setFillColor(selectionColor);
            radiusCircle.setPosition(*lastQuery);
            algorithm.setString("Brute-force radius search");
            nearestValue.setString(std::to_string(result.points.size()));
            evaluationValue.setString(std::to_string(result.evaluations));
            queryDetail.setString("All points on or inside circle");
        }
        else if (kNearestMode)
        {
            auto result = k_nearest_neighbors(points, query, k);
            kSelected = std::move(result.points);
            for (const auto index : kSelected)
                markers[index].setFillColor(selectionColor);
            algorithm.setString("Brute-force k-nearest");
            nearestValue.setString(std::to_string(kSelected.size()));
            evaluationValue.setString(std::to_string(result.evaluations));
            queryDetail.setString("Requested k: " + std::to_string(k));
        }
        else
        {
            nearestPoint = nearest_neighbor(points, query);
            algorithm.setString("Brute-force nearest neighbor");
            nearestValue.setString(nearestPoint.point ? "1" : "0");
            queryDetail.setString(nearestPoint.point
                ? "Nearest index: " + std::to_string(*nearestPoint.point)
                : "Nearest index: none");
            evaluationValue.setString(std::to_string(nearestPoint.evaluations));
        }
    };

    while (window.isOpen())
    {
        while (const auto event = window.pollEvent())
        {
            if (event->is<sf::Event::Closed>())
                window.close();
            if (const auto* key = event->getIf<sf::Event::KeyPressed>();
                key && key->code == sf::Keyboard::Key::Escape)
                window.close();

            if (const auto* key = event->getIf<sf::Event::KeyPressed>())
            {
                const auto previousK = k;
                if (key->code == sf::Keyboard::Key::Up && k < points.size())
                    ++k;
                if (key->code == sf::Keyboard::Key::Down && k > 1)
                    --k;
                if (k != previousK)
                {
                    radiusDetail.setString("k: " + std::to_string(k) + " | Radius: 75");
                    if (kNearestMode)
                        runQuery();
                }
            }

            if (const auto* click = event->getIf<sf::Event::MouseButtonPressed>())
            {
                if ((click->button == sf::Mouse::Button::Left
                     || click->button == sf::Mouse::Button::Right)
                    && click->position.x >= 0 && click->position.x < 800
                    && click->position.y >= 0 && click->position.y < 800)
                {
                    lastQuery = window.mapPixelToCoords(click->position);
                    radiusMode = click->button == sf::Mouse::Button::Right;
                    kNearestMode = !radiusMode
                        && (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::LShift)
                            || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::RShift));
                    runQuery();
                }
            }
        }

        if (!window.isOpen())
            break;

        window.clear(background);
        window.draw(grid);
        if (radiusMode)
            window.draw(radiusCircle);
        for (const auto& marker : markers)
            window.draw(marker);


        for (const auto index : kSelected)
        {
            selectedMarker.setPosition(markers[index].getPosition());
            window.draw(selectedMarker);
        }

        if (nearestPoint.point)
        {
            const auto position = markers[*nearestPoint.point].getPosition();
            selectionRing.setPosition(position);
            selectedMarker.setPosition(position);
            window.draw(selectionRing);
            window.draw(selectedMarker);
        }


        window.draw(panel);
        window.draw(divider);
        window.draw(evaluationCard);
        for (const auto* text : {&heading, &algorithm, &evaluationLabel,
                                &evaluationValue, &evaluationHint, &nearestLabel,
                                &nearestValue, &queryDetail, &radiusDetail,
                                &datasetLabel, &datasetValue, &guidance})
            window.draw(*text);
        window.display();

        if (smoke && ++frames == 60u)
            window.close();
    }
    if (smoke)
        std::cout << "Window smoke completed: " << frames << " frames rendered.\n";
}
