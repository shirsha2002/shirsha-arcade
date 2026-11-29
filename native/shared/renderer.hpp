#pragma once
#include "game.hpp"
#include <SFML/Graphics.hpp>
#include <array>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <string>

namespace arcade {

struct Presentation {
    bool started=false, paused=false, help=false, countdown=false;
    float countdownValue=0;
    int bestScore=0, difficulty=1;
    bool sound=true, preview=false, reducedMotion=false;
    float fps=60;
    V mouse={-1,-1};
    bool newRecord=false;
};

// All art is drawn at the same logical resolution as the collision model.
// Terrain is cached once and rebuilt only when a wall changes or breaks.
class Painter {
    sf::RenderTarget& window_;
    sf::RenderTarget* out_;
    sf::RenderTexture terrain_;
    sf::Font regular_, bold_;
    std::uint64_t terrainKey_=0;
    bool terrainReady_=false;
    bool batchingTerrain_=false;
    std::vector<sf::Vertex> terrainVertices_;
    const Presentation* presentation_=nullptr;
    float clock_=0;
    const C ink_{18,26,35}, panel_{27,38,48}, edge_{51,66,76};
    const C white_{239,244,236}, muted_{150,168,171}, faint_{97,121,129};
    const C cyan_{100,224,198}, amber_{244,185,105}, coral_{242,112,104};

    struct Button { std::string id,label; sf::FloatRect box; bool primary=false; };

    static C opacity(C c,int alpha) { c.a=static_cast<std::uint8_t>(std::clamp(alpha,0,255)); return c; }
    static C shade(C c,float amount) {
        return C(static_cast<std::uint8_t>(std::clamp(c.r*amount,0.f,255.f)),
                 static_cast<std::uint8_t>(std::clamp(c.g*amount,0.f,255.f)),
                 static_cast<std::uint8_t>(std::clamp(c.b*amount,0.f,255.f)),c.a);
    }
    static std::string number(int value,int digits=0) {
        std::ostringstream s; if(digits) s<<std::setw(digits)<<std::setfill('0'); s<<value; return s.str();
    }
    static std::string time(float seconds) {
        int t=std::max(0,static_cast<int>(seconds)); return number(t/60,2)+":"+number(t%60,2);
    }
    static const char* modeName(int d) { return d==0?"EXPLORER":d==2?"VETERAN":"ARCADE"; }
    static float clamp01(float f) { return std::clamp(f,0.f,1.f); }
    void batchFill(const std::vector<V>& points,C fill) {
        if(fill.a==0 || points.size()<3) return;
        for(std::size_t i=1;i+1<points.size();++i) {
            terrainVertices_.push_back({points[0],fill});
            terrainVertices_.push_back({points[i],fill});
            terrainVertices_.push_back({points[i+1],fill});
        }
    }
    void batchLine(V a,V b,float width,C fill) {
        V delta=b-a; float len=length(delta); if(len<.001f || width<=0) return;
        V normal=V{-delta.y,delta.x}*(width/(len*2.f));
        batchFill({a-normal,b-normal,b+normal,a+normal},fill);
    }
    void batchPolygon(const std::vector<V>& points,C fill,float outline,C stroke) {
        batchFill(points,fill);
        if(outline>0 && stroke.a>0) for(std::size_t i=0;i<points.size();++i)
            batchLine(points[i],points[(i+1)%points.size()],outline*2,stroke);
    }
    void rectangle(V p,V size,C fill,float outline=0,C stroke=sf::Color::Transparent) {
        if(batchingTerrain_) { batchPolygon({p,p+V{size.x,0},p+size,p+V{0,size.y}},fill,outline,stroke); return; }
        sf::RectangleShape s(size); s.setPosition(p); s.setFillColor(fill);
        if(outline) { s.setOutlineThickness(outline); s.setOutlineColor(stroke); } out_->draw(s);
    }
    void polygon(const std::vector<V>& points,C fill,float outline=0,C stroke=sf::Color::Transparent) {
        if(batchingTerrain_) { batchPolygon(points,fill,outline,stroke); return; }
        sf::ConvexShape s(points.size()); for(std::size_t i=0;i<points.size();++i) s.setPoint(i,points[i]);
        s.setFillColor(fill); s.setOutlineThickness(outline); s.setOutlineColor(stroke); out_->draw(s);
    }
    void round(V p,V size,float radius,C fill,float outline=0,C stroke=sf::Color::Transparent) {
        radius=std::min(radius,std::min(size.x,size.y)*.5f);
        sf::ConvexShape s(28); const std::array<V,4> c={V{size.x-radius,radius},V{size.x-radius,size.y-radius},V{radius,size.y-radius},V{radius,radius}};
        std::vector<V> points; if(batchingTerrain_) points.resize(28);
        for(int corner=0;corner<4;++corner) for(int k=0;k<7;++k) {
            float a=(-90.f+corner*90.f+k*15.f)*3.14159265f/180.f;
            V point=p+c[corner]+V{std::cos(a),std::sin(a)}*radius;
            if(batchingTerrain_) points[corner*7+k]=point; else s.setPoint(corner*7+k,point);
        }
        if(batchingTerrain_) { batchPolygon(points,fill,outline,stroke); return; }
        s.setFillColor(fill); s.setOutlineThickness(outline); s.setOutlineColor(stroke); out_->draw(s);
    }
    void circle(V p,float r,C fill,float outline=0,C stroke=sf::Color::Transparent,int count=32) {
        if(batchingTerrain_) {
            std::vector<V> points(static_cast<std::size_t>(count));
            for(int k=0;k<count;++k) { float a=(k*2.f/count-.5f)*3.14159265f; points[k]=p+V{std::cos(a),std::sin(a)}*r; }
            batchPolygon(points,fill,outline,stroke); return;
        }
        sf::CircleShape s(r,count); s.setOrigin({r,r}); s.setPosition(p); s.setFillColor(fill);
        s.setOutlineThickness(outline); s.setOutlineColor(stroke); out_->draw(s);
    }
    void ellipse(V p,V radius,C fill) {
        sf::CircleShape s(1.f,32); s.setOrigin({1,1}); s.setPosition(p); s.setScale(radius); s.setFillColor(fill); out_->draw(s);
    }
    void line(V a,V b,float width,C fill) {
        if(batchingTerrain_) { batchLine(a,b,width,fill); return; }
        V delta=b-a; float len=length(delta); if(len<.001f) return;
        sf::RectangleShape s({len,width}); s.setOrigin({0,width*.5f}); s.setPosition(a);
        s.setRotation(sf::degrees(std::atan2(delta.y,delta.x)*180.f/3.14159265f)); s.setFillColor(fill); out_->draw(s);
    }
    void glow(V p,float radius,C color) {
        for(int i=3;i>=1;--i) circle(p,radius*(1.f+i*.3f),opacity(color,5+4*(3-i)));
    }
    void txt(const std::string& value,V p,unsigned size,C color,bool strong=false,bool centered=false) {
        sf::Text t(strong?bold_:regular_,value,size); t.setFillColor(color);
        auto b=t.getLocalBounds(); if(centered) t.setOrigin({b.position.x+b.size.x*.5f,b.position.y+b.size.y*.5f});
        else t.setOrigin({b.position.x, b.position.y});
        t.setPosition(p); out_->draw(t);
    }
    void txtFit(const std::string& value,V p,float width,unsigned size,C color,bool strong=false) {
        sf::Text t(strong?bold_:regular_,value,size); auto b=t.getLocalBounds();
        t.setFillColor(color); t.setOrigin(b.position); t.setPosition(p);
        float scale=std::min(1.f,width/std::max(1.f,b.size.x)); t.setScale({scale,scale}); out_->draw(t);
    }
    void label(const std::string& s,V p,C c=sf::Color(150,168,171)) { txt(s,p,12,c,true); }
    void divider(V p,float w) { rectangle(p,{w,1},opacity(edge_,190)); }
    void card(V p,V size) {
        round(p+V{0,5},size,17,opacity(sf::Color::Black,50));
        round(p,size,17,panel_,1,edge_); line(p+V{18,1},p+V{size.x-18,1},1,opacity(white_,12));
    }
    void bar(V p,V size,float amount,C color) {
        round(p,size,size.y*.5f,C(14,23,30));
        float w=size.x*clamp01(amount); if(w>1) round(p,{w,size.y},size.y*.5f,color);
    }
    void keycap(const std::string& value,V p,float w=39) {
        round(p+V{0,3},{w,30},6,C(13,22,29)); round(p,{w,28},6,C(48,64,73),1,C(73,89,94));
        txt(value,p+V{w*.5f,14},13,white_,true,true);
    }
    void heart(V p,float scale,C color) {
        polygon({p+V{0,4}*scale,p+V{-8,-3}*scale,p+V{-8,-8}*scale,p+V{-4,-11}*scale,
                 p+V{0,-7}*scale,p+V{4,-11}*scale,p+V{8,-8}*scale,p+V{8,-3}*scale},color);
    }
    void bolt(V p,float s,C color) {
        polygon({p+V{1,-12}*s,p+V{-8,2}*s,p+V{-1,2}*s,p+V{-3,12}*s,p+V{9,-3}*s,p+V{2,-3}*s},color);
    }
    void shieldIcon(V p,float s,C color) {
        polygon({p+V{-9,-10}*s,p+V{9,-10}*s,p+V{8,3}*s,p+V{0,11}*s,p+V{-8,3}*s},color);
        line(p+V{0,-6}*s,p+V{0,5}*s,2*s,shade(color,.52f));
    }
    void cross(V p,float s,C color) {
        round(p+V{-3,-10}*s,{6*s,20*s},2*s,color); round(p+V{-10,-3}*s,{20*s,6*s},2*s,color);
    }
    void giftIcon(Gift gift,V p,float scale=1,bool plate=true) {
        C col=(gift==Repair?coral_:gift==Shield || (TANK && gift==Capacity)?cyan_:amber_);
        if(plate) {
            ellipse(p+V{0,17}*scale,{18*scale,7*scale},opacity(sf::Color::Black,95));
            glow(p,19*scale,col); round(p+V{-18,-18}*scale,{36*scale,36*scale},10*scale,C(29,49,53),1.5f*scale,col);
            line(p+V{-11,-14}*scale,p+V{11,-14}*scale,1*scale,opacity(white_,100));
        }
        if(gift==Speed || gift==Rapid || (TANK && gift==Range)) bolt(p,.9f*scale,col);
        else if(gift==Shield || (TANK && gift==Capacity)) shieldIcon(p,.8f*scale,col);
        else if(gift==Repair) cross(p,.8f*scale,col);
        else if(gift==Capacity) {
            circle(p+V{-5,2}*scale,6*scale,col); circle(p+V{6,-4}*scale,6*scale,col);
            line(p+V{0,-8}*scale,p+V{2,-13}*scale,2*scale,col);
        } else {
            line(p+V{-11,0}*scale,p+V{11,0}*scale,3*scale,col);
            line(p+V{0,-11}*scale,p+V{0,11}*scale,3*scale,col); circle(p,4*scale,white_);
        }
    }

    std::uint64_t signature(const Game& g) const {
        std::uint64_t h=1469598103934665603ULL;
        for(int y=0;y<N;++y) for(int x=0;x<N;++x) { h^=static_cast<unsigned>(g.map[y][x])*4+g.durability[y][x]; h*=1099511628211ULL; }
        return h;
    }
    void ground(int x,int y) {
        V p{static_cast<float>(x*TILE),static_cast<float>(y*TILE)};
        unsigned noise=static_cast<unsigned>((x*71+y*193+37)%11);
        C base=TANK?C(72+noise/3,77+noise/3,64+noise/3):C(73+noise/3,88+noise/3,72+noise/3);
        rectangle(p,{50,50},shade(base,.65f)); rectangle(p+V{1,1},{48,48},base);
        line(p+V{2,2},p+V{47,2},1,shade(base,1.12f)); line(p+V{2,2},p+V{2,47},1,shade(base,1.1f));
        line(p+V{3,47},p+V{47,47},1,shade(base,.83f));
        for(int i=0;i<5;++i) {
            float dx=5.f+static_cast<float>((x*17+y*23+i*13)%39),dy=5.f+static_cast<float>((x*29+y*11+i*7)%39);
            rectangle(p+V{dx,dy},{i%2?2.f:1.f,1},opacity(shade(base,.59f),115));
        }
        if((x+y*3)%7==0) {
            line(p+V{4,41},p+V{8,39},1,C(74,100,66)); line(p+V{7,43},p+V{11,40},1,C(83,109,70));
        }
        if(TANK && (x+y)%4==0) {
            rectangle(p+V{15,9},{3,9},opacity(C(41,47,38),24)); rectangle(p+V{31,28},{3,9},opacity(C(41,47,38),24));
        }
    }
    void masonry(int x,int y,Tile tile,int durability) {
        V p{static_cast<float>(x*TILE),static_cast<float>(y*TILE)};
        rectangle(p+V{2,5},{48,45},opacity(sf::Color::Black,130));
        if(tile==Concrete) {
            rectangle(p,{50,50},C(51,62,60)); rectangle(p+V{1,1},{48,43},C(132,144,126));
            rectangle(p+V{4,4},{42,36},C(152,160,143));
            polygon({p+V{1,1},p+V{49,1},p+V{46,4},p+V{4,4}},C(193,197,174));
            polygon({p+V{1,1},p+V{4,4},p+V{4,40},p+V{1,44}},C(169,179,157));
            polygon({p+V{4,40},p+V{46,40},p+V{49,44},p+V{1,44}},C(92,108,98));
            rectangle(p+V{1,44},{48,5},C(78,94,89));
            line(p+V{8,9},p+V{40,9},1,C(173,182,162));
            line(p+V{8,35},p+V{40,35},1,C(130,142,127));
            circle(p+V{10,14},1,C(125,139,122)); circle(p+V{36,26},1,C(172,178,160));
            if((x+y)%6==0) { line(p+V{19,4},p+V{22,14},1,C(122,137,121)); line(p+V{22,14},p+V{18,18},1,C(122,137,121)); }
        } else if(tile==Brick) {
            rectangle(p,{50,49},C(77,54,40));
            for(int row=0;row<3;++row) {
                int cut=row%2?17:28;
                C b=(x+y+row)%2?C(173,119,74):C(184,127,79);
                rectangle(p+V{1,1.f+row*15},{static_cast<float>(cut-2),13},b);
                rectangle(p+V{static_cast<float>(cut+1),1.f+row*15},{static_cast<float>(48-cut),13},shade(b,.97f));
                line(p+V{2,2.f+row*15},p+V{static_cast<float>(cut-2),2.f+row*15},1,C(223,165,111));
                line(p+V{static_cast<float>(cut+2),2.f+row*15},p+V{47,2.f+row*15},1,C(216,155,100));
                line(p+V{2,13.f+row*15},p+V{47,13.f+row*15},1,C(131,84,52));
            }
            rectangle(p+V{1,46},{48,3},C(105,74,47));
            if((x+y)%3==0) { line(p+V{33,5},p+V{31,12},1,C(132,84,51)); line(p+V{8,33},p+V{12,37},1,C(141,91,55)); }
        } else if(tile==Armor) {
            rectangle(p,{50,50},C(43,48,43)); round(p+V{2,2},{46,44},4,C(103,112,93));
            round(p+V{7,7},{36,31},3,C(72,87,78),1,C(148,152,124));
            for(int q=0;q<4;++q) { V r=p+V{q%2?42.f:7.f,q/2?38.f:8.f}; circle(r,2.2f,C(36,49,44)); circle(r+V{-.5f,-.7f},1.1f,C(187,192,153)); }
            line(p+V{14,15},p+V{36,15},2,C(51,65,58)); line(p+V{14,20},p+V{36,20},2,C(51,65,58));
            line(p+V{14,25},p+V{36,25},2,C(51,65,58));
            rectangle(p+V{7,40},{36,4},C(48,61,54));
            for(int k=0;k<3;++k) rectangle(p+V{17.f+k*7,33},{4,3},k<durability?amber_:C(44,55,49));
            if(durability<3) { line(p+V{30,8},p+V{25,18},2,C(41,54,49)); line(p+V{25,18},p+V{32,23},2,C(41,54,49)); }
            if(durability<2) { line(p+V{10,28},p+V{19,22},2,C(36,49,44)); line(p+V{19,22},p+V{27,32},2,C(36,49,44)); }
        } else if(tile==Water) {
            rectangle(p,{50,50},C(39,66,63)); rectangle(p+V{2,2},{46,46},C(41,91,102));
            line(p+V{2,2},p+V{47,2},2,C(31,62,68)); line(p+V{2,2},p+V{2,47},2,C(31,62,68));
        }
    }
    void ensureTerrain(const Game& g) {
        auto key=signature(g); if(terrainReady_ && key==terrainKey_) return;
        if(!terrainReady_ && !terrain_.resize({MAP,MAP})) throw std::runtime_error("Cannot create arena render texture");
        sf::RenderTarget* save=out_; out_=&terrain_; terrain_.clear(C(44,54,44));
        terrainVertices_.clear(); terrainVertices_.reserve(70000); batchingTerrain_=true;
        for(int y=0;y<N;++y) for(int x=0;x<N;++x) ground(x,y);
        // Soft contact shadows fall onto free lanes, never beyond a wall's face.
        for(int y=0;y<N;++y) for(int x=0;x<N;++x) {
            if(g.map[y][x]==Floor || g.map[y][x]==Water) continue;
            V p{x*50.f,y*50.f};
            if(inside(x+1,y) && g.map[y][x+1]==Floor) {
                rectangle(p+V{50,5},{3,45},opacity(sf::Color::Black,42));
                rectangle(p+V{53,9},{2,41},opacity(sf::Color::Black,20));
            }
            if(inside(x,y+1) && g.map[y+1][x]==Floor) {
                rectangle(p+V{4,50},{46,3},opacity(sf::Color::Black,59));
                rectangle(p+V{7,53},{43,3},opacity(sf::Color::Black,26));
            }
        }
        for(int y=0;y<N;++y) for(int x=0;x<N;++x) if(g.map[y][x]!=Floor) masonry(x,y,g.map[y][x],g.durability[y][x]);
        batchingTerrain_=false;
        out_->draw(terrainVertices_.data(),terrainVertices_.size(),sf::PrimitiveType::Triangles);
        // A cached, gentle light gradient gives the arena natural depth.
        sf::VertexArray light(sf::PrimitiveType::Triangles,6);
        const std::array<V,6> corners={V{0,0},V{MAP,0},V{MAP,MAP},V{0,0},V{MAP,MAP},V{0,MAP}};
        const std::array<C,6> colors={C(236,214,152,18),C(18,34,29,9),C(9,24,23,33),C(236,214,152,18),C(9,24,23,33),C(12,26,23,18)};
        for(std::size_t i=0;i<6;++i) { light[i].position=corners[i]; light[i].color=colors[i]; }
        out_->draw(light);
        terrain_.display(); out_=save; terrainKey_=key; terrainReady_=true;
    }
    void water(V p,float phase) {
        for(int k=0;k<3;++k) {
            float wave=std::sin(clock_*1.4f+phase+k*2.1f)*3;
            float x=7.f+std::sin(clock_*.8f+phase+k)*4,y=10.f+k*13;
            line(p+V{x,y},p+V{x+10,y+wave},1.2f,opacity(C(148,204,195),75));
            line(p+V{x+10,y+wave},p+V{x+22,y},1.2f,opacity(C(148,204,195),75));
        }
        rectangle(p+V{3,45},{44,2},opacity(C(127,174,151),50));
    }
    // Body and turret are independent, so a tank can steer and aim at once.
    void tank(V p,int direction,int turret,bool friendly,bool elite,int hp,float scale=1,bool moving=false) {
        C base=friendly?C(66,158,140):elite?C(191,147,70):C(169,88,66);
        auto orient=[&](V v,int d) { switch(d%4) { case 0:return V{v.x,v.y};case 1:return V{-v.y,v.x};case 2:return V{-v.x,-v.y};default:return V{v.y,-v.x}; } };
        auto point=[&](V v,int d) { return p+orient(v,d)*scale; };
        auto box=[&](V pos,V size,C col,int d) {
            polygon({point(pos,d),point(pos+V{size.x,0},d),point(pos+size,d),point(pos+V{0,size.y},d)},col);
        };
        ellipse(p+V{2,8}*scale,{22*scale,18*scale},opacity(sf::Color::Black,100));
        float tread=moving && !presentation_->reducedMotion?std::fmod(clock_*22.f,5.f):0.f;
        for(int side : {-1,1}) {
            box({side<0?-20.f:12.f,-19},{8,39},C(21,30,28),direction);
            box({side<0?-19.f:13.f,-18},{6,36},C(49,58,48),direction);
            for(int k=0;k<7;++k) {
                float y=-16.f+k*5+tread; if(y>17) y-=35;
                box({side<0?-19.f:13.f,y},{6,2.5f},C(112,117,91),direction);
            }
            box({side<0?-20.f:12.f,-20},{8,3},C(149,155,117),direction);
        }
        box({-13,-17},{26,34},shade(base,.65f),direction);
        box({-11,-16},{22,29},base,direction);
        box({-10,-15},{20,3},shade(base,1.37f),direction);
        box({-11,10},{22,4},shade(base,.75f),direction);
        box({-7,6},{14,5},shade(base,.57f),direction);
        for(int k=0;k<3;++k) box({-6.f+k*4,7},{2,3},shade(base,.35f),direction);
        box({-11,-13},{3,5},C(241,222,162),direction); box({8,-13},{3,5},C(241,222,162),direction);
        box({-10,14},{4,2},C(200,82,62),direction); box({6,14},{4,2},C(200,82,62),direction);
        int aim=turret<0?direction:turret;
        circle(p+V{1,3}*scale,12*scale,C(28,44,40));
        polygon({point({-9,-8},aim),point({7,-9},aim),point({11,-2},aim),point({9,9},aim),point({-9,9},aim),point({-11,1},aim)},shade(base,1.12f));
        box({-3,-28},{6,24},C(29,48,43),aim); box({-2,-27},{4,22},shade(base,1.32f),aim);
        box({-4,-29},{8,5},C(32,45,38),aim); box({-3,-29},{6,1.5f},C(195,201,165),aim);
        circle(p,5*scale,shade(base,.65f)); circle(p+V{-1,-1}*scale,3.5f*scale,shade(base,1.4f));
        if(elite) { circle(p,2*scale,amber_); box({-7,5},{14,2},C(236,198,111),aim); }
        if(friendly) { line(point({-5,5},aim),point({5,5},aim),2*scale,C(209,243,214)); circle(point({-8,1},aim),1.5f*scale,cyan_); }
        if(scale<1.5f && !friendly) for(int k=0;k<(elite?3:1);++k) round(p+V{-((elite?3:1)*7.f-2)*.5f+k*7,27},{5,3},1,k<hp?(elite?amber_:coral_):C(58,55,40));
    }
    void bomber(V p,int direction,bool friendly,bool elite,int hp,float scale=1) {
        float bounce=presentation_ && presentation_->reducedMotion?0:std::sin(clock_*8+p.x*.03f)*.8f;
        C body=friendly?C(110,191,165):elite?C(219,168,88):C(206,119,80);
        ellipse(p+V{1,18}*scale,{18*scale,7*scale},opacity(sf::Color::Black,100));
        p.y+=bounce*scale;
        round(p+V{-13,10}*scale,{11*scale,10*scale},4*scale,shade(body,.45f));
        round(p+V{2,10}*scale,{11*scale,10*scale},4*scale,shade(body,.45f));
        round(p+V{-16,-2}*scale,{32*scale,17*scale},7*scale,shade(body,.8f));
        round(p+V{-11,-2}*scale,{22*scale,16*scale},5*scale,body);
        round(p+V{-20,0}*scale,{8*scale,9*scale},4*scale,C(229,194,133));
        round(p+V{12,0}*scale,{8*scale,9*scale},4*scale,C(229,194,133));
        circle(p+V{0,-8}*scale,17*scale,C(30,51,45));
        circle(p+V{0,-10}*scale,16*scale,friendly?C(205,225,186):body);
        circle(p+V{-3,-14}*scale,10*scale,opacity(white_,29));
        round(p+V{-13,-17}*scale,{26*scale,17*scale},7*scale,C(26,44,45));
        round(p+V{-11,-15}*scale,{22*scale,13*scale},5*scale,C(72,111,107));
        float eye=direction==1?2.f:direction==3?-2.f:0.f;
        if(direction==0) {
            line(p+V{-8,-12}*scale,p+V{8,-12}*scale,2*scale,C(130,167,142));
            line(p+V{-8,-8}*scale,p+V{8,-8}*scale,2*scale,C(47,79,70));
        } else {
            round(p+V{-7+eye,-12}*scale,{4*scale,7*scale},2*scale,white_);
            round(p+V{3+eye,-12}*scale,{4*scale,7*scale},2*scale,white_);
            if(!friendly) {
                line(p+V{-9+eye,-14}*scale,p+V{-3+eye,-12}*scale,2*scale,C(248,195,119));
                line(p+V{9+eye,-14}*scale,p+V{3+eye,-12}*scale,2*scale,C(248,195,119));
            }
        }
        line(p+V{-9,-21}*scale,p+V{9,-21}*scale,2*scale,opacity(white_,120));
        round(p+V{-8,3}*scale,{16*scale,5*scale},2*scale,C(34,64,55));
        circle(p+V{0,5}*scale,2*scale,friendly?cyan_:amber_);
        circle(p+V{0,-28}*scale,3*scale,body); line(p+V{0,-28}*scale,p+V{0,-24}*scale,3*scale,body);
        if(!friendly && scale<1.5f) circle(p+V{0,26},2.5f,coral_);
        (void)elite; (void)hp;
    }
    V interpolated(const Actor& a,const Game* previous,bool player,float alpha) const {
        if(!previous) return a.p;
        const Actor* older=nullptr;
        if(player) older=&previous->player;
        else for(const auto& e:previous->enemies) if(e.id==a.id) { older=&e; break; }
        if(!older || distance(older->p,a.p)>60) return a.p;
        return older->p+(a.p-older->p)*clamp01(alpha);
    }
    void arena(const Game& g,const Game* previous,float alpha) {
        card({OX-11.f,OY-11.f},{MAP+22.f,MAP+22.f});
        rectangle({OX-3.f,OY-3.f},{MAP+6.f,MAP+6.f},C(14,27,29));
        ensureTerrain(g); sf::Sprite terrain(terrain_.getTexture()); terrain.setPosition({static_cast<float>(OX),static_cast<float>(OY)}); out_->draw(terrain);
        for(int y=0;y<N;++y) for(int x=0;x<N;++x) {
            V p{OX+x*50.f,OY+y*50.f};
            if(g.map[y][x]==Water) water(p,x+y*1.7f);
            if(!TANK && presentation_->preview && g.threat(x,y) && !g.danger(x,y)) {
                rectangle(p+V{2,2},{46,46},opacity(amber_,28));
                line(p+V{5,5},p+V{16,5},2,opacity(amber_,110)); line(p+V{5,5},p+V{5,16},2,opacity(amber_,110));
                line(p+V{45,45},p+V{34,45},2,opacity(amber_,110)); line(p+V{45,45},p+V{45,34},2,opacity(amber_,110));
            }
            if(g.gifts[y][x]!=None) {
                float bob=presentation_->reducedMotion?0:std::sin(clock_*3+x+y)*2;
                giftIcon(g.gifts[y][x],p+V{25,25+bob},.95f);
            }
        }
        for(const auto& b:g.bombs) {
            V p=V{static_cast<float>(OX),static_cast<float>(OY)}+center(b.x,b.y);
            float pulse=presentation_->reducedMotion?0:std::sin(clock_*(b.fuse<.65f?24.f:10.f));
            float r=14.f+pulse*.6f; C color=b.fuse<.65f?coral_:amber_;
            ellipse(p+V{2,13},{17,7},opacity(sf::Color::Black,130)); glow(p,18,color);
            circle(p,r,C(27,35,37),2,C(117,119,91)); circle(p+V{-4,-4},5,C(72,83,73));
            line(p+V{4,-12},p+V{8,-18},3,C(206,167,113)); line(p+V{8,-18},p+V{13,-16},2,C(206,167,113));
            circle(p+V{13,-16},2.5f,color); circle(p+V{13,-16},1,white_); circle(p,3,color);
            bar(p+V{-17,21},{34,3},b.fuse/2.3f,color);
        }
        for(const auto& a:g.enemies) {
            V p=interpolated(a,previous,false,alpha)+V{static_cast<float>(OX),static_cast<float>(OY)};
            if(TANK) tank(p,a.direction,a.turret,false,a.elite,a.hp,1.f,distance(a.p,a.target)>.1f); else bomber(p,a.direction,false,a.elite,a.hp);
        }
        V player=interpolated(g.player,previous,true,alpha)+V{static_cast<float>(OX),static_cast<float>(OY)};
        if(g.shield>0 || g.hurt>0) {
            float phase=presentation_->reducedMotion?1.f:.8f+.2f*std::sin(clock_*9);
            glow(player,28,cyan_); circle(player,27,opacity(cyan_,static_cast<int>(18*phase)),1.5f,opacity(cyan_,static_cast<int>(150*phase)));
            circle(player,31,sf::Color::Transparent,1,opacity(cyan_,40));
        }
        bool flash=g.hurt>0 && !presentation_->reducedMotion && static_cast<int>(clock_*12)%2;
        bool playerMoving=previous && distance(previous->player.p,g.player.p)>.001f;
        if(!flash) { if(TANK) tank(player,g.player.direction,g.player.turret,true,false,g.health,1.f,playerMoving); else bomber(player,g.player.direction,true,false,g.health); }
        // Tiny identification brackets stay outside the actual collision radius.
        line(player+V{-23,17},player+V{-23,23},1.5f,cyan_); line(player+V{-23,23},player+V{-17,23},1.5f,cyan_);
        line(player+V{23,17},player+V{23,23},1.5f,cyan_); line(player+V{23,23},player+V{17,23},1.5f,cyan_);
        for(const auto& shot:g.shots) {
            V position=previous?shot.previous+(shot.p-shot.previous)*clamp01(alpha):shot.p;
            V p=position+V{static_cast<float>(OX),static_cast<float>(OY)};
            V v=shot.v/length(shot.v); C color=shot.friendly?cyan_:amber_;
            line(p-v*14.f,p,5,opacity(color,55)); line(p-v*8.f,p,2.5f,color); circle(p,3,white_); glow(p,4,color);
        }
        for(const auto& f:g.flames) {
            V p=V{static_cast<float>(OX),static_cast<float>(OY)}+center(f.x,f.y); float fade=clamp01(f.life/.65f);
            rectangle(p-V{24,24},{48,48},opacity(C(249,133,64),static_cast<int>(100*fade)));
            glow(p,19,amber_); circle(p,12+fade*8,opacity(C(250,166,65),static_cast<int>(190*fade)),0,{},12);
            circle(p,7+fade*6,opacity(C(255,232,157),static_cast<int>(225*fade)),0,{},10);
        }
        for(const auto& r:g.rings) {
            float fade=clamp01(r.life/r.total); V p=r.p+V{static_cast<float>(OX),static_cast<float>(OY)};
            circle(p,8+(1-fade)*31,sf::Color::Transparent,2.5f*fade+.5f,opacity(r.color,static_cast<int>(170*fade)));
        }
        if(!presentation_->reducedMotion) for(const auto& particle:g.particles) {
            float fade=clamp01(particle.life/particle.total); V p=particle.p+V{static_cast<float>(OX),static_cast<float>(OY)};
            circle(p,particle.radius*(.25f+.75f*fade),opacity(particle.color,static_cast<int>(245*fade)),0,{},8);
        }
        for(const auto& popup:g.popups) {
            float fade=clamp01(popup.life/popup.total); V p=popup.p+V{static_cast<float>(OX),static_cast<float>(OY)-18-(1-fade)*18};
            txt("+"+number(popup.value),p+V{1,1},16,opacity(ink_,static_cast<int>(255*fade)),true,true);
            txt("+"+number(popup.value),p,16,opacity(white_,static_cast<int>(255*fade)),true,true);
        }
        // Fine rails visually close the playfield exactly at its collision bounds.
        line({OX-2.f,OY-2.f},{OX+MAP+2.f,OY-2.f},2,C(113,143,128));
        line({OX-2.f,OY+MAP+2.f},{OX+MAP+2.f,OY+MAP+2.f},2,C(32,62,57));
    }
    void header(const Game& g,const Presentation& p) {
        round({40,29},{52,52},14,C(39,67,65),1,C(74,124,110));
        if(TANK) tank({66,55},0,0,true,false,3,.8f); else bomber({66,55},2,true,false,3,.8f);
        txt(TANK?"IRON FRONT":"EMBER MAZE",{109,32},31,white_,true);
        txt(TANK?"TACTICAL TANK BATTLE":"EXPLOSIVE MAZE ARCADE",{111,77},12,muted_,true);
        round({555,35},{116,28},14,C(41,57,59),1,C(69,88,82)); txt(modeName(p.difficulty),{613,49},11,amber_,true,true);
        label("MISSION CLOCK",{936,35}); txt(time(g.elapsed),{936,56},27,white_,true);
        round({1126,34},{123,43},12,C(35,53,54),1,C(56,82,77)); circle({1145,55},3,cyan_);
        txt(p.paused?"PAUSED":p.started?"LIVE MISSION":"READY",{1160,48},12,cyan_,true);
        divider({40,110},1360); label(TANK?"SECTOR 04 / THE OLD FOUNDRY":"SECTOR 04 / THE OVERGROWN COURTYARD",{40,120},faint_);
        txt("ELIMINATE ALL HOSTILES",{650,120},11,faint_,true);
    }
    void hud(const Game& g,const Presentation& p) {
        constexpr float x=924,w=476;
        card({x,142},{w,162}); label("MISSION SCORE",{x+22,162});
        txt(number(g.score,6),{x+20,188},44,white_,true);
        label("PERSONAL BEST",{x+306,166}); txt(number(std::max(p.bestScore,g.score),6),{x+306,191},24,amber_,true);
        divider({x+22,245},w-44); label(g.combo>1?"COMBO x"+number(g.combo):"CHAIN YOUR ELIMINATIONS",{x+22,262},g.combo>1?amber_:muted_);
        txt("BEST x"+number(g.bestCombo),{x+w-91,262},12,muted_,true); bar({x+22,285},{w-44,4},g.comboTime/4.5f,amber_);

        card({x,320},{w,124}); label("OBJECTIVE",{x+22,340});
        txt("CLEAR THE SECTOR",{x+22,362},21,white_,true);
        txt(number(static_cast<int>(g.enemies.size())),{x+380,344},39,coral_,true);
        txt("REMAINING",{x+350,395},11,muted_,true);
        for(int k=0;k<6;++k) {
            V pt{x+31+k*48.f,411}; circle(pt,8,k<g.kills?cyan_:C(48,63,65));
            if(k<g.kills) { line(pt+V{-3,0},pt+V{-1,3},1.5f,ink_); line(pt+V{-1,3},pt+V{4,-3},1.5f,ink_); }
            else circle(pt,3,coral_);
        }

        card({x,460},{w,208}); label(TANK?"VEHICLE & LOADOUT":"VITALS & LOADOUT",{x+22,481});
        for(int k=0;k<3;++k) { V pt{x+34+k*33.f,528}; heart(pt,1.3f,k<g.health?coral_:C(64,65,62)); }
        txt(number(g.health)+" / 3",{x+139,513},18,white_,true); txt("HULL INTEGRITY",{x+284,519},11,muted_,true);
        divider({x+22,551},w-44);
        if(TANK) {
            label("FIRE CONTROL",{x+22,568}); txt(g.rapid>0?"OVERDRIVE":"PRECISION CANNON",{x+206,566},15,g.rapid>0?amber_:white_,true);
            label("ACCURACY",{x+22,597}); int accuracy=g.shotsFired?std::min(100,g.shotsHit*100/g.shotsFired):0;
            txt(number(accuracy)+"%",{x+206,594},17,white_,true); txt(number(g.shotsHit)+" HITS / "+number(g.shotsFired)+" SHOTS",{x+285,599},11,muted_);
        } else {
            label("BLAST RANGE",{x+22,568}); txt(number(g.range)+" TILES",{x+206,566},15,white_,true);
            label("BOMB CAPACITY",{x+22,597}); txt(number(g.capacity)+" SLOTS",{x+206,594},15,white_,true);
            for(int k=0;k<g.capacity;++k) circle({x+305+k*19.f,603},5,k<static_cast<int>(g.bombs.size())?amber_:C(51,77,70));
        }
        label("MOVE SPEED",{x+22,628}); txt(g.speedLevel?"LEVEL "+number(g.speedLevel+1):"STANDARD",{x+206,625},15,white_,true);
        for(int k=0;k<4;++k) rectangle({x+347+k*18.f,632},{12,7},k<=g.speedLevel?cyan_:C(52,68,66));

        card({x,684},{w,114}); label("ACTIVE SYSTEMS",{x+22,704});
        shieldIcon({x+30,745},.75f,g.shield>0?cyan_:faint_); label("SHIELD",{x+50,731});
        txt(g.shield>0?number(static_cast<int>(std::ceil(g.shield)))+"s":"OFFLINE",{x+160,732},12,g.shield>0?cyan_:muted_,true);
        bar({x+50,754},{160,5},g.shield/10,cyan_);
        bolt({x+265,745},.75f,g.rapid>0?amber_:faint_); label(TANK?"OVERDRIVE":"PROTECTION",{x+283,731});
        float status=TANK?g.rapid:g.hurt; txt(status>0?number(static_cast<int>(std::ceil(status)))+"s":"OFFLINE",{x+389,732},12,status>0?amber_:muted_,true);
        bar({x+283,754},{160,5},status/(TANK?10.f:1.6f),amber_);
        if(g.noticeTime>0 && !g.notice.empty()) {
            float alpha=clamp01(g.noticeTime/.3f); circle({x+25,780},2,opacity(cyan_,static_cast<int>(255*alpha)));
            txtFit(g.notice,{x+35,774},w-57,12,opacity(white_,static_cast<int>(255*alpha)));
        }

        card({x,814},{w,178}); label("TACTICAL OVERVIEW",{x+22,835});
        keycap("WASD",{x+22,866},60); txt("Move",{x+93,874},14,white_);
        keycap("SPACE",{x+22,908},60); txt(TANK?"Fire cannon":"Place bomb",{x+93,916},14,white_);
        txt(TANK?"Gold tanks carry upgrades.":"Blasts also damage you.",{x+22,958},12,muted_);
        constexpr float mini=7.4f; V mp{x+319,839};
        round(mp-V{7,7},{N*mini+14,N*mini+14},8,C(16,28,32),1,edge_);
        sf::VertexArray miniTiles(sf::PrimitiveType::Triangles,N*N*6);
        for(int yy=0;yy<N;++yy) for(int xx=0;xx<N;++xx) {
            C col=g.map[yy][xx]==Concrete?C(113,128,109):g.map[yy][xx]==Brick?C(149,103,67):g.map[yy][xx]==Armor?C(158,151,106):g.map[yy][xx]==Water?C(61,110,116):C(40,61,53);
            V tile=mp+V{xx*mini,yy*mini}; float size=mini-1;
            const std::array<V,6> v={tile,tile+V{size,0},tile+V{size,size},tile,tile+V{size,size},tile+V{0,size}};
            for(std::size_t k=0;k<6;++k) { auto& vertex=miniTiles[(yy*N+xx)*6+k]; vertex.position=v[k]; vertex.color=col; }
        }
        out_->draw(miniTiles);
        for(int yy=0;yy<N;++yy) for(int xx=0;xx<N;++xx) {
            if(g.gifts[yy][xx]!=None) circle(mp+V{(xx+.5f)*mini,(yy+.5f)*mini},1.5f,amber_);
        }
        for(const auto& e:g.enemies) circle(mp+e.p*(mini/TILE),2.5f,e.elite?amber_:coral_);
        circle(mp+g.player.p*(mini/TILE),3.5f,ink_); circle(mp+g.player.p*(mini/TILE),2.5f,cyan_);
        circle(mp+g.player.p*(mini/TILE),5,sf::Color::Transparent,1,opacity(cyan_,110));
        txt("YOU",{x+320,973},9,cyan_,true); txt("HOSTILE",{x+371,973},9,coral_,true);

        keycap("ESC",{40,1008},40); txt("Pause",{89,1014},13,muted_);
        keycap("H",{173,1008},30); txt("Field manual",{212,1014},13,muted_);
        keycap("M",{345,1008},30); txt(p.sound?"Sound on":"Sound off",{384,1014},13,muted_);
        if(!TANK) { keycap("B",{518,1008},30); txt(p.preview?"Blast preview on":"Blast preview off",{557,1014},13,p.preview?amber_:muted_); }
        txt(number(static_cast<int>(std::round(p.fps)))+" FPS",{1339,1016},11,faint_,true);
    }

    std::vector<Button> buttons(const Game& g,const Presentation& p) const {
        if(p.help) return {{"help","RETURN TO "+std::string(p.started?"MISSION":"MENU"),{{220,861},{1000,54}},true}};
        if(!p.started) {
            std::vector<Button> list={
                {"difficulty",std::string("DIFFICULTY  /  ")+modeName(p.difficulty),{{103,551},{292,48}}},
                {"sound",p.sound?"SOUND  /  ON":"SOUND  /  OFF",{{413,551},{210,48}}},
                {"motion",p.reducedMotion?"MOTION  /  REDUCED":"MOTION  /  FULL",{{413,616},{210,48}}},
                {"start","START MISSION   >",{{103,698},{396,66}},true},
                {"help","HOW TO PLAY",{{517,698},{170,66}}},
                {"quit","EXIT",{{1260,940},{110,42}}}};
            list.push_back({TANK?"help":"preview",TANK?"OPEN FIELD MANUAL":p.preview?"BLAST PREVIEW  /  ON":"BLAST PREVIEW  /  OFF",{{103,616},{292,48}}});
            return list;
        }
        if(g.won || g.lost) return {
            {"retry","PLAY AGAIN   >",{{310,779},{540,62}},true},
            {"menu","MAIN MENU",{{870,779},{260,62}}},
            {"help","FIELD MANUAL",{{870,855},{260,42}}}};
        if(p.paused) return {
            {"resume","RESUME MISSION   >",{{450,471},{540,62}},true},
            {"help","FIELD MANUAL",{{450,552},{260,54}}},
            {"menu","MAIN MENU",{{730,552},{260,54}}},
            {"sound",p.sound?"SOUND  /  ON":"SOUND  /  OFF",{{450,627},{260,44}}},
            {"motion",p.reducedMotion?"MOTION  /  REDUCED":"MOTION  /  FULL",{{730,627},{260,44}}}};
        if(p.countdown) return {};
        return {{"pause","II",{{1270,34},{56,43}}},{"help","?",{{1344,34},{56,43}}}};
    }
    void drawButtons(const Game& g,const Presentation& p) {
        for(const auto& b:buttons(g,p)) {
            bool hover=b.box.contains(p.mouse); C base=b.primary?cyan_:C(36,52,59),text=b.primary?ink_:white_;
            if(hover) base=b.primary?C(153,242,211):C(54,75,78);
            round(b.box.position+V{0,4},b.box.size,11,opacity(sf::Color::Black,80));
            round(b.box.position,b.box.size,11,base,1,b.primary?C(151,241,208):hover?cyan_:C(65,87,88));
            if(b.primary) line(b.box.position+V{13,1},b.box.position+V{b.box.size.x-13,1},1,opacity(white_,145));
            txt(b.label,b.box.position+b.box.size*.5f,b.box.size.x<80?22:b.box.size.y>=60?15:12,text,true,true);
        }
    }
    void screenBackground() {
        rectangle({0,0},{static_cast<float>(WIDTH),static_cast<float>(HEIGHT)},ink_);
        rectangle({0,0},{static_cast<float>(WIDTH),5},cyan_);
        // Quiet architectural guides give the interface a deliberate visual rhythm.
        for(int x=0;x<WIDTH;x+=80) line({static_cast<float>(x),0},{static_cast<float>(x),static_cast<float>(HEIGHT)},1,C(22,31,39));
        for(int y=0;y<HEIGHT;y+=80) line({0,static_cast<float>(y)},{static_cast<float>(WIDTH),static_cast<float>(y)},1,C(22,31,39));
    }
    void menu(const Game& g,const Presentation& p) {
        screenBackground();
        round({103,71},{60,35},10,C(41,68,62),1,C(72,119,102)); txt("W 04",{133,88},12,cyan_,true,true);
        label("THE ARCADE COLLECTION",{179,81},muted_);
        txt(TANK?"TANK BATTLE":"BOMBERMAN",{103,160},15,amber_,true);
        txt(TANK?"IRON":"EMBER",{96,207},91,white_,true);
        txt(TANK?"FRONT":"MAZE",{96,306},91,cyan_,true);
        txt(TANK?"Hold your nerve. Find your angle. Own the battlefield.":"One clever move. One perfect chain. A whole lot of chaos.",{104,422},18,muted_);
        const std::array<std::string,3> chip=TANK?std::array<std::string,3>{"6 HOSTILE TANKS","DESTRUCTIBLE COVER","SKILL CAPSULES"}:std::array<std::string,3>{"CHAIN REACTIONS","CLEVER ENEMIES","HIDDEN UPGRADES"};
        for(int k=0;k<3;++k) {
            V pos{103.f+k*204,473}; round(pos,{192,33},8,C(31,43,49),1,C(47,63,64));
            circle(pos+V{15,16},2,amber_); txt(chip[k],pos+V{27,11},10,white_,true);
        }
        label("MAKE IT YOUR MISSION",{104,529},faint_);
        keycap("WASD",{103,809},61); txt("MOVE",{175,817},12,muted_,true);
        keycap("SPACE",{273,809},69); txt(TANK?"FIRE":"PLACE BOMB",{354,817},12,muted_,true);
        keycap("ESC",{526,809},47); txt("PAUSE",{585,817},12,muted_,true);
        divider({103,891},584);
        txt("PERSONAL BEST",{104,919},11,muted_,true); txt(number(p.bestScore,6),{104,944},25,amber_,true);
        txt("BUILT FOR A GOOD TIME.",{387,950},12,faint_,true);

        // A composed cover illustration made from the exact in-game geometry.
        V art{763,140}; round(art+V{0,12},{600,715},28,opacity(sf::Color::Black,110));
        round(art,{600,715},28,C(34,50,52),1,C(71,99,88));
        circle({1063,420},227,opacity(C(83,120,97),60)); circle({1063,420},188,sf::Color::Transparent,1,C(62,88,75));
        circle({1063,420},148,sf::Color::Transparent,1,C(66,96,81));
        for(int row=0;row<5;++row) for(int col=0;col<6;++col) {
            V a=art+V{35.f+col*88,480.f+row*37-col*17.f};
            polygon({a,a+V{35,-16},a+V{76,2},a+V{41,19}},(row+col)%2?C(72,93,72):C(62,83,66));
            line(a,a+V{41,19},1,C(43,62,53)); line(a+V{41,19},a+V{76,2},1,C(43,62,53));
            if((row*3+col)%8==0) {
                polygon({a+V{3,-24},a+V{36,-39},a+V{73,-24},a+V{40,-8}},C(158,165,138));
                polygon({a+V{3,-24},a+V{40,-8},a+V{40,14},a+V{3,-2}},C(98,119,100));
                polygon({a+V{40,-8},a+V{73,-24},a+V{73,-2},a+V{40,14}},C(76,101,89));
            }
        }
        glow({1077,405},118,cyan_); ellipse({1080,590},{152,29},opacity(sf::Color::Black,75));
        if(TANK) {
            tank({1080,418},0,1,true,false,3,5.5f); tank({941,651},0,0,false,true,3,1.5f); tank({1211,635},3,3,false,false,1,1.3f);
            line({1127,415},{1263,415},4,opacity(amber_,130)); circle({1271,415},8,amber_); glow({1271,415},16,amber_);
        } else {
            bomber({1075,408},2,true,false,3,5.9f); bomber({953,655},1,false,false,1,1.8f); bomber({1236,622},3,false,false,1,1.5f);
            circle({1218,520},32,C(29,38,37),3,amber_); circle({1208,510},10,C(77,85,72));
            line({1226,490},{1241,473},5,C(187,148,91)); circle({1248,474},5,amber_); glow({1248,474},22,amber_);
        }
        label("YOUR NEXT GREAT ESCAPE",{798,170},cyan_); txt("01 / 06",{1251,172},12,muted_,true);
        round({805,754},{516,61},13,C(24,39,42),1,C(58,83,75));
        giftIcon(Shield,{834,785},.8f,false); txt(TANK?"Steel, strategy & a little overdrive.":"Big blasts. Bigger possibilities.",{862,767},16,white_,true);
        txt("COLLECT. UPGRADE. OUTPLAY.",{862,792},10,muted_,true);
        txt("A NEW SECTOR AWAITS",{799,893},11,faint_,true);
        drawButtons(g,p);
    }
    void dim() { rectangle({0,0},{static_cast<float>(WIDTH),static_cast<float>(HEIGHT)},opacity(C(7,15,22),205)); }
    void pause(const Game& g,const Presentation& p) {
        dim(); card({388,248},{664,486});
        round({450,288},{111,28},14,C(45,69,64)); txt("TAKE A BREATH",{505,302},10,cyan_,true,true);
        txt("MISSION PAUSED",{450,339},40,white_,true);
        txt("Your sector will be right here.",{451,395},17,muted_);
        txt(time(g.elapsed)+"   /   "+number(g.kills)+" OF 6 CLEARED   /   "+number(g.score,6)+" POINTS",{451,431},12,amber_,true);
        txt("ESC TO RESUME",{720,707},11,faint_,true,true); drawButtons(g,p);
    }
    void manual(const Game& g,const Presentation& p) {
        dim(); card({160,115},{1120,831});
        label("YOUR POCKET GUIDE",{220,152},cyan_); txt("FIELD MANUAL",{216,183},44,white_,true);
        txt(TANK?"Clear every hostile tank. Keep your hull intact. Make every shot count.":"Clear every enemy. Break the bricks. Step out of your own blast.",{220,245},17,muted_);
        divider({220,282},1000); label("01  /  TAKE CONTROL",{220,309},amber_);
        const std::array<std::string,6> keys={"WASD","SPACE","ESC","H","M",TANK?"F11":"B"};
        const std::array<std::string,6> actions={"Move / arrow keys also work",TANK?"Fire / hold for continuous fire":"Place a bomb / press once","Pause or resume the mission","Open or close this field manual","Toggle sound",TANK?"Toggle fullscreen":"Toggle predicted blast zones"};
        for(int k=0;k<6;++k) { keycap(keys[k],{220,352.f+k*48},70); txt(actions[k],{308,359.f+k*48},15,white_); }
        label("02  /  PICK UP AN ADVANTAGE",{754,309},amber_);
        const std::array<Gift,6> giftList={Range,Capacity,Speed,Shield,Repair,Rapid};
        const std::array<std::string,6> names=TANK?std::array<std::string,6>{"OVERDRIVE","SHIELD","MOVE SPEED","SHIELD","REPAIR KIT","RAPID FIRE"}:std::array<std::string,6>{"BLAST RANGE","BOMB CAPACITY","MOVE SPEED","SHIELD","REPAIR KIT","RAPID FIRE"};
        const std::array<std::string,6> info=TANK?std::array<std::string,6>{"Faster fire for 10 seconds","Protection for 10 seconds","Permanently move faster","Protection for 10 seconds","Restore one health point","Faster fire for 10 seconds"}:std::array<std::string,6>{"Reach one more tile","Carry one more active bomb","Permanently move faster","Protection for 10 seconds","Restore one health point","Tank-exclusive upgrade"};
        int count=TANK?6:4;
        for(int k=0;k<count;++k) {
            giftIcon(giftList[k],{776,372.f+k*48},.75f);
            txt(names[k],{811,357.f+k*48},12,white_,true); txt(info[k],{811,377.f+k*48},13,muted_);
        }
        keycap("R",{220,631},30); txt("New map",{261,640},12,muted_);
        keycap("P",{384,631},30); txt("Pause",{425,640},12,muted_);
        keycap("F11",{523,631},42); txt("Fullscreen",{575,640},12,muted_);
        keycap("Q",{754,631},30); txt("Quit",{795,640},12,muted_);
        divider({220,665},1000); label("03  /  KNOW YOUR TERRAIN",{220,690},amber_);
        const std::array<Tile,4> tiles={Concrete,Brick,Armor,Water};
        const std::array<std::string,4> title={"CONCRETE","BRICK WALL",TANK?"ARMORED COVER":"CHAIN REACTION",TANK?"WATER":"SAFE ESCAPE"};
        const std::array<std::string,4> infoTile={"Permanent cover","Breaks to reveal upgrades",TANK?"Takes three hits":"One blast triggers another",TANK?"Blocks tanks; shots pass":"Leave a route behind you"};
        for(int k=0;k<4;++k) {
            V pos{220.f+k*255,731}; round(pos,{235,104},11,C(22,34,39),1,C(45,63,63));
            if(k<2 || TANK) {
                V savePos=pos+V{13,15};
                // Terrain samples use the same beveled materials as the arena.
                sf::RenderStates state; (void)state;
                C col=tiles[k]==Concrete?C(150,162,143):tiles[k]==Brick?C(183,126,78):tiles[k]==Armor?C(100,116,97):C(54,113,119);
                round(savePos,{34,34},5,col,1,shade(col,.6f));
                if(tiles[k]==Brick) { line(savePos+V{2,11},savePos+V{32,11},1,C(97,75,48)); line(savePos+V{2,22},savePos+V{32,22},1,C(97,75,48)); }
                if(tiles[k]==Armor) for(int q=0;q<3;++q) line(savePos+V{7,10.f+q*6},savePos+V{27,10.f+q*6},2,C(49,68,58));
                if(tiles[k]==Water) line(savePos+V{6,17},savePos+V{28,17},2,C(128,198,184));
            } else if(k==2) { circle(pos+V{30,32},13,C(31,44,45),2,amber_); bolt(pos+V{29,31},.7f,amber_); }
            else { shieldIcon(pos+V{30,33},1.2f,cyan_); }
            txt(title[k],pos+V{60,19},11,white_,true); txt(infoTile[k],pos+V{13,66},12,muted_);
        }
        drawButtons(g,p);
    }
    char rank(const Game& g) const {
        if(!g.won) return g.kills>=4?'B':'C';
        int merit=(g.health*18)+(g.elapsed<100?25:g.elapsed<180?15:5)+std::min(20,g.bestCombo*5);
        if(TANK && g.shotsFired) merit+=std::min(15,g.shotsHit*30/g.shotsFired);
        return merit>=88?'S':merit>=65?'A':'B';
    }
    void results(const Game& g,const Presentation& p) {
        dim(); card({260,151},{920,769});
        label(g.won?"SECTOR SECURED / MISSION DEBRIEF":"MISSION DEBRIEF / EVERY RUN IS A NEW STORY",{310,192},g.won?cyan_:amber_);
        txt(g.won?"MISSION COMPLETE":"NEXT TIME, HERO",{306,230},45,white_,true);
        txt(g.won?"Clean up the score. Take a breath. Go again.":"A good escape starts with one more try.",{310,293},18,muted_);
        C rankColor=g.won?cyan_:amber_;
        circle({410,437},77,C(31,50,50),2,rankColor); circle({410,437},66,sf::Color::Transparent,1,C(65,97,83));
        txt(std::string(1,rank(g)),{410,428},81,rankColor,true,true); txt("MISSION RANK",{410,486},10,muted_,true,true);
        label("FINAL SCORE",{540,362}); txt(number(g.score,6),{535,390},62,white_,true);
        bool record=p.newRecord;
        round({540,477},{273,30},10,record?C(70,66,41):C(37,56,55));
        txt(record?"NEW PERSONAL BEST":"BEST  "+number(p.bestScore,6),{676,492},12,record?amber_:muted_,true,true);
        label("TIME BONUS",{897,378}); txt("+"+number(g.timeBonus),{897,403},26,amber_,true);
        label("SURVIVING HEALTH",{897,453}); for(int k=0;k<3;++k) heart({909.f+k*28,486},1.1f,k<g.health?coral_:C(65,66,60));
        divider({310,546},820);
        const std::array<std::string,4> titles={"ENEMIES CLEARED","WALLS BROKEN",TANK?"SHOT ACCURACY":"BEST COMBO","MISSION TIME"};
        int accuracy=g.shotsFired?std::min(100,g.shotsHit*100/g.shotsFired):0;
        const std::array<std::string,4> values={number(g.kills)+" / 6",number(g.bricksBroken),TANK?number(accuracy)+"%":"x"+number(g.bestCombo),time(g.elapsed)};
        for(int k=0;k<4;++k) {
            V pos{310.f+k*210,570}; round(pos,{190,114},12,C(23,35,41),1,C(48,65,66));
            label(titles[k],pos+V{15,17}); txt(values[k],pos+V{15,51},29,white_,true);
        }
        txt(g.won?"Victory tastes better with a perfect chain.":TANK?"TIP: Use permanent cover, then aim down a clear lane.":"TIP: Leave an escape lane before you place a bomb.",{310,720},16,muted_);
        txt("ENTER TO PLAY AGAIN",{311,867},11,faint_,true); drawButtons(g,p);
    }
    void countdown(const Presentation& p) {
        rectangle({OX,OY},{MAP,MAP},opacity(ink_,110));
        float v=std::max(0.f,p.countdownValue); std::string value=v<.45f?"GO":number(static_cast<int>(std::ceil(v)));
        circle({OX+MAP*.5f,OY+MAP*.5f},99,opacity(ink_,240),2,cyan_);
        txt(value,{OX+MAP*.5f,OY+MAP*.5f-4},82,white_,true,true);
        txt("GET READY",{OX+MAP*.5f,OY+MAP*.5f+130},15,cyan_,true,true);
    }

public:
    explicit Painter(sf::RenderTarget& target):window_(target),out_(&target) {
        if(!loadFonts()) throw std::runtime_error("A readable UI font could not be loaded");
    }
    sf::Image icon() {
        sf::RenderTexture texture;
        if(!texture.resize({64,64})) return {};
        auto* previousTarget=out_; auto* previousPresentation=presentation_; float previousClock=clock_;
        Presentation still; still.reducedMotion=true; presentation_=&still; clock_=0; out_=&texture;
        texture.clear(sf::Color::Transparent);
        round({1,1},{62,62},15,ink_,1,C(92,183,155));
        circle({32,33},26,C(37,67,60));
        if(TANK) tank({32,34},0,0,true,false,3,1.18f);
        else bomber({32,35},2,true,false,3,1.1f);
        texture.display();
        out_=previousTarget; presentation_=previousPresentation; clock_=previousClock;
        return texture.getTexture().copyToImage();
    }
    bool loadFonts() {
        const std::array<std::string,7> regularPaths={"assets/fonts/Inter-Regular.ttf","assets/fonts/DejaVuSans.ttf","C:/Windows/Fonts/segoeui.ttf","C:/Windows/Fonts/arial.ttf","/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf","/System/Library/Fonts/Supplemental/Arial.ttf","/Library/Fonts/Arial.ttf"};
        const std::array<std::string,7> boldPaths={"assets/fonts/Inter-Bold.ttf","assets/fonts/DejaVuSans-Bold.ttf","C:/Windows/Fonts/segoeuib.ttf","C:/Windows/Fonts/arialbd.ttf","/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf","/System/Library/Fonts/Supplemental/Arial Bold.ttf","/Library/Fonts/Arial Bold.ttf"};
        bool r=false,b=false;
        for(const auto& p:regularPaths) if(std::filesystem::exists(p) && regular_.openFromFile(p)) { r=true; break; }
        for(const auto& p:boldPaths) if(std::filesystem::exists(p) && bold_.openFromFile(p)) { b=true; break; }
        if(r && !b) for(const auto& p:regularPaths) if(std::filesystem::exists(p) && bold_.openFromFile(p)) { b=true; break; }
        return r&&b;
    }
    std::string buttonAt(V mouse,const Game& g,const Presentation& p) const {
        for(const auto& b:buttons(g,p)) if(b.box.contains(mouse)) return b.id;
        return {};
    }
    void draw(const Game& g,float visualClock,const Presentation& p,const Game* previous=nullptr,float alpha=1) {
        out_=&window_; presentation_=&p; clock_=visualClock;
        if(!p.started) { menu(g,p); if(p.help) manual(g,p); return; }
        screenBackground(); header(g,p); arena(g,previous,alpha); hud(g,p);
        if(p.help) manual(g,p);
        else if(g.won || g.lost) results(g,p);
        else if(p.paused) pause(g,p);
        else if(p.countdown) countdown(p);
        else drawButtons(g,p);
    }
};
} // namespace arcade
