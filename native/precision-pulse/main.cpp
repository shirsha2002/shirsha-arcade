// Precision Pulse by Shirsha Mitra. C++17 / SFML 3.
#include <SFML/Graphics.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace
{
    constexpr float pi = 3.14159265359f;

    struct Projectile
    {
        sf::Vector2f position;
        sf::Vector2f previousPosition;
        sf::Vector2f velocity;
        bool active = true;
    };

    struct Particle
    {
        sf::Vector2f position;
        sf::Vector2f velocity;
        float life;
        float maxLife;
        float radius;
        sf::Color color;
    };

    bool projectileHitsRectangle(sf::Vector2f start, sf::Vector2f end,
                                 sf::FloatRect rectangle, float radius)
    {
        rectangle.position -= {radius, radius};
        rectangle.size += {radius * 2.0f, radius * 2.0f};

        const sf::Vector2f direction = end - start;
        float entry = 0.0f;
        float exit = 1.0f;

        const auto clipAxis = [&](float origin, float movement, float minimum, float maximum)
        {
            if (std::abs(movement) < 0.0001f)
            {
                return origin >= minimum && origin <= maximum;
            }

            float first = (minimum - origin) / movement;
            float second = (maximum - origin) / movement;
            if (first > second)
            {
                std::swap(first, second);
            }
            entry = std::max(entry, first);
            exit = std::min(exit, second);
            return entry <= exit;
        };

        return clipAxis(start.x, direction.x, rectangle.position.x,
                        rectangle.position.x + rectangle.size.x) &&
               clipAxis(start.y, direction.y, rectangle.position.y,
                        rectangle.position.y + rectangle.size.y);
    }

    void addExplosion(std::vector<Particle>& particles, sf::Vector2f origin,
                      std::mt19937& randomEngine)
    {
        std::uniform_real_distribution<float> angleDistribution(0.0f, 2.0f * pi);
        std::uniform_real_distribution<float> speedDistribution(80.0f, 260.0f);
        std::uniform_real_distribution<float> lifeDistribution(0.35f, 0.8f);

        for (int index = 0; index < 28; ++index)
        {
            const float angle = angleDistribution(randomEngine);
            const float speed = speedDistribution(randomEngine);
            particles.push_back({
                origin,
                {std::cos(angle) * speed, std::sin(angle) * speed},
                lifeDistribution(randomEngine),
                0.8f,
                3.0f,
                sf::Color(255, static_cast<std::uint8_t>(120 + index * 4), 45)});
        }
    }

    // NEW: a quick bright burst at the cannon muzzle whenever a shot is fired.
    void addMuzzleFlash(std::vector<Particle>& particles, sf::Vector2f origin,
                        sf::Vector2f direction, std::mt19937& randomEngine)
    {
        std::uniform_real_distribution<float> spreadDistribution(-0.35f, 0.35f);
        std::uniform_real_distribution<float> speedDistribution(140.0f, 320.0f);
        std::uniform_real_distribution<float> lifeDistribution(0.10f, 0.22f);

        for (int index = 0; index < 10; ++index)
        {
            const float spread = spreadDistribution(randomEngine);
            const float cosSpread = std::cos(spread);
            const float sinSpread = std::sin(spread);
            const sf::Vector2f sprayDirection{
                direction.x * cosSpread - direction.y * sinSpread,
                direction.x * sinSpread + direction.y * cosSpread};
            const float speed = speedDistribution(randomEngine);
            particles.push_back({
                origin,
                sprayDirection * speed,
                lifeDistribution(randomEngine),
                0.22f,
                2.2f,
                sf::Color(255, 245, 200)});
        }
    }

    // NEW: centers an sf::Text on a point (used for pause / game-over banners).
    void centerText(sf::Text& text, sf::Vector2f center)
    {
        const sf::FloatRect bounds = text.getLocalBounds();
        text.setOrigin({bounds.position.x + bounds.size.x / 2.0f,
                        bounds.position.y + bounds.size.y / 2.0f});
        text.setPosition(center);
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

    constexpr unsigned int windowWidth = 1000;
    constexpr unsigned int windowHeight = 650;
    constexpr float playLeft = 35.0f;
    constexpr float playRight = 965.0f;
    constexpr float playTop = 45.0f;
    constexpr float playBottom = 605.0f;
    constexpr sf::Vector2f cannonCenter{105.0f, 325.0f};
    constexpr float cannonLength = 72.0f;
    constexpr float projectileRadius = 8.0f;
    constexpr float targetWidth = 34.0f;
    constexpr float minimumTargetHeight = 70.0f;
    constexpr float maximumTargetHeight = 190.0f;
    constexpr float roundDuration = 60.0f; // NEW: length of a round, in seconds.

    sf::RenderWindow window(
        sf::VideoMode({windowWidth, windowHeight}),
        "Precision Pulse");
    window.setFramerateLimit(60);

    std::random_device randomDevice;
    std::mt19937 randomEngine(randomDevice());
    std::uniform_real_distribution<float> targetXDistribution(610.0f, 850.0f);
    std::uniform_real_distribution<float> targetYDistribution(150.0f, 470.0f);
    std::uniform_real_distribution<float> targetHeightDistribution(
        minimumTargetHeight, maximumTargetHeight);
    std::uniform_real_distribution<float> targetSpeedDistribution(70.0f, 180.0f);

    // NEW: soft vertical gradient instead of a flat background color.
    sf::VertexArray backgroundGradient(sf::PrimitiveType::TriangleStrip, 4);
    backgroundGradient[0].position = {0.0f, 0.0f};
    backgroundGradient[1].position = {0.0f, static_cast<float>(windowHeight)};
    backgroundGradient[2].position = {static_cast<float>(windowWidth), 0.0f};
    backgroundGradient[3].position = {static_cast<float>(windowWidth), static_cast<float>(windowHeight)};
    backgroundGradient[0].color = sf::Color(26, 32, 64);
    backgroundGradient[2].color = sf::Color(26, 32, 64);
    backgroundGradient[1].color = sf::Color(10, 12, 24);
    backgroundGradient[3].color = sf::Color(10, 12, 24);

    sf::RectangleShape playArea({playRight - playLeft, playBottom - playTop});
    playArea.setPosition({playLeft, playTop});
    playArea.setFillColor(sf::Color(30, 39, 68));
    playArea.setOutlineColor(sf::Color(80, 103, 150));
    playArea.setOutlineThickness(3.0f);

    sf::RectangleShape floor({playRight - playLeft, 5.0f});
    floor.setPosition({playLeft, playBottom});
    floor.setFillColor(sf::Color(77, 221, 190));

    sf::CircleShape cannonBase(38.0f, 40);
    cannonBase.setOrigin({38.0f, 38.0f});
    cannonBase.setPosition(cannonCenter);
    cannonBase.setFillColor(sf::Color(53, 221, 190));
    cannonBase.setOutlineColor(sf::Color(12, 143, 133));
    cannonBase.setOutlineThickness(4.0f);

    sf::RectangleShape cannonBarrel({cannonLength, 18.0f});
    cannonBarrel.setOrigin({0.0f, 9.0f});
    cannonBarrel.setFillColor(sf::Color(220, 240, 236));
    cannonBarrel.setOutlineColor(sf::Color(20, 100, 110));
    cannonBarrel.setOutlineThickness(3.0f);

    sf::RectangleShape target({targetWidth, 120.0f});
    target.setFillColor(sf::Color(247, 58, 72));
    target.setOutlineColor(sf::Color(255, 220, 80));
    target.setOutlineThickness(5.0f);

    sf::RectangleShape targetStripe({targetWidth + 4.0f, 10.0f});
    targetStripe.setFillColor(sf::Color(255, 245, 180));

    sf::RectangleShape targetCore({targetWidth + 8.0f, 4.0f});
    targetCore.setFillColor(sf::Color(35, 210, 190));

    // NEW: soft glow ring drawn behind the target; used as a "low on time" warning.
    sf::CircleShape targetWarningGlow(70.0f, 40);
    targetWarningGlow.setOrigin({70.0f, 70.0f});
    targetWarningGlow.setFillColor(sf::Color(255, 60, 60, 0));

    sf::CircleShape projectile(projectileRadius, 20);
    projectile.setOrigin({projectileRadius, projectileRadius});
    projectile.setFillColor(sf::Color(255, 237, 120));
    projectile.setOutlineColor(sf::Color(255, 255, 240));
    projectile.setOutlineThickness(2.0f);

    sf::RectangleShape aimDot({4.0f, 4.0f});
    aimDot.setFillColor(sf::Color(145, 220, 255, 130));

    // NEW: try to load a font for the on-screen HUD. If none is found the game
    // still runs fine; the title bar keeps showing score/timer as a fallback.
    std::optional<sf::Font> font;
    {
        const char* fontPaths[] = {
            "C:\\Windows\\Fonts\\arial.ttf",
            "C:\\Windows\\Fonts\\segoeui.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
            "/System/Library/Fonts/Supplemental/Arial.ttf"};
        sf::Font loadedFont;
        for (const char* path : fontPaths)
        {
            if (loadedFont.openFromFile(path))
            {
                font = loadedFont;
                break;
            }
        }
    }

    std::optional<sf::Text> hudText;
    std::optional<sf::Text> bannerText;
    if (font)
    {
        hudText.emplace(*font, "", 20);
        hudText->setFillColor(sf::Color(230, 240, 255));
        hudText->setPosition({playLeft + 6.0f, 10.0f});

        bannerText.emplace(*font, "", 46);
        bannerText->setFillColor(sf::Color(255, 240, 200));
        bannerText->setOutlineColor(sf::Color(20, 20, 30));
        bannerText->setOutlineThickness(2.0f);
        bannerText->setStyle(sf::Text::Bold);
    }

    std::vector<Projectile> projectiles;
    std::vector<Particle> particles;
    float targetX = targetXDistribution(randomEngine);
    float targetY = targetYDistribution(randomEngine);
    float targetHeight = targetHeightDistribution(randomEngine);
    float targetVerticalSpeed = targetSpeedDistribution(randomEngine);
    float targetPulse = 0.0f;
    float aimAngle = -0.12f;
    float aimDirection = 1.0f;
    int score = 0;
    int shotsFired = 0;
    int bestScore = 0;
    float timeRemaining = roundDuration; // NEW
    bool gameOver = false;
    bool paused = false;
    sf::Clock frameClock;

    const auto resetGame = [&]()
    {
        projectiles.clear();
        particles.clear();
        targetX = targetXDistribution(randomEngine);
        targetY = targetYDistribution(randomEngine);
        targetHeight = targetHeightDistribution(randomEngine);
        targetVerticalSpeed = targetSpeedDistribution(randomEngine);
        targetPulse = 0.0f;
        aimAngle = -0.12f;
        aimDirection = 1.0f;
        score = 0;
        shotsFired = 0;
        timeRemaining = roundDuration; // NEW
        gameOver = false;
        paused = false;
        frameClock.restart();
    };

    while (window.isOpen())
    {
        while (const std::optional event = window.pollEvent())
        {
            if (event->is<sf::Event::Closed>())
            {
                window.close();
            }

            if (const auto* keyPressed = event->getIf<sf::Event::KeyPressed>())
            {
                if (keyPressed->code == sf::Keyboard::Key::Escape)
                {
                    window.close();
                }
                else if (keyPressed->code == sf::Keyboard::Key::R)
                {
                    resetGame();
                }
                else if (keyPressed->code == sf::Keyboard::Key::P && !gameOver)
                {
                    paused = !paused;
                }
                else if (keyPressed->code == sf::Keyboard::Key::Up && !gameOver && !paused)
                {
                    aimAngle = std::max(-0.62f, aimAngle - 0.10f);
                }
                else if (keyPressed->code == sf::Keyboard::Key::Down && !gameOver && !paused)
                {
                    aimAngle = std::min(0.62f, aimAngle + 0.10f);
                }
                else if (keyPressed->code == sf::Keyboard::Key::Space && !gameOver && !paused)
                {
                    const sf::Vector2f direction{std::cos(aimAngle), std::sin(aimAngle)};
                    const sf::Vector2f muzzle = cannonCenter + direction * cannonLength;
                    projectiles.push_back({muzzle, muzzle, direction * 560.0f});
                    addMuzzleFlash(particles, muzzle, direction, randomEngine); // NEW
                    ++shotsFired;
                }
            }
        }

        const float deltaTime = std::min(frameClock.restart().asSeconds(), 0.04f);

        if (!paused && !gameOver)
        {
            // NEW: countdown timer driving the round.
            timeRemaining -= deltaTime;
            if (timeRemaining <= 0.0f)
            {
                timeRemaining = 0.0f;
                gameOver = true;
            }

            aimAngle += aimDirection * 0.42f * deltaTime;
            if (aimAngle > 0.62f)
            {
                aimAngle = 0.62f;
                aimDirection = -1.0f;
            }
            else if (aimAngle < -0.62f)
            {
                aimAngle = -0.62f;
                aimDirection = 1.0f;
            }

            targetY += targetVerticalSpeed * deltaTime;
            if (targetY < playTop + targetHeight / 2.0f)
            {
                targetY = playTop + targetHeight / 2.0f;
                targetVerticalSpeed = std::abs(targetVerticalSpeed);
            }
            else if (targetY > playBottom - targetHeight / 2.0f)
            {
                targetY = playBottom - targetHeight / 2.0f;
                targetVerticalSpeed = -std::abs(targetVerticalSpeed);
            }
            targetPulse += deltaTime * 4.0f;

            for (Projectile& shot : projectiles)
            {
                if (!shot.active)
                {
                    continue;
                }

                shot.previousPosition = shot.position;
                shot.position += shot.velocity * deltaTime;
                if (shot.position.x > playRight + 40.0f || shot.position.y < playTop - 40.0f ||
                    shot.position.y > playBottom + 40.0f)
                {
                    shot.active = false;
                }

                // NEW: a short-lived trail particle behind every active shot.
                particles.push_back({
                    shot.position,
                    -shot.velocity * 0.05f,
                    0.18f,
                    0.18f,
                    2.2f,
                    sf::Color(255, 220, 140)});

                const sf::FloatRect targetBounds(
                    {targetX, targetY - targetHeight / 2.0f},
                    {targetWidth, targetHeight});
                if (shot.active && projectileHitsRectangle(
                                      shot.previousPosition, shot.position,
                                      targetBounds, projectileRadius))
                {
                    shot.active = false;
                    ++score;
                    bestScore = std::max(bestScore, score);
                    addExplosion(particles, {targetX, targetY}, randomEngine);
                    targetX = targetXDistribution(randomEngine);
                    targetY = targetYDistribution(randomEngine);
                    targetHeight = targetHeightDistribution(randomEngine);
                    targetVerticalSpeed = targetSpeedDistribution(randomEngine) *
                                          (targetVerticalSpeed < 0.0f ? -1.0f : 1.0f);
                }
            }

            projectiles.erase(
                std::remove_if(projectiles.begin(), projectiles.end(),
                               [](const Projectile& shot) { return !shot.active; }),
                projectiles.end());
        }

        for (Particle& particle : particles)
        {
            particle.position += particle.velocity * deltaTime;
            particle.velocity *= std::max(0.0f, 1.0f - 2.2f * deltaTime);
            particle.life -= deltaTime;
        }
        particles.erase(
            std::remove_if(particles.begin(), particles.end(),
                           [](const Particle& particle) { return particle.life <= 0.0f; }),
            particles.end());

        const float accuracy = shotsFired == 0
                                   ? 0.0f
                                   : static_cast<float>(score) * 100.0f /
                                         static_cast<float>(shotsFired);
        const int secondsLeft = static_cast<int>(std::ceil(timeRemaining));
        window.setTitle(
            "Precision Pulse | Score: " + std::to_string(score) +
            " | Best: " + std::to_string(bestScore) +
            " | Time: " + std::to_string(secondsLeft) + "s" +
            " | Shots: " + std::to_string(shotsFired) +
            " | Accuracy: " + std::to_string(static_cast<int>(accuracy)) +
            "% | Space: fire | Up/Down: aim | P: pause | R: restart");

        if (hudText)
        {
            hudText->setString(
                "Score: " + std::to_string(score) +
                "   Best: " + std::to_string(bestScore) +
                "   Time: " + std::to_string(secondsLeft) + "s" +
                "   Shots: " + std::to_string(shotsFired) +
                "   Accuracy: " + std::to_string(static_cast<int>(accuracy)) + "%");
            // Flash the HUD red once time is running low.
            if (!gameOver && secondsLeft <= 10 && (static_cast<int>(targetPulse * 2.0f) % 2 == 0))
            {
                hudText->setFillColor(sf::Color(255, 120, 120));
            }
            else
            {
                hudText->setFillColor(sf::Color(230, 240, 255));
            }
        }

        const sf::Vector2f aimDirectionVector{std::cos(aimAngle), std::sin(aimAngle)};
        cannonBarrel.setPosition(cannonCenter);
        cannonBarrel.setRotation(sf::radians(aimAngle));

        // FIX: origin is now the rectangle's center, so the pulse scales the
        // target evenly instead of drifting toward the bottom-right corner.
        target.setSize({targetWidth, targetHeight});
        target.setOrigin({targetWidth / 2.0f, targetHeight / 2.0f});
        target.setPosition({targetX, targetY});
        const float pulseScale = 1.0f + std::sin(targetPulse) * 0.04f;
        target.setScale({pulseScale, pulseScale});
        targetStripe.setPosition({targetX - 2.0f, targetY - 5.0f});
        targetCore.setPosition({targetX - 4.0f, targetY - 2.0f});

        // NEW: pulsing red glow behind the target once time is running low.
        targetWarningGlow.setPosition({targetX, targetY});
        if (!gameOver && secondsLeft <= 10)
        {
            const float warningPulse = 0.5f + 0.5f * std::sin(targetPulse * 3.0f);
            targetWarningGlow.setFillColor(
                sf::Color(255, 60, 60, static_cast<std::uint8_t>(60 + warningPulse * 90.0f)));
        }
        else
        {
            targetWarningGlow.setFillColor(sf::Color(255, 60, 60, 0));
        }

        window.clear();
        window.draw(backgroundGradient);
        window.draw(playArea);
        window.draw(floor);

        for (int index = 1; index <= 9; ++index)
        {
            const sf::Vector2f dotPosition = cannonCenter + aimDirectionVector * (75.0f * index);
            aimDot.setPosition(dotPosition);
            window.draw(aimDot);
        }

        window.draw(cannonBarrel);
        window.draw(cannonBase);
        window.draw(targetWarningGlow);
        window.draw(target);
        window.draw(targetStripe);
        window.draw(targetCore);

        for (const Projectile& shot : projectiles)
        {
            projectile.setPosition(shot.position);
            window.draw(projectile);
        }

        for (const Particle& particle : particles)
        {
            sf::CircleShape spark(particle.radius, 12);
            spark.setOrigin({particle.radius, particle.radius});
            spark.setPosition(particle.position);
            const auto alpha = static_cast<std::uint8_t>(255.0f *
                std::clamp(particle.life / particle.maxLife, 0.0f, 1.0f));
            spark.setFillColor(sf::Color(particle.color.r, particle.color.g, particle.color.b, alpha));
            window.draw(spark);
        }

        if (hudText)
        {
            window.draw(*hudText);
        }

        if (paused || gameOver)
        {
            sf::RectangleShape overlay({static_cast<float>(windowWidth), static_cast<float>(windowHeight)});
            overlay.setFillColor(sf::Color(0, 0, 0, 110));
            window.draw(overlay);

            // NEW: readable pause / game-over banner instead of just a dim overlay.
            if (bannerText)
            {
                if (gameOver)
                {
                    bannerText->setString(
                        "GAME OVER\nScore: " + std::to_string(score) +
                        "   Best: " + std::to_string(bestScore) +
                        "   Accuracy: " + std::to_string(static_cast<int>(accuracy)) + "%" +
                        "\nPress R to play again");
                }
                else
                {
                    bannerText->setString("PAUSED\nPress P to resume");
                }
                centerText(*bannerText,
                          {(playLeft + playRight) / 2.0f, (playTop + playBottom) / 2.0f});
                window.draw(*bannerText);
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

    return 0;
}