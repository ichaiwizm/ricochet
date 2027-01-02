import {test} from "node:test";
import assert from "node:assert/strict";
import {readFileSync,mkdtempSync,mkdirSync,copyFileSync,writeFileSync,rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {pathToFileURL} from "node:url";

// La piste lit sa date en s'ouvrant : chaque date demande sa propre copie.
test("L’accueil dessine la même piste que le jeu et relit son temps",async()=>{
  const base=mkdtempSync(join(tmpdir(),"jour-")), jeu=new URL("../jeux/lanternes/scene/",import.meta.url);
  try{
    writeFileSync(join(base,"package.json"),'{"type":"module"}');
    mkdirSync(join(base,"lanternes"));
    copyFileSync(new URL("jour.js",jeu),join(base,"lanternes/jour.js"));
    writeFileSync(join(base,"du-jour.mjs"),readFileSync(new URL("du-jour.mjs",import.meta.url)));
    globalThis.document={querySelector:()=>null};
    const {trace,centre,bilan}=await import(pathToFileURL(join(base,"du-jour.mjs")));
    const marques={};
    for(const jour of ["2027-01-02","2027-01-03","2027-02-28","2027-03-01","2028-02-29"]){
      const d=join(base,jour);
      mkdirSync(d);
      for(const f of ["jour.js","piste.js"])copyFileSync(new URL(f,jeu),join(d,f));
      globalThis.ricochetJour=jour;
      const piste=await import(pathToFileURL(join(d,"piste.js"))), {coder}=await import(pathToFileURL(join(d,"jour.js")));
      const points=trace(jour);
      for(const [lieu,x] of points.slice(1,-1))assert.ok(Math.abs(piste.centre(lieu)-x)<.6,jour+" "+lieu);
      const passage=[];
      for(let k=0;k<=840;k++){const m=500+592*k/840;passage.push(Math.round(100*piste.centre(m)),Math.round(100*m));}
      marques[jour]=coder({temps:42,trace:passage});
      assert.equal(bilan(marques,jour).temps,42);
      assert.ok(Math.abs(centre(points,800)-piste.centre(800))<12);
    }
    assert.deepEqual(bilan(marques,"2027-01-03"),{temps:42,suite:2});
    assert.deepEqual(bilan(marques,"2027-03-02"),{temps:null,suite:2});
    assert.deepEqual(bilan(marques,"2027-01-06"),{temps:null,suite:0});
    assert.deepEqual(bilan(null,"2027-01-02"),{temps:null,suite:0});
    assert.deepEqual(bilan({"2027-01-02":"abime"},"2027-01-02"),{temps:null,suite:0});
  }finally{rmSync(base,{recursive:true});delete globalThis.document;delete globalThis.ricochetJour;}
});
