/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR) */
'use strict';
/* os formularios: a resposta vai para a mesma pasta privada dos relatos do app */
{
  const RECEBE = 'https://script.google.com/macros/s/AKfycbxPQfUwnkrrIdwOt37uzPZd6ubCAHB7pKQlWVfoTyhunvEVxT3hBNxtr3cX9TwHc4WY2Q/exec', pt = () => document.documentElement.dataset.l === 'pt';
  const f = document.querySelector('.ficha'), aviso = f.querySelector('.aviso'), botao = f.querySelector('button'), testou = f.querySelector('.testou');
  const dicas = () => f.querySelectorAll('[data-pt]').forEach(c => c.placeholder = c.dataset[pt() ? 'pt' : 'en']);
  dicas(); new MutationObserver(dicas).observe(document.documentElement, {attributes: true, attributeFilter: ['data-l']});
  /* quem so quer pedir um jogo nao precisa dizer Quest, sistema e conexao */
  const mostra = () => {
    const v = f.elements.Result.value, some = !v || v === 'Not tried, I want it';
    testou.hidden = some; testou.querySelectorAll('input').forEach(c => c.disabled = some);
  };
  if (testou) { mostra(); f.addEventListener('change', mostra); }
  const pedir = document.getElementById('pedir');
  if (pedir) pedir.addEventListener('click', () => { f.elements.Game.value = document.getElementById('busca').value.trim(); });
  f.addEventListener('submit', async e => {
    e.preventDefault();
    const linhas = ['NexoVR report', 'Site: ' + f.dataset.tipo, 'Language: ' + (pt() ? 'pt' : 'en')], dados = new FormData(f);
    if (dados.get('website')) return;
    for (const n of new Set(dados.keys())) { const v = dados.getAll(n).map(x => x.trim()).filter(Boolean).join(', '); if (v && n !== 'website') linhas.push(n + ': ' + v); }
    botao.disabled = true; aviso.className = 'aviso'; aviso.textContent = pt() ? 'Enviando…' : 'Sending…';
    let r = '';
    try { r = (await (await fetch(RECEBE, {method: 'POST', body: linhas.join('\n'), signal: AbortSignal.timeout(30000)})).text()).trim(); } catch {}
    botao.disabled = false; aviso.textContent = '';
    if (r.startsWith('OK ')) {
      const ok = document.querySelector('.pronto'); ok.querySelector('strong').textContent = r.slice(3, 12);
      f.hidden = true; ok.hidden = false; ok.focus({preventScroll: true}); ok.scrollIntoView({block: 'center'});
    } else {
      aviso.className = 'aviso erro';
      aviso.textContent = r === 'CHEIO' ? (pt() ? 'Recebemos muitas respostas hoje. Tente amanhã.' : 'We got a lot of answers today. Please try tomorrow.')
        : (pt() ? 'Não foi possível enviar. O que você escreveu continua aqui: tente de novo.' : 'Could not send it. What you wrote is still here: please try again.');
    }
  });
}
