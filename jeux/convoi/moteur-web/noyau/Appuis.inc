// Dans Simulation.cpp. Conserver le vide de la paume avec un seul segment articulé.
// Le centre et les moments du segment entier restent ceux de la table anthropométrique.
static bool formerAppuis(const Morceau& f, float e, float masse, uint64 matiere, Type::Bout& b) {
    std::vector<Type::Bout> appuis;
    Vec3 centre = Vec3::sZero();
    float volume = 0;
    for (auto& points : f.appuis) {
        std::vector<Vec3> p;
        for (auto& q : points) p.push_back(v(q)*e);
        auto& bout = appuis.emplace_back();
        if (!former(p, 1, 0, bout)) return false;
        centre += bout.centre*bout.volume;
        volume += bout.volume;
    }
    centre /= volume;
    StaticCompoundShapeSettings ensemble;
    for (auto& q : appuis) {
        q.coque->SetUserData(matiere);
        static_cast<Coque*>(q.coque.GetPtr())->SetDensity(masse/volume);
        ensemble.AddShape(q.centre-centre, Quat::sIdentity(), q.coque);
    }
    auto r = ensemble.Create();
    if (!r.IsValid()) return false;
    b.coque = r.Get();
    b.masse = masse;
    b.volume = volume;
    b.centre = centre;
    for (auto& q : appuis) b.points.insert(b.points.end(), q.points.begin(), q.points.end());
    return true;
}
