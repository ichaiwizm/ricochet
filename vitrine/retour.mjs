// Ce bouton appartient aux seuls jeux fournis avec le site.
// Le lecteur HTML hors ligne ne reçoit ni lien ni accès supplémentaire.
function versLaGalerie(bouton,jeu) {
  const langue=new URLSearchParams(location.search).get("lang");
  const anglais=langue==="en" || (langue!=="fr" && !/^fr\b/i.test(navigator.language||"fr"));
  bouton.textContent=anglais?"Back to games":"Retour à la galerie";
  bouton.onclick=()=>{
    const retour=new URL("../",location.href);
    retour.searchParams.set("lang",anglais?"en":"fr");
    if(jeu==="promenades"){
      const lieu=new URLSearchParams(location.search).get("lieu");
      jeu=["estuaire","postier","rouages"].includes(lieu)?lieu:"postier";
    }
    if(jeu==="village" && new URLSearchParams(location.search).get("lieu")==="marees")jeu="marees";
    // Chaque petit monde a sa page, et sa carte porte le même nom.
    if(jeu==="petits-mondes")jeu=new URLSearchParams(location.search).get("monde")??location.pathname.split("/").pop().replace(/\.html$/,"");
    retour.hash=jeu;
    location.replace(retour);
  };
}
export function retour(texte,jeu,exemple=false) {
  if(!/^[a-z-]+$/.test(jeu))throw Error("Identifiant de jeu non reconnu.");
  const signe=exemple?"</script>\n</html>":"quitter.onclick = () => signaler('quitter');";
  if(texte.split(signe).length!==2)throw Error("Menu de sortie à vérifier pour "+jeu);
  const cible=exemple?'document.querySelector("#quitter")':"quitter";
  const appel=";("+versLaGalerie.toString()+")("+cible+","+JSON.stringify(jeu)+");\n";
  return texte.replace(signe,()=>appel+(exemple?signe:""));
}
