#pragma once
#include "Mecanique.hpp"
#include <Jolt/Physics/Constraints/SixDOFConstraint.h>
#include <Jolt/Physics/LargeIslandSplitter.h>
#include <vector>

namespace sm {
namespace {
using namespace JPH;
// Le pivot et les muscles sont ceux de Jolt. Chacune
// des limites a sa propre réaction, y compris au sommet d'une épaule levée.
struct Angles {
    float q[3];
    Vec3 axe[3];

    Angles(Quat a, Quat b, bool zxy) {
        Quat r = a.Conjugated()*b;
        if (zxy) {
            // Le grand écart se mesure entre les cuisses, y compris assis.
            // Le Y local après flexion et abduction donne les deux premiers angles.
            Vec3 y = r.RotateAxisY();
            float c = std::max(1.e-6f, std::hypot(y.GetX(),y.GetY()));
            q[0] = std::atan2(y.GetZ(),c);
            q[1] = std::atan2(-r.RotateAxisX().GetZ(),r.RotateAxisZ().GetZ());
            q[2] = std::atan2(-y.GetX(),y.GetY());
            // Axes duaux des trois rotations successives. Soustraire de la
            // flexion la part de rotation autour de la cuisse déjà écartée.
            axe[0] = a*(Vec3(y.GetY(),-y.GetX(),0)/c);
            axe[1] = a*(Vec3(y.GetX(),y.GetY(),0)/(c*c));
            axe[2] = a.RotateAxisZ()-y.GetZ()*axe[1];
            return;
        }
        if (r.GetW() < 0) r = -r;
        const float x = r.GetX(), y = r.GetY(), z = r.GetZ(), w = r.GetW();
        // La torsion autour de Y vaut 2 atan(y/w). L'enlever donne les
        // tangentes des demi-angles X et Z. Mêmes angles que le patron.
        float d = std::max(y*y+w*w, 1.e-9f), u = x*w+y*z, v = z*w-x*y;
        q[0] = 2*std::atan2(u,d);
        q[1] = 2*std::atan2(y,w);
        q[2] = 2*std::atan2(v,d);
        // d r / dt = (0, vitesse relative) r / 2 dans le repère du parent.
        // Le gradient d'un angle donne son axe de réaction et le rapport
        // entre vitesse sur cet axe et vitesse de l'angle.
        Vec3 dx(w,z,-y), dy(-z,w,x), dz(y,-x,w), dw(-x,-y,-z);
        Vec3 dd = 2*(y*dy+w*dw), du = x*dw+w*dx+y*dz+z*dy, dv = z*dw+w*dz-x*dy-y*dx;
        axe[0] = a*((d*du-u*dd)/(d*d+u*u));
        axe[1] = a*((w*dy-y*dw)/d);
        axe[2] = a*((d*dv-v*dd)/(d*d+v*v));
    }
};

// Dire sans calculer l'angle qu'il est loin de ses limites : sa tangente se compare à la leur.
// why: une articulation est presque toujours au milieu de sa course, et trois angles repris à chaque passe coûtaient le vingtième d'une chute à dix. Au moindre doute la réponse est non et l'angle se calcule : le mouvement est le même au bit près.
class Course {
    static constexpr float LARGE = 3.14f;
    float bas_[3], haut_[3];
    bool zxy_;
    bool dans(int i, float n, float d) const { return d > 0 && n > bas_[i]*d && n < haut_[i]*d; }
public:
    // `marge` : la distance à garder de chaque limite, en radians.
    Course(const V3& mini, const V3& maxi, bool zxy, float marge) : zxy_(zxy) {
        const float k = zxy ? 1.f : .5f, quart = .5f*LARGE;
        for (int i = 0; i < 3; ++i) {
            const float b = k*(mini[i]+marge+1.e-3f), h = k*(maxi[i]-marge-1.e-3f);
            bas_[i] = b <= -quart ? -FLT_MAX : b >= quart ? FLT_MAX : std::tan(b);
            haut_[i] = h >= quart ? FLT_MAX : h <= -quart ? -FLT_MAX : std::tan(h);
        }
    }
    bool loin(Quat a, Quat b) const {
        Quat r = a.Conjugated()*b;
        if (zxy_) {
            const Vec3 y = r.RotateAxisY();
            return dans(2,-y.GetX(),y.GetY()) && dans(0,y.GetZ(),std::max(1.e-6f, std::hypot(y.GetX(),y.GetY()))) && dans(1,-r.RotateAxisX().GetZ(),r.RotateAxisZ().GetZ());
        }
        if (r.GetW() < 0) r = -r;
        const float x = r.GetX(), y = r.GetY(), z = r.GetZ(), w = r.GetW(), d = std::max(y*y+w*w, 1.e-9f);
        return dans(1,y,w) && dans(0,x*w+y*z,d) && dans(2,z*w-x*y,d);
    }
};

class Rotule final : public TwoBodyConstraint {
    struct Borne {
        AngleConstraintPart frein;
        Vec3 axe;
        float bas, haut;
        int cote = 0;  // la limite dont elle garde l'effort : 1 la haute, 2 la basse
    } borne[3];
    static constexpr float FREIN = .18f;  // à cette distance d'une limite, elle commence à retenir
    float duree_ = 0, suite_ = 0;  // le pas d'avant, et la part de son effort qui revient à celui-ci
    V3 mini, maxi;
    bool zxy;
    Course libre_, large_;  // loin de toute limite : assez pour ne rien corriger, assez pour ne rien freiner
    bool loin(const Course& c) const { return c.loin(mBody1->GetRotation(),mBody2->GetRotation()); }
    Angles angles() const { return {mBody1->GetRotation(),mBody2->GetRotation(),zxy}; }
public:
    SixDOFConstraint pivot;
    Rotule(Body& a, Body& b, const SixDOFConstraintSettings& s, const Liaison& l) :
        TwoBodyConstraint(a,b,s), mini(l.minimum), maxi(l.maximum), zxy(l.zxy), libre_(mini,maxi,zxy,0), large_(mini,maxi,zxy,FREIN), pivot(a,b,s) {}
    EConstraintSubType GetSubType() const override { return EConstraintSubType::User1; }
    Ref<ConstraintSettings> GetConstraintSettings() const override { return pivot.GetConstraintSettings(); }
    Mat44 GetConstraintToBody1Matrix() const override { return pivot.GetConstraintToBody1Matrix(); }
    Mat44 GetConstraintToBody2Matrix() const override { return pivot.GetConstraintToBody2Matrix(); }
    void NotifyShapeChanged(const BodyID& id, Vec3Arg dc) override { pivot.NotifyShapeChanged(id,dc); }
#ifdef JPH_DEBUG_RENDERER
    void DrawConstraint(DebugRenderer* r) const override { pivot.DrawConstraint(r); }
#endif
    void ResetWarmStart() override { pivot.ResetWarmStart(); for (auto& b : borne) b.frein.Deactivate(); }
    // Hors de sa place : une butée dépassée de plus de 0,2°, ou un pivot ouvert d'un demi-millimètre.
    bool forcee() const {
        if (!loin(libre_)) for (auto a = angles(); int i : {0,1,2}) if (std::max(mini[i]-a.q[i], a.q[i]-maxi[i]) > .003f) return true;
        return ouverture() > .0005f;
    }
    // De combien ses deux moitiés sont écartées, en mètres.
    float ouverture() const {
        const RMat44 a = mBody1->GetCenterOfMassTransform(), b = mBody2->GetCenterOfMassTransform();
        return Vec3(a*pivot.GetConstraintToBody1Matrix().GetTranslation() - b*pivot.GetConstraintToBody2Matrix().GetTranslation()).Length();
    }
    // why: une butée qui repartait de zéro à chaque pas cédait sous une charge qui dure : le cou d'un corps pris sous trois autres glissait au-delà de sa limite, et tout le tas payait les passes d'une articulation forcée. Elle garde donc son effort d'un pas à l'autre, même en chute aux pas coupés où Jolt oublie les siens (`k` nul) : une butée ne fait que retenir, elle ne relance rien.
    void WarmStartVelocityConstraint(float k) override { pivot.WarmStartVelocityConstraint(k); for (auto& b : borne) if (b.frein.IsActive()) b.frein.WarmStart(*mBody1,*mBody2,suite_); }
    void SetupVelocityConstraint(float dt) override {
        pivot.SetupVelocityConstraint(dt);
        suite_ = duree_ > 0 ? std::min(dt/duree_,1.f) : 0; duree_ = dt;
        if (loin(large_)) { for (auto& b : borne) { b.frein.Deactivate(); b.cote = 0; } return; }
        auto a = angles();
        for (int i = 0; i < 3; ++i) {
            Borne& b = borne[i];
            const float marge = std::min(a.q[i]-mini[i], maxi[i]-a.q[i]);
            if (marge > FREIN) { b.frein.Deactivate(); b.cote = 0; continue; }
            const float k = a.axe[i].Length();
            b.axe = a.axe[i]/k;
            const bool versMax = a.q[i]-mini[i] > maxi[i]-a.q[i];
            if (versMax) b.axe = -b.axe;
            // Un axe fixe repart de zéro : son effort s'ajouterait à celui du pivot.
            if (const int c = mini[i] == maxi[i] ? 0 : versMax ? 1 : 2; !c || c != b.cote) { b.frein.Deactivate(); b.cote = c; }
            // Pendant ce pas, autoriser le trajet restant. La réaction d'une
            // butée ne travaille que dans un sens. Un axe fixe réagit dans les deux.
            b.bas = mini[i] == maxi[i] ? -FLT_MAX : 0;
            b.haut = FLT_MAX;
            // Freiner progressivement le dernier degré avant la butée. Une
            // percussion peut changer les trois vitesses entre deux passes.
            float libre = std::max(0.f,marge);
            libre *= std::min(1.f,libre/.018f);
            b.frein.CalculateConstraintProperties(*mBody1,*mBody2,b.axe,libre/(dt*k));
        }
    }
    // Le corps entier se résout d'un bloc : à chaque passe de la machine qui le porte, la première de ses articulations les reprend toutes, plusieurs fois.
    // why: Jolt donne à tout ce qui se touche les passes du plus exigeant ; un homme debout dans une jeep faisait refaire trente-six fois ses trois cents liaisons
    std::vector<Rotule*> bloc;     // chez la première seulement
    bool menee = false;            // une autre la résout
    int tours[2] = {1, 1};         // reprises par passe : les vitesses, les places
    uint BuildIslandSplits(LargeIslandSplitter& s) const override {
        if (!menee && bloc.empty()) return TwoBodyConstraint::BuildIslandSplits(s);
        s.AssignToNonParallelSplit(mBody1);
        return s.AssignToNonParallelSplit(mBody2);
    }
    static constexpr float JUSTE = .1f;  // ce qui reste à corriger, en parts de ce qui la dit forcée : un vingtième de millimètre, ou un cinquantième de degré
    // Les places, d'un bloc : arrêté dès qu'elles sont justes, ou qu'une passe ne les améliore plus.
    // why: une passe trouve toujours un cheveu à bouger ; un passager dont un genou touche le tableau de bord faisait refaire cent fois son corps à chaque pas, sans rien gagner après la dixième, et le camion avançait trente fois trop lentement.
    bool remettre(float dt, float beta) {
        bool change = false; float mieux = FLT_MAX; int vaines = 0;
        for (int k = 0; k < tours[1]; ++k) {
            float reste = 0;
            if (k & 1) for (size_t i = bloc.size(); i-- > 0;) change |= bloc[i]->places(dt, beta, &reste);
            else for (auto* r : bloc) change |= r->places(dt, beta, &reste);
            if (reste < JUSTE) break;
            if (reste < .95f*mieux) { mieux = reste; vaines = 0; } else if (++vaines >= 4) break;
        }
        return change;
    }
    bool reprendre(int n, auto&& un) {
        bool change = false;
        for (int k = 0; k < n; ++k) {
            bool encore = false;
            if (k & 1) for (size_t i = bloc.size(); i-- > 0;) encore |= un(*bloc[i]);
            else for (auto* r : bloc) encore |= un(*r);
            if (!encore) break;
            change = true;
        }
        return change;
    }
    bool SolveVelocityConstraint(float dt) override { return !menee && (bloc.empty() ? vitesses(dt) : reprendre(tours[0], [&](Rotule& r) { return r.vitesses(dt); })); }
    bool SolvePositionConstraint(float dt, float beta) override { return !menee && (bloc.empty() ? places(dt, beta) : remettre(dt, beta)); }
private:
    bool vitesses(float dt) {
        bool change = pivot.SolveVelocityConstraint(dt);
        for (auto& b : borne) if (b.frein.IsActive())
            change |= b.frein.SolveVelocityConstraint(*mBody1,*mBody2,b.axe,b.bas,b.haut);
        return change;
    }
    // `reste` : le pire écart trouvé avant de corriger, 1 étant celui d'une articulation forcée.
    bool places(float dt, float beta, float* reste = nullptr) {
        if (reste) *reste = std::max(*reste, ouverture()/.0005f);
        // Les limites anatomiques et la coïncidence du pivot sont dures.
        // Comme Jolt, séparer cette correction de la vitesse réelle.
        bool change = pivot.SolvePositionConstraint(dt, std::max(beta,.5f));
        if (loin(libre_)) return change;
        auto a = angles();
        for (int i = 0; i < 3; ++i) {
            const float e = a.q[i]-std::clamp(a.q[i],mini[i],maxi[i]);
            if (std::abs(e) < 1.e-6f) continue;
            if (reste) *reste = std::max(*reste, std::abs(e)/.003f);
            AngleConstraintPart b;
            float k = a.axe[i].Length();
            b.CalculateConstraintProperties(*mBody1,*mBody2,a.axe[i]/k);
            change |= b.SolvePositionConstraint(*mBody1,*mBody2,e/k,std::max(beta,.7f));
        }
        return change;
    }
};
}  // namespace
}  // namespace sm
