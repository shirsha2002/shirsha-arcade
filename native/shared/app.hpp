#pragma once

#include "game.hpp"
#include "renderer.hpp"
#include "audio.hpp"
#include <cstdlib>
#include <chrono>

namespace arcade {

struct Preferences {
    int bestScore=0, difficulty=1;
    bool sound=true, preview=false, reducedMotion=false;

    static std::filesystem::path location() {
        const char* base=std::getenv("LOCALAPPDATA");
        if(!base) base=std::getenv("XDG_CONFIG_HOME");
        std::filesystem::path directory=base?std::filesystem::path(base):std::filesystem::temp_directory_path();
        return directory/"ShirshaArcade"/(TANK?"iron-front.settings":"ember-maze.settings");
    }
    void read(std::istream& in) {
        std::string key; long long value;
        while(in>>key>>value) {
            if(key=="best") bestScore=static_cast<int>(std::clamp(value,0LL,99999999LL));
            if(key=="difficulty") difficulty=static_cast<int>(std::clamp(value,0LL,2LL));
            if(key=="sound") sound=value!=0;
            if(key=="preview") preview=value!=0;
            if(key=="motion") reducedMotion=value!=0;
        }
    }
    void load() { std::ifstream in(location()); if(in) read(in); }
    void save() const {
        // Preferences must never prevent the game from opening or finishing.
        std::error_code error;
        auto path=location();
        std::filesystem::create_directories(path.parent_path(),error);
        if(error) return;
        std::ofstream out(path);
        if(out) out<<"best "<<bestScore<<"\ndifficulty "<<difficulty<<"\nsound "<<sound
                   <<"\npreview "<<preview<<"\nmotion "<<reducedMotion<<'\n';
    }
};

enum class Scene { Menu, Countdown, Playing, Paused, Help, Results };

struct Session {
    Scene scene=Scene::Menu, helpReturn=Scene::Menu, pauseReturn=Scene::Playing;
    float countdown=2.4f;
    bool focused=true, quit=false, newRecord=false;
    Preferences preferences;

    explicit Session(bool load=true) { if(load) preferences.load(); }
    void start(Game& game) {
        game.difficulty=preferences.difficulty; game.reset();
        scene=Scene::Countdown; countdown=2.4f; newRecord=false;
    }
    void pause() {
        if(scene==Scene::Playing || scene==Scene::Countdown) { pauseReturn=scene; scene=Scene::Paused; }
    }
    void focus(bool gained) {
        focused=gained;
        if(!gained) {
            pause();
            if(scene==Scene::Help && (helpReturn==Scene::Playing || helpReturn==Scene::Countdown)) {
                pauseReturn=helpReturn; helpReturn=Scene::Paused;
            }
        }
    }
    void act(const std::string& action,Game& game) {
        if(action=="start" || action=="retry") start(game);
        else if(action=="resume") { if(scene==Scene::Paused && focused) scene=pauseReturn; }
        else if(action=="pause") { if(scene==Scene::Paused) act("resume",game); else pause(); }
        else if(action=="menu") scene=Scene::Menu;
        else if(action=="help") {
            if(scene==Scene::Help) scene=helpReturn;
            else { helpReturn=scene; scene=Scene::Help; }
        }
        else if(action=="difficulty" && scene==Scene::Menu) preferences.difficulty=(preferences.difficulty+1)%3;
        else if(action=="sound") preferences.sound=!preferences.sound;
        else if(action=="preview") preferences.preview=!preferences.preview;
        else if(action=="motion") preferences.reducedMotion=!preferences.reducedMotion;
        else if(action=="quit") quit=true;
    }
    void advance(float frame,Game& game) {
        if(scene==Scene::Countdown && focused) {
            countdown=std::max(0.f,countdown-frame);
            if(countdown<=0) scene=Scene::Playing;
        }
        if(scene==Scene::Playing && (game.won || game.lost)) {
            scene=Scene::Results;
            newRecord=game.score>preferences.bestScore;
            preferences.bestScore=std::max(preferences.bestScore,game.score);
        }
    }
    Presentation presentation(float fps,V mouse) const {
        Presentation p;
        p.started=scene!=Scene::Menu && !(scene==Scene::Help && helpReturn==Scene::Menu);
        p.paused=scene==Scene::Paused;
        p.help=scene==Scene::Help;
        p.countdown=scene==Scene::Countdown;
        p.countdownValue=countdown;
        p.bestScore=preferences.bestScore; p.difficulty=preferences.difficulty;
        p.sound=preferences.sound; p.preview=preferences.preview;
        p.reducedMotion=preferences.reducedMotion;
        p.fps=fps; p.mouse=mouse;
        p.newRecord=newRecord;
        return p;
    }
};

std::string keyAction(sf::Keyboard::Key key,const Session& session) {
    using K=sf::Keyboard::Key;
    if(key==K::Q) return "quit";
    if(key==K::M) return "sound";
    if(key==K::B) return "preview";
    if(key==K::H) return "help";
    if(key==K::P) return "pause";
    if(key==K::R) return "retry";
    if(key==K::Tab && session.scene==Scene::Menu) return "difficulty";
    if(key==K::Enter) {
        if(session.scene==Scene::Menu) return "start";
        if(session.scene==Scene::Results) return "retry";
        if(session.scene==Scene::Paused) return "resume";
        if(session.scene==Scene::Help) return "help";
    }
    if(key==K::Escape) {
        if(session.scene==Scene::Help) return "help";
        if(session.scene==Scene::Playing || session.scene==Scene::Countdown) return "pause";
        if(session.scene==Scene::Paused) return "resume";
        if(session.scene==Scene::Results) return "menu";
        return "quit";
    }
    return "";
}

void uiTest() {
    Preferences prefs;
    std::istringstream corrupt("best -50\ndifficulty 999\nsound 0\npreview 1\nmotion 1\nunknown 77\n");
    prefs.read(corrupt);
    require(prefs.bestScore==0 && prefs.difficulty==2 && !prefs.sound && prefs.preview && prefs.reducedMotion,"preferences validation failed");
    Game game(42); Session session(false);
    require(session.scene==Scene::Menu,"initial scene is not menu");
    session.act("difficulty",game); require(session.preferences.difficulty==2,"difficulty selection failed");
    session.act("start",game);
    require(session.scene==Scene::Countdown && game.difficulty==2,"mission countdown failed");
    session.advance(1,game); session.focus(false);
    require(session.scene==Scene::Paused,"focus loss did not pause countdown");
    session.act("resume",game); require(session.scene==Scene::Paused,"unfocused game resumed");
    session.focus(true); session.act("resume",game); session.advance(2,game);
    require(session.scene==Scene::Playing,"countdown did not finish");
    session.act("help",game); session.focus(false); session.focus(true); session.act("help",game);
    require(session.scene==Scene::Paused,"help ignored focus loss");
    session.act("resume",game); session.act("pause",game); session.act("help",game); session.act("help",game);
    require(session.scene==Scene::Paused,"closing help lost pause state");
    session.act("resume",game); game.won=true; game.score=4321; session.advance(0,game);
    require(session.scene==Scene::Results && session.preferences.bestScore==4321 && session.newRecord,"result score was not recorded");
    session.act("retry",game);
    require(!game.won && !game.lost && game.score==0 && session.preferences.bestScore==4321,"restart corrupted state");
    session.act("menu",game); session.act("help",game);
    require(!session.presentation(60,{}).started,"menu help starts gameplay");
    session.act("help",game); require(session.scene==Scene::Menu,"menu help cannot close");
    require(keyAction(sf::Keyboard::Key::Escape,session)=="quit","menu escape does not quit");
    session.start(game); session.advance(.5f,game);
    session.act("help",game); session.focus(false); session.focus(true); session.act("help",game);
    session.act("resume",game);
    require(session.scene==Scene::Countdown && session.countdown>1,"countdown lost through help/focus pause");
    session.advance(3,game); game.won=true; game.score=4321; session.advance(0,game);
    require(!session.newRecord,"tied best score falsely marked as new record");
    std::cout<<(TANK?"Tank Battle":"Bomberman")<<": all UI/state checks passed\n";
}

void setLogicalView(sf::RenderWindow& window) {
    auto size=window.getSize();
    sf::View view(sf::FloatRect({0,0},{WIDTH,HEIGHT}));
    float ratio=static_cast<float>(size.x)/std::max(1u,size.y), desired=float(WIDTH)/HEIGHT;
    if(ratio>desired) view.setViewport(sf::FloatRect({(1-desired/ratio)/2,0},{desired/ratio,1}));
    else view.setViewport(sf::FloatRect({0,(1-ratio/desired)/2},{1,ratio/desired}));
    window.setView(view);
}

void preview(const std::string& path,const std::string& state) {
    Game game(42); game.difficulty=1; game.reset();
    sf::ContextSettings settings; settings.antiAliasingLevel=4;
    sf::RenderTexture texture({WIDTH,HEIGHT},settings); Painter painter(texture);
    Presentation p; p.bestScore=4250; p.started=true; p.preview=!TANK;
    game.gifts[cell(game.player.p.y)][cell(game.player.p.x)]=Shield;
    game.pickup();
    if(TANK) game.fire(game.player,true); else game.action();
    for(int i=0;i<40;++i) game.tick(STEP,-1,false);
    if(state=="menu") { p.started=false; game.won=game.lost=false; }
    if(state=="pause") p.paused=true;
    if(state=="help") p.help=true;
    if(state=="countdown") { p.countdown=true; p.countdownValue=2; }
    if(state=="win") { p.newRecord=true; game.won=true; game.lost=false; game.kills=6; game.enemies.clear(); game.score=4825; game.timeBonus=825; game.bestCombo=3; game.elapsed=96; game.shotsFired=38; game.shotsHit=27; }
    if(state=="lose") { game.lost=true; game.won=false; game.health=0; game.kills=3; game.score=1425; game.elapsed=132; }
    if(state=="action") {
        game.burst(game.player.p+V(100,0),gold,32);
        if(!TANK) { game.flames.push_back({std::min(16,cell(game.player.p.x)+2),cell(game.player.p.y),.55f}); }
    }
    painter.draw(game,1.5f,p); texture.display();
    require(texture.getTexture().copyToImage().saveToFile(path),"could not save preview");
    std::cout<<"Preview saved: "<<path<<'\n';
}

void benchmark() {
    Game game(42),previous=game;
    sf::ContextSettings settings; settings.antiAliasingLevel=4;
    sf::RenderTexture texture({WIDTH,HEIGHT},settings); Painter painter(texture);
    Presentation p; p.started=true; p.preview=!TANK;
    std::vector<float> durations;
    game.shield=100;
    for(int frame=0;frame<240;++frame) {
        sf::Clock clock;
        if(frame%40==0) {
            bool changed=false;
            for(int y=0;y<N && !changed;++y) for(int x=0;x<N && !changed;++x)
                if(game.map[y][x]==Brick) { game.destroyTile(x,y); changed=true; }
        }
        if(!TANK && frame%90==0) game.action();
        for(int step=0;step<2;++step) { previous=game; game.tick(STEP,(frame/45)%4,TANK); }
        painter.draw(game,frame/60.f,p,&previous,.5f); texture.display();
        // Read back each frame to include completed GPU work in this timing.
        auto readback=texture.getTexture().copyToImage();
        require(readback.getSize()==sf::Vector2u(WIDTH,HEIGHT),"render dimensions changed");
        if(frame>=20) durations.push_back(clock.getElapsedTime().asSeconds()*1000);
    }
    float sum=0; for(float duration:durations) sum+=duration;
    std::sort(durations.begin(),durations.end());
    std::cout<<(TANK?"Tank Battle":"Bomberman")<<" completed-frame render benchmark: average "
             <<sum/durations.size()<<" ms; p95 "<<durations[durations.size()*95/100]
             <<" ms (1440x1040, 4x AA, includes terrain changes and GPU readback)\n";
}

int runWindow(int smokeFrames=0) {
    Session session; Game game;
    game.difficulty=session.preferences.difficulty; game.reset();
    Game previous=game;
    Audio audio; audio.setEnabled(session.preferences.sound);
    sf::ContextSettings settings; settings.antiAliasingLevel=4;
    auto desktop=sf::VideoMode::getDesktopMode();
    float scale=std::min({1.f,(desktop.size.x-80.f)/WIDTH,(desktop.size.y-120.f)/HEIGHT});
    sf::Vector2u initialSize(static_cast<unsigned>(WIDTH*scale),static_cast<unsigned>(HEIGHT*scale));
    sf::Vector2u windowedSize=initialSize;
    const std::string title=TANK?"Iron Front | Premium Tank Battle":"Ember Maze | Premium Bomberman";
    sf::RenderWindow window(sf::VideoMode(initialSize),title,sf::Style::Default,sf::State::Windowed,settings);
    window.setMinimumSize(sf::Vector2u{720,520});
    window.setVerticalSyncEnabled(true); window.setKeyRepeatEnabled(false);
    setLogicalView(window);
    Painter painter(window);
    auto icon=painter.icon(); window.setIcon(icon.getSize(),icon.getPixelsPtr());
    sf::Clock timer;
    float accumulator=0,visualTime=0,fps=60;
    int preferredDirection=-1,frames=0;
    bool pendingBomb=false,fullscreen=false;
    using K=sf::Keyboard::Key;
    auto direction=[](K key) {
        if(key==K::W || key==K::Up) return 0;
        if(key==K::D || key==K::Right) return 1;
        if(key==K::S || key==K::Down) return 2;
        if(key==K::A || key==K::Left) return 3;
        return -1;
    };
    auto held=[](int dir) {
        const K primary[]={K::W,K::D,K::S,K::A};
        const K arrows[]={K::Up,K::Right,K::Down,K::Left};
        return dir>=0 && (sf::Keyboard::isKeyPressed(primary[dir]) || sf::Keyboard::isKeyPressed(arrows[dir]));
    };
    auto act=[&](const std::string& action) {
        if(action.empty()) return;
        if(action=="retry" || action=="menu") session.preferences.bestScore=std::max(session.preferences.bestScore,game.score);
        session.act(action,game); previous=game; accumulator=0; pendingBomb=false;
        audio.setEnabled(session.preferences.sound);
        if(action=="start" || action=="retry") audio.play("start"); else audio.play("click");
        if(!smokeFrames) session.preferences.save();
    };
    if(smokeFrames) { session.start(game); session.countdown=.05f; previous=game; }
    while(window.isOpen() && !session.quit) {
        float rawFrame=timer.restart().asSeconds();
        float frame=std::min(rawFrame,.1f); visualTime+=frame;
        if(rawFrame>.0001f) fps=fps*.95f+std::min(500.f,1.f/rawFrame)*.05f;
        while(auto event=window.pollEvent()) {
            if(event->is<sf::Event::Closed>()) session.quit=true;
            if(event->is<sf::Event::FocusLost>()) { session.focus(false); accumulator=0; pendingBomb=false; }
            if(event->is<sf::Event::FocusGained>()) { session.focus(true); accumulator=0; }
            if(event->is<sf::Event::Resized>()) setLogicalView(window);
            if(auto click=event->getIf<sf::Event::MouseButtonPressed>()) {
                if(click->button==sf::Mouse::Button::Left && session.focused) {
                    V mouse=window.mapPixelToCoords(click->position);
                    act(painter.buttonAt(mouse,game,session.presentation(fps,mouse)));
                }
            }
            if(auto key=event->getIf<sf::Event::KeyPressed>()) {
                int dir=direction(key->code); if(dir>=0) preferredDirection=dir;
                if(key->code==K::F11) {
                    if(!fullscreen) windowedSize=window.getSize();
                    fullscreen=!fullscreen;
                    window.create(fullscreen?desktop:sf::VideoMode(windowedSize),title,sf::Style::Default,
                                  fullscreen?sf::State::Fullscreen:sf::State::Windowed,settings);
                    if(!fullscreen) window.setMinimumSize(sf::Vector2u{720,520});
                    window.setVerticalSyncEnabled(true); window.setKeyRepeatEnabled(false);
                    window.setIcon(icon.getSize(),icon.getPixelsPtr());
                    setLogicalView(window); accumulator=0; pendingBomb=false; preferredDirection=-1;
                    previous=game; frame=0; session.focus(window.hasFocus());
                    (void)timer.restart();
                } else if(key->code==K::Space && !TANK && session.scene==Scene::Playing && session.focused) pendingBomb=true;
                else act(keyAction(key->code,session));
            }
        }
        if(session.quit) break;
        Scene before=session.scene;
        session.advance(frame,game);
        if(before!=session.scene) { previous=game; accumulator=0; }
        if(session.scene==Scene::Playing && session.focused) {
            int input=held(preferredDirection)?preferredDirection:-1;
            if(input<0) for(int d=0;d<4;++d) if(held(d)) { input=d; break; }
            accumulator+=frame;
            while(accumulator>=STEP && !game.won && !game.lost) {
                previous=game;
                int health=game.health,kills=game.kills;
                int shots=game.fireSerial,explosions=game.explosionSerial,pickups=game.pickupSerial;
                if(pendingBomb) {
                    auto count=game.bombs.size(); game.action(); pendingBomb=false;
                    if(game.bombs.size()>count) audio.play("bomb");
                }
                game.tick(STEP,input,sf::Keyboard::isKeyPressed(K::Space));
                if(game.fireSerial>shots) audio.play("shoot");
                if(game.explosionSerial>explosions) audio.play("explode");
                if(game.health<health) audio.play("hit");
                if(game.kills>kills) audio.play("kill");
                if(game.pickupSerial>pickups) audio.play("pickup");
                accumulator-=STEP;
            }
            session.advance(0,game);
            if(session.scene==Scene::Results) {
                audio.play(game.won?"win":"lose");
                accumulator=0; previous=game;
                if(!smokeFrames) session.preferences.save();
            }
        } else {
            accumulator=0;
            if(session.scene==Scene::Results) { game.updateEffects(frame); previous=game; }
        }
        V mouse=window.mapPixelToCoords(sf::Mouse::getPosition(window));
        Presentation p=session.presentation(fps,mouse);
        p.bestScore=std::max(p.bestScore,game.score);
        float alpha=session.scene==Scene::Playing?std::clamp(accumulator/STEP,0.f,1.f):1.f;
        painter.draw(game,visualTime,p,&previous,alpha); window.display();
        ++frames;
        if(smokeFrames && frames>=smokeFrames) session.quit=true;
    }
    if(!smokeFrames) {
        session.preferences.bestScore=std::max(session.preferences.bestScore,game.score);
        session.preferences.save();
    }
    window.close();
    if(smokeFrames) std::cout<<"Window smoke check: "<<frames<<" frames, "<<std::lround(fps)<<" FPS estimate\n";
    return 0;
}

} // namespace arcade

int main(int argc,char** argv) {
    try {
        using namespace arcade;
        std::string mode=argc>1?argv[1]:"";
        if(mode=="--self-test") { selfTest(); uiTest(); return 0; }
        if(mode=="--ui-test") { uiTest(); return 0; }
        if(mode=="--benchmark") { benchmark(); return 0; }
        if(mode=="--screenshot") {
            preview(argc>2?argv[2]:"arcade-preview.png",argc>3?argv[3]:"game"); return 0;
        }
        if(mode=="--screenshots") {
            std::filesystem::path folder=argc>2?argv[2]:"previews";
            std::filesystem::create_directories(folder);
            for(const std::string state:{"menu","game","action","pause","help","countdown","win","lose"})
                preview((folder/((TANK?"iron-front-":"ember-maze-")+state+".png")).string(),state);
            return 0;
        }
        if(mode=="--smoke-test") return runWindow(argc>2?std::clamp(std::stoi(argv[2]),1,3600):180);
        return runWindow();
    } catch(const std::exception& error) {
        std::cerr<<"Error: "<<error.what()<<'\n'; return 1;
    }
}
