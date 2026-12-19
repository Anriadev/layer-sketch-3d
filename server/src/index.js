// Servidor de Sketch Plaza, la comunidad de Layer Sketch 3D (Cloudflare Worker + D1).
//
// API para la 3DS (respuestas en texto separado por tabuladores, fácil de leer en C):
//   GET  /api/list?sort=new|top|mine&page=N          cabecera opcional X-Token
//   GET  /api/d/:id/thumb                            miniatura (zlib)
//   GET  /api/d/:id/data                             dibujo completo (zlib)
//   POST /api/upload                                 X-Token, X-Name, X-Title, [X-Challenge, X-Remix]; cuerpo "D3DU" o "D3DV"
//   GET  /api/challenge?lang=es                      reto de la semana: "OK\tclave\ttema\tfin"
//   GET  /api/d/:id/info                             datos de un dibujo (JSON)
//   GET  /api/d/:id/preview.png                      imagen para los enlaces compartidos
//   GET  /d/:id                                      página para compartir (con vista previa)
//   POST /api/d/:id/star                             alterna la estrella
//   POST /api/d/:id/report                           reporta (3 reportes = oculto)
//   POST /api/d/:id/delete                           borra un dibujo propio
// Errores: "ER\t<código>\t<mensaje>"; la consola traduce el código a su idioma.
// Web: "/" galería, "/admin" moderación (X-Admin-Key = secreto ADMIN_KEY).

import { GALLERY_HTML, ADMIN_HTML } from "./web.js";
import { currentChallenge } from "./challenges.js";

const CW = 400, CH = 240;
const LAYER_BYTES = CW * CH * 4;
const THUMB_W = 100, THUMB_H = 60;
const PAGE_3DS = 6;
const PAGE_WEB = 24;
const MAX_UPLOAD = 1_900_000;
const UPLOADS_PER_DAY = 15;
const REPORTS_TO_HIDE = 3;

export default {
  async fetch(req, env) {
    try {
      return await route(req, env);
    } catch (e) {
      console.error(e);
      return txt("ER\terror\terror del servidor", 500);
    }
  },
};

async function route(req, env) {
  const url = new URL(req.url);
  const p = url.pathname;
  const m = req.method;

  if (m === "GET" && (p === "/" || p === "/index.html")) return html(GALLERY_HTML);
  if (m === "GET" && p === "/admin") return html(ADMIN_HTML);

  if (m === "GET" && p === "/api/list") return list(req, env, url);
  if (m === "GET" && p === "/api/challenge") {
    const c = currentChallenge(url.searchParams.get("lang") || "en");
    return url.searchParams.get("fmt") === "json" ? json(c) : txt(`OK\t${c.key}\t${field(c.title)}\t${c.ends}\n`);
  }
  const share = p.match(/^\/d\/(\d+)$/);
  if (m === "GET" && share) return sharePage(env, url, Number(share[1]));
  if (m === "POST" && p === "/api/upload") return upload(req, env);

  const d = p.match(/^\/api\/d\/(\d+)\/(thumb|data|star|report|delete|info|preview\.png)$/);
  if (d) {
    const id = Number(d[1]);
    if (m === "GET" && d[2] === "thumb") return blob(env, id, "thumb");
    if (m === "GET" && d[2] === "data") return blob(env, id, "data");
    if (m === "GET" && d[2] === "info") return info(env, id);
    if (m === "GET" && d[2] === "preview.png") return preview(env, id);
    if (m === "POST" && d[2] === "star") return star(req, env, id);
    if (m === "POST" && d[2] === "report") return report(req, env, id);
    if (m === "POST" && d[2] === "delete") return del(req, env, id);
  }

  if (p.startsWith("/api/admin/")) return admin(req, env, url);
  return txt("ER\tnotfound\tno encontrado", 404);
}

// ------------------------------------------------------------ utilidades
const txt = (s, status = 200) =>
  new Response(s, { status, headers: { "content-type": "text/plain; charset=utf-8", "cache-control": "no-store" } });
const json = (o, status = 200) =>
  new Response(JSON.stringify(o), { status, headers: { "content-type": "application/json", "cache-control": "no-store" } });
const html = (s) =>
  new Response(s, { headers: { "content-type": "text/html; charset=utf-8", "cache-control": "public, max-age=300" } });

async function sha256hex(s) {
  const h = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(s));
  return [...new Uint8Array(h)].map((b) => b.toString(16).padStart(2, "0")).join("");
}

// Usuario a partir del token secreto de la consola (32 caracteres hex)
async function userFrom(req) {
  const t = req.headers.get("x-token") || "";
  if (!/^[0-9a-f]{32}$/.test(t)) return null;
  return sha256hex("d3d:" + t);
}

function cleanText(s, max) {
  let out = "";
  for (const ch of (s || "").normalize("NFC")) {
    const c = ch.codePointAt(0);
    if (c < 32 || c === 127 || (c >= 0x80 && c < 0xa0) || c > 0xffff) continue;
    out += ch;
  }
  out = out.replace(/\s+/g, " ").trim();
  return [...out].slice(0, max).join("");
}

function header(req, name, max) {
  const raw = req.headers.get(name) || "";
  let v = raw;
  try { v = decodeURIComponent(raw); } catch {}
  return cleanText(v, max);
}

const field = (s) => String(s).replace(/[\t\r\n]/g, " ");

async function inflate(bytes, limit) {
  const stream = new Blob([bytes]).stream().pipeThrough(new DecompressionStream("deflate"));
  const reader = stream.getReader();
  const chunks = [];
  let total = 0;
  for (;;) {
    const { done, value } = await reader.read();
    if (done) break;
    total += value.length;
    if (total > limit) throw new Error("demasiado grande");
    chunks.push(value);
  }
  const out = new Uint8Array(total);
  let o = 0;
  for (const c of chunks) { out.set(c, o); o += c.length; }
  return out;
}

async function inflateHead(bytes, need) {
  const reader = new Blob([bytes]).stream().pipeThrough(new DecompressionStream("deflate")).getReader();
  const out = new Uint8Array(need);
  let o = 0;
  while (o < need) {
    const { done, value } = await reader.read();
    if (done) break;
    const k = Math.min(need - o, value.length);
    out.set(value.subarray(0, k), o);
    o += k;
  }
  reader.cancel().catch(() => {});
  if (o < need) throw new Error("corto");
  return out;
}

const asBytes = (v) => (v instanceof ArrayBuffer ? new Uint8Array(v) : Array.isArray(v) ? Uint8Array.from(v) : v);

// ------------------------------------------------------------ listado
async function list(req, env, url) {
  const sort = url.searchParams.get("sort") || "new";
  const page = Math.max(0, Math.min(500, Number(url.searchParams.get("page")) || 0));
  const web = url.searchParams.get("fmt") === "json";
  const size = web ? PAGE_WEB : PAGE_3DS;
  const me = await userFrom(req);

  let where = "hidden = 0", order = "created DESC";
  const params = [];
  if (sort === "top") order = "stars DESC, created DESC";
  if (sort === "challenge") {
    where = "hidden = 0 AND challenge = ?";
    order = "stars DESC, created DESC";
    params.push(currentChallenge().key);
  }
  if (sort === "mine") {
    if (!me) return web ? json({ items: [], more: false }) : txt("OK\t0\n");
    where = "user_id = ?";
    params.push(me);
  }
  const rows = (await env.DB.prepare(
    `SELECT id, author, title, created, stars, layers, hidden, remix_of, remix_author, challenge FROM drawings WHERE ${where} ORDER BY ${order} LIMIT ? OFFSET ?`
  ).bind(...params, size + 1, page * size).all()).results;
  const more = rows.length > size;
  const items = rows.slice(0, size);

  let mine = new Set();
  if (me && items.length) {
    const ids = items.map((r) => r.id);
    const st = await env.DB.prepare(
      `SELECT drawing_id FROM stars WHERE user_id = ? AND drawing_id IN (${ids.map(() => "?").join(",")})`
    ).bind(me, ...ids).all();
    mine = new Set(st.results.map((r) => r.drawing_id));
  }

  if (web) return json({ items: items.map((r) => ({ ...r, starred: mine.has(r.id) })), more });
  // Formato 3DS: "OK\t<hay más>" y una línea por dibujo
  let out = `OK\t${more ? 1 : 0}\n`;
  for (const r of items)
    out += `${r.id}\t${r.stars}\t${mine.has(r.id) ? 1 : 0}\t${r.created}\t${r.hidden}\t${field(r.author)}\t${field(r.title)}\t${field(r.remix_author || "")}\n`;
  return txt(out);
}

async function blob(env, id, col) {
  const row = await env.DB.prepare(`SELECT ${col} AS b, hidden FROM drawings WHERE id = ?`).bind(id).first();
  if (!row) return txt("ER\tnotfound\tno existe", 404);
  return new Response(asBytes(row.b), {
    headers: { "content-type": "application/octet-stream", "cache-control": "public, max-age=86400" },
  });
}

// ------------------------------------------------------------ subir
async function upload(req, env) {
  const me = await userFrom(req);
  if (!me) return txt("ER\tnoid\tconsola no identificada", 401);
  const name = header(req, "x-name", 20) || "Anónimo";
  const title = header(req, "x-title", 40) || "Sin título";

  const now = Date.now();
  const user = await env.DB.prepare("SELECT banned FROM users WHERE id = ?").bind(me).first();
  if (user?.banned) return txt("ER\tbanned\testa consola no puede publicar", 403);
  const recent = await env.DB.prepare("SELECT COUNT(*) AS n FROM drawings WHERE user_id = ? AND created > ?")
    .bind(me, now - 86_400_000).first();
  if (recent.n >= UPLOADS_PER_DAY) return txt("ER\tlimit\tlímite de publicaciones por hoy", 429);

  const len = Number(req.headers.get("content-length") || 0);
  if (len > MAX_UPLOAD) return txt("ER\ttoobig\tdibujo demasiado grande", 413);
  const body = new Uint8Array(await req.arrayBuffer());
  if (body.length > MAX_UPLOAD || body.length < 12) return txt("ER\tinvalid\tdatos no válidos", 400);
  // "D3DU": u32 lenMiniatura, miniatura, dibujo
  // "D3DV": u32 lenMiniatura, miniatura, u32 lenPng, png (vista previa), dibujo
  const magic = String.fromCharCode(...body.slice(0, 4));
  if (magic !== "D3DU" && magic !== "D3DV") return txt("ER\tinvalid\tformato no válido", 400);
  const dv = new DataView(body.buffer, body.byteOffset);
  const tlen = dv.getUint32(4, true);
  if (tlen > 200_000 || 8 + tlen >= body.length) return txt("ER\tinvalid\tformato no válido", 400);
  const thumbZ = body.slice(8, 8 + tlen);
  let pos = 8 + tlen, png = null;
  if (magic === "D3DV") {
    if (pos + 4 > body.length) return txt("ER\tinvalid\tformato no válido", 400);
    const plen = dv.getUint32(pos, true);
    pos += 4;
    if (plen > 700_000 || pos + plen >= body.length) return txt("ER\tinvalid\tformato no válido", 400);
    if (plen) {
      png = body.slice(pos, pos + plen);
      const sig = [137, 80, 78, 71, 13, 10, 26, 10];
      if (!sig.every((b, i) => png[i] === b)) png = null;     // no es PNG: se ignora
    }
    pos += plen;
  }
  const dataZ = body.slice(pos);

  // Validar que el contenido es realmente un dibujo
  // (El plan gratuito da poco tiempo de CPU: del dibujo solo se descomprime la cabecera)
  let thumb, head;
  try {
    thumb = await inflate(thumbZ, THUMB_W * THUMB_H * 4);
    head = await inflateHead(dataZ, 8);
  } catch {
    return txt("ER\tinvalid\tdatos dañados", 400);
  }
  if (thumb.length !== THUMB_W * THUMB_H * 4) return txt("ER\tinvalid\tminiatura no válida", 400);
  const n = head[4];
  if (String.fromCharCode(...head.slice(0, 4)) !== "D3D1" || n < 1 || n > 6)
    return txt("ER\tinvalid\tdibujo no válido", 400);

  // Reto: solo vale el de esta semana. Remix: el autor original sale de la base de datos.
  const ch = (req.headers.get("x-challenge") || "") === currentChallenge().key ? currentChallenge().key : null;
  const remixId = Number(req.headers.get("x-remix")) || 0;
  let remixAuthor = null;
  if (remixId > 0) {
    const o = await env.DB.prepare("SELECT author FROM drawings WHERE id = ?").bind(remixId).first();
    if (o) remixAuthor = o.author;
  }

  await env.DB.prepare(
    "INSERT INTO users (id, name, created) VALUES (?, ?, ?) ON CONFLICT(id) DO UPDATE SET name = excluded.name"
  ).bind(me, name, now).run();
  const res = await env.DB.prepare(
    `INSERT INTO drawings (user_id, author, title, created, layers, thumb, data, preview, challenge, remix_of, remix_author)
     VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)`
  ).bind(me, name, title, now, n, thumbZ, dataZ, png, ch, remixAuthor ? remixId : null, remixAuthor).run();
  return txt(`OK\t${res.meta.last_row_id}\n`);
}

// ------------------------------------------------------------ compartir
async function info(env, id) {
  const r = await env.DB.prepare(
    "SELECT id, author, title, created, stars, layers, hidden, remix_of, remix_author, challenge FROM drawings WHERE id = ?"
  ).bind(id).first();
  if (!r || r.hidden) return json({ error: "no existe" }, 404);
  return json(r);
}

const CRC_TABLE = (() => {
  const t = new Uint32Array(256);
  for (let n = 0; n < 256; n++) {
    let c = n;
    for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
    t[n] = c >>> 0;
  }
  return t;
})();
function crc32(bytes) {
  let c = 0xffffffff;
  for (const b of bytes) c = CRC_TABLE[(c ^ b) & 0xff] ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
}
function pngChunk(type, data) {
  const out = new Uint8Array(12 + data.length);
  const dv = new DataView(out.buffer);
  dv.setUint32(0, data.length);
  for (let i = 0; i < 4; i++) out[4 + i] = type.charCodeAt(i);
  out.set(data, 8);
  dv.setUint32(8 + data.length, crc32(out.subarray(4, 8 + data.length)));
  return out;
}
async function deflate(bytes) {
  const s = new Blob([bytes]).stream().pipeThrough(new CompressionStream("deflate"));
  return new Uint8Array(await new Response(s).arrayBuffer());
}
// Imagen RGBA -> PNG (para los dibujos antiguos sin vista previa: la miniatura x2)
async function rgbaToPng(px, w, h, k) {
  const W = w * k, H = h * k;
  const raw = new Uint8Array(H * (W * 4 + 1));
  for (let y = 0; y < H; y++) {
    const row = y * (W * 4 + 1);
    for (let x = 0; x < W; x++) {
      const s = (((y / k) | 0) * w + ((x / k) | 0)) * 4;
      raw.set(px.subarray(s, s + 4), row + 1 + x * 4);
    }
  }
  const ihdr = new Uint8Array(13);
  const dv = new DataView(ihdr.buffer);
  dv.setUint32(0, W); dv.setUint32(4, H);
  ihdr.set([8, 6, 0, 0, 0], 8);
  const parts = [new Uint8Array([137, 80, 78, 71, 13, 10, 26, 10]), pngChunk("IHDR", ihdr),
    pngChunk("IDAT", await deflate(raw)), pngChunk("IEND", new Uint8Array(0))];
  const out = new Uint8Array(parts.reduce((a, p) => a + p.length, 0));
  let o = 0;
  for (const p of parts) { out.set(p, o); o += p.length; }
  return out;
}

async function preview(env, id) {
  const r = await env.DB.prepare("SELECT preview, thumb, hidden FROM drawings WHERE id = ?").bind(id).first();
  if (!r || r.hidden) return txt("ER\tnotfound\tno existe", 404);
  const png = r.preview ? asBytes(r.preview) : await rgbaToPng(await inflate(asBytes(r.thumb), THUMB_W * THUMB_H * 4), THUMB_W, THUMB_H, 2);
  return new Response(png, { headers: { "content-type": "image/png", "cache-control": "public, max-age=86400" } });
}

const escHtml = (s) => String(s).replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]));

// Página de un dibujo: la galería abierta en él, con etiquetas para la vista previa de los enlaces
async function sharePage(env, url, id) {
  const r = await env.DB.prepare("SELECT title, author, hidden, preview IS NOT NULL AS big FROM drawings WHERE id = ?").bind(id).first();
  if (!r || r.hidden) return Response.redirect(url.origin + "/", 302);
  const img = `${url.origin}/api/d/${id}/preview.png`;
  const t = escHtml(`${r.title} · ${r.author}`);
  const meta = `<meta property="og:type" content="website">
<meta property="og:site_name" content="Sketch Plaza">
<meta property="og:title" content="${t}">
<meta property="og:description" content="Dibujo en 3D hecho en Nintendo 3DS con Layer Sketch 3D">
<meta property="og:url" content="${url.origin}/d/${id}">
<meta property="og:image" content="${img}">
<meta property="og:image:width" content="${r.big ? 400 : 200}"><meta property="og:image:height" content="${r.big ? 240 : 120}">
<meta name="twitter:card" content="summary_large_image">`;
  return html(GALLERY_HTML.replace("<!--META-->", meta).replace("window.OPEN_ID=null", `window.OPEN_ID=${id}`));
}

// ------------------------------------------------------------ estrellas, reportes, borrar
async function star(req, env, id) {
  const me = await userFrom(req);
  if (!me) return txt("ER\tnoid\tconsola no identificada", 401);
  const d = await env.DB.prepare("SELECT user_id FROM drawings WHERE id = ? AND hidden = 0").bind(id).first();
  if (!d) return txt("ER\tnotfound\tno existe", 404);
  const had = await env.DB.prepare("SELECT 1 FROM stars WHERE drawing_id = ? AND user_id = ?").bind(id, me).first();
  if (had) {
    await env.DB.batch([
      env.DB.prepare("DELETE FROM stars WHERE drawing_id = ? AND user_id = ?").bind(id, me),
      env.DB.prepare("UPDATE drawings SET stars = MAX(stars - 1, 0) WHERE id = ?").bind(id),
    ]);
  } else {
    await env.DB.batch([
      env.DB.prepare("INSERT OR IGNORE INTO stars (drawing_id, user_id) VALUES (?, ?)").bind(id, me),
      env.DB.prepare("UPDATE drawings SET stars = stars + 1 WHERE id = ?").bind(id),
    ]);
  }
  const r = await env.DB.prepare("SELECT stars FROM drawings WHERE id = ?").bind(id).first();
  return txt(`OK\t${r.stars}\t${had ? 0 : 1}\n`);
}

async function report(req, env, id) {
  const me = await userFrom(req);
  if (!me) return txt("ER\tnoid\tconsola no identificada", 401);
  const ins = await env.DB.prepare("INSERT OR IGNORE INTO reports (drawing_id, user_id, created) VALUES (?, ?, ?)")
    .bind(id, me, Date.now()).run();
  if (ins.meta.changes) {
    await env.DB.prepare(
      `UPDATE drawings SET reports = reports + 1, hidden = CASE WHEN reports + 1 >= ${REPORTS_TO_HIDE} THEN 1 ELSE hidden END WHERE id = ?`
    ).bind(id).run();
  }
  return txt("OK\n");
}

async function del(req, env, id) {
  const me = await userFrom(req);
  if (!me) return txt("ER\tnoid\tconsola no identificada", 401);
  const res = await env.DB.prepare("DELETE FROM drawings WHERE id = ? AND user_id = ?").bind(id, me).run();
  if (!res.meta.changes) return txt("ER\tnotyours\tno es tuyo", 403);
  await env.DB.batch([
    env.DB.prepare("DELETE FROM stars WHERE drawing_id = ?").bind(id),
    env.DB.prepare("DELETE FROM reports WHERE drawing_id = ?").bind(id),
  ]);
  return txt("OK\n");
}

// ------------------------------------------------------------ administración
async function admin(req, env, url) {
  const key = req.headers.get("x-admin-key") || "";
  if (!env.ADMIN_KEY || key.length < 16 || key !== env.ADMIN_KEY) return json({ error: "clave incorrecta" }, 401);
  const p = url.pathname.replace("/api/admin/", "");

  if (req.method === "GET" && p === "list") {
    const f = url.searchParams.get("filter") || "reported";
    const where = f === "hidden" ? "d.hidden = 1" : f === "all" ? "1 = 1" : f === "banned" ? "u.banned = 1" : "d.reports > 0";
    const page = Math.max(0, Number(url.searchParams.get("page")) || 0);
    // búsqueda: "#12" o "12" = número de dibujo; si no, por título o autor
    const q = (url.searchParams.get("q") || "").trim().slice(0, 40);
    let extra = "", params = [];
    if (/^#?\d+$/.test(q)) { extra = " AND d.id = ?"; params.push(Number(q.replace("#", ""))); }
    else if (q) { extra = " AND (d.title LIKE ? OR d.author LIKE ?)"; params.push(`%${q}%`, `%${q}%`); }
    const order = f === "reported" ? "d.reports DESC, d.created DESC" : "d.created DESC";
    const rows = (await env.DB.prepare(
      `SELECT d.id, d.author, d.title, d.created, d.stars, d.reports, d.hidden, d.layers, d.user_id,
              d.challenge, d.remix_of, d.remix_author, u.banned
       FROM drawings d LEFT JOIN users u ON u.id = d.user_id WHERE ${where}${extra}
       ORDER BY ${order} LIMIT 51 OFFSET ?`
    ).bind(...params, page * 50).all()).results;
    const stats = await env.DB.prepare(
      `SELECT COUNT(*) AS total, SUM(hidden) AS hidden, SUM(reports > 0) AS pending,
              (SELECT COUNT(*) FROM users) AS users, (SELECT COUNT(*) FROM users WHERE banned = 1) AS banned
       FROM drawings`
    ).first();
    return json({ items: rows.slice(0, 50), more: rows.length > 50, stats, challenge: currentChallenge("es") });
  }
  if (req.method === "POST") {
    const body = await req.json().catch(() => ({}));
    const id = Number(body.id);
    if (p === "hide") await env.DB.prepare("UPDATE drawings SET hidden = 1 WHERE id = ?").bind(id).run();
    else if (p === "dismiss") {
      // revisado y está bien: se queda visible y se olvidan sus reportes
      await env.DB.batch([
        env.DB.prepare("UPDATE drawings SET reports = 0 WHERE id = ?").bind(id),
        env.DB.prepare("DELETE FROM reports WHERE drawing_id = ?").bind(id),
      ]);
    }
    else if (p === "unhide") {
      await env.DB.batch([
        env.DB.prepare("UPDATE drawings SET hidden = 0, reports = 0 WHERE id = ?").bind(id),
        env.DB.prepare("DELETE FROM reports WHERE drawing_id = ?").bind(id),
      ]);
    } else if (p === "delete") {
      await env.DB.batch([
        env.DB.prepare("DELETE FROM drawings WHERE id = ?").bind(id),
        env.DB.prepare("DELETE FROM stars WHERE drawing_id = ?").bind(id),
        env.DB.prepare("DELETE FROM reports WHERE drawing_id = ?").bind(id),
      ]);
    } else if (p === "ban" || p === "unban") {
      const uid = String(body.user_id || "");
      await env.DB.prepare("UPDATE users SET banned = ? WHERE id = ?").bind(p === "ban" ? 1 : 0, uid).run();
      if (p === "ban") await env.DB.prepare("UPDATE drawings SET hidden = 1 WHERE user_id = ?").bind(uid).run();
    } else return json({ error: "acción desconocida" }, 400);
    return json({ ok: true });
  }
  return json({ error: "no encontrado" }, 404);
}
