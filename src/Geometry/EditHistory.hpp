#pragma once
#include "Geometry/MorphMesh.hpp"
#include <glm/gtc/quaternion.hpp>
namespace rs {
// The parameter block regenerates the grid. Only vertices whose sculpt offsets
// actually changed need storing, with exact before/after bits (no quantisation).
class EditHistory {
    struct State {
        MorphMesh::Parameters mesh;
        glm::vec3 position;
        glm::quat rotation;
        bool operator==(const State &b) const {
            return mesh == b.mesh && position == b.position && rotation == b.rotation;
        }
    };
    struct Delta {
        unsigned index;
        glm::vec3 before, after;
    };
    struct Entry {
        State before{}, after{};
        std::vector<Delta> deltas;
    };
    int capacity;
    std::vector<Entry> entries;
    std::vector<glm::vec3> scratch;
    State start{};
    int first = 0, cursor = 0, count = 0;
    bool open = false;

  public:
    explicit EditHistory(size_t vertices,bool developer=false) : capacity(developer?50:10),entries(capacity), scratch(vertices) {
        for (auto &e : entries)
            e.deltas.reserve(vertices);
    }
    void clear(){first=cursor=count=0;open=false;}
    bool pending() const { return open; }
    template <class Object> void begin(const Object &o) {
        if (open)
            return;
        start = {o.shape.parameters(), o.position, o.rotation};
        std::copy(o.shape.displacements().begin(), o.shape.displacements().end(), scratch.begin());
        open = true;
    }
    template <class Object> void finish(const Object &o) {
        if (!open)
            return;
        open = false;
        State end{o.shape.parameters(), o.position, o.rotation};
        const auto &now = o.shape.displacements();
        if (start == end && scratch == now)
            return;
        if (cursor == capacity) {
            first = (first + 1) % capacity;
            --cursor;
        }
        auto &e = entries[(first + cursor) % capacity];
        e.before = start;
        e.after = end;
        e.deltas.clear();
        for (unsigned i = 0; i < now.size(); ++i)
            if (scratch[i] != now[i])
                e.deltas.push_back({i, scratch[i], now[i]});
        count = ++cursor;
    }
    template <class Object> bool travel(Object &o, bool redo) {
        if (redo ? cursor == count : cursor == 0)
            return false;
        auto &e = entries[(first + cursor - (redo ? 0 : 1)) % capacity];
        auto &s = redo ? e.after : e.before;
        std::copy(o.shape.displacements().begin(), o.shape.displacements().end(), scratch.begin());
        for (auto &d : e.deltas)
            scratch[d.index] = redo ? d.after : d.before;
        o.shape.restore(s.mesh, scratch.data());
        o.position = s.position;
        o.rotation = s.rotation;
        o.moved = true;
        cursor += redo ? 1 : -1;
        return true;
    }
    void rejectTravel(bool redo) { cursor += redo ? -1 : 1; }
};
} // namespace rs
