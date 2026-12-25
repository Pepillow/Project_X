// Prueba el plugin del Stream Deck haciendo de programa de Elgato, con los mensajes de su documentación.
//   npm i ws && node pruebas/streamdeck.mjs              con un Project X de mentira
//   node pruebas/streamdeck.mjs --programa               con el de verdad, abierto en este ordenador
import { spawn } from 'node:child_process';
import net from 'node:net';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const AQUI = path.dirname(fileURLToPath(import.meta.url)), PLUGIN = path.join(AQUI, '..', 'streamdeck', 'com.pepillow.projectx.sdPlugin');
const deVerdad = process.argv.includes('--programa'), PUERTO = 51823;
const espera = ms => new Promise(r => setTimeout(r, ms));
const hasta = async (f, ms) => { for (let t = 0; t < ms && !f(); t += 50) await espera(50); return f(); };  // sin tarjeta gráfica, Project X va a pocos cuadros por segundo
let mal = 0;
let antes = Date.now();
const di = (si, t) => { console.log((si ? 'bien  ' : 'MAL   ') + t + (Date.now() - antes > 1000 ? ` (${((Date.now() - antes) / 1000).toFixed(1)} s)` : '')); antes = Date.now(); if (!si) ++mal; };

// Project X de mentira
const px = { llega: [], s: null };
const PIXEL = 'iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAIAAACQd1PeAAAADElEQVR4nGNgYGAAAAAEAAH2FzhVAAAAAElFTkSuQmCC';
const servidor = net.createServer(s => {
  px.s = s; let b = '';
  s.setEncoding('utf8'); s.on('error', () => {}); s.on('close', () => { if (px.s === s) px.s = null; });
  s.on('data', d => { b += d; const v = b.split('\n'); b = v.pop(); px.llega.push(...v); });
  s.write('lista\t' + [['grabacion', 'Grabación', 'grabar', 'Grabar y parar'], ['color', 'Color', 'privado', 'Privado'], ['salida', 'Salida DOP', 'layout:0|A | B', 'Layout A | B'], ['rueda', 'Color', 'rueda:exp', 'Exposición']].map(x => x.join('\x1f')).join('\t') + '\n');
});
if (!deVerdad) await new Promise((r, no) => { servidor.on('error', no); servidor.listen(PUERTO, '127.0.0.1', r); });

const { WebSocketServer } = await import('ws');
const wss = new WebSocketServer({ port: 0, host: '127.0.0.1' });
await new Promise(r => wss.on('listening', r));
const recibe = [];
let ws = null;
wss.on('connection', w => { ws = w; w.on('message', d => recibe.push(JSON.parse(d.toString()))); });
const hijo = spawn(process.execPath, [path.join(PLUGIN, 'bin', 'plugin.js'), '-port', String(wss.address().port), '-pluginUUID', 'UUID-PLUGIN', '-registerEvent', 'registerPlugin', '-info', '{}'], { stdio: 'inherit' });
const manda = o => ws.send(JSON.stringify(o)), de = (e, c) => recibe.filter(m => m.event === e && (!c || m.context === c)), ultima = (e, c) => de(e, c).at(-1);
const aparece = (tipo, c, id, rueda) => manda({ event: 'willAppear', action: 'com.pepillow.projectx.' + tipo, context: c, device: 'D', payload: { controller: rueda ? 'Encoder' : 'Keypad', coordinates: { column: 0, row: 0 }, isInMultiAction: false, settings: id ? { id } : {} } });
const tecla = (e, c, x = {}) => manda({ event: e, context: c, device: 'D', payload: { settings: {}, ...x } });

await espera(700);
di(recibe[0]?.event === 'registerPlugin' && recibe[0]?.uuid === 'UUID-PLUGIN', 'el plugin se registra');
aparece('grabacion', 'c1');
aparece('color', 'c2', 'privado');
aparece('rueda', 'c3', 'rueda:exp', true);
await espera(500);
di(ultima('setSettings', 'c1')?.payload.id === 'grabar', 'una tecla recién puesta ya hace algo: Grabar');
if (deVerdad) {
  const f = c => ultima('setImage', c)?.payload.image ?? '', png = c => f(c).startsWith('data:image/png;base64,'), v = () => ultima('setFeedback', 'c3')?.payload.value;
  di(await hasta(() => png('c1') && png('c2') && f('c1') !== f('c2'), 60000), 'las teclas llegan dibujadas por Project X');
  di(await hasta(() => ultima('setFeedback', 'c3')?.payload.title === 'Exposición' && v() === '0,00', 25000), 'y la rueda, con su valor: ' + v());
  const a = f('c2');
  tecla('keyDown', 'c2'); await espera(80); tecla('keyUp', 'c2');
  di(await hasta(() => f('c2') !== a, 25000), 'al pulsar «Privado», su tecla cambia');
  tecla('dialRotate', 'c3', { ticks: 4, pressed: false });
  di(await hasta(() => v() === '+0,20', 25000), 'al girar la rueda, sube la exposición: ' + v());
  tecla('dialDown', 'c3'); tecla('dialUp', 'c3');
  di(await hasta(() => v() === '0,00', 25000), 'y al pulsarla, vuelve a cero');
  tecla('keyDown', 'c2'); tecla('keyUp', 'c2');
  di(await hasta(() => f('c2') === a, 25000), '«Privado» otra vez, y la tecla queda como estaba');
  manda({ event: 'propertyInspectorDidAppear', action: 'x', context: 'c1', device: 'D' }); await espera(300);
  const l = ultima('sendToPropertyInspector', 'c1')?.payload.lista ?? [];
  di(l.length > 40 && l.some(x => x.tipo === 'salida') && l.every(x => x.id && x.nombre), 'el panel ofrece ' + l.length + ' acciones');
} else {
  px.s.write(`tecla\tgrabar\t${PIXEL}\tGrabar\t\ntecla\tprivado\t${PIXEL}\tPrivado\t\ntecla\trueda:exp\t${PIXEL}\tExposición\t+0,30\n`);
  await espera(300);
  di(px.llega[0] === 'hola\t1' && px.llega.at(-1) === 'ver\tgrabar\tprivado\trueda:exp', 'dice qué acciones están a la vista: ' + px.llega.at(-1).replaceAll('\t', ' '));
  di(ultima('setImage', 'c1')?.payload.image === 'data:image/png;base64,' + PIXEL && ultima('setFeedback', 'c3')?.payload.value === '+0,30', 'pone la imagen de cada tecla y el valor de la rueda');
  px.llega.length = 0;
  tecla('keyDown', 'c2'); tecla('keyUp', 'c2'); tecla('dialRotate', 'c3', { ticks: -2, pressed: false });
  await espera(200);
  di(px.llega.join('|') === 'pulsa\tprivado|suelta\tprivado|gira\trueda:exp\t-2', 'manda lo que se pulsa y lo que se gira');
  tecla('keyDown', 'c2'); await espera(50); px.s.write('no\tprivado\n'); await espera(200);
  di(de('showAlert', 'c2').length === 1 && !de('showAlert', 'c1').length, 'si no se puede, avisa esa tecla');
  manda({ event: 'propertyInspectorDidAppear', action: 'x', context: 'c1', device: 'D' });
  manda({ event: 'didReceiveSettings', action: 'x', context: 'c1', device: 'D', payload: { settings: { id: 'layout:0|A | B' } } });
  await espera(200);
  di(ultima('sendToPropertyInspector', 'c1')?.payload.lista.length === 4 && ultima('sendToPropertyInspector', 'c1').payload.conectado, 'el panel recibe la lista');
  di(px.llega.at(-1) === 'ver\tlayout:0|A | B\tprivado\trueda:exp', 'y al elegir otra acción, la pide');
  px.s.destroy(); servidor.close(); await espera(400);
  di(ultima('setImage', 'c2').payload.image.startsWith('data:image/svg+xml;base64,') && ultima('setFeedback', 'c3').payload.value === '—', 'si se cierra Project X, las teclas se apagan');
  tecla('keyDown', 'c1'); await espera(100);
  di(de('showAlert', 'c1').length === 1, 'y al pulsarlas, avisan');
  px.llega.length = 0;
  await new Promise(r => servidor.listen(PUERTO, '127.0.0.1', r)); await espera(2200);
  di(px.llega[0] === 'hola\t1' && px.llega[1]?.startsWith('ver\t'), 'al volver a abrirlo, se conecta solo');
}
ws.close(); await espera(300);
di(hijo.exitCode === 0, 'y se cierra con el programa de Elgato');
hijo.kill();
process.exit(mal ? 1 : 0);
