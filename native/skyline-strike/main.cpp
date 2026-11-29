// Skyline Strike by Shirsha Mitra. C++17 / SFML 3.
// SKYLINE STRIKE - Aircraft War
// One self-contained C++17 source file. Requires SFML 3 Graphics, Window, System.
// Procedural artwork: no downloaded images, fonts, sounds, or local headers.
// Controls: WASD/arrows move; automatic fire; Space missile; P pause; H help.
// Study notes: Game owns the simulation, Painter draws it, App handles the UI.
// The same collision and weapon code supports both flight orientations.
#include <SFML/Graphics.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace sky {
constexpr float W=1280.f, H=800.f, PI=3.14159265358979323846f;
struct V {
    float x=0,y=0;
    V operator+(V b)const{return{x+b.x,y+b.y};}
    V operator-(V b)const{return{x-b.x,y-b.y};}
    V operator*(float s)const{return{x*s,y*s};}
    V operator/(float s)const{return{x/s,y/s};}
    V& operator+=(V b){x+=b.x;y+=b.y;return *this;}
};
float length(V a){return std::sqrt(a.x*a.x+a.y*a.y);}
V unit(V a){float n=length(a);return n>0.0001f?a/n:V{0,1};}
float dot(V a,V b){return a.x*b.x+a.y*b.y;}
float distance(V a,V b){return length(a-b);}
V rotate(V a,float angle){float c=std::cos(angle),s=std::sin(angle);return{a.x*c-a.y*s,a.x*s+a.y*c};}
float segmentDistance(V p,V a,V b){V ab=b-a;float d=dot(ab,ab);return distance(p,a+ab*(d>0?std::clamp(dot(p-a,ab)/d,0.f,1.f):0.f));}
sf::Vector2f sfv(V p){return{p.x,p.y};}
sf::Color alpha(sf::Color c,int a){c.a=static_cast<std::uint8_t>(std::clamp(a,0,255));return c;}
const sf::Color ink(8,17,32), panel(13,28,46), cyan(101,229,239), white(231,244,249), muted(134,164,182), amber(255,194,103), red(255,105,112);
std::string pad(int n,int digits=6){std::ostringstream o;o<<std::setw(digits)<<std::setfill('0')<<n;return o.str();}
enum class Weapon {Pulse, Twin, Spread, Plasma};
const char* weaponName(Weapon w){switch(w){case Weapon::Twin:return "TWIN CANNON";case Weapon::Spread:return "TRIPLE SPREAD";case Weapon::Plasma:return "PLASMA LANCE";default:return "PULSE CANNON";}}
struct Bullet {V p,prev,v;float radius=4,damage=3;bool enemy=false,live=true;int type=0;};
struct Enemy {V p;float age=0,fire=1,hp=9;int type=0;bool live=true;};
struct Pickup {V p;int type=0;float age=0;bool live=true;};
struct Particle {V p,v;float life,total,size;int type;};
struct Missile {V p,v;float life=4;bool live=true;};
struct Input {V move;bool missile=false;};

class Game {
public:
    bool horizontal=false,won=false,lost=false,bossSpawned=false,bossAlive=false;
    V player{640,650},boss{640,225};
    float time=0,health=100,hurt=0,shotClock=0,spawnClock=.7f,pickupClock=4.f;
    float weaponTime=0,bossHealth=260,bossClock=0,bossShot=1,bossLaser=6,laserTime=0,laserLane=0,missileCooldown=0,flash=0;
    int score=0,kills=0,missiles=3,shots=0,hits=0,wave=1,pickupIndex=0;
    Weapon weapon=Weapon::Pulse;
    std::vector<Bullet> bullets;
    std::vector<Enemy> enemies;
    std::vector<Pickup> pickups;
    std::vector<Particle> particles;
    std::vector<Missile> rockets;
    std::string notice="WAVE 01  /  INTERCEPT THE PATROL";
    float noticeTime=3.2f;
    std::mt19937 rng{7137};

    void reset(bool side){*this=Game();horizontal=side;player=side?V{180,410}:V{640,652};boss=side?V{1040,420}:V{640,220};}
    float random(float a,float b){return std::uniform_real_distribution<float>(a,b)(rng);}
    V forward()const{return horizontal?V{1,0}:V{0,-1};}
    V side()const{return horizontal?V{0,1}:V{1,0};}
    bool outside(V p,float margin=90)const{return p.x< -margin||p.x>W+margin||p.y< -margin||p.y>H+margin;}
    void message(const std::string& s){notice=s;noticeTime=2.6f;}

    void burst(V p,int n,int type,float force=1){
        n=std::min(n,static_cast<int>(1000-particles.size()));
        for(int i=0;i<n;++i){float a=random(0,PI*2),speed=random(40,210)*force,life=random(.3f,.85f);particles.push_back({p,{std::cos(a)*speed,std::sin(a)*speed},life,life,random(2,5),type});}
        if(type==1&&particles.size()<1000)particles.push_back({p,{0,0},.55f,.55f,10,3});
    }
    void fireBullet(V p,V velocity,float damage,bool hostile,int type=0){
        if(bullets.size()<450)bullets.push_back({p,p,velocity,type==2?7.f:(hostile?5.f:3.f),damage,hostile,true,type});
    }
    void firePlayer(){
        V f=forward(),s=side();++shots;
        if(weapon==Weapon::Twin){for(float k:{-11.f,11.f})fireBullet(player+f*34+s*k,f*780,3,false);}
        else if(weapon==Weapon::Spread){for(float a:{-.18f,0.f,.18f})fireBullet(player+f*34,rotate(f,a)*720,2.5f,false,1);}
        else if(weapon==Weapon::Plasma)fireBullet(player+f*36,f*850,7,false,2);
        else fireBullet(player+f*34,f*760,3,false);
    }
    void damagePlayer(float damage){
        // Invulnerability gives time to leave a bullet pattern after taking a hit.
        if(hurt>0||won||lost)return;
        health=std::clamp(health-damage,0.f,100.f);hurt=1.05f;flash=.18f;burst(player,20,2);
        if(health<=0){lost=true;burst(player,70,1);message("AIRCRAFT LOST");}
    }
    void hitEnemy(Enemy& e,float damage){
        if(!e.live)return;
        e.hp-=damage;
        if(e.hp<=0){e.live=false;++kills;score+=e.type==1?220:120;burst(e.p,26,1);
            if(random(0,1)<.11f&&pickups.size()<6)pickups.push_back({e.p,static_cast<int>(random(0,5.99f)),0,true});
        }else burst(e.p,4,0,.4f);
    }
    void hitBoss(float damage){
        if(!bossAlive)return;
        bossHealth=std::max(0.f,bossHealth-damage);
        if(bossHealth<=0){bossAlive=false;won=true;score+=2500+static_cast<int>(health)*15;enemies.clear();
            for(auto& b:bullets)if(b.enemy)b.live=false;
            burst(boss,100,1,1.5f);message("SECTOR SECURED");
        }
    }
    void collect(Pickup& p){
        if(!p.live)return;
        p.live=false;score+=75;burst(p.p,22,0,.7f);
        switch(p.type){
            case 0:weapon=Weapon::Twin;weaponTime=14;message("TWIN CANNON ONLINE  /  14 SEC");break;
            case 1:weapon=Weapon::Spread;weaponTime=14;message("TRIPLE SPREAD ONLINE  /  14 SEC");break;
            case 2:weapon=Weapon::Plasma;weaponTime=14;message("PLASMA LANCE ONLINE  /  14 SEC");break;
            case 3:health=std::min(100.f,health+30);message("REPAIR MODULE  /  +30 HULL");break;
            case 4:missiles=std::min(9,missiles+2);message("MISSILES REARMED  /  +2");break;
            default:health=std::min(100.f,health+20);missiles=std::min(9,missiles+1);message("SUPPLY CACHE  /  HULL + MISSILE");break;
        }
    }
    void launchMissile(){
        if(missileCooldown>0)return;
        if(missiles<=0){message("MISSILE BAY EMPTY  /  COLLECT AMBER SUPPLIES");missileCooldown=.5f;return;}
        --missiles;missileCooldown=.45f;rockets.push_back({player+forward()*35,forward()*500,4,true});
    }
    void detonate(V p){
        burst(p,65,1,1.3f);flash=.07f;
        for(auto& e:enemies)if(e.live&&distance(e.p,p)<170)hitEnemy(e,70);
        if(bossAlive&&distance(boss,p)<210)hitBoss(68);
        for(auto& b:bullets)if(b.enemy&&distance(b.p,p)<190)b.live=false;
    }
    void spawnEnemy(){
        if(enemies.size()>=14)return;
        V p=horizontal?V{1330,random(190,668)}:V{random(80,1200),90};
        int heavy=wave>=2&&random(0,1)<.28f;
        enemies.push_back({p,random(0,3),random(.8f,1.7f),heavy?18.f:9.f,heavy,true});
    }
    void collisions(){
        // Swept segment/circle tests keep fast bullets from tunnelling through a target.
        for(auto& b:bullets){
            if(!b.live)continue;
            if(b.enemy){if(segmentDistance(player,b.prev,b.p)<17+b.radius){b.live=false;damagePlayer(14);}}
            else{
                for(auto& e:enemies)if(e.live&&segmentDistance(e.p,b.prev,b.p)<(e.type?30.f:24.f)+b.radius){hitEnemy(e,b.damage);b.live=false;++hits;break;}
                if(b.live&&bossAlive&&segmentDistance(boss,b.prev,b.p)<78+b.radius){hitBoss(b.damage);b.live=false;++hits;burst(b.p,3,0,.4f);}
            }
        }
        for(auto& e:enemies)if(e.live&&distance(e.p,player)<(e.type?43.f:37.f)){damagePlayer(24);hitEnemy(e,100);}
        if(bossAlive&&distance(boss,player)<98)damagePlayer(25);
        for(auto& p:pickups)if(p.live&&distance(p.p,player)<37)collect(p);
        if(bossAlive&&laserTime>0&&laserTime<.48f){float lane=horizontal?player.y:player.x;if(std::abs(lane-laserLane)<28)damagePlayer(24);}
    }
    void cleanup(){
        bullets.erase(std::remove_if(bullets.begin(),bullets.end(),[&](const Bullet& b){return !b.live||outside(b.p);}),bullets.end());
        enemies.erase(std::remove_if(enemies.begin(),enemies.end(),[&](const Enemy& e){return !e.live||outside(e.p,130);}),enemies.end());
        pickups.erase(std::remove_if(pickups.begin(),pickups.end(),[&](const Pickup& p){return !p.live||p.age>12||outside(p.p);}),pickups.end());
        particles.erase(std::remove_if(particles.begin(),particles.end(),[](const Particle& p){return p.life<=0;}),particles.end());
        rockets.erase(std::remove_if(rockets.begin(),rockets.end(),[&](const Missile& m){return !m.live||m.life<=0||outside(m.p,160);}),rockets.end());
    }
    void step(float dt,const Input& input){
        for(auto& p:particles){p.life-=dt;p.p+=p.v*dt;p.v=p.v*std::max(0.f,1-dt*1.6f);}
        if(won||lost){cleanup();return;}
        time+=dt;hurt=std::max(0.f,hurt-dt);flash=std::max(0.f,flash-dt);noticeTime=std::max(0.f,noticeTime-dt);missileCooldown=std::max(0.f,missileCooldown-dt);
        if(weaponTime>0){weaponTime=std::max(0.f,weaponTime-dt);if(weaponTime==0)weapon=Weapon::Pulse;}
        V move=input.move;if(length(move)>1)move=unit(move);player+=move*(325*dt);
        player.x=std::clamp(player.x,42.f,1238.f);player.y=std::clamp(player.y,163.f,704.f);
        if(input.missile)launchMissile();
        shotClock-=dt;if(shotClock<=0){firePlayer();shotClock+=weapon==Weapon::Plasma?.18f:.14f;}
        if(time>=18&&wave==1){wave=2;message("WAVE 02  /  HEAVY SQUADRON INBOUND");}
        if(time>=36&&!bossSpawned){wave=3;bossSpawned=bossAlive=true;bossHealth=260;bossClock=0;message("WAVE 03  /  DREADNOUGHT APPROACHING");}
        spawnClock-=dt;
        if(spawnClock<=0&&!bossSpawned){spawnEnemy();spawnClock=wave==1?1.12f:.82f;}
        pickupClock-=dt;
        if(pickupClock<=0&&pickups.size()<6){
            // Supplies follow the player's current lane and can be intercepted.
            V p=horizontal?V{1175,std::clamp(player.y,205.f,655.f)}:V{std::clamp(player.x,100.f,1180.f),145};
            static constexpr int sequence[]={0,4,1,3,2,4,3,1};pickups.push_back({p,sequence[pickupIndex++%8],0,true});pickupClock=7.3f;
        }
        for(auto& e:enemies){
            e.age+=dt;e.p+=forward()*(-(e.type?76.f:108.f)*dt);e.p+=side()*(std::cos(e.age*2.1f)*30.f*dt);e.fire-=dt;
            if(e.fire<=0&&e.live){V aim=unit(player-e.p);fireBullet(e.p+forward()*-20,aim*(e.type?215.f:185.f),14,true);
                if(e.type==1){fireBullet(e.p,rotate(aim,.16f)*200,14,true);fireBullet(e.p,rotate(aim,-.16f)*200,14,true);}e.fire=e.type?2.1f:2.65f;}
        }
        if(bossAlive){
            bossClock+=dt;V centre=horizontal?V{1050,420}:V{640,235};boss=centre+side()*(std::sin(bossClock*.65f)*(horizontal?155.f:290.f));
            bossShot-=dt;bossLaser-=dt;laserTime=std::max(0.f,laserTime-dt);
            if(bossShot<=0){V aim=unit(player-boss);for(int i=-2;i<=2;++i)fireBullet(boss-forward()*50,rotate(aim,i*.16f)*205,14,true,1);bossShot=1.4f;}
            if(bossLaser<=0){laserLane=horizontal?player.y:player.x;laserTime=1.7f;bossLaser=7.5f;message("ORBITAL LANCE  /  EVADE THE MARKED LANE");}
        }
        for(auto& b:bullets){b.prev=b.p;b.p+=b.v*dt;}
        for(auto& p:pickups){p.age+=dt;p.p+=forward()*(-78*dt);}
        for(auto& m:rockets){
            V target=m.p+forward()*500;float nearest=1e9f;
            if(bossAlive){target=boss;nearest=distance(m.p,boss);}
            for(const auto& e:enemies)if(e.live&&distance(m.p,e.p)<nearest){nearest=distance(m.p,e.p);target=e.p;}
            m.v=unit(m.v*.85f+unit(target-m.p)*85)*560;m.p+=m.v*dt;m.life-=dt;
            if(particles.size()<950)particles.push_back({m.p,{random(-12,12),random(-12,12)},.24f,.24f,random(3,6),1});
            if(nearest<45||m.life<=0){m.live=false;detonate(m.p);}
        }
        collisions();cleanup();
    }
};

enum class Scene{Menu,Playing,Paused,Help,Win,Lose};
struct Button {sf::FloatRect rect;std::string action;};

class Painter {
    sf::RenderTarget& out;
    sf::Font font;
    bool loaded=false;
public:
    V mouse{-100,-100};
    std::vector<Button> buttons;
    explicit Painter(sf::RenderTarget& t):out(t){
        const char* candidates[]={"C:/Windows/Fonts/segoeui.ttf","C:/Windows/Fonts/arial.ttf","/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf","/System/Library/Fonts/Supplemental/Arial.ttf"};
        for(const auto* f:candidates)if(std::filesystem::exists(f)&&font.openFromFile(f)){loaded=true;break;}
        if(!loaded)throw std::runtime_error("A system font is needed (Segoe UI, Arial, or DejaVu Sans).");
    }
    void rect(float x,float y,float w,float h,sf::Color c,float outline=0,sf::Color edge=sf::Color::Transparent){
        sf::RectangleShape s({w,h});s.setPosition({x,y});s.setFillColor(c);s.setOutlineThickness(outline);s.setOutlineColor(edge);out.draw(s);
    }
    void line(V a,V b,sf::Color c,float thickness=1){V d=b-a;sf::RectangleShape s({length(d),thickness});s.setPosition(sfv(a));s.setRotation(sf::radians(std::atan2(d.y,d.x)));s.setFillColor(c);out.draw(s);}
    void circle(V p,float radius,sf::Color c,float outline=0,sf::Color edge=sf::Color::Transparent){sf::CircleShape s(radius,64);s.setOrigin({radius,radius});s.setPosition(sfv(p));s.setFillColor(c);s.setOutlineThickness(outline);s.setOutlineColor(edge);out.draw(s);}
    void poly(const std::vector<V>& ps,sf::Color fill,float outline=0,sf::Color edge=sf::Color::Transparent){sf::ConvexShape s(ps.size());for(std::size_t i=0;i<ps.size();++i)s.setPoint(i,sfv(ps[i]));s.setFillColor(fill);s.setOutlineThickness(outline);s.setOutlineColor(edge);out.draw(s);}
    void gradient(float x,float y,float w,float h,sf::Color top,sf::Color bottom){sf::VertexArray v(sf::PrimitiveType::Triangles,6);const sf::Vector2f p[]={{x,y},{x+w,y},{x+w,y+h},{x,y},{x+w,y+h},{x,y+h}};for(int i=0;i<6;++i){v[i].position=p[i];v[i].color=(i==2||i==4||i==5)?bottom:top;}out.draw(v);}
    void text(const std::string& str,float x,float y,unsigned size,sf::Color color=white,bool bold=false,float spacing=1){
        sf::Text t(font,str,size);t.setFillColor(color);t.setPosition({x,y});t.setLetterSpacing(spacing);if(bold)t.setStyle(sf::Text::Bold);out.draw(t);
    }
    void centre(const std::string& str,float x,float y,unsigned size,sf::Color c=white,bool bold=false){sf::Text t(font,str,size);t.setFillColor(c);if(bold)t.setStyle(sf::Text::Bold);auto b=t.getLocalBounds();t.setOrigin({b.position.x+b.size.x/2,b.position.y});t.setPosition({x,y});out.draw(t);}
    void glow(V p,float radius,sf::Color c,int strength=45){for(int i=5;i>=1;--i)circle(p,radius*i/3,alpha(c,strength/(i+1)));}
    void ring(V p,float r,sf::Color c,float width=1){circle(p,r,sf::Color::Transparent,width,c);}
    void arc(V p,float r,float start,float finish,sf::Color c,float thickness=2){for(float a=start;a<finish;a+=.045f){float b=std::min(a+.045f,finish);line(p+V{std::cos(a),std::sin(a)}*r,p+V{std::cos(b),std::sin(b)}*r,c,thickness);}}
    void label(const std::string& str,float x,float y,sf::Color c=muted){text(str,x,y,11,c,true,1.4f);}
    void panelBox(float x,float y,float w,float h){rect(x,y,w,h,alpha(panel,240),1,sf::Color(40,64,81));line({x,y},{x+24,y},cyan,2);}
    void button(float x,float y,float w,float h,const std::string& title,const std::string& action,bool primary=false,const std::string& hint=""){
        sf::FloatRect r({x,y},{w,h});bool hover=r.contains(sfv(mouse));buttons.push_back({r,action});
        rect(x,y,w,h,primary?(hover?sf::Color(150,246,248):cyan):(hover?sf::Color(29,56,73):sf::Color(18,35,52)),1,primary?cyan:sf::Color(59,83,101));
        text(title,x+22,y+h/2-15,(!primary&&w<230)?16:19,primary?ink:white,true);
        if(!hint.empty())text(hint,x+w-std::max(42.f,static_cast<float>(hint.size()*7+18)),y+h/2-9,11,primary?sf::Color(31,91,104):muted,true);
    }
    std::string action(V p)const{for(auto it=buttons.rbegin();it!=buttons.rend();++it)if(it->rect.contains(sfv(p)))return it->action;return "";}

    // Detailed aircraft are vector silhouettes, so they stay crisp at every window size.
    void plane(V pos,float scale,float angle,int kind,float timer,bool engines=true){
        auto point=[&](V p){return pos+rotate(p*scale,angle);};
        auto shape=[&](std::initializer_list<V> p,sf::Color c,float edge=0,sf::Color ec=sf::Color::Transparent){std::vector<V> q;for(V v:p)q.push_back(point(v));poly(q,c,edge,ec);};
        auto seg=[&](V a,V b,sf::Color c,float width=1){line(point(a),point(b),c,width*scale);};
        bool hostile=kind!=0,big=kind==2;sf::Color accent=hostile?red:cyan;
        if(engines){
            for(float k:{-10.f,10.f}){V e=point({k,31});glow(e,11*scale,hostile?amber:cyan,26);
                shape({{k-4,27},{k+4,27},{k,48+std::sin(timer*27)*5}},alpha(accent,170));shape({{k-2,28},{k+2,28},{k,39}},white);}
        }
        // Ground shadow, swept main wings, stabilizers, then central fuselage.
        shape({{-39,12},{-8,-12},{0,-47},{8,-12},{39,12},{37,24},{12,18},{14,34},{-14,34},{-12,18},{-37,24}},sf::Color(3,12,23,130));
        shape({{0,-35},{-10,-13},{-43,15},{-43,26},{-9,14},{0,21},{9,14},{43,26},{43,15},{10,-13}},hostile?sf::Color(96,55,69):sf::Color(59,113,137),1,alpha(accent,130));
        shape({{-8,-10},{-37,17},{-16,13},{-3,-2}},hostile?sf::Color(164,79,86):sf::Color(119,186,201));
        shape({{8,-10},{37,17},{16,13},{3,-2}},hostile?sf::Color(117,62,79):sf::Color(74,140,165));
        shape({{-9,17},{-25,34},{-23,40},{-3,32},{3,32},{23,40},{25,34},{9,17}},hostile?sf::Color(116,68,78):sf::Color(73,131,151),.6f,accent);
        shape({{0,-49},{-8,-25},{-10,15},{-6,34},{6,34},{10,15},{8,-25}},hostile?sf::Color(184,116,116):sf::Color(170,216,224),.8f,alpha(white,180));
        shape({{0,-42},{0,29},{6,26},{8,-18}},hostile?sf::Color(118,75,85):sf::Color(83,143,167));
        shape({{0,-26},{-5,-13},{-4,4},{4,4},{5,-13}},sf::Color(9,35,51),.7f,accent);
        seg({-3,-19},{-3,-7},alpha(white,175),1);
        for(float k:{-1.f,1.f}){seg({k*16,7},{k*32,19},alpha(accent,220),1.3f);seg({k*19,28},{k*19,35},white,1.5f);shape({{k*19,-2},{k*16,15},{k*22,15}},sf::Color(14,40,57));}
        seg({0,9},{0,23},accent,1.6f);circle(point({-40,22}),1.8f*scale,hostile?amber:red);circle(point({40,22}),1.8f*scale,hostile?amber:cyan);
        if(big){
            shape({{-42,8},{-64,24},{-61,38},{-43,25}},sf::Color(144,77,86),1,red);shape({{42,8},{64,24},{61,38},{43,25}},sf::Color(144,77,86),1,red);
            for(float k:{-1.f,1.f}){shape({{k*30,13},{k*24,30},{k*34,39},{k*39,30}},sf::Color(44,40,56),1,amber);circle(point({k*31,28}),4*scale,amber);}
        }
    }
    void background(float time,bool horizontal,bool menu=false){
        gradient(0,0,W,H,sf::Color(9,22,39),sf::Color(13,44,61));
        // Low contrast ocean contours, drifting archipelagos, and atmospheric clouds.
        for(int i=0;i<33;++i){float y=std::fmod(i*31.f+time*(horizontal?4:24),950.f)-80;float x=std::sin(i*5.23f)*100;
            line({x,y},{W+x,y+82},sf::Color(70,151,174,12),1);}
        for(int j=0;j<3;++j){float x=horizontal?std::fmod(1650-j*530-time*16,1830.f)-230:j*560.f-110;float y=horizontal?310+j*190.f:std::fmod(j*380+time*22,1250.f)-200;
            std::vector<V> p={{x-150,y-40},{x-110,y-115},{x-40,y-136},{x+18,y-96},{x+80,y-110},{x+150,y-35},{x+104,y+51},{x+128,y+99},{x+9,y+132},{x-65,y+84}};
            poly(p,sf::Color(28,65,71,120),2,sf::Color(65,110,112,50));
            std::vector<V> q;for(V a:p)q.push_back(V{x,y}+(a-V{x,y})*.85f);poly(q,sf::Color(30,60,62,130));
            for(int k=0;k<4;++k)line({x-55+k*28.f,y-32},{x-65+k*28.f,y+37},sf::Color(68,92,86,36),2);
        }
        for(int i=0;i<13;++i){float x=std::fmod(i*199.f+(horizontal?-time*9:0)+2600,1500.f)-100;float y=std::fmod(i*167.f+(horizontal?0:time*9),1050.f)-125;
            circle({x,y},73,sf::Color(150,190,204,5));circle({x+63,y+18},62,sf::Color(150,190,204,5));circle({x-44,y+10},48,sf::Color(150,190,204,4));}
        for(int i=0;i<24;++i){float x=std::fmod(i*97.f+(horizontal?-time*(65+i%4*13):0)+5000,1380.f)-50;float y=std::fmod(i*127.f+(horizontal?0:time*(65+i%4*13)),900.f)-50;
            line({x,y},{x+(horizontal?-20:0),y+(horizontal?0:20)},sf::Color(159,219,231,16),1);}
        if(menu){gradient(0,0,760,H,sf::Color(6,16,31,240),sf::Color(8,20,35,232));gradient(0,580,W,220,sf::Color(8,18,32,0),sf::Color(8,18,32,245));}
        rect(0,0,W,3,cyan);
    }
    void reticle(V p,float radius,float time,sf::Color c){
        ring(p,radius,alpha(c,32));ring(p,radius+14,alpha(c,18));
        for(int i=0;i<4;++i){float a=time*.12f+i*PI/2;arc(p,radius,a,a+.55f,alpha(c,150));}
        for(int i=0;i<4;++i){float a=i*PI/2;V u{std::cos(a),std::sin(a)};line(p+u*(radius+24),p+u*(radius+36),alpha(c,100));}
    }
    void menu(bool horizontal,float t){
        background(t,horizontal,true);
        text("FLIGHT DIVISION  /  ARCADE OPERATIONS",64,43,11,cyan,true,1.6f);
        label("MISSION 07    /    THE PELAGIC FRONT",64,112);
        text("SKYLINE",56,141,88,white,true,.94f);text("STRIKE",56,228,88,cyan,true,.94f);
        rect(64,346,42,3,amber);text("Own the sky. Break the blockade.",64,369,22,white);
        text("Two flight paths. Three waves. One dreadnought.",64,409,16,muted);
        text("An original aircraft arcade built with C++ and SFML.",64,435,14,muted);
        // Right-hand hero illustration and technical callouts.
        glow({967,318},158,cyan,14);reticle({967,313},185,t,cyan);reticle({967,313},125,-t,cyan);
        for(int i=0;i<5;++i)line({907+i*23.f,390},{870+i*20.f,588},sf::Color(97,220,235,12),5);
        plane({962,310},3.05f,.24f,0,t);
        line({1050,237},{1135,203},sf::Color(90,142,158,130));line({1135,203},{1200,203},sf::Color(90,142,158,130));label("A-07 / KESTREL",1085,178,cyan);
        line({890,374},{793,416},sf::Color(90,142,158,130));label("PULSE ARRAY",748,425);label("AUTO-FIRE ENABLED",748,443,cyan);
        label("SELECT YOUR FLIGHT PATH",64,491);
        modeCard(64,521,272,105,false,!horizontal);modeCard(352,521,272,105,true,horizontal);
        button(64,652,344,61,"LAUNCH MISSION","start",true,"ENTER  >");button(425,652,199,61,"HOW TO PLAY","help",false,"F1");
        label("ARROWS / WASD    MOVE",738,638);label("SPACE    HOMING MISSILE",738,661);label("P    PAUSE",738,684);
        line({64,746},{1216,746},sf::Color(40,64,81));text("AIRCRAFT WAR",64,760,11,muted,true,1.6f);text("PROCEDURAL GRAPHICS  /  SFML 3  /  C++17",831,760,11,muted);
        label("ESC  EXIT",1124,43);
    }
    void modeCard(float x,float y,float w,float h,bool side,bool selected){
        bool hover=sf::FloatRect({x,y},{w,h}).contains(sfv(mouse));buttons.push_back({{{x,y},{w,h}},side?"horizontal":"vertical"});
        rect(x,y,w,h,selected?sf::Color(21,54,69):(hover?sf::Color(22,43,60):sf::Color(15,31,48)),1,selected?cyan:sf::Color(49,71,89));
        if(selected)rect(x,y,3,h,cyan);
        text(side?"02":"01",x+18,y+15,12,selected?cyan:muted,true);text(side?"HORIZONTAL":"VERTICAL",x+18,y+39,18,white,true);
        label(side?"SIDE-SCROLL ASSAULT  /  H":"CLASSIC TOP-DOWN  /  V",x+18,y+76,muted);
        plane({x+w-38,y+41},.45f,side?PI/2:0,0,0,false);
        if(selected){circle({x+w-21,y+18},4,cyan);}
    }
    void pickup(const Pickup& p,float t){
        sf::Color c=p.type==3?sf::Color(118,239,175):(p.type>=4?amber:cyan);float pulse=1+std::sin(t*5)*.08f;glow(p.p,21,c,21);ring(p.p,23*pulse,alpha(c,80));
        poly({p.p+V{0,-19},p.p+V{19,0},p.p+V{0,19},p.p+V{-19,0}},sf::Color(17,42,58),1.5f,c);
        if(p.type==3){rect(p.p.x-8,p.p.y-2,16,4,c);rect(p.p.x-2,p.p.y-8,4,16,c);}
        else if(p.type>=4){poly({p.p+V{-4,9},p.p+V{-4,-4},p.p+V{0,-10},p.p+V{4,-4},p.p+V{4,9}},c);}
        else{int n=p.type==1?3:2;for(int k=0;k<n;++k)line(p.p+V{(k-(n-1)*.5f)*6,-7},p.p+V{(k-(n-1)*.5f)*6,7},c,2);}
    }
    void gameplay(const Game& g,float t){
        background(t,g.horizontal);
        // Sparse tactical lane marks sit behind the action.
        for(int i=0;i<6;++i){float y=180+i*98.f;line({22,y},{35,y},sf::Color(78,139,158,70));line({1245,y},{1258,y},sf::Color(78,139,158,70));}
        if(g.bossAlive&&g.laserTime>0){
            bool firing=g.laserTime<.48f;sf::Color c=firing?amber:red;
            if(g.horizontal){rect(0,g.laserLane-26,W,52,alpha(c,firing?55:15));line({0,g.laserLane-26},{W,g.laserLane-26},alpha(c,130));line({0,g.laserLane+26},{W,g.laserLane+26},alpha(c,130));if(firing)rect(0,g.laserLane-7,W,14,alpha(white,230));}
            else{rect(g.laserLane-26,131,52,600,alpha(c,firing?55:15));line({g.laserLane-26,131},{g.laserLane-26,732},alpha(c,130));line({g.laserLane+26,131},{g.laserLane+26,732},alpha(c,130));if(firing)rect(g.laserLane-7,131,14,600,alpha(white,230));}
            if(!firing)centre("LANCE LOCK",g.horizontal?640:g.laserLane,g.horizontal?g.laserLane-45:500,11,amber,true);
        }
        for(const auto& p:g.pickups)pickup(p,t);
        for(const auto& b:g.bullets){
            sf::Color c=b.enemy?(b.type==1?amber:red):(b.type==2?sf::Color(158,182,255):cyan);V u=unit(b.v);
            if(b.enemy){glow(b.p,7,c,21);circle(b.p,4.3f,c);circle(b.p,1.8f,white);line(b.p,b.p-u*15,alpha(c,80),3);}
            else{line(b.p-u*(b.type==2?30.f:19.f),b.p,alpha(c,43),b.type==2?13:7);line(b.p-u*14,b.p,c,b.type==2?5:2.5f);circle(b.p,2,white);}
        }
        for(const auto& e:g.enemies){plane(e.p,e.type?1.0f:.77f,g.horizontal?-PI/2:PI,e.type?2:1,t);if(e.hp<(e.type?18:9)){rect(e.p.x-20,e.p.y-49,40,3,sf::Color(46,44,53));rect(e.p.x-20,e.p.y-49,40*std::max(0.f,e.hp)/(e.type?18:9),3,red);}}
        if(g.bossAlive){glow(g.boss,90,red,10);plane(g.boss,2.05f,g.horizontal?-PI/2:PI,2,t);reticle(g.boss,114,t,red);}
        for(const auto& m:g.rockets){V f=unit(m.v),s{-f.y,f.x};glow(m.p-f*12,11,amber,30);poly({m.p+f*14,m.p+s*5,m.p-f*13+s*5,m.p-f*10-s*5,m.p-s*5},white,1,amber);}
        if(!g.lost&&(g.hurt<=0||std::fmod(g.hurt,.16f)<.09f)){
            glow(g.player,30,cyan,13);plane(g.player,1.04f,g.horizontal?PI/2:0,0,t);
            // The small centre mark identifies the player's forgiving hit circle.
            circle(g.player,2.4f,white);if(g.hurt>0)ring(g.player,45,alpha(cyan,100+static_cast<int>(60*std::sin(t*20))),2);
        }
        for(const auto& p:g.particles){float a=std::max(0.f,p.life/p.total);sf::Color c=p.type==0?cyan:(p.type==2?red:amber);
            if(p.type==3)ring(p.p,15+(1-a)*110,alpha(c,static_cast<int>(a*170)),1.5f);else{circle(p.p,std::max(.6f,p.size*a),alpha(c,static_cast<int>(a*220)));if(p.size>4)glow(p.p,p.size*a,c,8);}}
        if(g.flash>0)rect(0,125,W,607,alpha(red,static_cast<int>(g.flash*90)));
        hud(g);
    }
    void hud(const Game& g){
        rect(0,3,W,110,sf::Color(7,18,33,245));line({0,113},{W,113},sf::Color(48,77,95));
        label("KESTREL A-07  /  HULL INTEGRITY",32,22);text(std::to_string(static_cast<int>(g.health))+"%",32,43,25,g.health<30?red:white,true);
        for(int i=0;i<10;++i)rect(111+i*15.f,57,11,14,g.health>i*10?(g.health<30?red:cyan):sf::Color(31,50,65));
        text("HP",32,82,10,muted,true);text(g.hurt>0?"SHIELD RECOVERING":"FLIGHT SYSTEMS ONLINE",111,82,10,g.hurt>0?amber:muted);
        line({310,26},{310,87},sf::Color(42,65,81));label("OPERATION  /  PELAGIC FRONT",345,22);text("WAVE 0"+std::to_string(g.wave),345,45,23,white,true);text(g.wave==3?"DREADNOUGHT":"INTERCEPT",479,55,11,g.wave==3?red:cyan,true);
        for(int i=0;i<3;++i){rect(345+i*64.f,85,56,3,i<g.wave?cyan:sf::Color(44,62,76));}
        label("MISSION CLOCK",659,23);int sec=static_cast<int>(g.time);text(pad(sec/60,2)+":"+pad(sec%60,2),659,45,25,white,true);
        label("SCORE",846,23);text(pad(g.score),846,43,29,white,true);
        button(1076,30,172,49,"PAUSE","pause",false,"P");
        rect(0,733,W,67,sf::Color(7,18,33,245));line({0,733},{W,733},sf::Color(48,77,95));
        label("ACTIVE WEAPON",32,748);text(weaponName(g.weapon),32,766,16,cyan,true);
        if(g.weaponTime>0){rect(215,774,100,3,sf::Color(34,59,75));rect(215,774,100*g.weaponTime/14,3,cyan);text(std::to_string(static_cast<int>(std::ceil(g.weaponTime)))+"s",322,763,14,muted);}
        line({365,749},{365,783},sf::Color(42,65,81));label("HOMING MISSILES",390,748);text("SPACE",390,769,12,muted,true);
        for(int i=0;i<g.missiles&&i<9;++i)poly({{455+i*15.f,766},{459+i*15.f,760},{463+i*15.f,766},{463+i*15.f,782},{455+i*15.f,782}},amber);
        label(g.horizontal?"02 / HORIZONTAL FLIGHT":"01 / VERTICAL FLIGHT",702,750);text("WASD / ARROWS  move      H  help",702,768,12,muted);
        label("ELIMINATED",1115,749);text(pad(g.kills,2),1190,764,20,white,true);
        if(g.bossAlive){
            float x=390,y=136;rect(x-16,y-8,532,44,sf::Color(8,19,33,220));label("DREADNOUGHT  /  ORBITAL LANCE",x,y-3,red);text(std::to_string(static_cast<int>(std::ceil(g.bossHealth)))+" / 260",x+420,y-3,11,muted);rect(x,y+18,500,5,sf::Color(67,42,53));rect(x,y+18,500*g.bossHealth/260,5,red);
        }
        if(g.noticeTime>0){float y=g.bossAlive?190:141;float a=std::min(1.f,g.noticeTime*2);rect(330,y,620,37,alpha(ink,static_cast<int>(200*a)));centre(g.notice,640,y+10,12,alpha(g.wave==3?amber:cyan,static_cast<int>(255*a)),true);}
    }
    void overlay(){rect(0,3,W,H-3,sf::Color(4,12,23,208));}
    void paused(){
        overlay();panelBox(420,204,440,385);label("FLIGHT CONTROL",453,230,cyan);text("MISSION PAUSED",451,264,32,white,true);text("Your aircraft is holding position.",453,315,16,muted);
        button(453,365,374,56,"RESUME FLIGHT","resume",true,"ENTER");button(453,436,179,49,"RESTART","restart",false,"R");button(648,436,179,49,"CONTROLS","help",false,"H");button(453,501,374,49,"MISSION SELECT","menu",false,"ESC");
        centre("Auto-pauses when the window loses focus.",640,614,12,muted);
    }
    void help(){
        overlay();panelBox(170,116,940,582);label("PILOT HANDBOOK  /  FIELD BRIEFING",206,143,cyan);text("READY FOR TAKEOFF",203,173,35,white,true);text("Clear two enemy squadrons, then defeat the dreadnought.",207,224,17,muted);
        line({207,265},{1072,265},sf::Color(42,65,81));
        struct Row{const char* key;const char* title;const char* detail;};
        const Row rows[]={{"WASD / ARROWS","MOVE AIRCRAFT","Move in any direction. Your cannons fire automatically."},{"SPACE","HOMING MISSILE","Seeks a target, deals area damage, and clears nearby bullets."},{"P / ENTER","PAUSE / RESUME","Use a pause to study the field. Losing focus also pauses."},{"R / ESC","RESTART / MENU","Restart the current mission, or return to mission select."}};
        for(int i=0;i<4;++i){float y=290+i*68.f;rect(207,y,148,39,sf::Color(24,45,62),1,sf::Color(48,75,91));centre(rows[i].key,281,y+12,12,cyan,true);text(rows[i].title,381,y-2,13,white,true);text(rows[i].detail,381,y+20,13,muted);}
        line({207,570},{1072,570},sf::Color(42,65,81));
        label("COLLECT DIAMOND SUPPLIES",207,589);text("CYAN  weapons     GREEN  repair     AMBER  missiles",207,613,14,white);text("Dodge red bullets and the boss's marked orbital lance lane.",207,639,13,muted);
        button(865,606,207,54,"BACK","back",true,"H / ESC");
    }
    void results(const Game& g,bool victory,float t){
        overlay();panelBox(310,136,660,529);sf::Color accent=victory?cyan:amber;
        label(victory?"OPERATION COMPLETE  /  TRANSMISSION RECEIVED":"FLIGHT RECORDER  /  MISSION ENDED",351,166,accent);
        text(victory?"SECTOR SECURED":"AIRCRAFT LOST",348,208,45,white,true);text(victory?"The blockade is broken. Excellent flying, pilot.":"Regroup, rearm, and take another run at the front.",351,270,17,muted);
        line({352,314},{928,314},sf::Color(47,73,91));
        const char* labels[]={"FINAL SCORE","ENEMY AIRCRAFT","MISSION TIME"};
        const std::string values[]={pad(g.score),std::to_string(g.kills),pad(static_cast<int>(g.time)/60,2)+":"+pad(static_cast<int>(g.time)%60,2)};
        for(int i=0;i<3;++i){float x=351+i*200.f;label(labels[i],x,341);text(values[i],x,367,i==0?34:30,i==0?accent:white,true);}
        rect(352,432,576,52,sf::Color(23,43,59));label("FLIGHT PATH",371,448);text(g.horizontal?"HORIZONTAL ASSAULT":"VERTICAL INTERCEPT",548,446,14,white,true);
        button(352,510,350,59,victory?"FLY ANOTHER MISSION":"RETRY MISSION","restart",true,"ENTER");button(719,510,209,59,"MISSION SELECT","menu",false,"ESC");
        centre(victory?"Tip: try the other flight path for a fresh perspective.":"Tip: keep moving and save missiles for the dreadnought.",640,601,14,muted);
        reticle({1100,408},95,t,accent);
    }
    void draw(const Game& g,Scene scene,bool selected,float t){
        buttons.clear();if(scene==Scene::Menu){menu(selected,t);return;}gameplay(g,t);
        // Only the visible overlay owns hit targets. Hidden HUD buttons cannot be clicked.
        if(scene!=Scene::Playing)buttons.clear();
        if(scene==Scene::Paused)paused();else if(scene==Scene::Help)help();else if(scene==Scene::Win||scene==Scene::Lose)results(g,scene==Scene::Win,t);
    }
};

struct App {
    Game game;Scene scene=Scene::Menu,helpReturn=Scene::Menu;bool selected=false,focused=true,quit=false,randomize=true;
    void start(){game.reset(selected);if(randomize)game.rng.seed(std::random_device{}());scene=Scene::Playing;}
    void pause(){if(scene==Scene::Playing)scene=Scene::Paused;}
    void action(const std::string& a){
        if(a=="start"||a=="restart")start();
        else if(a=="vertical"){selected=false;}
        else if(a=="horizontal"){selected=true;}
        else if(a=="pause")pause();
        else if(a=="resume"){if(focused)scene=Scene::Playing;}
        else if(a=="menu"){scene=Scene::Menu;}
        else if(a=="help"){helpReturn=scene;scene=Scene::Help;}
        else if(a=="back"){scene=helpReturn;}
    }
    void key(sf::Keyboard::Key k){
        using K=sf::Keyboard::Key;
        if(k==K::Escape){if(scene==Scene::Menu)quit=true;else if(scene==Scene::Help)scene=helpReturn;else if(scene==Scene::Playing)pause();else scene=Scene::Menu;return;}
        if(k==K::Enter){if(scene==Scene::Menu||scene==Scene::Win||scene==Scene::Lose)start();else if(scene==Scene::Paused&&focused)scene=Scene::Playing;return;}
        if(k==K::P){if(scene==Scene::Playing)pause();else if(scene==Scene::Paused&&focused)scene=Scene::Playing;return;}
        if(k==K::H){if(scene==Scene::Menu)selected=true;else if(scene==Scene::Help)scene=helpReturn;else{helpReturn=scene;scene=Scene::Help;}return;}
        if(scene==Scene::Menu){if(k==K::Tab)selected=!selected;else if(k==K::V)selected=false;else if(k==K::F1){helpReturn=scene;scene=Scene::Help;}}
        else if(k==K::R)start();
        else if(k==K::Space&&scene==Scene::Playing)game.launchMissile();
    }
    void focus(bool active){focused=active;if(!active){pause();if(scene==Scene::Help&&helpReturn==Scene::Playing)helpReturn=Scene::Paused;}}
};

int selfTest(){
    int checks=0;auto require=[&](bool condition,const char* message){++checks;if(!condition)throw std::runtime_error(std::string("Self-test: ")+message);};
    for(bool horizontal:{false,true}){
        Game g;g.reset(horizontal);require(g.horizontal==horizontal,"orientation reset");
        V p=g.player;g.shotClock=100;g.spawnClock=100;g.pickupClock=100;g.step(.1f,{{1,0},false});require(g.player.x>p.x,"player movement");
        g.bullets.clear();g.firePlayer();require(!g.bullets.empty()&&dot(g.bullets.front().v,g.forward())>0,"autofire follows orientation");
        g.bullets.clear();g.hurt=0;g.fireBullet(g.player-g.forward()*20,g.forward()*400,14,true);g.bullets.back().prev=g.player+V{-30,0};g.bullets.back().p=g.player+V{30,0};g.collisions();require(g.health==86,"enemy projectile damages player using swept collision");
        g.damagePlayer(14);require(g.health==86,"hurt grace prevents repeated damage");
        g.bullets.clear();g.enemies.clear();g.enemies.push_back({{640,380},0,100,3,0,true});g.fireBullet({640,380},g.forward()*700,3,false);g.collisions();require(!g.enemies[0].live&&g.kills==1&&g.score==120,"player projectile destroys enemy and awards score");
        Pickup twin{g.player,0,0,true};g.collect(twin);require(g.weapon==Weapon::Twin&&g.weaponTime==14&&!twin.live,"twin pickup");
        g.bullets.clear();g.firePlayer();require(g.bullets.size()==2,"twin weapon fires two projectiles");
        Pickup spread{g.player,1,0,true};g.collect(spread);g.bullets.clear();g.firePlayer();require(g.bullets.size()==3,"spread pickup fires three projectiles");
        Pickup plasma{g.player,2,0,true};g.collect(plasma);g.bullets.clear();g.firePlayer();require(g.bullets.front().damage==7,"plasma pickup changes damage");
        g.health=95;Pickup repair{g.player,3,0,true};g.collect(repair);require(g.health==100,"repair cannot exceed health bound");
        g.missiles=8;Pickup ammo{g.player,4,0,true};g.collect(ammo);require(g.missiles==9,"missile ammo bound");
        g.missileCooldown=0;g.launchMissile();require(g.missiles==8&&g.rockets.size()==1,"missile consumes ammo");
        g.bossAlive=true;g.bossHealth=260;g.boss=g.player+g.forward()*200;g.detonate(g.boss);require(g.bossHealth==192,"missile blast damages boss");
        g.bullets.clear();g.fireBullet({-500,-500},{0,0},1,false);g.enemies.push_back({{-500,-500},0,0,3,0,true});g.pickups.push_back({{-500,-500},0,0,true});g.cleanup();require(g.bullets.empty()&&g.enemies.empty()&&g.pickups.empty(),"offscreen and destroyed objects are removed");
        g.bossHealth=3;g.fireBullet(g.boss,g.forward()*700,3,false);g.collisions();require(g.won&&!g.bossAlive&&g.bossHealth==0,"boss defeat wins mission");
        g.reset(horizontal);g.hurt=0;g.damagePlayer(999);require(g.health==0&&g.lost,"health lower bound and game over");
        g.reset(horizontal);g.time=35.99f;g.shotClock=100;g.step(.02f,{});require(g.wave==3&&g.bossSpawned&&g.bossAlive,"finite mission advances to boss wave");
        g.weapon=Weapon::Spread;g.weaponTime=.01f;g.step(.02f,{});require(g.weapon==Weapon::Pulse,"temporary weapon expires");
        g.bossLaser=0;g.step(.01f,{});require(g.laserTime>1,"boss telegraphs special weapon");g.laserTime=.2f;g.laserLane=horizontal?g.player.y:g.player.x;g.hurt=0;g.health=100;g.collisions();require(g.health==76,"boss special weapon applies damage");
    }
    App a;a.randomize=false;a.start();a.focus(false);require(a.scene==Scene::Paused,"focus loss pauses");a.key(sf::Keyboard::Key::Enter);require(a.scene==Scene::Paused,"unfocused input cannot resume");a.focus(true);a.key(sf::Keyboard::Key::Enter);require(a.scene==Scene::Playing,"focused resume");a.key(sf::Keyboard::Key::H);require(a.scene==Scene::Help,"help pauses gameplay");a.key(sf::Keyboard::Key::H);require(a.scene==Scene::Playing,"help returns to prior screen");
    std::cout<<"Aircraft War: "<<checks<<" deterministic checks passed (both flight orientations).\n";return 0;
}

void prepareScreenshot(App& a,const std::string& scene){
    if(scene=="menu")return;
    a.randomize=false;a.selected=scene=="horizontal";a.start();Game& g=a.game;
    // Compose a deterministic representative frame without requiring keyboard input.
    g.time=21.5f;g.wave=2;g.score=3480;g.kills=22;g.health=86;g.weapon=Weapon::Twin;g.weaponTime=10;g.noticeTime=0;
    g.player=a.selected?V{240,427}:V{612,618};
    if(a.selected){g.enemies={{{984,294},0,1,9,0,true},{{1110,574},1,1,18,1,true},{{759,505},2,1,9,0,true}};}
    else{g.enemies={{{387,258},0,1,9,0,true},{{861,287},1,1,18,1,true},{{643,388},2,1,9,0,true},{{1056,460},1,1,9,0,true}};}
    V f=g.forward(),s=g.side();for(int i=0;i<5;++i)for(float k:{-11.f,11.f})g.fireBullet(g.player+f*(60+i*69.f)+s*k,f*760,3,false);
    for(const auto& e:g.enemies)for(int i=0;i<3;++i){V v=unit(g.player-e.p);g.fireBullet(e.p+v*(70+i*54.f),v*185,14,true);}
    g.pickups.push_back({a.selected?V{650,250}:V{252,498},3,1,true});g.pickups.push_back({a.selected?V{952,414}:V{940,580},4,1,true});
    if(scene=="boss"){g.wave=3;g.time=49;g.bossSpawned=g.bossAlive=true;g.bossHealth=184;g.boss={657,269};g.enemies.clear();g.laserTime=1.1f;g.laserLane=400;g.notice="ORBITAL LANCE  /  EVADE THE MARKED LANE";g.noticeTime=2;for(int i=-3;i<=3;++i)g.fireBullet(g.boss+rotate(V{0,1},i*.17f)*190,rotate(V{0,1},i*.17f)*205,14,true,1);}
    if(scene=="pause")a.scene=Scene::Paused;
    else if(scene=="help"){a.helpReturn=Scene::Menu;a.scene=Scene::Help;}
    else if(scene=="win"){g.time=68;g.score=13550;g.kills=39;g.won=true;a.scene=Scene::Win;}
    else if(scene=="lose"){g.health=0;g.lost=true;a.scene=Scene::Lose;}
}

int run(int argc,char** argv){
    std::string screenshot,shotScene="menu";int smoke=0;bool initialHorizontal=false;
    for(int i=1;i<argc;++i){std::string a=argv[i];if(a=="--self-test")return selfTest();
        if(a=="--screenshot"&&i+1<argc){screenshot=argv[++i];if(i+1<argc&&std::string(argv[i+1]).rfind("--",0)!=0)shotScene=argv[++i];}
        else if(a=="--smoke-test"&&i+1<argc)smoke=std::max(1,std::stoi(argv[++i]));
        else if(a=="--horizontal")initialHorizontal=true;
        else if(a=="--vertical")initialHorizontal=false;
        else if(a=="--help"){std::cout<<"Aircraft War / Skyline Strike\n--self-test\n--screenshot <file.png> [menu|game|horizontal|boss|pause|help|win|lose]\n--smoke-test <frames> [--horizontal|--vertical]\n";return 0;}
        else throw std::runtime_error("Unknown or incomplete option: "+a+" (use --help)");}
    sf::ContextSettings settings;settings.antiAliasingLevel=4;
    if(!screenshot.empty()){
        const std::vector<std::string> valid={"menu","game","horizontal","boss","pause","help","win","lose"};if(std::find(valid.begin(),valid.end(),shotScene)==valid.end())throw std::runtime_error("Unknown screenshot scene: "+shotScene);
        sf::RenderTexture target({1280,800},settings);Painter painter(target);App app;prepareScreenshot(app,shotScene);target.clear(ink);painter.draw(app.game,app.scene,app.selected,12.5f);target.display();
        auto path=std::filesystem::path(screenshot);if(path.has_parent_path())std::filesystem::create_directories(path.parent_path());if(!target.getTexture().copyToImage().saveToFile(path))throw std::runtime_error("Could not save screenshot: "+screenshot);std::cout<<"Saved "<<screenshot<<" ("<<shotScene<<")\n";return 0;
    }
    auto desktop=sf::VideoMode::getDesktopMode();float scale=std::min({1.f,(desktop.size.x-70.f)/W,(desktop.size.y-120.f)/H});
    sf::RenderWindow window(sf::VideoMode({static_cast<unsigned>(W*scale),static_cast<unsigned>(H*scale)}),"Skyline Strike | Aircraft War",sf::Style::Default,sf::State::Windowed,settings);
    window.setVerticalSyncEnabled(true);window.setKeyRepeatEnabled(false);sf::View view({W/2,H/2},{W,H});
    auto fitView=[&](){auto size=window.getSize();if(size.x==0||size.y==0)return;float aspect=static_cast<float>(size.x)/size.y,logical=W/H;if(aspect>logical){float w=logical/aspect;view.setViewport({{(1-w)/2,0},{w,1}});}else{float h=aspect/logical;view.setViewport({{0,(1-h)/2},{1,h}});}window.setView(view);};fitView();
    Painter painter(window);App app;app.selected=initialHorizontal;if(smoke)app.start();sf::Clock clock;float accumulator=0,visualTime=0;int frames=0;
    while(window.isOpen()&&!app.quit){
        while(auto event=window.pollEvent()){
            if(event->is<sf::Event::Closed>())window.close();
            else if(event->is<sf::Event::Resized>())fitView();
            else if(event->is<sf::Event::FocusLost>())app.focus(false);
            else if(event->is<sf::Event::FocusGained>())app.focus(true);
            else if(auto key=event->getIf<sf::Event::KeyPressed>())app.key(key->code);
            else if(auto click=event->getIf<sf::Event::MouseButtonPressed>()){if(click->button==sf::Mouse::Button::Left){auto p=window.mapPixelToCoords(click->position);app.action(painter.action({p.x,p.y}));}}
        }
        float frame=std::clamp(clock.restart().asSeconds(),0.f,.08f);visualTime+=frame;
        auto mp=window.mapPixelToCoords(sf::Mouse::getPosition(window));painter.mouse={mp.x,mp.y};
        if(app.scene==Scene::Playing&&app.focused){
            Input input;using K=sf::Keyboard::Key;auto down=[](K k){return sf::Keyboard::isKeyPressed(k);};input.move.x=(down(K::D)||down(K::Right)?1.f:0.f)-(down(K::A)||down(K::Left)?1.f:0.f);input.move.y=(down(K::S)||down(K::Down)?1.f:0.f)-(down(K::W)||down(K::Up)?1.f:0.f);
            accumulator+=frame;constexpr float dt=1.f/120;
            while(accumulator>=dt){app.game.step(dt,input);accumulator-=dt;if(app.game.won||app.game.lost){app.scene=app.game.won?Scene::Win:Scene::Lose;break;}}
        }else accumulator=0;
        if(!window.isOpen())break;
        window.clear(ink);painter.draw(app.game,app.scene,app.selected,visualTime);window.display();if(smoke&&++frames>=smoke)window.close();
    }
    return 0;
}
} // namespace sky
int main(int argc,char** argv){try{return sky::run(argc,argv);}catch(const std::exception& e){std::cerr<<"Aircraft War: "<<e.what()<<'\n';return 1;}}
