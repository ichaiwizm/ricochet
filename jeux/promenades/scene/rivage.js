// Le navigateur ne crée aucune sortie audio avant un geste explicite sur le bouton.
const matieres=["pierre","bois","toit","enduit","tissu","feuillage","metal","terre","eau","","","neige"];
const db=valeur=>10**((valeur??0)/20);
const dans=(nombre,plage)=>!plage||(nombre>=plage[0]&&nombre<=plage[1]);

export function varianteDeSol(pas,[x,y,z,matiere]){
  return pas.sols.find(s=>s.matieres?s.matieres.includes(matieres[matiere]):
    dans(x,s.x)&&dans(y,s.y)&&dans(z,s.z)) ?? {son:pas.ailleurs};
}

export function rivage(bouton,m){
  let contexte,actif=false,enPause=false,volume,depart,donnees;
  const cache=new Map(), boucles=[], compteurs=new Map();
  const charger=async url=>{
    const reponse=await fetch(url);
    if(!reponse.ok)throw Error("Prise indisponible");
    return reponse;
  };
  function rang(nom){
    const n=compteurs.get(nom)??0;
    compteurs.set(nom,n+1);
    return n;
  }
  async function jouer(son,index,gain,pan=0){
    const {variantes,boucle}=donnees.banque.sons[son];
    const nom=variantes[index%variantes.length].fichier;
    if(!cache.has(nom))
      cache.set(nom,charger("./mondes/commun/sons/"+nom).then(r=>r.arrayBuffer()).then(x=>contexte.decodeAudioData(x)));
    const source=contexte.createBufferSource(), v=contexte.createGain(), stereo=contexte.createStereoPanner();
    source.buffer=await cache.get(nom);
    source.loop=boucle;
    v.gain.value=gain;
    stereo.pan.value=pan;
    source.connect(v).connect(stereo).connect(volume);
    source.start(0,boucle?Math.random()*source.buffer.duration:0);
    return {gain:v.gain,pan:stereo.pan};
  }
  function pause(oui){
    enPause=oui;
    if(!contexte)return;
    if(oui||!actif)contexte.suspend().catch(erreur);else contexte.resume().catch(erreur);
  }
  function erreur(){
    actif=false;
    if(volume)volume.gain.value=0;
    bouton.textContent=ricochetLangue.dire("Son indisponible");
    bouton.setAttribute("aria-pressed","false");
    bouton.disabled=true;
  }
  async function basculer(){
    if(bouton.disabled)return;
    actif=!actif;
    bouton.textContent=ricochetLangue.dire(actif?"Son actif":"Son coupé");bouton.setAttribute("aria-pressed",String(actif));
    try{
      if(!contexte){
        contexte=new AudioContext();
        volume=contexte.createGain(); volume.connect(contexte.destination);volume.gain.value=.45;
        depart=Promise.all(["./mondes/commun/sons/sons.json","./mondes/estuaire/sons.json"].map(url=>charger(url).then(r=>r.json())))
          .then(([banque,fiche])=>{
            donnees={banque,fiche};
            return Promise.all(fiche.ambiances.map(async b=>{
              const source=await jouer(b.son,b.variante-1,0);
              boucles.push({...b,...source});
            }));
          });
      }
      pause(enPause);await depart;
    }catch{erreur();}
  }
  bouton.hidden=false;bouton.onclick=basculer;
  let position=null,prochain=4,dernier=-1;
  function actualiser(vue,t){
    if(!actif||enPause||!donnees)return;
    if(t-dernier>=.08){
      dernier=t;
      // Depuis la vue de dessus, on écoute le point de la rive que l’on regarde.
      const distance=vue[5]<-.01?Math.max(0,-vue[2]/vue[5])*(1-vue[13]):0;
      const x=vue[0]+distance*vue[3],y=vue[1]+distance*vue[4];
      function situer([a,b],rayon){
        const dx=a-x,dy=b-y,d=Math.hypot(dx,dy);
        return [Math.max(0,1-d/rayon)**2,(dx*vue[6]+dy*vue[7])/(1+d)];
      }
      for(const b of boucles){
        const [niveau,pan]=situer(b.ou,b.portee);
        b.gain.setTargetAtTime(.14*niveau,contexte.currentTime,.12);
        b.pan.setTargetAtTime(pan,contexte.currentTime,.12);
      }
      if(t>prochain){
        const bruit=donnees.fiche.hasards[0];
        const i=rang(bruit.son);
        const [niveau,pan]=situer(bruit.ou[i%bruit.ou.length],donnees.banque.sons[bruit.son].portee);
        jouer(bruit.son,i,.4*niveau*db(bruit.gain),pan).catch(erreur);
        prochain=t+bruit.attente[0]+Math.random()*(bruit.attente[1]-bruit.attente[0]);
      }
    }
    if(vue[13]<.99){position=null;return;}
    const ptr=m._appui();
    const appui=new Float32Array(m.HEAPU8.buffer,ptr,5);
    const [x,y,,,court]=appui, pas=donnees.fiche.pas;
    if(!position){position=[x,y];return;}
    if(Math.hypot(position[0]-x,position[1]-y)<pas.foulee[court])return;
    const sol=varianteDeSol(pas,appui);
    jouer(sol.son,rang(sol.son),.2*db(sol.gain)).catch(erreur);
    position=[x,y];
  }
  return {actualiser,pause,basculer};
}
