import {
  state, isEmptyProject, resetProject, addAsset, addAssetFromCrop, addEdificio,
  addPlanta, addCroquis, setCue, selectCroquis
} from './core.js';
import { confirmDialog, toast } from './dom.js';
import { blobToDataURL, loadImage } from './util.js';

export async function loadDemo() {
  try {
    const [posteriorBlob, lateralBlob] = await Promise.all([
      fetch('ejemplos/posterior-a.png').then((response) => {
        if (!response.ok) throw new Error('No se encontró el ejemplo.');
        return response.blob();
      }),
      fetch('ejemplos/lat-izq-a.png').then((response) => {
        if (!response.ok) throw new Error('No se encontró el ejemplo.');
        return response.blob();
      })
    ]);

    if (!isEmptyProject()) {
      const ok = await confirmDialog('Se reemplazará el proyecto actual por el ejemplo. ¿Continuar?', {
        title: 'Cargar ejemplo', confirmLabel: 'Reemplazar', kind: 'primary'
      });
      if (!ok) return;
    }

    const posteriorDataUrl = await blobToDataURL(posteriorBlob);
    const lateralDataUrl = await blobToDataURL(lateralBlob);
    const posteriorImg = await loadImage(posteriorDataUrl);
    const lateralImg = await loadImage(lateralDataUrl);

    await resetProject();

    const posteriorAsset = await addAsset({
      name: 'posterior-a.png',
      dataUrl: posteriorDataUrl,
      width: posteriorImg.naturalWidth,
      height: posteriorImg.naturalHeight
    });
    const lateralAsset = await addAsset({
      name: 'lat-izq-a.png',
      dataUrl: lateralDataUrl,
      width: lateralImg.naturalWidth,
      height: lateralImg.naturalHeight
    });

    // The example sheet already contains the schematic plan in its lower right corner.
    const plantaAsset = await addAssetFromCrop(
      posteriorImg,
      { x: 935, y: 790, w: 265, h: 210 },
      'planta-esquematica.png'
    );

    const edificio = addEdificio('Cuerpo A');
    const bloque = edificio.bloques[0];
    const planta = addPlanta(edificio.id, {
      nombre: 'Planta esquemática',
      assetId: plantaAsset.id
    });

    const first = addCroquis(edificio.id, bloque.id, {
      nombre: 'Posterior Cuerpo A',
      assetId: posteriorAsset.id,
      crop: { x: 10, y: 130, w: 1200, h: 600 },
      plantaId: planta.id
    });
    if (first) {
      setCue(first.id, planta.id, { x: 12, y: 28, w: 220, h: 16 });
    }

    const second = addCroquis(edificio.id, bloque.id, {
      nombre: 'Lat Izquierda Cuerpo A',
      assetId: lateralAsset.id,
      crop: { x: 10, y: 120, w: 1200, h: 620 },
      plantaId: planta.id
    });
    if (second) {
      setCue(second.id, planta.id, { x: 8, y: 38, w: 15, h: 130 });
    }

    if (first) selectCroquis(edificio.id, bloque.id, first.id);

    toast('Ejemplo cargado: Cuerpo A con 2 croquis. Prueba “Detectar” o dibuja una pieza.', 'success', 5600);
  } catch (error) {
    console.error(error);
    toast(`No se pudo cargar el ejemplo: ${error.message}`, 'error', 5200);
  }
}
