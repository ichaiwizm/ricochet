#pragma once
// Des bras en réserve pour les calculs qui tiennent dans une image. Le résultat ne dépend ni de leur nombre ni de leur ordre : chaque part est indépendante.
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <algorithm>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace etabli::casse {
/// Ce que la simulation a dû attendre, en temps réel : ne sert qu'à mesurer, ne décide de rien.
struct Attentes { std::atomic<double> pire{0}, tout{0}, calcul{0}; static Attentes& ici() { static Attentes a; return a; } void zero() { pire = tout = calcul = 0; }
    static double ms() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
    static void plus(std::atomic<double>& x, double v) { double a = x; while (a < v && !x.compare_exchange_weak(a, v)) {} } };
template <class T> T prendre(std::future<T>& f) { const double h = Attentes::ms(); T r = f.get(); const double d = Attentes::ms() - h; auto& a = Attentes::ici(); Attentes::plus(a.pire, d); a.tout = a.tout + d; return r; }
/// Regarder sans dormir, un instant : un fil qu'on réveille met parfois plus de temps à venir que le calcul n'en demande. Au choc, les calculs se suivent de près.
template <class F> bool guetter(F f) { const auto fin = std::chrono::steady_clock::now() + std::chrono::microseconds(200); do { for (int i = 0; i < 64; ++i) { if (f()) return true;
#if defined(__x86_64__)
    __builtin_ia32_pause();
#elif defined(__aarch64__)
    __asm__ __volatile__("yield");
#endif
} } while (std::chrono::steady_clock::now() < fin); return f(); }
#ifdef __EMSCRIPTEN__
// Le navigateur n'a qu'un fil : tout se fait à l'appel, dans le même ordre, avec le même résultat.
class Equipe { public: static Equipe& commune() { static Equipe e; return e; } void faire(size_t n, const std::function<void(size_t)>& f) { for (size_t i = 0; i < n; ++i) f(i); } };
class Atelier { public: static Atelier& commun() { static Atelier e; return e; } void faire(size_t n, const std::function<void(size_t)>& f) { for (size_t i = 0; i < n; ++i) f(i); } };
// Un calcul confié attend qu'on ait besoin de lui : ceux qui n'étaient que des prévisions ne coûtent rien.
template <class T> struct Promis : std::future<T> { Promis() = default; Promis(std::future<T>&& f) : std::future<T>(std::move(f)) {} Promis(Promis&&) = default; Promis& operator=(Promis&&) = default; };
template <class F> auto confier(F f) { using R = std::invoke_result_t<F>; return Promis<R>(std::async(std::launch::deferred, std::move(f))); }
class Rebut { public: static Rebut& commun() { static Rebut e; return e; } template <class T> void jeter(T&& x) { auto y = std::move(x); (void)y; } };
#else
class Equipe {
public:
    static Equipe& commune() { static Equipe e; return e; }
    /// f(part) pour chaque part de 0 à n. L'appelant travaille aussi et repart dès que toutes les parts sont faites, sans attendre un bras arrivé trop tard pour en prendre une.
    void faire(size_t n, const std::function<void(size_t)>& f) {
        std::unique_lock<std::mutex> seul(appel, std::try_to_lock); if (!seul || n < 2 || bras.empty()) { for (size_t i = 0; i < n; ++i) f(i); return; }
        auto l = std::make_shared<Lot>(); l->f = &f; l->n = n; { std::lock_guard<std::mutex> v(m); lot = l; ++tour; } reveil.notify_all(); aider(*l);
        if (guetter([&] { return l->faits == n; })) return;
        std::unique_lock<std::mutex> v(m); fini.wait(v, [&] { return l->faits == n; });
    }
private:
    struct Lot { const std::function<void(size_t)>* f; size_t n; std::atomic<size_t> suivant{0}, faits{0}; };
    Equipe() { const unsigned n = std::min(6u, std::max(2u, std::thread::hardware_concurrency()) - 1); for (unsigned i = 0; i < n; ++i) bras.emplace_back([this] { vivre(); }); }
    ~Equipe() { { std::lock_guard<std::mutex> v(m); arret = true; } reveil.notify_all(); for (auto& b : bras) b.join(); }
    void aider(Lot& l) { const size_t n = l.n; for (size_t i; (i = l.suivant++) < n;) { (*l.f)(i); if (++l.faits == n) { std::lock_guard<std::mutex> v(m); fini.notify_all(); } } }
    void vivre() {
        std::unique_lock<std::mutex> v(m); for (uint64_t vu = 0;;) {
            reveil.wait(v, [&] { return arret || tour != vu; }); if (arret) return;
            vu = tour; auto l = lot; v.unlock(); aider(*l); l.reset(); guetter([&] { return tour != vu || arret; }); v.lock();
        }
    }
    std::mutex m, appel; std::condition_variable reveil, fini; std::vector<std::thread> bras; std::shared_ptr<Lot> lot; std::atomic<uint64_t> tour{0}; std::atomic<bool> arret{false};
};
/// Les bras des découpes : plusieurs calculs à la fois, chacun peut en appeler un autre. L'appelant travaille aussi, et ne repart qu'une fois tout fini.
class Atelier {
public:
    static Atelier& commun() { static Atelier e; return e; }
    void faire(size_t n, const std::function<void(size_t)>& f) {
        if (n < 2 || bras.empty()) { for (size_t i = 0; i < n; ++i) f(i); return; }
        auto l = std::make_shared<Lot>(); l->f = &f; l->n = n; { std::lock_guard<std::mutex> v(m); file.push_back(l); } reveil.notify_all(); aider(*l);
        std::unique_lock<std::mutex> v(m); fini.wait(v, [&] { return l->faits == n; }); std::erase(file, l);
    }
private:
    struct Lot { const std::function<void(size_t)>* f; size_t n; std::atomic<size_t> suivant{0}, faits{0}; };
    Atelier() { const unsigned n = std::clamp(std::thread::hardware_concurrency() / 2, 1u, 6u); for (unsigned i = 0; i < n; ++i) bras.emplace_back([this] { vivre(); }); }
    ~Atelier() { { std::lock_guard<std::mutex> v(m); arret = true; } reveil.notify_all(); for (auto& b : bras) b.join(); }
    void aider(Lot& l) { for (size_t i; (i = l.suivant++) < l.n;) { (*l.f)(i); if (++l.faits == l.n) { std::lock_guard<std::mutex> v(m); fini.notify_all(); } } }
    std::shared_ptr<Lot> prochain() const { for (auto& l : file) if (l->suivant < l->n) return l; return nullptr; }
    void vivre() { std::unique_lock<std::mutex> v(m); for (;;) { std::shared_ptr<Lot> l; reveil.wait(v, [&] { return arret || (l = prochain()); }); if (arret) return; v.unlock(); aider(*l); l.reset(); v.lock(); } }
    std::mutex m; std::condition_variable reveil, fini; std::vector<std::thread> bras; std::vector<std::shared_ptr<Lot>> file; bool arret = false;
};
/// Ce qui se calcule à côté pendant plusieurs images. Les fils restent d'une fois sur l'autre : en créer un au moment du choc prenait jusqu'à dix millisecondes.
template <class T> struct Promis : std::future<T> {
    Promis() = default; Promis(std::future<T>&& f) : std::future<T>(std::move(f)) {} Promis(Promis&&) = default; Promis& operator=(Promis&& b) { finir(); std::future<T>::operator=(std::move(b)); return *this; } ~Promis() { finir(); }
private: void finir() { if (this->valid()) this->wait(); }  // rien ne survit à celui qui l'a demandé
};
class Commis {
public:
    static Commis& communs() { static Commis e; return e; }
    void donner(std::function<void()> f) { std::lock_guard<std::mutex> v(m); file.push_back(std::move(f)); if (libres < file.size()) bras.emplace_back([this] { vivre(); }); else reveil.notify_one(); }
private:
    Commis() { Atelier::commun(); Equipe::commune(); }  // ils servent aux calculs : à défaire après eux
    ~Commis() { { std::lock_guard<std::mutex> v(m); arret = true; } reveil.notify_all(); for (auto& b : bras) b.join(); }
    void vivre() { std::unique_lock<std::mutex> v(m); for (;;) { ++libres; reveil.wait(v, [&] { return arret || !file.empty(); }); --libres; if (file.empty()) return; auto f = std::move(file.front()); file.erase(file.begin()); v.unlock(); f(); f = nullptr; v.lock(); } }
    std::mutex m; std::condition_variable reveil; std::vector<std::thread> bras; std::vector<std::function<void()>> file; size_t libres = 0; bool arret = false;
};
template <class F> auto confier(F f) { using R = std::invoke_result_t<F>; auto t = std::make_shared<std::packaged_task<R()>>(std::move(f)); Promis<R> p(t->get_future()); Commis::communs().donner([t] { (*t)(); }); return p; }
/// Rendre des dizaines de mégaoctets bloque la mémoire de tout le monde : un seul fil s'en charge, un peu plus tard, une chose après l'autre.
class Rebut {
public:
    static Rebut& commun() { static Rebut e; return e; }
    template <class T> void jeter(T&& x) { auto y = std::make_shared<std::decay_t<T>>(std::move(x)); { std::lock_guard<std::mutex> v(m); file.push_back(std::move(y)); } reveil.notify_one(); }
private:
    Rebut() { Commis::communs(); fil = std::thread([this] { vivre(); }); }
    ~Rebut() { { std::lock_guard<std::mutex> v(m); arret = true; } reveil.notify_all(); fil.join(); }
    void vivre() { std::unique_lock<std::mutex> v(m); for (;;) { reveil.wait(v, [&] { return arret || !file.empty(); }); if (file.empty()) return; reveil.wait_for(v, std::chrono::milliseconds(40), [&] { return arret; }); auto x = std::move(file.front()); file.erase(file.begin()); v.unlock(); x.reset(); v.lock(); } }
    std::mutex m; std::condition_variable reveil; std::vector<std::shared_ptr<void>> file; bool arret = false; std::thread fil;
};
#endif
/// Découpe : f(de, a) par paquets d'au moins `grain`.
template <class F> void repartir(size_t n, size_t grain, F f) { const size_t K = std::min<size_t>(8, n / std::max<size_t>(1, grain)); if (K < 2) { if (n) f(size_t(0), n); return; } Atelier::commun().faire(K, [&](size_t k) { f(n * k / K, n * (k + 1) / K); }); }
/// Coupe 0..n en parts égales : f(de, a).
template <class F> void partager(size_t n, F f) { constexpr size_t K = 24; Equipe::commune().faire(K, [&](size_t k) { f(n * k / K, n * (k + 1) / K); }); }
}  // namespace etabli::casse
