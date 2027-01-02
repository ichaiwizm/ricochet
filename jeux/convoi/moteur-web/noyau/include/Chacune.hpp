#pragma once
#include <algorithm>
#include <cstddef>
#if __has_include(<dispatch/dispatch.h>)
#include <dispatch/dispatch.h>
#endif

namespace sm {
#if defined(_WIN32)
void repartirWindows(size_t nombre, void* contexte, void (*faire)(void*, size_t));
#endif
// Le même travail pour chacun de n, réparti sur les cœurs par lots. À n'employer que si aucun ne lit ce qu'un autre écrit : le résultat est alors le même sur un fil ou sur dix.
// Trop peu nombreux, ils ne valent pas le réveil des autres cœurs.
template <size_t LOT = 16, size_t SEUIL = 4 * LOT, class F> void chacune(size_t n, const F& f) {
#if __has_include(<dispatch/dispatch.h>) || defined(_WIN32)
    struct Tout { size_t n; const F* f; } tout{n, &f};
    if (n >= SEUIL) {
        const auto nombre = (n + LOT - 1) / LOT;
        auto appliquer = [](void* p, size_t l) {
            auto& t = *static_cast<Tout*>(p);
            for (size_t i = l * LOT; i < std::min(t.n, (l + 1) * LOT); ++i) (*t.f)(i);
        };
#if defined(_WIN32)
        repartirWindows(nombre, &tout, appliquer);
#else
        dispatch_apply_f(nombre, DISPATCH_APPLY_AUTO, &tout, appliquer);
#endif
        return;
    }
#endif
    for (size_t i = 0; i < n; ++i) f(i);
}
}  // namespace sm
