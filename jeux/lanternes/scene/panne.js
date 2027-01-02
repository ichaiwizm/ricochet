// Une page qui ne s'ouvre pas le dit.
(()=>{ const dire=window.ricochetLangue.dire, echec=t=>{ if(document.body.classList.contains("pret") && !t) return; const e=document.getElementById("attente"); e.textContent=dire(t || "Le jeu n’a pas pu s’ouvrir. Recharge la page."); document.body.classList.remove("pret"); document.body.classList.add("panne"); };
  addEventListener("error", ()=>echec()); addEventListener("unhandledrejection", ()=>echec());
  document.getElementById("toile").addEventListener("webglcontextlost", e=>{ e.preventDefault(); echec("La carte graphique a été reprise par une autre application. Recharge la page."); }); })();
