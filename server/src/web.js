// Páginas web: galería pública y panel de moderación.
// Los dibujos se decodifican en el navegador (zlib → capas RGBA) y se muestran
// con un efecto de "balanceo 3D" (cada capa se mueve según su profundidad) o en anaglifo.

const COMMON_CSS = `
:root{--blue:#2b9ee0;--blue2:#8fd6fa;--line:#b4b6be;--text:#3c3c44;--text2:#868892;--bg:#e9eaee}
*{box-sizing:border-box}
body{margin:0;font-family:system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;color:var(--text);
 background:repeating-linear-gradient(135deg,#eef0f3 0 14px,#e6e8ec 14px 28px)}
header{background:linear-gradient(#b8e4fb,#7cc6f2);border-bottom:1px solid #5eaedf;padding:14px 20px;
 display:flex;align-items:center;gap:12px;box-shadow:0 2px 6px rgba(0,0,0,.15)}
header h1{margin:0;font-size:22px}
header small{color:#2c5a78}
.tabs{display:flex;gap:8px;margin:16px 20px 0}
.tab{border:1px solid var(--line);background:linear-gradient(#fff,#e2e3e8);border-radius:10px;padding:8px 16px;
 font-size:15px;cursor:pointer;color:var(--text);box-shadow:0 2px 3px rgba(0,0,0,.12)}
.tab.on{background:linear-gradient(var(--blue2),var(--blue));border-color:#1a7fbe;color:#fff}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(210px,1fr));gap:16px;padding:16px 20px}
.card{background:#fff;border:1px solid var(--line);border-radius:12px;overflow:hidden;cursor:pointer;
 box-shadow:0 3px 6px rgba(0,0,0,.12);transition:transform .12s}
.card:hover{transform:translateY(-2px)}
.card canvas{width:100%;aspect-ratio:5/3;display:block;background:#ddd;image-rendering:auto}
.meta{padding:8px 10px}
.meta b{display:block;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.meta span{color:var(--text2);font-size:13px}
.stars{float:right;color:#e3a008;font-weight:600}
button{font:inherit}
`;

export const GALLERY_HTML = `<!DOCTYPE html>
<html lang="es"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Sketch Plaza · Layer Sketch 3D</title>
<!--META-->
<style>${COMMON_CSS}
.chal{margin:14px 20px 0;padding:10px 16px;border-radius:12px;background:linear-gradient(#8fd6fa,#2b9ee0);color:#fff;
 border:1px solid #1a7fbe;box-shadow:0 2px 4px rgba(0,0,0,.15);display:none}
.chal b{font-size:17px}
.remix{display:block;color:var(--blue);font-size:12px}
.more{display:block;margin:0 auto 30px;}
#view{position:fixed;inset:0;background:rgba(16,20,32,.6);display:none;align-items:center;justify-content:center;padding:16px}
#view.on{display:flex}
.win{background:#f4f5f7;border:1px solid var(--line);border-radius:14px;max-width:860px;width:100%;overflow:hidden;
 box-shadow:0 10px 30px rgba(0,0,0,.35)}
.win .head{background:linear-gradient(#b8e4fb,#7cc6f2);padding:10px 14px;display:flex;justify-content:space-between;align-items:center}
.win canvas{width:100%;display:block;aspect-ratio:5/3;background:#fff}
.win .bar{display:flex;gap:8px;padding:10px 14px;align-items:center;flex-wrap:wrap}
.empty{text-align:center;color:var(--text2);padding:60px 20px;grid-column:1/-1}
.hint{color:var(--text2);font-size:13px;margin-left:auto}
</style></head><body>
<header><h1>Sketch Plaza</h1><small>La comunidad de Layer Sketch 3D · dibujos en 3D hechos en Nintendo 3DS</small></header>
<div class="tabs">
 <button class="tab on" data-s="new">Recientes</button>
 <button class="tab" data-s="top">Más votados</button>
 <button class="tab" data-s="challenge">Reto semanal</button>
</div>
<div class="chal" id="chal"></div>
<div class="grid" id="grid"></div>
<button class="tab more" id="more" style="display:none">Ver más</button>
<div id="view"><div class="win">
 <div class="head"><b id="vtitle"></b><button class="tab" id="close">Cerrar</button></div>
 <canvas id="big" width="400" height="240"></canvas>
 <div class="bar">
  <button class="tab on" data-m="wiggle">Balanceo 3D</button>
  <button class="tab" data-m="anaglyph">Anaglifo (gafas rojo/azul)</button>
  <button class="tab" data-m="flat">Plano</button>
  <button class="tab" id="share">Compartir enlace</button>
  <span class="hint" id="vinfo"></span>
 </div>
</div></div>
<script>
const PAPERS=[[255,255,255],[246,238,220],[191,227,245],[138,143,156],[26,29,43],[0,0,0]];
window.OPEN_ID=null;
let sort="new",page=0,anim=null,mode="wiggle",layersCv=[],paperRGB=[255,255,255],cur=null,chTitle="";
async function inflate(buf){const s=new Blob([buf]).stream().pipeThrough(new DecompressionStream("deflate"));return new Uint8Array(await new Response(s).arrayBuffer());}
function fmtDate(ms){return new Date(ms).toLocaleDateString("es",{day:"numeric",month:"short",year:"numeric"});}
function esc(s){return s.replace(/[&<>"]/g,c=>({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;"}[c]));}
async function load(reset){
 if(reset){page=0;document.getElementById("grid").innerHTML="";}
 const r=await fetch("/api/list?fmt=json&sort="+sort+"&page="+page).then(r=>r.json());
 const g=document.getElementById("grid");
 document.getElementById("chal").style.display=sort==="challenge"&&chTitle?"block":"none";
 if(reset&&!r.items.length)g.innerHTML='<div class="empty">'+(sort==="challenge"?"Aún nadie ha dibujado el reto de esta semana. ¡Sé el primero desde tu 3DS!":"Todavía no hay dibujos. ¡Publica el primero desde tu 3DS!")+'</div>';
 for(const d of r.items){
  const c=document.createElement("div");c.className="card";
  c.innerHTML='<canvas width="100" height="60"></canvas><div class="meta"><span class="stars">★ '+d.stars+'</span><b>'+esc(d.title)+'</b><span>'+esc(d.author)+' · '+fmtDate(d.created)+'</span>'+(d.remix_author?'<span class="remix">remix de '+esc(d.remix_author)+'</span>':'')+'</div>';
  c.onclick=()=>openView(d);g.appendChild(c);
  fetch("/api/d/"+d.id+"/thumb").then(r=>r.arrayBuffer()).then(inflate).then(px=>{
   c.querySelector("canvas").getContext("2d").putImageData(new ImageData(new Uint8ClampedArray(px.buffer),100,60),0,0);});
 }
 document.getElementById("more").style.display=r.more?"block":"none";
}
async function openView(d){
 document.getElementById("vtitle").textContent=d.title;
 cur=d;
 document.getElementById("vinfo").textContent=d.author+(d.remix_author?" (remix de "+d.remix_author+")":"")+" · ★ "+d.stars+" · "+d.layers+" capas";
 document.getElementById("share").textContent="Compartir enlace";
 document.getElementById("view").classList.add("on");
 if(location.pathname!=="/d/"+d.id)history.replaceState(null,"","/d/"+d.id);
 const raw=await fetch("/api/d/"+d.id+"/data").then(r=>r.arrayBuffer()).then(inflate);
 const n=raw[4];paperRGB=PAPERS[raw[5]]||PAPERS[0];layersCv=[];
 let o=8;
 for(let i=0;i<n;i++){
  const depth=(raw[o]<<24)>>24,vis=raw[o+1];o+=4;
  const px=new Uint8ClampedArray(400*240*4);
  // el formato guarda cada píxel como u32 0xRRGGBBAA en little-endian: bytes A,B,G,R
  for(let k=0;k<400*240;k++){const b=o+k*4;px[k*4]=raw[b+3];px[k*4+1]=raw[b+2];px[k*4+2]=raw[b+1];px[k*4+3]=raw[b];}
  o+=400*240*4;
  if(!vis)continue;
  const cv=new OffscreenCanvas(400,240);cv.getContext("2d").putImageData(new ImageData(px,400,240),0,0);
  layersCv.push({cv,depth});
 }
 layersCv.sort((a,b)=>a.depth-b.depth);
 cancelAnimationFrame(anim);tick();
}
function compose(ctx,shift){
 ctx.fillStyle="rgb("+paperRGB.join(",")+")";ctx.fillRect(0,0,400,240);
 for(const l of layersCv)ctx.drawImage(l.cv,l.depth*shift,0);
}
const L=new OffscreenCanvas(400,240),R=new OffscreenCanvas(400,240);
function tick(){
 const big=document.getElementById("big").getContext("2d");
 const t=performance.now()/1000;
 if(mode==="wiggle")compose(big,Math.sin(t*2.2)*1.6);
 else if(mode==="flat")compose(big,0);
 else{
  const lc=L.getContext("2d"),rc=R.getContext("2d");compose(lc,1.8);compose(rc,-1.8);
  const a=lc.getImageData(0,0,400,240),b=rc.getImageData(0,0,400,240);
  for(let i=0;i<a.data.length;i+=4){a.data[i+1]=b.data[i+1];a.data[i+2]=b.data[i+2];}
  big.putImageData(a,0,0);
 }
 anim=requestAnimationFrame(tick);
}
document.querySelectorAll("[data-s]").forEach(b=>b.onclick=()=>{
 document.querySelectorAll("[data-s]").forEach(x=>x.classList.toggle("on",x===b));sort=b.dataset.s;load(true);});
document.querySelectorAll("[data-m]").forEach(b=>b.onclick=()=>{
 document.querySelectorAll("[data-m]").forEach(x=>x.classList.toggle("on",x===b));mode=b.dataset.m;});
document.getElementById("more").onclick=()=>{page++;load(false);};
document.getElementById("close").onclick=()=>{document.getElementById("view").classList.remove("on");cancelAnimationFrame(anim);history.replaceState(null,"","/");};
document.getElementById("share").onclick=async()=>{
 if(!cur)return;const url=location.origin+"/d/"+cur.id,b=document.getElementById("share");
 if(navigator.share){try{await navigator.share({title:cur.title+" · Sketch Plaza",url});return;}catch(e){if(e.name==="AbortError")return;}}
 try{await navigator.clipboard.writeText(url);b.textContent="¡Enlace copiado!";}catch{prompt("Copia el enlace:",url);}
};
fetch("/api/challenge?fmt=json&lang="+((navigator.language||"es").slice(0,2))).then(r=>r.json()).then(c=>{
 chTitle=c.title;const days=Math.max(1,Math.ceil((c.ends-Date.now())/864e5));
 document.getElementById("chal").innerHTML="★ Reto de la semana: <b>"+esc(c.title)+"</b> · quedan "+days+" día"+(days>1?"s":"")+". Publica desde tu 3DS y elige «Al reto».";
 if(sort==="challenge")document.getElementById("chal").style.display="block";
}).catch(()=>{});
load(true);
if(window.OPEN_ID)fetch("/api/d/"+window.OPEN_ID+"/info").then(r=>r.ok?r.json():null).then(d=>{if(d)openView(d);});
</script></body></html>`;

export const ADMIN_HTML = `<!DOCTYPE html>
<html lang="es"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="robots" content="noindex"><title>Sketch Plaza · Moderación</title>
<style>${COMMON_CSS}
.x{background:linear-gradient(#ffb4b0,#ec6b66)!important;color:#fff!important;border-color:#c0504b!important}
.ok{background:linear-gradient(#bff0c2,#4caf50)!important;color:#fff!important;border-color:#2e7d32!important}
#login{margin:40px auto;max-width:360px;background:#fff;padding:20px;border-radius:12px;border:1px solid var(--line)}
input{width:100%;padding:8px;font:inherit;margin:8px 0;border:1px solid var(--line);border-radius:8px}
.top{display:flex;flex-wrap:wrap;gap:10px;align-items:center;margin:16px 20px 0}
.top .tabs{margin:0}
.top input{width:240px;margin:0}
.badge{display:inline-block;min-width:20px;padding:1px 7px;border-radius:10px;background:#ec6b66;color:#fff;font-size:12px;font-weight:700;margin-left:6px}
.stats{margin:10px 20px 0;color:var(--text2);font-size:14px}
.pending{margin:12px 20px 0;padding:10px 16px;border-radius:12px;background:linear-gradient(#ffe0de,#ffc9c5);border:1px solid #e88;display:none}
.card .meta .tags{margin-top:4px}
.tag{display:inline-block;font-size:11px;padding:1px 7px;border-radius:8px;margin:2px 4px 0 0;background:#e4f3fc;color:#1a7fbe;border:1px solid #b6dcf2}
.tag.r{background:#ffe9e7;color:#c0504b;border-color:#f2b9b5}
.tag.h{background:#eee;color:#666;border-color:#ccc}
.card.hid canvas{opacity:.45}
.acts{display:flex;flex-wrap:wrap;gap:6px;padding:0 10px 10px}
.acts .tab{padding:5px 10px;font-size:13px}
.more{display:block;margin:0 auto 30px}
#view{position:fixed;inset:0;background:rgba(16,20,32,.6);display:none;align-items:center;justify-content:center;padding:16px;z-index:5}
#view.on{display:flex}
.win{background:#f4f5f7;border:1px solid var(--line);border-radius:14px;max-width:900px;width:100%;overflow:hidden;box-shadow:0 10px 30px rgba(0,0,0,.35)}
.win .head{background:linear-gradient(#b8e4fb,#7cc6f2);padding:10px 14px;display:flex;justify-content:space-between;align-items:center;gap:10px}
.win canvas{width:100%;display:block;aspect-ratio:5/3;background:#fff;max-height:calc(100vh - 190px);object-fit:contain}
.win{max-height:calc(100vh - 32px);overflow:auto}
.win .bar{display:flex;gap:8px;padding:10px 14px;align-items:center;flex-wrap:wrap}
.win .info{padding:0 14px 12px;color:var(--text2);font-size:14px}
.empty{text-align:center;color:var(--text2);padding:60px 20px;grid-column:1/-1}
</style></head><body>
<header><h1>Moderación</h1><small>Sketch Plaza</small></header>
<div id="login"><b>Clave de administrador</b><input id="key" type="password" autocomplete="off"><button class="tab on" id="go">Entrar</button></div>
<div id="app" style="display:none">
 <div class="pending" id="pending"></div>
 <div class="top">
  <div class="tabs">
   <button class="tab on" data-f="reported">Reportados<span class="badge" id="nrep" style="display:none"></span></button>
   <button class="tab" data-f="hidden">Ocultos</button>
   <button class="tab" data-f="all">Todos</button>
   <button class="tab" data-f="banned">Consolas bloqueadas</button>
  </div>
  <input id="q" placeholder="Buscar: #número, título o autor">
 </div>
 <div class="stats" id="stats"></div>
 <div class="grid" id="grid"></div>
 <button class="tab more" id="more" style="display:none">Ver más</button>
</div>
<div id="view"><div class="win">
 <div class="head"><b id="vtitle"></b><button class="tab" id="close">Cerrar</button></div>
 <canvas id="big" width="400" height="240"></canvas>
 <div class="bar">
  <button class="tab on" data-m="wiggle">Balanceo 3D</button>
  <button class="tab" data-m="anaglyph">Anaglifo</button>
  <button class="tab" data-m="flat">Plano</button>
  <button class="tab" data-m="layers">Capa por capa</button>
  <span style="flex:1"></span><span id="vacts"></span>
 </div>
 <div class="info" id="vinfo"></div>
</div></div>
<script>
const PAPERS=[[255,255,255],[246,238,220],[191,227,245],[138,143,156],[26,29,43],[0,0,0]];
let key=sessionStorage.getItem("k")||"",filter="reported",page=0,q="",mode="wiggle",anim=null,layersCv=[],paperRGB=PAPERS[0],cur=null,lastPending=-1;
async function inflate(buf){const s=new Blob([buf]).stream().pipeThrough(new DecompressionStream("deflate"));return new Uint8Array(await new Response(s).arrayBuffer());}
function esc(s){return String(s).replace(/[&<>"]/g,c=>({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;"}[c]));}
function fmt(ms){return new Date(ms).toLocaleString("es",{day:"numeric",month:"short",hour:"2-digit",minute:"2-digit"});}
async function api(path,body){
 const r=await fetch("/api/admin/"+path,body?{method:"POST",headers:{"x-admin-key":key,"content-type":"application/json"},body:JSON.stringify(body)}:{headers:{"x-admin-key":key}});
 if(r.status===401){sessionStorage.removeItem("k");alert("Clave incorrecta");location.reload();}
 return r.json();
}
function tags(d,ch){
 let t="";
 if(d.reports)t+='<span class="tag r">⚑ '+d.reports+' reporte'+(d.reports>1?"s":"")+'</span>';
 if(d.hidden)t+='<span class="tag h">oculto</span>';
 if(d.banned)t+='<span class="tag r">consola bloqueada</span>';
 if(d.challenge)t+='<span class="tag">★ reto'+(ch&&d.challenge===ch.key?" de esta semana":"")+'</span>';
 if(d.remix_author)t+='<span class="tag">remix de '+esc(d.remix_author)+' (#'+d.remix_of+')</span>';
 return t;
}
// Botones de acción de un dibujo (en la tarjeta y en la vista grande)
function actions(box,d,after){
 const b=(label,fn,cls)=>{const x=document.createElement("button");x.className="tab "+(cls||"");x.textContent=label;
  x.onclick=async e=>{e.stopPropagation();if(await fn()===false)return;after&&after();load(true);};box.appendChild(x);};
 if(d.reports&&!d.hidden)b("Está bien",()=>api("dismiss",{id:d.id}),"ok");
 if(d.hidden)b("Restaurar",()=>api("unhide",{id:d.id}),"ok");else b("Ocultar",()=>api("hide",{id:d.id}));
 b("Borrar",()=>confirm("¿Borrar «"+d.title+"» para siempre?")?api("delete",{id:d.id}):false,"x");
 if(d.banned)b("Desbloquear consola",()=>api("unban",{user_id:d.user_id}));
 else b("Bloquear consola",()=>confirm("Se ocultarán todos los dibujos de "+d.author+" y no podrá publicar. ¿Seguro?")?api("ban",{user_id:d.user_id}):false,"x");
}
async function load(reset){
 if(reset){page=0;}
 const r=await api("list?filter="+filter+"&page="+page+"&q="+encodeURIComponent(q));
 const s=r.stats;
 document.getElementById("stats").textContent="Dibujos: "+(s.total||0)+" · ocultos: "+(s.hidden||0)+" · consolas: "+(s.users||0)+" (bloqueadas: "+(s.banned||0)+") · reto de esta semana: "+r.challenge.title;
 const n=s.pending||0,nb=document.getElementById("nrep");
 nb.style.display=n?"inline-block":"none";nb.textContent=n;
 document.title=(n?"("+n+") ":"")+"Sketch Plaza · Moderación";
 const pd=document.getElementById("pending");
 pd.style.display=n?"block":"none";
 pd.innerHTML="⚑ <b>"+n+" dibujo"+(n>1?"s":"")+" con reportes por revisar.</b> Ábrelos en «Reportados»: «Está bien» los deja visibles, «Ocultar» o «Borrar» los quita.";
 const g=document.getElementById("grid");
 if(reset||page===0)g.innerHTML="";
 if(!r.items.length&&page===0)g.innerHTML='<div class="empty">'+(filter==="reported"?"No hay nada por revisar. 👍":"No hay dibujos aquí.")+'</div>';
 for(const d of r.items){
  const c=document.createElement("div");c.className="card"+(d.hidden?" hid":"");
  c.innerHTML='<canvas width="100" height="60"></canvas><div class="meta"><span class="stars">★ '+d.stars+'</span><b>'+esc(d.title)+'</b><span>'+esc(d.author)+' · #'+d.id+' · '+fmt(d.created)+'</span><div class="tags">'+tags(d,r.challenge)+'</div></div><div class="acts"></div>';
  c.onclick=()=>openView(d,r.challenge);
  actions(c.querySelector(".acts"),d);
  g.appendChild(c);
  fetch("/api/d/"+d.id+"/thumb").then(r=>r.arrayBuffer()).then(inflate).then(px=>{
   c.querySelector("canvas").getContext("2d").putImageData(new ImageData(new Uint8ClampedArray(px.buffer),100,60),0,0);});
 }
 document.getElementById("more").style.display=r.more?"block":"none";
}
async function openView(d,ch){
 cur=d;
 document.getElementById("vtitle").textContent=d.title+"  ·  #"+d.id;
 document.getElementById("vinfo").innerHTML=esc(d.author)+" · "+fmt(d.created)+" · ★ "+d.stars+" · "+d.layers+" capas "+tags(d,ch);
 const va=document.getElementById("vacts");va.innerHTML="";
 actions(va,d,()=>closeView());
 document.getElementById("view").classList.add("on");
 layersCv=[];
 const raw=await fetch("/api/d/"+d.id+"/data").then(r=>r.arrayBuffer()).then(inflate);
 const n=raw[4];paperRGB=PAPERS[raw[5]]||PAPERS[0];
 let o=8;
 for(let i=0;i<n;i++){
  const depth=(raw[o]<<24)>>24,vis=raw[o+1];o+=4;
  const px=new Uint8ClampedArray(400*240*4);
  for(let k=0;k<400*240;k++){const b=o+k*4;px[k*4]=raw[b+3];px[k*4+1]=raw[b+2];px[k*4+2]=raw[b+1];px[k*4+3]=raw[b];}
  o+=400*240*4;
  const cv=new OffscreenCanvas(400,240);cv.getContext("2d").putImageData(new ImageData(px,400,240),0,0);
  layersCv.push({cv,depth,vis});   // también las capas ocultas por su autor: el moderador lo ve todo
 }
 layersCv.sort((a,b)=>a.depth-b.depth);
 cancelAnimationFrame(anim);tick();
}
function compose(ctx,shift,only){
 ctx.fillStyle="rgb("+paperRGB.join(",")+")";ctx.fillRect(0,0,400,240);
 layersCv.forEach((l,i)=>{if(only===undefined?l.vis:only===i)ctx.drawImage(l.cv,l.depth*shift,0);});
}
const L=new OffscreenCanvas(400,240),R=new OffscreenCanvas(400,240);
function tick(){
 const big=document.getElementById("big").getContext("2d"),t=performance.now()/1000;
 if(mode==="wiggle")compose(big,Math.sin(t*2.2)*1.6);
 else if(mode==="flat")compose(big,0);
 else if(mode==="layers"){
  const i=Math.floor(t/1.5)%Math.max(1,layersCv.length);compose(big,0,i);
  big.fillStyle="rgba(0,0,0,.6)";big.fillRect(0,0,150,20);big.fillStyle="#fff";big.font="13px system-ui";
  if(layersCv[i])big.fillText("Capa "+(i+1)+"/"+layersCv.length+" · prof. "+layersCv[i].depth+(layersCv[i].vis?"":" · oculta"),6,14);
 } else {
  const lc=L.getContext("2d"),rc=R.getContext("2d");compose(lc,1.8);compose(rc,-1.8);
  const a=lc.getImageData(0,0,400,240),b=rc.getImageData(0,0,400,240);
  for(let i=0;i<a.data.length;i+=4){a.data[i+1]=b.data[i+1];a.data[i+2]=b.data[i+2];}
  big.putImageData(a,0,0);
 }
 anim=requestAnimationFrame(tick);
}
function closeView(){document.getElementById("view").classList.remove("on");cancelAnimationFrame(anim);}
function start(){document.getElementById("login").style.display="none";document.getElementById("app").style.display="block";load(true);
 setInterval(()=>{if(!document.getElementById("view").classList.contains("on"))load(true);},60000);}
document.getElementById("go").onclick=()=>{key=document.getElementById("key").value.trim();sessionStorage.setItem("k",key);start();};
document.getElementById("key").onkeydown=e=>{if(e.key==="Enter")document.getElementById("go").click();};
document.querySelectorAll("[data-f]").forEach(b=>b.onclick=()=>{document.querySelectorAll("[data-f]").forEach(x=>x.classList.toggle("on",x===b));filter=b.dataset.f;load(true);});
document.querySelectorAll("[data-m]").forEach(b=>b.onclick=()=>{document.querySelectorAll("[data-m]").forEach(x=>x.classList.toggle("on",x===b));mode=b.dataset.m;});
let qt;document.getElementById("q").oninput=e=>{clearTimeout(qt);qt=setTimeout(()=>{q=e.target.value;load(true);},350);};
document.getElementById("more").onclick=()=>{page++;load(false);};
document.getElementById("close").onclick=closeView;
document.getElementById("view").onclick=e=>{if(e.target.id==="view")closeView();};
if(key)start();
</script></body></html>`;
