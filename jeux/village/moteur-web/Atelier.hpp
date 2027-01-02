#pragma once
// Ce que les trajets de contrôle relisent. Le jeu n'appelle rien d'ici.
WEB const double* position() {
    static double r[6];
    const auto v=marche.vue();
    r[0]=v.oeil.x; r[1]=v.oeil.y; r[2]=v.oeil.z;
    r[3]=std::atan2(v.devant.y,v.devant.x);
    r[4]=std::atan2(v.devant.z,std::hypot(v.devant.x,v.devant.y));
    r[5]=v.part;
    return r;
}
WEB double ecartRegard(unsigned i) { return circulation.habitants.ecartRegard(i,marche.vue().oeil,jeu); }
WEB const double* place(unsigned i) {
    static double r[3];
    const auto& q=circulation.habitants.pose(i);
    r[0]=q.x; r[1]=q.y; r[2]=q.z;
    return r;
}
