import { el, openModal, toast } from './dom.js';
import { loadImage, clamp } from './util.js';

export async function openCropModal({
  title = 'Recortar imagen',
  dataUrl,
  defaultRect = null,
  confirmLabel = 'Usar recorte',
  note = 'Arrastra sobre la imagen para elegir el área de dibujo. Así excluyes título, leyenda y planta.'
} = {}) {
  const img = await loadImage(dataUrl);
  const maxW = Math.min(860, Math.max(320, window.innerWidth - 140));
  const maxH = Math.min(520, Math.max(240, window.innerHeight - 260));
  const scale = Math.min(maxW / img.naturalWidth, maxH / img.naturalHeight);
  const dw = Math.max(1, Math.round(img.naturalWidth * scale));
  const dh = Math.max(1, Math.round(img.naturalHeight * scale));

  let rect = defaultRect
    ? {
        x: clamp(defaultRect.x, 0, img.naturalWidth - 1),
        y: clamp(defaultRect.y, 0, img.naturalHeight - 1),
        w: clamp(defaultRect.w, 1, img.naturalWidth - defaultRect.x),
        h: clamp(defaultRect.h, 1, img.naturalHeight - defaultRect.y)
      }
    : { x: 0, y: 0, w: img.naturalWidth, h: img.naturalHeight };

  let dragging = false;
  let start = null;

  const stage = el('div', { class: 'crop-stage', style: { width: `${dw}px`, height: `${dh}px` } });
  const image = el('img', { src: dataUrl, alt: '', draggable: false });
  const box = el('div', { class: 'crop-rect' });
  stage.append(image, box);

  const info = el('div', { class: 'crop-info' },
    el('span', {}, 'Selección: '),
    el('b', {}, ''),
    el('span', { class: 'muted' }, `Imagen original: ${img.naturalWidth} × ${img.naturalHeight} px`)
  );
  const infoValue = info.querySelector('b');

  const apply = () => {
    box.style.left = `${rect.x * scale}px`;
    box.style.top = `${rect.y * scale}px`;
    box.style.width = `${Math.max(1, rect.w * scale)}px`;
    box.style.height = `${Math.max(1, rect.h * scale)}px`;
    infoValue.textContent = `${Math.round(rect.x)}, ${Math.round(rect.y)} · ${Math.round(rect.w)} × ${Math.round(rect.h)} px`;
  };
  apply();

  const toImage = (event) => {
    const bounds = stage.getBoundingClientRect();
    return {
      x: clamp((event.clientX - bounds.left) / scale, 0, img.naturalWidth),
      y: clamp((event.clientY - bounds.top) / scale, 0, img.naturalHeight)
    };
  };

  stage.addEventListener('pointerdown', (event) => {
    if (event.button !== 0) return;
    event.preventDefault();
    dragging = true;
    start = toImage(event);
    rect = { x: start.x, y: start.y, w: 1, h: 1 };
    apply();
    try { stage.setPointerCapture(event.pointerId); } catch { /* ignore */ }
  });

  stage.addEventListener('pointermove', (event) => {
    if (!dragging) return;
    const point = toImage(event);
    rect = {
      x: Math.min(start.x, point.x),
      y: Math.min(start.y, point.y),
      w: Math.max(1, Math.abs(point.x - start.x)),
      h: Math.max(1, Math.abs(point.y - start.y))
    };
    apply();
  });

  const endDrag = (event) => {
    if (!dragging) return;
    dragging = false;
    try { stage.releasePointerCapture(event.pointerId); } catch { /* ignore */ }
  };
  stage.addEventListener('pointerup', endDrag);
  stage.addEventListener('pointercancel', endDrag);

  const body = el('div', {},
    el('p', { class: 'hint', style: { marginTop: '0', marginBottom: '10px' } }, note),
    el('div', { class: 'crop-wrap' }, stage),
    info
  );

  return new Promise((resolve) => {
    let settled = false;
    const finish = (value) => {
      if (settled) return;
      settled = true;
      resolve(value);
    };

    const modal = openModal({
      title,
      body,
      wide: true,
      onClose: () => finish(null),
      actions: [
        {
          label: 'Imagen completa', kind: 'ghost', onClick: () => {
            rect = { x: 0, y: 0, w: img.naturalWidth, h: img.naturalHeight };
            apply();
            return false;
          }
        },
        {
          label: 'Cancelar', kind: 'ghost', onClick: () => finish(null)
        },
        {
          label: confirmLabel, kind: 'primary', onClick: () => {
            if (rect.w < 12 || rect.h < 12) {
              toast('El recorte es demasiado pequeño.', 'warn');
              return false;
            }
            finish({
              x: Math.round(rect.x),
              y: Math.round(rect.y),
              w: Math.round(rect.w),
              h: Math.round(rect.h)
            });
          }
        }
      ]
    });
    return modal;
  });
}
