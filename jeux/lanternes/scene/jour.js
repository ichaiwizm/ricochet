// Le ricochet du jour : la date donne le parcours, et le lien porte le passage à battre. Aucun compte, aucun envoi.
const vraie=t=>{ const m=/^(20(?:2[7-9]|[3-9]\d))-(\d\d)-(\d\d)$/.exec(t ?? ""); if(!m) return null; const d=new Date(Date.UTC(+m[1], m[2]-1, +m[3])); return d.toISOString().slice(0, 10)===t ? t : null; };
/// La date du calendrier de la personne : le parcours change à minuit, chez elle.
export const aujourdhui=(d=new Date())=>`${d.getFullYear()}-${String(d.getMonth()+1).padStart(2, "0")}-${String(d.getDate()).padStart(2, "0")}`;
const ou=globalThis.location, demande=ou ? new URLSearchParams(ou.search).get("jour") : globalThis.ricochetJour ?? null;
/// La date jouée, ou rien pour le grand parcours. Une date illisible donne celle d'aujourd'hui.
export const JOUR=demande===null ? null : vraie(demande) ?? aujourdhui();
export const graine=t=>{ let h=2166136261; for(const c of "lanternes "+t) h=Math.imul(h^c.charCodeAt(0), 16777619); h^=h>>>15; h=Math.imul(h, 2246822519); return (h^h>>>13)>>>0; };

// Le passage dans le lien : un point tous les quarts de seconde, à cinq centimètres près, et seulement ce qui change d'un point à l'autre.
const LETTRES="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_", SAUT=5, FIN=5, LONG=3000, VERSION=1;
const somme=t=>{ const h=graine(t); return LETTRES[h&63]+LETTRES[h>>>6&63]+LETTRES[h>>>12&63]; };
/// `trace` : x et distance en centimètres, vingt fois par seconde.
export function coder({temps, trace}) {
  let t=""; const mettre=n=>{ let u=n<0 ? -2*n-1 : 2*n; do { const k=u%32; u=Math.floor(u/32); t+=LETTRES[k+(u ? 32 : 0)]; } while(u); };
  const n=Math.ceil(trace.length/2/SAUT); mettre(VERSION); mettre(Math.round(temps*100)); mettre(n);
  const a=[0, 0], v=[0, 0]; for(let i=0;i<n;i++) for(const k of [0, 1]) { const q=Math.round(trace[2*i*SAUT+k]/FIN), e=q-a[k]; mettre(i ? e-v[k] : q); v[k]=i ? e : 0; a[k]=q; }
  return t+somme(t);
}
/// Rend le passage, ou rien si le lien est abîmé, coupé, ou ne suit pas la piste.
export function decoder(t, {centre, depart, arrivee}) {
  if(typeof t!=="string" || t.length<20 || t.length>LONG || !/^[\w-]+$/.test(t) || somme(t.slice(0, -3))!==t.slice(-3)) return null;
  const N=[]; { let u=0, p=1; for(const c of t.slice(0, -3)) { const k=LETTRES.indexOf(c); u+=(k&31)*p; if(k&32) { p*=32; if(p>2**30) return null; } else { N.push(u%2 ? -(u+1)/2 : u/2); u=0; p=1; } } if(p!==1) return null; }
  const [version, cs, n]=N, temps=cs/100; if(version!==VERSION || !(temps>10 && temps<=300) || N.length!==3+2*n || Math.abs(n-temps*20/SAUT)>2) return null;
  const P=[], a=[0, 0], v=[0, 0]; for(let i=0;i<n;i++) { const p=[0, 0]; for(const k of [0, 1]) { const q=N[3+2*i+k]; if(i) { v[k]+=q; a[k]+=v[k]; } else a[k]=q; p[k]=a[k]*FIN/100; }
    const q=P.at(-1); if(Math.abs(p[0]-centre(p[1]))>60 || q && (p[1]<q[1]-3 || Math.hypot(p[0]-q[0], p[1]-q[1])>14)) return null; P.push(p); }
  const f=P.at(-1), g=P.at(-2); if(Math.abs(P[0][1]-depart)>2 || f[1]<arrivee-16 || f[1]>arrivee+2) return null;
  // Entre deux points, une courbe douce ; après le dernier, tout droit jusqu'à la ligne.
  const trace=[], lieu=i=>P[i] ?? (i<0 ? P[0] : [f[0]+(f[0]-g[0])*(i-n+1), f[1]+(f[1]-g[1])*(i-n+1)]);
  for(let k=0;k<=temps*20;k++) { const i=Math.floor(k/SAUT), t=k/SAUT-i, [A, B, C, D]=[lieu(i-1), lieu(i), lieu(i+1), lieu(i+2)]; for(const c of [0, 1]) trace.push(Math.round(50*(2*B[c]+(C[c]-A[c])*t+(2*A[c]-5*B[c]+4*C[c]-D[c])*t*t+(3*B[c]-A[c]-3*C[c]+D[c])*t*t*t))); }
  return {temps, trace};
}
/// Ce qui suit le # ne part jamais au serveur.
const PUBLIC="https://ichaiwizm.github.io/ricochet/lanternes/";
export function lien(passage) { const web=ou?.protocol==="https:" && !globalThis.ricochetEntrees?.application; return `${web ? ou.origin+ou.pathname : PUBLIC}?jour=${JOUR}#f=${coder(passage)}`; }
export const defi=ou?.hash.startsWith("#f=") ? ou.hash.slice(3) : null;
/// Passe du grand parcours à celui du jour, et retour.
export function changer() { const u=new URL(ou.href); u.hash=""; if(JOUR===null) u.searchParams.set("jour", aujourdhui()); else u.searchParams.delete("jour"); ou.assign(u.href); }
export async function copier(t) {
  try { await navigator.clipboard.writeText(t); return true; } catch { /* Ancienne façon, pour les pages sans presse-papiers. */ }
  const z=document.createElement("textarea"); z.value=t; z.style.cssText="position:fixed;top:0;opacity:0"; document.body.append(z); z.select(); let ok=false; try { ok=document.execCommand("copy"); } catch { /* Le lien s'affichera. */ } z.remove(); return ok;
}
