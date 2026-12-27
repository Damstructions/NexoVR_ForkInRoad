/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * Recebe os relatos do app (Google Apps Script) e guarda cada um como arquivo de texto numa pasta privada do Drive.
 * So recebe: por este endereco nao da para ler nada. A permissao drive.file so alcanca o que este programa criou. */
const PASTA = 'NexoVR relatos';
const MAIOR = 600 * 1024;   // letras por relato
const POR_DIA = 300;        // relatos por dia, somando todo mundo
const LETRAS = '23456789ABCDEFGHJKLMNPQRSTUVWXYZ';

function doPost(e) {
  const t = e && e.postData ? String(e.postData.contents || '') : '';
  if (!t.startsWith('NexoVR report\n') || t.length > MAIOR) return dizer('NAO');
  const trava = LockService.getScriptLock();
  if (!trava.tryLock(20000)) return dizer('CHEIO');
  try {
    const p = PropertiesService.getScriptProperties();
    const agora = new Date();
    const hoje = Utilities.formatDate(agora, 'America/Sao_Paulo', 'yyyy-MM-dd');
    const n = p.getProperty('dia') === hoje ? Number(p.getProperty('n')) : 0;
    if (n >= POR_DIA) return dizer('CHEIO');
    let codigo = '';
    for (let i = 0; i < 4; i++) codigo += LETRAS[Math.floor(Math.random() * LETRAS.length)];
    const nome = hoje + ' ' + Utilities.formatDate(agora, 'America/Sao_Paulo', 'HH-mm') + ' ' + codigo + '.txt';
    Drive.Files.create({ name: nome, parents: [pasta(p)] }, Utilities.newBlob(t, 'text/plain', nome));
    p.setProperties({ dia: hoje, n: String(n + 1) });
    return dizer('OK ' + codigo);
  } catch (erro) {
    console.error(erro);
    return dizer('ERRO');
  } finally {
    trava.releaseLock();
  }
}

function pasta(p) {
  let id = p.getProperty('pasta');
  if (!id) {
    id = Drive.Files.create({ name: PASTA, mimeType: 'application/vnd.google-apps.folder' }).id;
    p.setProperty('pasta', id);
  }
  return id;
}

function dizer(t) { return ContentService.createTextOutput(t); }

// rodar uma vez no editor: pede a permissao e cria a pasta
function preparar() { console.log('pasta pronta: ' + (pasta(PropertiesService.getScriptProperties()) ? 'sim' : 'nao')); }
