#pragma once
// La simulation de l'établi sur son propre fil. L'image demande et lit, elle n'attend jamais un pas : elle montre le dernier instant complet.
// Chaque image demandée est jouée telle quelle, dans l'ordre : la partie est la même que sans fil, et aucun geste ne se perd. Rien d'Apple ici.
#include "Etabli.hpp"
#include <algorithm>
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#ifdef _WIN32
#include <windows.h>
#include <process.h>
#include <cerrno>
#else
#include <pthread.h>
#endif
#include <system_error>
#include <unordered_map>

namespace etabli {
/// Une copie de tout ce que l'image et la fenêtre lisent, entre deux `avancer`. Ne change plus une fois publiée.
struct Instant {
    uint64_t numero = 0, remises = 0, evenements = 0;   // publications, remises en place, événements depuis l'ouverture
    double temps = 0; std::vector<Piece> pieces; Tenue tenue; Survol survol;
    std::unordered_map<uint32_t, std::shared_ptr<const Forme>> formes;   // nées ou changées, et visibles ; partagées d'un instant à l'autre tant qu'elles ne changent pas
    std::vector<std::shared_ptr<const Relief>> reliefs;
    const Forme* forme(uint32_t id) const { auto i = formes.find(id); return i == formes.end() ? nullptr : i->second.get(); }
};

struct ReglagesFil {
    std::function<void()> debut;        // sur le fil, avant tout : sa priorité, son nom
    std::function<void()> remis;        // sur le fil, juste après une remise en place
    double retard = .1;                 // s demandées et pas encore jouées ; au-delà, le temps se perd mais pas les gestes
    int parImage = 2;                   // après un pas long, au plus tant d'images jouées par image montrée : on rattrape sans bond
};

/// M : Monde, ou un faux pour les essais. Pendant la vie du fil, lui seul touche à M. `demander`, `remettre`, `dernier`, `repos` : un seul fil, celui de l'image.
template <class M> class FilDe {
public:
    using Suite = std::function<void(const M&, const Commande&)>;
    /// `suite` : sur le fil, après chaque `avancer`. C'est là que le son lit les événements : il les a tous, une fois.
    FilDe(M& m, Suite suite, ReglagesFil r = {}) : m_(m), suite_(std::move(suite)), r_(std::move(r)) {
        publier();
        // why: un fil ordinaire du Mac n'a que 512 Ko de pile ; la simulation tournait jusqu'ici sur celui de l'écran, qui en a 8 Mo
#ifdef _WIN32
        fil_ = reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 8u << 20, lancer, this, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr));
        if (!fil_) throw std::system_error(errno, std::generic_category());
#else
        pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 8u << 20);
        const int e = pthread_create(&fil_, &a, [](void* x) -> void* { static_cast<FilDe*>(x)->vivre(); return nullptr; }, this); pthread_attr_destroy(&a);
        if (e) throw std::system_error(e, std::generic_category());
#endif
    }
    ~FilDe() {   // le pas en cours se finit, la suite est oubliée
        { std::lock_guard<std::mutex> v(verrou_); arret_ = true; }
        reveil_.notify_one();
#ifdef _WIN32
        WaitForSingleObject(fil_, INFINITE);
        CloseHandle(fil_);
#else
        pthread_join(fil_, nullptr);
#endif
    }
    FilDe(const FilDe&) = delete; FilDe& operator=(const FilDe&) = delete;

    /// Une image de plus à jouer.
    void demander(double dt, const Commande& c) {
        {   std::lock_guard<std::mutex> v(verrou_);
            if (!(dt > 0)) { if (!geste(c) && c.appui == appui_) return; dt = 1. / 960; }   // une image sans durée ne joue rien : son geste a droit à un instant
            appui_ = c.appui; attente_.push_back({dt, c}); credit_ = r_.parImage; serrer(r_.retard);
        }
        reveil_.notify_one();
    }
    /// Tout comme au départ. Ce qui était demandé avant n'a plus lieu d'être.
    void remettre() { { std::lock_guard<std::mutex> v(verrou_); attente_.clear(); remise_ = true; } reveil_.notify_one(); }
    /// Le dernier instant complet. Rendre l'ancien évite à l'image de libérer elle-même des formes lourdes.
    std::shared_ptr<const Instant> dernier(std::shared_ptr<const Instant> rendu = {}) {
        std::lock_guard<std::mutex> v(verrou_); if (rendu && rendu != instant_) rendus_.push_back(std::move(rendu)); return instant_;
    }
    /// Continue ce qui est demandé, sans rien ajouter.
    void reprendre() { { std::lock_guard<std::mutex> v(verrou_); credit_ = r_.parImage; } reveil_.notify_one(); }
    /// Plus rien à jouer ni en train de l'être.
    bool repos() const { std::lock_guard<std::mutex> v(verrou_); return attente_.empty() && !occupe_ && !remise_; }
    uint64_t fondues() const { std::lock_guard<std::mutex> v(verrou_); return fondues_; }   // images jouées en une seule avec la suivante, faute de temps

private:
    struct Image { double dt; Commande c; };
    static bool geste(const Commande& c) { return c.retourner || c.lacher || c.annuler || c.reposer || c.dx || c.dy || c.approche; }
    // Deux images se fondent si aucun geste n'y disparaît : même bouton, et jamais deux fois le même ordre bref
    static bool fondable(const Commande& a, const Commande& b) { return a.appui == b.appui && a.tourner == b.tourner && !(a.retourner && b.retourner) && !(a.lacher && b.lacher) && !(a.annuler && b.annuler) && !(a.reposer && b.reposer); }
    void serrer(double retard) {
        double t = 0; for (auto& x : attente_) t += x.dt;
        for (size_t i = 0; t > retard && i + 1 < attente_.size();) {
            auto &a = attente_[i], &b = attente_[i + 1]; if (!fondable(a.c, b.c)) { ++i; continue; }
            b.c.retourner |= a.c.retourner; b.c.lacher |= a.c.lacher; b.c.annuler |= a.c.annuler; b.c.reposer |= a.c.reposer; b.c.dx += a.c.dx; b.c.dy += a.c.dy; b.c.approche += a.c.approche;
            t -= std::min(a.dt, b.dt); b.dt = std::max(a.dt, b.dt); attente_.erase(attente_.begin() + long(i)); ++fondues_;
        }
    }
    void vivre() {
        if (r_.debut) r_.debut();
        std::unique_lock<std::mutex> v(verrou_);
        for (;;) {
            reveil_.wait(v, [&] { return arret_ || remise_ || (!attente_.empty() && credit_ > 0); }); if (arret_) return;
            occupe_ = true; auto vieux = std::move(rendus_); rendus_.clear();
            if (remise_) {
                remise_ = false; v.unlock(); vieux.clear(); m_.remettre(); formes_.clear(); reliefs_.clear(); ++remises_; if (r_.remis) r_.remis(); publier();
                v.lock(); serrer(0);                                    // le temps de la remise ne se rattrape pas, les gestes faits pendant restent
            } else {
                const Image x = attente_.front(); attente_.pop_front(); --credit_; v.unlock(); vieux.clear();
                m_.avancer(x.dt, x.c); evenements_ += m_.evenements().size(); if (suite_) suite_(m_, x.c); publier(); v.lock();
            }
            occupe_ = false;
        }
    }
    void publier() {
        auto n = std::make_shared<Instant>(); n->numero = ++numero_; n->remises = remises_; n->evenements = evenements_; n->temps = m_.temps(); n->pieces = m_.pieces(); n->tenue = m_.tenue(); n->survol = m_.survol();
        for (auto& p : n->pieces) if (p.visible) if (const Forme* f = m_.forme(p.forme)) { auto& c = n->formes[p.forme]; if (c) continue; auto i = formes_.find(p.forme); c = i != formes_.end() && i->second->version == f->version ? i->second : std::make_shared<const Forme>(*f); }
        formes_ = n->formes; const auto& l = m_.reliefs(); auto meme = [](const Relief& a, const Relief& b) { return a.version == b.version && a.piece == b.piece && a.largeur == b.largeur && a.hauteur == b.hauteur && a.origine.x == b.origine.x && a.origine.y == b.origine.y && a.origine.z == b.origine.z; };
        for (size_t i = 0; i < l.size(); ++i) n->reliefs.push_back(i < reliefs_.size() && meme(*reliefs_[i], l[i]) ? reliefs_[i] : std::make_shared<const Relief>(l[i]));
        reliefs_ = n->reliefs; std::shared_ptr<const Instant> x = std::move(n);
        { std::lock_guard<std::mutex> v(verrou_); instant_.swap(x); }   // l'ancien s'efface ici, hors du verrou
    }

    M& m_; Suite suite_; ReglagesFil r_;
#ifdef _WIN32
    static unsigned __stdcall lancer(void* x) { static_cast<FilDe*>(x)->vivre(); return 0; }
    HANDLE fil_ = nullptr;
#else
    pthread_t fil_{};
#endif
    // Au fil seul
    std::unordered_map<uint32_t, std::shared_ptr<const Forme>> formes_; std::vector<std::shared_ptr<const Relief>> reliefs_; uint64_t numero_ = 0, remises_ = 0, evenements_ = 0;
    // Sous le verrou, qui n'est jamais tenu pendant un calcul
    mutable std::mutex verrou_; std::condition_variable reveil_; std::deque<Image> attente_; std::vector<std::shared_ptr<const Instant>> rendus_; std::shared_ptr<const Instant> instant_;
    int credit_ = 0; uint64_t fondues_ = 0; bool arret_ = false, remise_ = false, occupe_ = false, appui_ = false;
};
using Fil = FilDe<Monde>;
}  // namespace etabli
