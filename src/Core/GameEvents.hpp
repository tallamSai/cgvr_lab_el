#pragma once
#include <array>
#include <cstdint>
#include <string_view>
#include <stdexcept>
namespace rs {
// Names live in loaded level data or string literals. Logs store stable numeric source indices.
struct GameEvent {std::string_view name;int source=-1;bool active=true;};
class GameEvents {
    using Handler=void(*)(void*,const GameEvent&);
    struct Listener {void *context{};Handler callback{};};
    std::array<Listener,8> listeners{};
    std::array<GameEvent,64> log{};
    size_t listenerCount=0;
    uint64_t written=0;
public:
    void subscribe(void *context,Handler fn){
        if(!fn || listenerCount==listeners.size())throw std::logic_error("Event listener capacity");
        listeners[listenerCount++]={context,fn};
    }
    void emit(std::string_view name,int source,bool active=true){
        GameEvent event{name,source,active};
        log[written++%log.size()]=event;
        for(size_t i=0;i<listenerCount;++i)listeners[i].callback(listeners[i].context,event);
    }
    uint64_t count()const{return written;}
    const GameEvent &recent(size_t back=0)const{return log.at((written-1-back)%log.size());}
};
}
