#include "Puzzle/Campaign.hpp"
#include "Geometry/GeometryLab.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <fstream>
namespace rs {
void Campaign::load(const fs::path &file,GeometryLab &world,int bindingRoom){
    lab=&world;
    nlohmann::json data;std::ifstream(file)>>data;
    if(data.at("version")!=1 || data.at("exit").at("type")!="eventSeen")throw std::runtime_error("Invalid campaign format");
    exitEvent=data.at("exit").at("value");
    for(const auto &r:data.at("rooms")){
        Room next;next.id=r.at("id");next.label=r.at("label");next.yaw=r.at("yaw");next.pitch=r.at("pitch");
        auto pos=r.at("spawn").get<std::array<float,3>>();next.spawn={pos[0],pos[1],pos[2]};
        const bool local=bindingRoom<0 || bindingRoom==int(rooms.size());
        for(const auto &s:r.at("steps")){
            Step st;st.objective=s.at("objective");st.id=s.at("id");st.emit=s.at("emit");st.controls=s.at("allowControls").get<std::vector<std::string>>();
            st.bodies=s.at("allowBodies").get<std::vector<std::string>>();st.hints=s.at("hints").get<std::array<std::string,3>>();
            for(const auto &[key,val]:s.at("signals").items())st.signals.emplace_back(world.props.slot(key),val.get<int>()!=0);
            for(const auto &key:s.at("seat")){
                const auto &ss=world.socketEntities();
                auto it=std::find_if(ss.begin(),ss.end(),[&](auto &v){return v.spec.name==key.get<std::string>();});
                if(!local)continue;
                if(it==ss.end())throw std::runtime_error("Unknown checkpoint socket");
                st.seats.push_back(int(it-ss.begin()));
            }
            for(const auto &c:s.at("all")){
                Condition cond{};auto type=c.at("type");
                cond.value=c.value("value",std::string{});cond.subject=c.value("subject",std::string{});
                if(type=="eventSeen")cond.kind=Kind::Event;
                else if(type=="modeUsed")cond.kind=Kind::Mode;
                else if(type=="socketMatched" || type=="itemHeld"){
                    cond.kind=type=="socketMatched"?Kind::Socket:Kind::Inventory;
                    cond.slot=world.props.slot(cond.value);
                }else if(type=="inOrder"){
                    cond.kind=Kind::Order;cond.value=c.at("event");cond.reset=c.at("reset");
                    for(const auto &key:c.at("values"))cond.order.push_back(world.props.slot(key.get<std::string>()));
                    if(cond.order.empty())throw std::runtime_error("Empty order sequence");
                }else throw std::runtime_error("Unknown campaign condition");
                st.all.push_back(std::move(cond));
            }
            if(st.all.empty())throw std::runtime_error("Missing step conditions");
            next.steps.push_back(std::move(st));
        }
        if(next.steps.empty())throw std::runtime_error("Empty room");
        rooms.push_back(std::move(next));
    }
    if(rooms.empty() || rooms.back().steps.back().emit!=exitEvent)throw std::runtime_error("Unreachable campaign exit");
    world.events.subscribe(this,[](void *ctx,const GameEvent &e){static_cast<Campaign*>(ctx)->receive(e);});
    world.campaign=this;
}
bool Campaign::allowsControl(const PropControl &c)const{
    if(finished)return false;
    auto name=c.sequence>=0?std::string_view("SWITCH_PRESSED"):std::string_view(c.event);
    const auto &list=rooms[room].steps[step].controls;
    return std::find(list.begin(),list.end(),name)!=list.end();
}
bool Campaign::allowsBody(std::string_view socket)const{
    if(finished)return false;
    const auto &list=rooms[room].steps[step].bodies;
    return std::find(list.begin(),list.end(),socket)!=list.end();
}
void Campaign::receive(const GameEvent &e){
    if(finished)return;
    for(auto &c:current().all){
        switch(c.kind){
        case Kind::Event: if(e.name==c.value && e.active)c.seen=true;break;
        case Kind::Order:
            if(e.name==c.reset){c.progress=0;c.seen=false;}
            else if(e.name==c.value && !c.seen){
                int signal=lab->props.controls.at(e.source).signal;
                c.progress=signal==c.order[c.progress]?c.progress+1:0;c.seen=c.progress==int(c.order.size());
            }break;
        case Kind::Socket: if(e.source==c.slot && (e.name=="SOCKET_MATCHED" || e.name=="SOCKET_RELEASED"))c.seen=e.active;break;
        case Kind::Inventory:c.seen=lab->props.signals[c.slot]!=0;break;
        case Kind::Mode:break;
        }
    }
    pending=true;
}
void Campaign::observe(ViewMode mode,std::string_view subject){
    if(finished || subject.empty())return;
    for(auto &c:current().all)if(c.kind==Kind::Mode && !c.seen && c.subject==subject && c.value==modeNames[int(mode)]){
        c.seen=true;pending=true;
    }
}
void Campaign::requestHint(double now){
    if(finished || now<nextHint)return;
    ++stats.hints;
    hintText=current().hints[hintLevel].c_str();
    hintLevel=std::min(2,hintLevel+1);nextHint=now+20.;hintUntil=now+9.;
}
void Campaign::apply(const Step &completed){
    for(auto [id,value]:completed.signals)lab->props.signals[id]=value;
}
void Campaign::restore(Checkpoint point){
    if(point.room<0 || point.room>=int(rooms.size()) || point.step<0 ||
       point.step>=int(rooms[point.room].steps.size()) || (point.end && point.room+1!=int(rooms.size())))point={};
    stats=point.stats;room=point.room;step=point.step;finished=point.end;pending=false;hintLevel=0;hintUntil=nextHint=0;
    lab->resetRoom();
    auto &steps=rooms[room].steps;
    for(auto &s:steps)for(auto &c:s.all){c.seen=false;c.progress=0;}
    for(int i=0;i<(finished?int(steps.size()):step);++i){
        apply(steps[i]);
        for(int id:steps[i].seats){
            const auto &socket=lab->socketEntities()[id];
            for(auto &o:lab->editables())if(o.socket==size_t(id) && o.spec.tool!=EditTool::None){
                o.shape.resize(socket.spec.dimensions);o.shape.setShape(socket.shape);o.shape.advance(1);
                o.position=socket.spec.position;o.seated=o.moved=true;
            }
        }
    }
    for(auto &s:lab->props.sequences)if(lab->props.signals[s.output])s.next=s.length+1;
    for(auto &j:lab->props.joints)j.phase=lab->props.signals[j.signal]?1.f:0.f;
    for(auto &b:lab->buttons)if(b.propControl>=0)b.pressed=lab->props.signals[lab->props.controls[b.propControl].signal]!=0;
    lab->evaluateSockets();pending=false;
    ++revision;
}
void Campaign::update(){
    if(!pending || finished)return;
    pending=false;
    auto &s=current();
    for(auto &c:s.all){
        if(c.kind==Kind::Inventory)c.seen=lab->props.signals[c.slot]!=0;
        if(c.kind==Kind::Socket){
            c.seen=false;
            for(auto &socket:lab->socketEntities())if(socket.spec.output==c.slot){c.seen=socket.matched;break;}
        }
    }
    if(!std::all_of(s.all.begin(),s.all.end(),[](const Condition &c){return c.seen;}))return;
    apply(s);++revision;hintLevel=0;hintUntil=0;
    if(++step==int(rooms[room].steps.size())){
        step=0;
        if(room+1==int(rooms.size()))finished=s.emit==exitEvent;
        else ++room;
    }
    lab->events.emit(s.emit,-1);
    if(lab->traversal.power>=0 && std::any_of(s.signals.begin(),s.signals.end(),[&](auto sig){return sig.first==lab->traversal.power && sig.second;}))lab->events.emit("PORTAL_HUM_START",-1);
}
}
