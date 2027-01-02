// D'où l'on regarde l'établi. Tout glisse vers son but. Repris du lecteur natif.
const PRES = .14, LOIN = 1.6, BAS = .035, HAUT = 1.45, borner = (x, a, b) => Math.min(b, Math.max(a, x));
export const add = (a, b, k = 1) => [a[0] + b[0] * k, a[1] + b[1] * k, a[2] + b[2] * k], scal = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
export const croix = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]], unite = a => { const l = Math.hypot(...a) || 1; return a.map(x => x / l); };
export class Regard {
  constructor(oeil, vers, focale) {
    this.tan = 12 / focale; const d = add(oeil, vers, -1), l = Math.hypot(...d);
    this.depart = { vers, tour: Math.atan2(d[0], d[2]), site: borner(Math.asin(d[1] / l), BAS, HAUT), dist: l };
    this.but = { ...this.depart }; this.ici = { ...this.depart, vers: [...vers] }; this.suivi = [0, 0, 0]; this.point = l;
  }
  recentrer() { this.but = { ...this.depart }; const t = 2 * Math.PI; this.ici.tour -= t * Math.round((this.ici.tour - this.but.tour) / t); }
  cadrer(vers, tour, site, dist) { this.but = { vers, tour, site, dist }; }
  tourner(x, y) { this.but.tour -= x * Math.PI; this.but.site = borner(this.but.site + y * Math.PI * .6, BAS, HAUT); }
  approcher(z, vise) {
    const a = this.but.dist, b = this.but; b.dist = borner(a * Math.exp(-borner(z, -1, 1)), PRES, LOIN); const k = 1 - b.dist / a;
    const v = k > 0 ? add(b.vers, add(vise, b.vers, -1), k) : add(b.vers, add(this.depart.vers, b.vers, -1), Math.min(1, -k));
    b.vers = [borner(v[0], -.8, .8), borner(v[1], 0, .4), borner(v[2], -.4, .4)];
  }
  avancer(dt, travail, net) {
    dt = borner(dt, 0, .1); const k = 1 - Math.exp(-dt * 13), i = this.ici, b = this.but;
    i.vers = add(i.vers, add(b.vers, i.vers, -1), k); for (const n of ["tour", "site", "dist"]) i[n] += (b[n] - i[n]) * k;
    let s = [0, 0, 0]; if (travail) { s = add(travail, i.vers, -1).map(x => x * .05); const l = Math.hypot(...s), m = .04 * i.dist; if (l > m) s = s.map(x => x * m / l); }
    this.suivi = add(this.suivi, add(s, this.suivi, -1), 1 - Math.exp(-dt * .9));
    const v = this.vue(), d = net ? borner(scal(add(net, v.oeil, -1), v.avant), .07, 6) : i.dist; this.point += (d - this.point) * (1 - Math.exp(-dt * 7));
  }
  vue() {
    const i = this.ici, c = Math.cos(i.site), m = add(i.vers, this.suivi), oeil = add(m, [Math.sin(i.tour) * c, Math.sin(i.site), Math.cos(i.tour) * c], i.dist); if (oeil[1] < .02) oeil[1] = .02;
    const avant = unite(add(m, oeil, -1)), droite = unite(croix(avant, [0, 1, 0])); return { oeil, avant, droite, haut: croix(droite, avant) };
  }
  rayon(x, y, rapport) { const v = this.vue(); return unite(add(add(v.avant, v.droite, (2 * x - 1) * rapport * this.tan), v.haut, (1 - 2 * y) * this.tan)); }
  surEtabli(r) { const v = this.vue(); return add(v.oeil, r, Math.min(r[1] < -1e-3 ? -v.oeil[1] / r[1] : 1e9, this.ici.dist * 1.6)); }
}
