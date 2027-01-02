import {message} from "./message.mjs";

const prendre=selecteur=>document.querySelector(selecteur);
const idee=prendre("#idee"), copier=prendre("#copier"), apercu=prendre("#message");
const choix=prendre("#langue"), resultat=prendre("#resultat");
const exemples=[...document.querySelectorAll("button[data-idee]")];
const liens=document.querySelectorAll("a[data-jeu],a[data-communaute]");
const navigateur=navigator.languages?.[0] || navigator.language || "fr";
const adresse=new URL(location.href);
const demande=adresse.searchParams.get("lang");
let langue=["en","fr"].includes(demande)?demande:(/^fr\b/i.test(navigateur)?"fr":"en");
let choisi=null;

function actualiser(){
  apercu.value=message(idee.value,langue);
  resultat.textContent="";
  for(const bouton of exemples)bouton.setAttribute("aria-pressed",String(bouton===choisi));
}

function afficher(){
  const anglais=langue==="en";
  document.documentElement.lang=langue;
  document.title=anglais?"Ricochet · Play right now in your browser":"Ricochet · Joue tout de suite dans ton navigateur";
  for(const node of document.querySelectorAll("[data-en]")){
    node.dataset.fr??=node.textContent;
    node.textContent=node.dataset[langue];
  }
  for(const node of document.querySelectorAll("[data-label-en]")){
    node.dataset.labelFr??=node.getAttribute("aria-label");
    node.setAttribute("aria-label",anglais?node.dataset.labelEn:node.dataset.labelFr);
  }
  for(const lien of liens){
    const cible=new URL(lien.href);
    cible.searchParams.set("lang",langue);
    lien.href=cible;
  }
  choix.textContent=anglais?"Français":"English";
  choix.lang=anglais?"fr":"en";
  choix.href="?lang="+choix.lang;
  idee.placeholder=anglais?"A 3D drifting race":"Une course 3D avec dérapages";
  if(choisi)idee.value=anglais?choisi.dataset.idea:choisi.dataset.idee;
  actualiser();
}
choix.addEventListener("click",event=>{
  if(event.ctrlKey||event.metaKey||event.shiftKey||event.altKey)return;
  event.preventDefault();
  langue=choix.lang;
  const url=new URL(location.href);
  url.searchParams.set("lang",langue);
  history.replaceState(null,"",url);
  afficher();
});
for(const bouton of exemples){
  bouton.addEventListener("click",()=>{
    choisi=bouton;
    idee.value=langue==="en"?bouton.dataset.idea:bouton.dataset.idee;
    actualiser();
    idee.focus();
    idee.select();
  });
}
idee.addEventListener("input",()=>{choisi=null;actualiser();});
copier.addEventListener("click",async()=>{
  const texte=apercu.value;
  try{
    await navigator.clipboard.writeText(texte);
    if(texte===apercu.value)resultat.textContent=langue==="en"?"Copied. Paste it into your chat or coding agent.":"Copié. Colle le message dans ta discussion ou ton agent.";
  }catch{
    apercu.closest("details").open=true;
    apercu.focus();
    apercu.select();
    const raccourci=/Mac/.test(navigator.platform)?"⌘ C":"Ctrl + C";
    resultat.textContent=langue==="en"?"Text selected. Copy it with "+raccourci+".":"Texte sélectionné. Copie-le avec "+raccourci+".";
  }
});
afficher();
