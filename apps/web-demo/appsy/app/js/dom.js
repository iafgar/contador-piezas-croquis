import { escapeHtml } from './util.js';

export const $ = (sel, root = document) => root.querySelector(sel);
export const $$ = (sel, root = document) => Array.from(root.querySelectorAll(sel));

const modalStack = [];

export function el(tag, attrs = {}, ...children) {
  const node = document.createElement(tag);
  for (const [key, value] of Object.entries(attrs || {})) {
    if (value == null || value === false) continue;
    if (key === 'class' || key === 'className') {
      node.className = value;
    } else if (key === 'dataset') {
      Object.assign(node.dataset, value);
    } else if (key === 'style' && typeof value === 'object') {
      Object.assign(node.style, value);
    } else if (key === 'html') {
      node.innerHTML = value;
    } else if (key === 'text') {
      node.textContent = value;
    } else if (key.startsWith('on') && typeof value === 'function') {
      node.addEventListener(key.slice(2).toLowerCase(), value);
    } else if (key in node && key !== 'list' && key !== 'form') {
      node[key] = value;
    } else {
      node.setAttribute(key, value);
    }
  }
  for (const child of children.flat(Infinity)) {
    if (child == null || child === false) continue;
    node.append(child.nodeType ? child : document.createTextNode(String(child)));
  }
  return node;
}

export function clear(node) {
  while (node.firstChild) node.removeChild(node.firstChild);
}

export function toast(message, type = 'info', ms = 3600) {
  const root = document.getElementById('toast-root');
  if (!root) return;
  const item = el('div', { class: `toast ${type}` }, el('span', { class: 'toast-dot' }), el('span', { class: 'toast-text' }, message));
  root.append(item);
  requestAnimationFrame(() => item.classList.add('show'));
  setTimeout(() => {
    item.classList.remove('show');
    setTimeout(() => item.remove(), 220);
  }, ms);
}

export function openModal({ title, body, actions = [], wide = false, onClose = null, className = '' }) {
  const root = document.getElementById('modal-root');
  const backdrop = el('div', { class: 'modal-backdrop' });
  const card = el('div', { class: `modal ${wide ? 'wide' : ''} ${className}`.trim() });
  const bodyWrap = el('div', { class: 'modal-body' });
  if (typeof body === 'string') bodyWrap.innerHTML = body;
  else if (body) bodyWrap.append(body);

  let closed = false;
  const close = (result) => {
    if (closed) return;
    closed = true;
    const index = modalStack.indexOf(close);
    if (index >= 0) modalStack.splice(index, 1);
    backdrop.remove();
    document.removeEventListener('keydown', onKey);
    if (onClose) onClose(result);
  };
  modalStack.push(close);

  const onKey = (event) => {
    if (modalStack[modalStack.length - 1] !== close) return;
    if (event.key === 'Escape') {
      event.preventDefault();
      close();
    }
  };

  const head = el('div', { class: 'modal-head' },
    el('h3', {}, title || ''),
    el('button', { class: 'modal-x', type: 'button', 'aria-label': 'Cerrar', onclick: () => close() }, '×')
  );

  const foot = el('div', { class: 'modal-foot' });
  for (const action of actions) {
    const button = el('button', {
      type: 'button',
      class: `btn ${action.kind || ''}`.trim(),
      onclick: () => {
        const keepOpen = action.onClick ? action.onClick(close) : undefined;
        if (keepOpen !== false && action.autoClose !== false) close();
      }
    }, action.label);
    if (action.id) button.id = action.id;
    foot.append(button);
  }

  card.append(head, bodyWrap);
  if (actions.length) card.append(foot);
  backdrop.append(card);
  backdrop.addEventListener('pointerdown', (event) => {
    if (event.target === backdrop) close();
  });
  root.append(backdrop);
  document.addEventListener('keydown', onKey);

  return { close, card, body: bodyWrap };
}

export function alertDialog(message, { title = 'Aviso', label = 'Entendido' } = {}) {
  return new Promise((resolve) => {
    let done = false;
    openModal({
      title,
      body: el('p', { class: 'modal-text' }, message),
      actions: [{ label, kind: 'primary', onClick: () => { done = true; resolve(); } }],
      onClose: () => { if (!done) resolve(); }
    });
  });
}

export function confirmDialog(message, {
  title = 'Confirmar',
  confirmLabel = 'Aceptar',
  cancelLabel = 'Cancelar',
  kind = 'primary'
} = {}) {
  return new Promise((resolve) => {
    let done = false;
    openModal({
      title,
      body: el('p', { class: 'modal-text' }, message),
      actions: [
        { label: cancelLabel, kind: 'ghost', onClick: () => { done = true; resolve(false); } },
        { label: confirmLabel, kind, onClick: () => { done = true; resolve(true); } }
      ],
      onClose: () => { if (!done) resolve(false); }
    });
  });
}

export function askText({ title = 'Nombre', label = 'Nombre', value = '', placeholder = '', confirmLabel = 'Guardar' } = {}) {
  return new Promise((resolve) => {
    let done = false;
    const input = el('input', { class: 'input', type: 'text', value, placeholder });
    const body = el('label', { class: 'field' }, el('span', {}, label), input);
    const modal = openModal({
      title,
      body,
      actions: [
        { label: 'Cancelar', kind: 'ghost', onClick: () => { done = true; resolve(null); } },
        {
          label: confirmLabel, kind: 'primary', onClick: () => {
            const text = input.value.trim();
            if (!text) { input.focus(); return false; }
            done = true;
            resolve(text);
          }
        }
      ],
      onClose: () => { if (!done) resolve(null); }
    });
    setTimeout(() => { input.focus(); input.select(); }, 30);
    input.addEventListener('keydown', (event) => {
      if (event.key === 'Enter') {
        event.preventDefault();
        const text = input.value.trim();
        if (text) { done = true; resolve(text); modal.close(); }
      }
    });
  });
}

export function askNumber({ title = 'Valor', label = 'Valor', value = '', min = 0, step = '0.01', unit = '', confirmLabel = 'Aceptar' } = {}) {
  return new Promise((resolve) => {
    let done = false;
    const input = el('input', { class: 'input', type: 'number', value, min, step });
    const body = el('label', { class: 'field' },
      el('span', {}, label + (unit ? ` (${unit})` : '')),
      input
    );
    const modal = openModal({
      title,
      body,
      actions: [
        { label: 'Cancelar', kind: 'ghost', onClick: () => { done = true; resolve(null); } },
        {
          label: confirmLabel, kind: 'primary', onClick: () => {
            const n = Number(input.value);
            if (!Number.isFinite(n) || n <= min) { input.focus(); return false; }
            done = true;
            resolve(n);
          }
        }
      ],
      onClose: () => { if (!done) resolve(null); }
    });
    setTimeout(() => { input.focus(); input.select(); }, 30);
    input.addEventListener('keydown', (event) => {
      if (event.key === 'Enter') {
        event.preventDefault();
        const n = Number(input.value);
        if (Number.isFinite(n) && n > min) { done = true; resolve(n); modal.close(); }
      }
    });
  });
}

export function busyButton(button, busy, busyLabel = 'Procesando…') {
  if (!button) return;
  if (busy) {
    button.dataset.prevLabel = button.textContent;
    button.textContent = busyLabel;
    button.disabled = true;
    button.classList.add('busy');
  } else {
    button.textContent = button.dataset.prevLabel || button.textContent;
    button.disabled = false;
    button.classList.remove('busy');
  }
}
