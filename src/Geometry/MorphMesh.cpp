#include "Geometry/MorphMesh.hpp"
#include <cmath>
#include <map>
#include <stdexcept>
namespace rs {
float ColliderDescription::rayDistance(glm::vec3 origin, glm::vec3 direction) const {
    float nearT = 0.f, farT = 1e20f;
    for (int k = 0; k < 3; ++k) {
        if (std::abs(direction[k]) < 1e-8f) {
            if (origin[k] < lo[k] || origin[k] > hi[k])
                return -1.f;
            continue;
        }
        float a = (lo[k] - origin[k]) / direction[k], b = (hi[k] - origin[k]) / direction[k];
        nearT = std::max(nearT, std::min(a, b));
        farT = std::min(farT, std::max(a, b));
        if (nearT > farT)
            return -1.f;
    }
    return nearT;
}
MorphMesh::MorphMesh(glm::vec3 size) : initialSize(size), size(size) {
    if (!glm::all(glm::greaterThan(size, glm::vec3(0))))
        throw std::invalid_argument("Invalid morph dimensions");
    // Each face owns UV vertices. Its signed basis has cross(U,V) == outward normal.
    const glm::vec3 u[] = {{0, 0, -1}, {0, 0, 1}, {1, 0, 0}, {1, 0, 0}, {1, 0, 0}, {-1, 0, 0}};
    const glm::vec3 v[] = {{0, 1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}, {0, 1, 0}, {0, 1, 0}};
    for (int f = 0; f < 6; ++f) {
        auto normal = glm::cross(u[f], v[f]);
        for (int j = 0; j < row; ++j)
            for (int i = 0; i < row; ++i) {
                glm::vec2 uv(float(i) / cells, float(j) / cells);
                auto cube = normal + (2 * uv.x - 1) * u[f] + (2 * uv.y - 1) * v[f];
                // Map concentric square contours onto disks on the two cylinder caps.
                glm::vec2 xz(cube.x, cube.z);
                if (glm::dot(xz, xz) > 0.f)
                    xz = glm::normalize(xz) * std::max(std::abs(cube.x), std::abs(cube.z));
                targets.push_back(
                    {cube * .5f, glm::normalize(cube) * .5f, glm::vec3(xz.x, cube.y, xz.y) * .5f});
                Vertex vert;
                vert.position = cube * .5f * size;
                vert.normal = normal;
                vert.tangent = {u[f], 1};
                vert.uv[0] = vert.uv[1] = uv;
                mesh.vertices.push_back(vert);
                if (i < cells && j < cells) {
                    unsigned a = f * faceSize + j * row + i;
                    mesh.indices.insert(mesh.indices.end(), {a, a + 1, a + row, a + 1, a + row + 1, a + row});
                }
            }
    }
    // Link identical boundary coordinates once. UV charts retain independent tangents.
    std::map<std::array<int, 3>, Seam> borders;
    for (int k = 0; k < int(targets.size()); ++k) {
        int i = k % row, j = (k / row) % row;
        if (i && j && i < cells && j < cells)
            continue;
        auto xyz = glm::ivec3(glm::round(targets[k][0] * float(2 * cells)));
        auto &group = borders[{xyz.x, xyz.y, xyz.z}];
        group.copy[group.count++] = k;
    }
    for (const auto &entry : borders)
        seams.push_back(entry.second);
    previousNormals.resize(mesh.vertices.size());
    tangentU.resize(mesh.vertices.size());
    bounds.lo = -size * .5f;
    bounds.hi = size * .5f;
    original = mesh.vertices;
    offsets.resize(original.size(), glm::vec3(0));
    reset();
    uploaded();
}
void MorphMesh::changed(size_t i) {
    firstDirty = std::min(firstDirty, i);
    endDirty = std::max(endDirty, i + 1);
}
void MorphMesh::evaluate() {
    for (size_t i = 0; i < original.size(); ++i) {
        const auto &t = targets[i];
        glm::vec3 surface;
        if(radialPath)surface=glm::mix(t[0],t[2],blendValue*.5f);
        else if (blendValue == std::floor(blendValue))
            surface = t[int(blendValue)];
        else if (blendValue < 1) {
            // A radial Lp ball tends to a cube as p approaches infinity and is a sphere at p=2.
            auto d = t[0] * 2.f;
            float p = 2.f / blendValue;
            float norm =
                std::pow(std::pow(std::abs(d.x), p) + std::pow(std::abs(d.y), p) + std::pow(std::abs(d.z), p),
                         1.f / p);
            surface = t[0] / norm;
        } else {
            float f = blendValue - 1.f, p = 2.f / (1.f - f);
            auto d = glm::mix(t[0], t[2], f) * 2.f;
            float r = glm::length(glm::vec2(d.x, d.z)), h = std::abs(d.y), m = std::max(r, h);
            // Normalize before exponentiation to stay finite near flat cylinder caps.
            float norm = m * std::pow(std::pow(r / m, p) + std::pow(h / m, p), 1.f / p);
            surface = .5f * d / norm;
        }
        glm::vec3 p = size * (surface + offsets[i]);
        if (p != mesh.vertices[i].position) {
            changed(i);
        }
        mesh.vertices[i].position = p;
    }
    rebuildFrames();
}
void MorphMesh::rebuildFrames() {
    if (!dirty())
        return;
    bounds.lo = bounds.hi = mesh.vertices.front().position;
    bounds.maxBrushOffset = glm::vec3(0);
    const size_t lo = 0, hi = mesh.vertices.size();
    // Central differences use adjacent UV samples, one-sided on the chart boundary.
    for (size_t k = lo; k < hi; ++k) {
        if (bounds.sculpted)
            bounds.maxBrushOffset = glm::max(bounds.maxBrushOffset, glm::abs(offsets[k] * size));
        bounds.lo = glm::min(bounds.lo, mesh.vertices[k].position);
        bounds.hi = glm::max(bounds.hi, mesh.vertices[k].position);
        previousNormals[k] = mesh.vertices[k].normal;
        int i = k % row, j = (k / row) % row;
        auto u = mesh.vertices[k + (i < cells)].position - mesh.vertices[k - (i > 0)].position;
        auto v = mesh.vertices[k + row * (j < cells)].position - mesh.vertices[k - row * (j > 0)].position;
        auto cross = glm::cross(u, v);
        mesh.vertices[k].normal =
            glm::dot(cross, cross) > 1e-18f ? glm::normalize(cross) : original[k].normal;
        tangentU[k] = u;
    }
    // All copies of a touched seam must use fresh, unblended chart normals.
    // The derivative pass above covers all charts even for a partial brush edit.
    for (const auto &seam : seams) {
        glm::vec3 all(0), sides(0);
        for (int j = 0; j < seam.count; ++j) {
            int k = seam.copy[j], face = k / faceSize;
            all += mesh.vertices[k].normal;
            if (face != 2 && face != 3)
                sides += mesh.vertices[k].normal;
        }
        for (int j = 0; j < seam.count; ++j) {
            int k = seam.copy[j], face = k / faceSize;
            auto &n = mesh.vertices[k].normal;
            auto side =
                (face != 2 && face != 3 && glm::dot(sides, sides) > 1e-12f) ? glm::normalize(sides) : n;
            auto blend = weights.x * n + weights.y * (glm::dot(all, all) > 1e-12f ? glm::normalize(all) : n) +
                         weights.z * side;
            if (glm::dot(blend, blend) > 1e-12f)
                n = glm::normalize(blend);
        }
    }
    for (size_t k = lo; k < hi; ++k) {
        auto n = mesh.vertices[k].normal;
        auto t = tangentU[k] - n * glm::dot(tangentU[k], n);
        auto oldT = mesh.vertices[k].tangent;
        mesh.vertices[k].tangent =
            glm::vec4(glm::dot(t, t) > 1e-18f ? glm::normalize(t) : glm::vec3(original[k].tangent), 1);
        if (mesh.vertices[k].tangent != oldT || mesh.vertices[k].normal != previousNormals[k])
            changed(k);
    }
}
void MorphMesh::reset() {
    std::copy(original.begin(), original.end(), mesh.vertices.begin());
    std::fill(offsets.begin(), offsets.end(), glm::vec3(0));
    bounds = {Shape::Cube, -initialSize * .5f, initialSize * .5f, false, false};
    size = initialSize;
    blendValue = startBlend = 0;
    weights = {1, 0, 0};
    target = Shape::Cube;
    phase = 1;
    firstDirty = 0;
    endDirty = original.size();
    evaluate();
}
void MorphMesh::restore(const Parameters &p, const glm::vec3 *displacement) {
    std::copy_n(displacement, offsets.size(), offsets.begin());
    bounds.sculpted = std::any_of(offsets.begin(), offsets.end(), [](auto d) { return d != glm::vec3(0); });
    size = p.size;
    startBlend = p.startBlend;
    phase = p.phase;
    target = p.target;
    firstDirty = 0;
    endDirty = offsets.size();
    sampleBlend(p.blend);
}

void MorphMesh::stretch(int axis, float metres) {
    auto dimensions = bounds.dimensions();
    dimensions[axis] = glm::clamp(dimensions[axis] + metres, .10f, 4.f);
    resize(dimensions);
}
bool MorphMesh::resize(glm::vec3 dimensions) {
    auto old = bounds.dimensions();
    for (int k = 0; k < 3; ++k)
        if (!std::isfinite(dimensions[k]) || dimensions[k] < .1f || dimensions[k] > 4.f)
            return false;
    if (old == dimensions)
        return false;
    auto nextSize = size * (dimensions / old);
    if (bounds.sculpted && glm::length(bounds.maxBrushOffset * (nextSize / size)) > .100001f) {
        // Attenuate sculpt detail only when a resize would exceed the physical
        // brush limit. Refitting the three base scales keeps the requested extents.
        float low = 0.f, high = 1.f;
        glm::vec3 fitting = dimensions;
        for (int iteration = 0; iteration < 16; ++iteration) {
            float f = .5f * (low + high);
            glm::vec3 lo(1e20f), hi(-1e20f);
            for (size_t i = 0; i < offsets.size(); ++i) {
                auto unit = mesh.vertices[i].position / size - (1.f - f) * offsets[i];
                lo = glm::min(lo, unit);
                hi = glm::max(hi, unit);
            }
            auto scale = dimensions / (hi - lo);
            bool valid = std::all_of(offsets.begin(), offsets.end(), [&](glm::vec3 offset) {
                auto d = f * offset * scale;
                return glm::dot(d, d) <= .01f;
            });
            if (valid) {
                low = f;
                fitting = scale;
            } else
                high = f;
        }
        for (auto &offset : offsets)
            offset *= low;
        nextSize = fitting;
    }
    size = nextSize;
    evaluate();
    return true;
}
void MorphMesh::sampleBlend(float value) {
    blendValue = glm::clamp(value, 0.f, 2.f);
    weights = {std::max(1.f - blendValue, 0.f), 1.f - std::abs(blendValue - 1.f),
               std::max(blendValue - 1.f, 0.f)};
    if(radialPath)weights={1.f-blendValue*.5f,0,blendValue*.5f};
    bounds.shape = Shape(int(std::round(blendValue)));
    bounds.transitioning = animating() || blendValue != std::round(blendValue);
    evaluate();
}
void MorphMesh::setBlend(float value) {
    phase = 1;
    target = Shape(int(std::round(glm::clamp(value, 0.f, 2.f))));
    sampleBlend(value);
}
void MorphMesh::setShape(Shape shape) {
    bounds.shape = shape;
    bounds.transitioning = true;
    target = shape;
    startBlend = blendValue;
    phase = 0;
}
void MorphMesh::cycle() { setShape(Shape((int(target) + 1) % 3)); }
bool MorphMesh::advance(float seconds) {
    if (!animating())
        return false;
    phase = std::min(1.f, phase + seconds / .48f);
    sampleBlend(glm::mix(startBlend, float(int(target)), phase * phase * (3.f - 2.f * phase)));
    return true;
}
bool MorphMesh::pick(glm::vec3 origin, glm::vec3 dir, SurfaceHit &hit) const {
    // Exact closest two-sided triangle hit keeps the brush on curved and previously bulged surfaces.
    float nearest = 1e20f;
    glm::vec3 normal{};
    for (size_t i = 0; i < mesh.indices.size(); i += 3) {
        auto a = mesh.vertices[mesh.indices[i]].position;
        auto u = mesh.vertices[mesh.indices[i + 1]].position - a,
             v = mesh.vertices[mesh.indices[i + 2]].position - a;
        auto h = glm::cross(dir, v);
        float det = glm::dot(u, h);
        if (std::abs(det) < 1e-9f)
            continue;
        auto delta = origin - a, q = glm::cross(delta, u);
        float s = glm::dot(delta, h) / det, t = glm::dot(dir, q) / det, dist = glm::dot(v, q) / det;
        if (s < 0 || t < 0 || s + t > 1 || dist < 0 || dist >= nearest)
            continue;
        nearest = dist;
        normal = glm::normalize(glm::cross(u, v));
    }
    if (nearest == 1e20f)
        return false;
    hit = {origin + dir * nearest, normal};
    return true;
}
void MorphMesh::sculpt(const SurfaceHit &hit, float radius, float amount) {
    for (size_t i = 0; i < offsets.size(); ++i) {
        auto v = mesh.vertices[i].position - hit.point;
        float t = 1.f - glm::dot(v, v) / (radius * radius);
        if (t <= 0)
            continue;
        auto displacement = offsets[i] * size + t * t * amount * hit.normal;
        float length = glm::length(displacement);
        offsets[i] = displacement * (length > .10f ? .10f / length : 1.f) / size;
    }
    bounds.sculpted = true;
    evaluate();
}
bool MorphMesh::brushRay(glm::vec3 origin, glm::vec3 dir, float radius, float amount) {
    SurfaceHit hit;
    if (!pick(origin, dir, hit))
        return false;
    sculpt(hit, radius, amount);
    return true;
}
} // namespace rs
