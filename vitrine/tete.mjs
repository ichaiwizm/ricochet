// Ce que le site ajoute en tête de ses pages : l'aperçu d'un lien partagé, et la liste des fichiers à demander d'avance.
const SITE="https://ichaiwizm.github.io/ricochet/";
const propre=t=>t.replace(/&/g,"&amp;").replace(/"/g,"&quot;").replace(/</g,"&lt;");

// Un lien partagé est lu par un robot qui ne dit pas sa langue. La phrase est donc dans les deux.
export const PAGES={
  accueil:{chemin:"",titre:"Ricochet · Joue tout de suite dans ton navigateur",phrase:"Des jeux et des petits mondes en 3D, gratuits, sans compte ni installation. Free games and little 3D worlds, nothing to install."},
  catastrophes:{chemin:"catastrophes/catastrophes.html",titre:"Catastrophes · Ricochet",phrase:"Cinq météores pour abattre la tour rouge. Five meteors to bring down a cardboard city."},
  relais:{chemin:"relais/relais.html",titre:"Le relais des toits · The Rooftop Relay",phrase:"Cours sur les toits et rallume le phare. Race over the rooftops and relight the lighthouse."},
  village:{chemin:"village/visite.html",titre:"Le Village des marées · The Tidal Village",phrase:"Visite un port à pied ou à vélo, jusqu’à la nuit. Roam a harbour on foot or by bike until nightfall."},
  marees:{chemin:"village/marees.html?lieu=marees",titre:"La Maison des marées · The Tide House",phrase:"Remets en ordre la galerie du gardien avant la nuit. Tidy the keeper’s porch before nightfall."},
  ruelle:{chemin:"ruelle/visite.html",titre:"La ruelle du port · The Harbour Lane",phrase:"Descends la ruelle avec Sayo, jusqu’à l’eau. Walk Sayo down the stone lane to the water."},
  renard:{chemin:"renard/visite.html",titre:"Le renard qui boude · The Sulking Fox",phrase:"Il pleut tant que le renard boude. À toi de le consoler. It rains as long as the fox sulks. Cheer him up."},
  lanternes:{chemin:"lanternes/index.html",titre:"La descente aux lanternes · Lantern Run",phrase:"Passe sous chaque guirlande et arrive en bas avant la lueur. Ski under every garland and beat the glow to the bottom."},
  pasteques:{chemin:"pasteques/pasteques.html",titre:"La route aux pastèques · Melon Run",phrase:"Livre un camion de pastèques au marché sans tout perdre en route. Get a truckload of melons to market before you lose them all."},
  atelier:{chemin:"atelier/atelier.html",titre:"L’atelier · The Workshop",phrase:"Coupe, casse, brûle, fais sauter. Dix défis sur une table. Slice, smash, burn, blow up. Ten challenges on one table."},
  marteau:{chemin:"marteau/marteau.html",titre:"Le marteau · The Hammer",phrase:"Plante, arrache, fends. Nail, pry, split. Every blow answers back."},
  convoi:{chemin:"convoi/convoi.html",titre:"Le convoi · The Convoy",phrase:"Un jeu de tir. Arrête le camion et ses quatre soldats. A shooting game. Stop the truck and its four soldiers."},
  soin:{chemin:"soin/soin.html",titre:"Le salon de soin · The Spa",phrase:"Fais mousser puis rince, au bout des doigts. Lather up, then rinse, at your fingertips."},
  cube:{chemin:"cube/cube.html",titre:"L’île-cube · The Cube Island",phrase:"Tourne la maquette et suis le cours de l’eau. Turn the model and follow the stream."},
  comete:{chemin:"petits-mondes/comete.html",titre:"La ville de la comète · The Comet City",phrase:"Photographie la comète à chacun de ses trois passages. Catch the comet on each of its three passes."},
  alpin:{chemin:"petits-mondes/alpin.html",titre:"Village sous la neige · Village in the Snow",phrase:"Prends le train en main et freine à temps. Drive the little train and brake in time."},
  phare:{chemin:"petits-mondes/phare.html",titre:"L’île au phare · Lighthouse Island",phrase:"Trouve la baleine et ramène un canot au port. Find the whale and bring a rowboat home."},
  embruns:{chemin:"petits-mondes/embruns.html",titre:"Les carillons d’été · Summer Chimes",phrase:"Trois clochettes face à la mer. Fais sonner la bonne quand son pétale arrive. Three bells facing the sea. Ring the right one as its petal arrives."},
  remise:{chemin:"petits-mondes/remise.html",titre:"La roue libre · Freewheel",phrase:"Répare un vélo et rouvre l’atelier. Fix a bike and reopen the workshop."},
  traverse:{chemin:"petits-mondes/traverse.html",titre:"Après la séance · After the Movie",phrase:"Trois sardines, trois chatons, un taxi. Traverse la rue au bon moment. Three sardines, three kittens, one taxi. Cross the street at the right moment."},
  lisiere:{chemin:"petits-mondes/lisiere.html",titre:"Le grand roux · The Great Red Stag",phrase:"Suis le regard du cerf et trouve six animaux cachés. Follow the stag’s gaze and find six hidden animals."},
  estuaire:{chemin:"promenades/estuaire.html?lieu=estuaire",titre:"Les îles de verre · The Glass Islands",phrase:"Remets le voilier à flot et gagne la régate. Refloat the sailboat and win the regatta."},
  postier:{chemin:"promenades/postier.html?lieu=postier",titre:"La poste de poche · The Pocket Post Office",phrase:"Aide Milo à livrer une lettre sans adresse. Help Milo deliver a letter with no address."},
  rouages:{chemin:"promenades/rouages.html?lieu=rouages",titre:"Le mouvement · The Movement",phrase:"Retiens l’ordre des étoiles et remonte l’horloge. Remember the stars and wind up the clock."},
  chut:{chemin:"chut/chut.html",titre:"Chut · Hush",phrase:"Un jeu d’horreur au casque. Ce qui marche dans la maison est aveugle. A horror game for headphones. What walks in this house is blind."},
  "col-de-braise":{chemin:"exemples/col-de-braise.html",titre:"Col de braise · Ember Pass",phrase:"Dérape dans les virages et bats la voiture bleue. Drift through the bends and beat the blue car."},
  averse:{chemin:"exemples/averse.html",titre:"L’averse des bains · Downpour at the Baths",phrase:"Mène l’enquête pour rendre trois parapluies. Solve the case of the three umbrellas."},
  "perles-jumelles":{chemin:"exemples/perles-jumelles.html",titre:"Perles jumelles · Twin Pearls",phrase:"Joue à deux sur le même clavier. Two players, one keyboard."},
};
export function partager(page,nom){
  const {chemin,titre,phrase}=PAGES[nom],image=SITE+"partage/"+(nom==="accueil"?"catastrophes":nom)+".jpg";
  const lignes=[["og:type","website"],["og:site_name","Ricochet"],["og:title",titre],["og:description",phrase],["og:url",SITE+chemin],["og:image",image],["og:image:width","1200"],["og:image:height","630"]].map(([p,c])=>`<meta property="${p}" content="${propre(c)}">`);
  lignes.push(`<meta name="description" content="${propre(phrase)}">`,`<meta name="twitter:card" content="summary_large_image">`);
  const signe=/<meta charset="?utf-8"?>/i;
  if(page.split(signe).length!==2 || page.includes("og:title"))throw Error("En-tête à vérifier pour "+nom);
  return page.replace(signe,m=>m+"\n"+lignes.join("\n")+"\n");
}

/** Les modules que la page finira par demander un par un. lire(nom) rend le texte d'un fichier de la page, plus : ceux qu'elle choisit en marchant. */
export function modules(page,lire,plus=[]){
  const carte=JSON.parse(page.match(/<script type="importmap">([\s\S]*?)<\/script>/)?.[1]??'{"imports":{}}').imports;
  const entrees=[...page.matchAll(/<script type="module" src="([^"]+)"/g)].map(m=>m[1]),vus=new Set();
  const nommer=(ref,depuis)=>{
    const k=Object.keys(carte).filter(k=>k===ref||k.endsWith("/")&&ref.startsWith(k)).sort((a,b)=>b.length-a.length)[0];
    if(k)return new URL(carte[k]+ref.slice(k.length),"http://x/").pathname.slice(1);
    return /^\.{0,2}\//.test(ref)?new URL(ref,"http://x/"+depuis).pathname.slice(1):null;
  };
  const suivre=nom=>{
    if(!nom || vus.has(nom))return;
    vus.add(nom);
    for(const m of lire(nom).matchAll(/(?:^|[;\n}])\s*(?:import|export)\s*(?:[\w$*\s{},]+?\s*from\s*)?["']([^"'\n]+)["']/g))suivre(nommer(m[1],nom));
  };
  for(const e of [...entrees,...plus])suivre(nommer(e.startsWith(".")?e:"./"+e,""));
  return [...vus];
}
/** Demander tout de suite ces fichiers, au lieu d'attendre que chacun nomme le suivant. */
export function precharger(page,noms,donnees=[]){
  const liens=noms.map(n=>`<link rel="modulepreload" href="./${n}">`).concat(donnees.map(n=>`<link rel="preload" as="fetch" crossorigin href="./${n}">`)).join("\n");
  // Un navigateur refuse une carte de modules lue après un premier module, et les petits fichiers du premier affichage
  // (style, textes) doivent partir avant. Les liens viennent donc juste devant le premier module, après la carte.
  const cartes=page.match(/<script type="importmap">[\s\S]*?<\/script>/g)??[];
  if(cartes.length>1)throw Error("Une seule carte de modules par page");
  const apres=cartes.length?page.indexOf(cartes[0])+cartes[0].length:0;
  const premier=page.slice(apres).search(/<script type="module"/);
  if(premier>=0){const i=apres+premier;return page.slice(0,i)+liens+"\n"+page.slice(i)}
  if(cartes.length)return page.slice(0,apres)+"\n"+liens+"\n"+page.slice(apres);
  const fin="</head>";
  if(page.split(fin).length!==2)throw Error("Page sans fin d’en-tête");
  return page.replace(fin,()=>liens+"\n"+fin);
}
