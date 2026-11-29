// Deep Descent by Shirsha Mitra. C++17 / SFML 3.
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

    constexpr int totalLevels = 100;
    constexpr int maxHealth = 5;

    enum class BoardType { Normal, Spike, Fragile, Conveyor, Spring, Goal };

    struct Board
    {
        sf::FloatRect bounds;
        BoardType type = BoardType::Normal;
        int gift = -1;            // -1 none, 0 = +1 HP, 1 = slow scroll, 2 = +2 HP
        bool giftTaken = false;
        float crumble = -1.0f;    // < 0 means untouched (fragile boards only)
        bool broken = false;
        float fall = 0.0f;
        float conveyor = 0.0f;    // -1 / +1 for conveyor boards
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

    struct Mote
    {
        sf::Vector2f position;
        float size = 2.0f;
        float depth = 0.3f;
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

    sf::Color mix(sf::Color a, sf::Color b, float t)
    {
        const auto channel = [t](std::uint8_t from, std::uint8_t to)
        {
            return static_cast<std::uint8_t>(static_cast<float>(from) + (static_cast<float>(to) - static_cast<float>(from)) * t);
        };
        return sf::Color(channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b));
    }

    sf::Color giftColor(int kind)
    {
        if (kind == 0) return sf::Color(235, 75, 95);   // +1 HP
        if (kind == 1) return sf::Color(90, 170, 255);  // slow
        return sf::Color(90, 220, 140);                 // +2 HP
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

    constexpr float playerSize = 30.0f;
    constexpr float playerSpeed = 300.0f;
    constexpr float gravity = 1500.0f;
    constexpr float terminalVelocity = 640.0f;
    constexpr float springVelocity = -700.0f;
    constexpr float boardHeight = 14.0f;
    constexpr float firstBoardY = 220.0f;
    constexpr float thornHeight = 34.0f;
    constexpr float wallWidth = 24.0f;

    sf::RenderWindow window(sf::VideoMode({windowWidth, windowHeight}),
                            "Deep Descent",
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
    std::optional<sf::Text> hud = makeText(24, true);
    std::optional<sf::Text> small = makeText(18, false);
    std::optional<sf::Text> big = makeText(56, true);
    std::optional<sf::Text> giftLabel = makeText(13, true);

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
    sf::ConvexShape poly(3);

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

    const auto tri = [&](sf::Vector2f a, sf::Vector2f b, sf::Vector2f c, sf::Color fill)
    {
        poly.setPoint(0, a);
        poly.setPoint(1, b);
        poly.setPoint(2, c);
        poly.setFillColor(fill);
        window.draw(poly);
    };

    const auto heart = [&](sf::Vector2f c, float s, sf::Color fill)
    {
        disc({c.x - s * 0.5f, c.y - s * 0.25f}, s * 0.58f, fill);
        disc({c.x + s * 0.5f, c.y - s * 0.25f}, s * 0.58f, fill);
        tri({c.x - s * 1.06f, c.y - s * 0.05f}, {c.x + s * 1.06f, c.y - s * 0.05f}, {c.x, c.y + s * 1.05f}, fill);
    };

    sf::VertexArray sky(sf::PrimitiveType::TriangleStrip, 4);
    sky[0].position = {0.0f, 0.0f};
    sky[1].position = {screenW, 0.0f};
    sky[2].position = {0.0f, screenH};
    sky[3].position = {screenW, screenH};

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

    // ---------- world / state ----------
    std::vector<Board> boards;
    std::vector<Particle> particles;
    std::vector<Star> stars;
    std::vector<Mote> motes;
    for (int i = 0; i < 70; ++i)
        stars.push_back(Star{{randomFloat(0.0f, screenW), randomFloat(0.0f, screenH)},
                             randomFloat(1.0f, 2.4f), randomFloat(0.0f, twoPi), randomFloat(1.0f, 3.0f)});
    for (int i = 0; i < 45; ++i)
        motes.push_back(Mote{{randomFloat(wallWidth, screenW - wallWidth), randomFloat(0.0f, screenH)},
                             randomFloat(1.5f, 3.5f), randomFloat(0.2f, 0.7f)});

    float playerX = 0.0f;
    float playerY = 0.0f;       // world coordinates
    float velY = 0.0f;
    float facing = 1.0f;
    int standing = -1;          // index of the board we stand on (-1 = in the air)
    float cameraOffset = 0.0f;
    float slowTimer = 0.0f;
    float invuln = 0.0f;
    float flash = 0.0f;
    float startDelay = 0.0f;
    float totalTime = 0.0f;
    int currentLevel = 1;
    int health = 3;
    bool finished = false;
    bool won = false;
    bool paused = false;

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

    const auto buildBoards = [&]()
    {
        boards.clear();
        float x = 0.0f;
        float y = firstBoardY;
        BoardType previous = BoardType::Normal;
        for (int level = 0; level < totalLevels; ++level)
        {
            float width = randomFloat(80.0f, 150.0f);
            if (level == 0)
            {
                width = 180.0f;
                x = (screenW - width) / 2.0f;
            }
            else
            {
                y += randomFloat(98.0f, 118.0f);
                x = std::clamp(x + randomFloat(-190.0f, 190.0f), wallWidth + 6.0f, screenW - wallWidth - 6.0f - width);
            }

            BoardType type = BoardType::Normal;
            if (level == totalLevels - 1)
            {
                type = BoardType::Goal;
                width = screenW - 2.0f * wallWidth;
                x = wallWidth;
            }
            else if (level >= 3)
            {
                const int roll = randomInt(0, 99);
                if (roll < 12 && previous != BoardType::Spike) type = BoardType::Spike;
                else if (roll < 27) type = BoardType::Fragile;
                else if (roll < 39) type = BoardType::Conveyor;
                else if (roll < 47) type = BoardType::Spring;
            }
            previous = type;

            Board board;
            board.bounds = sf::FloatRect({x, y}, {width, boardHeight});
            board.type = type;
            if (type == BoardType::Conveyor) board.conveyor = randomInt(0, 1) == 0 ? -1.0f : 1.0f;
            if (level > 0 && type != BoardType::Spike && type != BoardType::Goal && type != BoardType::Spring &&
                randomInt(0, 4) == 0)
                board.gift = randomInt(0, 2);
            boards.push_back(board);
        }
    };

    const auto resetGame = [&]()
    {
        buildBoards();
        particles.clear();
        playerX = boards.front().bounds.position.x + boards.front().bounds.size.x / 2.0f - playerSize / 2.0f;
        playerY = boards.front().bounds.position.y - playerSize - 1.0f;
        velY = 0.0f;
        standing = -1;
        cameraOffset = 0.0f;
        slowTimer = 0.0f;
        invuln = 0.0f;
        flash = 0.0f;
        startDelay = 1.2f;
        currentLevel = 1;
        health = 3;
        finished = false;
        won = false;
        paused = false;
    };

    const auto hurt = [&](int amount, sf::Vector2f where)
    {
        health = std::max(0, health - amount);
        invuln = 1.2f;
        flash = 0.35f;
        burst(where, sf::Color(255, 90, 100), 18, 240.0f);
        if (health <= 0)
        {
            finished = true;
            won = false;
        }
    };

    // put the player on the highest safe board that is comfortably below the thorns
    const auto respawn = [&]()
    {
        for (const Board& board : boards)
        {
            const float screenY = board.bounds.position.y - cameraOffset;
            if (screenY > 180.0f && screenY < 470.0f && !board.broken &&
                (board.type == BoardType::Normal || board.type == BoardType::Conveyor || board.type == BoardType::Goal))
            {
                playerX = board.bounds.position.x + board.bounds.size.x / 2.0f - playerSize / 2.0f;
                playerY = board.bounds.position.y - playerSize - 1.0f;
                velY = 0.0f;
                return;
            }
        }
        playerX = screenW / 2.0f - playerSize / 2.0f;
        playerY = cameraOffset + 200.0f;
        velY = 0.0f;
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
            }
        }

        const bool focused = window.hasFocus();
        const float fxDelta = (focused && !paused) ? rawDelta : 0.0f;
        const bool active = focused && !paused && !finished;
        const float dt = active ? rawDelta : 0.0f;

        // ---------- input ----------
        float direction = 0.0f;
        if (active)
        {
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D)) direction += 1.0f;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A)) direction -= 1.0f;
        }

        // ---------- effects that always run ----------
        flash = std::max(0.0f, flash - fxDelta);
        for (Particle& particle : particles)
        {
            particle.position += particle.velocity * fxDelta;
            particle.velocity.y += 260.0f * fxDelta;
            particle.life -= fxDelta;
        }
        particles.erase(std::remove_if(particles.begin(), particles.end(),
                                       [](const Particle& p) { return p.life <= 0.0f; }),
                        particles.end());

        // ---------- gameplay ----------
        if (active)
        {
            startDelay = std::max(0.0f, startDelay - dt);
            slowTimer = std::max(0.0f, slowTimer - dt);
            invuln = std::max(0.0f, invuln - dt);
            if (direction != 0.0f) facing = direction;

            // horizontal movement (conveyor belts push the player)
            float moveX = direction * playerSpeed;
            if (standing >= 0 && boards[static_cast<std::size_t>(standing)].type == BoardType::Conveyor)
                moveX += boards[static_cast<std::size_t>(standing)].conveyor * 110.0f;
            playerX = std::clamp(playerX + moveX * dt, wallWidth, screenW - wallWidth - playerSize);

            // vertical movement
            const float previousBottom = playerY + playerSize;
            velY = std::min(velY + gravity * dt, terminalVelocity);
            playerY += velY * dt;
            const float newBottom = playerY + playerSize;

            const int previousStanding = standing;
            standing = -1;
            if (velY >= 0.0f)
            {
                for (int i = 0; i < totalLevels; ++i)
                {
                    Board& board = boards[static_cast<std::size_t>(i)];
                    if (board.broken) continue;
                    const float top = board.bounds.position.y;
                    const bool overlapsX = playerX + playerSize > board.bounds.position.x &&
                                           playerX < board.bounds.position.x + board.bounds.size.x;
                    if (!overlapsX || previousBottom > top + 1.0f || newBottom < top) continue;

                    const bool fresh = previousStanding != i;
                    const float impact = velY;
                    playerY = top - playerSize;
                    velY = 0.0f;
                    standing = i;

                    if (fresh)
                    {
                        if (impact > 250.0f)
                            burst({playerX + playerSize / 2.0f, top}, sf::Color(220, 230, 255, 200), 6, 90.0f);
                        currentLevel = std::max(currentLevel, i + 1);

                        if (board.type == BoardType::Fragile && board.crumble < 0.0f) board.crumble = 0.0f;
                        if (board.type == BoardType::Spike && invuln <= 0.0f)
                            hurt(1, {playerX + playerSize / 2.0f, top});
                        if (board.type == BoardType::Spring)
                        {
                            velY = springVelocity;
                            standing = -1;
                            burst({playerX + playerSize / 2.0f, top}, sf::Color(255, 230, 120), 10, 140.0f);
                        }
                        if (board.type == BoardType::Goal)
                        {
                            finished = true;
                            won = true;
                            for (int k = 0; k < 10; ++k)
                                burst({randomFloat(60.0f, 840.0f), randomFloat(120.0f, 500.0f)},
                                      giftColor(randomInt(0, 2)), 22, 280.0f);
                        }
                    }
                    break;
                }
            }

            // fragile boards crumble; broken boards fall away
            for (Board& board : boards)
            {
                if (board.crumble >= 0.0f && !board.broken)
                {
                    board.crumble += dt;
                    if (board.crumble > 0.45f)
                    {
                        board.broken = true;
                        burst(board.bounds.position + board.bounds.size / 2.0f, sf::Color(210, 180, 130), 12, 150.0f);
                    }
                }
                if (board.broken) board.fall += dt;
            }

            // gifts (blood bottles etc.)
            const sf::FloatRect playerRect({playerX, playerY}, {playerSize, playerSize});
            for (Board& board : boards)
            {
                if (board.gift < 0 || board.giftTaken) continue;
                if (std::abs(board.bounds.position.y - playerY) > 200.0f) continue;
                const float cx = board.bounds.position.x + board.bounds.size.x / 2.0f;
                const sf::FloatRect giftRect({cx - 11.0f, board.bounds.position.y - 30.0f}, {22.0f, 28.0f});
                if (!giftRect.findIntersection(playerRect).has_value()) continue;

                board.giftTaken = true;
                if (board.gift == 0) health = std::min(maxHealth, health + 1);
                if (board.gift == 1) slowTimer = 5.0f;
                if (board.gift == 2) health = std::min(maxHealth, health + 2);
                burst({cx, board.bounds.position.y - 16.0f}, giftColor(board.gift), 16, 200.0f);
            }

            // camera scrolls down by itself (boards rise); it never moves back up
            if (startDelay <= 0.0f)
                cameraOffset += (48.0f + static_cast<float>(currentLevel) * 0.95f) * (slowTimer > 0.0f ? 0.5f : 1.0f) * dt;
            cameraOffset = std::max(cameraOffset, playerY - 500.0f);

            // thorns at the top
            const float playerScreenY = playerY - cameraOffset;
            if (invuln <= 0.0f && playerScreenY < thornHeight && !finished)
            {
                hurt(1, {playerX + playerSize / 2.0f, thornHeight});
                if (!finished) respawn();
            }
        }

        // ================= DRAW =================
        const float depth = static_cast<float>(currentLevel - 1) / 99.0f;
        const sf::Color skyTop = mix(sf::Color(22, 31, 62), sf::Color(64, 22, 72), depth);
        const sf::Color skyBottom = mix(sf::Color(10, 14, 32), sf::Color(34, 10, 38), depth);
        sky[0].color = skyTop;
        sky[1].color = skyTop;
        sky[2].color = skyBottom;
        sky[3].color = skyBottom;

        window.clear();
        window.draw(sky);

        for (const Star& star : stars)
        {
            const float alpha = 110.0f + 100.0f * std::sin(totalTime * star.speed + star.phase);
            rect(star.position, {star.size, star.size}, sf::Color(255, 255, 255, static_cast<std::uint8_t>(alpha)));
        }

        // moon with craters
        {
            const sf::Vector2f moon(760.0f, 130.0f - cameraOffset * 0.02f);
            disc(moon, 80.0f, sf::Color(255, 226, 143, 18));
            disc(moon, 58.0f, sf::Color(255, 226, 143, 30));
            disc(moon, 42.0f, sf::Color(255, 236, 170));
            disc({moon.x - 12.0f, moon.y - 8.0f}, 9.0f, sf::Color(230, 205, 140));
            disc({moon.x + 14.0f, moon.y + 10.0f}, 6.0f, sf::Color(230, 205, 140));
            disc({moon.x + 6.0f, moon.y - 18.0f}, 4.0f, sf::Color(230, 205, 140));
        }

        // floating dust (parallax)
        for (const Mote& mote : motes)
        {
            float y = std::fmod(mote.position.y - cameraOffset * mote.depth, screenH);
            if (y < 0.0f) y += screenH;
            disc({mote.position.x, y}, mote.size, sf::Color(200, 220, 255, 40));
        }

        // side walls (scroll with the camera)
        {
            const int firstRow = static_cast<int>(std::floor(cameraOffset / 30.0f));
            const float scroll = std::fmod(cameraOffset, 30.0f);
            for (int row = 0; row < 25; ++row)
            {
                const float y = static_cast<float>(row) * 30.0f - scroll;
                const bool odd = ((firstRow + row) % 2) != 0;
                const sf::Color brickA = odd ? sf::Color(52, 58, 88) : sf::Color(44, 50, 78);
                rect({0.0f, y}, {wallWidth, 28.0f}, brickA);
                rect({screenW - wallWidth, y}, {wallWidth, 28.0f}, brickA);
                rect({wallWidth - 4.0f, y}, {4.0f, 28.0f}, sf::Color(0, 0, 0, 70));
                rect({screenW - wallWidth, y}, {4.0f, 28.0f}, sf::Color(0, 0, 0, 70));
            }
        }

        // boards and gifts
        for (int i = 0; i < totalLevels; ++i)
        {
            const Board& board = boards[static_cast<std::size_t>(i)];
            const float screenY = board.bounds.position.y - cameraOffset;
            if (screenY < -40.0f || screenY > screenH + 10.0f) continue;

            float x = board.bounds.position.x;
            const float w = board.bounds.size.x;
            int alpha = 255;
            float drop = 0.0f;
            if (board.broken)
            {
                drop = board.fall * board.fall * 900.0f;
                alpha = static_cast<int>(255.0f * (1.0f - board.fall / 0.6f));
                if (alpha <= 0) continue;
            }
            else if (board.crumble > 0.0f)
            {
                x += std::sin(totalTime * 70.0f) * 1.5f;
            }
            const float y = screenY + drop;

            sf::Color base(86, 133, 196);
            switch (board.type)
            {
            case BoardType::Normal:   base = sf::Color(86, 133, 196); break;
            case BoardType::Spike:    base = sf::Color(170, 80, 95); break;
            case BoardType::Fragile:  base = sf::Color(205, 178, 128); break;
            case BoardType::Conveyor: base = sf::Color(110, 118, 150); break;
            case BoardType::Spring:   base = sf::Color(80, 190, 135); break;
            case BoardType::Goal:     base = sf::Color(245, 205, 80); break;
            }
            base = withAlpha(base, alpha);

            rect({x + 2.0f, y + 4.0f}, {w, boardHeight}, sf::Color(0, 0, 0, static_cast<std::uint8_t>(alpha / 4)));
            rect({x, y}, {w, boardHeight}, base);
            rect({x, y}, {w, 4.0f}, shade(base, 1.35f));
            rect({x, y + boardHeight - 4.0f}, {w, 4.0f}, shade(base, 0.7f));

            if (board.type == BoardType::Spike)
            {
                for (float tx = x; tx < x + w - 6.0f; tx += 14.0f)
                {
                    const float tw = std::min(14.0f, x + w - tx);
                    tri({tx, y}, {tx + tw, y}, {tx + tw / 2.0f, y - 11.0f}, sf::Color(230, 230, 240, static_cast<std::uint8_t>(alpha)));
                }
            }
            else if (board.type == BoardType::Fragile)
            {
                for (int k = 1; k <= 3; ++k)
                    rect({x + w * static_cast<float>(k) / 4.0f, y}, {2.0f, boardHeight}, sf::Color(90, 70, 40, static_cast<std::uint8_t>(alpha)));
            }
            else if (board.type == BoardType::Conveyor)
            {
                float phase = std::fmod(totalTime * 40.0f, 22.0f);
                if (board.conveyor < 0.0f) phase = 22.0f - phase;
                for (float ax = x + phase - 22.0f; ax < x + w - 8.0f; ax += 22.0f)
                {
                    if (ax < x) continue;
                    const sf::Color arrow(230, 235, 255, static_cast<std::uint8_t>(alpha));
                    if (board.conveyor > 0.0f)
                        tri({ax, y + 3.0f}, {ax, y + 11.0f}, {ax + 8.0f, y + 7.0f}, arrow);
                    else
                        tri({ax + 8.0f, y + 3.0f}, {ax + 8.0f, y + 11.0f}, {ax, y + 7.0f}, arrow);
                }
            }
            else if (board.type == BoardType::Spring)
            {
                const float cx = x + w / 2.0f;
                rect({cx - 16.0f, y - 9.0f}, {32.0f, 9.0f}, sf::Color(255, 220, 90));
                for (int k = 0; k < 3; ++k)
                    rect({cx - 12.0f + static_cast<float>(k) * 10.0f, y - 9.0f}, {3.0f, 9.0f}, sf::Color(170, 130, 30));
            }
            else if (board.type == BoardType::Goal)
            {
                drawText(hud, "FLOOR 100 - GOAL!", {x + w / 2.0f, y - 26.0f}, sf::Color(255, 225, 110), 1);
            }

            // gift bottle
            if (board.gift >= 0 && !board.giftTaken && !board.broken)
            {
                const float gx = x + w / 2.0f;
                const float gy = y - 4.0f - (2.0f + 2.0f * std::sin(totalTime * 4.0f + static_cast<float>(i)));
                const sf::Color color = giftColor(board.gift);
                disc({gx, gy - 12.0f}, 20.0f, withAlpha(color, 40));
                rect({gx - 9.0f, gy - 18.0f}, {18.0f, 18.0f}, color, sf::Color(255, 255, 255, 170), 1.5f);
                rect({gx - 4.0f, gy - 25.0f}, {8.0f, 8.0f}, shade(color, 0.85f));
                rect({gx - 5.0f, gy - 28.0f}, {10.0f, 4.0f}, sf::Color(170, 120, 70));
                rect({gx - 6.0f, gy - 16.0f}, {3.0f, 10.0f}, sf::Color(255, 255, 255, 120));
                const char* label = board.gift == 0 ? "+1" : board.gift == 1 ? "S" : "+2";
                drawText(giftLabel, label, {gx + 1.0f, gy - 8.0f}, sf::Color::White, 1);
            }
        }

        // player
        {
            const float px = playerX;
            const float py = playerY - cameraOffset;
            const bool blink = invuln > 0.0f && std::fmod(invuln * 12.0f, 2.0f) < 1.0f;
            if (!blink)
            {
                if (slowTimer > 0.0f) disc({px + playerSize / 2.0f, py + playerSize / 2.0f}, 30.0f, sf::Color(90, 170, 255, 50));
                rect({px, py}, {playerSize, playerSize}, sf::Color(92, 214, 173), sf::Color(226, 255, 238), 3.0f);
                rect({px + 3.0f, py + 3.0f}, {playerSize - 6.0f, 5.0f}, sf::Color(255, 255, 255, 110));
                rect({px, py + playerSize - 6.0f}, {playerSize, 6.0f}, sf::Color(50, 150, 120));
                const float shift = facing * 2.0f;
                rect({px + 6.0f + shift, py + 10.0f}, {7.0f, 8.0f}, sf::Color::White);
                rect({px + 17.0f + shift, py + 10.0f}, {7.0f, 8.0f}, sf::Color::White);
                rect({px + 8.0f + shift * 1.6f, py + 13.0f}, {3.0f, 4.0f}, sf::Color(20, 30, 50));
                rect({px + 19.0f + shift * 1.6f, py + 13.0f}, {3.0f, 4.0f}, sf::Color(20, 30, 50));
            }
        }

        // thorns (drawn over the player)
        rect({0.0f, 0.0f}, {screenW, 8.0f}, sf::Color(70, 74, 92));
        for (float tx = 0.0f; tx < screenW; tx += 30.0f)
        {
            tri({tx, 6.0f}, {tx + 30.0f, 6.0f}, {tx + 15.0f, thornHeight}, sf::Color(190, 196, 214));
            tri({tx + 15.0f, 6.0f}, {tx + 30.0f, 6.0f}, {tx + 15.0f, thornHeight}, sf::Color(120, 126, 148));
        }

        // particles
        for (const Particle& particle : particles)
        {
            const float f = std::clamp(particle.life / particle.maxLife, 0.0f, 1.0f);
            rect(particle.position, {particle.size, particle.size}, withAlpha(particle.color, static_cast<int>(255.0f * f)));
        }

        // HUD
        for (int i = 0; i < maxHealth; ++i)
        {
            heart({40.0f + static_cast<float>(i) * 34.0f, 62.0f}, 10.0f,
                  i < health ? sf::Color(240, 70, 95) : sf::Color(255, 255, 255, 40));
        }
        if (slowTimer > 0.0f)
            drawText(small, "SLOW " + std::to_string(static_cast<int>(std::ceil(slowTimer))) + "s", {30.0f, 86.0f}, sf::Color(130, 190, 255));

        drawText(hud, "LEVEL " + std::to_string(currentLevel) + " / " + std::to_string(totalLevels),
                 {screenW - 34.0f, 46.0f}, sf::Color::White, 2);
        {
            const float barWidth = 200.0f;
            const float progress = static_cast<float>(currentLevel) / static_cast<float>(totalLevels);
            rect({screenW - 34.0f - barWidth, 82.0f}, {barWidth, 8.0f}, sf::Color(255, 255, 255, 40));
            rect({screenW - 34.0f - barWidth, 82.0f}, {barWidth * progress, 8.0f}, sf::Color(255, 210, 90));
        }
        drawText(small, "A/D or Left/Right: move     P: pause     R: restart",
                 {screenW / 2.0f, 678.0f}, sf::Color(200, 210, 240, 200), 1);

        // damage flash
        if (flash > 0.0f)
            rect({0.0f, 0.0f}, {screenW, screenH}, sf::Color(255, 40, 60, static_cast<std::uint8_t>(90.0f * flash / 0.35f)));

        // overlays
        if (finished || paused)
        {
            rect({0.0f, 0.0f}, {screenW, screenH}, sf::Color(5, 10, 25, 170));
            if (paused)
            {
                drawText(big, "PAUSED", {screenW / 2.0f, 310.0f}, sf::Color::White, 1);
                drawText(hud, "Press P to continue", {screenW / 2.0f, 375.0f}, sf::Color(200, 210, 240), 1);
            }
            else
            {
                drawText(big, won ? "YOU REACHED LEVEL 100!" : "OUT OF HEALTH", {screenW / 2.0f, 300.0f},
                         won ? sf::Color(255, 220, 90) : sf::Color(255, 100, 110), 1);
                drawText(hud, "Level reached: " + std::to_string(currentLevel) + " / " + std::to_string(totalLevels),
                         {screenW / 2.0f, 365.0f}, sf::Color::White, 1);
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