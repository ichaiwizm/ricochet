// Une descente entière dans la vraie page, à sa vraie allure. Le banc donne `ricochetPhoto`.
window.ricochetDescente=async ({images=true, soin=.7, nom=""}={})=>{
  const e=window.ricochetEssai, dormir=t=>new Promise(f=>setTimeout(f, t)), photo=n=>images ? window.ricochetPhoto(nom+n) : null, durees=[]; let compte=false, avant=0;
  const suivre=t=>{ if(compte && avant) durees.push(t-avant); avant=compte ? t : 0; if(!fini) requestAnimationFrame(suivre); }; let fini=false; requestAnimationFrame(suivre);
  await dormir(1500); await photo("00-accueil"); e.partir(false); e.piloter(soin); compte=true;
  const limite=performance.now()+180000, prevues=[4, 9, 15.2, 16.8, 24, 33, 37.4, 46, 51.5, 60]; let k=0;
  while(e.etat!=="fin") { await dormir(40); if(performance.now()>limite) throw Error("la descente ne finit pas"); if(images && e.s.temps>=prevues[k]) { compte=false; await photo(String(++k).padStart(2, "0")+"-descente"); await dormir(60); compte=true; } }
  compte=false; fini=true; await dormir(3200); await photo("90-arrivee");
  durees.sort((a, b)=>a-b); const s=e.s; return {temps:+s.temps.toFixed(2), passees:s.passees, ratees:s.ratees, portes:document.getElementById("rangs").children.length, cadence:Math.round(1000*durees.length/durees.reduce((a, b)=>a+b, 0)), lente:+durees[durees.length*.99|0].toFixed(1), finesse:+e.niveau.toFixed(2), titre:document.getElementById("fin-titre").textContent, medaille:document.getElementById("fin-medaille-mot").textContent};
};
