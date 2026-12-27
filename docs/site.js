/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR) */
'use strict';
const raiz = document.documentElement, calmo = matchMedia('(prefers-reduced-motion: reduce)').matches;
const lingua = l => { raiz.dataset.l = l; raiz.lang = l === 'pt' ? 'pt-BR' : 'en'; };
document.querySelectorAll('.lingua button').forEach(b => b.onclick = () => { lingua(b.dataset.l); try { localStorage.l = b.dataset.l; } catch {} });

/* as abas: o traco acompanha a parte da pagina */
const abas = [...document.querySelectorAll('.abas a[href^="#"]')], traco = document.querySelector('.abas i'), partes = abas.map(a => document.querySelector(a.hash));
let aqui = -1, larg = '';
function marcaAba() {
  const fim = innerHeight + scrollY >= raiz.scrollHeight - 4;
  let n = 0; partes.forEach((p, i) => { if (p.getBoundingClientRect().top < innerHeight * .45) n = i; }); if (fim) n = abas.length - 1;
  const a = abas[n], l = a.offsetLeft + ' ' + a.offsetWidth; if (n === aqui && l === larg) return;
  aqui = n; larg = l; abas.forEach((b, i) => { b.classList.toggle('aqui', i === n); i === n ? b.setAttribute('aria-current', 'true') : b.removeAttribute('aria-current'); });
  traco.style.transform = `translateX(${a.offsetLeft}px) scaleX(${a.offsetWidth})`;
}

/* os videos so tocam na tela */
const olha = new IntersectionObserver(es => es.forEach(e => e.isIntersecting && !calmo ? e.target.play().catch(() => {}) : e.target.pause()), {rootMargin: '100px'});
document.querySelectorAll('video').forEach(v => olha.observe(v));

/* o visor (medidas da marca, em fracao da largura dele) */
const NS = 'http://www.w3.org/2000/svg', chegada = document.querySelector('.chegada'), svg = document.querySelector('.palco svg');
const $ = id => document.getElementById(id), frase = document.querySelector('.frase'), topo = document.querySelector('header');
const H = .57, RA = .228, DX = .233, R = .157, PR = .046, DENTRO = .071;
const por = (e, o) => { for (const k in o) e.setAttribute(k, o[k]); };
const dist = (x, y) => { const a = Math.abs(x) - (.5 - RA), b = Math.abs(y) - (H / 2 - RA); return Math.hypot(Math.max(a, 0), Math.max(b, 0)) + Math.min(Math.max(a, b), 0) - RA; };
{ let ac = 1, px = 0, py = 0;
  for (let i = 0; i < 2880; i++) {
    const a = 2 * Math.PI * i / 2880; let lo = 0, hi = 1;
    for (let k = 0; k < 20; k++) { const m = (lo + hi) / 2; dist(Math.cos(a) * m, Math.sin(a) * m) < .032 ? lo = m : hi = m; }
    const x = Math.cos(a) * lo, y = Math.sin(a) * lo; if (i) ac += Math.hypot(x - px, y - py); px = x; py = y;
    if (ac < .03) continue; ac = 0;
    const d = Math.abs(Math.atan2(Math.sin(a - 2.1), Math.cos(a - 2.1))); if (d > 1.6) continue;
    const c = document.createElementNS(NS, 'circle');
    por(c, {cx: x, cy: y, r: .01, opacity: .75 * (1 - .9 * Math.pow(Math.max(0, (d / 1.6 - .35) / .65), 1.3))}); $('pontos').append(c);
  } }
let alvo = [0, 0], olhar = [0, 0], pisca = 1, piscou = 0, proxima = 2600, andando = 0;
function quadro(t) {
  marcaAba();
  topo.classList.toggle('solto', scrollY > 40);
  const naTela = scrollY < chegada.offsetHeight; chegada.classList.toggle('longe', !naTela);
  if (naTela) {
    /* no celular o visor ocupa o espaco livre entre o menu e o texto */
    const W = svg.clientWidth, A = svg.clientHeight, pe = W < 820 && W < A * 1.6, teto = topo.offsetHeight, livre = frase.offsetTop - teto;
    const w = pe ? Math.min(W * .86, 420, livre / .68) : Math.min(W * .45, A * .92);
    const cx = pe ? W / 2 : W * .722, cy = pe ? teto + livre / 2 : Math.max(A * .47, teto + w * .31 + 10);
    if (!calmo && t > proxima) { piscou = t; proxima = t + 3200 + Math.random() * 3000; }
    const k = (t - piscou) / 190; pisca = piscou && k < 1 ? Math.abs(1 - 2 * k) : 1;
    olhar = olhar.map((v, i) => v + (alvo[i] - v) * .12);
    const r = R * w, d = DX * w, ry = r * Math.max(.04, pisca);
    por(svg, {viewBox: `0 0 ${W} ${A}`}); por($('visor'), {transform: `translate(${cx} ${cy}) scale(${w})`});
    ['e0', 'e1'].forEach((id, i) => por($(id), {cx: cx + (i ? d : -d), cy, rx: r, ry}));
    ['p0', 'p1'].forEach((id, i) => por($(id), {cx: cx + (i ? 1 : -1) * (d - DENTRO * w) + olhar[0] * w * .05, cy: cy + olhar[1] * w * .05, rx: PR * w, ry: PR * w * pisca}));
  }
  andando = requestAnimationFrame(quadro);
}
/* todo visor da pagina olha para o ponteiro */
const olhos = [...document.querySelectorAll('.olha')].map(o => [o, o.querySelector('.pupilas')]);
addEventListener('pointermove', e => olhos.forEach(([o, p]) => {
  const c = o.getBoundingClientRect(), x = e.clientX - c.left - c.width / 2, y = e.clientY - c.top - c.height / 2, m = Math.hypot(x, y) || 1, f = 58 * Math.min(1, m / 260);
  p.style.transform = `translate(${x / m * f}px,${y / m * f}px)`;
}), {passive: true});
addEventListener('pointermove', e => { alvo = [(e.clientX / innerWidth - .7) * 1.6, (e.clientY / innerHeight - .44) * 1.6].map(v => Math.max(-1, Math.min(1, v))); }, {passive: true});
requestAnimationFrame(quadro);
