// Un objet préparé, rangé pour ne plus jamais être recalculé : inclus par Simulation.cpp.
// Tout ce que `fabriquer` tire de la fiche, à l'octet près ; les liens vers les matières et les ronds se refont à la lecture.
std::string Simulation::ranger(const Type& t) {
    Sortie s;
    s.Write(uint32(t.bouts.size())); s.Write(t.cavite); s.Write(t.boite.mMin); s.Write(t.boite.mMax);
    for (size_t i = 0; i < t.bouts.size(); ++i) {
        auto& b = t.bouts[i];
        const bool rond = b.rond.rayon > 0;
        s.Write(b.centre); s.Write(b.masse); s.Write(b.volume); s.Write(uint32(b.points.size())); s.Write(rond);
        for (auto& p : b.points) s.Write(p);
        if (rond) s.Write(b.rond);
        else if (!t.actif->morceaux[i].appuis.empty()) {
            Shape::ShapeToIDMap formes;
            Shape::MaterialToIDMap matieres;
            b.coque->SaveWithChildren(s, formes, matieres);
        } else b.coque->SaveBinaryState(s);
    }
    return std::move(s.o);
}
std::shared_ptr<const Type> Simulation::reprendre(const Actif& a, const char* p, size_t n) {
    preparerJolt();
    Entree s(p, n);
    auto t = std::make_shared<Type>();
    t->actif = &a;
    uint32 bouts = 0;
    s.Read(bouts); s.Read(t->cavite); s.Read(t->boite.mMin); s.Read(t->boite.mMax);
    if (s.rate || bouts != a.morceaux.size()) return nullptr;
    t->bouts.resize(bouts);
    for (uint32 i = 0; i < bouts; ++i) {
        auto& b = t->bouts[i];
        const uint64_t matiere = reinterpret_cast<uint64_t>(&a.matieres[a.morceaux[i].matiere]);
        uint32 points = 0; bool rond = false;
        s.Read(b.centre); s.Read(b.masse); s.Read(b.volume); s.Read(points); s.Read(rond);
        if (s.rate || size_t(points) * 12 > s.reste) return nullptr;
        b.points.resize(points);
        for (auto& q : b.points) s.Read(q);
        if (rond) { s.Read(b.rond); if (!s.rate) arrondir(b, matiere); }
        else if (!a.morceaux[i].appuis.empty()) {
            Shape::IDToShapeMap formes;
            Shape::IDToMaterialMap matieres;
            auto r = Shape::sRestoreWithChildren(s, formes, matieres);
            if (!r.IsValid()) return nullptr;
            for (auto& f : formes) if (f) f->SetUserData(matiere);
            b.coque = r.Get();
        }
        else if (auto r = Shape::sRestoreFromBinaryState(s); r.IsValid()) { b.coque = r.Get(); if (b.coque->GetSubType() == EShapeSubType::ConvexHull) b.coque = new Coque(static_cast<ConvexHullShape*>(b.coque.GetPtr())); b.coque->SetUserData(matiere); }
        if (s.rate || !b.coque) return nullptr;
    }
    return s.reste ? nullptr : t;
}
