// Project X en el Stream Deck. Lo arranca el programa de Elgato y hace de puente entre los dos:
//   · con el programa de Elgato, por un WebSocket (https://docs.elgatostreamdeck.com, «Plugin»);
//   · con Project X, por una conexión local al puerto 51823. Cada línea es un mensaje y sus partes van separadas por tabuladores:
//       de aquí a Project X:  hola⇥1 · ver⇥id⇥id… (las teclas a la vista) · pulsa⇥id · suelta⇥id · gira⇥id⇥pasos
//       de Project X a aquí:  lista⇥tipo␟título␟id␟nombre⇥… · tecla⇥id⇥PNG en base64⇥nombre⇥cómo está · no⇥id (ahora no se puede)
// Sin dependencias: solo lo que trae Node.
'use strict';
const net = require('net');
const crypto = require('crypto');

const PUERTO = Number(process.env.PROJECTX_PUERTO) || 51823;
const arg = n => { const i = process.argv.indexOf(n); return i < 0 ? '' : process.argv[i + 1]; };
const DE_FABRICA = { grabacion: 'grabar', playback: 'ultimo', color: 'privado', camara: 'cam:A', salida: 'layout+:0', rueda: 'rueda:exp' };
const tipoDe = accion => accion.split('.').pop();

// ------------------------------------------------------------------ WebSocket, lo justo para hablar con este ordenador
class Ws {
  constructor(puerto, alAbrir, alLlegar, alCerrar) {
    this.b = Buffer.alloc(0); this.listo = false; this.partes = []; this.alAbrir = alAbrir; this.alLlegar = alLlegar;
    this.s = net.connect(puerto, '127.0.0.1', () => this.s.write(
      `GET / HTTP/1.1\r\nHost: 127.0.0.1:${puerto}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: ${crypto.randomBytes(16).toString('base64')}\r\nSec-WebSocket-Version: 13\r\n\r\n`));
    this.s.setNoDelay(true);
    this.s.on('data', d => { this.b = Buffer.concat([this.b, d]); this.lee(); });
    this.s.on('error', () => {});
    this.s.on('close', alCerrar);
  }
  lee() {
    if (!this.listo) {
      const f = this.b.indexOf('\r\n\r\n');
      if (f < 0) return;
      if (!/^HTTP\/1\.1 101/.test(this.b.toString('latin1', 0, 12))) { this.s.destroy(); return; }
      this.b = this.b.subarray(f + 4); this.listo = true; this.alAbrir();
    }
    for (;;) {
      if (this.b.length < 2) return;
      const fin = this.b[0] & 128, op = this.b[0] & 15, tapado = this.b[1] & 128;
      let n = this.b[1] & 127, p = 2;
      if (n === 126) { if (this.b.length < 4) return; n = this.b.readUInt16BE(2); p = 4; }
      else if (n === 127) { if (this.b.length < 10) return; n = Number(this.b.readBigUInt64BE(2)); p = 10; }
      const m = tapado ? p : -1;
      if (tapado) p += 4;
      if (this.b.length < p + n) return;
      const d = Buffer.from(this.b.subarray(p, p + n));
      if (tapado) for (let i = 0; i < n; ++i) d[i] ^= this.b[m + (i & 3)];
      this.b = this.b.subarray(p + n);
      if (op === 8) { this.s.end(); return; }
      if (op === 9) { this.manda(10, d); continue; }
      if (op > 2) continue;
      this.partes.push(d);
      if (fin) { const t = Buffer.concat(this.partes).toString('utf8'); this.partes = []; this.alLlegar(t); }
    }
  }
  manda(op, d) {
    const n = d.length, c = Buffer.alloc(n < 126 ? 6 : n < 65536 ? 8 : 14), k = crypto.randomBytes(4);
    c[0] = 128 | op;
    if (n < 126) c[1] = 128 | n; else if (n < 65536) { c[1] = 254; c.writeUInt16BE(n, 2); } else { c[1] = 255; c.writeBigUInt64BE(BigInt(n), 2); }
    k.copy(c, c.length - 4);
    const e = Buffer.from(d);
    for (let i = 0; i < n; ++i) e[i] ^= k[i & 3];
    if (!this.s.destroyed) this.s.write(Buffer.concat([c, e]));
  }
  envia(o) { this.manda(1, Buffer.from(JSON.stringify(o), 'utf8')); }
}

// ------------------------------------------------------------------ lo que hay
const teclas = new Map();   // contexto → { accion, tipo, id, rueda }
const vistas = new Map();   // id → { png, a, b }: lo último que ha dicho Project X
let lista = [];             // [{ tipo, titulo, id, nombre }]
let guardada = '';
let px = null, conectado = false, panel = '';

const uuid = arg('-pluginUUID');
const sd = new Ws(Number(arg('-port')), () => { sd.envia({ event: arg('-registerEvent'), uuid }); sd.envia({ event: 'getGlobalSettings', context: uuid }); conecta(); }, llega, () => process.exit(0));

const xml = t => t.replace(/[&<>"]/g, c => `&#${c.charCodeAt(0)};`);
function apagada(id) {      // Project X no está abierto: el nombre de la acción, en gris
  const x = lista.find(q => q.id === id), v = (x ? x.nombre : 'Project X').split(' '), l = [''];
  for (const p of v) { if (l[l.length - 1] && (l[l.length - 1] + ' ' + p).length > 11) l.push(''); l[l.length - 1] += (l[l.length - 1] ? ' ' : '') + p; }
  const f = l.slice(0, 4), y = 78 - (f.length - 1) * 13;
  return 'data:image/svg+xml;base64,' + Buffer.from(`<svg xmlns="http://www.w3.org/2000/svg" width="144" height="144"><rect width="144" height="144" fill="#1c1e20"/>${f.map((q, i) =>
    `<text x="72" y="${y + i * 26}" font-family="Arial" font-size="22" font-weight="600" text-anchor="middle" fill="#5d646a">${xml(q)}</text>`).join('')}</svg>`).toString('base64');
}
function pinta(c) {
  const k = teclas.get(c), v = conectado && vistas.get(k.id);
  if (k.rueda) { sd.envia({ event: 'setFeedback', context: c, payload: v ? { title: v.a, value: v.b } : { title: (lista.find(q => q.id === k.id) || { nombre: 'Project X' }).nombre, value: '—' } }); return; }
  if (v || !conectado) sd.envia({ event: 'setImage', context: c, payload: { image: v ? 'data:image/png;base64,' + v.png : apagada(k.id), target: 0 } });
}
const dice = (...p) => { if (px && conectado) px.write(p.join('\t') + '\n'); };
const cuenta = () => dice('ver', ...new Set([...teclas.values()].map(k => k.id)));
const alPanel = () => { if (panel) sd.envia({ event: 'sendToPropertyInspector', context: panel, payload: { lista, conectado } }); };

// ------------------------------------------------------------------ Project X
function conecta() {
  let b = '';
  px = net.connect(PUERTO, '127.0.0.1', () => { conectado = true; vistas.clear(); dice('hola', '1'); cuenta(); alPanel(); });
  px.setNoDelay(true);
  px.setEncoding('utf8');
  px.on('data', d => { b += d; const v = b.split('\n'); b = v.pop(); v.forEach(mensaje); });
  px.on('error', () => {});
  px.on('close', () => { const era = conectado; conectado = false; if (era) { [...teclas.keys()].forEach(pinta); alPanel(); } setTimeout(conecta, 1500); });
}
function mensaje(m) {
  const p = m.split('\t');
  if (p[0] === 'lista') {
    lista = p.slice(1).map(x => { const [tipo, titulo, id, nombre] = x.split('\x1f'); return { tipo, titulo, id, nombre }; });
    if (m !== guardada) { guardada = m; sd.envia({ event: 'setGlobalSettings', context: uuid, payload: { lista: m } }); }  // para poder elegir con Project X cerrado
    alPanel();
  } else if (p[0] === 'tecla') {
    vistas.set(p[1], { png: p[2], a: p[3] || '', b: p[4] || '' });
    for (const [c, k] of teclas) if (k.id === p[1]) pinta(c);
  } else if (p[0] === 'no') for (const [c, k] of teclas) if (k.id === p[1] && k.tocada) sd.envia({ event: 'showAlert', context: c });
}

// ------------------------------------------------------------------ el programa de Elgato
function llega(t) {
  let e;
  try { e = JSON.parse(t); } catch { return; }
  const c = e.context, k = teclas.get(c), d = e.payload || {};
  switch (e.event) {
    case 'didReceiveGlobalSettings':
      if (!guardada && d.settings && d.settings.lista) { const era = conectado; mensaje(d.settings.lista); if (!era) [...teclas.keys()].forEach(pinta); }
      break;
    case 'willAppear': {
      const tipo = tipoDe(e.action), id = (d.settings && d.settings.id) || DE_FABRICA[tipo] || '';
      teclas.set(c, { accion: e.action, tipo, id, rueda: d.controller === 'Encoder' });
      if (!d.settings || !d.settings.id) sd.envia({ event: 'setSettings', context: c, payload: { id } });
      cuenta(); pinta(c);
      break;
    }
    case 'willDisappear': teclas.delete(c); cuenta(); break;
    case 'didReceiveSettings': if (k && d.settings && d.settings.id && d.settings.id !== k.id) { k.id = d.settings.id; cuenta(); pinta(c); } break;
    case 'keyDown': case 'dialDown':
      if (!k) break;
      k.tocada = true;
      if (conectado) dice('pulsa', k.id); else sd.envia({ event: 'showAlert', context: c });
      break;
    case 'keyUp': case 'dialUp': if (k) { dice('suelta', k.id); setTimeout(() => { k.tocada = false; }, 400); } break;
    case 'dialRotate': if (k) dice('gira', k.id, d.ticks); break;
    case 'propertyInspectorDidAppear': panel = c; alPanel(); break;
    case 'propertyInspectorDidDisappear': if (panel === c) panel = ''; break;
    case 'sendToPlugin': panel = c; alPanel(); break;
  }
}
