#pragma once
#include "Allure.hpp"
#include "Differentiel.hpp"

namespace sm {

// La tache d'un pneu à air : un ressort amorti qui ne fait que pousser, le frottement de sa gomme et ce que coûte son roulement.
// Résolue avec les moyeux et les suspensions : un ressort aussi raide, poussé de l'extérieur, relancerait la roue au lieu de l'arrêter.
class Gomme final : public JPH::TwoBodyConstraint {
public:
    JPH_OVERRIDE_NEW_DELETE
    Gomme(JPH::Body& roue, JPH::Body& autre) : TwoBodyConstraint(roue, autre, JPH::GearConstraintSettings()) {}
    // force : N, au repos à cet écrasement ; raideur : N/m, à cet écrasement ; amorti : part du critique ; roule : part de la charge que coûte le roulement, m ; pivote : bras moyen du frottement quand la tache tourne sur place, m.
    void poser(JPH::Vec3 ou, JPH::Vec3 n, JPH::Vec3 axe, float force, float raideur, float amorti, float frotte, float roule, float pivote) {
        const JPH::Vec3 cote = axe - n * axe.Dot(n);  // d_[1] : en travers de la roue ; d_[2] : là où elle roule
        ou_ = ou; d_[0] = n; d_[1] = cote.LengthSq() > 1e-4f ? cote.Normalized() : n.GetNormalizedPerpendicular(); d_[2] = n.Cross(d_[1]); axe_ = axe;
        force_ = force; raideur_ = raideur; amorti_ = amorti; frotte_ = frotte; roule_ = roule; pivote_ = pivote; tout_ = false;
    }
    // Un feuillage qui se tasse : le même ressort, sans le roulement ni le pivot d'un pneu. Il freine dans tous les sens ce qui roule ou pivote dessus ; `bras` : de combien la charge passe en avant, m.
    void tasser(JPH::Vec3 ou, JPH::Vec3 n, float force, float raideur, float amorti, float frotte, float bras) {
        poser(ou, n, n.GetNormalizedPerpendicular(), force, raideur, amorti, frotte, /*roule*/ 0, /*pivote*/ 0); tout_ = true; bras_tout_ = bras;
    }
    // Ce que l'air écrasé peut rendre : son écrasement, sa raideur, et celle de la jante au-delà de `maxi`, suivis depuis `poser` par le moyeu et par le point touché.
    void garder(JPH::Vec3 moyeu, float e, float raide, float butee, float maxi) {
        const JPH::Vec3 p[2] = {moyeu, ou_}; for (int c = 0; c < 2; ++c) { suivi_[c] = p[c]; la_[c] = JPH::Vec3(corps(c).GetCenterOfMassTransform().Inversed() * JPH::RVec3(p[c])); }
        e_ = e; raide_ = raide; butee_ = butee; maxi_ = maxi;
    }
    // La même tache entre les deux corps qui prennent la place des siens : une casse ne vide pas l'air. `p` : où ses deux points étaient.
    JPH::RVec3 point(int c) const { return corps(c).GetCenterOfMassTransform() * JPH::RVec3(la_[c]); }
    Gomme* passer(JPH::Body& roue, JPH::Body& autre, const JPH::RVec3 (&p)[2]) const {
        Gomme* g = new Gomme(roue, autre);
        g->poser(ou_, d_[0], axe_, force_, raideur_, amorti_, frotte_, roule_, pivote_); g->tout_ = tout_; g->bras_tout_ = bras_tout_; g->e_ = e_; g->raide_ = raide_; g->butee_ = butee_; g->maxi_ = maxi_;
        for (int c = 0; c < 2; ++c) { g->suivi_[c] = suivi_[c]; g->la_[c] = JPH::Vec3(g->corps(c).GetCenterOfMassTransform().Inversed() * p[c]); }
        return g;
    }
    float reserve(float dt) const {  // J, lu un demi-pas en arrière, comme les vitesses
        float e = e_;
        for (int c = 0; c < 2; ++c) if (!corps(c).IsStatic()) { const JPH::RVec3 p = corps(c).GetCenterOfMassTransform() * JPH::RVec3(la_[c]); e -= (c ? -1 : 1) * d_[0].Dot(JPH::Vec3(p - JPH::RVec3(suivi_[c])) - .5f * dt * corps(c).GetPointVelocity(p)); }
        e = std::max(0.f, e); const float f = std::max(0.f, e - maxi_); return .5f * (raide_ * e * e + butee_ * f * f);
    }
    // Son air rend `J` de moins : ce qu'il faut ôter à son écrasement pour cela, m.
    float baisser(float J, float dt) {
        const float e = e_, but = std::max(0.f, reserve(dt) - J); float bas = 0, haut = e;
        for (int k = 0; k < 20; ++k) { e_ = .5f * (bas + haut); (reserve(dt) > but ? haut : bas) = e_; }
        e_ = bas; return e - e_;
    }
    float appui() const { return h_ > 0 ? q_[0] / h_ : 0; }  // N, au dernier pas
    JPH::Vec3 sens() const { return d_[0]; }

    JPH::EConstraintSubType GetSubType() const override { return JPH::EConstraintSubType::User2; }
    void NotifyShapeChanged(const JPH::BodyID&, JPH::Vec3Arg) override {}
    void relever(JPH::Vec3Arg pesanteur, float h) { for (int c = 0; c < 2; ++c) allures_[c] = allure(corps(c), pesanteur, h); }  // avant chaque pas
    void SetupVelocityConstraint(float h) override {
        h_ = h;
        for (int i = 0; i < 3; ++i) {
            float k = 0;
            for (int c = 0; c < 2; ++c) {
                const JPH::Body& b = corps(c); bras_[c][i] = JPH::Vec3(JPH::RVec3(ou_) - b.GetCenterOfMassPosition()).Cross(d_[i]);
                tour_[c][i] = b.IsDynamic() ? b.GetInverseInertia().Multiply3x3(bras_[c][i]) : JPH::Vec3::sZero();
                if (b.IsDynamic()) k += b.GetMotionProperties()->GetInverseMass() + bras_[c][i].Dot(tour_[c][i]);
            }
            inv_[i] = k; masse_[i] = 1 / std::max(k, 1e-12f);
        }
        // why: collée au sol comme du métal, la gomme n'avait pas d'angle de dérive ; un essieu double poussait l'avant tout droit et le camion tournait un quart trop large.
        // En roulant, elle se tord avant de glisser : l'effort suit l'angle, puis le glissement. À l'arrêt elle ne cède pas.
        const JPH::Vec3 avance = allures_[0].v - allures_[1].v;
        const float roule = std::max(std::fabs(avance.Dot(d_[2])), std::fabs(ecart(2, allures_) - avance.Dot(d_[2]))), force = std::max(force_, 1.f) * h;
        for (int i = 1; i < 3; ++i) { cede_[i] = roule / ((i == 1 ? DERIVE : PATINE) * force); masse_[i] = 1 / std::max(inv_[i] + cede_[i], 1e-12f); }
        // Force à la fin du pas : F - (h k + c) v. C'est ce qui la garde stable à toute raideur.
        const float c = 2 * amorti_ * std::sqrt(raideur_ * masse_[0]);
        mou_ = 1 / (h * (c + h * raideur_)); masse_[0] = 1 / (inv_[0] + mou_);
        for (int b = 0; b < 2; ++b) for (int k = 0; k < 2; ++k) roue_[k][b] = corps(b).IsDynamic() ? corps(b).GetInverseInertia().Multiply3x3(k ? d_[0] : axe_) : JPH::Vec3::sZero();
        masseTour_ = 1 / std::max(axe_.Dot(roue_[0][0] + roue_[0][1]), 1e-12f); massePivot_ = 1 / std::max(d_[0].Dot(roue_[1][0] + roue_[1][1]), 1e-12f);
        if (!tout_) return;
        JPH::Mat44 k = JPH::Mat44::sZero(); for (int b = 0; b < 2; ++b) { inerties_[b] = corps(b).IsDynamic() ? corps(b).GetInverseInertia() : JPH::Mat44::sZero(); k += inerties_[b]; }
        k.SetColumn4(3, JPH::Vec4(0, 0, 0, 1)); if (!retient_.SetInversed3x3(k)) retient_ = JPH::Mat44::sZero();
    }
    void ResetWarmStart() override { q_[0] = q_[1] = q_[2] = tourne_ = vire_ = 0; couple_ = JPH::Vec3::sZero(); }
    void WarmStartVelocityConstraint(float r) override {
        q_[0] = r > 0 ? h_ * force_ : 0;  // l'écrasement dit la force : rien à retenir du pas d'avant
        const float l = std::sqrt(q_[1] * q_[1] + q_[2] * q_[2]) * r, max = frotte_ * q_[0], k = l > max ? r * max / l : r;
        q_[1] *= k; q_[2] *= k; tourne_ = std::clamp(tourne_ * r, -roule_ * q_[0], roule_ * q_[0]);
        for (int i = 0; i < 3; ++i) pousser(i, q_[i]);
        if (tout_) { const JPH::Vec3 c = borner(couple_ * r); couple_ = JPH::Vec3::sZero(); freiner(c); return; }
        vire_ = std::clamp(vire_ * r, -frotte_ * pivote_ * q_[0], frotte_ * pivote_ * q_[0]);
        tourner(0, tourne_); tourner(1, vire_);
    }
    bool SolveVelocityConstraint(float) override {
        const float a = q_[1] - masse_[1] * (vitesse(1) + cede_[1] * q_[1]), b = q_[2] - masse_[2] * (vitesse(2) + cede_[2] * q_[2]), l = std::sqrt(a * a + b * b), max = frotte_ * q_[0], k = l > max ? max / l : 1;
        const float d1 = a * k - q_[1], d2 = b * k - q_[2]; q_[1] += d1; q_[2] += d2; pousser(1, d1); pousser(2, d2);
        if (tout_) {
            const JPH::Vec3 c = borner(couple_ - retient_.Multiply3x3(corps(0).GetAngularVelocity() - (corps(1).IsStatic() ? JPH::Vec3::sZero() : corps(1).GetAngularVelocity()))); const bool freine = c != couple_; freiner(c);
            return presser() || d1 != 0 || d2 != 0 || freine;
        }
        const float t = std::clamp(tourne_ - masseTour_ * axe_.Dot(corps(0).GetAngularVelocity() - corps(1).GetAngularVelocity()), -roule_ * q_[0], roule_ * q_[0]), dt = t - tourne_; tourne_ = t; tourner(0, dt);
        // why: il touchait en un point, que rien n'empêche de pivoter ; une roue arrachée tournait sur place comme une toupie, vingt secondes après l'explosion.
        const float y = std::clamp(vire_ - massePivot_ * d_[0].Dot(corps(0).GetAngularVelocity() - corps(1).GetAngularVelocity()), -frotte_ * pivote_ * q_[0], frotte_ * pivote_ * q_[0]), dy = y - vire_; vire_ = y; tourner(1, dy);
        return presser() || d1 != 0 || d2 != 0 || dt != 0 || dy != 0;
    }
    bool SolvePositionConstraint(float, float) override { return false; }  // un pneu s'écrase, il ne se redresse pas d'un coup
#ifdef JPH_DEBUG_RENDERER
    void DrawConstraint(JPH::DebugRenderer*) const override {}
#endif
    JPH::Ref<JPH::ConstraintSettings> GetConstraintSettings() const override { return nullptr; }
    JPH::Mat44 GetConstraintToBody1Matrix() const override { return JPH::Mat44::sIdentity(); }
    JPH::Mat44 GetConstraintToBody2Matrix() const override { return JPH::Mat44::sIdentity(); }

private:
    static constexpr float DERIVE = 6.5f, PATINE = 12;  // effort par newton porté : par radian de dérive (0,11 par degré), par part de glissement ; pneu de camion à plis croisés (estimation)
    JPH::Body& corps(int i) const { return i ? *mBody2 : *mBody1; }
    float ecart(int i, const Allure (&l)[2]) const { auto v = [&](int c) { return corps(c).IsStatic() ? 0.f : d_[i].Dot(l[c].v) + bras_[c][i].Dot(l[c].w); }; return v(0) - v(1); }
    float vitesse(int i) const {  // positive : ils s'écartent
        auto v = [&](int c) { return corps(c).IsStatic() ? 0.f : d_[i].Dot(corps(c).GetLinearVelocity()) + bras_[c][i].Dot(corps(c).GetAngularVelocity()); };
        return v(0) - v(1);
    }
    void pousser(int i, float q) {
        if (q != 0) for (int c = 0; c < 2; ++c) if (corps(c).IsDynamic()) { auto& m = *corps(c).GetMotionProperties(); const float s = c ? -q : q; m.AddLinearVelocityStep(d_[i] * (s * m.GetInverseMass())); m.AddAngularVelocityStep(tour_[c][i] * s); }
    }
    bool presser() { const float n = std::max(0.f, q_[0] + masse_[0] * (mou_ * (h_ * force_ - q_[0]) - vitesse(0))), dn = n - q_[0]; q_[0] = n; pousser(0, dn); return dn != 0; }
    JPH::Vec3 borner(JPH::Vec3 c) const { const float l = c.Length(), max = bras_tout_ * q_[0]; return l > max ? c * (max / l) : c; }
    void freiner(JPH::Vec3 c) { for (int b = 0; b < 2; ++b) if (corps(b).IsDynamic()) corps(b).GetMotionProperties()->AddAngularVelocityStep(inerties_[b].Multiply3x3(b ? couple_ - c : c - couple_)); couple_ = c; }
    JPH::Mat44 inerties_[2], retient_; JPH::Vec3 couple_ = JPH::Vec3::sZero(); float bras_tout_ = 0; bool tout_ = false;
    void tourner(int k, float q) { if (q != 0) for (int c = 0; c < 2; ++c) if (corps(c).IsDynamic()) corps(c).GetMotionProperties()->AddAngularVelocityStep(roue_[k][c] * (c ? -q : q)); }
    JPH::Vec3 suivi_[2], la_[2]; float e_ = 0, raide_ = 0, butee_ = 0, maxi_ = 0;
    Allure allures_[2];
    JPH::Vec3 ou_, d_[3], axe_, bras_[2][3], tour_[2][3], roue_[2][2];
    float force_ = 0, raideur_ = 1, amorti_ = 0, frotte_ = 0, roule_ = 0, pivote_ = 0, h_ = 0, mou_ = 0, cede_[3]{}, inv_[3]{}, masse_[3]{}, masseTour_ = 0, massePivot_ = 0, q_[3]{}, tourne_ = 0, vire_ = 0;
};

}
