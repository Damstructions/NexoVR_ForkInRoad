/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR) */
'use strict';
const raiz = document.documentElement;
document.querySelectorAll('.lingua button').forEach(b => b.onclick = () => {
  const l = b.dataset.l; raiz.dataset.l = l; raiz.lang = l === 'pt' ? 'pt-BR' : 'en'; traca(); dica(); try { localStorage.l = l; } catch {}
});
/* o traco embaixo da aba desta pagina */
const aba = document.querySelector('.abas .aqui'), traco = document.querySelector('.abas i');
function traca() { traco.style.transform = `translateX(${aba.offsetLeft}px) scaleX(${aba.offsetWidth})`; }
traca(); new ResizeObserver(traca).observe(document.querySelector('.abas')); new ResizeObserver(traca).observe(document.body); document.fonts.ready.then(traca);
/* os visores olham para o ponteiro */
const olhos = [...document.querySelectorAll('.olha')].map(o => [o, o.querySelector('.pupilas')]);
addEventListener('pointermove', e => olhos.forEach(([o, p]) => {
  const c = o.getBoundingClientRect(), x = e.clientX - c.left - c.width / 2, y = e.clientY - c.top - c.height / 2, m = Math.hypot(x, y) || 1, f = 58 * Math.min(1, m / 260);
  p.style.transform = `translate(${x / m * f}px,${y / m * f}px)`;
}), {passive: true});
/* a versao que esta na tela, na lista ao lado */
const lista = [...document.querySelectorAll('.versoes a')], partes = lista.map(a => document.getElementById(a.hash.slice(1)));
function marca() { let n = 0; partes.forEach((p, i) => { if (p.getBoundingClientRect().top < innerHeight * .4) n = i; }); if (innerHeight + scrollY >= raiz.scrollHeight - 4) n = lista.length - 1; lista.forEach((a, i) => a.classList.toggle('aqui', i === n)); }
marca(); addEventListener('scroll', marca, {passive: true});
/* a busca de jogos */
const busca = document.getElementById('busca'), limpo = t => t.toLowerCase().normalize('NFD').replace(/[^a-z0-9 ]/g, '');
function dica() { if (busca) busca.placeholder = busca.dataset[raiz.dataset.l]; }
dica();
if (busca) busca.oninput = () => {
  const p = limpo(busca.value).split(' ').filter(Boolean); let n = 0;
  document.querySelectorAll('.grupo').forEach(g => {
    let m = 0; g.querySelectorAll('li').forEach(c => { c.hidden = !p.every(x => limpo(c.dataset.n).includes(x)); m += !c.hidden; });
    g.hidden = !m; n += m;
  });
  document.querySelector('.vazio').hidden = n > 0;
};
