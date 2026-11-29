// Bubble Bump by Shirsha Mitra. C++17 / SFML 3.
// Bubble Bump - a five-body, unequal-mass elastic collision experiment.
// Build: C++17 + SFML 3 (Graphics, Window, System). No image/audio assets needed.
// One red bubble has mass 2; the four blue bubbles have mass 1.
// The renderer is independent of the fixed-timestep physics below.
#include <SFML/Graphics.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <limits>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace bubble {
constexpr float Width = 1280.f, Height = 820.f;
constexpr double Pi = 3.14159265358979323846;
constexpr double FixedStep = 1.0 / 240.0;
constexpr std::size_t Count = 5;

struct Vec {
    double x = 0, y = 0;
    Vec operator+(Vec b) const { return {x + b.x, y + b.y}; }
    Vec operator-(Vec b) const { return {x - b.x, y - b.y}; }
    Vec operator*(double s) const { return {x * s, y * s}; }
    Vec& operator+=(Vec b) { x += b.x; y += b.y; return *this; }
    Vec& operator-=(Vec b) { x -= b.x; y -= b.y; return *this; }
};
double dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y; }
double length(Vec a) { return std::sqrt(dot(a, a)); }
sf::Vector2f point(Vec v) { return {static_cast<float>(v.x), static_cast<float>(v.y)}; }

struct Body {
    Vec p, v;
    double mass = 1, radius = 44;
    std::deque<Vec> trail;
};
struct Bounds { double left = 60, top = 208, right = 888, bottom = 712; };
struct Impact { Vec p; double age = 0; bool heavy = false; };

double energy(const Body& b) { return 0.5 * b.mass * dot(b.v, b.v); }

// Resolve a contact along its unit normal. Tangential velocity is unchanged.
// J = -(1 + e) * dot(vB-vA,n) / (1/mA + 1/mB), with e=1 (elastic).
// This is the unequal-mass formula in vector form. Simply swapping velocities
// would be correct only for the normal components of TWO EQUAL MASSES.
bool resolvePair(Body& a, Body& b) {
    Vec delta = b.p - a.p;
    const double distance = length(delta), separation = a.radius + b.radius;
    if (distance > separation + 1e-8) return false;
    const Vec n = distance > 1e-10 ? delta * (1.0 / distance) : Vec{1, 0};
    const double invA = 1.0 / a.mass, invB = 1.0 / b.mass;
    const double overlap = separation - distance;
    if (overlap > 0) {
        // Move the lighter body farther. This removes overlap without
        // inventing velocity or changing kinetic energy.
        const Vec correction = n * ((overlap + 1e-7) / (invA + invB));
        a.p -= correction * invA;
        b.p += correction * invB;
    }
    const double approachingSpeed = dot(b.v - a.v, n);
    if (approachingSpeed >= 0) return false; // no repeated impulse while separating
    const double impulse = -2.0 * approachingSpeed / (invA + invB);
    a.v -= n * (impulse * invA);
    b.v += n * (impulse * invB);
    return true;
}

unsigned resolveWalls(Body& b, Bounds room = {}) {
    unsigned hits = 0;
    if (b.p.x < room.left + b.radius) {
        b.p.x = room.left + b.radius;
        if (b.v.x < 0) { b.v.x = -b.v.x; ++hits; }
    }
    if (b.p.x > room.right - b.radius) {
        b.p.x = room.right - b.radius;
        if (b.v.x > 0) { b.v.x = -b.v.x; ++hits; }
    }
    if (b.p.y < room.top + b.radius) {
        b.p.y = room.top + b.radius;
        if (b.v.y < 0) { b.v.y = -b.v.y; ++hits; }
    }
    if (b.p.y > room.bottom - b.radius) {
        b.p.y = room.bottom - b.radius;
        if (b.v.y > 0) { b.v.y = -b.v.y; ++hits; }
    }
    return hits;
}

struct Model {
    std::array<Body, Count> bodies;
    std::vector<Impact> impacts;
    std::mt19937 rng;
    std::uint64_t bubbleHits = 0, wallHits = 0, ticks = 0;
    double elapsed = 0, initialEnergy = 1;

    explicit Model(std::uint32_t seed = std::random_device{}()) : rng(seed) { reset(); }
    double totalEnergy() const {
        double sum = 0; for (const auto& b : bodies) sum += energy(b); return sum;
    }
    void reset() {
        bubbleHits = wallHits = ticks = 0; elapsed = 0; impacts.clear();
        std::uniform_real_distribution<double> x(112, 836), y(265, 654);
        std::uniform_real_distribution<double> heading(0, 2 * Pi), speed(100, 165);
        for (std::size_t i = 0; i < Count; ++i) {
            Body b; b.mass = i == 0 ? 2.0 : 1.0;
            bool valid = false;
            // Only test already-placed bodies: uninitialized future bodies
            // must never affect random placement.
            for (unsigned attempt = 0; attempt < 10000 && !valid; ++attempt) {
                b.p = {x(rng), y(rng)}; valid = true;
                for (std::size_t j = 0; j < i; ++j)
                    if (length(b.p - bodies[j].p) < b.radius + bodies[j].radius + 20)
                        valid = false;
            }
            if (!valid) throw std::runtime_error("Could not place five non-overlapping bubbles.");
            const double angle = heading(rng), magnitude = speed(rng);
            b.v = {std::cos(angle) * magnitude, std::sin(angle) * magnitude};
            b.trail.push_back(b.p); bodies[i] = b;
        }
        initialEnergy = totalEnergy();
    }
    void step(double dt = FixedStep) {
        elapsed += dt; ++ticks;
        for (auto& hit : impacts) hit.age += dt;
        impacts.erase(std::remove_if(impacts.begin(), impacts.end(),
                      [](const Impact& hit) { return hit.age > .65; }), impacts.end());
        for (auto& b : bodies) { b.p += b.v * dt; wallHits += resolveWalls(b); }
        // A few passes settle a rare simultaneous contact. Only approaching
        // bodies receive an impulse, so a separated pair cannot be counted twice.
        for (int pass = 0; pass < 4; ++pass) {
            for (std::size_t i = 0; i < Count; ++i) for (std::size_t j = i + 1; j < Count; ++j) {
                if (resolvePair(bodies[i], bodies[j])) {
                    ++bubbleHits;
                    if (impacts.size() < 32)
                        impacts.push_back({(bodies[i].p + bodies[j].p) * .5, 0, i == 0});
                }
            }
            for (auto& b : bodies) wallHits += resolveWalls(b);
        }
        if (ticks % 4 == 0) for (auto& b : bodies) {
            b.trail.push_back(b.p); if (b.trail.size() > 38) b.trail.pop_front();
        }
    }
};

enum class Scene { Menu, Running, Paused, Help };
struct Session {
    Scene scene = Scene::Menu, helpReturn = Scene::Menu;
    bool trails = true, focused = true, quit = false;
    int speedIndex = 1;
    const std::array<double, 5> speeds{.5, 1, 1.5, 2, 3};
    double speed() const { return speeds[static_cast<std::size_t>(speedIndex)]; }
    void act(const std::string& action, Model& model) {
        if (action == "toggle") {
            if (scene == Scene::Help) scene = helpReturn;
            else if (scene == Scene::Running) scene = Scene::Paused;
            else if (focused) scene = Scene::Running;
        } else if (action == "reset") model.reset();
        else if (action == "help") {
            if (scene == Scene::Help) scene = helpReturn;
            else { helpReturn = scene; scene = Scene::Help; }
        } else if (action == "faster") speedIndex = std::min(4, speedIndex + 1);
        else if (action == "slower") speedIndex = std::max(0, speedIndex - 1);
        else if (action == "trails") trails = !trails;
        else if (action == "menu") scene = Scene::Menu;
        else if (action == "escape") {
            if (scene == Scene::Help) scene = helpReturn;
            else if (scene == Scene::Running) scene = Scene::Paused;
            else if (scene == Scene::Paused) scene = Scene::Menu;
            else quit = true;
        }
    }
    void focus(bool gained) {
        focused = gained;
        if (!gained && scene == Scene::Running) scene = Scene::Paused;
        if (!gained && scene == Scene::Help && helpReturn == Scene::Running) helpReturn = Scene::Paused;
    }
};

using Color = sf::Color;
Color alpha(Color c, int a) { c.a = static_cast<std::uint8_t>(std::clamp(a, 0, 255)); return c; }
Color blend(Color a, Color b, float t) {
    t = std::clamp(t, 0.f, 1.f);
    auto channel = [t](std::uint8_t x, std::uint8_t y) { return static_cast<std::uint8_t>(x + (y - x) * t); };
    return {channel(a.r,b.r), channel(a.g,b.g), channel(a.b,b.b), channel(a.a,b.a)};
}
std::string fixed(double value, int decimals = 1) {
    std::ostringstream s; s << std::fixed << std::setprecision(decimals) << value; return s.str();
}
std::string timeLabel(double value) {
    const int seconds = static_cast<int>(value);
    std::ostringstream s; s << std::setfill('0') << std::setw(2) << seconds / 60 << ':' << std::setw(2) << seconds % 60;
    return s.str();
}

class Painter {
    sf::RenderTarget& target;
    sf::Font regular, bold;
    sf::Texture redSphere, blueSphere;
    struct Button { sf::FloatRect box; std::string action; };
    std::vector<Button> buttons;
    sf::Vector2f mouse{-100,-100};
    const Color bg{8,17,28}, panel{15,30,45}, edge{36,60,78};
    const Color white{234,246,255}, muted{139,164,183}, faint{91,120,143};
    const Color cyan{92,223,222}, blue{66,157,255}, red{255,101,130};

    bool loadFont(sf::Font& font, bool heavy) {
        const std::array<std::string, 5> paths = heavy ? std::array<std::string,5>{
            "C:/Windows/Fonts/segoeuib.ttf", "C:/Windows/Fonts/arialbd.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
            "/usr/share/fonts/truetype/liberation2/LiberationSans-Bold.ttf",
            "/System/Library/Fonts/Supplemental/Arial Bold.ttf"} : std::array<std::string,5>{
            "C:/Windows/Fonts/segoeui.ttf", "C:/Windows/Fonts/arial.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
            "/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf",
            "/System/Library/Fonts/Supplemental/Arial.ttf"};
        for (const auto& path : paths) if (std::filesystem::exists(path) && font.openFromFile(path)) return true;
        return false;
    }
    void rect(sf::Vector2f p, sf::Vector2f size, Color fill) {
        sf::RectangleShape shape(size); shape.setPosition(p); shape.setFillColor(fill); target.draw(shape);
    }
    void round(sf::Vector2f p, sf::Vector2f size, float radius, Color fill, float stroke = 0, Color border = Color::Transparent) {
        sf::ConvexShape shape(36);
        const std::array<sf::Vector2f,4> centers{sf::Vector2f{size.x-radius,radius}, {size.x-radius,size.y-radius},
                                                {radius,size.y-radius}, {radius,radius}};
        for (int corner = 0; corner < 4; ++corner) for (int k = 0; k < 9; ++k) {
            const double angle = (-90 + corner * 90 + k * 90.0 / 8) * Pi / 180;
            shape.setPoint(static_cast<std::size_t>(corner*9+k), p + centers[corner] +
                           sf::Vector2f{static_cast<float>(std::cos(angle)*radius),static_cast<float>(std::sin(angle)*radius)});
        }
        shape.setFillColor(fill); shape.setOutlineColor(border); shape.setOutlineThickness(stroke); target.draw(shape);
    }
    void circle(sf::Vector2f p, float radius, Color fill, float stroke=0, Color border=Color::Transparent) {
        sf::CircleShape shape(radius, 72); shape.setOrigin({radius,radius}); shape.setPosition(p);
        shape.setFillColor(fill); shape.setOutlineColor(border); shape.setOutlineThickness(stroke); target.draw(shape);
    }
    void ellipse(sf::Vector2f p, sf::Vector2f radius, Color color) {
        sf::CircleShape shape(1, 64); shape.setOrigin({1,1}); shape.setPosition(p); shape.setScale(radius);
        shape.setFillColor(color); target.draw(shape);
    }
    void line(sf::Vector2f a, sf::Vector2f b, float thickness, Color color) {
        const auto d = b-a; const float distance = std::sqrt(d.x*d.x+d.y*d.y);
        if (distance < .01f) return;
        sf::RectangleShape shape({distance,thickness}); shape.setOrigin({0,thickness*.5f}); shape.setPosition(a);
        shape.setRotation(sf::radians(std::atan2(d.y,d.x))); shape.setFillColor(color); target.draw(shape);
    }
    void text(const std::string& value, sf::Vector2f p, unsigned size, Color color, bool strong=false, bool centered=false) {
        sf::Text shape(strong?bold:regular,value,size); shape.setFillColor(color);
        const auto bounds = shape.getLocalBounds();
        shape.setOrigin(centered?bounds.position+bounds.size*.5f:bounds.position); shape.setPosition(p); target.draw(shape);
    }
    void label(const std::string& value, sf::Vector2f p, Color color) { text(value,p,11,color,true); }
    void key(const std::string& value, sf::Vector2f p, float width) {
        round(p,{width,26},6,Color(21,39,55),1,edge); text(value,p+sf::Vector2f{width*.5f,13},11,muted,true,true);
    }
    void pill(const std::string& value, sf::Vector2f p, float width, Color color) {
        round(p,{width,27},13,alpha(color,15),1,alpha(color,45));
        circle(p+sf::Vector2f{14,13.5f},3,color); text(value,p+sf::Vector2f{25,8},10,color,true);
    }
    void button(const std::string& caption, sf::FloatRect box, const std::string& action, bool primary=false) {
        const bool hover = box.contains(mouse);
        Color fill = primary ? cyan : Color(22,42,58);
        if (hover) fill = blend(fill,white,primary?.15f:.10f);
        round(box.position+sf::Vector2f{0,3},box.size,10,Color(5,13,23,100));
        round(box.position,box.size,10,fill,primary?0.f:1.f,hover?muted:edge);
        text(caption,box.position+box.size*.5f,14,primary?Color(9,35,43):white,true,true);
        buttons.push_back({box,action});
    }
    void makeSphere(sf::Texture& texture, Color base) {
        constexpr unsigned size = 192;
        sf::Image image({size,size}, Color::Transparent);
        for (unsigned y=0; y<size; ++y) for (unsigned x=0; x<size; ++x) {
            const double nx=(x+.5-size*.5)/(size*.5-2), ny=(y+.5-size*.5)/(size*.5-2);
            const double r2=nx*nx+ny*ny; if (r2>=1) continue;
            const double nz=std::sqrt(1-r2);
            const double diffuse=std::max(0.0,-.42*nx-.54*ny+.73*nz);
            const double highlight=std::pow(std::max(0.0,-.35*nx-.47*ny+.81*nz),52)*.95;
            const double rim=std::pow(1-nz,2.8)*.36;
            const float light=static_cast<float>(.24+.73*diffuse+rim);
            Color c{static_cast<std::uint8_t>(std::min(255.f,base.r*light)),
                    static_cast<std::uint8_t>(std::min(255.f,base.g*light)),
                    static_cast<std::uint8_t>(std::min(255.f,base.b*light))};
            c=blend(c,Color(245,253,255),static_cast<float>(highlight));
            // Subtle upper glass reflection and a cool Fresnel rim.
            c=blend(c,Color(181,226,255),static_cast<float>(rim*.45));
            c.a=static_cast<std::uint8_t>(std::clamp((1-std::sqrt(r2))*size*.5,0.0,1.0)*255);
            image.setPixel({x,y},c);
        }
        if(!texture.loadFromImage(image)) throw std::runtime_error("Cannot create procedural sphere texture.");
        texture.setSmooth(true);
    }
    void sphere(sf::Vector2f center, float radius, bool heavy, bool massLabel=true, bool glow=true) {
        Color color=heavy?red:blue;
        if(glow) for(int i=5;i>=1;--i) circle(center,radius+static_cast<float>(i)*5,alpha(color,3));
        ellipse(center+sf::Vector2f{5,radius*.85f},{radius*.86f,radius*.22f},Color(1,6,13,85));
        sf::Sprite sprite(heavy?redSphere:blueSphere); sprite.setOrigin({96,96}); sprite.setPosition(center);
        sprite.setScale({radius/94.f,radius/94.f}); target.draw(sprite);
        circle(center,radius,Color::Transparent,1.f,alpha(color,135));
        if(massLabel) {
            text(heavy?"2":"1",center+sf::Vector2f{0,-1},26,white,true,true);
            text("MASS",center+sf::Vector2f{0,20},8,alpha(white,160),true,true);
        }
    }
    void drawChamber(const Model& model, const Session& session) {
        round({40,162},{864,566},22,Color(10,23,37),1,edge);
        // The tank floor has a quiet engineering grid and a soft center glow.
        for(int i=9;i>=1;--i) ellipse({470,448},{static_cast<float>(i)*43,static_cast<float>(i)*26},Color(19,59,77,4));
        for(float x=80;x<890;x+=28) for(float y=224;y<711;y+=28) circle({x,y},.65f,Color(63,96,118,62));
        label("01 / COLLISION CHAMBER",{64,183},muted);
        label("5 BODIES",{792,183},faint);
        line({60,205},{888,205},1,edge);
        // An illuminated perimeter shows the exact reflecting bounds.
        round({60,208},{828,504},8,Color::Transparent,1,Color(35,67,86));
        line({76,209},{174,209},2,alpha(cyan,100));
        line({774,711},{872,711},2,alpha(cyan,75));
        for(int i=0;i<4;++i) {
            const float x=(i%2)?888.f:60.f, y=(i/2)?712.f:208.f;
            const float dx=(i%2)?-14.f:14.f, dy=(i/2)?-14.f:14.f;
            line({x,y},{x+dx,y},2,Color(77,120,146)); line({x,y},{x,y+dy},2,Color(77,120,146));
        }
        if(session.trails) for(std::size_t i=0;i<Count;++i) {
            const auto& trail=model.bodies[i].trail; const Color color=i==0?red:blue;
            for(std::size_t j=0;j<trail.size();++j) {
                const float t=static_cast<float>(j+1)/static_cast<float>(trail.size());
                circle(point(trail[j]),1.f+2.1f*t,alpha(color,static_cast<int>(7+52*t*t)));
            }
        }
        for(const auto& impact:model.impacts) {
            const float t=static_cast<float>(impact.age/.65);
            circle(point(impact.p),8+38*t,Color::Transparent,1,alpha(impact.heavy?red:cyan,static_cast<int>(100*(1-t))));
        }
        for(std::size_t i=0;i<Count;++i) sphere(point(model.bodies[i].p),44,i==0);
    }
    void sidebar(const Model& model, const Session& session) {
        round({928,162},{312,566},22,panel,1,edge);
        label("EXPERIMENT CONTROLS",{952,184},muted);
        line({952,211},{1216,211},1,edge);
        sphere({968,244},16,true,false,false);
        text("01  RED BUBBLE",{997,232},12,white,true);
        text("Mass 2  /  heavier body",{997,251},11,muted);
        sphere({968,290},16,false,false,false);
        text("04  BLUE BUBBLES",{997,278},12,white,true);
        text("Mass 1  /  each body",{997,297},11,muted);
        line({952,329},{1216,329},1,edge);
        label("COLLISIONS",{952,349},muted); label("SIM TIME",{1122,349},muted);
        text(std::to_string(model.bubbleHits+model.wallHits),{950,371},36,white,true);
        text(timeLabel(model.elapsed),{1119,378},24,white,true);
        text(std::to_string(model.bubbleHits)+" bubble / "+std::to_string(model.wallHits)+" wall",{952,419},11,faint);
        line({952,447},{1216,447},1,edge);
        label("KINETIC ENERGY",{952,467},muted);
        text(fixed(100*model.totalEnergy()/model.initialEnergy,2)+"%",{1126,463},19,cyan,true);
        round({952,496},{264,4},2,Color(7,20,31)); round({952,496},{264,4},2,alpha(cyan,180));
        text("Retained from initial  /  no friction",{952,512},11,faint);
        label("TIME SCALE",{952,547},muted);
        button("-",{{952,569},{44,38}},"slower");
        round({1004,569},{160,38},9,Color(8,24,37),1,edge);
        text(fixed(session.speed())+"x speed",{1084,588},14,white,true,true);
        button("+",{{1172,569},{44,38}},"faster");
        std::string action=session.scene==Scene::Menu?"Start experiment":session.scene==Scene::Running?"Pause experiment":"Resume experiment";
        if(session.scene==Scene::Help) action="Close help";
        button(action,{{952,624},{264,43}},"toggle",true);
        button("Reset",{{952,680},{126,31}},"reset");
        button("How it works",{{1090,680},{126,31}},"help");
    }
    void modalBase(sf::Vector2f p,sf::Vector2f size) {
        round({41,163},{862,564},21,Color(3,10,19,135));
        round(p+sf::Vector2f{0,10},size,20,Color(0,5,12,85));
        round(p,size,20,Color(15,33,49,250),1,Color(61,102,125));
        line(p+sf::Vector2f{24,1},p+sf::Vector2f{size.x-24,1},1,Color(97,170,189,75));
    }
    void menu() {
        modalBase({132,290},{680,310});
        pill("THE ELASTIC COLLECTION",{166,318},188,cyan);
        text("Make an impact.",{165,363},42,white,true);
        text("Five floating bodies. Two different masses.",{168,426},17,muted);
        text("Watch momentum move, one collision at a time.",{168,453},17,muted);
        button("Start experiment",{{168,506},{238,48}},"toggle",true);
        button("How it works",{{422,506},{178,48}},"help");
        text("ENTER to begin",{626,524},12,faint);
        text("ONE RED: MASS 2",{168,576},10,red,true);
        text("FOUR BLUE: MASS 1",{340,576},10,blue,true);
    }
    void paused() {
        modalBase({201,304},{542,264});
        pill("SIMULATION PAUSED",{238,336},171,cyan);
        text("A moment of stillness.",{236,384},31,white,true);
        text("Your experiment will continue exactly where it stopped.",{238,433},14,muted);
        button("Resume",{{238,485},{204,46}},"toggle",true);
        button("Main menu",{{458,485},{166,46}},"menu");
        text("SPACE",{651,503},11,faint,true);
    }
    void help() {
        modalBase({103,231},{738,445});
        label("A QUICK PHYSICS BRIEF",{137,262},cyan);
        text("Two masses. One elegant rule.",{135,289},32,white,true);
        line({137,341},{807,341},1,edge);
        const std::array<std::string,3> titles{"Five bubbles, always.","Perfectly elastic collisions.","Only the normal component changes."};
        const std::array<std::string,3> descriptions{
            "The red body has mass 2. Each of the four blue bodies has mass 1.",
            "Each pair preserves momentum and kinetic energy. Walls reflect velocity.",
            "The contact normal sets the impulse; tangential velocity stays unchanged."};
        for(int i=0;i<3;++i) {
            const float y=365.f+i*69;
            circle({151,y+13},13,Color(26,57,73)); text("0"+std::to_string(i+1),{151,y+13},10,cyan,true,true);
            text(titles[i],{178,y-1},16,white,true); text(descriptions[i],{178,y+25},12,muted);
        }
        line({137,580},{807,580},1,edge);
        text("SPACE  Pause / resume     R  Reset     T  Trails     +/-  Speed",{137,601},12,muted);
        button("Got it",{{649,624},{158,32}},"help",true);
        text("H or ESC to close",{137,635},12,faint);
    }
public:
    explicit Painter(sf::RenderTarget& output) : target(output) {
        if(!loadFont(regular,false) || !loadFont(bold,true))
            throw std::runtime_error("No supported system font found. Install Segoe UI, Arial, DejaVu Sans, or Liberation Sans.");
        makeSphere(redSphere,Color(255,84,115)); makeSphere(blueSphere,Color(40,145,252));
    }
    std::string hit(sf::Vector2f p) const {
        for(auto it=buttons.rbegin();it!=buttons.rend();++it) if(it->box.contains(p)) return it->action;
        return {};
    }
    void draw(const Model& model, const Session& session, sf::Vector2f cursor={-100,-100}) {
        mouse=cursor; buttons.clear(); target.clear(bg);
        // A restrained blue wash behind the header, built entirely from shapes.
        for(int i=8;i>=1;--i) ellipse({400,5},{i*80.f,i*29.f},Color(26,66,92,3));
        round({40,31},{29,29},8,Color(16,49,65),1,Color(50,101,119));
        circle({50,42},4.2f,red); circle({59,50},4.2f,blue);
        label("KINETIC / PLAY LAB",{81,40},muted);
        label("INTERACTIVE PHYSICS",{1093,40},faint);
        text("Bubble Bump",{38,77},43,white,true);
        text("A small world of momentum, mass and motion.",{42,132},15,muted);
        const std::string status=session.scene==Scene::Running?"LIVE SIMULATION":session.scene==Scene::Menu?"READY TO EXPLORE":session.scene==Scene::Help?"PHYSICS BRIEF":"SIMULATION PAUSED";
        pill(status,{1056,102},184,session.scene==Scene::Running?cyan:muted);
        drawChamber(model,session); sidebar(model,session);
        line({40,751},{1240,751},1,edge);
        key("SPACE",{40,772},58); text("Pause",{108,778},12,muted);
        key("R",{173,772},27); text("Reset",{210,778},12,muted);
        key("H",{274,772},27); text("Help",{311,778},12,muted);
        key("T",{372,772},27);
        text(session.trails?"Trails on":"Trails off",{409,778},12,session.trails?cyan:muted);
        // This footer label is also a mouse target for the trail preference.
        buttons.push_back({{{369,768},{122,36}},"trails"});
        text("Five bodies. One beautiful experiment.",{970,778},12,faint);
        if(session.scene==Scene::Menu) menu();
        if(session.scene==Scene::Paused) paused();
        if(session.scene==Scene::Help) help();
    }
};

void require(bool condition,const std::string& message) { if(!condition) throw std::runtime_error(message); }
bool close(double a,double b,double tolerance=1e-8) { return std::abs(a-b)<=tolerance; }
int selfTest() {
    try {
        Body a,b; a.p={0,0}; b.p={88,0}; a.mass=2; b.mass=1; a.v={100,12}; b.v={-50,12};
        const double initial=energy(a)+energy(b); const Vec momentum=a.v*a.mass+b.v*b.mass;
        require(resolvePair(a,b),"Head-on pair was not resolved.");
        require(close(a.v.x,0) && close(b.v.x,150),"Unequal-mass normal velocities are incorrect.");
        require(close(a.v.y,12) && close(b.v.y,12),"Collision changed tangential velocity.");
        require(close(energy(a)+energy(b),initial),"Pair collision lost kinetic energy.");
        require(length(a.v*a.mass+b.v*b.mass-momentum)<1e-8,"Pair collision changed momentum.");
        require(!resolvePair(a,b),"Separating pair received a second impulse.");

        a=Body{}; b=Body{}; a.p={0,0}; b.p={80,0}; a.mass=2; a.v={-1,0}; b.v={1,0};
        const double oldA=a.p.x,oldB=b.p.x;
        require(!resolvePair(a,b),"Separating overlap received an impulse.");
        require(length(b.p-a.p)>=88,"Overlap was not corrected.");
        require(close(b.p.x-oldB,2*(oldA-a.p.x),1e-6),"Overlap correction ignored inverse mass.");
        a.p=b.p={250,300}; a.v={1,0}; b.v={-1,0};
        resolvePair(a,b); require(std::isfinite(a.p.x) && std::isfinite(b.v.x),"Coincident bodies generated NaN.");

        a=Body{}; a.p={0,800}; a.v={-90,70};
        require(resolveWalls(a)==2 && close(a.v.x,90) && close(a.v.y,-70),"Wall reflection failed.");
        require(close(a.p.x,104) && close(a.p.y,668),"Wall clamping failed.");

        Model model(8675309); const double startEnergy=model.totalEnergy();
        for(std::size_t i=0;i<Count;++i) {
            require(model.bodies[i].mass==(i==0?2:1),"Initial masses are incorrect.");
            for(std::size_t j=i+1;j<Count;++j)
                require(length(model.bodies[i].p-model.bodies[j].p)>=88,"Initial bubbles overlap.");
        }
        for(int i=0;i<24000;++i) model.step();
        require(model.bubbleHits>25 && model.wallHits>25,"Long simulation did not exercise collisions.");
        require(std::abs(model.totalEnergy()/startEnergy-1)<1e-10,"Long simulation energy drifted.");
        for(const auto& body:model.bodies) {
            require(std::isfinite(body.p.x) && std::isfinite(body.p.y) && std::isfinite(body.v.x) && std::isfinite(body.v.y),"Long simulation became non-finite.");
            require(body.p.x>=104-1e-6 && body.p.x<=844+1e-6 && body.p.y>=252-1e-6 && body.p.y<=668+1e-6,"A bubble escaped its chamber.");
        }
        Session session; session.act("toggle",model); require(session.scene==Scene::Running,"Start control failed.");
        session.act("help",model); session.focus(false); session.focus(true); session.act("help",model);
        require(session.scene==Scene::Paused,"Focus loss did not preserve a safe pause through help.");
        session.act("reset",model); require(model.bubbleHits==0 && close(model.elapsed,0),"Reset failed.");
        std::cout<<"PASS: unequal-mass impulse, tangent, momentum, energy, separation, coincidence, walls, random placement, 100-second stability and controls.\n";
        return 0;
    } catch(const std::exception& e) { std::cerr<<"SELF-TEST FAILED: "<<e.what()<<'\n'; return 1; }
}

void letterbox(sf::RenderWindow& window) {
    const auto size=window.getSize();
    if(size.x==0 || size.y==0) return;
    sf::View view(sf::FloatRect({0,0},{Width,Height}));
    const float ratio=static_cast<float>(size.x)/static_cast<float>(size.y), design=Width/Height;
    if(ratio>design) { const float w=design/ratio; view.setViewport({{(1-w)*.5f,0},{w,1}}); }
    else { const float h=ratio/design; view.setViewport({{0,(1-h)*.5f},{1,h}}); }
    window.setView(view);
}
std::string actionForKey(sf::Keyboard::Key key) {
    using Key=sf::Keyboard::Key;
    if(key==Key::Enter || key==Key::Space || key==Key::P) return "toggle";
    if(key==Key::R) return "reset";
    if(key==Key::H) return "help";
    if(key==Key::T) return "trails";
    if(key==Key::Add || key==Key::Equal) return "faster";
    if(key==Key::Subtract || key==Key::Hyphen) return "slower";
    if(key==Key::Escape) return "escape";
    return {};
}
int run(int argc,char** argv) {
    if(argc>1 && std::string(argv[1])=="--self-test") return selfTest();
    if(argc>1 && std::string(argv[1])=="--screenshot") {
        if(argc<3) throw std::runtime_error("Usage: BubbleBump --screenshot <file.png> [menu|game|pause|help]");
        const std::string scene=argc>3?argv[3]:"game";
        require(scene=="menu" || scene=="game" || scene=="pause" || scene=="help","Unknown screenshot scene.");
        Model model(42); Session session;
        if(scene!="menu") { for(int i=0;i<720;++i) model.step(); session.scene=Scene::Running; }
        if(scene=="pause") session.scene=Scene::Paused;
        if(scene=="help") { session.scene=Scene::Help; session.helpReturn=Scene::Paused; }
        sf::RenderTexture image({static_cast<unsigned>(Width),static_cast<unsigned>(Height)});
        Painter painter(image); painter.draw(model,session); image.display();
        require(image.getTexture().copyToImage().saveToFile(argv[2]),"Could not save screenshot.");
        std::cout<<"Saved "<<argv[2]<<'\n'; return 0;
    }
    int smokeFrames=0;
    if(argc>1) {
        if(std::string(argv[1])=="--smoke-test" && argc>2) {
            smokeFrames=std::stoi(argv[2]); require(smokeFrames>0,"Smoke-test frame count must be positive.");
        } else throw std::runtime_error("Options: --self-test | --screenshot <file.png> [menu|game|pause|help] | --smoke-test <frames>");
    }
    sf::RenderWindow window(sf::VideoMode({static_cast<unsigned>(Width),static_cast<unsigned>(Height)}),"Bubble Bump | Kinetic Play Lab");
    window.setVerticalSyncEnabled(true); window.setKeyRepeatEnabled(false); letterbox(window);
    Model model; Session session; Painter painter(window);
    if(smokeFrames) session.scene=Scene::Running;
    sf::Clock timer; double accumulator=0; int frames=0;
    painter.draw(model,session); window.display();
    while(window.isOpen() && !session.quit) {
        const double frame=std::min(.1,static_cast<double>(timer.restart().asSeconds()));
        while(const auto event=window.pollEvent()) {
            if(event->is<sf::Event::Closed>()) window.close();
            else if(event->is<sf::Event::Resized>()) letterbox(window);
            else if(event->is<sf::Event::FocusLost>()) session.focus(false);
            else if(event->is<sf::Event::FocusGained>()) session.focus(true);
            else if(const auto* key=event->getIf<sf::Event::KeyPressed>()) session.act(actionForKey(key->code),model);
            else if(const auto* click=event->getIf<sf::Event::MouseButtonPressed>())
                if(click->button==sf::Mouse::Button::Left) session.act(painter.hit(window.mapPixelToCoords(click->position)),model);
        }
        if(!window.isOpen() || session.quit) break;
        if(session.scene==Scene::Running && session.focused) {
            accumulator+=frame*session.speed();
            while(accumulator>=FixedStep) { model.step(); accumulator-=FixedStep; }
        } else accumulator=0;
        painter.draw(model,session,window.mapPixelToCoords(sf::Mouse::getPosition(window)));
        window.display();
        if(smokeFrames && ++frames>=smokeFrames) window.close();
    }
    return 0;
}
} // namespace bubble

int main(int argc,char** argv) {
    try { return bubble::run(argc,argv); }
    catch(const std::exception& error) { std::cerr<<"Bubble Bump: "<<error.what()<<'\n'; return 1; }
}
