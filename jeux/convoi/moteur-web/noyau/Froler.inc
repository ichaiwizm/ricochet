// Ce qu'un corps qui n'est pas dans la physique y rencontre : le joueur à pied. Lecture seule, à la tête du temps ; le décor et le sol n'y sont pas, Decor les sait déjà.
namespace {
struct Lourds final : BodyFilter {
    float mini; explicit Lourds(float m) : mini(m) {}
    static float masse(const Body& b) { auto* p = b.GetMotionPropertiesUnchecked(); const float i = p ? p->GetInverseMassUnchecked() : 0; return i > 0 ? 1 / i : 1e9f; }
    bool ShouldCollideLocked(const Body& b) const override { return masse(b) >= mini; }
};
struct Garde final : CastShapeCollector {  // la plus haute face où l'on tient ; la plus proche peut être un flanc
    std::vector<ShapeCastResult> l; void AddHit(const ShapeCastResult& r) override { l.push_back(r); }
};
}
static Simulation::Contact contact(const PhysicsSystem& monde, BodyID id, Vec3 n, float fond, RVec3 p) {
    Simulation::Contact c; c.n = v(n); c.fond = fond; c.p = v(Vec3(p));
    if (const Body* b = monde.GetBodyLockInterfaceNoLock().TryGetBody(id)) { c.v = v(b->GetPointVelocity(p)); c.exemplaire = int(b->GetUserData()); c.masse = Lourds::masse(*b); }
    return c;
}
void Simulation::contacts(V3 bas, V3 haut, float rayon, float masseMini, std::vector<Contact>& l) const {
    l.clear(); const Vec3 a = v(bas), d = v(haut) - a; const float h = d.Length() / 2; const RVec3 m(a + d / 2);
    CapsuleShape capsule(std::max(h, 1e-3f), rayon); capsule.SetEmbedded(); CollideShapeSettings r; r.mBackFaceMode = EBackFaceMode::CollideWithBackFaces;
    AllHitCollisionCollector<CollideShapeCollector> k; const Lourds lourds(masseMini);
    in_->monde.GetNarrowPhaseQuery().CollideShape(&capsule, Vec3::sOne(), RMat44::sRotationTranslation(h > 1e-3f ? Quat::sFromTo(Vec3::sAxisY(), d.Normalized()) : Quat::sIdentity(), m), r, m, k, {}, Mobiles(), lourds);
    for (auto& x : k.mHits) if (x.mPenetrationDepth > 0 && x.mPenetrationAxis.LengthSq() > 1e-12f) l.push_back(contact(in_->monde, x.mBodyID2, -x.mPenetrationAxis.Normalized(), x.mPenetrationDepth, m + x.mContactPointOn2));
}
bool Simulation::dessous(V3 p, float rayon, float portee, float masseMini, Contact& c) const {
    SphereShape bille(rayon); bille.SetEmbedded(); const RVec3 o(v(p)); const Lourds lourds(masseMini); Garde k; ShapeCastSettings r;
    in_->monde.GetNarrowPhaseQuery().CastShape(RShapeCast(&bille, Vec3::sOne(), RMat44::sTranslation(o), Vec3(0, -portee, 0)), r, o, k, {}, Mobiles(), lourds);
    const ShapeCastResult* x = nullptr; for (auto& q : k.l) if (q.mFraction > 0 && (-q.mPenetrationAxis.Normalized()).GetY() > .5f && (!x || q.mFraction < x->mFraction)) x = &q;
    if (!x) return false;
    c = contact(in_->monde, x->mBodyID2, -x->mPenetrationAxis.Normalized(), x->mFraction * portee, o + x->mContactPointOn2); return true;
}
