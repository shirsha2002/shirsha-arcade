#pragma once
#include <SFML/Graphics.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <queue>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include <fstream>
#include <filesystem>
#include <sstream>
#include <iomanip>
namespace arcade {
// Arena layout: 9 lanes + 8 concrete columns, 17 x 17 tiles of 50 pixels.
constexpr int N = 17, TILE = 50, MAP = N * TILE;
constexpr int OX = 40, OY = 142, WIDTH = 1440, HEIGHT = 1040;
constexpr float RADIUS = 16.f, STEP = 1.f / 120.f;
using V = sf::Vector2f;
using C = sf::Color;
const C teal(86, 231, 205), gold(255, 194, 99), red(255, 99, 119);
const std::array<sf::Vector2i, 4> dirs = {{{0,-1},{1,0},{0,1},{-1,0}}};
enum Tile { Floor, Concrete, Brick, Armor, Water };
enum Gift { None, Range, Capacity, Speed, Shield, Repair, Rapid };
float length(V p) { return std::sqrt(p.x*p.x + p.y*p.y); }
float distance(V a, V b) { return length(a-b); }
int cell(float p) { return static_cast<int>(std::floor(p/TILE)); }
V center(int x,int y) { return {x*TILE+25.f,y*TILE+25.f}; }
bool inside(int x,int y) { return x>=0 && y>=0 && x<N && y<N; }
struct Actor {
    V p; int direction=2; int hp=1; bool elite=false; V target; float cooldown=1;
    int id=0, turret=-1; V previous{}, legOrigin{}; float stalled=0; bool rewarded=false;
};
struct Bomb { int x,y,range; float fuse; bool ownerPass=true; };
struct Flame { int x,y; float life; };
struct Shot { V p,v; bool friendly; int power; float life=4; V previous{}; };
struct Particle { V p,v; float life,total; C color; float radius; };
struct Ring { V p; float life,total; C color; };
struct ScorePopup { V p; int value; float life,total; };

// Standalone game: no images, audio, or project-specific headers are required.
class Game {
public:
    std::mt19937 rng;
    std::mt19937 effectRng;
    std::array<std::array<Tile,N>,N> map{};
    std::array<std::array<int,N>,N> durability{};
    std::array<std::array<Gift,N>,N> gifts{}, hidden{};
    Actor player;
    std::vector<Actor> enemies;
    std::vector<Bomb> bombs;
    std::vector<Flame> flames;
    std::vector<Shot> shots;
    std::vector<Particle> particles;
    std::vector<Ring> rings;
    std::vector<ScorePopup> popups;
    int health=3, score=0, kills=0, range=2, capacity=1, speedLevel=0;
    int difficulty=1, combo=0, bestCombo=0, shotsFired=0, shotsHit=0, bricksBroken=0, timeBonus=0;
    int fireSerial=0, explosionSerial=0, pickupSerial=0;
    float comboTime=0;
    float shield=0, hurt=0, actionCooldown=0, elapsed=0, rapid=0;
    bool won=false, lost=false;
    std::string notice="";
    float noticeTime=0;

    explicit Game(unsigned seed=std::random_device{}()) : rng(seed), effectRng(seed^0x9e3779b9u) { reset(); }
    int random(int upper) { return std::uniform_int_distribution<int>(0,upper-1)(rng); }
    void message(const std::string& s) { notice=s; noticeTime=3; }
    bool bombAt(int x,int y) const {
        return std::any_of(bombs.begin(),bombs.end(),[&](const Bomb& b){return b.x==x && b.y==y;});
    }
    bool danger(int x,int y) const {
        return std::any_of(flames.begin(),flames.end(),[&](const Flame& f){return f.life>0 && f.x==x && f.y==y;});
    }
    bool flameHits(V p,float radius=RADIUS) const {
        return std::any_of(flames.begin(),flames.end(),[&](const Flame& f){
            return f.life>0 && circleTile(p,radius,f.x,f.y);
        });
    }
    bool bombThreat(const Bomb& b,int x,int y) const {
        if(b.x==x && b.y==y) return true;
        for(auto d:dirs) for(int k=1;k<=b.range;++k) {
            int nx=b.x+d.x*k,ny=b.y+d.y*k;
            if(!inside(nx,ny) || map[ny][nx]==Concrete || map[ny][nx]==Water) break;
            if(nx==x && ny==y) return true;
            if(map[ny][nx]==Brick || map[ny][nx]==Armor) break;
        }
        return false;
    }
    // Uses the same wall rules as detonation, so the preview matches the blast.
    bool threat(int x,int y) const {
        return inside(x,y) && std::any_of(bombs.begin(),bombs.end(),[&](const Bomb& b){return bombThreat(b,x,y);});
    }
    bool imminentThreat(int x,int y) const {
        return std::any_of(bombs.begin(),bombs.end(),[&](const Bomb& b){return b.fuse<1.15f && bombThreat(b,x,y);});
    }
    void addScore(V p,int value) {
        score+=value;
        if(popups.size()>=48) popups.erase(popups.begin());
        popups.push_back({p,value,1.15f,1.15f});
    }
    // Destructible walls may be opened by the player; water must never divide
    // the permanent lane graph into an unwinnable isolated area.
    std::array<std::array<bool,N>,N> reachable(V origin) const {
        std::array<std::array<bool,N>,N> seen{};
        std::queue<sf::Vector2i> frontier;
        int sx=cell(origin.x),sy=cell(origin.y);
        if(!inside(sx,sy)) return seen;
        seen[sy][sx]=true; frontier.push({sx,sy});
        while(!frontier.empty()) {
            auto p=frontier.front(); frontier.pop();
            for(auto d:dirs) {
                int x=p.x+d.x,y=p.y+d.y;
                if(!inside(x,y) || seen[y][x] || map[y][x]==Concrete || map[y][x]==Water) continue;
                seen[y][x]=true; frontier.push({x,y});
            }
        }
        return seen;
    }
    void connectLanes() {
        for(int repair=0;repair<N*N;++repair) {
            auto seen=reachable(player.p); bool disconnected=false;
            for(int y=0;y<N;y+=2) for(int x=0;x<N;x+=2) if(!seen[y][x]) disconnected=true;
            if(!disconnected) return;
            bool repaired=false;
            for(int y=0;y<N && !repaired;++y) for(int x=0;x<N && !repaired;++x) if(map[y][x]==Water) {
                for(auto d:dirs) if(inside(x+d.x,y+d.y) && seen[y+d.y][x+d.x]) {
                    map[y][x]=Floor; repaired=true; break;
                }
            }
            if(!repaired) throw std::runtime_error("Could not connect arena lanes");
        }
    }
    void reset() {
        bombs.clear(); flames.clear(); shots.clear(); enemies.clear(); particles.clear(); rings.clear(); popups.clear();
        difficulty=std::clamp(difficulty,0,2);
        health=3; score=kills=speedLevel=0; range=2; capacity=1;
        combo=bestCombo=shotsFired=shotsHit=bricksBroken=timeBonus=0; comboTime=0;
        fireSerial=explosionSerial=pickupSerial=0;
        shield=hurt=actionCooldown=elapsed=rapid=0; won=lost=false;
        for(int y=0;y<N;++y) for(int x=0;x<N;++x) {
            // Permanent concrete at odd/odd indices matches map-1.cpp.
            map[y][x]=(x%2==1 && y%2==1)?Concrete:Floor;
            if(map[y][x]==Floor && (x+y)%2==1 && random(3)==0)
                map[y][x]=(TANK && random(4)==0)?Armor:Brick;
            // Water blocks movement but bullets travel over it.
            if(TANK && map[y][x]==Floor && (x+y)%2==1 && random(24)==0) map[y][x]=Water;
            durability[y][x]=map[y][x]==Armor?3:1;
            gifts[y][x]=hidden[y][x]=None;
            if(map[y][x]==Brick || map[y][x]==Armor) {
                if(random(3)==0) hidden[y][x]=static_cast<Gift>(1+random(TANK?6:4));
            }
        }
        // Random even/even spawn always lies on a lane. Clear a cross so the
        // player has a route beyond the initial two-tile blast on every map.
        int sx=random(9)*2, sy=random(9)*2;
        clearSpawn(sx,sy);
        player={center(sx,sy),2,3,false,center(sx,sy),0};
        player.previous=player.legOrigin=player.p;
        std::vector<sf::Vector2i> candidates;
        for(int y=0;y<N;y+=2) for(int x=0;x<N;x+=2)
            if(distance(center(x,y),player.p)>320) candidates.push_back({x,y});
        std::shuffle(candidates.begin(),candidates.end(),rng);
        for(int i=0;i<6;++i) {
            auto c=candidates.at(static_cast<std::size_t>(i));
            clearSpawn(c.x,c.y);
            bool special=TANK && i%3==0;
            enemies.push_back({center(c.x,c.y),random(4),special?3:1,special,center(c.x,c.y),1.f+i*.2f});
            auto& enemy=enemies.back(); enemy.id=i+1;
            enemy.previous=enemy.legOrigin=enemy.p;
        }
        connectLanes();
        message(TANK?"Destroy all 6 tanks. Gold tanks drop skills.":"Clear all 6 enemies. Your explosions can hurt you!");
    }
    void clearSpawn(int x,int y) {
        map[y][x]=Floor; hidden[y][x]=None;
        for(auto d:dirs) for(int i=1;i<=3;++i) {
            int nx=x+d.x*i,ny=y+d.y*i;
            if(inside(nx,ny) && map[ny][nx]!=Concrete) { map[ny][nx]=Floor; hidden[ny][nx]=None; }
        }
    }
    // Closest-point circle/rectangle test covers faces AND corners, following
    // projectile collision without reflection.
    static bool circleTile(V p,float radius,int x,int y) {
        float qx=std::clamp(p.x,x*50.f,(x+1)*50.f);
        float qy=std::clamp(p.y,y*50.f,(y+1)*50.f);
        V delta=p-V(qx,qy);
        return delta.x*delta.x+delta.y*delta.y < radius*radius-.01f;
    }
    bool canMove(V p,float radius,bool isPlayer) const {
        if(p.x<radius || p.y<radius || p.x>MAP-radius || p.y>MAP-radius) return false;
        for(int y=std::max(0,cell(p.y-radius));y<=std::min(N-1,cell(p.y+radius));++y)
            for(int x=std::max(0,cell(p.x-radius));x<=std::min(N-1,cell(p.x+radius));++x) {
                bool blocked=map[y][x]!=Floor;
                // The bomb owner may step off a newly placed bomb, but cannot
                // return after fully clearing it. Other actors never pass bombs.
                for(const auto& b:bombs) if(b.x==x && b.y==y && !(isPlayer && b.ownerPass)) blocked=true;
                if(blocked && circleTile(p,radius,x,y)) return false;
            }
        return true;
    }
    void movePlayer(int dir,float dt) {
        if(dir<0 || won || lost) return;
        player.direction=dir;
        V next=player.p;
        // Small lane-centering assistance makes perpendicular turns natural.
        float lane=dirs[dir].x==0?center(cell(next.x),0).x:center(0,cell(next.y)).y;
        float& perpendicular=dirs[dir].x==0?next.x:next.y;
        if(std::abs(perpendicular-lane)<9) perpendicular=lane;
        float speed=(TANK?175.f:185.f)+speedLevel*25.f;
        next+=V(static_cast<float>(dirs[dir].x),static_cast<float>(dirs[dir].y))*speed*dt;
        if(canMove(next,RADIUS,true)) player.p=next;
    }
    void burst(V p,C color,int count=18) {
        auto effectRandom=[&](int upper){return std::uniform_int_distribution<int>(0,upper-1)(effectRng);};
        for(int i=0;i<count && particles.size()<600;++i) {
            float a=effectRandom(628)/100.f, s=35.f+effectRandom(170), t=.35f+effectRandom(60)/100.f;
            particles.push_back({p,{std::cos(a)*s,std::sin(a)*s},t,t,color,2.f+effectRandom(4)});
        }
        if(rings.size()>=64) rings.erase(rings.begin());
        rings.push_back({p,.5f,.5f,color});
    }
    void destroyTile(int x,int y,bool credited=true) {
        if(map[y][x]!=Brick && map[y][x]!=Armor) return;
        ++explosionSerial;
        map[y][x]=Floor;
        if(credited) { ++bricksBroken; addScore(center(x,y),25); }
        gifts[y][x]=hidden[y][x]; hidden[y][x]=None;
        burst(center(x,y),gold);
    }
    void action() {
        if(won || lost || actionCooldown>0) return;
        if(TANK) { fire(player,true); actionCooldown=rapid>0?.12f:.32f; }
        else {
            int x=cell(player.p.x),y=cell(player.p.y);
            if(static_cast<int>(bombs.size())>=capacity || bombAt(x,y)) return;
            bombs.push_back({x,y,range,2.3f}); actionCooldown=.2f;
        }
    }
    void fire(const Actor& a,bool friendly) {
        if(won || lost || shots.size()>=96) return;
        ++fireSerial;
        int facing=a.turret>=0?a.turret:a.direction;
        auto d=dirs[facing]; V v(static_cast<float>(d.x),static_cast<float>(d.y));
        // Start at the center and advance with substeps: no spawning through walls.
        shots.push_back({a.p,v*(friendly?480.f:260.f+difficulty*40.f),friendly,1,4,a.p});
        if(friendly) ++shotsFired;
        if(rings.size()>=64) rings.erase(rings.begin());
        rings.push_back({a.p+v*22.f,.18f,.18f,friendly?teal:gold});
    }
    void addFlame(int x,int y) {
        for(auto& f:flames) if(f.x==x && f.y==y) { f.life=.65f; return; }
        flames.push_back({x,y,.65f});
    }
    void detonate(std::size_t index,const std::array<std::array<Tile,N>,N>* obstruction=nullptr) {
        const auto terrain=obstruction?*obstruction:map;
        Bomb b=bombs.at(index); bombs.erase(bombs.begin()+static_cast<std::ptrdiff_t>(index));
        ++explosionSerial;
        addFlame(b.x,b.y); burst(center(b.x,b.y),gold,26);
        // Snapshot obstructions before destroying bricks. A blast ends at the
        // FIRST brick and cannot leak through a brick broken earlier this tick.
        for(auto d:dirs) for(int k=1;k<=b.range;++k) {
            int x=b.x+d.x*k,y=b.y+d.y*k;
            if(!inside(x,y) || terrain[y][x]==Concrete || terrain[y][x]==Water) break;
            addFlame(x,y);
            bool stop=terrain[y][x]==Brick || terrain[y][x]==Armor;
            if(stop) destroyTile(x,y);
            for(auto& other:bombs) if(other.x==x && other.y==y) other.fuse=0;
            if(stop) break;
        }
    }
    void damage() {
        if(hurt>0 || shield>0 || won || lost) return;
        --health; hurt=1.6f; burst(player.p,red,22);
        player.hp=health; combo=0; comboTime=0;
        message("Hit! Brief protection active. Find a shield or repair kit.");
        if(health<=0) lost=true;
    }
    void pickup() {
        int x=cell(player.p.x),y=cell(player.p.y); Gift g=gifts[y][x];
        if(g==None) return;
        ++pickupSerial;
        gifts[y][x]=None; addScore(player.p,50); burst(player.p,teal);
        switch(g) {
        case Range: if(TANK) rapid=10; else range=std::min(7,range+1); message(TANK?"Overdrive: rapid fire for 10 seconds":"Blast range increased"); break;
        case Capacity: if(TANK) shield=10; else capacity=std::min(5,capacity+1); message(TANK?"Shield: invincible for 10 seconds":"Extra bomb slot unlocked"); break;
        case Speed: speedLevel=std::min(3,speedLevel+1); message("Movement speed upgraded"); break;
        case Shield: shield=10; message("Shield: invincible for 10 seconds"); break;
        case Repair: health=std::min(3,health+1); player.hp=health; message("Repair kit: +1 health"); break;
        case Rapid: rapid=10; message("Rapid fire for 10 seconds"); break;
        default: break;
        }
    }
    void eliminate(Actor& e) {
        if(e.rewarded) return;
        e.rewarded=true; e.hp=0;
        combo=comboTime>0?std::min(8,combo+1):1; comboTime=4.5f;
        bestCombo=std::max(bestCombo,combo); ++kills;
        addScore(e.p,(e.elite?300:150)+(combo-1)*50); burst(e.p,e.elite?gold:red,32);
        if(e.elite) {
            int x=cell(e.p.x),y=cell(e.p.y);
            gifts[y][x]=kills%2?Shield:Rapid;
            message("Elite defeated! Collect its glowing skill capsule.");
        }
        if(combo>1) message(std::to_string(combo)+"x combo! +"+std::to_string((combo-1)*50)+" bonus");
    }
    bool enemyTile(int x,int y) const {
        return inside(x,y) && map[y][x]==Floor && !bombAt(x,y) && !danger(x,y);
    }
    int aimAtPlayer(V origin) const {
        int direction=-1;
        if(std::abs(origin.x-player.p.x)<18.f) direction=player.p.y<origin.y?0:2;
        else if(std::abs(origin.y-player.p.y)<18.f) direction=player.p.x<origin.x?3:1;
        if(direction<0) return -1;
        const auto d=dirs[direction];
        float travel=d.x?std::abs(origin.x-player.p.x):std::abs(origin.y-player.p.y);
        int samples=std::max(1,static_cast<int>(travel/3.f)+1);
        for(int s=1;s<=samples;++s) {
            V p=origin+V(float(d.x),float(d.y))*(travel*s/samples);
            for(int y=std::max(0,cell(p.y-4));y<=std::min(N-1,cell(p.y+4));++y)
                for(int x=std::max(0,cell(p.x-4));x<=std::min(N-1,cell(p.x+4));++x)
                    if(map[y][x]!=Floor && map[y][x]!=Water && circleTile(p,4,x,y)) return -1;
        }
        return direction;
    }
    std::array<std::array<int,N>,N> navigationDistances(bool escape=false) const {
        std::array<std::array<int,N>,N> result;
        for(auto& row:result) row.fill(N*N);
        std::queue<sf::Vector2i> frontier;
        if(escape) {
            for(int y=0;y<N;++y) for(int x=0;x<N;++x)
                if(enemyTile(x,y) && !threat(x,y)) { result[y][x]=0; frontier.push({x,y}); }
        } else {
            int x=cell(player.p.x),y=cell(player.p.y);
            result[y][x]=0; frontier.push({x,y});
        }
        while(!frontier.empty()) {
            auto p=frontier.front(); frontier.pop();
            for(auto d:dirs) {
                int x=p.x+d.x,y=p.y+d.y;
                if(!enemyTile(x,y) || result[y][x]<=result[p.y][p.x]+1) continue;
                result[y][x]=result[p.y][p.x]+1; frontier.push({x,y});
            }
        }
        return result;
    }
    void updateEnemies(float dt) {
        auto chase=navigationDistances();
        const auto escape=bombs.empty()?chase:navigationDistances(true);
        for(auto& e:enemies) {
            if(e.hp<=0) continue;
            e.cooldown-=dt;
            if(distance(e.p,e.target)<.01f) {
                e.p=e.target; e.stalled=0;
                std::vector<int> options;
                int x=cell(e.p.x),y=cell(e.p.y);
                for(int d=0;d<4;++d) {
                    int nx=x+dirs[d].x,ny=y+dirs[d].y;
                    if(!enemyTile(nx,ny)) continue;
                    // Reserve destinations and occupied centers. A second body
                    // check below also prevents head-on overlap between cells.
                    bool occupied=false;
                    for(const auto& other:enemies) if(&other!=&e && other.hp>0 &&
                        (distance(other.target,center(nx,ny))<1 || distance(other.p,center(nx,ny))<RADIUS*2)) occupied=true;
                    if(!occupied) options.push_back(d);
                }
                if(!options.empty()) {
                    int d=options[random(static_cast<int>(options.size()))];
                    bool escaping=!TANK && difficulty>0 && threat(x,y);
                    bool pursuing=TANK?random(5)<difficulty+2:random(6)<difficulty;
                    if(escaping || pursuing) d=*std::min_element(options.begin(),options.end(),[&](int a,int b) {
                        auto cost=[&](int dir) {
                            int nx=x+dirs[dir].x,ny=y+dirs[dir].y;
                            return escaping?escape[ny][nx]:(chase[ny][nx]+(imminentThreat(nx,ny)?N*N:0));
                        };
                        return cost(a)<cost(b);
                    });
                    e.direction=d; e.legOrigin=e.p; e.target=center(x+dirs[d].x,y+dirs[d].y);
                }
            }
            if(TANK) {
                // Turret aim is separate from the body: tanks never slide
                // sideways when they acquire a target while driving.
                e.turret=aimAtPlayer(e.p);
                if(e.cooldown<=0) {
                    bool canFire=e.turret>=0;
                    if(!canFire) {
                        int x=cell(e.p.x)+dirs[e.direction].x,y=cell(e.p.y)+dirs[e.direction].y;
                        canFire=inside(x,y) && (map[y][x]==Brick || map[y][x]==Armor);
                    }
                    if(canFire) { fire(e,false); e.cooldown=(e.elite?1.1f:1.9f)*(1.25f-.25f*difficulty); }
                }
            }
            V delta=e.target-e.p; float n=length(delta);
            float amount=(TANK?64.f+difficulty*16.f:72.f+difficulty*18.f)*dt;
            if(n>0) {
                e.direction=std::abs(delta.x)>std::abs(delta.y)?(delta.x<0?3:1):(delta.y<0?0:2);
                V next=e.p+delta*(std::min(amount,n)/n);
                bool occupied=false;
                for(const auto& other:enemies) if(&other!=&e && other.hp>0 && distance(next,other.p)<RADIUS*2 &&
                    distance(next,other.p)<distance(e.p,other.p)-.001f) occupied=true;
                if(canMove(next,RADIUS,false) && !occupied && !flameHits(next)) { e.p=next; e.stalled=0; }
                else {
                    e.stalled+=dt;
                    if(e.stalled>.45f && distance(e.p,e.legOrigin)>.01f) {
                        e.target=e.legOrigin; e.direction=(e.direction+2)%4; e.stalled=0;
                    }
                }
            }
            if(distance(e.p,player.p)<RADIUS*2) damage();
            if(!TANK && flameHits(e.p)) eliminate(e);
        }
        enemies.erase(std::remove_if(enemies.begin(),enemies.end(),[](const Actor& e){return e.hp<=0;}),enemies.end());
    }
    void updateShots(float dt) {
        for(auto& b:shots) {
            if(b.life<=0) continue;
            float activeTime=std::min(dt,b.life);
            // Recompute movement each substep. Radius-4 bullets never tunnel
            // through thin walls or actors, even after a slow render frame.
            int steps=std::max(1,static_cast<int>(length(b.v)*activeTime/3.f)+1);
            for(int s=0;s<steps && b.life>0;++s) {
                b.p+=b.v*(activeTime/steps);
                if(b.p.x<0 || b.p.y<0 || b.p.x>=MAP || b.p.y>=MAP) { b.life=0; break; }
                int wallX=-1,wallY=-1; float nearest=1000;
                for(int ty=std::max(0,cell(b.p.y-4));ty<=std::min(N-1,cell(b.p.y+4));++ty)
                    for(int tx=std::max(0,cell(b.p.x-4));tx<=std::min(N-1,cell(b.p.x+4));++tx)
                        if(map[ty][tx]!=Floor && map[ty][tx]!=Water && circleTile(b.p,4,tx,ty)) {
                            V q(std::clamp(b.p.x,tx*50.f,(tx+1)*50.f),std::clamp(b.p.y,ty*50.f,(ty+1)*50.f));
                            float separation=distance(q,b.p);
                            if(separation<nearest || (std::abs(separation-nearest)<.001f && map[ty][tx]==Concrete)) {
                                nearest=separation; wallX=tx; wallY=ty;
                            }
                        }
                if(wallX>=0) {
                    if(map[wallY][wallX]==Brick || map[wallY][wallX]==Armor)
                        if(--durability[wallY][wallX]<=0) destroyTile(wallX,wallY,b.friendly);
                    b.life=0; burst(b.p,gold,6); break;
                }
                for(auto& other:shots) if(&other!=&b && other.life>0 && other.friendly!=b.friendly && distance(b.p,other.p)<8) {
                    b.life=other.life=0; burst(b.p,teal,6); break;
                }
                if(b.life<=0) break;
                if(b.friendly) {
                    for(auto& e:enemies) if(e.hp>0 && distance(b.p,e.p)<RADIUS+4) {
                        b.life=0; --e.hp; ++shotsHit; burst(b.p,red,8);
                        if(e.hp<=0) eliminate(e);
                        break;
                    }
                } else if(distance(b.p,player.p)<RADIUS+4) { b.life=0; damage(); }
            }
            b.life=std::max(0.f,b.life-dt);
        }
        shots.erase(std::remove_if(shots.begin(),shots.end(),[](const Shot& b){return b.life<=0;}),shots.end());
        enemies.erase(std::remove_if(enemies.begin(),enemies.end(),[](const Actor& e){return e.hp<=0;}),enemies.end());
    }
    void updateEffects(float dt) {
        dt=std::max(0.f,dt);
        noticeTime=std::max(0.f,noticeTime-dt);
        for(auto& f:flames) f.life-=dt;
        flames.erase(std::remove_if(flames.begin(),flames.end(),[](const Flame& f){return f.life<=0;}),flames.end());
        for(auto& p:particles) { p.life-=dt; p.p+=p.v*dt; p.v*=std::exp(-1.8f*dt); }
        particles.erase(std::remove_if(particles.begin(),particles.end(),[](const Particle& p){return p.life<=0;}),particles.end());
        for(auto& r:rings) r.life-=dt;
        rings.erase(std::remove_if(rings.begin(),rings.end(),[](const Ring& r){return r.life<=0;}),rings.end());
        for(auto& p:popups) { p.life-=dt; p.p.y-=26.f*dt; }
        popups.erase(std::remove_if(popups.begin(),popups.end(),[](const ScorePopup& p){return p.life<=0;}),popups.end());
    }
    void tick(float dt,int input,bool firing) {
        if(won || lost || dt<=0) return;
        elapsed+=dt;
        auto countdown=[dt](float& t){t=std::max(0.f,t-dt);};
        countdown(shield); countdown(hurt); countdown(rapid); countdown(actionCooldown); countdown(comboTime);
        if(comboTime<=0) combo=0;
        updateEffects(dt);
        player.previous=player.p;
        for(auto& e:enemies) e.previous=e.p;
        for(auto& s:shots) s.previous=s.p;
        movePlayer(input,dt);
        for(auto& b:bombs) if(!circleTile(player.p,RADIUS,b.x,b.y)) b.ownerPass=false;
        if(firing && TANK) action();
        pickup();
        for(auto& b:bombs) b.fuse-=dt;
        const auto obstruction=map;
        // Repeat the search so newly triggered chain bombs detonate this tick.
        while(true) {
            auto it=std::find_if(bombs.begin(),bombs.end(),[](const Bomb& b){return b.fuse<=0;});
            if(it==bombs.end()) break;
            detonate(static_cast<std::size_t>(it-bombs.begin()),&obstruction);
        }
        if(flameHits(player.p)) damage();
        updateEnemies(dt); updateShots(dt);
        if(enemies.empty() && !lost) {
            won=true; timeBonus=std::max(0,240-static_cast<int>(elapsed))*(difficulty+1)*2;
            addScore(player.p,timeBonus); message("Mission complete! +"+std::to_string(timeBonus)+" time bonus");
        }
    }
};


void require(bool condition,const char* message) {
    if(!condition) throw std::runtime_error(message);
}
void selfTest() {
    Game g(42);
    for(int seed=0;seed<300;++seed) {
        g.difficulty=seed%3; g.rng.seed(seed); g.reset();
        require(g.difficulty==seed%3,"difficulty changed on reset");
        require(g.canMove(g.player.p,RADIUS,true),"invalid player spawn");
        require(g.enemies.size()==6,"incorrect enemy count");
        auto connected=g.reachable(g.player.p);
        for(int y=0;y<N;y+=2) for(int x=0;x<N;x+=2)
            require(connected[y][x],"water isolated an arena lane");
        int exits=0,sx=cell(g.player.p.x),sy=cell(g.player.p.y);
        for(auto d:dirs) {
            int x=sx+d.x*3,y=sy+d.y*3;
            if(inside(x,y) && g.map[y][x]==Floor && g.canMove(center(x,y),RADIUS,true)) ++exits;
        }
        require(exits>0,"initial bomb has no escape beyond its blast");
        for(const auto& e:g.enemies) {
            require(g.canMove(e.p,RADIUS,false),"invalid enemy spawn");
            require(distance(e.p,g.player.p)>320,"unsafe initial enemy");
        }
        for(int y=1;y<N;y+=2) for(int x=1;x<N;x+=2)
            require(g.map[y][x]==Concrete,"concrete pattern changed");
    }
    require(Game::circleTile({49,49},4,1,1),"corner collision missed");
    require(!Game::circleTile({44,44},4,1,1),"false corner collision");
    for(auto& row:g.map) row.fill(Floor);
    g.player.p=center(0,0); g.enemies.clear();
    g.map[0][1]=Concrete;
    require(!g.canMove({40,25},16,true),"actor passes concrete");
    g.map[0][1]=Brick;
    require(!g.canMove({40,25},16,true),"actor passes brick");
    g.health=3; g.hurt=0; g.shield=2; g.damage(); require(g.health==3,"shield failed");
    g.shield=0; g.damage(); g.damage(); require(g.health==2,"damage cooldown failed");
    g.gifts[0][0]=Speed; g.pickup(); require(g.speedLevel==1,"speed pickup failed");
    g.gifts[0][0]=Repair; g.pickup(); require(g.health==3,"repair failed");
    g.hurt=0;
    if(!TANK) {
        g.map[0][1]=Floor; g.bombs.clear(); g.actionCooldown=0; g.action();
        require(g.bombs.size()==1,"bomb placement failed");
        require(g.canMove(center(0,0),16,true),"owner trapped in bomb");
        g.enemies.push_back({center(16,16),0,1,false,center(16,16),10});
        for(int i=0;i<80;++i) g.tick(STEP,1,false);
        require(g.player.p.x>100,"owner cannot step off bomb");
        require(!g.bombs.front().ownerPass,"bomb escape permission never expired");
        require(!g.canMove({40,25},16,true),"bomb reentry allowed");
        g.bombs.clear(); g.flames.clear(); g.map[0][2]=Brick; g.map[1][0]=Concrete;
        g.bombs.push_back({0,0,5,0}); g.detonate(0);
        require(g.map[0][2]==Floor,"blast did not destroy brick");
        require(g.danger(2,0) && !g.danger(3,0),"blast leaked through brick");
        require(!g.danger(0,1),"blast leaked through concrete");
        g.flames.clear(); g.bombs={{0,0,4,0},{1,0,2,2}}; g.detonate(0);
        require(g.bombs.front().fuse==0,"chain reaction failed");
        g.detonate(0); require(g.bombs.empty(),"chain bomb not removed");
    } else {
        g.map[0][1]=Armor; g.durability[0][1]=3;
        for(int i=0;i<3;++i) { g.shots.push_back({{25,25},{480,0},true,1,4}); g.updateShots(.15f); }
        require(g.map[0][1]==Floor,"armor must break after 3 hits");
        g.map[0][1]=Water; g.shots.push_back({{25,25},{480,0},true,1,4}); g.updateShots(.15f);
        require(!g.shots.empty(),"water blocked projectile");
        require(!g.canMove(center(1,0),16,true),"tank drove over water");
        g.map[0][1]=Concrete; g.shots.clear();
        g.shots.push_back({{25,25},{480,0},true,1,4}); g.updateShots(.15f);
        require(g.map[0][1]==Concrete && g.shots.empty(),"concrete did not stop bullet");
        Actor elite{center(2,0),0,0,true,center(2,0),0}; g.eliminate(elite);
        require(g.gifts[0][2]==Shield || g.gifts[0][2]==Rapid,"elite skill missing");
    }
    g.bombs.clear(); g.flames.clear(); g.shots.clear(); g.enemies.clear(); g.lost=false; g.won=false;
    g.tick(STEP,-1,false); require(g.won,"win condition failed");
    g.won=false; g.health=1; g.hurt=g.shield=0; g.damage(); require(g.lost,"loss condition failed");
    auto clearArena=[](Game& arena) {
        for(auto& row:arena.map) row.fill(Floor);
        for(auto& row:arena.durability) row.fill(1);
        for(auto& row:arena.gifts) row.fill(None);
        for(auto& row:arena.hidden) row.fill(None);
        arena.enemies.clear(); arena.bombs.clear(); arena.flames.clear(); arena.shots.clear();
        arena.particles.clear(); arena.rings.clear(); arena.popups.clear();
        arena.player.p=arena.player.previous=arena.player.legOrigin=center(16,16);
    };
    // A collider entering the edge of a flame is hit even before its center
    // crosses the tile border. This matches the collision used for solid tiles.
    Game flameEdge(7); clearArena(flameEdge); flameEdge.addFlame(3,0);
    require(!flameEdge.danger(2,0) && flameEdge.flameHits({140,25}),"flame body overlap missed");
    require(!flameEdge.flameHits({133,25}),"flame hit outside its radius");
    flameEdge.player.p={140,25};
    flameEdge.enemies.push_back({center(16,0),0,1,false,center(16,0),10});
    flameEdge.tick(STEP,-1,false);
    require(flameEdge.health==2,"flame edge did not damage the player");

    Game scoring(9); clearArena(scoring);
    Actor first{center(1,1),0,1,false,center(1,1),0};
    Actor second{center(2,1),0,1,false,center(2,1),0};
    scoring.eliminate(first); int firstScore=scoring.score;
    scoring.eliminate(first);
    require(scoring.kills==1 && scoring.score==firstScore,"enemy rewarded twice");
    scoring.eliminate(second);
    require(scoring.combo==2 && scoring.bestCombo==2 && scoring.score==350,"combo scoring incorrect");
    scoring.damage(); require(scoring.combo==0 && scoring.comboTime==0,"damage did not clear combo");
    scoring.tick(STEP,-1,false);
    require(scoring.won && scoring.timeBonus>0,"victory did not award a time bonus");
    int finalScore=scoring.score; float finalTime=scoring.elapsed; V finalPosition=scoring.player.p;
    scoring.action(); scoring.tick(1.f,1,true);
    require(scoring.score==finalScore && scoring.elapsed==finalTime && scoring.player.p==finalPosition,"result did not freeze gameplay");
    require(scoring.timeBonus>0 && scoring.score==finalScore,"time bonus awarded more than once");
    float popupLife=scoring.popups.front().life;
    scoring.updateEffects(.1f);
    require(scoring.popups.front().life<popupLife && scoring.score==finalScore && scoring.elapsed==finalTime,"result effects advanced gameplay");
    Game defeat(10); clearArena(defeat); defeat.health=1; defeat.damage();
    defeat.tick(1.f,1,true);
    require(defeat.lost && !defeat.won && defeat.elapsed==0 && defeat.timeBonus==0,"defeat advanced or became victory");

    Game effects(12); clearArena(effects);
    for(int i=0;i<1000;++i) { effects.burst(center(0,0),teal,40); effects.addScore(center(0,0),1); effects.fire(effects.player,true); }
    require(effects.particles.size()<=600 && effects.rings.size()<=64 && effects.popups.size()<=48 && effects.shots.size()<=96,"effects exceeded their performance bounds");
    require(effects.shotsFired==static_cast<int>(effects.shots.size()),"blocked shot counted as fired");
    require(effects.fireSerial==effects.shotsFired,"fire event counter included rejected projectiles");
    effects.updateEffects(2.f);
    require(effects.particles.empty() && effects.rings.empty() && effects.popups.empty(),"expired effects retained");
    Game randomA(77),randomB(77);
    randomA.burst(center(0,0),gold,500);
    for(int i=0;i<20;++i) require(randomA.random(1000)==randomB.random(1000),"graphics changed gameplay randomness");
    Game events(78); clearArena(events); events.speedLevel=3;
    events.gifts[16][16]=Speed; events.pickup();
    require(events.pickupSerial==1 && events.speedLevel==3,"capped upgrade omitted its pickup event");
    events.fireSerial=12; events.explosionSerial=9; events.reset();
    require(events.fireSerial==0 && events.explosionSerial==0 && events.pickupSerial==0,"new mission retained audio events");

    if(!TANK) {
        Game chain(15); clearArena(chain);
        chain.enemies.push_back({center(16,0),0,1,false,center(16,0),10});
        chain.map[0][2]=Brick;
        chain.bombs={{0,0,5,0},{1,0,5,2}};
        require(chain.threat(2,0) && !chain.threat(3,0),"blast preview ignored the first brick");
        chain.tick(STEP,-1,false);
        require(chain.bombs.empty() && chain.danger(2,0) && !chain.danger(3,0),"simultaneous blasts leaked through a destroyed brick");
        require(chain.bricksBroken==1 && chain.score==25,"chain destroyed or rewarded a brick twice");
        require(chain.explosionSerial==3,"chain explosions omitted or duplicated audio events");
    } else {
        Game aiming(16); clearArena(aiming); aiming.player.p=center(4,0);
        aiming.map[0][2]=Brick;
        require(aiming.aimAtPlayer(center(0,0))==-1,"enemy aimed through a brick");
        aiming.map[0][2]=Water;
        require(aiming.aimAtPlayer(center(0,0))==1,"water blocked enemy sight");
        aiming.map[0][2]=Concrete;
        require(aiming.aimAtPlayer(center(0,0))==-1,"enemy aimed through concrete");

        Game seam(17); clearArena(seam);
        seam.map[0][1]=seam.map[1][1]=Brick;
        seam.shots.push_back({{25,50},{480,0},true,1,4});
        seam.updateShots(.15f);
        require(seam.bricksBroken==1 && ((seam.map[0][1]==Brick)!=(seam.map[1][1]==Brick)),"one projectile damaged both tiles at a seam");
        Game hostile(18); clearArena(hostile);
        hostile.map[0][1]=Brick; hostile.hidden[0][1]=Shield;
        hostile.shots.push_back({{25,25},{300,0},false,1,4});
        hostile.updateShots(.15f);
        require(hostile.map[0][1]==Floor && hostile.gifts[0][1]==Shield,"enemy demolition failed to reveal a gift");
        require(hostile.score==0 && hostile.bricksBroken==0 && hostile.popups.empty(),"enemy demolition gave player credit");
        require(hostile.explosionSerial==1,"hostile demolition omitted its audio event");

        Game accuracy(19); clearArena(accuracy);
        accuracy.player.p=center(0,0); accuracy.player.direction=1;
        accuracy.enemies.push_back({center(1,0),0,1,false,center(1,0),10});
        accuracy.fire(accuracy.player,true); accuracy.shots.front().life=.09f;
        accuracy.updateShots(.2f);
        require(accuracy.shotsHit==1 && accuracy.shotsFired==1 && accuracy.kills==1,"projectile expiry discarded its final collision");
        accuracy.fire(accuracy.player,true);
        Actor adversary{{72,25},3,1,false,{72,25},0}; accuracy.fire(adversary,false);
        accuracy.updateShots(.1f);
        require(accuracy.shots.empty() && accuracy.shotsHit==1 && accuracy.shotsFired==2,"interception corrupted accuracy counts");
    }

    // Opposing bodies must be able to back out of a reserved corridor instead
    // of stacking or remaining stuck between grid centers.
    Game traffic(22); clearArena(traffic); traffic.shield=100;
    traffic.enemies.push_back({center(1,0),1,1,false,center(2,0),100});
    traffic.enemies.push_back({center(2,0),3,1,false,center(1,0),100});
    for(auto& e:traffic.enemies) e.legOrigin=e.previous=e.p;
    float movement=0;
    for(int i=0;i<600;++i) {
        V before=traffic.enemies.front().p;
        traffic.tick(STEP,-1,false); movement+=distance(before,traffic.enemies.front().p);
        require(distance(traffic.enemies[0].p,traffic.enemies[1].p)>=RADIUS*2-.01f,"enemy bodies overlapped in traffic");
    }
    require(movement>60,"enemy traffic failed to resume moving");
    for(unsigned seed=0;seed<9;++seed) {
        Game patrol(seed+100); patrol.difficulty=seed%3; patrol.reset(); patrol.shield=1000;
        std::array<float,6> travel{};
        for(int i=0;i<900;++i) {
            std::array<V,6> before{};
            for(std::size_t n=0;n<patrol.enemies.size();++n) before[n]=patrol.enemies[n].p;
            patrol.tick(STEP,-1,false);
            require(patrol.enemies.size()==6,"patrol unexpectedly lost an enemy");
            for(std::size_t n=0;n<patrol.enemies.size();++n) {
                const auto& e=patrol.enemies[n]; travel[n]+=distance(before[n],e.p);
                require(patrol.canMove(e.p,RADIUS,false),"enemy penetrated a barrier");
                for(std::size_t other=n+1;other<patrol.enemies.size();++other)
                    require(distance(e.p,patrol.enemies[other].p)>=RADIUS*2-.02f,"random patrol bodies overlapped");
            }
        }
        for(float traveled:travel) require(traveled>30,"random patrol permanently stalled");
    }
    // Exercise randomized gameplay, not just isolated collision formulas.
    for(unsigned seed=0;seed<12;++seed) {
        Game simulation(seed);
        for(int i=0;i<7200 && !simulation.won && !simulation.lost;++i) {
            if(i%90==0) simulation.action();
            simulation.tick(STEP,(i/150)%4,TANK);
            require(std::isfinite(simulation.player.p.x) && std::isfinite(simulation.player.p.y),"nonfinite movement");
            require(simulation.player.p.x>=RADIUS && simulation.player.p.x<=MAP-RADIUS,"player escaped horizontal bounds");
            require(simulation.player.p.y>=RADIUS && simulation.player.p.y<=MAP-RADIUS,"player escaped vertical bounds");
            for(int y=0;y<N;++y) for(int x=0;x<N;++x)
                if(simulation.map[y][x]!=Floor)
                    require(!Game::circleTile(simulation.player.p,RADIUS,x,y),"player penetrated barrier");
        }
    }
    std::cout << (TANK?"Tank Battle":"Bomberman") << ": all gameplay checks passed\n";
}

} // namespace arcade
