// La file de son entre l'ouvrier et le haut-parleur.
registerProcessor("atelier", class extends AudioWorkletProcessor {
  constructor() { super(); this.l = []; this.i = 0; this.reste = 0; this.n = 0;
    this.port.onmessage = e => { this.p = e.data; this.p.onmessage = x => { this.l.push(x.data); this.reste += x.data[0].length; }; }; }
  process(_, [s]) {
    const [g, d = g] = s;
    for (let k = 0; k < g.length; ++k) { const t = this.l[0]; if (!t) break; g[k] = t[0][this.i]; d[k] = t[1][this.i]; --this.reste; if (++this.i >= t[0].length) { this.l.shift(); this.i = 0; } }
    if (this.p && ++this.n % 4 === 0) this.p.postMessage(this.reste); return true;
  }
});
