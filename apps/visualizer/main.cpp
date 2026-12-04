#include "cloudindex/dataset.hpp"
#include "cloudindex/brute_force.hpp"
#include "cloudindex/kdtree.hpp"
#include "cloudindex/quadtree.hpp"

#include <SFML/Graphics.hpp>
#include <algorithm>
#include <array>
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

    constexpr std::array<std::size_t, 4> pointCounts{100, 1000, 10000, 100000};
    std::size_t pointCountIndex = 1;
    const double lowerBound = 50.0;
    const double upperBound = 750.0;
    const unsigned int seed = 42;
    const sf::Color background(15, 21, 31);
    const sf::Color pointColor(99, 210, 225);
    const sf::Color selectionColor(255, 191, 92);

    std::vector<Point2d> points = generate_uniform_points(
        pointCounts[pointCountIndex], lowerBound, upperBound, seed);
    KDTree tree;
    tree.build(points);
    QuadTree quadtree(16, 20);
    quadtree.build(points, {{lowerBound, lowerBound}, {upperBound, upperBound}});

    // Batch points into one draw call, including at 100,000 points.
    sf::VertexArray pointVertices(sf::PrimitiveType::Triangles);
    const auto rebuildPointGeometry = [&]()
    {
        const float radius = points.size() > 10000 ? 0.65f
                           : points.size() > 1000 ? 1.25f : 2.5f;
        const std::array<sf::Vector2f, 6> offsets{{
            {-radius,-radius}, {radius,-radius}, {radius,radius},
            {-radius,-radius}, {radius,radius}, {-radius,radius}
        }};
        pointVertices.resize(points.size() * offsets.size());
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            const sf::Vector2f position{static_cast<float>(points[i].x), static_cast<float>(points[i].y)};
            for (std::size_t corner = 0; corner < offsets.size(); ++corner)
                pointVertices[i * offsets.size() + corner] = sf::Vertex{position + offsets[corner], pointColor};
        }
    };
    const auto colorPoint = [&](std::size_t index, sf::Color color)
    {
        for (std::size_t corner = 0; corner < 6; ++corner)
            pointVertices[index * 6 + corner].color = color;
    };
    rebuildPointGeometry();

    sf::VertexArray grid(sf::PrimitiveType::Lines);
    const sf::Color gridColor(29, 40, 55);
    for (float coordinate = 50.f; coordinate <= 750.f; coordinate += 100.f)
    {
        grid.append(sf::Vertex{{coordinate, 50.f}, gridColor});
        grid.append(sf::Vertex{{coordinate, 750.f}, gridColor});
        grid.append(sf::Vertex{{50.f, coordinate}, gridColor});
        grid.append(sf::Vertex{{750.f, coordinate}, gridColor});
    }

    // Quadtree leaf outlines are also batched, and rebuilt only with the dataset.
    sf::VertexArray quadLines(sf::PrimitiveType::Lines);
    std::size_t quadCellCount = 0;
    const auto collectCells = [&](const auto& self, const QuadNode* node) -> void
    {
        if (!node) return;
        if (node->is_leaf())
        {
            ++quadCellCount;
            const float x1 = static_cast<float>(node->bounds.min.x);
            const float y1 = static_cast<float>(node->bounds.min.y);
            const float x2 = static_cast<float>(node->bounds.max.x);
            const float y2 = static_cast<float>(node->bounds.max.y);
            const sf::Color color(89,166,143,140);
            for (const auto& position : std::array<sf::Vector2f,8>{{
                {x1,y1},{x2,y1},{x2,y1},{x2,y2},{x2,y2},{x1,y2},{x1,y2},{x1,y1}}})
                quadLines.append(sf::Vertex{position, color});
            return;
        }
        for (const auto& child : node->children) self(self, child.get());
    };
    collectCells(collectCells, quadtree.root());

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
    sf::RectangleShape backendButton({268.f, 30.f});
    backendButton.setPosition({826.f, 96.f});
    backendButton.setFillColor(sf::Color(42, 58, 77));
    auto backendLabel = makeText("Backend: Brute force [Tab]", 16u, 100.f, pointColor);
    auto evaluationLabel = makeText("DISTANCE EVALUATIONS", 17u, 144.f, muted);
    auto evaluationValue = makeText("--", 54u, 173.f, selectionColor);
    auto evaluationHint = makeText("Point-to-query distances checked", 16u, 247.f, muted);
    auto nearestLabel = makeText("MATCH COUNT", 17u, 322.f, muted);
    auto nearestValue = makeText("--", 38u, 351.f, bright);
    auto queryDetail = makeText("Nearest index: --", 18u, 405.f, muted);
    auto radiusDetail = makeText("Radius: --", 18u, 536.f, muted);
    auto datasetLabel = makeText("DATASET  [ / ]", 17u, 448.f, muted);
    auto datasetValue = makeText(std::to_string(points.size()) + " points", 28u, 477.f, pointColor);
    sf::RectangleShape decreasePointsButton({28.f,28.f});
    decreasePointsButton.setPosition({1028.f,477.f});
    decreasePointsButton.setFillColor(sf::Color(42,58,77));
    sf::RectangleShape increasePointsButton({28.f,28.f});
    increasePointsButton.setPosition({1066.f,477.f});
    increasePointsButton.setFillColor(sf::Color(42,58,77));
    auto decreasePointsLabel = makeText("-", 22u, 476.f, bright);
    decreasePointsLabel.setPosition({1036.f,476.f});
    auto increasePointsLabel = makeText("+", 22u, 476.f, bright);
    increasePointsLabel.setPosition({1071.f,476.f});
    auto guidance = makeText("Click button / Tab: switch backend.\n"
                             "Left click: nearest neighbor.\n"
                             "K / Shift + left: k-nearest.\n"
                             "Up / Down: change k.\n"
                             "Right click: radius search (75).\n"
                             "B: box mode, then drag.\n"
                             "Q: quadtree box search.\n"
                             "V: toggle quadtree cells.\n"
                             "Orange marks matching points.", 16u, 590.f, muted);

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

    sf::RectangleShape rangeRectangle;
    rangeRectangle.setFillColor(sf::Color(255, 191, 92, 20));
    rangeRectangle.setOutlineColor(selectionColor);
    rangeRectangle.setOutlineThickness(2.f);
    bool rangeMode = false;
    std::optional<Box2d> rangeBounds;
    std::optional<sf::Vector2f> dragStart;

    SearchResult nearestPoint;
    enum class Backend { BruteForce, KDTree, QuadTree };
    Backend backend = Backend::BruteForce;
    bool showQuadCells = true;
    bool radiusMode = false;
    bool kNearestMode = false;
    std::size_t k = 10;
    std::optional<sf::Vector2f> lastQuery;
    std::vector<std::size_t> kSelected;
    radiusDetail.setString("k: " + std::to_string(k) + " | Radius: 75");

    // Reuse the last query and mode when switching backends or changing k.
    const auto runQuery = [&]()
    {
        backendLabel.setString(backend == Backend::QuadTree ? "Backend: Quadtree [Tab]"
            : backend == Backend::KDTree ? "Backend: KD-tree [Tab]"
                                        : "Backend: Brute force [Tab]");
        if (!lastQuery && !rangeMode)
            return;
        const auto position = lastQuery.value_or(sf::Vector2f{400.f, 400.f});
        const Point2d query{position.x, position.y};
        for (std::size_t vertex = 0; vertex < pointVertices.getVertexCount(); ++vertex)
            pointVertices[vertex].color = pointColor;
        nearestPoint = {};
        kSelected.clear();
        radiusDetail.setString("k: " + std::to_string(k) + " | Radius: 75");

        evaluationLabel.setString(rangeMode ? "POINT CHECKS" : "DISTANCE EVALUATIONS");
        evaluationHint.setString(rangeMode ? "Point-in-box checks performed"
                                           : "Point-to-query distances checked");
        if (rangeMode)
        {
            algorithm.setString(backend == Backend::QuadTree ? "Quadtree box range search"
                : backend == Backend::KDTree ? "KD-tree box range search"
                                             : "Brute-force box range search");
            if (backend == Backend::QuadTree)
                radiusDetail.setString("Cells: " + std::to_string(quadCellCount) + " | capacity: 16");
            if (!rangeBounds)
            {
                nearestValue.setString("--");
                evaluationValue.setString("--");
                queryDetail.setString("Drag a rectangle on the plot");
                return;
            }
            const auto result = backend == Backend::QuadTree ? quadtree.range_search(*rangeBounds)
                : backend == Backend::KDTree ? tree.range_search(*rangeBounds)
                                             : range_search(points, *rangeBounds);
            for (const auto index : result.points)
                colorPoint(index, selectionColor);
            rangeRectangle.setPosition({static_cast<float>(rangeBounds->min.x),
                                        static_cast<float>(rangeBounds->min.y)});
            rangeRectangle.setSize({static_cast<float>(rangeBounds->max.x - rangeBounds->min.x),
                                    static_cast<float>(rangeBounds->max.y - rangeBounds->min.y)});
            nearestValue.setString(std::to_string(result.points.size()));
            evaluationValue.setString(std::to_string(result.stats.point_checks));
            queryDetail.setString("Points inside / on rectangle");
        }
        else if (radiusMode)
        {
            const auto result = (backend == Backend::KDTree) ? tree.radius_search(query, queryRadius)
                                          : radius_search(points, query, queryRadius);
            for (const auto index : result.points)
                colorPoint(index, selectionColor);
            radiusCircle.setPosition(*lastQuery);
            algorithm.setString((backend == Backend::KDTree) ? "KD-tree radius search"
                                          : "Brute-force radius search");
            nearestValue.setString(std::to_string(result.points.size()));
            evaluationValue.setString(std::to_string(result.stats.distance_evaluations));
            queryDetail.setString("All points on or inside circle");
        }
        else if (kNearestMode)
        {
            auto result = (backend == Backend::KDTree) ? tree.k_nearest_neighbors(query, k)
                                    : k_nearest_neighbors(points, query, k);
            kSelected = std::move(result.points);
            for (const auto index : kSelected)
                colorPoint(index, selectionColor);
            algorithm.setString((backend == Backend::KDTree) ? "KD-tree k-nearest"
                                          : "Brute-force k-nearest");
            nearestValue.setString(std::to_string(kSelected.size()));
            evaluationValue.setString(std::to_string(result.stats.distance_evaluations));
            queryDetail.setString("Requested k: " + std::to_string(k));
        }
        else
        {
            nearestPoint = (backend == Backend::KDTree) ? tree.nearest_neighbor(query)
                                     : nearest_neighbor(points, query);
            algorithm.setString((backend == Backend::KDTree) ? "KD-tree nearest neighbor"
                                          : "Brute-force nearest neighbor");
            nearestValue.setString(!nearestPoint.points.empty() ? "1" : "0");
            queryDetail.setString(!nearestPoint.points.empty()
                ? "Nearest index: " + std::to_string(nearestPoint.points.front())
                : "Nearest index: none");
            evaluationValue.setString(std::to_string(nearestPoint.stats.distance_evaluations));
        }
    };

    const auto changePointCount = [&](int direction)
    {
        if ((direction < 0 && pointCountIndex == 0)
            || (direction > 0 && pointCountIndex + 1 == pointCounts.size()))
            return;
        const auto next = direction < 0 ? pointCountIndex - 1 : pointCountIndex + 1;
        auto newPoints = generate_uniform_points(pointCounts[next], lowerBound, upperBound, seed);
        KDTree newTree;
        newTree.build(newPoints);
        QuadTree newQuad(16,20);
        newQuad.build(newPoints, {{lowerBound,lowerBound},{upperBound,upperBound}});
        points = std::move(newPoints);
        tree = std::move(newTree);
        quadtree = std::move(newQuad);
        pointCountIndex = next;
        dragStart.reset();
        k = std::min(k, points.size());
        rebuildPointGeometry();
        quadLines.clear();
        quadCellCount = 0;
        collectCells(collectCells, quadtree.root());
        datasetValue.setString(std::to_string(points.size()) + " points");
        runQuery();
    };

    const auto toggleBackend = [&]()
    {
        if (rangeMode)
            backend = backend == Backend::BruteForce ? Backend::KDTree
                    : backend == Backend::KDTree ? Backend::QuadTree : Backend::BruteForce;
        else
            backend = backend == Backend::BruteForce ? Backend::KDTree : Backend::BruteForce;
        // Quadtree supports box queries; other modes cycle through their two backends.
        backendLabel.setString(backend == Backend::QuadTree ? "Backend: Quadtree [Tab]"
            : backend == Backend::KDTree ? "Backend: KD-tree [Tab]"
                                        : "Backend: Brute force [Tab]");
        if (!lastQuery && !rangeMode)
            algorithm.setString(backend == Backend::KDTree ? "KD-tree nearest neighbor"
                                                          : "Brute-force nearest neighbor");
        runQuery();
    };

    const auto updateRange = [&](sf::Vector2i pixel)
    {
        const auto position = window.mapPixelToCoords(pixel);
        const sf::Vector2f end{std::clamp(position.x, 0.f, 799.f),
                              std::clamp(position.y, 0.f, 799.f)};
        rangeBounds = Box2d{{std::min(dragStart->x, end.x), std::min(dragStart->y, end.y)},
                            {std::max(dragStart->x, end.x), std::max(dragStart->y, end.y)}};
        runQuery();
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
                if (key->code == sf::Keyboard::Key::LBracket)
                    changePointCount(-1);
                if (key->code == sf::Keyboard::Key::RBracket)
                    changePointCount(1);
                if (key->code == sf::Keyboard::Key::Tab)
                    toggleBackend();
                if (key->code == sf::Keyboard::Key::V)
                    showQuadCells = !showQuadCells;
                if (key->code == sf::Keyboard::Key::Q)
                {
                    backend = Backend::QuadTree;
                    if (!rangeBounds)
                        rangeBounds = Box2d{{300.0, 300.0}, {500.0, 500.0}};
                    rangeMode = true;
                    radiusMode = false;
                    kNearestMode = false;
                    dragStart.reset();
                    runQuery();
                }
                if (key->code == sf::Keyboard::Key::B)
                {
                    rangeMode = true;
                    radiusMode = false;
                    kNearestMode = false;
                    runQuery();
                }
                if (key->code == sf::Keyboard::Key::K)
                {
                    rangeMode = false;
                    dragStart.reset();
                    if (!lastQuery)
                        lastQuery = sf::Vector2f{400.f, 400.f};
                    if (backend == Backend::QuadTree)
                        backend = Backend::KDTree;
                    radiusMode = false;
                    kNearestMode = true;
                    runQuery();
                }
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
                const auto clickPosition = window.mapPixelToCoords(click->position);
                if (click->button == sf::Mouse::Button::Left)
                {
                    if (decreasePointsButton.getGlobalBounds().contains(clickPosition))
                        changePointCount(-1);
                    if (increasePointsButton.getGlobalBounds().contains(clickPosition))
                        changePointCount(1);
                }
                if (click->button == sf::Mouse::Button::Left
                    && backendButton.getGlobalBounds().contains(clickPosition))
                    toggleBackend();
                if ((click->button == sf::Mouse::Button::Left
                     || click->button == sf::Mouse::Button::Right)
                    && click->position.x >= 0 && click->position.x < 800
                    && click->position.y >= 0 && click->position.y < 800)
                {
                    if (rangeMode && click->button == sf::Mouse::Button::Left)
                    {
                        dragStart = window.mapPixelToCoords(click->position);
                        updateRange(click->position);
                        continue;
                    }
                    rangeMode = false;
                    if (backend == Backend::QuadTree)
                        backend = Backend::KDTree;
                    lastQuery = window.mapPixelToCoords(click->position);
                    radiusMode = click->button == sf::Mouse::Button::Right;
                    kNearestMode = !radiusMode
                        && (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::LShift)
                            || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::RShift));
                    runQuery();
                }
            }
            if (const auto* moved = event->getIf<sf::Event::MouseMoved>(); moved && dragStart)
                updateRange(moved->position);
            if (const auto* released = event->getIf<sf::Event::MouseButtonReleased>();
                released && released->button == sf::Mouse::Button::Left && dragStart)
            {
                updateRange(released->position);
                dragStart.reset();
            }
            if (event->is<sf::Event::FocusLost>())
                dragStart.reset();
        }

        if (!window.isOpen())
            break;

        window.clear(background);
        window.draw(grid);
        if (rangeMode && backend == Backend::QuadTree && showQuadCells)
            window.draw(quadLines);
        if (rangeMode && rangeBounds)
            window.draw(rangeRectangle);
        else if (radiusMode)
            window.draw(radiusCircle);
        window.draw(pointVertices);


        for (const auto index : kSelected)
        {
            selectedMarker.setPosition({static_cast<float>(points[index].x), static_cast<float>(points[index].y)});
            window.draw(selectedMarker);
        }

        if (!nearestPoint.points.empty())
        {
            const auto& nearest = points[nearestPoint.points.front()];
            const sf::Vector2f position{static_cast<float>(nearest.x), static_cast<float>(nearest.y)};
            selectionRing.setPosition(position);
            selectedMarker.setPosition(position);
            window.draw(selectionRing);
            window.draw(selectedMarker);
        }


        window.draw(panel);
        window.draw(divider);
        window.draw(evaluationCard);
        window.draw(backendButton);
        window.draw(decreasePointsButton);
        window.draw(increasePointsButton);
        for (const auto* text : {&heading, &algorithm, &backendLabel, &evaluationLabel,
                                &evaluationValue, &evaluationHint, &nearestLabel,
                                &nearestValue, &queryDetail, &radiusDetail,
                                &datasetLabel, &datasetValue, &decreasePointsLabel,
                                &increasePointsLabel, &guidance})
            window.draw(*text);
        window.display();

        if (smoke && ++frames == 60u)
            window.close();
    }
    if (smoke)
        std::cout << "Window smoke completed: " << frames << " frames rendered.\n";
}
