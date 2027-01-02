#pragma once
#include "Encre.h"
#include <array>
#include <string_view>

// Navette à deux voitures sur une voie horizontale du type y = b - k x |x|.
// Les quatre poses du montage donnent la halte, la courbe et les deux gonds.
// Toutes les distances du convoi se mesurent le long du rail, même en courbe.
class PassageNiveau {
    struct Piece {
        JPUInt pose = 0;
        JPPose origine{};
    };
    struct Caisse {
        float x, y, c, s;
        bool touche(float px, float py, float rayon) const {
            const float dx = px-x, dy = py-y;
            const float u = std::max(0.f, std::abs(c*dx+s*dy)-5.45f);
            const float v = std::max(0.f, std::abs(c*dy-s*dx)-1.32f);
            return u*u+v*v <= rayon*rayon;
        }
    };
    std::array<Piece,2> voitures{}, bras{};
    std::array<Caisse,2> caisses{};
    double k = 0, b = 0, attelage = 0, halte = 0, bout = 0, signal = 0;
    double position = 0, vitesse = 0, attente = 12, fermeture = 0, reste = 0, patience = 0;
    enum Etape { VersOuest, RetourOuest, VersEst, RetourEst } etape = VersOuest;
    bool actif = false, stationne = false;
    static constexpr double PAS = 1./120., DESCENTE = 2.65, FERME = DESCENTE+.55;

    double longueur(double x) const {
        const double a = 2*k*x;
        return .5*(x*std::hypot(1.,a)+std::asinh(a)/(2*k));
    }

    Caisse situer(double distance) const {
        // Inversion de la longueur d'arc. La cabine ne se retourne pas
        // au terminus, l'autre extrémité de la rame prend la tête.
        double x = distance;
        for (int i = 0; i < 3; ++i)
            x -= (longueur(x)-distance)/std::hypot(1.,2*k*x);
        const double pente = -2*k*std::abs(x), c = 1/std::hypot(1.,pente);
        return {float(x),float(b-k*x*std::abs(x)),float(c),float(c*pente)};
    }

    double angle() const {
        const double u = std::min(1.,fermeture/DESCENTE);
        return std::atan2(.91,.42)*u*u*(3-2*u);
    }

    bool occupe(float x, float y, float rayon) const {
        const auto& nord = bras[0].origine.base;
        const auto& sud = bras[1].origine.base;
        const float marge = rayon+.065f;
        return x >= nord.x-marge && x <= sud.x+marge && y >= sud.y-marge && y <= nord.y+marge;
    }

    void pas(float x, float y, float rayon, bool present) {
        const bool quai = attente > 0;
        attente = std::max(0.,attente-PAS);
        const bool aller = etape == VersOuest;
        const bool approche = !quai && ((aller && position > signal) ||
                              (etape == RetourOuest && position > signal-27.5));
        // Avant de s'engager, laisser finir la traversée. Une personne encore
        // sous la lisse pendant sa descente peut aussi la faire remonter.
        const bool engage = aller ? position < halte : position > signal;
        const bool libre = !stationne && (!present || !occupe(x,y,rayon));
        patience = approche && !engage && !libre ? patience+PAS : 0;
        if (approche && (engage || libre))
            fermeture = std::min(FERME,fermeture+PAS);
        else
            fermeture = std::max(0.,fermeture-PAS);
        if (quai) return;

        const bool retenu = approche && !engage && (fermeture < FERME || !libre);
        const double arret = aller ? -bout : etape == VersEst ? bout : halte;
        const double but = retenu ? (aller ? halte : signal) : arret;
        const double restant = std::abs(but-position);
        constexpr double frein = 1.55, traction = 1.1;
        const double limite = std::min(5.4,std::sqrt(2*frein*restant));
        const double v = std::clamp(limite,vitesse-frein*PAS,vitesse+traction*PAS);
        const double avance = .5*(vitesse+v)*PAS;
        const double suivant = avance >= restant ? but : position+std::copysign(avance,but-position);
        if (suivant != position) {
            const auto ouest = situer(suivant-attelage), est = situer(suivant+attelage);
            // Sécurité indépendante des lisses sur toute la voie. Un pas est
            // plus court qu'un rayon de roue et ne saute pas un visiteur.
            if (present && (ouest.touche(x,y,rayon) || est.touche(x,y,rayon))) {
                vitesse = 0;
                return;
            }
            caisses = {ouest,est};
            position = suivant;
        }
        vitesse = position == but ? 0 : v;
        if (position == arret) {
            attente = arret == halte ? 15. : 7.;
            etape = Etape((etape+1)%4);
        }
    }

public:
    bool disponible() const { return actif; }
    // Le train s'arrête pour laisser traverser. On le dit à qui s'attarde.
    const char* annonce() const {
        return patience < 1.5 ? "" : stationne ? "Le vélo est resté sur la voie. Le train attend."
                                              : "Le train attend que tu libères la voie.";
    }
    // Un vélo posé sur la voie garde la barrière levée, même après le départ
    // de celui qui l'a laissé et pendant un retour à la vue d'ensemble.
    void reserver(float x, float y, float rayon) {
        stationne = actif && rayon>0 && occupe(x,y,rayon);
    }

    bool ouvrir(const JPMonde& m, const char* octets, const JPAnimationMonde& jeu) {
        *this = {};
        if (!m.objets.nombre) return true;
        if (!octets) return false;
        const auto* objets = reinterpret_cast<const JPObjet*>(octets+m.objets.octet);
        const auto cle = [](const JPObjet& o) {
            const auto* fin = static_cast<const char*>(std::memchr(o.cle,0,sizeof o.cle));
            return fin ? std::string_view(o.cle,size_t(fin-o.cle)) : std::string_view{};
        };
        // L'objet train seul peut appartenir à un ancien montage immobile.
        constexpr std::string_view marque = "/bras-passage";
        const JPObjet* lisses = nullptr;
        std::string_view lot;
        for (JPUInt i = 0; i < m.objets.nombre; ++i) {
            const auto nom = cle(objets[i]);
            if (nom.size() <= marque.size() || nom.substr(nom.size()-marque.size()) != marque) continue;
            if (lisses) return false;
            lisses = objets+i;
            lot = nom.substr(0,nom.size()-marque.size());
        }
        if (!lisses) return true;
        const JPObjet* train = nullptr;
        for (JPUInt i = 0; i < m.objets.nombre; ++i) {
            const auto nom = cle(objets[i]);
            if (nom.substr(0,lot.size()) != lot || nom.substr(lot.size()) != "/train") continue;
            if (train) return false;
            train = objets+i;
        }
        const auto lire = [&](const JPObjet& o, std::array<Piece,2>& pieces) {
            if (o.poses != 2 || o.premierePose >= jeu.poses.size() ||
                jeu.poses.size()-o.premierePose < 2) return false;
            for (JPUInt i = 0; i < 2; ++i) {
                const JPUInt n = o.premierePose+i;
                if (n >= jeu.parPose.size()) return false;
                const JPUInt id = jeu.parPose[n];
                if (!id || id > jeu.animations.size() || id > jeu.mobiles.size()) return false;
                const auto& a = jeu.animations[id-1];
                if (a.pose != n || a.nombre != 1 || a.premier >= jeu.mouvements.size()) return false;
                const auto& g = jeu.mouvements[a.premier];
                const auto& p = jeu.poses[n];
                if (g.cle.x != 1 || g.cle.y != 0 || g.cle.z != 0 || p.base.w != 1 ||
                    !std::isfinite(p.base.x) || !std::isfinite(p.base.y) || !std::isfinite(p.base.z) ||
                    !(std::abs(p.c*p.c+p.s*p.s-1) < .001f)) return false;
                pieces[i] = {n,p};
            }
            return true;
        };
        if (!train || !lire(*train,voitures) || !lire(*lisses,bras)) return false;
        const auto& a = voitures[0].origine.base;
        const auto& z = voitures[1].origine.base;
        const auto& nord = bras[0].origine.base;
        const auto& sud = bras[1].origine.base;
        const double bord = jeu.suite.limites.x;
        if (!(a.x > 0 && z.x > a.x && z.z == a.z && nord.x < sud.x && sud.y < nord.y &&
              bras[0].origine.c > .999f && bras[1].origine.c < -.999f && bord > z.x+14 && bord < 1000))
            return false;
        k = (double(a.y)-z.y)/(double(z.x)*z.x-double(a.x)*a.x);
        b = a.y+k*a.x*a.x;
        if (!(k > 0 && 2*k*bord < 1 && sud.y < b && b < nord.y)) return false;
        halte = position = .5*(longueur(a.x)+longueur(z.x));
        attelage = .5*(longueur(z.x)-longueur(a.x));
        if (!(attelage > 5.3 && attelage < 5.6 && a.x > sud.x+5.45)) return false;
        bout = longueur(bord-2)-attelage-5.45;
        signal = longueur(nord.x)-attelage-6.2;
        if (!(signal > -bout && signal < 0)) return false;
        caisses = {situer(position-attelage),situer(position+attelage)};
        actif = true;
        return true;
    }

    void avancer(double dt, float x, float y, float rayon, bool present) {
        if (!actif || !(dt > 0)) return;
        reste += std::min(dt,.1);
        while (reste >= PAS) {
            reste -= PAS;
            pas(x,y,rayon,present);
        }
    }

    bool passage(float x, float y, float rayon) const {
        if (!actif) return true;
        for (const auto& c : caisses) if (c.touche(x,y,rayon)) return false;
        // À la fermeture, on ne s'engage plus entre le bout de la lisse
        // et la clôture. Les deux sorties restent libres pendant la descente.
        if (fermeture >= DESCENTE && x >= bras[0].origine.base.x && x <= bras[1].origine.base.x) {
            for (const auto& p : bras)
                if (std::abs(y-p.origine.base.y) <= rayon+.065f) return false;
        }
        // La partie haute du bras relevé passe au-dessus du promeneur.
        const double a = std::atan2(.91,.42)-angle();
        const float portee = float(std::min(3.3*std::hypot(.42,.91)*std::cos(a),
                                             1.55/std::max(1e-6,std::tan(a))));
        for (const auto& piece : bras) {
            const auto& p = piece.origine;
            const float u = (x-p.base.x)*p.c, v = y-p.base.y;
            const float dx = u-std::clamp(u,0.f,portee);
            const float r = rayon+.065f;
            if (dx*dx+v*v <= r*r) return false;
        }
        return true;
    }

    void guider(std::vector<JPPoseGuidee>& guidees) const {
        if (!actif) return;
        using namespace jpMouvement;
        for (size_t i = 0; i < 2; ++i) {
            const auto& p = voitures[i].origine;
            const auto& v = caisses[i];
            const auto q = jpLocal(p,JPVec4{v.x,v.y,p.base.z,1});
            auto r = rotation(JPVec4{0,0,1,0},JPVec4{},std::atan2(v.s,v.c)-std::atan2(p.s,p.c));
            r.x.w = q.x;
            r.y.w = q.y;
            guidees.push_back({voitures[i].pose,{identite(),r,{}}});
        }
        const auto pivot = rotation(JPVec4{0,1,0,0},JPVec4{},angle());
        for (const auto& p : bras) guidees.push_back({p.pose,{identite(),pivot,{}}});
    }
};
