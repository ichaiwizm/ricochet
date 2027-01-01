import { test } from "node:test";
import assert from "node:assert/strict";
import { telecharger } from "./telecharger.mjs";
const fragment = (texte, plage) => new Response(texte, plage ?
  {status:206,headers:{"Content-Range":plage}} : {});
test("Reprise à l’octet près après une coupure", async()=>{
  const demandes=[];
  const lot=await telecharger("local",6,async(_,options)=>{
    demandes.push(options.headers.Range);
    return demandes.length===1 ? fragment("abc") : fragment("def","bytes 3-5/6");
  });
  assert.equal(lot.toString(),"abcdef");
  assert.deepEqual(demandes,[undefined,"bytes=3-"]);
});
test("Repartir à zéro si le serveur ignore la plage", async()=>{
  const suite=["abc","abcdef"];
  assert.equal((await telecharger("local",6,async()=>fragment(suite.shift()))).toString(),"abcdef");
});
test("Refuser une plage incohérente et un corps excessif", async()=>{
  await assert.rejects(telecharger("local",6,async()=>fragment("abc","bytes 1-3/6")),/Segment/);
  await assert.rejects(telecharger("local",2,async()=>fragment("abc")),/volumineux/);
});
test("Une connexion interrompue ne crée pas de boucle", async()=>{
  let n=0;
  await assert.rejects(telecharger("local",6,async()=>{n++;throw TypeError()}),/interrompu/);
  assert.equal(n,4);
});
test("Une liaison lente qui avance peut dépasser la limite d’inactivité",async()=>{
  const recevoir=async()=>new Response(new ReadableStream({
    async pull(c){
      await new Promise(resolve=>setTimeout(resolve,30));
      c.enqueue(Uint8Array.of(1));
      if(++this.n===8)c.close();
    },n:0
  }));
  assert.equal((await telecharger("local",8,recevoir,150)).length,8);
});
