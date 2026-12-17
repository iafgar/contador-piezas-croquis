import {
  state, getCroquis, getEdificio, getPlanta, currentPlanta, setCue,
  deletePlanta, updatePlanta, getImage, notify
} from './core.js';
import { $, el, toast, openModal, confirmDialog, askText } from './dom.js';
import { clamp } from './util.js';

let minimap = null;
let minimapCanvas = null;

export function initPlanta() {
  minimap = $('#minimap');
  minimapCanvas = $('#minimap-canvas');
  if (minimap) {
    minimap.addEventListener('click', () => openCueEditor());
  }
  const btnCue = $('#btn-cue');
  if (btnCue) {
    btnCue.addEventListener('click', (event) => {
      event.stopPropagation();
      openCueEditor();
    });
  }
  const btnToggle = $('#btn-minimap-toggle');
  if (btnToggle) {
    btnToggle.addEventListener('click', (event) => {
      event.stopPropagation();
      minimap.classList.toggle('collapsed');
      const collapsed = minimap.classList.contains('collapsed');
      btnToggle.textContent = collapsed ? '+' : '−';
      if (!collapsed) renderMiniMap();
    });
  }
}

export function renderMiniMap() {
  if (!minimap || !minimapCanvas) return;
  const croquis = getCroquis();
  const planta = currentPlanta();
  const img = planta ? state.images.get(planta.assetId) : null;

  if (!planta || !img) {
    minimap.classList.add('is-empty');
    const empty = document.getElementById('minimap-empty');
    if (empty) empty.textContent = planta ? 'Cargando planta…' : 'Sin planta asignada';
    const ctx = minimapCanvas.getContext('2d');
    ctx.clearRect(0, 0, minimapCanvas.width, minimapCanvas.height);
    return;
  }
  if (minimap.classList.contains('collapsed')) return;
  minimap.classList.remove('is-empty');

  const rect = minimapCanvas.getBoundingClientRect();
  const cssW = Math.max(1, rect.width);
  const cssH = Math.max(1, rect.height);
  const dpr = Math.min(2, window.devicePixelRatio || 1);
  if (minimapCanvas.width !== Math.floor(cssW * dpr) || minimapCanvas.height !== Math.floor(cssH * dpr)) {
    minimapCanvas.width = Math.floor(cssW * dpr);
    minimapCanvas.height = Math.floor(cssH * dpr);
  }
  const ctx = minimapCanvas.getContext('2d');
  ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  ctx.clearRect(0, 0, cssW, cssH);
  ctx.fillStyle = '#ffffff';
  ctx.fillRect(0, 0, cssW, cssH);

  const scale = Math.min(cssW / img.naturalWidth, cssH / img.naturalHeight);
  const dx = (cssW - img.naturalWidth * scale) / 2;
  const dy = (cssH - img.naturalHeight * scale) / 2;
  const dw = img.naturalWidth * scale;
  const dh = img.naturalHeight * scale;
  ctx.imageSmoothingQuality = 'high';
  ctx.drawImage(img, dx, dy, dw, dh);

  if (croquis?.cue) {
    const cue = croquis.cue;
    const x = dx + cue.x * scale;
    const y = dy + cue.y * scale;
    const w = Math.max(3, cue.w * scale);
    const h = Math.max(3, cue.h * scale);
    ctx.save();
    ctx.fillStyle = 'rgba(239, 68, 68, .22)';
    ctx.strokeStyle = '#ef4444';
    ctx.lineWidth = 1.8;
    ctx.fillRect(x, y, w, h);
    ctx.strokeRect(x, y, w, h);
    ctx.strokeStyle = 'rgba(255, 255, 255, .9)';
    ctx.lineWidth = .7;
    ctx.strokeRect(x + .5, y + .5, w - 1, h - 1);
    ctx.restore();

    const label = String(croquis.nombre || 'Vista');
    ctx.save();
    ctx.font = '600 9px "Segoe UI", sans-serif';
    const textWidth = Math.min(cssW - 12, ctx.measureText(label).width + 8);
    const labelY = y > 16 ? y - 12 : Math.min(cssH - 8, y + h + 12);
    ctx.fillStyle = 'rgba(15, 23, 42, .82)';
    roundRect(ctx, clamp(x, 4, cssW - textWidth - 4), labelY - 8, textWidth, 15, 4);
    ctx.fill();
    ctx.fillStyle = '#fff';
    ctx.textAlign = 'center';
    ctx.textBaseline = 'middle';
    ctx.fillText(label, clamp(x, 4, cssW - textWidth - 4) + textWidth / 2, labelY, textWidth - 6);
    ctx.restore();
  } else {
    ctx.save();
    ctx.fillStyle = 'rgba(15, 23, 42, .78)';
    ctx.font = '600 9px "Segoe UI", sans-serif';
    const text = 'Sin ubicación marcada';
    const width = ctx.measureText(text).width + 12;
    roundRect(ctx, (cssW - width) / 2, cssH - 24, width, 17, 5);
    ctx.fill();
    ctx.fillStyle = '#fecdd3';
    ctx.textAlign = 'center';
    ctx.textBaseline = 'middle';
    ctx.fillText(text, cssW / 2, cssH - 15.5);
    ctx.restore();
  }
  ctx.strokeStyle = 'rgba(148, 163, 184, .35)';
  ctx.lineWidth = 1;
  ctx.strokeRect(.5, .5, cssW - 1, cssH - 1);
}

export async function openCueEditor() {
  const croquis = getCroquis();
  if (!croquis) {
    toast('Selecciona un croquis primero.', 'warn');
    return;
  }
  const planta = currentPlanta();
  if (!planta) {
    toast('Agrega una planta al edificio y asígnala al croquis.', 'warn', 4600);
    return;
  }
  const img = state.images.get(planta.assetId) || await getImage(planta.assetId).catch(() => null);
  if (!img) {
    toast('La imagen de la planta aún no está cargada.', 'warn');
    return;
  }

  const maxW = 780;
  const maxH = 460;
  const scale = Math.min(maxW / img.naturalWidth, maxH / img.naturalHeight);
  const dw = Math.round(img.naturalWidth * scale);
  const dh = Math.round(img.naturalHeight * scale);

  let current = croquis.cue ? { ...croquis.cue } : null;
  let band = null;

  const stage = el('div', { class: 'cue-stage', style: { width: `${dw}px`, height: `${dh}px` } });
  const image = el('img', { src: img.src, alt: '', draggable: false });
  stage.append(image);

  const drawBand = () => {
    if (!band) return;
    if (!current) {
      band.style.display = 'none';
      return;
    }
    band.style.display = 'block';
    band.style.left = `${current.x * scale}px`;
    band.style.top = `${current.y * scale}px`;
    band.style.width = `${Math.max(3, current.w * scale)}px`;
    band.style.height = `${Math.max(3, current.h * scale)}px`;
  };

  band = el('div', { class: 'cue-band' });
  const bandLabel = el('span', { class: 'cue-label' }, croquis.nombre || 'Vista');
  band.append(bandLabel);
  stage.append(band);
  drawBand();

  // Other views of the same building on the same plan, for context.
  const edificio = getEdificio();
  for (const bloque of edificio?.bloques || []) {
    for (const other of bloque.croquis) {
      if (other.id === croquis.id || other.plantaId !== planta.id || !other.cue) continue;
      const otherBand = el('div', {
        class: 'cue-band other',
        style: {
          left: `${other.cue.x * scale}px`,
          top: `${other.cue.y * scale}px`,
          width: `${Math.max(2, other.cue.w * scale)}px`,
          height: `${Math.max(2, other.cue.h * scale)}px`
        }
      }, el('span', { class: 'cue-label' }, other.nombre || 'Vista'));
      stage.insertBefore(otherBand, band);
    }
  }

  let dragStart = null;
  const pointToImage = (event) => {
    const rect = stage.getBoundingClientRect();
    return {
      x: clamp((event.clientX - rect.left) / scale, 0, img.naturalWidth),
      y: clamp((event.clientY - rect.top) / scale, 0, img.naturalHeight)
    };
  };

  stage.addEventListener('pointerdown', (event) => {
    if (event.button !== 0) return;
    event.preventDefault();
    const point = pointToImage(event);
    dragStart = point;
    current = { x: point.x, y: point.y, w: 1, h: 1 };
    drawBand();
    try { stage.setPointerCapture(event.pointerId); } catch { /* ignore */ }
  });

  stage.addEventListener('pointermove', (event) => {
    if (!dragStart) return;
    const point = pointToImage(event);
    const x = Math.min(dragStart.x, point.x);
    const y = Math.min(dragStart.y, point.y);
    current = {
      x,
      y,
      w: Math.abs(point.x - dragStart.x),
      h: Math.abs(point.y - dragStart.y)
    };
    drawBand();
  });

  stage.addEventListener('pointerup', (event) => {
    if (!dragStart) return;
    dragStart = null;
    try { stage.releasePointerCapture(event.pointerId); } catch { /* ignore */ }
    if (current && (current.w < 4 || current.h < 4)) {
      current = croquis.cue ? { ...croquis.cue } : null;
      drawBand();
      toast('Arrastra para dibujar una banda un poco más grande.', 'warn');
    }
  });
  stage.addEventListener('pointercancel', () => { dragStart = null; });

  const body = el('div', {},
    el('p', { class: 'cue-note' }, 'Arrastra sobre la planta para marcar la fachada o vista que representa este croquis. Puedes ajustar la banda volviendo a arrastrar.'),
    el('div', { class: 'cue-stage-wrap' }, stage),
    el('p', { class: 'cue-note' }, `Planta: ${planta.nombre} · ${dw}×${dh} px`)
  );

  openModal({
    title: 'Ubicación en la planta esquemática',
    body,
    wide: true,
    actions: [
      {
        label: 'Quitar ubicación', kind: 'ghost', onClick: () => {
          setCue(croquis.id, planta.id, null);
          toast('Ubicación quitada.', 'info');
        }
      },
      { label: 'Cancelar', kind: 'ghost' },
      {
        label: 'Guardar ubicación', kind: 'primary', onClick: () => {
          if (!current) {
            toast('Dibuja una banda sobre la planta para guardar la ubicación.', 'warn');
            return false;
          }
          setCue(croquis.id, planta.id, {
            x: Math.round(current.x),
            y: Math.round(current.y),
            w: Math.round(current.w),
            h: Math.round(current.h)
          });
          toast('Ubicación guardada.', 'success');
        }
      }
    ]
  });
}

export async function openPlantaEditor(plantaId) {
  const edificio = getEdificio();
  const planta = getPlanta(plantaId, edificio);
  if (!planta) return;
  const img = state.images.get(planta.assetId) || await getImage(planta.assetId).catch(() => null);

  const nameInput = el('input', { class: 'input', type: 'text', value: planta.nombre });
  const body = el('div', {},
    el('label', { class: 'field' }, el('span', {}, 'Nombre de la planta'), nameInput),
    img ? el('img', {
      src: img.src,
      alt: '',
      style: { width: '100%', maxHeight: '320px', objectFit: 'contain', background: '#fff', borderRadius: '8px', border: '1px solid var(--line)' }
    }) : null,
    el('p', { class: 'hint', style: { marginTop: '10px' } }, 'Para cambiar la imagen, crea otra planta y reasigna los croquis.')
  );

  openModal({
    title: 'Planta esquemática',
    body,
    actions: [
      {
        label: 'Eliminar planta', kind: 'danger', onClick: (close) => {
          confirmDialog('Se eliminará la planta y se quitará la ubicación de los croquis que la usan. ¿Continuar?', {
            title: 'Eliminar planta', confirmLabel: 'Eliminar', kind: 'danger'
          }).then((ok) => {
            if (!ok) return;
            deletePlanta(edificio.id, planta.id);
            close();
            toast('Planta eliminada.', 'info');
          });
          return false;
        }
      },
      { label: 'Cancelar', kind: 'ghost' },
      {
        label: 'Guardar', kind: 'primary', onClick: () => {
          const name = nameInput.value.trim();
          if (!name) { nameInput.focus(); return false; }
          updatePlanta(edificio.id, planta.id, { nombre: name });
          toast('Planta actualizada.', 'success');
        }
      }
    ]
  });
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
