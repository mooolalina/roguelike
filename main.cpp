#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <vector>
#include <iostream>
#include <memory>
#include <random>
#include <cmath>
#include <algorithm>
#include <optional>
#include <string>

const float WINDOW_W = 800;
const float WINDOW_H = 600;
const float WALL_THICKNESS = 20;
const float TILE_SIZE = 40.f;

enum class GameState { Menu, Playing, GameOver, Victory, Paused };

std::mt19937 rng(std::random_device{}());

// стены
class Wall {
public:
    sf::RectangleShape shape;
    sf::FloatRect rect;

    Wall(float x, float y) {
        shape.setSize(sf::Vector2f(TILE_SIZE * 4, TILE_SIZE));
        shape.setPosition(sf::Vector2f(x, y));

        static sf::Texture texture;
        static bool loaded = false;

        if (!loaded) {
            if (texture.loadFromFile("resources/wall.png")) {
                texture.setRepeated(true);
                loaded = true;
            }
        }

        if (loaded) {
            shape.setTexture(&texture);
            shape.setTextureRect(sf::IntRect({ 0, 0 }, { (int)(TILE_SIZE * 4), (int)TILE_SIZE }));
        }
        else {
            shape.setFillColor(sf::Color(139, 69, 19));
        }

        rect = shape.getGlobalBounds();
    }
};

class Entity {
public:
    sf::CircleShape shape;
    sf::Vector2f pos;
    float radius;
    bool alive = true;
    float hp = 0.f;

    Entity(float x, float y, float r, sf::Color color) : pos(x, y), radius(r) {
        shape.setRadius(r);
        shape.setOrigin(sf::Vector2f(r, r));
        shape.setFillColor(color);
        shape.setPosition(pos);
    }

    virtual ~Entity() = default;
    virtual void update(float dt, sf::Vector2f playerPos) = 0;
    virtual void draw(sf::RenderWindow& window) { window.draw(shape); }

    bool collidesWith(const Entity& other) const {
        float dx = pos.x - other.pos.x;
        float dy = pos.y - other.pos.y;
        float dist = std::sqrt(dx * dx + dy * dy);
        return dist < (radius + other.radius);
    }
};

class Projectile {
public:
    sf::CircleShape shape;
    sf::Vector2f pos;
    sf::Vector2f velocity;
    float damage;
    bool alive = true;

    Projectile(sf::Vector2f startPos, sf::Vector2f targetPos, float dmg) {
        pos = startPos;
        damage = dmg;
        shape.setRadius(5.f);
        shape.setOrigin(sf::Vector2f(5.f, 5.f));
        shape.setFillColor(sf::Color::Yellow);
        shape.setPosition(pos);

        sf::Vector2f dir = targetPos - startPos;
        float len = std::sqrt(dir.x * dir.x + dir.y * dir.y);
        if (len > 0) dir /= len;

        float speed = 400.f;
        velocity = dir * speed;
    }

    void update(float dt) {
        pos += velocity * dt;
        shape.setPosition(pos);
    }

    bool collidesWith(const Entity& other) const {
        float dx = pos.x - other.pos.x;
        float dy = pos.y - other.pos.y;
        float dist = std::sqrt(dx * dx + dy * dy);
        return dist < (5.f + other.radius);
    }

    bool collidesWithWall(const sf::FloatRect& wallRect) const {
        return wallRect.contains(pos);
    }
};

class Player : public Entity {
public:
    float speed = 250.f;
    float hp = 100.f;
    float maxHp = 100.f;
    float invulnerabilityTimer = 0.f;

    float shootCooldown = 0.f;
    float shootInterval = 1.0f;
    float baseDamage = 5.f;
    float damageMultiplier = 1.f;
    float doubleDamageTimer = 0.f;
    float freezeTimer = 0.f;

    sf::Texture texture;
    std::optional<sf::Sprite> sprite;

    Player(float x, float y) : Entity(x, y, 15.f, sf::Color::Green) {
        this->hp = 100.f;
        this->maxHp = 100.f;

        if (!texture.loadFromFile("resources/player.png")) {
            std::cout << "Image not found" << std::endl;
        }
        else {
            std::cout << "Image loaded" << std::endl;

            sprite.emplace(texture);

            sf::FloatRect bounds = sprite->getLocalBounds();
            sprite->setOrigin(sf::Vector2f(bounds.size.x / 2.f, bounds.size.y / 2.f));
        }
    }

    void update(float dt, sf::Vector2f) override {
        if (invulnerabilityTimer > 0) invulnerabilityTimer -= dt;
        if (shootCooldown > 0) shootCooldown -= dt;

        if (doubleDamageTimer > 0) {
            doubleDamageTimer -= dt;
            if (doubleDamageTimer <= 0) {
                damageMultiplier = 1.f;
            }
        }

        if (freezeTimer > 0) {
            freezeTimer -= dt;
        }

        sf::Vector2f dir(0.f, 0.f);
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W)) dir.y -= 1;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S)) dir.y += 1;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A)) dir.x -= 1;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D)) dir.x += 1;

        if (dir.x != 0 || dir.y != 0) {
            float len = std::sqrt(dir.x * dir.x + dir.y * dir.y);
            dir /= len;
            pos += dir * speed * dt;
            shape.setPosition(pos);
        }

        if (sprite.has_value()) {
            sprite->setPosition(pos);
            if (invulnerabilityTimer > 0) {
                sprite->setColor(sf::Color(255, 255, 255, 100));
            }
            else {
                sprite->setColor(sf::Color(255, 255, 255, 255));
            }
        }
    }

    void draw(sf::RenderWindow& window) override {
        if (sprite.has_value()) {
            window.draw(*sprite);
        }
    }
};

// первый тип (слизень)
class Slime : public Entity {
public:
    float speed = 60.f;
    sf::Vector2f dir;
    float changeTimer = 0.f;

    sf::Texture texture;
    std::optional<sf::Sprite> sprite;

    Slime(float x, float y) : Entity(x, y, 18.f, sf::Color::Green) {
        std::uniform_real_distribution<float> dist(-1.f, 1.f);
        dir = sf::Vector2f(dist(rng), dist(rng));
        hp = 5.f; //30

        if (!texture.loadFromFile("resources/slime.png")) {
            std::cout << "slime.png not found" << std::endl;
        }
        else {
            std::cout << "slime.png loaded" << std::endl;

            sprite.emplace(texture);
            sf::FloatRect bounds = sprite->getLocalBounds();
            sprite->setOrigin(sf::Vector2f(bounds.size.x / 2.f, bounds.size.y / 2.f));
        }
    }

    void update(float dt, sf::Vector2f playerPos) override {
        float dx = playerPos.x - pos.x;
        float dy = playerPos.y - pos.y;
        float distanceToPlayer = std::sqrt(dx * dx + dy * dy);

        if (distanceToPlayer < 150.f) {
            if (distanceToPlayer > 0) {
                sf::Vector2f chaseDir(dx / distanceToPlayer, dy / distanceToPlayer);
                pos += chaseDir * speed * dt;
            }
        }
        else {
            changeTimer -= dt;
            if (changeTimer <= 0) {
                changeTimer = 1.5f;
                std::uniform_real_distribution<float> dist(-1.f, 1.f);
                dir = sf::Vector2f(dist(rng), dist(rng));
            }
            pos += dir * speed * dt;
        }

        if (pos.x < WALL_THICKNESS + radius) { pos.x = WALL_THICKNESS + radius; dir.x *= -1; }
        if (pos.x > WINDOW_W - WALL_THICKNESS - radius) { pos.x = WINDOW_W - WALL_THICKNESS - radius; dir.x *= -1; }
        if (pos.y < WALL_THICKNESS + radius) { pos.y = WALL_THICKNESS + radius; dir.y *= -1; }
        if (pos.y > WINDOW_H - WALL_THICKNESS - radius) { pos.y = WINDOW_H - WALL_THICKNESS - radius; dir.y *= -1; }

        shape.setPosition(pos);

        if (sprite.has_value()) {
            sprite->setPosition(pos);
        }
    }

    void draw(sf::RenderWindow& window) override {
        if (sprite.has_value()) {
            window.draw(*sprite);
        }
    }
};

// второй тип (бегун)
class Runner : public Entity {
public:
    float speed = 180.f;

    sf::Texture texture;
    std::optional<sf::Sprite> sprite;

    Runner(float x, float y) : Entity(x, y, 14.f, sf::Color::Red) {
        hp = 5.f; //40

        if (!texture.loadFromFile("resources/runner.png")) {
            std::cout << "runner.png not found" << std::endl;
        }
        else {
            std::cout << "runner.png loaded" << std::endl;

            sprite.emplace(texture);
            sf::FloatRect bounds = sprite->getLocalBounds();
            sprite->setOrigin(sf::Vector2f(bounds.size.x / 2.f, bounds.size.y / 2.f));
        }
    }

    void update(float dt, sf::Vector2f playerPos) override {
        sf::Vector2f dir = playerPos - pos;
        float len = std::sqrt(dir.x * dir.x + dir.y * dir.y);
        if (len > 0) dir /= len;
        pos += dir * speed * dt;

        shape.setPosition(pos);

        if (sprite.has_value()) {
            sprite->setPosition(pos);
        }
    }

    void draw(sf::RenderWindow& window) override {
        if (sprite.has_value()) {
            window.draw(*sprite);
        }
    }
};

// третий тип (танк)
class Tank : public Entity {
public:
    float speed = 100.f;
    float attackCooldown = 0.f;

    sf::Texture texture;
    std::optional<sf::Sprite> sprite;

    Tank(float x, float y) : Entity(x, y, 22.f, sf::Color(255, 140, 0)) {
        hp = 5.f; //60

        if (!texture.loadFromFile("resources/tank.png")) {
            std::cout << "tank.png not found" << std::endl;
        }
        else {
            std::cout << "tank.png loaded" << std::endl;

            sprite.emplace(texture);
            sf::FloatRect bounds = sprite->getLocalBounds();
            sprite->setOrigin(sf::Vector2f(bounds.size.x / 2.f, bounds.size.y / 2.f));
        }
    }

    void update(float dt, sf::Vector2f playerPos) override {
        if (attackCooldown > 0) attackCooldown -= dt;

        sf::Vector2f dir = playerPos - pos;
        float len = std::sqrt(dir.x * dir.x + dir.y * dir.y);
        if (len > 0) dir /= len;
        pos += dir * speed * dt;

        shape.setPosition(pos);

        if (sprite.has_value()) {
            sprite->setPosition(pos);
        }
    }

    void draw(sf::RenderWindow& window) override {
        if (sprite.has_value()) {
            window.draw(*sprite);
        }
    }
};

// хилка
class HealItem {
public:
    sf::RectangleShape shape;
    bool active = false;

    sf::Texture texture;
    std::optional<sf::Sprite> sprite;

    HealItem() {
        shape.setSize(sf::Vector2f(20.f, 20.f));
        shape.setOrigin(sf::Vector2f(10.f, 10.f));
        shape.setFillColor(sf::Color(255, 105, 180));

        if (!texture.loadFromFile("resources/HealItem.png")) {
            std::cout << "HealItem.png not found" << std::endl;
        }
        else {
            std::cout << "HealItem.png loaded" << std::endl;

            sprite.emplace(texture);
            sf::FloatRect bounds = sprite->getLocalBounds();
            sprite->setOrigin(sf::Vector2f(bounds.size.x / 2.f, bounds.size.y / 2.f));
        }
    }

    void spawn(float x, float y) {
        shape.setPosition(sf::Vector2f(x, y));
        active = true;
    }

    void draw(sf::RenderWindow& window) {
        if (active) {
            if (sprite.has_value()) {
                sprite->setPosition(shape.getPosition());
                window.draw(*sprite);
            }
            else {
                window.draw(shape);
            }
        }
    }
};

// урон х2
class DamageItem {
public:
    sf::RectangleShape shape;
    bool active = false;

    sf::Texture texture;
    std::optional<sf::Sprite> sprite;

    DamageItem() {
        shape.setSize(sf::Vector2f(20.f, 20.f));
        shape.setOrigin(sf::Vector2f(10.f, 10.f));
        shape.setFillColor(sf::Color::Cyan);

        if (!texture.loadFromFile("resources/DamageItem.png")) {
            std::cout << "DamageItem.png not found" << std::endl;
        }
        else {
            std::cout << "DamageItem.png loaded" << std::endl;

            sprite.emplace(texture);
            sf::FloatRect bounds = sprite->getLocalBounds();
            sprite->setOrigin(sf::Vector2f(bounds.size.x / 2.f, bounds.size.y / 2.f));
        }
    }

    void spawn(float x, float y) {
        shape.setPosition(sf::Vector2f(x, y));
        active = true;
    }

    void draw(sf::RenderWindow& window) {
        if (active) {
            if (sprite.has_value()) {
                sprite->setPosition(shape.getPosition());
                window.draw(*sprite);
            }
            else {
                window.draw(shape);
            }
        }
    }
};

// заморозка
class FreezeItem {
public:
    sf::RectangleShape shape;
    bool active = false;

    sf::Texture texture;
    std::optional<sf::Sprite> sprite;

    FreezeItem() {
        shape.setSize(sf::Vector2f(20.f, 20.f));
        shape.setOrigin(sf::Vector2f(10.f, 10.f));
        shape.setFillColor(sf::Color::Yellow);

        if (!texture.loadFromFile("resources/FreezeItem.png")) {
            std::cout << "FreezeItem.png not found" << std::endl;
        }
        else {
            std::cout << "FreezeItem.png loaded" << std::endl;

            sprite.emplace(texture);
            sf::FloatRect bounds = sprite->getLocalBounds();
            sprite->setOrigin(sf::Vector2f(bounds.size.x / 2.f, bounds.size.y / 2.f));
        }
    }

    void spawn(float x, float y) {
        shape.setPosition(sf::Vector2f(x, y));
        active = true;
    }

    void draw(sf::RenderWindow& window) {
        if (active) {
            if (sprite.has_value()) {
                sprite->setPosition(shape.getPosition());
                window.draw(*sprite);
            }
            else {
                window.draw(shape);
            }
        }
    }
};

class Game {
public:
    sf::RenderWindow window;

    GameState currentState = GameState::Menu;

    sf::Texture menuLogoTex;
    std::optional<sf::Sprite> menuLogoSprite;
    sf::Texture menuStartTex;
    std::optional<sf::Sprite> menuStartSprite;
    sf::Texture menuQuitTex;
    std::optional<sf::Sprite> menuQuitSprite;
    sf::Texture pauseResumeTex;
    std::optional<sf::Sprite> pauseResumeSprite;
    sf::Texture pauseQuitTex;
    std::optional<sf::Sprite> pauseQuitSprite;

    sf::Texture gameOverResetTex;
    std::optional<sf::Sprite> gameOverResetSprite;
    sf::Texture gameOverExitTex;
    std::optional<sf::Sprite> gameOverExitSprite;

    std::unique_ptr<Player> player;
    std::vector<std::unique_ptr<Entity>> enemies;
    std::vector<Projectile> projectiles;
    std::vector<Wall> walls;

    sf::Texture bgTexture;
    std::optional<sf::Sprite> bgSprite;
    sf::Texture buffDamageTex;
    sf::Texture buffFreezeTex;
    std::optional<sf::Sprite> buffDamageSprite;
    std::optional<sf::Sprite> buffFreezeSprite;

    sf::Music bgMusic;
    sf::SoundBuffer damageBuffer;
    std::optional<sf::Sound> damageSound;
    sf::SoundBuffer enemyDamageBuffer;
    std::optional<sf::Sound> enemyDamageSound;

    sf::SoundBuffer bonusHealthBuffer;
    std::optional<sf::Sound> bonusHealthSound;
    sf::SoundBuffer bonusDamageBuffer;
    std::optional<sf::Sound> bonusDamageSound;
    sf::SoundBuffer bonusFreezeBuffer;
    std::optional<sf::Sound> bonusFreezeSound;

    sf::SoundBuffer deathBuffer;
    std::optional<sf::Sound> deathSound;
    sf::Music bgLossMusic;
    sf::Music menuMusic;
    sf::Music bgWinMusic;

    std::optional<sf::Text> pauseText;
    std::optional<sf::Text> deathText;

    HealItem healItem;
    float lastHealSpawnTime = 0.f;
    float healSpawnInterval = 30.f;

    DamageItem damageItem;
    float lastDamageSpawnTime = 0.f;
    float damageSpawnInterval = 40.f; //40

    FreezeItem freezeItem;
    float lastFreezeSpawnTime = 0.f;
    float freezeSpawnInterval = 50.f; //50

    sf::Texture hpBgTexture;
    sf::Texture hpFillTexture;
    std::optional<sf::Sprite> hpBgSprite;
    std::optional<sf::Sprite> hpFillSprite;

    sf::RectangleShape leftGate, rightGate;
    bool gatesOpen = false;
    bool victory = false;

    sf::Font font;
    std::optional<sf::Text> victoryText;

    bool gameOver = false;

    float gameTime = 0.f;
    int slimesSpawned = 0;
    int runnersSpawned = 0;
    int tanksSpawned = 0;

    float lastRunnerSpawnTime = 0.f;
    float lastTankSpawnTime = 0.f;

    Game() : window(sf::VideoMode({ (unsigned)WINDOW_W, (unsigned)WINDOW_H }), "Roguelike") {
        window.setFramerateLimit(60);
        //фон для игры:
        if (!bgTexture.loadFromFile("resources/background.png")) {
            std::cout << "background.png not found" << std::endl;
        }
        else {
            std::cout << "background.png loaded" << std::endl;
            bgSprite.emplace(bgTexture);
        }

        //звуки для игры:
        if (!menuMusic.openFromFile("resources/menu.wav")) {
            std::cout << "menu.wav not found" << std::endl;
        }
        else {
            menuMusic.setLooping(true);
            menuMusic.setVolume(50.f);  // громкость
            menuMusic.play();
        }

        if (!bgMusic.openFromFile("resources/bg.wav")) {
            std::cout << "bg.wav not found" << std::endl;
        }
        else {
            bgMusic.setLooping(true);
            bgMusic.setVolume(50.f);
        }

        if (!bgWinMusic.openFromFile("resources/bg_win.wav")) {
            std::cout << "bg_win.wav not found" << std::endl;
        }
        else {
            bgWinMusic.setVolume(70.f);
        }

        if (!damageBuffer.loadFromFile("resources/damage_player.wav")) {
            std::cout << "damage_player.wav not found" << std::endl;
        }
        else {
            std::cout << "damage_player.wav loaded" << std::endl;
            damageSound.emplace(damageBuffer);
            damageSound->setVolume(80.f); // громкость
        }

        if (!enemyDamageBuffer.loadFromFile("resources/damage_enemy.wav")) {
            std::cout << "damage_enemy.wav not found" << std::endl;
        }
        else {
            std::cout << "damage_enemy.wav loaded" << std::endl;
            enemyDamageSound.emplace(enemyDamageBuffer);
            enemyDamageSound->setVolume(80.f); // громкость
        }

        if (!bonusHealthBuffer.loadFromFile("resources/bonus_health.wav")) {
            std::cout << "bonus_health.wav not found" << std::endl;
        }
        else {
            bonusHealthSound.emplace(bonusHealthBuffer);
            bonusHealthSound->setVolume(80.f); // громкость
        }

        if (!bonusDamageBuffer.loadFromFile("resources/bonus_damage.wav")) {
            std::cout << "bonus_damage.wav not found" << std::endl;
        }
        else {
            bonusDamageSound.emplace(bonusDamageBuffer);
            bonusDamageSound->setVolume(80.f); // громкость
        }

        if (!bonusFreezeBuffer.loadFromFile("resources/bonus_freeze.wav")) {
            std::cout << "bonus_freeze.wav not found" << std::endl;
        }
        else {
            bonusFreezeSound.emplace(bonusFreezeBuffer);
            bonusFreezeSound->setVolume(80.f); // громкость
        }

        if (!deathBuffer.loadFromFile("resources/death.wav")) {
            std::cout << "death.wav not found" << std::endl;
        }
        else {
            deathSound.emplace(deathBuffer);
            deathSound->setVolume(100.f); // громкость
        }

        if (!bgLossMusic.openFromFile("resources/bg_loss.wav")) {
            std::cout << "bg_loss.wav not found" << std::endl;
        }
        else {
            bgLossMusic.setVolume(70.f); // громкость
        }

        //менюшка: лого, старт и выход (картинками)
        if (menuLogoTex.loadFromFile("resources/logo.png")) {
            menuLogoSprite.emplace(menuLogoTex);
            sf::FloatRect bounds = menuLogoSprite->getLocalBounds();
            menuLogoSprite->setOrigin(sf::Vector2f(bounds.size.x / 2.f, bounds.size.y / 2.f));
            menuLogoSprite->setPosition(sf::Vector2f(WINDOW_W / 2.f, 150.f));
            menuLogoSprite->setScale(sf::Vector2f(1.5f, 1.5f));
        }

        if (menuStartTex.loadFromFile("resources/play.png")) {
            menuStartSprite.emplace(menuStartTex);
            sf::FloatRect bounds = menuStartSprite->getLocalBounds();
            menuStartSprite->setOrigin(sf::Vector2f(bounds.size.x / 2.f, bounds.size.y / 2.f));
            menuStartSprite->setPosition(sf::Vector2f(WINDOW_W / 2.f, 350.f));
        }

        if (menuQuitTex.loadFromFile("resources/quit.png")) {
            menuQuitSprite.emplace(menuQuitTex);
            sf::FloatRect bounds = menuQuitSprite->getLocalBounds();
            menuQuitSprite->setOrigin(sf::Vector2f(bounds.size.x / 2.f, bounds.size.y / 2.f));
            menuQuitSprite->setPosition(sf::Vector2f(WINDOW_W / 2.f, 450.f));
        }

        if (gameOverResetTex.loadFromFile("resources/reset.png")) {
            gameOverResetSprite.emplace(gameOverResetTex);
            sf::FloatRect bounds = gameOverResetSprite->getLocalBounds();
            gameOverResetSprite->setOrigin(sf::Vector2f(bounds.size.x / 2.f, bounds.size.y / 2.f));
            gameOverResetSprite->setPosition(sf::Vector2f(WINDOW_W / 2.f, 350.f));
        }

        if (gameOverExitTex.loadFromFile("resources/quit.png")) {
            gameOverExitSprite.emplace(gameOverExitTex);
            sf::FloatRect bounds = gameOverExitSprite->getLocalBounds();
            gameOverExitSprite->setOrigin(sf::Vector2f(bounds.size.x / 2.f, bounds.size.y / 2.f));
            gameOverExitSprite->setPosition(sf::Vector2f(WINDOW_W / 2.f, 450.f));
        }

        if (pauseResumeTex.loadFromFile("resources/pause.png")) {
            pauseResumeSprite.emplace(pauseResumeTex);
            sf::FloatRect bounds = pauseResumeSprite->getLocalBounds();
            pauseResumeSprite->setOrigin(sf::Vector2f(bounds.size.x / 2.f, bounds.size.y / 2.f));
            pauseResumeSprite->setPosition(sf::Vector2f(WINDOW_W / 2.f, 350.f));
        }

        if (pauseQuitTex.loadFromFile("resources/quit.png")) {
            pauseQuitSprite.emplace(pauseQuitTex);
            sf::FloatRect bounds = pauseQuitSprite->getLocalBounds();
            pauseQuitSprite->setOrigin(sf::Vector2f(bounds.size.x / 2.f, bounds.size.y / 2.f));
            pauseQuitSprite->setPosition(sf::Vector2f(WINDOW_W / 2.f, 450.f));
        }

        player = std::make_unique<Player>(WINDOW_W / 2.f, WINDOW_H / 2.f);

        spawnWalls();
        spawnSlime();
        spawnSlime();

        //текстуры для всяких штук в игре:
        if (hpBgTexture.loadFromFile("resources/hp_bar_bg.png")) {
            hpBgSprite.emplace(hpBgTexture);
            hpBgSprite->setPosition(sf::Vector2f(10.f, 10.f));
        }

        if (hpFillTexture.loadFromFile("resources/hp_bar_fill.png")) {
            hpFillSprite.emplace(hpFillTexture);
            //подправить шкалу, чтобы ровно встала
            hpFillSprite->setPosition(sf::Vector2f(10.f, 30.f));

            hpFillSprite->setScale(sf::Vector2f(2.f, 2.f));
        }

        if (buffDamageTex.loadFromFile("resources/DamageItem.png")) {
            std::cout << "DamageItem.png loaded" << std::endl;
            buffDamageSprite.emplace(buffDamageTex);
        }

        if (buffFreezeTex.loadFromFile("resources/FreezeItem.png")) {
            std::cout << "FreezeItem.png loaded" << std::endl;
            buffFreezeSprite.emplace(buffFreezeTex);
        }

        leftGate.setSize(sf::Vector2f(WALL_THICKNESS, TILE_SIZE * 4));
        leftGate.setPosition(sf::Vector2f(0.f, WINDOW_H / 2.f - TILE_SIZE * 2));
        leftGate.setFillColor(sf::Color(100, 100, 100));

        rightGate.setSize(sf::Vector2f(WALL_THICKNESS, TILE_SIZE * 4));
        rightGate.setPosition(sf::Vector2f(WINDOW_W - WALL_THICKNESS, WINDOW_H / 2.f - TILE_SIZE * 2));
        rightGate.setFillColor(sf::Color(100, 100, 100));

        //экран победы (пока так):
        if (font.openFromFile("resources/arialmt.ttf")) {
            victoryText.emplace(font, L"WIN!!!", 80);
            victoryText->setFillColor(sf::Color::Green);
            sf::FloatRect textRect = victoryText->getLocalBounds();
            victoryText->setOrigin(sf::Vector2f(textRect.position.x + textRect.size.x / 2.f, textRect.position.y + textRect.size.y / 2.f));
            victoryText->setPosition(sf::Vector2f(WINDOW_W / 2.f, 200.f));

            pauseText.emplace(font, L"PAUSE", 80);
            pauseText->setFillColor(sf::Color::White);
            sf::FloatRect pRect = pauseText->getLocalBounds();
            pauseText->setOrigin(sf::Vector2f(pRect.position.x + pRect.size.x / 2.f, pRect.position.y + pRect.size.y / 2.f));
            pauseText->setPosition(sf::Vector2f(WINDOW_W / 2.f, 200.f));

            deathText.emplace(font, L"YOU DIED", 80);
            deathText->setFillColor(sf::Color::Red);
            sf::FloatRect dRect = deathText->getLocalBounds();
            deathText->setOrigin(sf::Vector2f(dRect.position.x + dRect.size.x / 2.f, dRect.position.y + dRect.size.y / 2.f));
            deathText->setPosition(sf::Vector2f(WINDOW_W / 2.f, 200.f));
        }
    }

    void run() {
        sf::Clock clock;
        while (window.isOpen()) {
            float dt = clock.restart().asSeconds();
            handleEvents();
            update(dt);
            draw();
        }
    }

private:
    void spawnWalls() {
        walls.clear();
        std::uniform_real_distribution<float> xDist(WALL_THICKNESS + 20.f, WINDOW_W - WALL_THICKNESS - (TILE_SIZE * 4) - 20.f);
        std::uniform_real_distribution<float> yDist(WALL_THICKNESS + 20.f, WINDOW_H - WALL_THICKNESS - TILE_SIZE - 20.f);

        for (int i = 0; i < 4; ++i) {
            float x = xDist(rng);
            float y = yDist(rng);

            sf::FloatRect checkRect(sf::Vector2f(x, y), sf::Vector2f(TILE_SIZE * 4, TILE_SIZE));

            if (checkRect.contains(player->pos)) {
                i--;
                continue;
            }

            bool tooClose = false;
            sf::FloatRect paddedRect(sf::Vector2f(x - 50.f, y - 50.f), sf::Vector2f(TILE_SIZE * 4 + 100.f, TILE_SIZE + 100.f));

            for (auto& w : walls) {
                if (paddedRect.findIntersection(w.rect)) {
                    tooClose = true;
                    break;
                }
            }
            if (tooClose) {
                i--;
                continue;
            }

            walls.emplace_back(x, y);
        }
    }

    void spawnSlime() {
        std::uniform_real_distribution<float> xDist(100.f, WINDOW_W - 100.f);
        std::uniform_real_distribution<float> yDist(100.f, WINDOW_H - 100.f);
        enemies.push_back(std::make_unique<Slime>(xDist(rng), yDist(rng)));
        slimesSpawned++;
    }

    void spawnRunner() {
        std::uniform_real_distribution<float> xDist(100.f, WINDOW_W - 100.f);
        std::uniform_real_distribution<float> yDist(100.f, WINDOW_H - 100.f);
        enemies.push_back(std::make_unique<Runner>(xDist(rng), yDist(rng)));
        runnersSpawned++;
    }

    void spawnTank() {
        std::uniform_real_distribution<float> xDist(100.f, WINDOW_W - 100.f);
        std::uniform_real_distribution<float> yDist(100.f, WINDOW_H - 100.f);
        enemies.push_back(std::make_unique<Tank>(xDist(rng), yDist(rng)));
        tanksSpawned++;
    }

    int countAliveSlimes() {
        int count = 0;
        for (auto& e : enemies) {
            if (e->alive && dynamic_cast<Slime*>(e.get())) count++;
        }
        return count;
    }

    int countAliveRunners() {
        int count = 0;
        for (auto& e : enemies) {
            if (e->alive && dynamic_cast<Runner*>(e.get())) count++;
        }
        return count;
    }

    void handleSpawning(float dt) {
        gameTime += dt;

        if (slimesSpawned < 5) {
            if (countAliveSlimes() < 2) {
                spawnSlime();
            }
        }

        if (runnersSpawned < 3) {
            if (gameTime - lastRunnerSpawnTime >= 15.f) {
                spawnRunner();
                lastRunnerSpawnTime = gameTime;
            }
        }

        if (tanksSpawned < 2) {
            if (gameTime - lastTankSpawnTime >= 30.f) {
                spawnTank();
                lastTankSpawnTime = gameTime;
            }
        }

        if (!healItem.active && gameTime - lastHealSpawnTime >= healSpawnInterval) {
            std::uniform_real_distribution<float> xDist(WALL_THICKNESS + 20.f, WINDOW_W - WALL_THICKNESS - 20.f);
            std::uniform_real_distribution<float> yDist(WALL_THICKNESS + 20.f, WINDOW_H - WALL_THICKNESS - 20.f);
            healItem.spawn(xDist(rng), yDist(rng));
            lastHealSpawnTime = gameTime;
        }

        if (!damageItem.active && gameTime - lastDamageSpawnTime >= damageSpawnInterval) {
            std::uniform_real_distribution<float> xDist(WALL_THICKNESS + 20.f, WINDOW_W - WALL_THICKNESS - 20.f);
            std::uniform_real_distribution<float> yDist(WALL_THICKNESS + 20.f, WINDOW_H - WALL_THICKNESS - 20.f);
            damageItem.spawn(xDist(rng), yDist(rng));
            lastDamageSpawnTime = gameTime;
        }

        if (!freezeItem.active && gameTime - lastFreezeSpawnTime >= freezeSpawnInterval) {
            std::uniform_real_distribution<float> xDist(WALL_THICKNESS + 20.f, WINDOW_W - WALL_THICKNESS - 20.f);
            std::uniform_real_distribution<float> yDist(WALL_THICKNESS + 20.f, WINDOW_H - WALL_THICKNESS - 20.f);
            freezeItem.spawn(xDist(rng), yDist(rng));
            lastFreezeSpawnTime = gameTime;
        }
    }

    void handleEvents() {
        while (const std::optional event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>()) window.close();

            if (event->is<sf::Event::KeyPressed>() && event->getIf<sf::Event::KeyPressed>()->code == sf::Keyboard::Key::Escape) {
                if (currentState == GameState::Playing) {
                    currentState = GameState::Paused;
                    bgMusic.pause();
                }
                else if (currentState == GameState::Paused) {
                    currentState = GameState::Playing;
                    bgMusic.play();
                }
            }

            if (event->is<sf::Event::MouseButtonPressed>()) {
                auto* mouseEvent = event->getIf<sf::Event::MouseButtonPressed>();
                if (mouseEvent->button == sf::Mouse::Button::Left) {
                    sf::Vector2f mousePos(static_cast<float>(mouseEvent->position.x), static_cast<float>(mouseEvent->position.y));

                    if (currentState == GameState::Menu) {
                        if (menuStartSprite.has_value() && menuStartSprite->getGlobalBounds().contains(mousePos)) {
                            resetGame();
                        }
                        if (menuQuitSprite.has_value() && menuQuitSprite->getGlobalBounds().contains(mousePos)) {
                            window.close();
                        }
                    }

                    if (currentState == GameState::GameOver) {
                        if (gameOverResetSprite.has_value() && gameOverResetSprite->getGlobalBounds().contains(mousePos)) {
                            bgLossMusic.stop();
                            resetGame();
                        }
                        if (gameOverExitSprite.has_value() && gameOverExitSprite->getGlobalBounds().contains(mousePos)) {
                            currentState = GameState::Menu;
                            gameOver = false;
                            bgLossMusic.stop();
                            bgMusic.stop();
                            menuMusic.play();
                            enemies.clear();
                            projectiles.clear();
                        }
                    }

                    if (currentState == GameState::Victory) {
                        if (gameOverResetSprite.has_value() && gameOverResetSprite->getGlobalBounds().contains(mousePos)) {
                            resetGame();
                        }
                        if (gameOverExitSprite.has_value() && gameOverExitSprite->getGlobalBounds().contains(mousePos)) {
                            currentState = GameState::Menu;
                            victory = false;
                            bgMusic.stop();
                            bgWinMusic.stop();
                            menuMusic.play();
                            enemies.clear();
                            projectiles.clear();
                        }
                    }

                    if (currentState == GameState::Paused) {
                        if (pauseResumeSprite.has_value() && pauseResumeSprite->getGlobalBounds().contains(mousePos)) {
                            currentState = GameState::Playing;
                            bgMusic.play();
                        }
                        if (pauseQuitSprite.has_value() && pauseQuitSprite->getGlobalBounds().contains(mousePos)) {
                            currentState = GameState::Menu;
                            bgMusic.stop();
                            menuMusic.play();
                            enemies.clear();
                            projectiles.clear();
                        }
                    }
                }
            }

            if (currentState != GameState::Menu && currentState != GameState::Paused) {
                if (event->is<sf::Event::KeyPressed>() && event->getIf<sf::Event::KeyPressed>()->code == sf::Keyboard::Key::R) {
                    bgLossMusic.stop();
                    resetGame();
                }
            }
        }
    }

    void resetGame() {
        currentState = GameState::Playing;
        player->pos = sf::Vector2f(WINDOW_W / 2.f, WINDOW_H / 2.f);
        player->hp = player->maxHp;
        player->invulnerabilityTimer = 0;
        player->shootCooldown = 0;
        player->damageMultiplier = 1.f;
        player->doubleDamageTimer = 0.f;
        player->freezeTimer = 0.f;
        gameOver = false;
        victory = false;
        gatesOpen = false;
        projectiles.clear();

        leftGate.setFillColor(sf::Color(100, 100, 100));
        rightGate.setFillColor(sf::Color(100, 100, 100));

        gameTime = 0.f;
        slimesSpawned = 0;
        runnersSpawned = 0;
        tanksSpawned = 0;
        lastRunnerSpawnTime = 0.f;
        lastTankSpawnTime = 0.f;

        healItem.active = false;
        lastHealSpawnTime = 0.f;

        damageItem.active = false;
        lastDamageSpawnTime = 0.f;

        freezeItem.active = false;
        lastFreezeSpawnTime = 0.f;

        enemies.clear();

        spawnWalls();
        spawnSlime();
        spawnSlime();

        menuMusic.stop();
        bgLossMusic.stop();
        bgWinMusic.stop();
        bgMusic.play();
    }

    void resolveEnemyCollisions() {
        for (size_t i = 0; i < enemies.size(); ++i) {
            if (!enemies[i]->alive) continue;
            for (size_t j = i + 1; j < enemies.size(); ++j) {
                if (!enemies[j]->alive) continue;

                Entity* e1 = enemies[i].get();
                Entity* e2 = enemies[j].get();

                sf::Vector2f delta = e2->pos - e1->pos;
                float distSq = delta.x * delta.x + delta.y * delta.y;
                float minDist = e1->radius + e2->radius;

                if (distSq < minDist * minDist && distSq > 0.0001f) {
                    float dist = std::sqrt(distSq);
                    sf::Vector2f normal = delta / dist;
                    float overlap = minDist - dist;
                    sf::Vector2f pushVec = normal * (overlap * 0.5f);

                    e1->pos -= pushVec;
                    e2->pos += pushVec;

                    e1->shape.setPosition(e1->pos);
                    e2->shape.setPosition(e2->pos);
                }
            }
        }
    }

    void resolveWallCollisions(Entity* entity) {
        float radius = entity->radius;
        sf::Vector2f pos = entity->pos;

        for (auto& w : walls) {
            sf::Vector2f closest;
            closest.x = std::max(w.rect.position.x, std::min(pos.x, w.rect.position.x + w.rect.size.x));
            closest.y = std::max(w.rect.position.y, std::min(pos.y, w.rect.position.y + w.rect.size.y));

            float dx = pos.x - closest.x;
            float dy = pos.y - closest.y;
            float distSq = dx * dx + dy * dy;

            if (distSq < radius * radius && distSq > 0.0001f) {
                float dist = std::sqrt(distSq);
                sf::Vector2f normal(dx / dist, dy / dist);
                float overlap = radius - dist;

                entity->pos += normal * overlap;
                pos = entity->pos;
            }
        }
        entity->shape.setPosition(entity->pos);
    }

    Entity* getNearestEnemy() {
        Entity* nearest = nullptr;
        float minDistSq = 9999999.f;

        for (auto& e : enemies) {
            if (!e->alive) continue;
            float dx = e->pos.x - player->pos.x;
            float dy = e->pos.y - player->pos.y;
            float distSq = dx * dx + dy * dy;

            if (distSq < minDistSq) {
                minDistSq = distSq;
                nearest = e.get();
            }
        }
        return nearest;
    }

    void update(float dt) {
        if (currentState == GameState::Menu || currentState == GameState::Paused) return;
        if (gameOver || victory) return;

        handleSpawning(dt);

        player->update(dt, player->pos);

        bool atLeftGate = (player->pos.y > leftGate.getPosition().y - player->radius) && (player->pos.y < leftGate.getPosition().y + leftGate.getSize().y + player->radius);
        bool atRightGate = (player->pos.y > rightGate.getPosition().y - player->radius) && (player->pos.y < rightGate.getPosition().y + rightGate.getSize().y + player->radius);

        if (player->pos.x < WALL_THICKNESS + player->radius) {
            if (!gatesOpen || !atLeftGate) {
                player->pos.x = WALL_THICKNESS + player->radius;
            }
        }
        if (player->pos.x > WINDOW_W - WALL_THICKNESS - player->radius) {
            if (!gatesOpen || !atRightGate) {
                player->pos.x = WINDOW_W - WALL_THICKNESS - player->radius;
            }
        }
        if (player->pos.y < WALL_THICKNESS + player->radius) player->pos.y = WALL_THICKNESS + player->radius;
        if (player->pos.y > WINDOW_H - WALL_THICKNESS - player->radius) player->pos.y = WINDOW_H - WALL_THICKNESS - player->radius;

        resolveWallCollisions(player.get());

        if (healItem.active) {
            sf::Vector2f healPos = healItem.shape.getPosition();
            float dx = player->pos.x - healPos.x;
            float dy = player->pos.y - healPos.y;
            float dist = std::sqrt(dx * dx + dy * dy);

            if (dist < player->radius + 15.f) {
                player->hp += 25.f;
                if (player->hp > player->maxHp) player->hp = player->maxHp;
                healItem.active = false;
                if (bonusHealthSound.has_value()) bonusHealthSound->play();
            }
        }

        if (damageItem.active) {
            sf::Vector2f dmgPos = damageItem.shape.getPosition();
            float dx = player->pos.x - dmgPos.x;
            float dy = player->pos.y - dmgPos.y;
            float dist = std::sqrt(dx * dx + dy * dy);

            if (dist < player->radius + 15.f) {
                player->doubleDamageTimer = 10.f;
                player->damageMultiplier = 2.f;
                damageItem.active = false;
                if (bonusDamageSound.has_value()) bonusDamageSound->play();
            }
        }

        if (freezeItem.active) {
            sf::Vector2f freezePos = freezeItem.shape.getPosition();
            float dx = player->pos.x - freezePos.x;
            float dy = player->pos.y - freezePos.y;
            float dist = std::sqrt(dx * dx + dy * dy);

            if (dist < player->radius + 15.f) {
                player->freezeTimer = 10.f;
                freezeItem.active = false;
                if (bonusFreezeSound.has_value()) bonusFreezeSound->play();
            }
        }

        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Space) && player->shootCooldown <= 0.f) {
            Entity* target = getNearestEnemy();
            if (target != nullptr) {
                projectiles.emplace_back(player->pos, target->pos, player->baseDamage * player->damageMultiplier);
                player->shootCooldown = player->shootInterval;
            }
        }

        for (auto& p : projectiles) {
            if (!p.alive) continue;
            p.update(dt);

            if (p.pos.x < 0 || p.pos.x > WINDOW_W || p.pos.y < 0 || p.pos.y > WINDOW_H) {
                p.alive = false;
                continue;
            }

            for (auto& w : walls) {
                if (p.collidesWithWall(w.rect)) {
                    p.alive = false;
                    break;
                }
            }
            if (!p.alive) continue;

            for (auto& e : enemies) {
                if (!e->alive) continue;
                if (p.collidesWith(*e)) {
                    p.alive = false;
                    e->hp -= p.damage;

                    if (enemyDamageSound.has_value()) {
                        enemyDamageSound->play();
                    }

                    if (e->hp <= 0) {
                        e->alive = false;
                    }
                    break;
                }
            }
        }

        projectiles.erase(std::remove_if(projectiles.begin(), projectiles.end(),
            [](const Projectile& p) { return !p.alive; }), projectiles.end());

        for (auto& e : enemies) {
            if (!e->alive) continue;

            if (player->freezeTimer <= 0.f) {
                sf::Vector2f oldPos = e->pos;
                e->update(dt, player->pos);

                resolveWallCollisions(e.get());

                if (std::abs(e->pos.x - oldPos.x) < 1.f && std::abs(e->pos.y - oldPos.y) < 1.f) {
                    sf::Vector2f toPlayer = player->pos - e->pos;
                    float len = std::sqrt(toPlayer.x * toPlayer.x + toPlayer.y * toPlayer.y);
                    if (len > 0) {
                        sf::Vector2f perp(-toPlayer.y / len, toPlayer.x / len);
                        sf::Vector2f testPos1 = e->pos + perp * 50.f * dt;
                        sf::Vector2f testPos2 = e->pos - perp * 50.f * dt;

                        e->pos = testPos1;
                        resolveWallCollisions(e.get());
                        if (std::abs(e->pos.x - oldPos.x) < 1.f && std::abs(e->pos.y - oldPos.y) < 1.f) {
                            e->pos = testPos2;
                            resolveWallCollisions(e.get());
                        }
                    }
                }
            }

            if (e->collidesWith(*player) && player->invulnerabilityTimer <= 0) {
                if (damageSound.has_value()) {
                    damageSound->play();
                }
                
                if (dynamic_cast<Tank*>(e.get())) {
                    player->hp -= 50.f;
                    player->invulnerabilityTimer = 1.5f;
                }
                else if (dynamic_cast<Runner*>(e.get())) {
                    player->hp -= 25.f;
                    player->invulnerabilityTimer = 0.8f;
                }
                else {
                    player->hp -= 15.f;
                    player->invulnerabilityTimer = 0.5f;
                }
                if (player->hp <= 0) {
                    player->hp = 0;
                    if (!gameOver) {
                        gameOver = true;
                        currentState = GameState::GameOver;
                        bgMusic.stop();
                        bgLossMusic.play();
                        if (deathSound.has_value()) {
                            deathSound->play();
                        }
                    }
                }
            }
        }

        if (player->freezeTimer <= 0.f) {
            resolveEnemyCollisions();
        }

        bool allEnemiesDead = true;
        for (auto& e : enemies) {
            if (e->alive) { allEnemiesDead = false; break; }
        }

        if (allEnemiesDead && slimesSpawned == 5 && runnersSpawned == 3 && tanksSpawned == 2 && !gatesOpen) {
            gatesOpen = true;
            leftGate.setFillColor(sf::Color::Green);
            rightGate.setFillColor(sf::Color::Green);
        }

        if (gatesOpen) {
            if (player->shape.getGlobalBounds().findIntersection(leftGate.getGlobalBounds()) || player->shape.getGlobalBounds().findIntersection(rightGate.getGlobalBounds())) {
                victory = true;
                currentState = GameState::Victory;
                bgMusic.stop();
                bgWinMusic.play();
            }
        }
    }

    void draw() {
        window.clear();

        if (currentState == GameState::Menu) {
            if (bgSprite.has_value()) window.draw(*bgSprite);

            if (menuLogoSprite.has_value()) window.draw(*menuLogoSprite);
            if (menuStartSprite.has_value()) window.draw(*menuStartSprite);
            if (menuQuitSprite.has_value()) window.draw(*menuQuitSprite);

            window.display();
            return;
        }

        if (bgSprite.has_value()) {
            window.draw(*bgSprite);
        }
        else {
            window.clear(sf::Color(30, 30, 30));
        }

        sf::RectangleShape wall(sf::Vector2f(WINDOW_W, WALL_THICKNESS));
        wall.setFillColor(sf::Color(100, 100, 100));
        wall.setPosition(sf::Vector2f(0.f, 0.f)); window.draw(wall);
        wall.setPosition(sf::Vector2f(0.f, WINDOW_H - WALL_THICKNESS)); window.draw(wall);
        wall.setSize(sf::Vector2f(WALL_THICKNESS, WINDOW_H));
        wall.setPosition(sf::Vector2f(0.f, 0.f)); window.draw(wall);
        wall.setPosition(sf::Vector2f(WINDOW_W - WALL_THICKNESS, 0.f)); window.draw(wall);

        window.draw(leftGate);
        window.draw(rightGate);

        for (auto& w : walls) {
            window.draw(w.shape);
        }

        healItem.draw(window);
        damageItem.draw(window);
        freezeItem.draw(window);

        for (auto& p : projectiles) {
            if (p.alive) window.draw(p.shape);
        }

        for (auto& e : enemies) if (e->alive) e->draw(window);
        if (!gameOver && !victory) player->draw(window);

        if (hpBgSprite.has_value() && hpFillSprite.has_value()) {
            float hpPercent = player->hp / player->maxHp;
            if (hpPercent < 0.f) hpPercent = 0.f;

            sf::Vector2u fullSize = hpFillTexture.getSize();

            sf::IntRect cropRect;
            cropRect.position = sf::Vector2i(0, 0);
            cropRect.size = sf::Vector2i(static_cast<int>(fullSize.x * hpPercent), fullSize.y);

            hpFillSprite->setTextureRect(cropRect);

            window.draw(*hpBgSprite);
            window.draw(*hpFillSprite);
        }

        if (player->doubleDamageTimer > 0.f) {
            bool drawIcon = true;
            if (player->doubleDamageTimer <= 3.f) {
                int blinkPhase = static_cast<int>(player->doubleDamageTimer * 10);
                if (blinkPhase % 2 == 0) drawIcon = false;
            }

            if (drawIcon) {
                if (buffDamageSprite.has_value()) {
                    buffDamageSprite->setPosition(sf::Vector2f(8.f, 80.f));
                    window.draw(*buffDamageSprite);
                }
                else {
                    sf::RectangleShape fallback(sf::Vector2f(20.f, 20.f));
                    fallback.setPosition(sf::Vector2f(8.f, 80.f));
                    fallback.setFillColor(sf::Color::Cyan);
                    window.draw(fallback);
                }
            }
        }

        if (player->freezeTimer > 0.f) {
            bool drawIcon = true;
            if (player->freezeTimer <= 3.f) {
                int blinkPhase = static_cast<int>(player->freezeTimer * 10);
                if (blinkPhase % 2 == 0) drawIcon = false;
            }

            if (drawIcon) {
                if (buffFreezeSprite.has_value()) {
                    buffFreezeSprite->setPosition(sf::Vector2f(5.5f, 120.f));
                    window.draw(*buffFreezeSprite);
                }
                else {
                    sf::RectangleShape fallback(sf::Vector2f(20.f, 20.f));
                    fallback.setPosition(sf::Vector2f(5.5f, 120.f));
                    fallback.setFillColor(sf::Color::Yellow);
                    window.draw(fallback);
                }
            }
        }

        if (gameOver) {
            sf::RectangleShape overlay(sf::Vector2f(WINDOW_W, WINDOW_H));
            overlay.setFillColor(sf::Color(0, 0, 0, 180));
            window.draw(overlay);
            if (deathText.has_value()) {
                window.draw(*deathText);
            }
            if (gameOverResetSprite.has_value()) {
                window.draw(*gameOverResetSprite);
            }
            if (gameOverExitSprite.has_value()) {
                window.draw(*gameOverExitSprite);
            }
        }

        if (currentState == GameState::Paused) {
            sf::RectangleShape overlay(sf::Vector2f(WINDOW_W, WINDOW_H));
            overlay.setFillColor(sf::Color(0, 0, 0, 150));
            window.draw(overlay);
            if (pauseText.has_value()) {
                window.draw(*pauseText);
            }
            if (pauseResumeSprite.has_value()) {
                window.draw(*pauseResumeSprite);
            }
            if (pauseQuitSprite.has_value()) {
                window.draw(*pauseQuitSprite);
            }
        }

        if (victory) {
            sf::RectangleShape overlay(sf::Vector2f(WINDOW_W, WINDOW_H));
            overlay.setFillColor(sf::Color(0, 50, 0, 200));
            window.draw(overlay);

            if (victoryText.has_value()) {
                window.draw(*victoryText);
            }
            if (gameOverResetSprite.has_value()) {
                window.draw(*gameOverResetSprite);
            }
            if (gameOverExitSprite.has_value()) {
                window.draw(*gameOverExitSprite);
            }
        }

        window.display();
    }
};

int main() {
    Game game;
    game.run();
    return 0;
}