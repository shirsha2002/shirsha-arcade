// Balloon Burst by Shirsha Mitra. C++17 / SFML 3.
#include <SFML/Graphics.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace
{
    constexpr float pi = 3.14159265f;

    enum class BalloonKind
    {
        Normal,
        Bonus // golden, smaller, faster, worth more points
    };

    struct Balloon
    {
        float spawnX = 0.0f;
        float wobblePhase = 0.0f;
        float wobbleSpeed = 1.0f;
        sf::Vector2f position;
        float verticalSpeed = 0.0f; // + = moving down, - = moving up
        float radius = 24.0f;
        sf::Color color = sf::Color::White;
        int value = 1;
        BalloonKind kind = BalloonKind::Normal;
        bool active = false;
    };

    struct Arrow
    {
        sf::Vector2f position;
        float speed;
        bool active;
    };

    struct TrailDot
    {
        sf::Vector2f position;
        float life;
    };

    struct Particle
    {
        sf::Vector2f position;
        sf::Vector2f velocity;
        float life;
        float maxLife;
        sf::Color color;
        float radius;
    };

    struct ScorePopup
    {
        sf::Vector2f position;
        float life;
        int value;
        sf::Color color;
    };

    struct Cloud
    {
        sf::Vector2f position;
        float speed;
        float scale;
    };

    bool circlesIntersect(sf::Vector2f firstCenter, float firstRadius,
                          sf::Vector2f secondCenter, float secondRadius)
    {
        const float dx = firstCenter.x - secondCenter.x;
        const float dy = firstCenter.y - secondCenter.y;
        const float distanceSquared = dx * dx + dy * dy;
        const float combinedRadius = firstRadius + secondRadius;
        return distanceSquared <= combinedRadius * combinedRadius;
    }

    // Tries a handful of common system font locations so the HUD text works
    // out of the box on Windows / macOS / Linux without shipping a font file.
    // If none are found, the game still runs fine - it just skips on-screen
    // text and keeps using the window title bar.
    bool loadAnyFont(sf::Font& font)
    {
        const char* candidatePaths[] = {
            "C:/Windows/Fonts/segoeui.ttf",
            "C:/Windows/Fonts/arial.ttf",
            "/System/Library/Fonts/Supplemental/Arial.ttf",
            "/System/Library/Fonts/Helvetica.ttc",
            "/Library/Fonts/Arial.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
            "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf"
        };

        for (const char* path : candidatePaths)
        {
            if (font.openFromFile(path))
            {
                return true;
            }
        }
        return false;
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

    // ---- Tunable constants -------------------------------------------------
    constexpr unsigned int windowWidth = 900;
    constexpr unsigned int windowHeight = 650;
    constexpr float playTop = 80.0f;
    constexpr float playBottom = 570.0f;

    constexpr float launcherX = 80.0f;
    constexpr float launcherHalfHeight = 12.0f;
    constexpr float launcherMoveSpeed = 260.0f;   // Up/Down aiming speed
    constexpr float arrowSpawnOffsetX = 74.0f;
    constexpr float arrowSpeed = 650.0f;
    constexpr float fireCooldownDuration = 0.22f; // small delay between shots

    constexpr float balloonRadiusNormal = 24.0f;
    constexpr float balloonRadiusBonus = 18.0f;   // golden balloons: smaller target
    constexpr float balloonMinimumSpeed = 35.0f;
    constexpr float balloonMaximumSpeed = 85.0f;
    constexpr float bonusChance = 0.14f;          // 14% of balloons are golden
    constexpr float wobbleAmplitude = 10.0f;      // gentle side-to-side sway

    constexpr float gameDuration = 60.0f;
    constexpr float comboWindow = 1.1f;           // seconds between hits to keep a combo
    constexpr int baseBalloonCount = 6;
    constexpr int maxBalloonCount = 10;           // difficulty ramp is capped here

    sf::RenderWindow window(
        sf::VideoMode({windowWidth, windowHeight}),
        "Balloon Burst");
    window.setFramerateLimit(60);

    std::random_device randomDevice;
    std::mt19937 randomEngine(randomDevice());

    const std::array<sf::Color, 6> balloonPalette = {
        sf::Color(240, 90, 90),
        sf::Color(90, 150, 240),
        sf::Color(250, 200, 60),
        sf::Color(110, 200, 120),
        sf::Color(190, 110, 220),
        sf::Color(250, 150, 80)
    };
    const sf::Color goldColor(255, 210, 70);

    std::uniform_real_distribution<float> xDistribution(250.0f, 820.0f);
    std::uniform_real_distribution<float> yDistribution(
        playTop + balloonRadiusNormal, playBottom - balloonRadiusNormal);
    std::uniform_real_distribution<float> speedDistribution(
        balloonMinimumSpeed, balloonMaximumSpeed);
    std::uniform_real_distribution<float> directionDistribution(0.0f, 1.0f);
    std::uniform_real_distribution<float> chanceDistribution(0.0f, 1.0f);
    std::uniform_int_distribution<int> colorIndexDistribution(0, static_cast<int>(balloonPalette.size()) - 1);
    std::uniform_real_distribution<float> wobblePhaseDistribution(0.0f, 2.0f * pi);
    std::uniform_real_distribution<float> wobbleSpeedDistribution(0.8f, 1.8f);
    std::uniform_real_distribution<float> particleAngleDistribution(0.0f, 2.0f * pi);
    std::uniform_real_distribution<float> particleSpeedDistribution(70.0f, 190.0f);
    std::uniform_real_distribution<float> particleLifeDistribution(0.45f, 0.75f);
    std::uniform_real_distribution<float> particleRadiusDistribution(2.0f, 4.0f);
    std::uniform_real_distribution<float> cloudXDistribution(0.0f, static_cast<float>(windowWidth));
    std::uniform_real_distribution<float> cloudYDistribution(20.0f, 560.0f);
    std::uniform_real_distribution<float> cloudSpeedDistribution(8.0f, 22.0f);
    std::uniform_real_distribution<float> cloudScaleDistribution(0.6f, 1.4f);

    // Spawns one balloon. speedMultiplier grows a little each wave, but is
    // always capped by the caller so balloons never become unreasonably fast.
    const auto spawnBalloon = [&](float speedMultiplier) -> Balloon
    {
        Balloon balloon;
        const bool bonus = chanceDistribution(randomEngine) < bonusChance;
        balloon.kind = bonus ? BalloonKind::Bonus : BalloonKind::Normal;
        balloon.radius = bonus ? balloonRadiusBonus : balloonRadiusNormal;
        balloon.color = bonus ? goldColor : balloonPalette[colorIndexDistribution(randomEngine)];
        balloon.value = bonus ? 3 : 1;
        balloon.spawnX = xDistribution(randomEngine);
        balloon.position = {balloon.spawnX, yDistribution(randomEngine)};
        const float direction = directionDistribution(randomEngine) < 0.5f ? -1.0f : 1.0f;
        const float magnitude = speedDistribution(randomEngine) * speedMultiplier * (bonus ? 1.3f : 1.0f);
        balloon.verticalSpeed = direction * magnitude;
        balloon.wobblePhase = wobblePhaseDistribution(randomEngine);
        balloon.wobbleSpeed = wobbleSpeedDistribution(randomEngine);
        balloon.active = true;
        return balloon;
    };

    const auto spawnPopBurst = [&](std::vector<Particle>& particles, sf::Vector2f position, sf::Color color)
    {
        constexpr int burstCount = 14;
        for (int i = 0; i < burstCount; ++i)
        {
            const float angle = particleAngleDistribution(randomEngine);
            const float speed = particleSpeedDistribution(randomEngine);
            const float life = particleLifeDistribution(randomEngine);
            particles.push_back(Particle{
                position,
                {std::cos(angle) * speed, std::sin(angle) * speed},
                life, life, color, particleRadiusDistribution(randomEngine)});
        }
    };

    // ---- Font / text (optional: falls back gracefully if none is found) ---
    sf::Font font;
    const bool fontLoaded = loadAnyFont(font);

    std::optional<sf::Text> scoreText;
    std::optional<sf::Text> bestText;
    std::optional<sf::Text> waveText;
    std::optional<sf::Text> timerText;
    std::optional<sf::Text> comboText;
    std::optional<sf::Text> popupText;
    std::optional<sf::Text> bannerText;
    std::optional<sf::Text> messageText;
    std::optional<sf::Text> subMessageText;
    std::optional<sf::Text> hintText;

    if (fontLoaded)
    {
        scoreText.emplace(font, "", 26);
        scoreText->setFillColor(sf::Color(40, 40, 40));
        scoreText->setPosition({20.0f, 14.0f});

        bestText.emplace(font, "", 18);
        bestText->setFillColor(sf::Color(90, 90, 90));
        bestText->setPosition({20.0f, 48.0f});

        waveText.emplace(font, "", 20);
        waveText->setFillColor(sf::Color(60, 60, 60));
        waveText->setStyle(sf::Text::Style::Bold);

        timerText.emplace(font, "", 24);
        timerText->setStyle(sf::Text::Style::Bold);

        comboText.emplace(font, "", 22);
        comboText->setFillColor(sf::Color(240, 120, 30));
        comboText->setStyle(sf::Text::Style::Bold);

        popupText.emplace(font, "", 20);
        popupText->setStyle(sf::Text::Style::Bold);

        bannerText.emplace(font, "", 34);
        bannerText->setFillColor(sf::Color(255, 210, 70));
        bannerText->setOutlineColor(sf::Color(90, 60, 10));
        bannerText->setOutlineThickness(2.5f);
        bannerText->setStyle(sf::Text::Style::Bold);

        messageText.emplace(font, "", 42);
        messageText->setFillColor(sf::Color::White);
        messageText->setOutlineColor(sf::Color(20, 20, 20));
        messageText->setOutlineThickness(3.0f);
        messageText->setStyle(sf::Text::Style::Bold);

        subMessageText.emplace(font, "", 20);
        subMessageText->setFillColor(sf::Color(235, 235, 235));
        subMessageText->setOutlineColor(sf::Color(20, 20, 20));
        subMessageText->setOutlineThickness(2.0f);

        hintText.emplace(font, "Up/Down: aim    Space: shoot    Esc: quit", 15);
        hintText->setFillColor(sf::Color(255, 255, 255, 190));
        hintText->setOutlineColor(sf::Color(60, 60, 60, 160));
        hintText->setOutlineThickness(1.5f);
    }

    // ---- Background ---------------------------------------------------------
    sf::VertexArray skyGradient(sf::PrimitiveType::TriangleStrip, 4);
    const sf::Color skyTop(135, 206, 250);
    const sf::Color skyBottom(255, 248, 214);
    skyGradient[0] = sf::Vertex{{0.0f, 0.0f}, skyTop};
    skyGradient[1] = sf::Vertex{{0.0f, static_cast<float>(windowHeight)}, skyBottom};
    skyGradient[2] = sf::Vertex{{static_cast<float>(windowWidth), 0.0f}, skyTop};
    skyGradient[3] = sf::Vertex{{static_cast<float>(windowWidth), static_cast<float>(windowHeight)}, skyBottom};

    std::vector<Cloud> clouds;
    for (int i = 0; i < 4; ++i)
    {
        clouds.push_back(Cloud{
            {cloudXDistribution(randomEngine), cloudYDistribution(randomEngine)},
            cloudSpeedDistribution(randomEngine),
            cloudScaleDistribution(randomEngine)});
    }

    const auto drawCloud = [&](const Cloud& cloud)
    {
        sf::CircleShape puff(16.0f * cloud.scale, 20);
        puff.setFillColor(sf::Color(255, 255, 255, 160));
        puff.setOrigin({16.0f * cloud.scale, 16.0f * cloud.scale});
        const sf::Vector2f offsets[3] = {{-14.0f, 4.0f}, {0.0f, -5.0f}, {14.0f, 4.0f}};
        for (const auto& offset : offsets)
        {
            puff.setPosition({cloud.position.x + offset.x * cloud.scale,
                               cloud.position.y + offset.y * cloud.scale});
            window.draw(puff);
        }
    };

    sf::RectangleShape topBorder({static_cast<float>(windowWidth), 5.0f});
    topBorder.setPosition({0.0f, playTop - 2.5f});
    topBorder.setFillColor(sf::Color(90, 90, 90, 160));

    sf::RectangleShape bottomBorder({static_cast<float>(windowWidth), 5.0f});
    bottomBorder.setPosition({0.0f, playBottom - 2.5f});
    bottomBorder.setFillColor(sf::Color(90, 90, 90, 160));

    sf::RectangleShape aimRail({4.0f, playBottom - playTop});
    aimRail.setPosition({launcherX - 20.0f, playTop});
    aimRail.setFillColor(sf::Color(255, 255, 255, 110));

    // ---- Launcher -------------------------------------------------------
    sf::RectangleShape launcherBarrel({58.0f, 24.0f});
    launcherBarrel.setFillColor(sf::Color(30, 205, 165));
    launcherBarrel.setOutlineColor(sf::Color(0, 125, 105));
    launcherBarrel.setOutlineThickness(3.0f);

    sf::ConvexShape launcherTip;
    launcherTip.setPointCount(3);
    launcherTip.setPoint(0, {0.0f, 0.0f});
    launcherTip.setPoint(1, {0.0f, 24.0f});
    launcherTip.setPoint(2, {14.0f, 12.0f});
    launcherTip.setFillColor(sf::Color(0, 150, 125));

    sf::CircleShape launcherPivot(9.0f, 20);
    launcherPivot.setOrigin({9.0f, 9.0f});
    launcherPivot.setFillColor(sf::Color(0, 110, 95));
    launcherPivot.setPosition({launcherX - 6.0f, (playTop + playBottom) / 2.0f});

    sf::RectangleShape reloadBarBackground({40.0f, 6.0f});
    reloadBarBackground.setFillColor(sf::Color(255, 255, 255, 90));

    sf::RectangleShape reloadBarFill({40.0f, 6.0f});
    reloadBarFill.setFillColor(sf::Color(255, 255, 255, 225));

    sf::RectangleShape arrowBody({34.0f, 5.0f});
    arrowBody.setFillColor(sf::Color(0, 205, 165));

    sf::ConvexShape arrowHead;
    arrowHead.setPointCount(3);
    arrowHead.setPoint(0, {0.0f, 0.0f});
    arrowHead.setPoint(1, {0.0f, 14.0f});
    arrowHead.setPoint(2, {16.0f, 7.0f});
    arrowHead.setFillColor(sf::Color(0, 180, 145));

    sf::RectangleShape gameOverOverlay({static_cast<float>(windowWidth), static_cast<float>(windowHeight)});

    sf::RectangleShape bonusFlashOverlay({static_cast<float>(windowWidth), static_cast<float>(windowHeight)});

    // ---- Game state ---------------------------------------------------------
    std::vector<Balloon> balloons;
    std::vector<Arrow> arrows;
    std::vector<TrailDot> trail;
    std::vector<Particle> particles;
    std::vector<ScorePopup> popups;

    int score = 0;
    int bestScore = 0;
    int waveNumber = 1;
    int comboCount = 0;
    float comboTimer = comboWindow + 1.0f; // starts expired
    float elapsedTime = 0.0f;
    bool gameOver = false;

    float launcherY = (playTop + playBottom) / 2.0f;
    float recoilOffset = 0.0f;
    float fireCooldownTimer = 0.0f;
    float bonusFlashAlpha = 0.0f;
    float overlayFadeAlpha = 0.0f;

    float waveBannerTimer = 0.0f;
    constexpr float waveBannerDuration = 1.6f;
    std::string waveBannerMessage;

    const auto waveSpeedMultiplier = [&]()
    {
        return std::min(1.0f + static_cast<float>(waveNumber - 1) * 0.05f, 1.5f);
    };

    for (int index = 0; index < baseBalloonCount; ++index)
    {
        balloons.push_back(spawnBalloon(waveSpeedMultiplier()));
    }

    sf::Clock frameClock;

    const auto resetGame = [&]()
    {
        arrows.clear();
        particles.clear();
        popups.clear();
        trail.clear();
        score = 0;
        waveNumber = 1;
        comboCount = 0;
        comboTimer = comboWindow + 1.0f;
        elapsedTime = 0.0f;
        gameOver = false;
        launcherY = (playTop + playBottom) / 2.0f;
        recoilOffset = 0.0f;
        fireCooldownTimer = 0.0f;
        waveBannerTimer = 0.0f;
        overlayFadeAlpha = 0.0f;

        balloons.clear();
        for (int index = 0; index < baseBalloonCount; ++index)
        {
            balloons.push_back(spawnBalloon(waveSpeedMultiplier()));
        }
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
                else if (keyPressed->code == sf::Keyboard::Key::R && gameOver)
                {
                    resetGame();
                }
                else if (keyPressed->code == sf::Keyboard::Key::Space && !gameOver)
                {
                    if (fireCooldownTimer <= 0.0f)
                    {
                        arrows.push_back({{launcherX + arrowSpawnOffsetX, launcherY}, arrowSpeed, true});
                        fireCooldownTimer = fireCooldownDuration;
                        recoilOffset = 10.0f;
                    }
                }
            }
        }

        const float deltaTime = std::min(frameClock.restart().asSeconds(), 0.05f);

        // Clouds always drift, even on the game-over screen.
        for (auto& cloud : clouds)
        {
            cloud.position.x -= cloud.speed * deltaTime;
            if (cloud.position.x < -40.0f)
            {
                cloud.position.x = static_cast<float>(windowWidth) + 40.0f;
                cloud.position.y = cloudYDistribution(randomEngine);
            }
        }

        if (!gameOver)
        {
            elapsedTime += deltaTime;
            if (elapsedTime >= gameDuration)
            {
                gameOver = true;
                bestScore = std::max(bestScore, score);
                overlayFadeAlpha = 0.0f;
            }

            // ---- Continuous aiming (held keys, not one-shot events) ----------
            float moveDir = 0.0f;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W))
            {
                moveDir -= 1.0f;
            }
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S))
            {
                moveDir += 1.0f;
            }
            launcherY += moveDir * launcherMoveSpeed * deltaTime;
            launcherY = std::clamp(launcherY, playTop + launcherHalfHeight, playBottom - launcherHalfHeight);

            fireCooldownTimer = std::max(0.0f, fireCooldownTimer - deltaTime);
            recoilOffset = std::max(0.0f, recoilOffset - deltaTime * 70.0f);
            comboTimer += deltaTime;
            if (comboTimer > comboWindow)
            {
                comboCount = 0;
            }

            for (Arrow& arrow : arrows)
            {
                if (arrow.active)
                {
                    arrow.position.x += arrow.speed * deltaTime;
                    trail.push_back(TrailDot{arrow.position, 1.0f});
                    if (arrow.position.x > static_cast<float>(windowWidth) + 30.0f)
                    {
                        arrow.active = false;
                    }
                }
            }

            for (Balloon& balloon : balloons)
            {
                if (!balloon.active)
                {
                    continue;
                }

                balloon.position.y += balloon.verticalSpeed * deltaTime;
                if (balloon.position.y < playTop + balloon.radius)
                {
                    balloon.position.y = playTop + balloon.radius;
                    balloon.verticalSpeed = std::abs(balloon.verticalSpeed);
                }
                if (balloon.position.y > playBottom - balloon.radius)
                {
                    balloon.position.y = playBottom - balloon.radius;
                    balloon.verticalSpeed = -std::abs(balloon.verticalSpeed);
                }
                balloon.position.x = balloon.spawnX +
                    std::sin(elapsedTime * balloon.wobbleSpeed + balloon.wobblePhase) * wobbleAmplitude;
            }

            for (Arrow& arrow : arrows)
            {
                if (!arrow.active)
                {
                    continue;
                }

                const sf::Vector2f arrowTip = {arrow.position.x + 50.0f, arrow.position.y};
                for (Balloon& balloon : balloons)
                {
                    if (balloon.active && circlesIntersect(arrowTip, 8.0f,
                                                            balloon.position, balloon.radius))
                    {
                        arrow.active = false;
                        balloon.active = false;

                        comboTimer = 0.0f;
                        ++comboCount;
                        const int pointsAwarded = balloon.value + std::min(comboCount - 1, 4);
                        score += pointsAwarded;
                        bestScore = std::max(bestScore, score);

                        spawnPopBurst(particles, balloon.position, balloon.color);
                        if (fontLoaded)
                        {
                            popups.push_back(ScorePopup{balloon.position, 0.8f, pointsAwarded, balloon.color});
                        }
                        if (balloon.kind == BalloonKind::Bonus)
                        {
                            bonusFlashAlpha = 110.0f;
                        }
                        break;
                    }
                }
            }

            const bool allBalloonsHit = std::none_of(balloons.begin(), balloons.end(),
                [](const Balloon& balloon) { return balloon.active; });

            if (allBalloonsHit)
            {
                ++waveNumber;
                const int waveBonus = 5 + (waveNumber - 1) * 2;
                score += waveBonus;
                bestScore = std::max(bestScore, score);

                const int desiredCount = std::min(baseBalloonCount + (waveNumber - 1), maxBalloonCount);
                while (static_cast<int>(balloons.size()) < desiredCount)
                {
                    balloons.push_back(Balloon{});
                }
                for (Balloon& balloon : balloons)
                {
                    balloon = spawnBalloon(waveSpeedMultiplier());
                }

                waveBannerTimer = waveBannerDuration;
                waveBannerMessage = "Wave " + std::to_string(waveNumber) + "!  +" + std::to_string(waveBonus);
            }
        }
        else
        {
            overlayFadeAlpha = std::min(140.0f, overlayFadeAlpha + deltaTime * 260.0f);
        }

        // ---- Timed effects (run whether or not the round is over) ------------
        for (auto& particle : particles)
        {
            particle.velocity.y += 260.0f * deltaTime;
            particle.position += particle.velocity * deltaTime;
            particle.life = std::max(0.0f, particle.life - deltaTime);
        }
        particles.erase(std::remove_if(particles.begin(), particles.end(),
            [](const Particle& particle) { return particle.life <= 0.0f; }), particles.end());

        for (auto& popup : popups)
        {
            popup.position.y -= 42.0f * deltaTime;
            popup.life = std::max(0.0f, popup.life - deltaTime);
        }
        popups.erase(std::remove_if(popups.begin(), popups.end(),
            [](const ScorePopup& popup) { return popup.life <= 0.0f; }), popups.end());

        for (auto& dot : trail)
        {
            dot.life = std::max(0.0f, dot.life - deltaTime * 4.0f);
        }
        trail.erase(std::remove_if(trail.begin(), trail.end(),
            [](const TrailDot& dot) { return dot.life <= 0.0f; }), trail.end());

        arrows.erase(
            std::remove_if(arrows.begin(), arrows.end(),
                           [](const Arrow& arrow) { return !arrow.active; }),
            arrows.end());

        bonusFlashAlpha = std::max(0.0f, bonusFlashAlpha - deltaTime * 300.0f);
        waveBannerTimer = std::max(0.0f, waveBannerTimer - deltaTime);

        // ---- HUD text -----------------------------------------------------------
        const int remainingSeconds = std::max(
            0, static_cast<int>(std::ceil(gameDuration - elapsedTime)));

        if (scoreText) scoreText->setString("Score: " + std::to_string(score));
        if (bestText) bestText->setString("Best: " + std::to_string(bestScore));

        if (waveText)
        {
            waveText->setString("Wave " + std::to_string(waveNumber));
            const sf::FloatRect bounds = waveText->getLocalBounds();
            waveText->setOrigin({bounds.position.x + bounds.size.x / 2.0f, bounds.position.y});
            waveText->setPosition({static_cast<float>(windowWidth) / 2.0f, 16.0f});
        }

        if (timerText)
        {
            const bool urgent = remainingSeconds <= 10 && !gameOver;
            const float pulse = urgent ? (0.85f + 0.15f * std::sin(elapsedTime * 10.0f)) : 1.0f;
            timerText->setFillColor(urgent ? sf::Color(220, 60, 60) : sf::Color(50, 50, 50));
            timerText->setString("Time: " + std::to_string(remainingSeconds) + "s");
            const sf::FloatRect bounds = timerText->getLocalBounds();
            timerText->setOrigin({bounds.position.x + bounds.size.x, bounds.position.y});
            timerText->setScale({pulse, pulse});
            timerText->setPosition({static_cast<float>(windowWidth) - 20.0f, 16.0f});
        }

        if (comboText)
        {
            if (comboCount >= 2 && comboTimer <= comboWindow)
            {
                const float pulse = 1.0f + 0.12f * std::sin(elapsedTime * 14.0f);
                comboText->setString("Combo x" + std::to_string(comboCount) + "!");
                const sf::FloatRect bounds = comboText->getLocalBounds();
                comboText->setOrigin({bounds.position.x + bounds.size.x / 2.0f, bounds.position.y});
                comboText->setScale({pulse, pulse});
                comboText->setPosition({static_cast<float>(windowWidth) / 2.0f, 46.0f});
            }
        }

        if (bannerText && waveBannerTimer > 0.0f)
        {
            const std::uint8_t alpha = static_cast<std::uint8_t>(
                std::min(255.0f, (waveBannerTimer / waveBannerDuration) * 320.0f));
            bannerText->setString(waveBannerMessage);
            bannerText->setFillColor(sf::Color(255, 210, 70, alpha));
            bannerText->setOutlineColor(sf::Color(90, 60, 10, alpha));
            const sf::FloatRect bounds = bannerText->getLocalBounds();
            bannerText->setOrigin({bounds.position.x + bounds.size.x / 2.0f, bounds.position.y + bounds.size.y / 2.0f});
            bannerText->setPosition({static_cast<float>(windowWidth) / 2.0f, playTop + 40.0f});
        }

        if (gameOver && messageText && subMessageText)
        {
            messageText->setString("TIME'S UP!");
            const sf::FloatRect bounds = messageText->getLocalBounds();
            messageText->setOrigin({bounds.position.x + bounds.size.x / 2.0f, bounds.position.y + bounds.size.y / 2.0f});
            messageText->setPosition({static_cast<float>(windowWidth) / 2.0f, static_cast<float>(windowHeight) / 2.0f - 30.0f});

            subMessageText->setString("Score: " + std::to_string(score) + "   Best: " + std::to_string(bestScore) +
                                       "   -   Press R to play again");
            const sf::FloatRect subBounds = subMessageText->getLocalBounds();
            subMessageText->setOrigin({subBounds.position.x + subBounds.size.x / 2.0f, subBounds.position.y + subBounds.size.y / 2.0f});
            subMessageText->setPosition({static_cast<float>(windowWidth) / 2.0f, static_cast<float>(windowHeight) / 2.0f + 24.0f});
        }

        if (hintText)
        {
            const sf::FloatRect bounds = hintText->getLocalBounds();
            hintText->setOrigin({bounds.position.x + bounds.size.x / 2.0f, bounds.position.y});
            hintText->setPosition({static_cast<float>(windowWidth) / 2.0f, static_cast<float>(windowHeight) - 26.0f});
        }

        if (gameOver)
        {
            window.setTitle(
                "Balloon Burst - Time Up | Score: " + std::to_string(score) +
                " | Best: " + std::to_string(bestScore) + " | Press R to restart");
        }
        else
        {
            window.setTitle(
                "Balloon Burst | Score: " + std::to_string(score) +
                " | Wave: " + std::to_string(waveNumber) +
                " | Time left: " + std::to_string(remainingSeconds) + "s");
        }

        // ---- Draw ---------------------------------------------------------------
        window.clear();
        window.draw(skyGradient);
        for (const auto& cloud : clouds)
        {
            drawCloud(cloud);
        }
        window.draw(topBorder);
        window.draw(bottomBorder);
        window.draw(aimRail);

        for (const auto& dot : trail)
        {
            sf::CircleShape trailDot(3.0f, 10);
            trailDot.setOrigin({3.0f, 3.0f});
            trailDot.setPosition(dot.position);
            trailDot.setFillColor(sf::Color(0, 205, 165, static_cast<std::uint8_t>(dot.life * 140)));
            window.draw(trailDot);
        }

        for (const Arrow& arrow : arrows)
        {
            arrowBody.setPosition(arrow.position);
            window.draw(arrowBody);
            arrowHead.setPosition({arrow.position.x + 32.0f, arrow.position.y - 4.5f});
            window.draw(arrowHead);
        }

        for (const Balloon& balloon : balloons)
        {
            if (!balloon.active)
            {
                continue;
            }

            if (balloon.kind == BalloonKind::Bonus)
            {
                const float glowPulse = 0.5f + 0.5f * std::sin(elapsedTime * 6.0f);
                sf::CircleShape glow(balloon.radius + 6.0f + glowPulse * 3.0f, 30);
                glow.setOrigin({glow.getRadius(), glow.getRadius()});
                glow.setPosition(balloon.position);
                glow.setFillColor(sf::Color(255, 230, 140, static_cast<std::uint8_t>(70 + glowPulse * 60)));
                window.draw(glow);
            }

            sf::CircleShape balloonShape(balloon.radius, 40);
            balloonShape.setOrigin({balloon.radius, balloon.radius});
            balloonShape.setPosition(balloon.position);
            balloonShape.setFillColor(balloon.color);
            balloonShape.setOutlineColor(sf::Color(
                static_cast<std::uint8_t>(balloon.color.r * 0.55f),
                static_cast<std::uint8_t>(balloon.color.g * 0.55f),
                static_cast<std::uint8_t>(balloon.color.b * 0.55f)));
            balloonShape.setOutlineThickness(3.0f);
            window.draw(balloonShape);

            sf::CircleShape shine(balloon.radius * 0.3f, 20);
            shine.setOrigin({balloon.radius * 0.3f, balloon.radius * 0.3f});
            shine.setPosition({balloon.position.x - balloon.radius * 0.35f, balloon.position.y - balloon.radius * 0.4f});
            shine.setFillColor(sf::Color(255, 255, 255, 150));
            window.draw(shine);

            sf::RectangleShape balloonString({2.0f, 20.0f});
            balloonString.setPosition({balloon.position.x - 1.0f, balloon.position.y + balloon.radius});
            balloonString.setFillColor(sf::Color(90, 90, 90));
            window.draw(balloonString);
        }

        for (const auto& particle : particles)
        {
            sf::CircleShape dot(particle.radius, 10);
            dot.setOrigin({particle.radius, particle.radius});
            dot.setPosition(particle.position);
            const std::uint8_t alpha = static_cast<std::uint8_t>(255.0f * (particle.life / particle.maxLife));
            dot.setFillColor(sf::Color(particle.color.r, particle.color.g, particle.color.b, alpha));
            window.draw(dot);
        }

        launcherBarrel.setPosition({launcherX - recoilOffset, launcherY - launcherHalfHeight});
        launcherTip.setPosition({launcherX - recoilOffset + 58.0f, launcherY - launcherHalfHeight});
        window.draw(launcherPivot);
        window.draw(launcherBarrel);
        window.draw(launcherTip);

        reloadBarBackground.setPosition({launcherX - recoilOffset, launcherY + launcherHalfHeight + 6.0f});
        window.draw(reloadBarBackground);
        const float reloadFraction = 1.0f - (fireCooldownTimer / fireCooldownDuration);
        reloadBarFill.setSize({40.0f * std::clamp(reloadFraction, 0.0f, 1.0f), 6.0f});
        reloadBarFill.setPosition({launcherX - recoilOffset, launcherY + launcherHalfHeight + 6.0f});
        window.draw(reloadBarFill);

        if (popupText)
        {
            for (const auto& popup : popups)
            {
                popupText->setString("+" + std::to_string(popup.value));
                const std::uint8_t alpha = static_cast<std::uint8_t>(255.0f * (popup.life / 0.8f));
                popupText->setFillColor(sf::Color(popup.color.r, popup.color.g, popup.color.b, alpha));
                const sf::FloatRect bounds = popupText->getLocalBounds();
                popupText->setOrigin({bounds.position.x + bounds.size.x / 2.0f, bounds.position.y + bounds.size.y / 2.0f});
                popupText->setPosition(popup.position);
                window.draw(*popupText);
            }
        }

        if (bonusFlashAlpha > 0.0f)
        {
            bonusFlashOverlay.setFillColor(sf::Color(255, 215, 80, static_cast<std::uint8_t>(bonusFlashAlpha)));
            window.draw(bonusFlashOverlay);
        }

        if (scoreText) window.draw(*scoreText);
        if (bestText) window.draw(*bestText);
        if (waveText) window.draw(*waveText);
        if (timerText) window.draw(*timerText);
        if (comboText && comboCount >= 2 && comboTimer <= comboWindow) window.draw(*comboText);
        if (bannerText && waveBannerTimer > 0.0f) window.draw(*bannerText);
        if (hintText) window.draw(*hintText);

        if (overlayFadeAlpha > 0.0f)
        {
            gameOverOverlay.setFillColor(sf::Color(20, 20, 30, static_cast<std::uint8_t>(overlayFadeAlpha)));
            window.draw(gameOverOverlay);
        }
        if (gameOver && messageText && subMessageText)
        {
            window.draw(*messageText);
            window.draw(*subMessageText);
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