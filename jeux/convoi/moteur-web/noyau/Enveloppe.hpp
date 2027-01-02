#pragma once
#include <Jolt/Jolt.h>
#include <Jolt/Core/StreamIn.h>
#include <Jolt/Core/StreamOut.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <cstring>
#include <string>

// Ce que Jolt écrit et relit de ses formes, en mémoire.
struct Sortie final : JPH::StreamOut {
    std::string o;
    void WriteBytes(const void* p, size_t n) override { o.append(static_cast<const char*>(p), n); }
    bool IsFailed() const override { return false; }
};
struct Entree final : JPH::StreamIn {
    const char* p; size_t reste; bool rate = false;
    Entree(const char* q, size_t n) : p(q), reste(n) {}
    void ReadBytes(void* q, size_t n) override { if (n > reste) { rate = true; std::memset(q, 0, n); return; } std::memcpy(q, p, n); p += n; reste -= n; }
    bool IsEOF() const override { return false; }
    bool IsFailed() const override { return rate; }
};

// La plus petite coque convexe autour de ces points, calculée `k` fois plus grande puis ramenée à sa taille. `k` est une puissance de deux : rien ne s'arrondit.
// why: Jolt tient pour nul tout triangle de moins d'un demi-millimètre carré, quelle que soit la pièce. Dans un éclat de pomme, bien des faces sont plus petites : il les fondait l'une dans l'autre jusqu'à replier la coque sur elle-même, sans fin ou jusqu'au refus
inline JPH::Ref<JPH::ConvexHullShape> enveloppe(const JPH::Array<JPH::Vec3>& l, float tolerance, float k = 1) {
    JPH::ConvexHullShapeSettings h(l, .0002f * k);
    h.mHullTolerance = tolerance * k; h.mMaxErrorConvexRadius *= k;
    for (auto& p : h.mPoints) p *= k;
    auto r = h.Create();
    if (!r.IsValid()) return nullptr;
    if (k == 1) return static_cast<JPH::ConvexHullShape*>(r.Get().GetPtr());
    Sortie s; r.Get()->SaveBinaryState(s);
    // L'ordre est celui de ConvexHullShape::SaveBinaryState.
    char* p = s.o.data(); const float c = 1 / k, c3 = c * c * c;
    auto fois = [&](int n, float f) { for (; n--; p += 4) { float x; std::memcpy(&x, p, 4); x *= f; std::memcpy(p, &x, 4); } };
    auto compte = [&] { JPH::uint32 n; std::memcpy(&n, p, 4); p += 4; return n; };
    p += sizeof(JPH::EShapeSubType) + sizeof(JPH::uint64) + sizeof(float);  // genre, matière, densité
    fois(3, c); fois(16, c3 * c * c); fois(6, c);                            // centre, inertie, boîte
    for (auto n = compte(); n--; p += 16) fois(4, c);                        // points, puis leurs faces
    { auto n = compte(); p += n * 4; }                                       // faces
    for (auto n = compte(); n--;) { p += 12; fois(1, c); }                   // plans
    { auto n = compte(); p += n; } { auto n = compte(); p += n * 2; }        // sommets de chaque face, faces de chaque sommet
    fois(1, c); fois(1, c3); fois(1, c);                                     // arrondi, volume, rayon intérieur
    if (p != s.o.data() + s.o.size()) return nullptr;
    Entree e(s.o.data(), s.o.size());
    auto q = JPH::Shape::sRestoreFromBinaryState(e);
    return q.IsValid() ? static_cast<JPH::ConvexHullShape*>(q.Get().GetPtr()) : nullptr;
}
// De combien agrandir ces points pour qu'ils tiennent un mètre ou plus.
inline float agrandir(const JPH::Array<JPH::Vec3>& l) {
    JPH::AABox b; for (auto& p : l) b.Encapsulate(p);
    float t = b.GetSize().ReduceMax(), k = 1;
    if (t > 1e-6f) while (t * k < 1) k *= 2;
    return k;
}
