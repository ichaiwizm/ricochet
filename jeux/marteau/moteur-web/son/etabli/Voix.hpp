#pragma once
// Ce qui passe du fil du jeu au fil du son, et ce qui sonne : une prise réelle pour l'attaque, des notes calculées pour le corps.
#include "SonEtabli.hpp"
#include "Prises.hpp"
#include "../Garde.hpp"
#include "Tete.hpp"
#include <array>
#include <atomic>
#include <cstdint>
namespace etabli::son {
constexpr int FE = SonEtabli::FREQUENCE, BLOC = 64, NOTES = 24, VOIX = 40, DURENT = 8;
constexpr uint32_t PERSONNE = 0xffffffffu;

/// Une note du corps : fréquence, temps pour perdre 60 dB, crête à un mètre.
struct Note { float f, dure, fort; };
struct Corps {
    std::array<Note, NOTES> n; int compte = 0;
    void ajouter(float f, float dure, float fort) { if (compte < NOTES && f > 35 && f < 19000 && fort > 0) n[size_t(compte++)] = {f, dure, fort}; }
};
/// Une prise jouée d'un trait. `coupe` : filtre qui retient l'aigu d'un coup faible, Hz. `reste` : secondes gardées avant le fondu, 0 : tout.
struct Trait { const Prise* prise = nullptr; float vitesse = 1, fort = 0, coupe = 20000, passe = 20, reste = 0; double retard = 0; };

struct Coup {                       // un choc
    V3 p; uint32_t piece = PERSONNE; double retard = 0; float contact = .001f; uint32_t graine = 1;  // contact : s, demi-sinus de la force
    std::array<Trait, 3> traits; Corps corps;
};
struct Dure {                       // ce qui continue tant qu'on le redit
    V3 p; uint64_t cle = 0; float fort = 0, vitesse = 1, coupe = 8000, passe = 80, bat = 0, couine = 0; const Famille* grains = nullptr; Corps corps; uint32_t graine = 1;
};
struct Ordre { enum Quoi : uint8_t { Frappe, Continue, Etouffe, Tete, Tais } quoi = Tais; Coup coup; Dure dure; uint32_t piece = 0; float combien = 0; OreilleEtabli tete; };

/// Un écrivain, un lecteur, aucun verrou.
struct File {
    static constexpr uint32_t N = 256; std::array<Ordre, N> o; std::atomic<uint32_t> ecrit{0}, lu{0};
    Ordre* place() { const uint32_t e = ecrit.load(std::memory_order_relaxed); return e - lu.load(std::memory_order_acquire) < N ? &o[e % N] : nullptr; }
    void pousser() { ecrit.store(ecrit.load(std::memory_order_relaxed) + 1, std::memory_order_release); }
};

struct Hasard { uint32_t h = 1; float un() { h ^= h << 13; h ^= h >> 17; h ^= h << 5; return float(h >> 8) / float(1 << 24); } float entre(float a, float b) { return a + (b - a) * un(); } };

/// Les notes d'un corps, en parallèle : chacune est un point qui tourne et s'éteint.
struct Notes {
    alignas(32) float a[NOTES], b[NOTES], y1[NOTES], y2[NOTES], e[NOTES]; int n = 0;
    void poser(const Corps&); void ajouter(const float* force, int n, float* s); void etouffer(float par_bloc); float reste() const;
};
class Melange {                     // tout le fil du son
public:
    void rendre(File&, float* G, float* D, int n, float volume);
    std::atomic<int> actives{0};
private:
    struct Sonne {
        bool la = false; Coup c; Notes notes; int attend = 0, force = 0, t = 0; double tete[3]{}; float bas[3]{}, haut[3]{}, etouffe = 1, garde = 1; sm::Oreilles o;
        bool bloc(float* s);
    };
    struct Suit {
        bool la = false; Dure d; Notes notes; int depuis = 0; float fort = 0, phase = 0, bas = 0, haut = 0, bas2 = 0, pousse = 0; Hasard sort; sm::Oreilles o;
        struct Grain { const Prise* p = nullptr; double x = 0; float v = 1, g = 0; int t = 0, n = 1; }; std::array<Grain, 4> grains; int prochain = 0;
        bool bloc(float* s);
    };
    void bloc(float*, float*); void ordres(File&); void place(V3 p, float (&d)[3], float& gain) const;
    std::array<Sonne, VOIX> v_; std::array<Suit, DURENT> d_; sm::Renvoi piece_; bool pose_ = false; OreilleEtabli tete_; float tenu_[2][BLOC]{}; int reste_ = 0, tais_ = 0; float volume_ = 0; sm::scene::Garde garde_;
};
}  // namespace etabli::son
