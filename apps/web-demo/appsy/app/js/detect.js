import { state, getCroquis, getImage, addPieces, notify } from './core.js';
import { toast } from './dom.js';
import { polygonCentroid, pointInPolygon } from './util.js';

export async function runDetection() {
  const croquis = getCroquis();
  if (!croquis) {
    toast('Primero selecciona un croquis.', 'warn');
    return;
  }
  if (state.detectBusy) return;

  state.detectBusy = true;
  notify();

  try {
    const img = await getImage(croquis.assetId);
    const crop = croquis.crop;
    const workW = Math.max(320, Math.min(1400, Math.round(crop.w)));
    const scale = workW / crop.w;
    const workH = Math.max(200, Math.round(crop.h * scale));

    const canvas = document.createElement('canvas');
    canvas.width = workW;
    canvas.height = workH;
    const ctx = canvas.getContext('2d', { willReadFrequently: true });
    ctx.drawImage(img, crop.x, crop.y, crop.w, crop.h, 0, 0, workW, workH);
    const imageData = ctx.getImageData(0, 0, workW, workH);

    const result = await new Promise((resolve, reject) => {
      const worker = new Worker(new URL('./detect-worker.js', import.meta.url));
      const timer = setTimeout(() => {
        worker.terminate();
        reject(new Error('La detección tardó demasiado.'));
      }, 30000);

      worker.onmessage = (event) => {
        clearTimeout(timer);
        worker.terminate();
        resolve(event.data);
      };
      worker.onerror = (event) => {
        clearTimeout(timer);
        worker.terminate();
        reject(new Error(event.message || 'Error en el detector.'));
      };
      worker.postMessage(
        { buffer: imageData.data.buffer, width: workW, height: workH },
        [imageData.data.buffer]
      );
    });

    // Remove only the previous automatic suggestions that have no data and were never placed.
    croquis.piezas = croquis.piezas.filter((pieza) =>
      pieza.placed ||
      pieza.source !== 'auto' ||
      pieza.clave ||
      pieza.referencia ||
      pieza.numEstimacion ||
      pieza.numGenerador
    );

    const polygons = (result.candidates || []).map((candidate) => {
      const points = [];
      for (let i = 0; i < candidate.polygon.length; i += 2) {
        points.push({
          x: candidate.polygon[i] / scale,
          y: candidate.polygon[i + 1] / scale
        });
      }
      return points;
    }).filter((polygon) => {
      const center = polygonCentroid(polygon);
      return !croquis.piezas.some((pieza) => pointInPolygon(center, pieza.polygon));
    });

    const created = await addPieces(polygons, 'auto');
    state.sel.piezaId = null;
    state.trayTab = 'pending';

    if (created.length) {
      toast(`${created.length} piezas detectadas. Revisa la bandeja y arrastra sus thumbstacks.`, 'success', 5200);
    } else {
      toast('No se detectaron piezas. Prueba con más resolución o dibuja una a mano.', 'warn', 5200);
    }
  } catch (error) {
    console.error(error);
    toast(`No se pudo detectar: ${error.message}`, 'error', 5200);
  } finally {
    state.detectBusy = false;
    notify();
  }
}
