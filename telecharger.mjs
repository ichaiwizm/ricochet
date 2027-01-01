// Continuer tant que des octets arrivent. Le lecteur vérifie ensuite toutes les empreintes.
export async function telecharger(url, taille, requete = fetch, attente = 90000) {
  const contenu = Buffer.alloc(taille);
  let position = 0;
  for (let tentative = 0; tentative < 4; tentative++) {
    const controle = new AbortController();
    const interrompre = () => controle.abort();
    const veille = setTimeout(interrompre, attente);
    try {
      const r = await requete(url, {
        headers: position ? { Range: "bytes=" + position + "-" } : {},
        signal: controle.signal,
      });
      if (r.status === 200) position = 0; // Serveur sans reprise.
      else if (r.status === 206) {
        const plage = "bytes " + position + "-" + (taille - 1) + "/" + taille;
        if (r.headers.get("content-range") !== plage)
          throw Error("Segment de ressources inattendu.");
      } else {
        if (r.status >= 500) continue;
        throw Error("Ressources non disponibles. Vérifie la version du jeu.");
      }
      for await (const bloc of r.body) {
        if (position + bloc.length > taille) throw Error("Lot trop volumineux.");
        if (!bloc.length) continue;
        contenu.set(bloc, position);
        position += bloc.length;
        veille.refresh();
      }
      if (position === taille) return contenu;
    } catch (e) {
      if (!(e instanceof TypeError || controle.signal.aborted)) throw e;
      if (position === taille) position = 0;
    } finally {
      clearTimeout(veille);
      controle.abort();
    }
  }
  throw Error("Téléchargement interrompu. Vérifie ta connexion et relance le jeu.");
}
