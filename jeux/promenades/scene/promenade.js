import { ouvrir, indications } from "./simulation.js";
import { preparer } from "./rendu.js";
import { rivage } from "./rivage.js";
const $=nom=>document.getElementById(nom),{dire}=ricochetLangue;
const toile=$("vue"),dessus=$("points"),calque=dessus.getContext("2d");
const demande=new URLSearchParams(location.search).get("lieu");
const id=["estuaire","postier","rouages"].includes(demande)?demande:"postier";
document.body.dataset.lieu=id;
const cible=$("indication"),avance=$("avance"),barre=avance.querySelector("progress");
function preciser(lu,total){
  if(total)barre.value=100*lu/total;
  avance.querySelector("p").textContent=lu===total?dire("Installation du décor…"):(lu/1e6).toFixed(1)+dire(" Mo reçus");
}
function echec(e){
  console.error(e);
  avance.hidden=false;
  avance.querySelector("strong").textContent=dire("La visite n’a pas pu commencer");
  barre.hidden=true;
  avance.querySelector("p").textContent=dire(e.message||"Recharge la page.");
  const a=avance.querySelector("a");
  if(!location.pathname.startsWith("/ricochet/"))a.href="./sortie.html";
  a.hidden=false;
}
function marqueurs(t,instant,pied){
  const c=calque;
  c.clearRect(0,0,innerWidth,innerHeight);
  if(pied){
    c.fillStyle="white";c.shadowColor="#123";c.shadowBlur=4;
    c.beginPath();c.arc(innerWidth/2,innerHeight/2,3,0,Math.PI*2);c.fill();
  }
  let precedent;
  for(const r of t.liste){
    const x=r.x*innerWidth,y=r.y*innerHeight;
    const couleur=["","#ffe486","#99ffbc","#ff7b5b","#ffe482","#fff5bc","#fff","#fff4bc"][r.aspect];
    const taille=Math.max(6,Math.min(innerHeight/50,17))*r.taille;
    c.shadowColor="#422a15";c.shadowBlur=4;
    if(r.relie && precedent){
      c.strokeStyle=couleur;c.lineWidth=2.2;
      c.beginPath();c.moveTo(...precedent);c.lineTo(x,y);c.stroke();
    }
    precedent=[x,y];
    const rayon=taille*(1+.08*Math.sin(instant*4));
    c.beginPath();c.arc(x,y,rayon,0,2*Math.PI);
    c.lineWidth=r.aspect===6?1.8:3;
    c.strokeStyle=couleur;c.stroke();
    if(r.aspect===4 || r.aspect===5 || r.aspect===6){
      c.shadowBlur=0;c.beginPath();c.arc(x,y,rayon+4,0,2*Math.PI);
      c.lineWidth=1.5;c.strokeStyle="#fff";c.stroke();continue;
    }
    c.fillStyle=couleur;c.fill();
    c.fillStyle="white";c.shadowBlur=8;c.shadowColor=couleur;
    c.beginPath();
    for(let i=0;i<8;i++){
      const a=i*Math.PI/4,d=rayon*(i%2?.25:1.55);
      c.lineTo(x+Math.cos(a)*d,y+Math.sin(a)*d);
    }
    c.closePath();c.fill();
  }
  const titre=dire(t.titre);
  if(cible.firstElementChild.textContent!==titre)cible.firstElementChild.textContent=titre;
  const conseil=dire(id==="estuaire" && t.titre.startsWith("Le banc de sable")
    ?"Clique dans le cercle sur la plage ou glisse le voilier jusqu’aux marches."
    :t.phrase);
  if(cible.lastElementChild.textContent!==conseil)cible.lastElementChild.textContent=conseil;
  cible.hidden=!t.titre&&!t.phrase;cible.classList.toggle("haut",t.haut);
}
async function jouer(){
  const {m,fiche,brut}=await ouvrir(id,preciser);
  const dessiner=preparer(toile,m,brut,id,fiche);
  document.title=dire(fiche.nom)+" · Ricochet";
  const sons=id==="estuaire"?rivage($("bruits"),m):null;
  const touches=new Set();
  let dernier=0,maintenant=0,reste=0,actif=!ricochetEntrees.ouvert,main=null;
  function mesurer(){
    const ratio=Math.min(2,devicePixelRatio,Math.sqrt(2457600/(innerWidth*innerHeight)));
    toile.width=dessus.width=Math.round(innerWidth*ratio);
    toile.height=dessus.height=Math.round(innerHeight*ratio);
    calque.setTransform(ratio,0,0,ratio,0,0);
  }
  mesurer();
  const rapport=()=>innerWidth/innerHeight;
  const xy=e=>[e.clientX/innerWidth,e.clientY/innerHeight];
  function changer(){
    m._changer();
    $("descendre").textContent=dire(m._aPied()?"Remonter":"À pied");
    $("retourner").hidden=!!m._aPied();
  }
  function annuler(){
    touches.clear();main=null;dernier=0;m._relacher(0,0,false);
  }
  function arreter(e){
    actif=!e.detail;annuler();sons?.pause(!actif);
    if(actif)requestAnimationFrame(image);
  }
  $("pause").onclick=()=>ricochetEntrees.menu(true);
  $("retourner").onclick=()=>m._orienter(Math.PI,0);
  $("descendre").onclick=changer;
  addEventListener("ricochet-menu",arreter);
  addEventListener("resize",mesurer);
  addEventListener("blur",annuler);
  document.addEventListener("visibilitychange",()=>{
    if(document.hidden&&actif)ricochetEntrees.menu(true);
  });
  const mouvement=new Set(["KeyA","KeyD","KeyS","KeyW","ArrowLeft","ArrowRight","ArrowUp","ArrowDown","ShiftLeft","ShiftRight"]);
  addEventListener("keydown",e=>{
    if(!actif||e.metaKey||e.ctrlKey||e.altKey)return;
    const k=e.code;
    if(mouvement.has(k)){e.preventDefault();touches.add(k);return;}
    if(e.target instanceof HTMLButtonElement && (k==="Space"||k==="Enter"))return;
    if(k==="Equal"||k==="NumpadAdd"||e.key==="+")m._zoomer(.90,.5,.5);
    else if(k==="Minus"||k==="NumpadSubtract"||e.key==="-")m._zoomer(1.11,.5,.5);
    else if(!e.repeat){
      if(k==="Enter")changer();
      if(k==="KeyC")m._recentrer();
      if(k==="KeyE"&&m._aPied())m._relacher(.5,.5,true);
      if(k==="KeyM")sons?.basculer();
    }
  });
  addEventListener("keyup",e=>touches.delete(e.code));
  toile.oncontextmenu=e=>e.preventDefault();
  toile.onpointerdown=e=>{
    if(!actif||main)return;
    toile.setPointerCapture(e.pointerId);
    const decaler=e.altKey||e.button===2;
    main={id:e.pointerId,x:e.clientX,y:e.clientY,origineX:e.clientX,origineY:e.clientY,decaler,
      glisse:false,voile:!decaler && m._attraper(...xy(e))};
  };
  toile.onpointermove=e=>{
    if(!actif)return;
    if(!main){
      toile.style.cursor=m._montrer(...xy(e))?"pointer":"grab";
      return;
    }
    if(main.id!==e.pointerId)return;
    if(!main.glisse&&Math.hypot(e.clientX-main.origineX,e.clientY-main.origineY)<4)return;
    main.glisse=true;
    const x=(e.clientX-main.x)/innerHeight,y=(e.clientY-main.y)/innerHeight;
    if(main.voile)m._tirer(...xy(e));
    else if(m._aPied())m._orienter(x,y);
    else if(main.decaler)m._glisser(x,y);
    else m._orienter(5*x,4.4*y);
    main.x=e.clientX;main.y=e.clientY;
  };
  toile.onpointerup=e=>{
    if(main?.id!==e.pointerId)return;
    m._relacher(...xy(e),!main.glisse&&!main.decaler); main=null;
  };
  toile.onpointercancel=annuler;
  toile.addEventListener("wheel",e=>{
    if(!actif)return;
    e.preventDefault();
    if(m._prise())m._lever(-.004*e.deltaY);
    else m._zoomer(Math.exp(Math.max(-.25,Math.min(.25,e.deltaY*.002))),...xy(e));
  },{passive:false});
  function axe(plus,moins){return Number(touches.has(plus))-Number(touches.has(moins));}
  function avancer(dt){
    const a=axe("ArrowLeft","ArrowRight"),b=axe("ArrowUp","ArrowDown");
    if(a||b)m._orienter(dt*a*1.7,dt*b*(m._aPied()?-.7:.7));
    const avant=axe("KeyW","KeyS"),cote=axe("KeyD","KeyA");
    m._pas(dt,rapport(),avant,cote,touches.has("ShiftLeft")||touches.has("ShiftRight"));
    maintenant+=dt;
  }
  function image(t){
    if(!actif)return;
    reste+=dernier?Math.min(.2,(t-dernier)/1000):0;
    dernier=t;
    while(reste>=1/60){avancer(1/60);reste-=1/60;}
    const infos=indications(m);
    dessiner(maintenant,infos.vue);
    marqueurs(infos,maintenant,!!m._aPied());
    sons?.actualiser(infos.vue,maintenant);
    requestAnimationFrame(image);
  }
  for(let i=0;i<24;i++)avancer(1/60);
  image(performance.now());
  avance.hidden=true;$("gestes").hidden=false;
}
jouer().catch(echec);
