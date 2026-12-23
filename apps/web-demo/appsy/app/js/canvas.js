import {
  state, getCroquis, getPieza, getImage, selectPieza, addPiece, setCalibracion,
  finalizePieceGeometry, deletePiece, scheduleSave, notify, hasRequired
} from './core.js';
import { $, el, toast, confirmDialog, askNumber } from './dom.js';
import {
  clamp, pointInPolygon, polygonCentroid, bboxOf, normalizeKey, hitTestHandles, polygonArea
} from './util.js';

let canvas = null;
let ctx = null;
let shell = null;
let markerLayer = null;
let emptyState = null;
let badge = null;
let dpr = 1;
let viewW = 800;
let viewH = 600;

let spaceDown = false;
let panning = null;
let vertexDrag = null;
const loadingAssets = new Set();

export function initCanvas() {
  canvas = $('#view');
  ctx = canvas.getContext('2d');
  shell = $('#canvas-shell');
  markerLayer = $('#marker-layer');
  emptyState = $('#canvas-empty');
  badge = $('#canvas-badge');

  const resize = () => {
    const rect = shell.getBoundingClientRect();
    viewW = Math.max(1, rect.width);
    viewH = Math.max(1, rect.height);
    dpr = Math.min(2, window.devicePixelRatio || 1);
    canvas.width = Math.max(1, Math.floor(viewW * dpr));
    canvas.height = Math.max(1, Math.floor(viewH * dpr));
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    if (!state.view.ready && getCroquis()) fitView(false);
    renderCanvas();
  };

  new ResizeObserver(resize).observe(shell);
  resize();

  canvas.addEventListener('pointerdown', onPointerDown);
  canvas.addEventListener('pointermove', onPointerMove);
  canvas.addEventListener('pointerup', onPointerUp);
  canvas.addEventListener('pointercancel', onPointerUp);
  canvas.addEventListener('dblclick', onDoubleClick);
  canvas.addEventListener('wheel', onWheel, { passive: false });
  canvas.addEventListener('auxclick', (event) => { if (event.button === 1) event.preventDefault(); });
  canvas.addEventListener('contextmenu', (event) => { if (panning) event.preventDefault(); });

  document.addEventListener('keydown', onKeyDown);
  document.addEventListener('keyup', onKeyUp);

  updateCursor();
}

export function renderCanvas() {
  updateCursor();
  drawScene(true);
}

function drawScene(rebuildMarkers) {
  if (!ctx) return;
  const croquis = getCroquis();

  if (!croquis) {
    emptyState?.classList.add('show');
    markerLayer.innerHTML = '';
    ctx.clearRect(0, 0, viewW, viewH);
    badge.textContent = '';
    return;
  }

  emptyState?.classList.remove('show');

  const img = state.images.get(croquis.assetId);
  if (!img) {
    markerLayer.innerHTML = '';
    ctx.clearRect(0, 0, viewW, viewH);
    ctx.fillStyle = 'rgba(143, 162, 196, .8)';
    ctx.font = '13px "Segoe UI", sans-serif';
    ctx.textAlign = 'center';
    ctx.fillText('Cargando croquis…', viewW / 2, viewH / 2);
    ctx.textAlign = 'start';
    if (!loadingAssets.has(croquis.assetId)) {
      loadingAssets.add(croquis.assetId);
      getImage(croquis.assetId)
        .catch((error) => toast(`No se pudo cargar la imagen: ${error.message}`, 'error'))
        .finally(() => { loadingAssets.delete(croquis.assetId); notify(); });
    }
    badge.textContent = '';
    return;
  }

  if (!state.view.ready) fitView(false);

  const view = state.view;
  const crop = croquis.crop;
  const dest = {
    x: view.x,
    y: view.y,
    w: crop.w * view.scale,
    h: crop.h * view.scale
  };

  ctx.clearRect(0, 0, viewW, viewH);

  // Page and image.
  ctx.save();
  ctx.shadowColor = 'rgba(0, 0, 0, .55)';
  ctx.shadowBlur = 30;
  ctx.shadowOffsetY = 12;
  ctx.fillStyle = '#ffffff';
  ctx.fillRect(dest.x, dest.y, dest.w, dest.h);
  ctx.restore();
  ctx.imageSmoothingQuality = 'high';
  ctx.drawImage(img, crop.x, crop.y, crop.w, crop.h, dest.x, dest.y, dest.w, dest.h);
  ctx.strokeStyle = 'rgba(148, 163, 184, .35)';
  ctx.lineWidth = 1;
  ctx.strokeRect(dest.x + .5, dest.y + .5, dest.w - 1, dest.h - 1);

  drawCalibration(croquis);
  drawPieces(croquis);
  drawMarkerLeaders(croquis);
  drawDraft();
  updateBadge(croquis);

  if (rebuildMarkers) renderMarkers(croquis);
}

/* ------------------------------------------------------------------ */
/* Drawing                                                            */
/* ------------------------------------------------------------------ */

function toScreen(point) {
  return {
    x: state.view.x + point.x * state.view.scale,
    y: state.view.y + point.y * state.view.scale
  };
}

export function screenToImage(clientX, clientY) {
  const rect = canvas.getBoundingClientRect();
  return {
    x: (clientX - rect.left - state.view.x) / state.view.scale,
    y: (clientY - rect.top - state.view.y) / state.view.scale
  };
}

function pointInView(clientX, clientY) {
  const rect = shell.getBoundingClientRect();
  return clientX >= rect.left && clientX <= rect.right && clientY >= rect.top && clientY <= rect.bottom;
}

function drawPieces(croquis) {
  const selectedId = state.sel.piezaId;
  const pieces = croquis.piezas;

  for (const pieza of pieces) {
    if (pieza.id === selectedId) continue;
    drawPiece(pieza, false);
  }
  const selected = pieces.find((pieza) => pieza.id === selectedId);
  if (selected) drawPiece(selected, true);
}

function drawPiece(pieza, selected) {
  const poly = pieza.polygon.map(toScreen);
  if (!poly.length) return;

  ctx.save();
  ctx.beginPath();
  poly.forEach((point, index) => index ? ctx.lineTo(point.x, point.y) : ctx.moveTo(point.x, point.y));
  ctx.closePath();

  const complete = hasRequired(pieza);
  if (!pieza.placed) {
    ctx.fillStyle = 'rgba(251, 191, 36, .07)';
    ctx.strokeStyle = pieza.id === state.sel.piezaId ? '#fde68a' : 'rgba(245, 158, 11, .8)';
    ctx.lineWidth = selected ? 2.4 : 1.4;
    ctx.setLineDash(selected ? [] : [6, 4]);
  } else if (!complete) {
    ctx.fillStyle = 'rgba(251, 113, 133, .10)';
    ctx.strokeStyle = selected ? '#fecdd3' : 'rgba(251, 113, 133, .85)';
    ctx.lineWidth = selected ? 2.6 : 1.7;
    ctx.setLineDash([]);
  } else {
    ctx.fillStyle = 'rgba(56, 189, 248, .09)';
    ctx.strokeStyle = selected ? '#7dd3fc' : 'rgba(56, 189, 248, .8)';
    ctx.lineWidth = selected ? 2.6 : 1.6;
    ctx.setLineDash([]);
  }
  ctx.fill();
  ctx.stroke();
  ctx.restore();

  if (selected) {
    ctx.save();
    poly.forEach((point) => {
      ctx.beginPath();
      ctx.arc(point.x, point.y, 5.2, 0, Math.PI * 2);
      ctx.fillStyle = '#f8fafc';
      ctx.fill();
      ctx.lineWidth = 2;
      ctx.strokeStyle = '#0ea5e9';
      ctx.stroke();
    });
    ctx.restore();
  }

  const label = String(pieza.clave || '').trim();
  if (label && state.view.scale > 0.32) {
    const center = polygonCentroid(pieza.polygon);
    const screen = toScreen(center);
    drawLabel(screen.x, screen.y, label, pieza.placed ? (hasRequired(pieza) ? '#0f3b55' : '#5b1a25') : '#5a3c05', pieza.placed ? 'rgba(255,255,255,.82)' : 'rgba(255,255,255,.75)');
  }
}

function drawLabel(x, y, text, bg, fg) {
  ctx.save();
  ctx.font = '600 10px "Segoe UI", system-ui, sans-serif';
  const width = ctx.measureText(text).width + 10;
  const height = 17;
  ctx.fillStyle = bg;
  roundRect(ctx, x - width / 2, y - height / 2, width, height, 5);
  ctx.fill();
  ctx.fillStyle = fg;
  ctx.textAlign = 'center';
  ctx.textBaseline = 'middle';
  ctx.fillText(text, x, y + .5);
  ctx.restore();
}

function roundRect(context, x, y, width, height, radius) {
  const r = Math.min(radius, width / 2, height / 2);
  context.beginPath();
  context.moveTo(x + r, y);
  context.arcTo(x + width, y, x + width, y + height, r);
  context.arcTo(x + width, y + height, x, y + height, r);
  context.arcTo(x, y + height, x, y, r);
  context.arcTo(x, y, x + width, y, r);
  context.closePath();
}

function drawCalibration(croquis) {
  const cal = croquis.calibracion;
  if (!cal) return;
  const a = toScreen({ x: cal.x1, y: cal.y1 });
  const b = toScreen({ x: cal.x2, y: cal.y2 });
  ctx.save();
  ctx.strokeStyle = 'rgba(34, 211, 238, .75)';
  ctx.lineWidth = 1.5;
  ctx.setLineDash([6, 5]);
  ctx.beginPath();
  ctx.moveTo(a.x, a.y);
  ctx.lineTo(b.x, b.y);
  ctx.stroke();
  ctx.setLineDash([]);
  for (const p of [a, b]) {
    ctx.beginPath();
    ctx.arc(p.x, p.y, 3.5, 0, Math.PI * 2);
    ctx.fillStyle = '#22d3ee';
    ctx.fill();
  }
  const mid = { x: (a.x + b.x) / 2, y: (a.y + b.y) / 2 };
  drawLabel(mid.x, mid.y - 12, `${cal.real} m`, 'rgba(8, 51, 68, .9)', '#a5f3fc');
  ctx.restore();
}

function drawMarkerLeaders(croquis) {
  ctx.save();
  ctx.setLineDash([3, 4]);
  ctx.lineWidth = 1;
  for (const pieza of croquis.piezas) {
    if (!pieza.placed || !pieza.marker) continue;
    const marker = toScreen(pieza.marker);
    const center = toScreen(polygonCentroid(pieza.polygon));
    ctx.strokeStyle = pieza.id === state.sel.piezaId ? 'rgba(56, 189, 248, .75)' : 'rgba(148, 163, 184, .45)';
    ctx.beginPath();
    ctx.moveTo(marker.x, marker.y);
    ctx.lineTo(center.x, center.y);
    ctx.stroke();
    ctx.beginPath();
    ctx.arc(marker.x, marker.y, 2.4, 0, Math.PI * 2);
    ctx.fillStyle = pieza.id === state.sel.piezaId ? '#38bdf8' : '#94a3b8';
    ctx.fill();
  }
  ctx.restore();
}

function drawDraft() {
  const croquis = getCroquis();
  if (!croquis) return;

  if (state.tool === 'polygon' && state.drawing?.points?.length) {
    const points = state.drawing.points.map(toScreen);
    const preview = state.drawing.pointer ? toScreen(state.drawing.pointer) : null;
    ctx.save();
    ctx.strokeStyle = '#38bdf8';
    ctx.lineWidth = 2;
    ctx.setLineDash([5, 4]);
    ctx.beginPath();
    points.forEach((point, index) => index ? ctx.lineTo(point.x, point.y) : ctx.moveTo(point.x, point.y));
    if (preview) ctx.lineTo(preview.x, preview.y);
    ctx.stroke();
    if (points.length > 2) {
      ctx.setLineDash([2, 4]);
      ctx.beginPath();
      ctx.moveTo(preview ? preview.x : points[points.length - 1].x, preview ? preview.y : points[points.length - 1].y);
      ctx.lineTo(points[0].x, points[0].y);
      ctx.stroke();
    }
    ctx.setLineDash([]);
    points.forEach((point) => {
      ctx.beginPath();
      ctx.arc(point.x, point.y, 4, 0, Math.PI * 2);
      ctx.fillStyle = '#f8fafc';
      ctx.fill();
      ctx.strokeStyle = '#0ea5e9';
      ctx.stroke();
    });
    ctx.restore();
  }

  if (state.tool === 'calibrate' && state.calibrationDraft?.p1) {
    const a = toScreen(state.calibrationDraft.p1);
    const b = toScreen(state.calibrationDraft.p2 || state.calibrationDraft.p1);
    ctx.save();
    ctx.strokeStyle = '#22d3ee';
    ctx.lineWidth = 1.8;
    ctx.setLineDash([7, 5]);
    ctx.beginPath();
    ctx.moveTo(a.x, a.y);
    ctx.lineTo(b.x, b.y);
    ctx.stroke();
    ctx.setLineDash([]);
    for (const point of [a, b]) {
      ctx.beginPath();
      ctx.arc(point.x, point.y, 4, 0, Math.PI * 2);
      ctx.fillStyle = '#22d3ee';
      ctx.fill();
    }
    ctx.restore();
  }
}

function updateBadge(croquis) {
  if (!badge) return;
  const counts = croquis ? {
    total: croquis.piezas.length,
    pending: croquis.piezas.filter((pieza) => !pieza.placed).length
  } : { total: 0, pending: 0 };
  const zoom = Math.round(state.view.scale * 100);
  const hint = state.tool === 'polygon'
    ? 'Clic para añadir vértices · doble clic o Enter para cerrar'
    : state.tool === 'calibrate'
      ? 'Clic en dos puntos de una cota conocida'
      : 'Arrastra para mover · rueda para zoom';
  badge.textContent = `${hint} · Zoom ${zoom}% · ${counts.total} piezas` + (counts.pending ? ` · ${counts.pending} sin ubicar` : '');
}

/* ------------------------------------------------------------------ */
/* Thumbstack markers (DOM)                                           */
/* ------------------------------------------------------------------ */

function renderMarkers(croquis) {
  if (!markerLayer) return;
  markerLayer.innerHTML = '';
  if (!croquis || !state.images.has(croquis.assetId)) return;

  const counts = new Map();
  for (const pieza of croquis.piezas) {
    const key = normalizeKey(pieza.clave);
    if (pieza.placed && key) counts.set(key, (counts.get(key) || 0) + 1);
  }

  const rect = shell.getBoundingClientRect();
  for (const pieza of croquis.piezas) {
    if (!pieza.placed || !pieza.marker) continue;
    const screen = toScreen(pieza.marker);
    if (screen.x < -160 || screen.y < -80 || screen.x > rect.width + 160 || screen.y > rect.height + 120) continue;

    const key = normalizeKey(pieza.clave);
    const stack = key ? counts.get(key) || 0 : 0;
    const node = el('div', {
      class: `thumbstack${pieza.id === state.sel.piezaId ? ' selected' : ''}${hasRequired(pieza) ? '' : ' incomplete'}${screen.y < 90 ? ' flip' : ''}`,
      dataset: { pieceId: pieza.id },
      title: `${pieza.clave || 'Sin clave'} · Est. ${pieza.numEstimacion || '—'} · Gen. ${pieza.numGenerador || '—'}`,
      style: {
        left: `${clamp(screen.x, 72, rect.width - 72)}px`,
        top: `${screen.y}px`,
        pointerEvents: state.tool === 'select' ? 'auto' : 'none'
      }
    });

    if (pieza.thumb) {
      node.append(el('img', { class: 'ts-thumb', src: pieza.thumb, alt: '' }));
    } else {
      node.append(el('div', { class: 'ts-thumb ts-thumb-placeholder' }, (pieza.clave || '?').slice(0, 2).toUpperCase()));
    }

    const main = el('div', { class: 'ts-main' },
      el('div', { class: 'ts-title' }, pieza.clave || 'Sin clave'),
      el('div', { class: 'ts-sub' }, `Est. ${pieza.numEstimacion || '—'}${hasRequired(pieza) ? '' : ' · falta'}`)
    );
    node.append(main);

    if (stack > 1) node.append(el('span', { class: 'ts-badge' }, `×${stack}`));
    if (!hasRequired(pieza)) node.append(el('span', { class: 'ts-warn', title: 'Faltan campos obligatorios' }, '!'));

    attachMarkerEvents(node, pieza);
    node.addEventListener('click', (event) => {
      event.stopPropagation();
      if (state.tool === 'select') selectPieza(pieza.id);
    });
    markerLayer.append(node);
  }
}

function attachMarkerEvents(node, pieza) {
  node.addEventListener('pointerdown', (event) => {
    event.stopPropagation();
    if (event.button !== 0 || state.tool !== 'select') return;
    event.preventDefault();

    const startX = event.clientX;
    const startY = event.clientY;
    let moved = false;
    try { node.setPointerCapture(event.pointerId); } catch { /* ignore */ }

    const onMove = (moveEvent) => {
      if (!moved && Math.hypot(moveEvent.clientX - startX, moveEvent.clientY - startY) > 3) moved = true;
      if (!moved) return;
      const croquis = getCroquis();
      if (!croquis) return;
      const point = screenToImage(moveEvent.clientX, moveEvent.clientY);
      pieza.marker = {
        x: clamp(point.x, 0, croquis.crop.w),
        y: clamp(point.y, 0, croquis.crop.h)
      };
      const screen = toScreen(pieza.marker);
      node.style.left = `${clamp(screen.x, 72, shell.clientWidth - 72)}px`;
      node.style.top = `${screen.y}px`;
      node.classList.toggle('flip', screen.y < 90);
      drawScene(false);
    };

    const onUp = () => {
      node.removeEventListener('pointermove', onMove);
      node.removeEventListener('pointerup', onUp);
      node.removeEventListener('pointercancel', onUp);
      try { node.releasePointerCapture(event.pointerId); } catch { /* ignore */ }
      if (moved) {
        pieza.updatedAt = Date.now();
        scheduleSave();
      }
      selectPieza(pieza.id);
    };

    node.addEventListener('pointermove', onMove);
    node.addEventListener('pointerup', onUp);
    node.addEventListener('pointercancel', onUp);
  });
}

/* ------------------------------------------------------------------ */
/* Interaction                                                        */
/* ------------------------------------------------------------------ */

function onPointerDown(event) {
  const croquis = getCroquis();
  if (!croquis) return;
  if (event.button === 2) return;

  if (event.button === 1 || spaceDown) {
    startPan(event);
    return;
  }

  if (state.tool === 'polygon') {
    event.preventDefault();
    const point = clampPoint(screenToImage(event.clientX, event.clientY), croquis);
    if (!state.drawing) state.drawing = { points: [], pointer: point };
    state.drawing.points.push(point);
    state.drawing.pointer = point;
    if (state.drawing.points.length >= 3) {
      const first = state.drawing.points[0];
      if (Math.hypot(point.x - first.x, point.y - first.y) * state.view.scale < 10) {
        state.drawing.points.pop();
        finishDrawing();
        return;
      }
    }
    drawScene(false);
    return;
  }

  if (state.tool === 'calibrate') {
    event.preventDefault();
    const point = clampPoint(screenToImage(event.clientX, event.clientY), croquis);
    if (!state.calibrationDraft?.p1) {
      state.calibrationDraft = { p1: point, p2: point };
      drawScene(false);
      return;
    }
    state.calibrationDraft.p2 = point;
    completeCalibration(croquis);
    return;
  }

  // Select / vertex editing.
  const selected = getPieza();
  if (selected) {
    const handles = selected.polygon.map(toScreen);
    const index = hitTestHandles({ x: event.clientX - canvas.getBoundingClientRect().left, y: event.clientY - canvas.getBoundingClientRect().top }, handles, 10);
    if (index >= 0) {
      event.preventDefault();
      vertexDrag = {
        piezaId: selected.id,
        index,
        polygon: selected.polygon.map((point) => ({ ...point }))
      };
      try { canvas.setPointerCapture(event.pointerId); } catch { /* ignore */ }
      return;
    }
  }

  const imagePoint = screenToImage(event.clientX, event.clientY);
  let hit = null;
  for (let i = croquis.piezas.length - 1; i >= 0; i--) {
    const pieza = croquis.piezas[i];
    if (pointInPolygon(imagePoint, pieza.polygon)) { hit = pieza; break; }
  }

  if (hit) {
    selectPieza(hit.id);
  } else {
    selectPieza(null);
    startPan(event);
  }
}

function onPointerMove(event) {
  if (panning) {
    state.view.x = panning.viewX + (event.clientX - panning.startX);
    state.view.y = panning.viewY + (event.clientY - panning.startY);
    drawScene(true);
    return;
  }

  if (vertexDrag) {
    const croquis = getCroquis();
    if (!croquis) return;
    const point = clampPoint(screenToImage(event.clientX, event.clientY), croquis);
    vertexDrag.polygon[vertexDrag.index] = point;
    const found = croquis.piezas.find((pieza) => pieza.id === vertexDrag.piezaId);
    if (found) {
      found.polygon = vertexDrag.polygon.map((p) => ({ ...p }));
      found.bbox = bboxOf(found.polygon);
      drawScene(false);
    }
    return;
  }

  if (state.tool === 'polygon' && state.drawing) {
    state.drawing.pointer = clampPoint(screenToImage(event.clientX, event.clientY), getCroquis());
    drawScene(false);
    return;
  }

  if (state.tool === 'calibrate' && state.calibrationDraft?.p1) {
    state.calibrationDraft.p2 = clampPoint(screenToImage(event.clientX, event.clientY), getCroquis());
    drawScene(false);
  }
}

function onPointerUp(event) {
  if (panning) {
    panning = null;
    try { canvas.releasePointerCapture(event.pointerId); } catch { /* ignore */ }
    updateCursor();
  }
  if (vertexDrag) {
    const id = vertexDrag.piezaId;
    vertexDrag = null;
    try { canvas.releasePointerCapture(event.pointerId); } catch { /* ignore */ }
    finalizePieceGeometry(id);
  }
}

function onDoubleClick(event) {
  if (state.tool === 'polygon' && state.drawing?.points?.length) {
    event.preventDefault();
    const points = state.drawing.points;
    if (points.length >= 2) {
      const last = points[points.length - 1];
      const previous = points[points.length - 2];
      if (Math.hypot(last.x - previous.x, last.y - previous.y) * state.view.scale < 3) points.pop();
    }
    finishDrawing();
  }
}

function onWheel(event) {
  if (!getCroquis()) return;
  event.preventDefault();
  const rect = canvas.getBoundingClientRect();
  const mouseX = event.clientX - rect.left;
  const mouseY = event.clientY - rect.top;
  const oldScale = state.view.scale;
  const factor = Math.exp(-event.deltaY * 0.0012);
  const nextScale = clamp(oldScale * factor, 0.05, 8);
  if (nextScale === oldScale) return;
  const imageX = (mouseX - state.view.x) / oldScale;
  const imageY = (mouseY - state.view.y) / oldScale;
  state.view.scale = nextScale;
  state.view.x = mouseX - imageX * nextScale;
  state.view.y = mouseY - imageY * nextScale;
  drawScene(true);
}

function startPan(event) {
  panning = {
    startX: event.clientX,
    startY: event.clientY,
    viewX: state.view.x,
    viewY: state.view.y
  };
  try { canvas.setPointerCapture(event.pointerId); } catch { /* ignore */ }
  updateCursor();
}

function clampPoint(point, croquis) {
  return {
    x: clamp(point.x, 0, croquis.crop.w),
    y: clamp(point.y, 0, croquis.crop.h)
  };
}

async function finishDrawing() {
  const drawing = state.drawing;
  state.drawing = null;
  state.tool = 'select';
  if (!drawing || drawing.points.length < 3) {
    toast('Un polígono necesita al menos 3 puntos.', 'warn');
    notify();
    return;
  }
  const box = bboxOf(drawing.points);
  if (box.w < 4 || box.h < 4 || Math.abs(polygonArea(drawing.points)) < 12) {
    toast('El polígono es demasiado pequeño o está fuera del área de dibujo.', 'warn', 4200);
    notify();
    return;
  }
  await addPiece(drawing.points, 'manual');
  const created = getPieza();
  if (created?.numEstimacion && created?.numGenerador) {
    toast('Pieza creada. Se reutilizaron núm. de estimación y generador.', 'success', 4600);
  } else {
    toast('Pieza creada. Arrastra su thumbstack desde la bandeja para registrarla.', 'success', 4600);
  }
  notify();
}

async function completeCalibration(croquis) {
  const draft = state.calibrationDraft;
  if (!draft) return;
  const real = await askNumber({
    title: 'Calibrar escala',
    label: 'Distancia real entre los dos puntos',
    value: '4.30',
    min: 0.001,
    step: '0.01',
    unit: 'm'
  });
  if (real) {
    setCalibracion(croquis.id, {
      x1: draft.p1.x, y1: draft.p1.y,
      x2: draft.p2.x, y2: draft.p2.y,
      real
    });
    toast(`Escala calibrada: ${real} m. Las nuevas piezas calcularán el área automáticamente.`, 'success', 4200);
    state.tool = 'select';
  }
  state.calibrationDraft = null;
  notify();
}

function updateCursor() {
  if (!canvas) return;
  if (panning) canvas.style.cursor = 'grabbing';
  else if (spaceDown) canvas.style.cursor = 'grab';
  else if (state.tool === 'polygon' || state.tool === 'calibrate') canvas.style.cursor = 'crosshair';
  else canvas.style.cursor = 'default';
}

/* ------------------------------------------------------------------ */
/* Keyboard                                                           */
/* ------------------------------------------------------------------ */

function isTypingTarget(target) {
  if (!target) return false;
  const tag = target.tagName;
  return tag === 'INPUT' || tag === 'TEXTAREA' || tag === 'SELECT' || target.isContentEditable;
}

function onKeyDown(event) {
  if (isTypingTarget(event.target)) return;
  const croquis = getCroquis();

  if (event.code === 'Space') {
    if (!spaceDown) {
      spaceDown = true;
      updateCursor();
    }
    event.preventDefault();
    return;
  }

  if (event.key === 'Escape') {
    if (state.drawing) {
      state.drawing = null;
      state.tool = 'select';
      notify();
    } else if (state.calibrationDraft) {
      state.calibrationDraft = null;
      state.tool = 'select';
      notify();
    } else if (state.sel.piezaId) {
      selectPieza(null);
    }
    return;
  }

  if (event.key === 'Enter' && state.tool === 'polygon' && state.drawing) {
    event.preventDefault();
    finishDrawing();
    return;
  }

  if ((event.key === 'Delete' || event.key === 'Backspace') && state.sel.piezaId && !event.altKey && !event.ctrlKey) {
    event.preventDefault();
    const pieza = getPieza();
    confirmDialog(`¿Eliminar la pieza${pieza?.clave ? ` ${pieza.clave}` : ''}?`, {
      title: 'Eliminar pieza',
      confirmLabel: 'Eliminar',
      kind: 'danger'
    }).then((ok) => { if (ok) deletePiece(pieza.id); });
    return;
  }

  if (event.key === 'f' || event.key === 'F') { fitView(); return; }
  if (event.key === 'v' || event.key === 'V') { state.tool = 'select'; state.drawing = null; notify(); return; }
  if (event.key === 'p' || event.key === 'P') { state.tool = 'polygon'; state.drawing = null; notify(); return; }
  if (event.key === 'c' || event.key === 'C') { state.tool = 'calibrate'; state.calibrationDraft = null; notify(); return; }
  if (event.key === '+' || event.key === '=') { zoomBy(1.15); return; }
  if (event.key === '-') { zoomBy(1 / 1.15); return; }

  if (event.key === 'Delete' && !croquis) return;
}

function onKeyUp(event) {
  if (event.code === 'Space') {
    spaceDown = false;
    updateCursor();
  }
}

/* ------------------------------------------------------------------ */
/* Public view helpers                                                */
/* ------------------------------------------------------------------ */

export function fitView(render = true) {
  const croquis = getCroquis();
  if (!croquis) return;
  const rect = shell.getBoundingClientRect();
  const padding = 56;
  const scale = Math.min(
    (rect.width - padding * 2) / croquis.crop.w,
    (rect.height - padding * 2) / croquis.crop.h
  );
  state.view.scale = clamp(scale, 0.02, 8);
  state.view.x = (rect.width - croquis.crop.w * state.view.scale) / 2;
  state.view.y = (rect.height - croquis.crop.h * state.view.scale) / 2;
  state.view.ready = true;
  if (render) {
    drawScene(true);
    updateCursor();
  }
}

export function zoomBy(factor) {
  const croquis = getCroquis();
  if (!croquis) return;
  const oldScale = state.view.scale;
  const nextScale = clamp(oldScale * factor, 0.05, 8);
  const centerX = viewW / 2;
  const centerY = viewH / 2;
  const imageX = (centerX - state.view.x) / oldScale;
  const imageY = (centerY - state.view.y) / oldScale;
  state.view.scale = nextScale;
  state.view.x = centerX - imageX * nextScale;
  state.view.y = centerY - imageY * nextScale;
  drawScene(true);
}

export function isOverCanvas(clientX, clientY) {
  return pointInView(clientX, clientY);
}
