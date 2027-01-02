// La file de son entre la simulation et le haut-parleur.
registerProcessor("etabli", class extends AudioWorkletProcessor {
  constructor() { super(); this.l = []; this.i = 0; this.reste = 0; this.n = 0;
    this.port.onmessage = e => { this.p = e.data; this.p.onmessage = x => { this.l.push(x.data); this.reste += x.data[0].length; while (this.reste > 14400 && this.l.length > 1) { this.reste -= this.l.shift()[0].length - this.i; this.i = 0; } }; }; }
  process(_, [s]) {
    const [g, d = g] = s;
    for (let k = 0; k < g.length; ++k) { const t = this.l[0]; if (!t) break; g[k] = t[0][this.i]; d[k] = t[1][this.i]; --this.reste; if (++this.i >= t[0].length) { this.l.shift(); this.i = 0; } }
    if (this.p && ++this.n % 8 === 0) this.p.postMessage(this.reste); return true;
  }
});
