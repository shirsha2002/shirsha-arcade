// Prism Breaker by Shirsha Mitra. C++17 / SFML 3.
#include <SFML/Graphics.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace
{
    constexpr unsigned int windowWidth = 900;
    constexpr unsigned int windowHeight = 700;
    constexpr float screenW = 900.0f;
    constexpr float screenH = 700.0f;
    constexpr float twoPi = 6.2831853f;

    constexpr int brickRows = 5;
    constexpr int brickColumns = 6;

    constexpr float fieldLeft = 40.0f;
    constexpr float fieldTop = 75.0f;
    constexpr float fieldRight = 860.0f;
    constexpr float fieldBottom = 645.0f;

    struct Brick
    {
        sf::FloatRect bounds;
        sf::Color color;
        bool alive = true;
    };

    struct Ball
    {
        sf::Vector2f position;
        sf::Vector2f velocity;
        std::vector<sf::Vector2f> trail;
    };

    struct Gift
    {
        sf::Vector2f position;
        int kind = 0; // 0 = wide paddle, 1 = slow ball, 2 = two balls
        float age = 0.0f;
        bool active = true;
    };

    struct Particle
    {
        sf::Vector2f position;
        sf::Vector2f velocity;
        sf::Color color;
        float life = 0.0f;
        float maxLife = 1.0f;
        float size = 3.0f;
    };

    struct Star
    {
        sf::Vector2f position;
        float size = 1.0f;
        float phase = 0.0f;
        float speed = 1.0f;
    };

    bool loadAnyFont(sf::Font& font)
    {
        const char* paths[] = {
            "C:/Windows/Fonts/segoeui.ttf",
            "C:/Windows/Fonts/arial.ttf",
            "/System/Library/Fonts/Supplemental/Arial.ttf",
            "/Library/Fonts/Arial.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
        };
        for (const char* path : paths)
        {
            if (font.openFromFile(path)) return true;
        }
        return false;
    }

    bool circleIntersects(const sf::Vector2f center, const float radius, const sf::FloatRect rectangle)
    {
        const float closestX = std::clamp(center.x, rectangle.position.x, rectangle.position.x + rectangle.size.x);
        const float closestY = std::clamp(center.y, rectangle.position.y, rectangle.position.y + rectangle.size.y);
        const float dx = center.x - closestX;
        const float dy = center.y - closestY;
        return dx * dx + dy * dy <= radius * radius;
    }

    sf::Color shade(sf::Color color, float factor)
    {
        const auto channel = [factor](std::uint8_t value)
        {
            return static_cast<std::uint8_t>(std::clamp(static_cast<float>(value) * factor, 0.0f, 255.0f));
        };
        return sf::Color(channel(color.r), channel(color.g), channel(color.b), color.a);
    }

    sf::Color withAlpha(sf::Color color, int alpha)
    {
        color.a = static_cast<std::uint8_t>(std::clamp(alpha, 0, 255));
        return color;
    }

    sf::Color giftColor(int kind)
    {
        if (kind == 0) return sf::Color(90, 220, 140);
        if (kind == 1) return sf::Color(245, 190, 70);
        return sf::Color(130, 160, 245);
    }
}

int main(int argc, char** argv)
{
    // Optional finite-window modes used for screenshots and local validation.
    std::string screenshotPath;
    int smokeFrames = 0, renderFrames = 0;
    for (int i = 1; i < argc; ++i) {
        const std::string option = argv[i];
        if (option == "--screenshot" && i + 1 < argc) screenshotPath = argv[++i];
        else if (option == "--smoke-test" && i + 1 < argc) smokeFrames = std::max(1, std::stoi(argv[++i]));
        else return 1;
    }

    constexpr float paddleWidth = 150.0f;
    constexpr float paddleHeight = 18.0f;
    constexpr float paddleY = 625.0f;
    constexpr float ballRadius = 10.0f;
    constexpr float paddleSpeed = 560.0f;
    constexpr float baseBallSpeed = 380.0f;
    constexpr float brickWidth = 120.0f;
    constexpr float brickHeight = 35.0f;
    constexpr float brickGap = 10.0f;
    constexpr float brickStartX = 65.0f;
    constexpr float brickStartY = 105.0f;
    constexpr int substeps = 3;
    constexpr int startLives = 3;

    sf::RenderWindow window(sf::VideoMode({windowWidth, windowHeight}),
                            "Prism Breaker",
                            sf::Style::Titlebar | sf::Style::Close);
    window.setFramerateLimit(60);

    // ---------- fonts / text ----------
    sf::Font font;
    const bool fontLoaded = loadAnyFont(font);

    const auto makeText = [&](unsigned int size, bool bold) -> std::optional<sf::Text>
    {
        if (!fontLoaded) return std::nullopt;
        sf::Text text(font, "", size);
        text.setFillColor(sf::Color::White);
        text.setOutlineColor(sf::Color(0, 0, 0, 170));
        text.setOutlineThickness(2.0f);
        if (bold) text.setStyle(sf::Text::Bold);
        return text;
    };
    std::optional<sf::Text> hud = makeText(22, false);
    std::optional<sf::Text> small = makeText(18, false);
    std::optional<sf::Text> big = makeText(56, true);
    std::optional<sf::Text> giftLabel = makeText(18, true);

    // align: 0 = left, 1 = centered, 2 = right
    const auto drawText = [&](std::optional<sf::Text>& text, const std::string& value, sf::Vector2f position,
                              sf::Color color = sf::Color::White, int align = 0)
    {
        if (!text) return;
        text->setString(value);
        text->setFillColor(color);
        const sf::FloatRect bounds = text->getLocalBounds();
        float originX = 0.0f;
        float originY = 0.0f;
        if (align == 1)
        {
            originX = bounds.position.x + bounds.size.x / 2.0f;
            originY = bounds.position.y + bounds.size.y / 2.0f;
        }
        else if (align == 2)
        {
            originX = bounds.position.x + bounds.size.x;
        }
        text->setOrigin({originX, originY});
        text->setPosition(position);
        window.draw(*text);
    };

    // ---------- drawing helpers ----------
    sf::RectangleShape pen;
    sf::CircleShape orb(1.0f, 32);

    const auto rect = [&](sf::Vector2f position, sf::Vector2f size, sf::Color fill,
                          sf::Color outline = sf::Color::Transparent, float thickness = 0.0f)
    {
        pen.setPosition(position);
        pen.setSize(size);
        pen.setFillColor(fill);
        pen.setOutlineColor(outline);
        pen.setOutlineThickness(thickness);
        window.draw(pen);
    };

    const auto disc = [&](sf::Vector2f centre, float radius, sf::Color fill,
                          sf::Color outline = sf::Color::Transparent, float thickness = 0.0f)
    {
        orb.setRadius(radius);
        orb.setOrigin({radius, radius});
        orb.setPosition(centre);
        orb.setFillColor(fill);
        orb.setOutlineColor(outline);
        orb.setOutlineThickness(thickness);
        window.draw(orb);
    };

    const auto makeGradient = [](sf::FloatRect area, sf::Color top, sf::Color bottom)
    {
        sf::VertexArray strip(sf::PrimitiveType::TriangleStrip, 4);
        strip[0].position = area.position;
        strip[1].position = {area.position.x + area.size.x, area.position.y};
        strip[2].position = {area.position.x, area.position.y + area.size.y};
        strip[3].position = {area.position.x + area.size.x, area.position.y + area.size.y};
        strip[0].color = top;
        strip[1].color = top;
        strip[2].color = bottom;
        strip[3].color = bottom;
        return strip;
    };

    const sf::VertexArray sky = makeGradient(sf::FloatRect({0.0f, 0.0f}, {screenW, screenH}),
                                             sf::Color(10, 14, 36), sf::Color(34, 22, 66));
    const sf::VertexArray fieldSky = makeGradient(
        sf::FloatRect({fieldLeft, fieldTop}, {fieldRight - fieldLeft, fieldBottom - fieldTop}),
        sf::Color(20, 38, 74), sf::Color(14, 22, 48));

    // ---------- random ----------
    std::mt19937 randomEngine(std::random_device{}());
    const auto randomFloat = [&](float low, float high)
    {
        std::uniform_real_distribution<float> distribution(low, high);
        return distribution(randomEngine);
    };
    const auto randomInt = [&](int low, int high)
    {
        std::uniform_int_distribution<int> distribution(low, high);
        return distribution(randomEngine);
    };

    const std::vector<sf::Color> brickColors = {
        sf::Color(239, 93, 98), sf::Color(246, 166, 35), sf::Color(247, 214, 70),
        sf::Color(75, 190, 125), sf::Color(85, 155, 225)
    };

    // ---------- game state ----------
    std::vector<Brick> bricks;
    std::vector<Ball> balls;
    std::vector<Gift> gifts;
    std::vector<Particle> particles;
    std::vector<Star> stars;
    for (int i = 0; i < 90; ++i)
    {
        stars.push_back(Star{{randomFloat(0.0f, screenW), randomFloat(0.0f, screenH)},
                             randomFloat(1.0f, 2.6f), randomFloat(0.0f, twoPi), randomFloat(1.0f, 3.0f)});
    }

    float paddleX = 375.0f;
    int score = 0;
    int lives = startLives;
    int remainingBricks = brickRows * brickColumns;
    bool started = false;
    bool finished = false;
    bool won = false;
    bool paused = false;
    float slowTimer = 0.0f;
    float wideTimer = 0.0f;
    float totalTime = 0.0f;

    const auto burst = [&](sf::Vector2f origin, sf::Color color, int count, float speed)
    {
        for (int i = 0; i < count; ++i)
        {
            const float angle = randomFloat(0.0f, twoPi);
            const float magnitude = randomFloat(0.3f, 1.0f) * speed;
            const float life = randomFloat(0.35f, 0.8f);
            particles.push_back(Particle{origin,
                                         {std::cos(angle) * magnitude, std::sin(angle) * magnitude},
                                         color, life, life, randomFloat(2.0f, 5.0f)});
        }
    };

    const auto setDirection = [](Ball& ball, float angle, float speed)
    {
        ball.velocity = {std::sin(angle) * speed, -std::cos(angle) * speed};
    };

    const auto splitBalls = [&]()
    {
        const std::size_t count = balls.size();
        for (std::size_t i = 0; i < count && balls.size() < 4; ++i)
        {
            const auto rotate = [](sf::Vector2f v, float a)
            {
                return sf::Vector2f(v.x * std::cos(a) - v.y * std::sin(a),
                                    v.x * std::sin(a) + v.y * std::cos(a));
            };
            Ball copy = balls[i];
            copy.trail.clear();
            copy.velocity = rotate(balls[i].velocity, 0.45f);
            balls[i].velocity = rotate(balls[i].velocity, -0.45f);
            balls.push_back(copy);
        }
    };

    const auto resetBalls = [&]()
    {
        balls.clear();
        Ball ball;
        ball.position = {paddleX + paddleWidth / 2.0f, paddleY - ballRadius - 4.0f};
        ball.velocity = {0.0f, 0.0f};
        balls.push_back(ball);
        started = false;
    };

    const auto resetGame = [&]()
    {
        bricks.clear();
        gifts.clear();
        particles.clear();
        for (int row = 0; row < brickRows; ++row)
        {
            for (int column = 0; column < brickColumns; ++column)
            {
                Brick brick;
                brick.bounds = sf::FloatRect({brickStartX + column * (brickWidth + brickGap),
                                              brickStartY + row * (brickHeight + brickGap)},
                                             {brickWidth, brickHeight});
                brick.color = brickColors[static_cast<std::size_t>(row)];
                bricks.push_back(brick);
            }
        }
        score = 0;
        lives = startLives;
        remainingBricks = brickRows * brickColumns;
        finished = false;
        won = false;
        paused = false;
        slowTimer = 0.0f;
        wideTimer = 0.0f;
        // random initial position of the board (the ball follows it before the game starts)
        paddleX = randomFloat(fieldLeft + 10.0f, fieldRight - paddleWidth - 10.0f);
        resetBalls();
    };

    resetGame();
    sf::Clock frameClock;

    while (window.isOpen())
    {
        const float rawDelta = std::min(frameClock.restart().asSeconds(), 0.04f);
        totalTime += rawDelta;

        while (const std::optional event = window.pollEvent())
        {
            if (event->is<sf::Event::Closed>()) window.close();
            if (const auto* key = event->getIf<sf::Event::KeyPressed>())
            {
                if (key->code == sf::Keyboard::Key::Escape) window.close();
                if (key->code == sf::Keyboard::Key::R) resetGame();
                if (key->code == sf::Keyboard::Key::P && !finished) paused = !paused;
                if (key->code == sf::Keyboard::Key::Space && !started && !finished && !paused)
                {
                    started = true;
                    setDirection(balls.front(), randomFloat(-0.5f, 0.5f), baseBallSpeed);
                }
            }
        }

        const bool running = window.hasFocus() && !paused;
        const float deltaTime = running ? rawDelta : 0.0f;

        // background stars always drift (slowly)
        for (Star& star : stars)
        {
            star.position.y += 5.0f * star.speed * rawDelta;
            if (star.position.y > screenH) star.position.y = 0.0f;
        }

        // ---------- paddle ----------
        float direction = 0.0f;
        if (running)
        {
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D)) direction += 1.0f;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A)) direction -= 1.0f;
        }
        const float currentPaddleWidth = wideTimer > 0.0f ? paddleWidth * 1.45f : paddleWidth;
        paddleX = std::clamp(paddleX + direction * paddleSpeed * deltaTime,
                             fieldLeft + 5.0f, fieldRight - currentPaddleWidth - 5.0f);
        const sf::FloatRect paddleBounds({paddleX, paddleY}, {currentPaddleWidth, paddleHeight});

        // ---------- particles ----------
        for (Particle& particle : particles)
        {
            particle.position += particle.velocity * deltaTime;
            particle.velocity.y += 260.0f * deltaTime;
            particle.life -= deltaTime;
        }
        particles.erase(std::remove_if(particles.begin(), particles.end(),
                                       [](const Particle& p) { return p.life <= 0.0f; }),
                        particles.end());

        // ---------- gameplay ----------
        if (started && !finished && deltaTime > 0.0f)
        {
            slowTimer = std::max(0.0f, slowTimer - deltaTime);
            wideTimer = std::max(0.0f, wideTimer - deltaTime);

            const float currentSpeed = baseBallSpeed + 3.0f * static_cast<float>(brickRows * brickColumns - remainingBricks);
            const float travel = (slowTimer > 0.0f ? 0.6f : 1.0f) * deltaTime / static_cast<float>(substeps);

            for (Ball& ball : balls)
            {
                const float length = std::hypot(ball.velocity.x, ball.velocity.y);
                if (length > 0.001f) ball.velocity *= currentSpeed / length;

                for (int step = 0; step < substeps && !finished; ++step)
                {
                    ball.position += ball.velocity * travel;

                    // walls and ceiling
                    if (ball.position.x - ballRadius < fieldLeft)
                    {
                        ball.position.x = fieldLeft + ballRadius;
                        ball.velocity.x = std::abs(ball.velocity.x);
                    }
                    else if (ball.position.x + ballRadius > fieldRight)
                    {
                        ball.position.x = fieldRight - ballRadius;
                        ball.velocity.x = -std::abs(ball.velocity.x);
                    }
                    if (ball.position.y - ballRadius < fieldTop)
                    {
                        ball.position.y = fieldTop + ballRadius;
                        ball.velocity.y = std::abs(ball.velocity.y);
                    }

                    // paddle (only from above)
                    if (ball.velocity.y > 0.0f && ball.position.y < paddleY + paddleHeight * 0.5f &&
                        circleIntersects(ball.position, ballRadius, paddleBounds))
                    {
                        const float hit = std::clamp((ball.position.x - paddleX) / currentPaddleWidth, 0.0f, 1.0f) * 2.0f - 1.0f;
                        setDirection(ball, hit * 1.05f, currentSpeed);
                        ball.position.y = paddleY - ballRadius - 0.5f;
                        burst({ball.position.x, paddleY}, sf::Color(120, 220, 255), 6, 120.0f);
                    }

                    // bricks
                    for (Brick& brick : bricks)
                    {
                        if (!brick.alive || !circleIntersects(ball.position, ballRadius, brick.bounds)) continue;

                        brick.alive = false;
                        --remainingBricks;
                        score += 10;

                        const sf::Vector2f centre = brick.bounds.position + brick.bounds.size / 2.0f;
                        const float overlapX = brick.bounds.size.x / 2.0f + ballRadius - std::abs(ball.position.x - centre.x);
                        const float overlapY = brick.bounds.size.y / 2.0f + ballRadius - std::abs(ball.position.y - centre.y);
                        if (overlapX < overlapY)
                            ball.velocity.x = (ball.position.x < centre.x ? -1.0f : 1.0f) * std::abs(ball.velocity.x);
                        else
                            ball.velocity.y = (ball.position.y < centre.y ? -1.0f : 1.0f) * std::abs(ball.velocity.y);

                        burst(centre, brick.color, 14, 170.0f);
                        if (randomInt(0, 4) == 0) gifts.push_back(Gift{centre, randomInt(0, 2), 0.0f, true});
                        break;
                    }

                    if (remainingBricks == 0)
                    {
                        finished = true;
                        won = true;
                    }
                }

                ball.trail.push_back(ball.position);
                if (ball.trail.size() > 12) ball.trail.erase(ball.trail.begin());
            }

            // gifts
            for (Gift& gift : gifts)
            {
                gift.age += deltaTime;
                gift.position.y += 170.0f * deltaTime;
                if (circleIntersects(gift.position, 14.0f, paddleBounds))
                {
                    gift.active = false;
                    score += 25;
                    if (gift.kind == 0) wideTimer = 8.0f;
                    if (gift.kind == 1) slowTimer = 5.0f;
                    if (gift.kind == 2) splitBalls();
                    burst(gift.position, giftColor(gift.kind), 16, 200.0f);
                }
                else if (gift.position.y > fieldBottom + 20.0f)
                {
                    gift.active = false;
                }
            }
            gifts.erase(std::remove_if(gifts.begin(), gifts.end(), [](const Gift& g) { return !g.active; }), gifts.end());

            // lost balls
            balls.erase(std::remove_if(balls.begin(), balls.end(),
                                       [&](const Ball& b) { return b.position.y - ballRadius > fieldBottom + 12.0f; }),
                        balls.end());
            if (balls.empty() && !finished)
            {
                --lives;
                burst({paddleX + currentPaddleWidth / 2.0f, paddleY}, sf::Color(255, 90, 90), 30, 260.0f);
                gifts.clear();
                slowTimer = 0.0f;
                wideTimer = 0.0f;
                if (lives <= 0)
                {
                    finished = true;
                    won = false;
                    resetBalls();
                    started = true; // keep the "finished" overlay logic simple
                }
                else
                {
                    resetBalls();
                }
            }

            if (finished && won)
            {
                for (int i = 0; i < 8; ++i)
                {
                    burst({randomFloat(fieldLeft, fieldRight), randomFloat(fieldTop, 400.0f)},
                          brickColors[static_cast<std::size_t>(randomInt(0, brickRows - 1))], 24, 280.0f);
                }
            }
        }
        else if (!started && !balls.empty())
        {
            balls.front().position = {paddleX + currentPaddleWidth / 2.0f, paddleY - ballRadius - 4.0f};
        }

        // ================= DRAW =================
        window.clear();
        window.draw(sky);
        disc({150.0f, 600.0f}, 190.0f, sf::Color(90, 60, 170, 22));
        disc({780.0f, 140.0f}, 150.0f, sf::Color(40, 130, 210, 22));
        for (const Star& star : stars)
        {
            const float alpha = 110.0f + 100.0f * std::sin(totalTime * star.speed + star.phase);
            rect(star.position, {star.size, star.size}, sf::Color(255, 255, 255, static_cast<std::uint8_t>(alpha)));
        }

        // play field
        window.draw(fieldSky);
        for (float x = fieldLeft + 41.0f; x < fieldRight; x += 41.0f)
            rect({x, fieldTop}, {1.0f, fieldBottom - fieldTop}, sf::Color(255, 255, 255, 12));
        for (float y = fieldTop + 38.0f; y < fieldBottom; y += 38.0f)
            rect({fieldLeft, y}, {fieldRight - fieldLeft, 1.0f}, sf::Color(255, 255, 255, 12));
        rect({fieldLeft, fieldTop}, {fieldRight - fieldLeft, fieldBottom - fieldTop},
             sf::Color::Transparent, sf::Color(95, 150, 205), 3.0f);

        // bricks
        for (const Brick& brick : bricks)
        {
            if (!brick.alive) continue;
            const sf::Vector2f p = brick.bounds.position;
            const sf::Vector2f s = brick.bounds.size;
            rect({p.x + 3.0f, p.y + 4.0f}, s, sf::Color(0, 0, 0, 60));
            rect(p, s, brick.color);
            rect(p, {s.x, 6.0f}, shade(brick.color, 1.3f));
            rect({p.x, p.y + s.y - 6.0f}, {s.x, 6.0f}, shade(brick.color, 0.72f));
            rect({p.x + 8.0f, p.y + 12.0f}, {s.x * 0.35f, 4.0f}, sf::Color(255, 255, 255, 70));
        }

        // gifts
        for (const Gift& gift : gifts)
        {
            const float pulse = 1.0f + 0.12f * std::sin(gift.age * 8.0f);
            const sf::Color color = giftColor(gift.kind);
            disc(gift.position, 24.0f * pulse, withAlpha(color, 50));
            disc(gift.position, 14.0f, color, sf::Color::White, 2.0f);
            const char* label = gift.kind == 0 ? "W" : gift.kind == 1 ? "S" : "2";
            drawText(giftLabel, label, gift.position, sf::Color::White, 1);
        }

        // paddle
        {
            const sf::Color body = wideTimer > 0.0f ? sf::Color(150, 240, 180) : sf::Color(235, 240, 250);
            rect({paddleX - 6.0f, paddleY - 6.0f}, {currentPaddleWidth + 12.0f, paddleHeight + 12.0f},
                 sf::Color(77, 191, 230, 45));
            rect({paddleX, paddleY}, {currentPaddleWidth, paddleHeight}, body, sf::Color(77, 191, 230), 3.0f);
            rect({paddleX, paddleY + paddleHeight - 5.0f}, {currentPaddleWidth, 5.0f}, shade(body, 0.7f));
            rect({paddleX + 6.0f, paddleY + 3.0f}, {currentPaddleWidth - 12.0f, 4.0f}, sf::Color(255, 255, 255, 150));
        }

        // balls
        for (const Ball& ball : balls)
        {
            for (std::size_t i = 0; i < ball.trail.size(); ++i)
            {
                const float f = static_cast<float>(i + 1) / static_cast<float>(ball.trail.size());
                disc(ball.trail[i], ballRadius * (0.35f + 0.6f * f), sf::Color(255, 232, 93, static_cast<std::uint8_t>(70.0f * f)));
            }
            disc(ball.position, ballRadius * 2.2f, sf::Color(255, 232, 93, 45));
            disc(ball.position, ballRadius, sf::Color(255, 232, 93), sf::Color::White, 2.0f);
        }

        // particles
        for (const Particle& particle : particles)
        {
            const float f = std::clamp(particle.life / particle.maxLife, 0.0f, 1.0f);
            rect(particle.position, {particle.size, particle.size},
                 withAlpha(particle.color, static_cast<int>(255.0f * f)));
        }

        // HUD
        drawText(hud, "Score: " + std::to_string(score) + "    Bricks: " + std::to_string(remainingBricks), {55.0f, 14.0f});
        std::string effects;
        if (wideTimer > 0.0f) effects += "WIDE " + std::to_string(static_cast<int>(std::ceil(wideTimer))) + "s    ";
        if (slowTimer > 0.0f) effects += "SLOW " + std::to_string(static_cast<int>(std::ceil(slowTimer))) + "s";
        drawText(small, effects, {55.0f, 46.0f}, sf::Color(255, 220, 120));
        drawText(hud, "Lives", {690.0f, 14.0f});
        for (int i = 0; i < startLives; ++i)
        {
            disc({790.0f + static_cast<float>(i) * 30.0f, 28.0f}, 9.0f,
                 i < lives ? sf::Color(240, 80, 100) : sf::Color(60, 70, 100), sf::Color(255, 255, 255, 120), 2.0f);
        }

        if (!started && !finished)
            drawText(small, "Move: Left/Right or A/D     SPACE: launch     P: pause     R: restart",
                     {screenW / 2.0f, 674.0f}, sf::Color(220, 230, 255), 1);
        else if (!finished)
            drawText(small, "Catch gifts:  W = wide board    S = slow 5s    2 = two balls",
                     {screenW / 2.0f, 674.0f}, sf::Color(170, 190, 230), 1);

        if (finished || paused)
        {
            rect({fieldLeft, fieldTop}, {fieldRight - fieldLeft, fieldBottom - fieldTop}, sf::Color(5, 10, 25, 175));
            if (paused)
            {
                drawText(big, "PAUSED", {screenW / 2.0f, 320.0f}, sf::Color::White, 1);
                drawText(hud, "Press P to continue", {screenW / 2.0f, 385.0f}, sf::Color(200, 210, 240), 1);
            }
            else
            {
                drawText(big, won ? "YOU WIN!" : "GAME OVER", {screenW / 2.0f, 300.0f},
                         won ? sf::Color(255, 220, 90) : sf::Color(255, 100, 110), 1);
                drawText(hud, "Final score: " + std::to_string(score), {screenW / 2.0f, 365.0f}, sf::Color::White, 1);
                drawText(hud, "Press R to play again", {screenW / 2.0f, 405.0f}, sf::Color(200, 210, 240), 1);
            }
        }

        window.display();
        ++renderFrames;
        if (!screenshotPath.empty() && renderFrames >= 90) {
            sf::Texture capture(window.getSize());
            capture.update(window);
            return capture.copyToImage().saveToFile(screenshotPath) ? 0 : 1;
        }
        if (smokeFrames > 0 && renderFrames >= smokeFrames) window.close();
    }
}