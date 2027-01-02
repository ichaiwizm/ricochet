// Le son, calculé entièrement ici : la semelle, la carre, le vent, et une note de plus à chaque lanterne.
const GAMME=[0,2,4,7,9], note=k=>293.66*2**((GAMME[k%5]+12*Math.floor(k/5))/12);
/// La mélodie des lanternes : des vagues de cinq notes, chacune part un peu plus haut que la précédente, puis le sommet tient.
export const montee=r=>r<20 ? r%5+2*Math.floor(r/5) : 10;
export function sons() {
  const c=new AudioContext(), maitre=c.createGain(), lim=c.createDynamicsCompressor(); maitre.gain.value=0; lim.threshold.value=-12; lim.ratio.value=6; maitre.connect(lim).connect(c.destination);
  const n=c.sampleRate*4, B=c.createBuffer(1, n, c.sampleRate), D=B.getChannelData(0); let g=7; for(let i=0;i<n;i++) { g=Math.imul(g^g>>>15, g|1); g^=g+Math.imul(g^g>>>7, g|61); D[i]=((g^g>>>14)>>>0)/2147483648-1; }
  // La montagne répond : une queue courte, faite du même souffle.
  const L=c.sampleRate*1.9|0, R=c.createBuffer(2, L, c.sampleRate); for(let k=0;k<2;k++) { const d=R.getChannelData(k); let v=0; for(let i=0;i<L;i++) { v+=(D[(i*(k+1)+k*977)%n]-v)*.38; d[i]=v*Math.exp(-i/L*6.2); } } const salle=c.createConvolver(), retour=c.createGain(); salle.buffer=R; retour.gain.value=.5; salle.connect(retour).connect(maitre);
  const souffle=(type, f, q)=>{ const s=c.createBufferSource(), b=c.createBiquadFilter(), v=c.createGain(), p=c.createStereoPanner(); s.buffer=B; s.loop=true; b.type=type; b.frequency.value=f; b.Q.value=q; v.gain.value=0; s.connect(b).connect(v).connect(p).connect(maitre); s.start(0, Math.random()*3); return {b, v, p}; };
  const semelle=souffle("bandpass", 1300, .5), carre=souffle("bandpass", 3400, 1.1), racle=souffle("bandpass", 900, .7), vent=souffle("lowpass", 320, .6), grave=souffle("lowpass", 110, .8);
  const va=(p, x, t=.05)=>p.setTargetAtTime(x, c.currentTime, t), journal=[];
  const cloche=(f, force=1, cote=0, t=c.currentTime)=>{ const p=c.createStereoPanner(), v=c.createGain(); p.pan.value=cote; v.gain.value=.16*force; v.connect(p); p.connect(maitre); p.connect(salle); for(const [k, a, d] of [[1,1,1.9],[2.01,.42,1.1],[3.02,.20,.6],[5.43,.12,.25]]) { if(f*k>=c.sampleRate/2) continue; const o=c.createOscillator(), e=c.createGain(); o.frequency.value=f*k; e.gain.setValueAtTime(0, t); e.gain.linearRampToValueAtTime(a, t+.004); e.gain.exponentialRampToValueAtTime(.0005, t+d); o.connect(e).connect(v); o.start(t); o.stop(t+d+.05); } };
  const bouffee=(f0, f1, d, force, type="lowpass", cote=0)=>{ const s=c.createBufferSource(), b=c.createBiquadFilter(), v=c.createGain(), p=c.createStereoPanner(), t=c.currentTime; s.buffer=B; b.type=type; b.frequency.setValueAtTime(f0, t); b.frequency.exponentialRampToValueAtTime(f1, t+d); p.pan.value=cote; v.gain.setValueAtTime(0, t); v.gain.linearRampToValueAtTime(force, t+.012); v.gain.exponentialRampToValueAtTime(.0006, t+d); s.connect(b).connect(v).connect(p).connect(maitre); s.start(t, Math.random()*3, d+.1); };
  const choc=(f, d, force)=>{ const o=c.createOscillator(), v=c.createGain(), t=c.currentTime; o.frequency.setValueAtTime(f, t); o.frequency.exponentialRampToValueAtTime(f*.45, t+d); v.gain.setValueAtTime(force, t); v.gain.exponentialRampToValueAtTime(.0006, t+d); o.connect(v).connect(maitre); o.start(t); o.stop(t+d+.05); };
  let coupe=false, pause=false, rang=0;
  const regler=()=>{ va(maitre.gain, coupe || pause ? 0 : .8, .04); if(!coupe && !pause) c.resume(); else setTimeout(()=>{ if(coupe || pause) c.suspend(); }, 260); };
  return {
    contexte:c, journal, ouvrir:regler, get coupe() { return coupe; }, couper(x=!coupe) { coupe=x; regler(); return coupe; }, pause(x) { pause=x; regler(); }, rejouer() { rang=0; },
    suivre(s, joue) {
      const v=joue ? s.vitesse : 0, sol=s.sol && s.chute<=0 ? 1 : 0, q=Math.min(1, v/26), p=s.poudre, e=Math.min(1, s.effort/15)*Math.min(1, v/9), d=Math.min(1, s.derape/6);
      va(semelle.v.gain, sol*q*(.10-.045*p)); va(semelle.b.frequency, (700+1500*q)*(1-.5*p));
      va(carre.v.gain, sol*e*(.085-.05*p), .04); va(carre.b.frequency, 2300+2200*q+500*e); va(carre.p.pan, s.carre*-.35);
      va(racle.v.gain, sol*(d*.20+p*q*.10), .04); va(racle.b.frequency, 520+900*q-260*p); va(racle.p.pan, s.carre*-.25);
      va(vent.v.gain, .016+.16*q*q*(sol ? 1 : 1.35), .12); va(vent.b.frequency, 210+950*q, .12); va(grave.v.gain, sol*q*.22);
    },
    jouer(quoi, x={}) {
      if(c.state!=="running") return; journal.push(quoi);
      if(quoi==="porte") { const f=note(montee(rang++)); cloche(f, 1, -.35); cloche(f*1.5, .5, .35, c.currentTime+.055); bouffee(700, 2600, .22, .10, "bandpass"); }
      else if(quoi==="ratee") { rang=Math.max(0, rang-1); choc(190, .16, .22); choc(142, .22, .18); }
      else if(quoi==="touche") { const k=Math.min(1, x.force/7); choc(95, .18, .20+.35*k); bouffee(1500, 260, .30+.25*k, .10+.25*k); }
      else if(quoi==="saute" || quoi==="decolle") bouffee(600, 2400, .20, .06, "bandpass");
      else if(quoi==="chute") { choc(80, .30, .5); bouffee(900, 180, 1.1, .42); }
      else if(quoi==="part") { cloche(note(5), .8); cloche(note(7), .6, .2, c.currentTime+.10); }
      else if(quoi==="arrive") [0,2,4,5,7,9].forEach((k, i)=>cloche(note(k+5), .8, (i%2-.5)*.6, c.currentTime+i*.095));
    }
  };
}
