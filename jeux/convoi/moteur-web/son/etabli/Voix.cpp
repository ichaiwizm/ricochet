// Le fil du son : les voix, la tête, la pièce, le dernier étage. Ni verrou, ni allocation, ni fichier.
#include "Voix.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
namespace etabli::son {
namespace {
constexpr float PI = 3.14159265f, REFERENCE = .70f, PRES = .38f;   // m : distance où un coup garde son niveau écrit, puis la plus courte comptée
constexpr float NIVEAU = .36f;                                      // un coup franc reste sous la retenue du dernier étage : un coup fort doit s'entendre plus fort
constexpr float PIECE = .55f;                                       // part de l'atelier autour : outils, bois et chiffons rendent moins que des murs nus
const sm::Salle ATELIER{4.6f, 3.8f, 2.5f, .34f};                    // supposé : un petit atelier meublé
float un(float f) { return 1 - std::exp(-2 * PI * std::min(f, 23000.f) / FE); }
float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
}  // namespace

void Notes::poser(const Corps& c) {
    n = c.compte;
    for (int i = 0; i < NOTES; ++i) {
        a[i] = b[i] = y1[i] = y2[i] = e[i] = 0; if (i >= n) continue;
        const Note& m = c.n[size_t(i)]; const float w = 2 * PI * m.f / FE, r = std::exp(-6.9078f / (std::max(m.dure, .002f) * FE));
        a[i] = 2 * r * std::cos(w); b[i] = -r * r; e[i] = m.fort * std::sin(w);   // une impulsion de somme 1 donne la crête `fort`
    }
}
void Notes::ajouter(const float* force, int k, float* s) {
    for (int t = 0; t < k; ++t) {
        const float f = force[t]; float somme = 0;
        for (int i = 0; i < NOTES; ++i) { const float y = a[i] * y1[i] + b[i] * y2[i] + e[i] * f; y2[i] = y1[i]; y1[i] = y; somme += y; }
        s[t] += somme;
    }
}
void Notes::etouffer(float r) { for (int i = 0; i < n; ++i) { y1[i] *= r; y2[i] *= r; } }
float Notes::reste() const { float s = 0; for (int i = 0; i < n; ++i) s += y1[i] * y1[i] + y2[i] * y2[i]; return s; }

namespace {
/// Une prise à la vitesse voulue, quatre points par échantillon.
inline float lire(const std::vector<float>& x, double t) {
    const int i = int(t); if (i < 0 || i + 2 >= int(x.size())) return 0;
    const float u = float(t - i), p = i ? x[size_t(i - 1)] : 0, q = x[size_t(i)], r = x[size_t(i + 1)], s = x[size_t(i + 2)];
    return q + .5f * u * (r - p + u * (2 * p - 5 * q + 4 * r - s + u * (3 * (q - r) + s - p)));
}
}  // namespace

bool Melange::Sonne::bloc(float* s) {
    int debut = 0; if (attend > 0) { debut = std::min(attend, BLOC); attend -= debut; if (debut == BLOC) return true; }
    float f[BLOC] = {}; const int duree = std::max(2, int(c.contact * FE)); bool vit = t < duree;
    for (int i = debut; i < BLOC && t < duree; ++i, ++t) f[i] = .5f * PI / float(duree) * std::sin(PI * (float(t) + .5f) / float(duree));
    notes.ajouter(f + debut, BLOC - debut, s + debut);
    for (int k = 0; k < 3; ++k) {
        Trait& q = c.traits[size_t(k)]; if (!q.prise) continue;
        const auto& x = q.prise->x; const float g = un(q.coupe), h = un(q.passe); const double fin = q.reste > 0 ? std::min(double(q.reste) * FE, double(x.size())) : double(x.size());
        for (int i = debut; i < BLOC; ++i) {
            if (q.retard > 0) { q.retard -= 1; continue; }
            if (tete[k] >= fin) { q.prise = nullptr; break; }
            const double r = fin - tete[k]; const float fond = float(std::min(1., r / std::min(.45 * fin, 4800.)));
            bas[k] += g * (lire(x, tete[k]) - bas[k]); haut[k] += h * (bas[k] - haut[k]); s[i] += (bas[k] - haut[k]) * q.fort * fond * fond * garde; tete[k] += q.vitesse;
        }
        vit = vit || q.prise;
    }
    if (etouffe < 1) { notes.etouffer(etouffe); garde *= etouffe; }
    return vit || notes.reste() > 1e-10f;
}

bool Melange::Suit::bloc(float* s) {
    depuis += BLOC; const float veut = depuis > FE / 14 ? 0 : d.fort;             // plus rien depuis 70 ms : il s'éteint seul
    float f[BLOC]; const float g = un(d.coupe), h = un(d.passe); const float pas = std::max(d.bat, 0.f) / FE;
    for (int i = 0; i < BLOC; ++i) {
        fort += (veut - fort) * (veut > fort ? .004f : .0016f); float x = 0;
        if (d.grains && --prochain <= 0) {                                        // de petits morceaux d'une vraie prise, pris au hasard : jamais deux fois le même frottement
            for (auto& q : grains) if (!q.p) { q.p = &d.grains->v[size_t(sort.un() * float(d.grains->v.size()))]; const int n = int(FE * .001f * sort.entre(45, 95)); const double large = double(q.p->x.size()) - n * 1.7 - 4;
                q.x = large > 0 ? sort.un() * large : 0; q.v = std::clamp(d.vitesse * sort.entre(.93f, 1.07f), .5f, 1.6f); q.g = sort.entre(.75f, 1.1f); q.t = 0; q.n = n; break; }
            prochain = int(FE * .001f * sort.entre(22, 36));
        }
        for (auto& q : grains) if (q.p) { const float u = float(q.t) / float(q.n); x += lire(q.p->x, q.x) * q.g * std::sin(PI * u) * .8f; q.x += q.v; if (++q.t >= q.n) q.p = nullptr; }
        if (!d.grains) x = .5f * (sort.un() - .5f);
        phase += pas; float coup = 0;                                             // colle, puis lâche : c'est ce qui fait couiner
        if (phase >= 1) { phase -= std::floor(phase); phase -= .5f * (sort.un() - .5f) * .35f; pousse = sort.entre(.55f, 1.f); }
        if (d.couine > 0) { coup = pousse * d.couine; pousse *= .82f; }
        bas += g * (x - bas); bas2 += h * (bas - bas2); s[i] += (bas - bas2) * fort; f[i] = (coup + .12f * (bas - bas2)) * fort;
    }
    notes.ajouter(f, BLOC, s);
    return !(veut == 0 && fort < 1e-5f && notes.reste() < 1e-9f);
}

void Melange::place(V3 p, float (&d)[3], float& gain) const {
    const V3 a{p.x - tete_.p.x, p.y - tete_.p.y, p.z - tete_.p.z}, r = tete_.droite, h = tete_.haut, v{h.y * r.z - h.z * r.y, h.z * r.x - h.x * r.z, h.x * r.y - h.y * r.x};
    const float l = std::max(std::sqrt(dot(a, a)), 1e-3f); d[0] = dot(a, r) / l; d[1] = dot(a, v) / l; d[2] = dot(a, h) / l;
    const float n = std::sqrt(std::max(d[0] * d[0] + d[1] * d[1] + d[2] * d[2], 1e-6f)); for (float& x : d) x /= n; if (!(n > .1f)) { d[0] = d[2] = 0; d[1] = 1; }
    gain = NIVEAU * REFERENCE / std::max(l, PRES);
}

void Melange::ordres(File& f) {
    uint32_t l = f.lu.load(std::memory_order_relaxed); const uint32_t e = f.ecrit.load(std::memory_order_acquire);
    for (; l != e; ++l) {
        const Ordre& o = f.o[l % File::N];
        if (o.quoi == Ordre::Tete) tete_ = o.tete;
        else if (o.quoi == Ordre::Tais) tais_ = 480;
        else if (o.quoi == Ordre::Etouffe) { for (auto& v : v_) if (v.la && v.c.piece == o.piece && v.attend <= 0) v.etouffe = std::min(v.etouffe, o.combien); }
        else if (o.quoi == Ordre::Frappe) {
            for (auto& v : v_) if (!v.la) {
                v.la = true; v.c = o.coup; v.notes.poser(o.coup.corps); v.attend = int(o.coup.retard * FE); v.t = 0; v.etouffe = v.garde = 1; v.o.vider();
                for (int k = 0; k < 3; ++k) { v.tete[k] = 0; v.bas[k] = v.haut[k] = 0; v.c.traits[size_t(k)].retard *= FE; } break;
            }
        } else {
            Suit* s = nullptr; for (auto& v : d_) if (v.la && v.d.cle == o.dure.cle) s = &v;
            if (!s) for (auto& v : d_) if (!v.la) { s = &v; v.la = true; v.fort = v.phase = v.bas = v.bas2 = v.pousse = 0; v.sort.h = o.dure.graine | 1; v.prochain = 0; for (auto& q : v.grains) q.p = nullptr; v.notes.poser(o.dure.corps); v.o.vider(); break; }
            if (s) { s->d = o.dure; s->depuis = 0; }
        }
    }
    f.lu.store(l, std::memory_order_release);
}

void Melange::bloc(float* G, float* D) {
    if (!pose_) { piece_.piece(ATELIER); pose_ = true; }
    std::memset(G, 0, BLOC * sizeof(float)); std::memset(D, 0, BLOC * sizeof(float)); float salle[BLOC] = {}; int n = 0;
    auto donner = [&](sm::Oreilles& o, V3 p, const float* s) { float d[3], g; place(p, d, g); o.rendre(s, BLOC, d[0], d[1], d[2], g, G, D); for (int i = 0; i < BLOC; ++i) salle[i] += s[i]; };
    for (auto& v : v_) if (v.la) { float s[BLOC] = {}; const bool vit = v.bloc(s); donner(v.o, v.c.p, s); v.la = vit; ++n; }
    for (auto& v : d_) if (v.la) { float s[BLOC] = {}; const bool vit = v.bloc(s); donner(v.o, v.d.p, s); v.la = vit; ++n; }
    for (float& x : salle) x *= NIVEAU * PIECE * REFERENCE;                               // la pièce veut la pression à un mètre
    piece_.rendre(salle, BLOC, G, D); actives.store(n, std::memory_order_relaxed);
}

void Melange::rendre(File& f, float* G, float* D, int n, float volume) {
    for (int i = 0; i < n;) {
        if (!reste_) {
            ordres(f); bloc(tenu_[0], tenu_[1]);
            for (int k = 0; k < BLOC; ++k) {                                         // ce qui se tait descend en dix millisecondes, puis les voix sont rendues
                volume_ += (volume - volume_) * .002f; float g = tenu_[0][k], d = tenu_[1][k];
                if (tais_ > 0) { const float u = float(--tais_) / 480; g *= u; d *= u; if (!tais_) { for (auto& v : v_) v.la = false; for (auto& v : d_) v.la = false; } }
                if (!std::isfinite(g) || !std::isfinite(d)) { g = d = 0; for (auto& v : v_) v.la = false; for (auto& v : d_) v.la = false; }
                garde_.passer(g, d); tenu_[0][k] = g * volume_; tenu_[1][k] = d * volume_;
            }
            reste_ = BLOC;
        }
        const int k = std::min(n - i, reste_), a = BLOC - reste_;
        std::memcpy(G + i, tenu_[0] + a, size_t(k) * sizeof(float)); std::memcpy(D + i, tenu_[1] + a, size_t(k) * sizeof(float)); i += k; reste_ -= k;
    }
}
}  // namespace etabli::son
