#pragma once
#include "Puzzle/Checkpoint.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <windows.h>
namespace rs {
struct PlayOptions {
    float sensitivity = 1.f, fov = 80.f;
    bool invert = false, automatic = true, hints = true, paused = false, recapture = false;
    int cap = 90, seen = 0, row = 0, hint = -1;
    double hintEnd = 0;
    float roomFade=0,fallFade=0;
    bool hud=true;
    const char *toast=nullptr;
    double toastEnd=0;
    int viewMode=0;
    static float hudScale(int width,int height){return std::clamp(std::min(width/1280.f,height/720.f),.65f,2.5f);}

    static constexpr int caps[] = {0, 60, 90, 120, 144};
    enum class Page { Main, Pause, Settings, Ending, Credits };
    Page page=Page::Pause,backPage=Page::Pause;
    bool loading=false,hasSave=false;
    int preset=2,master=100,sfx=100,music=75;
    bool completed=false;RunStats result{};
    void showEnding(RunStats stats){
        result=stats;page=Page::Ending;paused=true;row=0;completed=true;hasSave=false;
    }
    int rows()const{if(page==Page::Ending)return 2;if(page==Page::Credits)return 1;return page==Page::Settings?12:4;}
    static constexpr int menuWidth=400,rowHeight=23;
    int menuY(int h)const{if(page==Page::Ending || page==Page::Credits)return h/2+65;return std::max(4,(h-(rows()*rowHeight+98))/2);}
    const char *rowName(int n)const{
        if(page==Page::Ending)return n?"Credits":"Main Menu";
        if(page==Page::Credits)return "Back";
        static constexpr const char *mainMenu[]={"New Game","Continue","Settings","Quit"};
        static constexpr const char *pauseMenu[]={"Resume","Restart Room","Settings","Main Menu"};
        static constexpr const char *settings[]={"Graphics preset","Auto quality","Frame cap","Field of view",
            "Sensitivity","Invert Y","Master volume","SFX volume","Music volume","Key hints","HUD","Back"};
        return page==Page::Main?mainMenu[n]:page==Page::Pause?pauseMenu[n]:settings[n];
    }
    void rowValue(int n,char *dest,size_t size)const{
        if(page==Page::Main && n==1 && !hasSave){std::snprintf(dest,size,"No save");return;}
        if(page!=Page::Settings)return;
        constexpr const char *presets[]={"Low","Medium","High","Ultra"};
        if(n==0)std::snprintf(dest,size,"%s",presets[preset]);
        if(n==1 || n==5 || n==9 || n==10)std::snprintf(dest,size,"%s",(n==1?automatic:n==5?invert:n==9?hints:hud)?"On":"Off");
        if(n==2){if(cap)std::snprintf(dest,size,"%d FPS",cap);else std::snprintf(dest,size,"Uncapped");}
        if(n==3)std::snprintf(dest,size,"%.0f",fov);
        if(n==4)std::snprintf(dest,size,"%.1fx",sensitivity);
        if(n>=6 && n<=8)std::snprintf(dest,size,"%d%%",n==6?master:n==7?sfx:music);
    }
    void adjust(int d){
        switch(row){
        case 0:preset=(preset+d+4)%4;break;
        case 1:automatic=!automatic;break;
        case 2:{auto it=std::find(std::begin(caps),std::end(caps),cap);
            cap=caps[(int(it-std::begin(caps))+5+d)%5];break;}
        case 3:fov=std::clamp(fov+d,70.f,100.f);break;
        case 4:sensitivity=std::clamp(sensitivity+d*.1f,.1f,3.f);break;
        case 5:invert=!invert;break;
        case 6:master=std::clamp(master+d*5,0,100);break;
        case 7:sfx=std::clamp(sfx+d*5,0,100);break;
        case 8:music=std::clamp(music+d*5,0,100);break;
        case 9:hints=!hints;break;
        case 10:hud=!hud;break;
        }
    }
    void offer(int mechanic, double now) {
        if (hints && !(seen & (1 << mechanic)) && now >= hintEnd) {
            seen |= 1 << mechanic;
            hint = mechanic;
            hintEnd = now + 3.;
        }
    }
    void load(const std::filesystem::path &path) {
        if (!std::filesystem::exists(path))
            return;
        try {
            auto root = nlohmann::json::parse(std::ifstream(path));
            if (!root.contains("play"))
                return;
            const auto &j = root.at("play");
            sensitivity = std::clamp(j.value("sensitivity", 1.f), .1f, 3.f);
            invert = j.value("invertY", false);
            fov = std::clamp(j.value("fov", 80.f), 70.f, 100.f);
            automatic = j.value("autoQuality", true);
            preset=std::clamp(j.value("preset",preset),0,3);master=std::clamp(j.value("master",100),0,100);
            sfx=std::clamp(j.value("sfx",100),0,100);music=std::clamp(j.value("music",75),0,100);
            completed=j.value("completed",false);
            hud=j.value("hud",true);
            hints = j.value("hints", true);
            seen = j.value("seenHints", 0) & 7;
            int c = j.value("cap", cap);
            if (std::find(std::begin(caps), std::end(caps), c) != std::end(caps))
                cap = c;
        } catch (const std::exception &e) {
            std::fprintf(stderr, "Play settings: %s\n", e.what());
        }
    }
    void save(const std::filesystem::path &path) const {
        auto temp = path;
        temp += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
        try {
            auto j = std::filesystem::exists(path) ? nlohmann::json::parse(std::ifstream(path))
                                                   : nlohmann::json::object();
            j["play"] = {{"sensitivity", sensitivity}, {"invertY", invert}, {"fov", fov},
                         {"autoQuality", automatic},   {"cap", cap},        {"hints", hints},
                         {"master",master},{"sfx",sfx},{"music",music},{"preset",preset},{"completed",completed},{"hud",hud},{"seenHints", seen}};
            std::ofstream out(temp);
            out.exceptions(std::ios::badbit | std::ios::failbit);
            out << j.dump(2) << '\n';
            out.close();
            if (!MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                throw std::runtime_error("Cannot replace settings");
        } catch (const std::exception &e) {
            std::error_code ec;
            std::filesystem::remove(temp, ec);
            std::fprintf(stderr, "Play settings: %s\n", e.what());
        }
    }
};
} // namespace rs
