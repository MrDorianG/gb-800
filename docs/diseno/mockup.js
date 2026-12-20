/* Mockup del panel Garyware GB-800 (propuesta v1).
   Arma el DOM con las mismas coordenadas lógicas que plugin/src/ventana.cpp (1400×594).
   Las funciones que no empiezan con "crear" agregan directo al mockup #mock. */
(() => {
  'use strict';

  const ANCHO = 1400, ALTO = 594, FRANJA = 140, BANDA_Y = 318, PASO = 27, ALTO_SLIDER = 116;
  const DX = FRANJA;
  const $ = (sel, raiz = document) => raiz.querySelector(sel);
  const $$ = (sel, raiz = document) => Array.from(raiz.querySelectorAll(sel));
  const el = (tag, clase, texto) => {
    const n = document.createElement(tag);
    if (clase) n.className = clase;
    if (texto != null) n.textContent = texto;
    return n;
  };
  const px = v => (Math.round(v * 100) / 100) + 'px';
  const fijar = (n, x, y, w, h) => {
    n.style.left = px(x); n.style.top = px(y);
    if (w != null) n.style.width = px(w);
    if (h != null) n.style.height = px(h);
  };
  const limitar = (v, a, b) => Math.max(a, Math.min(b, v));

  const mock = $('#mock');
  let escala = 1;

  // Valores de arranque del mockup (los sliders de verdad los mueve el firmware)
  const VALORES = {
    0x08: 98, 0x0A: 42, 0x0B: 36, 0x0C: 64, 0x09: 52, 0x0E: 46, 0x25: 64, 0x24: 64,
    0x1C: 58, 0x19: 70, 0x1B: 50, 0x17: 20, 0x1D: 80, 0x1E: 55, 0x1A: 35, 0x18: 40, 0x30: 60, 0x32: 45, 0x31: 30,
    0x04: 40, 0x2D: 25, 0x2B: 65, 0x29: 48, 0x28: 38, 0x2A: 72,
    0x03: 50, 0x05: 30, 0x06: 44, 0x33: 60, 0x2F: 35, 0x3A: 52, 0x38: 18, 0x3E: 78, 0x3C: 50, 0x39: 32, 0x3B: 42, 0x37: 64, 0x3D: 40,
    0x36: 48, 0x07: 84, 0x34: 30, 0x35: 58, 0x0D: 56,
    0x10: 80, 0x13: 48, 0x12: 32, 0x11: 64, 0x16: 45, 0x0F: 30, 0x14: 40, 0x15: 60, 0x22: 25, 0x21: 45,
    0x1F: 36, 0x26: 54, 0x2E: 60, 0x23: 44, 0x20: 50, 0x2C: 40
  };
  const valorDe = n => n === 'value' ? 0.5 : (VALORES[n] != null ? VALORES[n] : 60) / 127;

  // ---- Pantallas y display ----
  // Misma cuenta que Panel::Pantallas::paint: dos vidrios (22 y 16 columnas de puntos 5x8),
  // marco oscuro de 2 px y píxeles cuadrados al 88 % de la celda. La fuente de 5x8 está en lcd-glifos.js,
  // extraída de synthLib (la misma que usa el plugin).

  function glifo(ch) {
    const hex = window.LCD_GLIFOS || '';
    const filas = new Uint8Array(8);
    const c = ch.charCodeAt(0);
    if (c < 32 || c > 126) return filas;
    const base = (c - 32) * 16;
    for (let f = 0; f < 8; f++) filas[f] = parseInt(hex.slice(base + f * 2, base + f * 2 + 2), 16);
    return filas;
  }

  function dibujarLcd(canvas, lineas, o = {}) {
    const dpr = Math.max(1, window.devicePixelRatio || 1);
    const w = canvas.clientWidth, h = canvas.clientHeight;
    if (!w || !h) return;
    canvas.width = Math.round(w * dpr); canvas.height = Math.round(h * dpr);
    const g = canvas.getContext('2d');
    g.setTransform(dpr, 0, 0, dpr, 0, 0);
    const cs = getComputedStyle(canvas);
    const bg1 = (cs.getPropertyValue('--lcd-bg1') || '#ffa733').trim();
    const bg2 = (cs.getPropertyValue('--lcd-bg2') || '#ef8a12').trim();
    const tinta = (cs.getPropertyValue('--lcd-ink') || '#2a1400').trim();
    const panes = o.panes || [{ desde: 0, letras: 22 }, { desde: 24, letras: 16 }];
    const Relleno = 10, Separacion = 12;
    const total = panes.reduce((s, p) => s + p.letras, 0);
    const punto = (w - Separacion * (panes.length - 1) - 2 * panes.length * Relleno) / (total * 6);
    const alto = punto * 1.25;
    const y0 = (h - alto * 18) / 2;
    let x0 = 0;
    panes.forEach((p, ip) => {
      const ancho = p.letras * 6 * punto + 2 * Relleno;
      // Marco (Borde) y vidrio, como Pantallas::paint
      g.fillStyle = '#101112';
      g.beginPath(); g.roundRect(x0, 0, ancho, h, 5); g.fill();
      const gx = x0 + 2, gy = 2, gw = ancho - 4, gh = h - 4;
      const grad = g.createLinearGradient(0, gy, 0, gy + gh);
      grad.addColorStop(0, bg1); grad.addColorStop(1, bg2);
      g.fillStyle = grad;
      g.beginPath(); g.roundRect(gx, gy, gw, gh, 4); g.fill();
      g.save();
      g.beginPath(); g.roundRect(gx, gy, gw, gh, 4); g.clip();
      const prendidos = [], apagados = [];
      for (let linea = 0; linea < 2; linea++) {
        const texto = lineas[ip * 2 + linea] || '';
        for (let c = 0; c < p.letras; c++) {
          const bits = glifo(c < texto.length ? texto[c] : ' ');
          const esCursor = o.cursor != null && o.cursor === linea * 40 + p.desde + c;
          for (let f = 0; f < 8; f++)
            for (let q = 0; q < 5; q++) {
              const encendido = (bits[f] & (0x10 >> q)) || (esCursor && f === 7);
              const r = [x0 + Relleno + (c * 6 + q) * punto, y0 + (linea * 10 + f) * alto, punto * 0.88, alto * 0.88];
              (encendido ? prendidos : apagados).push(r);
            }
        }
      }
      // Apagado = vidrio mezclado con 7 % de tinta (interpolatedWith(Prendido, 0.07f))
      g.fillStyle = tinta; g.globalAlpha = 0.07;
      for (const r of apagados) g.fillRect(r[0], r[1], r[2], r[3]);
      g.globalAlpha = 1;
      for (const r of prendidos) g.fillRect(r[0], r[1], r[2], r[3]);
      // Vidrio: sombra del marco arriba y abajo, brillo diagonal muy tenue y filo interior
      const sombraTop = g.createLinearGradient(0, gy, 0, gy + alto * 6);
      sombraTop.addColorStop(0, 'rgba(0,0,0,.30)'); sombraTop.addColorStop(1, 'rgba(0,0,0,0)');
      g.fillStyle = sombraTop; g.fillRect(gx, gy, gw, alto * 6);
      const sombraInf = g.createLinearGradient(0, gy + gh - alto * 4, 0, gy + gh);
      sombraInf.addColorStop(0, 'rgba(0,0,0,0)'); sombraInf.addColorStop(1, 'rgba(0,0,0,.20)');
      g.fillStyle = sombraInf; g.fillRect(gx, gy + gh - alto * 4, gw, alto * 4);
      const brillo = g.createLinearGradient(gx, gy, gx + gw * .55, gy + gh * .9);
      brillo.addColorStop(0, 'rgba(255,255,255,.14)'); brillo.addColorStop(.35, 'rgba(255,255,255,.04)'); brillo.addColorStop(.62, 'rgba(255,255,255,0)');
      g.fillStyle = brillo; g.fillRect(gx, gy, gw, gh);
      g.strokeStyle = 'rgba(255,255,255,.10)'; g.lineWidth = 1;
      g.beginPath(); g.roundRect(gx + .5, gy + .5, gw - 1, gh - 1, 3.5); g.stroke();
      g.restore();
      x0 += ancho + Separacion;
    });
  }

  function dibujarDigitos(canvas, patrones) {
    const dpr = Math.max(1, window.devicePixelRatio || 1);
    const w = canvas.clientWidth, h = canvas.clientHeight;
    if (!w || !h) return;
    canvas.width = Math.round(w * dpr); canvas.height = Math.round(h * dpr);
    const g = canvas.getContext('2d');
    g.setTransform(dpr, 0, 0, dpr, 0, 0);
    const cs = getComputedStyle(canvas);
    const on = (cs.getPropertyValue('--seg-on') || '#ff4026').trim();
    const off = (cs.getPropertyValue('--seg-off') || '#2c100e').trim() || '#2c100e';
    const grosor = w * 0.068, a = w * 0.27, y = h * 0.14, hs = (h - 2 * y - grosor) / 2;
    const x0 = w * 0.135, paso = w * 0.435;
    for (let d = 0; d < 2; d++) {
      const x = x0 + d * paso, seg = patrones[d];
      // a, b, c, d, e, f, g (el punto no se usa acá)
      const S = [
        [x, y - grosor / 2, a, grosor], [x + a - grosor / 2, y, grosor, hs], [x + a - grosor / 2, y + hs, grosor, hs],
        [x, y + 2 * hs - grosor / 2, a, grosor], [x - grosor / 2, y + hs, grosor, hs], [x - grosor / 2, y, grosor, hs],
        [x, y + hs - grosor / 2, a, grosor]
      ];
      for (let i = 0; i < 7; i++) {
        const encendido = seg & (1 << i);
        g.fillStyle = encendido ? on : off;
        if (encendido) { g.shadowColor = on; g.shadowBlur = w * 0.07; } else { g.shadowBlur = 0; }
        g.beginPath();
        const r = grosor / 2;
        g.roundRect(S[i][0], S[i][1], S[i][2], S[i][3], r);
        g.fill();
      }
      g.shadowBlur = 0;
    }
  }

  // "1" en los dos dígitos: segmentos b y c (bits 1 y 2)
  const SEGUNO = 0b0000110;

  // ---- Piezas del panel ----

  function rotulo(texto, x, y, w, h, clase) {
    const n = el('div', 'rotulo' + (clase ? ' ' + clase : ''), texto);
    fijar(n, x, y, w, h);
    mock.append(n);
    return n;
  }

  function seccion(titulo, x, y, ancho, tv = false) {
    const s = el('div', 'sec' + (tv ? ' tv' : ''));
    fijar(s, x + DX, y, ancho, 148);
    s.append(el('div', 'sec-titulo', titulo));
    mock.append(s);
  }

  let medidor = null;
  function anchoTexto(texto, px, peso = 400) {
    if (!medidor) medidor = document.createElement('canvas').getContext('2d');
    medidor.font = peso + ' ' + px + 'px Verdana, Tahoma, sans-serif';
    return medidor.measureText(texto).width;
  }

  function tecla(texto, x, y, w, h, o = {}) {
    let clase = 'tecla';
    if (o.sistema) clase += ' sistema';
    if (o.luz != null) clase += ' conluz';
    if (o.mini) clase += ' mini';
    if (o.lcd) clase += ' lcd';
    const n = el('div', clase);
    fijar(n, x, y, w, h);
    if (o.id) n.id = o.id;
    if (o.disabled) n.setAttribute('disabled', '');
    if (o.luz != null) n.append(el('i', 'led' + (o.luz ? '' : ' off')));
    if (texto) {
      const sp = el('span', null, texto);
      if (!o.mini) {
        // Como drawFittedText(..., 2, 0.75f): si no entra, envuelve en dos líneas;
        // si es una sola palabra, la achica en horizontal.
        const ancho = anchoTexto(texto, 11.5), cabe = w - 4;
        if (ancho > cabe) {
          if (texto.includes(' ') && ancho > cabe / 0.95) n.classList.add('ajuste');
          else sp.style.transform = 'scaleX(' + Math.max(0.7, cabe / ancho).toFixed(3) + ')';
        }
      }
      n.append(sp);
    }
    mock.append(n);
    return n;
  }

  // Cursores del 800: botones con forma de triángulo (Page +, Page -, <, >).
  // La zona de clic sigue siendo el rectángulo completo; sólo cambia lo que se pinta.
  function teclaFlecha(dir, x, y, w, h, titulo) {
    const n = el('div', 'tecla-flecha ' + dir);
    fijar(n, x, y, w, h);
    n.title = titulo;
    mock.append(n);
    return n;
  }

  function luz(x, y, texto, prendida) {
    const n = el('div', 'fila-luz');
    fijar(n, x, y);
    n.append(el('i', 'led' + (prendida ? '' : ' off')), el('span', null, texto));
    mock.append(n);
  }

  function grupo(titulo, boton, x, y, luces, o = {}) {
    const rx = x + DX;
    rotulo(titulo, rx, y, 40, 12, 'r-grupo' + (o.naranja ? ' r-grupo-naranja' : ''));
    let ly = y + 14;
    for (const [texto, prendida] of luces) { luz(rx, ly, texto, prendida); ly += 15; }
    tecla('', rx + 6, ly + 2, 26, 13, { mini: true });
  }

  function crearSlider(padre, x, y, w, h, etiqueta, v, o = {}) {
    const n = el('div', 'ctrl' + (o.oscuro ? ' oscuro' : ''));
    fijar(n, x, y, w, h);
    const hr = h - 24;
    const canal = el('div', 'canal');
    canal.style.top = '1px'; canal.style.height = px(hr - 2);
    n.append(canal);
    for (let i = 0; i <= 10; i++) {
      const m = el('div', 'marca-slider');
      m.style.top = px(9 + (hr - 18) * i / 10);
      m.style.width = px(i % 5 ? 2 : 4);
      n.append(m);
    }
    const tapa = el('div', 'tapa');
    n.append(tapa);
    const etq = el('div', 'etq' + (o.env ? ' env' : '')),
          textoEtq = el('span', null, etiqueta);
    etq.append(textoEtq);
    etq.style.top = px(hr);
    // Como Control::paint: ancho 27 px; si no entra, envuelve en dos líneas (con espacios)
    // o achica en horizontal (una sola palabra).
    const anchoEtq = anchoTexto(etiqueta, 10);
    if (anchoEtq > 27) {
      if (etiqueta.includes(' ') && anchoEtq > 27 / 0.95) etq.classList.add('dos-lineas');
      else textoEtq.style.transform = 'scaleX(' + Math.max(0.7, 27 / anchoEtq).toFixed(3) + ')';
    }
    n.append(etq);
    const pintar = () => { tapa.style.top = px(1 + (hr - 18) * (1 - v)); };
    pintar();
    const factor = () => o.local ? 1 : escala;   // la escala cambia si se redimensiona el documento
    n.addEventListener('pointerdown', e => {
      n.setPointerCapture(e.pointerId);
      e.preventDefault();
      const y0 = e.clientY, v0 = v;
      n.classList.add('agarrado');
      const mover = ev => {
        const largo = (h - 42) * (ev.shiftKey ? 4 : 1);
        v = limitar(v0 - (ev.clientY - y0) / factor() / largo, 0, 1);
        pintar();
      };
      const soltar = () => {
        n.removeEventListener('pointermove', mover);
        n.classList.remove('agarrado');
      };
      n.addEventListener('pointermove', mover);
      n.addEventListener('pointerup', soltar, { once: true });
      n.addEventListener('pointercancel', soltar, { once: true });
    });
    n.addEventListener('wheel', e => {
      e.preventDefault();
      v = limitar(v + (e.deltaY > 0 ? -2 : 2) / 127, 0, 1);
      pintar();
    }, { passive: false });
    n.title = etiqueta;
    padre.append(n);
    return n;
  }

  function crearPerilla(padre, x, y, etiqueta, v, o = {}) {
    const n = el('div', 'ctrl perilla');
    fijar(n, x, y, 50, 52);
    const caja = el('div', 'perilla-caja'), aguja = el('div', 'aguja');
    caja.append(aguja);
    n.append(caja, el('div', 'etq', etiqueta));
    const pintar = () => aguja.style.setProperty('--v', v);
    pintar();
    const factor = () => o.local ? 1 : escala;
    n.addEventListener('pointerdown', e => {
      n.setPointerCapture(e.pointerId);
      e.preventDefault();
      const y0 = e.clientY, v0 = v;
      n.classList.add('agarrado');
      const mover = ev => {
        const largo = 160 * (ev.shiftKey ? 4 : 1);
        v = limitar(v0 - (ev.clientY - y0) / factor() / largo, 0, 1);
        pintar();
      };
      const soltar = () => { n.removeEventListener('pointermove', mover); n.classList.remove('agarrado'); };
      n.addEventListener('pointermove', mover);
      n.addEventListener('pointerup', soltar, { once: true });
      n.addEventListener('pointercancel', soltar, { once: true });
    });
    n.title = etiqueta;
    padre.append(n);
    return n;
  }

  function crearSinfin(padre, x, y, w, h, grados, o = {}) {
    const caja = el('div', 'sinfin-caja perilla-caja');
    const cw = 38, ch = 38;
    fijar(caja, x + (w - cw) / 2, y + (h - ch) / 2, cw, ch);
    const aguja = el('div', 'aguja');
    aguja.style.setProperty('--grados', grados);
    caja.append(aguja);
    const pintar = () => aguja.style.setProperty('--grados', ((grados % 360) + 360) % 360);
    pintar();
    const factor = () => o.local ? 1 : escala;
    caja.addEventListener('pointerdown', e => {
      caja.setPointerCapture(e.pointerId);
      e.preventDefault();
      const x0 = e.clientX, y0 = e.clientY, g0 = grados;
      caja.classList.add('agarrado');
      const mover = ev => {
        const dx = (ev.clientX - x0) / factor(), dy = (ev.clientY - y0) / factor();
        grados = g0 + Math.trunc((dx - dy) / 6) * 15;
        pintar();
      };
      const soltar = () => { caja.removeEventListener('pointermove', mover); caja.classList.remove('agarrado'); };
      caja.addEventListener('pointermove', mover);
      caja.addEventListener('pointerup', soltar, { once: true });
      caja.addEventListener('pointercancel', soltar, { once: true });
    });
    caja.title = 'Waveform';
    padre.append(caja);
    return caja;
  }

  // ---- El panel, con las coordenadas de Panel::Panel() ----

  function armarFranja() {
    let y = 8;
    for (const [titulo, botones] of [
      ['EDIT', ['Patch common', 'Patch effect', 'Effects']],
      ['UTILITY', ['Copy', 'Write', 'Compare']],
      ['MODE', ['Single', 'Multi', 'Tune / Func', 'MIDI', 'Data transfer', 'Exit']]
    ]) {
      rotulo(titulo, 6, y, 90, 12, 'r-titulo r-titulo-oscuro');
      y += 13;
      botones.forEach((texto, k) => tecla(texto, 6 + (k % 2) * 46, y + Math.floor(k / 2) * 30, 44, 28));
      y += Math.ceil(botones.length / 2) * 30 + 8;
    }
  }

  function fila(x, y, lista, o = {}) {
    lista.forEach(([num, texto], i) => crearSlider(mock, x + DX + i * PASO, y, PASO, ALTO_SLIDER, texto, valorDe(num), Object.assign({ factor: escala }, o)));
  }

  function armarTeclado(x, y, w, h) {
    const teclado = el('div', 'teclado');
    fijar(teclado, x, y, w, h);
    const blancas = 50, anchoB = w / blancas;
    let iB = 0, previa = 0;
    for (let n = 24; n <= 108; n++) {
      const pc = n % 12;
      if (![1, 3, 6, 8, 10].includes(pc)) {
        const b = el('div', 'tk-blanca');
        fijar(b, iB * anchoB, 0, anchoB, h);
        if (pc === 0) b.append(el('span', null, 'C' + (n / 12 - 1)));
        teclado.append(b);
        previa = iB * anchoB; iB++;
      } else {
        const nb = el('div', 'tk-negra'), an = anchoB * 0.62;
        fijar(nb, previa + anchoB - an / 2, 0, an, h * 0.62);
        teclado.append(nb);
      }
    }
    teclado.addEventListener('pointerdown', e => {
      const t = e.target.closest('.tk-blanca, .tk-negra');
      if (t) { t.classList.add('pulsada'); e.preventDefault(); }
    });
    const soltar = () => $$('.pulsada', teclado).forEach(t => t.classList.remove('pulsada'));
    teclado.addEventListener('pointerup', soltar);
    teclado.addEventListener('pointerleave', soltar);
    teclado.addEventListener('pointercancel', soltar);
    mock.append(teclado);
  }

  function armarPanel() {
    mock.append(el('div', 'material'), el('div', 'franja'), el('div', 'banda'));

    const Y1 = 10, Y2 = 166, S1 = Y1 + 26, S2 = Y2 + 26, G2 = S2 - 2;
    const env = { env: true };

    seccion('PALETTE', 10, Y1, 122);
    fila(16, S1, [[0x10, 'A'], [0x13, 'B'], [0x12, 'C'], [0x11, 'D']]);
    seccion('LFO 1', 140, Y1, 215);
    fila(144, S1, [[0x16, 'Rate'], [0x0F, 'Delay'], [0x14, 'Fade']]);
    grupo('Wave', 0x2E, 230, S1 - 2, [['TRI', true], ['SAW', false], ['SQU', false], ['S/H', false], ['RND', false]]);
    grupo('Offset', 0x2F, 272, S1 - 2, [['+', false], ['0', true], ['-', false]]);
    grupo('Key trig', 0x37, 313, S1 - 2, [['ON', false]]);
    seccion('LFO 2', 140, Y2, 215);
    fila(144, S2, [[0x15, 'Rate'], [0x22, 'Delay'], [0x21, 'Fade']]);
    grupo('Wave', 0x32, 230, G2, [['TRI', false], ['SAW', true], ['SQU', false], ['S/H', false], ['RND', false]]);
    grupo('Offset', 0x36, 272, G2, [['+', false], ['0', false], ['-', true]]);
    grupo('Key trig', 0x33, 313, G2, [['ON', false]]);

    seccion('PITCH ENV', 363, Y1, 264);
    fila(367, S1, [[0x03, 'Velo'], [0x05, 'Time velo'], [0x06, 'Time KF']], env);
    fila(458, S1, [[0x04, 'L0'], [0x2D, 'T1'], [0x2B, 'L1'], [0x29, 'T2'], [0x28, 'T3'], [0x2A, 'L2']], env);
    seccion('TVF ENV', 635, Y1, 318);
    fila(639, S1, [[0x1C, 'Velo'], [0x19, 'Time velo'], [0x1B, 'Time KF']], env);
    fila(730, S1, [[0x17, 'T1'], [0x1D, 'L1'], [0x1E, 'T2'], [0x1A, 'L2'], [0x18, 'T3'], [0x30, 'Sus L'], [0x32, 'T4'], [0x31, 'L4']], env);
    seccion('TVA ENV', 961, Y1, 289);
    fila(965, S1, [[0x33, 'Velo'], [0x2F, 'Time velo'], [0x3A, 'Time KF']], env);
    fila(1056, S1, [[0x38, 'T1'], [0x3E, 'L1'], [0x3C, 'T2'], [0x39, 'L2'], [0x3B, 'T3'], [0x37, 'Sus L'], [0x3D, 'T4']], env);

    seccion('COMMON', 10, Y2, 122);
    grupo('Hold', 0x35, 24, G2, [['ON', false]]);
    grupo('Velo crv', 0x34, 76, G2, [['1', false], ['2', true], ['3', false], ['4', false]]);
    seccion('WG', 363, Y2, 327);
    crearPerilla(mock, 366 + DX, S2 + 4, 'Coarse', valorDe(0x25), { factor: escala });
    crearPerilla(mock, 366 + DX, S2 + 62, 'Fine', valorDe(0x24), { factor: escala });
    fila(418, S2, [[0x1F, 'Rnd'], [0x26, 'Key F']]);
    rotulo('Waveform', 476 + DX, G2, 50, 12);
    crearSinfin(mock, 479 + DX, S2 + 12, 44, 44, 40, { factor: escala });
    grupo('Bender', 0x16, 528, G2, [['ON', false]]);
    grupo('A-t bend', 0x31, 528, S2 + 56, [['ON', false]]);
    fila(576, S2, [[0x2E, 'Lever'], [0x23, 'A-touch'], [0x20, 'LFO1'], [0x2C, 'LFO2']]);
    seccion('TVF', 698, Y2, 255, true);
    grupo('Mode', 0x1A, 702, G2, [['HPF', false], ['BPF', false], ['LPF', true]]);
    fila(744, S2, [[0x08, 'Cutoff'], [0x0A, 'Reso'], [0x0C, 'Key F'], [0x0B, 'A-touch']]);
    grupo('LFO sel', 0x1B, 854, G2, [['LFO1', true], ['LFO2', false]], { naranja: true });
    fila(896, S2, [[0x09, 'LFO'], [0x0E, 'Env']]);
    seccion('TVA', 961, Y2, 289);
    fila(969, S2, [[0x0D, 'Bias pnt']]);
    grupo('Bias dir', 0x1C, 1002, G2, [['UP', false], ['LOW', true]]);
    fila(1050, S2, [[0x36, 'Bias lev'], [0x07, 'Level'], [0x34, 'A-touch']]);
    grupo('LFO sel', 0x1D, 1140, G2, [['LFO1', false], ['LFO2', true]], { naranja: true });
    fila(1188, S2, [[0x35, 'LFO']]);

    armarFranja();

    // Banda de abajo
    tecla('LCD', 14, 394, 70, 24, { lcd: true, id: 'btn-lcd' }).title = 'Color de las pantallas';
    tecla('ROMs', 88, 394, 60, 24, { sistema: true }).title = 'Carpeta de ROMs';
    const marca = el('div', 'marca');
    marca.append(el('span', 'marca-gary', 'Garyware'), el('span', 'marca-gb', 'GB-800'));
    mock.append(marca);
    mock.append(el('div', 'flecha arriba'), el('div', 'flecha abajo'));

    const Y3 = 326;
    rotulo('LAYER', 160, Y3, 182, 12, 'r-titulo r-titulo-oscuro');
    [['A', true], ['B', false], ['C', false], ['D', false]].forEach(([t, on], i) => tecla(t, 160 + i * 46, Y3 + 14, 42, 28, { luz: on }));
    tecla('Layer / Active', 160, Y3 + 46, 88, 28);
    tecla('Manual', 252, Y3 + 46, 88, 28);
    tecla('Solo', 160, Y3 + 80, 58, 28, { luz: false });
    tecla('Porta', 222, Y3 + 80, 58, 28, { luz: false });
    tecla('Key transp', 284, Y3 + 80, 58, 28, { luz: false });
    crearSlider(mock, 354, Y3, PASO, 108, 'Value', valorDe('value'), { oscuro: true, factor: escala });
    tecla('+ / Yes', 388, Y3 + 4, 54, 44);
    tecla('- / No', 388, Y3 + 54, 54, 44);

    const dig = el('div', 'digitos');
    fijar(dig, 452, Y3 + 4);
    const vd = el('div', 'vidrio'), cd = el('canvas');
    cd.id = 'cv-digitos';
    vd.append(cd); dig.append(vd); mock.append(dig);

    const pant = el('div', 'pantallas');
    fijar(pant, 530, Y3 + 4, 660, 80);
    const cp = el('canvas');
    cp.id = 'cv-pantallas'; cp.width = 660; cp.height = 80;
    pant.append(cp); mock.append(pant);

    teclaFlecha('arriba', 1240, Y3 + 4, 80, 24, 'Page +');
    teclaFlecha('izquierda', 1200, Y3 + 32, 76, 24, 'Cursor izquierda');
    teclaFlecha('derecha', 1284, Y3 + 32, 76, 24, 'Cursor derecha');
    teclaFlecha('abajo', 1240, Y3 + 60, 80, 24, 'Page -');

    const Y4 = 420;
    rotulo('BANK', 470, Y4, 56, 28, 'r-titulo r-titulo-oscuro');
    rotulo('NUMBER', 470, Y4 + 32, 56, 28, 'r-titulo r-titulo-oscuro');
    for (let i = 0; i < 8; i++) {
      tecla(String(i + 1), 530 + i * 50, Y4, 46, 28);
      tecla(String(i + 1), 530 + i * 50, Y4 + 32, 46, 28);
    }

    const X4 = 950;
    rotulo('MULTI', X4, Y4, 50, 28, 'r-titulo r-titulo-oscuro');
    tecla('Part <', X4 + 56, Y4, 62, 28);
    tecla('Part >', X4 + 122, Y4, 62, 28);
    tecla('Part edit', X4 + 188, Y4, 88, 28);
    tecla('Special setup', X4 + 280, Y4, 100, 28);
    rotulo('MIDI IN', X4, Y4 + 32, 50, 28, 'r-titulo r-titulo-oscuro');
    tecla('Parte elegida', X4 + 56, Y4 + 32, 220, 28, { sistema: true, disabled: true }).title = 'Reparto MIDI';

    armarTeclado(10, 488, ANCHO - 20, 74);
    const aviso = el('div', 'aviso', 'Los sliders mueven los tones activos. PALETTE mueve el último parámetro que tocaste, un tone por slider. Con Shift, más fino.');
    fijar(aviso, 6, 566, ANCHO - 12, 22);
    mock.append(aviso);
  }

  // ---- Galería de componentes del documento ----

  function teclaVitrina(texto, o = {}) {
    const t = el('div', 'tecla g-boton' + (o.luz != null ? ' conluz' : '') + (o.extra ? ' ' + o.extra : ''));
    t.style.position = 'relative';
    if (o.w) t.style.width = o.w + 'px';
    if (o.h) t.style.height = o.h + 'px';
    if (o.luz != null) t.append(el('i', 'led' + (o.luz ? '' : ' off')));
    t.append(el('span', null, texto));
    return t;
  }

  function armarGaleria() {
    for (const v of $$('.vitrina[data-pieza]')) {
      const pieza = v.dataset.pieza;
      if (pieza === 'boton') {
        v.append(teclaVitrina('Write'), teclaVitrina('Write', { extra: 'g-hover' }), teclaVitrina('Write', { extra: 'g-press' }));
      } else if (pieza === 'botonluz') {
        v.append(teclaVitrina('A', { luz: true, w: 54 }), teclaVitrina('B', { luz: false, w: 54 }));
      } else if (pieza === 'botonlcd') {
        const c1 = teclaVitrina('LCD', { extra: 'lcd', w: 52 });
        const c2 = teclaVitrina('LCD', { extra: 'lcd', w: 52 });
        const c3 = teclaVitrina('LCD', { extra: 'lcd', w: 52 });
        [['--lcd-bg1', '#8fae62', '--lcd-bg2', '#6f914d', '--lcd-ink', '#0a1806'],
         ['--lcd-bg1', '#1e4796', '--lcd-bg2', '#122c6b', '--lcd-ink', '#dfeaff']].forEach((par, i) => {
          for (let k = 0; k < par.length; k += 2) (i ? c3 : c2).style.setProperty(par[k], par[k + 1]);
        });
        v.append(c1, c2, c3);
      } else if (pieza === 'slider') {
        const holder = el('div', 'g-holder');
        holder.style.width = '40px';
        crearSlider(holder, 6, 2, 27, 138, 'Cutoff', 0.77, { local: true });
        v.append(holder);
      } else if (pieza === 'perilla') {
        const k = el('div', 'g-knob perilla-caja');
        k.append(el('div', 'aguja'));
        v.append(k);
      } else if (pieza === 'sinfin') {
        const s = el('div', 'sinfin-caja perilla-caja');
        s.style.position = 'relative'; s.style.left = '0'; s.style.top = '0';
        const a = el('div', 'aguja');
        a.style.setProperty('--grados', 55);
        s.append(a); v.append(s);
      } else if (pieza === 'led') {
        v.append(el('i', 'led grande'), el('i', 'led grande off'));
      } else if (pieza === 'lcd') {
        const l = el('div', 'g-lcd');
        l.append(el('canvas'));
        v.append(l);
      } else if (pieza === 'flechas') {
        const g = el('div', 'g-flechas');
        [['arriba', 28, 0, 54, 22], ['izquierda', 0, 28, 26, 26], ['derecha', 84, 28, 26, 26], ['abajo', 28, 60, 54, 22]]
          .forEach(([dir, x, y, w, h]) => {
            const f = el('div', 'tecla-flecha ' + dir);
            fijar(f, x, y, w, h);
            g.append(f);
          });
        v.append(g);
      } else if (pieza === 'digitos') {
        const d = el('div', 'digitos g-dig');
        d.style.position = 'relative'; d.style.left = '0'; d.style.top = '0';
        const vi = el('div', 'vidrio'); vi.append(el('canvas'));
        d.append(vi); v.append(d);
      } else if (pieza === 'teclado') {
        const t = el('div', 'g-teclas');
        const negrasTras = [true, true, false, true, true, true, false]; // C D E F G A B
        for (let i = 0; i < 7; i++) {
          const b = el('div', 'g-tecla-b' + (i === 0 ? ' pulsada' : ''));
          t.append(b);
          if (negrasTras[i]) t.append(el('div', 'g-tecla-n'));
        }
        v.append(t);
      }
    }
  }

  // ---- Tema, escala, controles del documento ----

  const COLORES = ['naranja', 'verde', 'azul'];

  function redibujar() {
    const dig = $('#cv-digitos');
    if (dig) dibujarDigitos(dig, [SEGUNO, SEGUNO]);
    const pant = $('#cv-pantallas');
    if (pant) dibujarLcd(pant, ['Patch   A-11  Garyware', 'JD-800  Patch 01', 'Tone 1  Internal', 'Cutoff 96 Res 38'], { cursor: 54 });
    const glcd = $('.g-lcd canvas');
    if (glcd) dibujarLcd(glcd, ['Garyware  v1.0', 'GB-800  Panel '], { panes: [{ desde: 0, letras: 14 }] });
    const gdig = $('.g-dig canvas');
    if (gdig) dibujarDigitos(gdig, [0b0111111, 0b1111111]); // "80"
  }

  function aplicarTema(color) {
    if (!COLORES.includes(color)) color = 'naranja';
    mock.dataset.tema = color;
    $$('.lcd-pastillas button').forEach(b => b.classList.toggle('on', b.dataset.color === color));
    redibujar();
  }

  function ajustarEscala() {
    const caja = $('#caja');
    if (!caja) return;
    escala = caja.clientWidth / ANCHO;
    const interior = $('#escala');
    interior.style.transform = 'scale(' + escala + ')';
    caja.style.height = Math.round(ALTO * escala) + 'px';
  }

  function armarControlesDocumento() {
    $$('.lcd-pastillas button').forEach(b => b.addEventListener('click', () => aplicarTema(b.dataset.color)));
    const btn = $('#btn-lcd');
    if (btn) btn.addEventListener('click', () => {
      const i = COLORES.indexOf(mock.dataset.tema || 'naranja');
      aplicarTema(COLORES[(i + 1) % COLORES.length]);
    });
    const escena = $('.escena');
    const botones = $$('.botonera button[data-vista]');
    botones.forEach(b => b.addEventListener('click', () => {
      const real = b.dataset.vista === 'real';
      escena.classList.toggle('ver-real', real);
      botones.forEach(x => x.classList.toggle('activo', x === b));
      if (!real) ajustarEscala();
    }));
  }

  // ---- Arranque ----

  async function iniciar() {
    if (!mock) return;
    armarPanel();
    armarGaleria();
    armarControlesDocumento();
    const pedido = new URLSearchParams(location.search).get('tema');
    aplicarTema(COLORES.includes(pedido) ? pedido : 'naranja');
    ajustarEscala();
    const caja = $('#caja');
    if (window.ResizeObserver && caja) new ResizeObserver(ajustarEscala).observe(caja);
    else window.addEventListener('resize', ajustarEscala);
    try { await document.fonts.ready; } catch (e) { /* las del sistema ya están */ }
    redibujar();
    document.documentElement.dataset.listo = '1';
  }

  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', iniciar);
  else iniciar();
})();
