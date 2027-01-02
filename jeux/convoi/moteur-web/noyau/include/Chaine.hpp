#pragma once
#include <array>
#include <atomic>
#include <memory>
#include <vector>
#if __has_include(<dispatch/dispatch.h>)
#include <dispatch/dispatch.h>
#endif

namespace sm {
// Un travail à deux, sur deux choses que d'autres travaux touchent aussi. Rangés dans l'ordre où un seul fil les ferait.
struct Maillon {
    std::array<size_t, 2> qui{};
    std::array<int, 2> suite{-1, -1};  // le travail suivant sur chacune des deux choses
    int attend = 0;                    // ceux d'avant qui ne sont pas finis
};
// `lire(k)` regarde les deux choses et dit s'il faut y toucher ; `ecrire(k, c)` ne touche qu'à la chose c. Chaque travail part dès que ses deux choses sont libres : le résultat est celui d'un seul fil, dans l'ordre.
template <class L, class E> void enchainer(const std::vector<Maillon>& m, const L& lire, const E& ecrire) {
#if __has_include(<dispatch/dispatch.h>)
    struct Tout {
        const std::vector<Maillon>& m; const L& lire; const E& ecrire; std::unique_ptr<std::atomic<int>[]> attend; dispatch_group_t groupe; dispatch_queue_t file;
        struct Part { Tout* t; int k, c; };  // c : -1 lire, sinon le côté à écrire
        void lancer(int k, int c) { dispatch_group_async_f(groupe, file, new Part{this, k, c}, [](void* p) { auto x = std::unique_ptr<Part>(static_cast<Part*>(p)); x->t->faire(x->k, x->c); }); }
        // Le fil qui libère un travail le fait lui-même ; il ne réveille un autre cœur que pour le second.
        void faire(int k, int c) {
            while (k >= 0) {
                if (c < 0) { if (lire(k)) { lancer(k, 1); c = 0; } else { int a = libre(k, 0), b = libre(k, 1); if (a >= 0 && b >= 0) lancer(b, -1); k = a >= 0 ? a : b; continue; } }
                ecrire(k, c); k = libre(k, c); c = -1;
            }
        }
        int libre(int k, int c) { int s = m[k].suite[c]; return s >= 0 && --attend[s] == 0 ? s : -1; }
    } t{m, lire, ecrire, std::make_unique<std::atomic<int>[]>(m.size()), dispatch_group_create(), dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0)};
    for (size_t k = 0; k < m.size(); ++k) t.attend[k] = m[k].attend;
    for (size_t k = 0; k < m.size(); ++k) if (!m[k].attend) t.lancer(int(k), -1);
    dispatch_group_wait(t.groupe, DISPATCH_TIME_FOREVER); dispatch_release(t.groupe);
#else
    for (size_t k = 0; k < m.size(); ++k) if (lire(k)) { ecrire(k, 0); ecrire(k, 1); }
#endif
}
}  // namespace sm
