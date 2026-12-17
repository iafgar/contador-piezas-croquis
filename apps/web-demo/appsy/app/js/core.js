import {
  uid, clamp, loadImage, fileToDataURL, polygonArea, bboxOf, cropImageToDataUrl,
  makeThumb, downloadBlob
} from './util.js';

const DB_NAME = 'piezas-mvp';
const DB_VERSION = 1;

let db = null;

export const state = {
  project: null,
  assets: new Map(),
  images: new Map(),
  sel: { edificioId: null, bloqueId: null, croquisId: null, piezaId: null },
  view: { scale: 1, x: 0, y: 0, ready: false },
  tool: 'select',
  trayTab: 'pending',
  drawing: null,
  calibrationDraft: null,
  drag: null,
  detectBusy: false,
  saveState: 'saved',
  pendingUpload: null
};

const listeners = new Set();
let scheduled = false;

export function onChange(fn) {
  listeners.add(fn);
}

export function notify() {
  if (scheduled) return;
  scheduled = true;
  setTimeout(() => {
    scheduled = false;
    for (const fn of listeners) {
      try { fn(); } catch (error) { console.error(error); }
    }
  }, 0);
}

/* ------------------------------------------------------------------ */
/* IndexedDB                                                          */
/* ------------------------------------------------------------------ */

function openDB() {
  return new Promise((resolve, reject) => {
    const request = indexedDB.open(DB_NAME, DB_VERSION);
    request.onupgradeneeded = () => {
      const database = request.result;
      if (!database.objectStoreNames.contains('project')) database.createObjectStore('project');
      if (!database.objectStoreNames.contains('assets')) database.createObjectStore('assets');
    };
    request.onsuccess = () => { db = request.result; resolve(db); };
    request.onerror = () => reject(request.error);
  });
}

function store(name, mode = 'readonly') {
  return db.transaction(name, mode).objectStore(name);
}

function requestPromise(request) {
  return new Promise((resolve, reject) => {
    request.onsuccess = () => resolve(request.result);
    request.onerror = () => reject(request.error);
  });
}

function emptyProject() {
  return {
    version: 1,
    nombre: 'Proyecto',
    lastMeta: { numEstimacion: '', numGenerador: '' },
    edificios: []
  };
}

export async function initStore() {
  await openDB();
  const [project, assets] = await Promise.all([
    requestPromise(store('project').get('main')),
    requestPromise(store('assets').getAll())
  ]);
  state.project = project || emptyProject();
  const needsMeta = !state.project.lastMeta || typeof state.project.lastMeta !== 'object';
  if (needsMeta) {
    state.project.lastMeta = deriveLastMeta();
  }
  state.assets = new Map((assets || []).map((asset) => [asset.id, asset]));
  if (!project || needsMeta) await saveProject(state.project);
  ensureSelection();
}

function deriveLastMeta() {
  let best = null;
  for (const { pieza } of allPieces()) {
    if (!hasRequired(pieza)) continue;
    if (!best || (pieza.updatedAt || 0) > (best.updatedAt || 0)) best = pieza;
  }
  return best
    ? {
        numEstimacion: String(best.numEstimacion || '').trim(),
        numGenerador: String(best.numGenerador || '').trim()
      }
    : { numEstimacion: '', numGenerador: '' };
}

export async function saveProject(project = state.project) {
  return requestPromise(store('project', 'readwrite').put(project, 'main'));
}

let saveTimer = null;

export function scheduleSave() {
  state.saveState = 'saving';
  notify();
  clearTimeout(saveTimer);
  saveTimer = setTimeout(async () => {
    try {
      await saveProject();
      state.saveState = 'saved';
    } catch (error) {
      console.error(error);
      state.saveState = 'error';
    }
    notify();
  }, 280);
}

export async function flushSave() {
  clearTimeout(saveTimer);
  try {
    await saveProject();
    state.saveState = 'saved';
  } catch (error) {
    state.saveState = 'error';
  }
}

/* ------------------------------------------------------------------ */
/* Selectors                                                          */
/* ------------------------------------------------------------------ */

export function getEdificio(id = state.sel.edificioId) {
  return state.project?.edificios.find((edificio) => edificio.id === id) || null;
}

export function getBloque(id = state.sel.bloqueId, edificio = getEdificio()) {
  return edificio?.bloques.find((bloque) => bloque.id === id) || null;
}

export function findCroquisById(croquisId) {
  for (const edificio of state.project?.edificios || []) {
    for (const bloque of edificio.bloques) {
      const croquis = bloque.croquis.find((item) => item.id === croquisId);
      if (croquis) return { edificio, bloque, croquis };
    }
  }
  return null;
}

export function getCroquis(id = state.sel.croquisId) {
  if (!id) return null;
  if (id === state.sel.croquisId) {
    const edificio = getEdificio();
    const bloque = getBloque(undefined, edificio);
    const croquis = bloque?.croquis.find((item) => item.id === id);
    if (croquis) return croquis;
  }
  return findCroquisById(id)?.croquis || null;
}

export function getPlanta(plantaId, edificio = getEdificio()) {
  if (!plantaId || !edificio) return null;
  return edificio.plantas.find((planta) => planta.id === plantaId) || null;
}

export function currentPlanta() {
  const croquis = getCroquis();
  if (!croquis?.plantaId) return null;
  return getPlanta(croquis.plantaId);
}

export function findPieza(piezaId) {
  for (const edificio of state.project?.edificios || []) {
    for (const bloque of edificio.bloques) {
      for (const croquis of bloque.croquis) {
        const pieza = croquis.piezas.find((item) => item.id === piezaId);
        if (pieza) return { edificio, bloque, croquis, pieza };
      }
    }
  }
  return null;
}

export function getPieza(id = state.sel.piezaId) {
  if (!id) return null;
  const croquis = getCroquis();
  return croquis?.piezas.find((pieza) => pieza.id === id) || null;
}

export function allPieces() {
  const result = [];
  for (const edificio of state.project?.edificios || []) {
    for (const bloque of edificio.bloques) {
      for (const croquis of bloque.croquis) {
        for (const pieza of croquis.piezas) {
          result.push({ edificio, bloque, croquis, pieza });
        }
      }
    }
  }
  return result;
}

export function pieceCounts(croquis = getCroquis()) {
  if (!croquis) return { total: 0, placed: 0, pending: 0, incomplete: 0 };
  return {
    total: croquis.piezas.length,
    placed: croquis.piezas.filter((pieza) => pieza.placed).length,
    pending: croquis.piezas.filter((pieza) => !pieza.placed).length,
    incomplete: croquis.piezas.filter((pieza) => !hasRequired(pieza)).length
  };
}

/* ------------------------------------------------------------------ */
/* Selection                                                          */
/* ------------------------------------------------------------------ */

export function ensureSelection() {
  const edificios = state.project?.edificios || [];
  if (!edificios.length) {
    state.sel = { edificioId: null, bloqueId: null, croquisId: null, piezaId: null };
    return;
  }

  let edificio = edificios.find((item) => item.id === state.sel.edificioId) || edificios[0];
  let bloque = edificio.bloques.find((item) => item.id === state.sel.bloqueId) || edificio.bloques[0] || null;
  let croquis = null;

  if (state.sel.croquisId) {
    for (const candidate of edificio.bloques) {
      const found = candidate.croquis.find((item) => item.id === state.sel.croquisId);
      if (found) {
        croquis = found;
        bloque = candidate;
        break;
      }
    }
  }
  if (!croquis && bloque) croquis = bloque.croquis[0] || null;

  state.sel.edificioId = edificio.id;
  state.sel.bloqueId = bloque?.id || null;
  state.sel.croquisId = croquis?.id || null;
  if (state.sel.piezaId && !(croquis?.piezas.some((pieza) => pieza.id === state.sel.piezaId))) {
    state.sel.piezaId = null;
  }
}

let preloadToken = 0;

export async function preloadSelection() {
  const token = ++preloadToken;
  const croquis = getCroquis();
  if (croquis) {
    try { await getImage(croquis.assetId); } catch (error) { console.warn(error); }
  }
  if (token !== preloadToken) return;
  const planta = currentPlanta();
  if (planta) {
    try { await getImage(planta.assetId); } catch (error) { console.warn(error); }
  }
  if (token !== preloadToken) return;
  notify();
}

export function selectEdificio(edificioId) {
  state.sel = { edificioId, bloqueId: null, croquisId: null, piezaId: null };
  ensureSelection();
  resetView();
  preloadSelection();
  notify();
}

export function selectBloque(bloqueId) {
  state.sel.bloqueId = bloqueId;
  state.sel.croquisId = null;
  state.sel.piezaId = null;
  ensureSelection();
  resetView();
  preloadSelection();
  notify();
}

export function selectCroquis(edificioId, bloqueId, croquisId) {
  state.sel = { edificioId, bloqueId, croquisId, piezaId: null };
  state.tool = 'select';
  state.drawing = null;
  state.calibrationDraft = null;
  ensureSelection();
  resetView();
  preloadSelection();
  notify();
}

export function selectPieza(piezaId) {
  state.sel.piezaId = piezaId || null;
  notify();
}

export function navigateToPieza(piezaId) {
  const found = findPieza(piezaId);
  if (!found) return false;
  state.sel = {
    edificioId: found.edificio.id,
    bloqueId: found.bloque.id,
    croquisId: found.croquis.id,
    piezaId
  };
  state.tool = 'select';
  resetView();
  preloadSelection();
  notify();
  return true;
}

export function resetView() {
  state.view = { scale: 1, x: 0, y: 0, ready: false };
  state.drawing = null;
  state.calibrationDraft = null;
}

/* ------------------------------------------------------------------ */
/* Edificios / bloques / plantas / croquis                            */
/* ------------------------------------------------------------------ */

export function addEdificio(nombre) {
  const edificio = {
    id: uid(),
    nombre: String(nombre || 'Cuerpo').trim(),
    plantas: [],
    bloques: [{ id: uid(), nombre: 'Bloque 1', croquis: [] }]
  };
  state.project.edificios.push(edificio);
  scheduleSave();
  selectEdificio(edificio.id);
  return edificio;
}

export function updateEdificio(edificioId, patch) {
  const edificio = getEdificio(edificioId);
  if (!edificio) return;
  Object.assign(edificio, patch);
  scheduleSave();
  notify();
}

export function deleteEdificio(edificioId) {
  const index = state.project.edificios.findIndex((item) => item.id === edificioId);
  if (index < 0) return;
  state.project.edificios.splice(index, 1);
  ensureSelection();
  resetView();
  preloadSelection();
  scheduleSave();
  notify();
}

export function addBloque(edificioId, nombre) {
  const edificio = getEdificio(edificioId);
  if (!edificio) return null;
  const bloque = { id: uid(), nombre: String(nombre || 'Bloque').trim(), croquis: [] };
  edificio.bloques.push(bloque);
  scheduleSave();
  selectBloque(bloque.id);
  return bloque;
}

export function updateBloque(edificioId, bloqueId, patch) {
  const edificio = getEdificio(edificioId);
  const bloque = edificio?.bloques.find((item) => item.id === bloqueId);
  if (!bloque) return;
  Object.assign(bloque, patch);
  scheduleSave();
  notify();
}

export function deleteBloque(edificioId, bloqueId) {
  const edificio = getEdificio(edificioId);
  if (!edificio) return;
  const index = edificio.bloques.findIndex((item) => item.id === bloqueId);
  if (index < 0) return;
  edificio.bloques.splice(index, 1);
  ensureSelection();
  resetView();
  preloadSelection();
  scheduleSave();
  notify();
}

export function addPlanta(edificioId, { nombre, assetId, crop }) {
  const edificio = getEdificio(edificioId);
  if (!edificio) return null;
  const planta = {
    id: uid(),
    nombre: String(nombre || 'Planta esquemática').trim(),
    assetId,
    crop: crop || null,
    createdAt: Date.now()
  };
  edificio.plantas.push(planta);
  scheduleSave();
  notify();
  return planta;
}

export function updatePlanta(edificioId, plantaId, patch) {
  const edificio = getEdificio(edificioId);
  const planta = edificio?.plantas.find((item) => item.id === plantaId);
  if (!planta) return;
  Object.assign(planta, patch);
  scheduleSave();
  notify();
}

export function deletePlanta(edificioId, plantaId) {
  const edificio = getEdificio(edificioId);
  if (!edificio) return;
  const index = edificio.plantas.findIndex((item) => item.id === plantaId);
  if (index < 0) return;
  edificio.plantas.splice(index, 1);
  for (const bloque of edificio.bloques) {
    for (const croquis of bloque.croquis) {
      if (croquis.plantaId === plantaId) {
        croquis.plantaId = null;
        croquis.cue = null;
      }
    }
  }
  scheduleSave();
  notify();
}

export function addCroquis(edificioId, bloqueId, { nombre, assetId, crop, plantaId = null }) {
  const edificio = getEdificio(edificioId);
  const bloque = edificio?.bloques.find((item) => item.id === bloqueId);
  if (!bloque) return null;
  const croquis = {
    id: uid(),
    nombre: String(nombre || 'Croquis').trim(),
    assetId,
    crop: crop || { x: 0, y: 0, w: 100, h: 100 },
    plantaId,
    cue: null,
    calibracion: null,
    piezas: [],
    createdAt: Date.now()
  };
  bloque.croquis.push(croquis);
  scheduleSave();
  selectCroquis(edificioId, bloqueId, croquis.id);
  return croquis;
}

export function updateCroquis(croquisId, patch) {
  const found = findCroquisById(croquisId);
  if (!found) return;
  Object.assign(found.croquis, patch);
  scheduleSave();
  notify();
}

export function deleteCroquis(croquisId) {
  const found = findCroquisById(croquisId);
  if (!found) return;
  const { bloque, croquis } = found;
  const index = bloque.croquis.findIndex((item) => item.id === croquis.id);
  if (index < 0) return;
  bloque.croquis.splice(index, 1);
  ensureSelection();
  resetView();
  preloadSelection();
  scheduleSave();
  notify();
}

export function setPlantaForCroquis(croquisId, plantaId) {
  const found = findCroquisById(croquisId);
  if (!found) return;
  const croquis = found.croquis;
  if ((croquis.plantaId || null) !== (plantaId || null)) {
    croquis.plantaId = plantaId || null;
    croquis.cue = null;
  }
  scheduleSave();
  notify();
}

export function setCue(croquisId, plantaId, cue) {
  const found = findCroquisById(croquisId);
  if (!found) return;
  found.croquis.plantaId = plantaId || found.croquis.plantaId;
  found.croquis.cue = cue;
  scheduleSave();
  notify();
}

export function setCalibracion(croquisId, calibracion) {
  const found = findCroquisById(croquisId);
  if (!found) return;
  found.croquis.calibracion = calibracion;
  scheduleSave();
  notify();
}

/* ------------------------------------------------------------------ */
/* Assets                                                             */
/* ------------------------------------------------------------------ */

export async function addAsset({ id, name, dataUrl, width, height }) {
  const asset = {
    id: id || uid(),
    name: name || 'imagen',
    dataUrl,
    width,
    height
  };
  await requestPromise(store('assets', 'readwrite').put(asset, asset.id));
  state.assets.set(asset.id, asset);
  try {
    const img = await loadImage(dataUrl);
    state.images.set(asset.id, img);
  } catch (error) {
    console.warn(error);
  }
  return asset;
}

export async function addAssetFromFile(file) {
  const dataUrl = await fileToDataURL(file);
  const img = await loadImage(dataUrl);
  return addAsset({ name: file.name, dataUrl, width: img.naturalWidth, height: img.naturalHeight });
}

export async function addAssetFromCrop(img, rect, name) {
  const cropped = cropImageToDataUrl(img, rect);
  return addAsset({ name, dataUrl: cropped.dataUrl, width: cropped.width, height: cropped.height });
}

export async function getImage(assetId) {
  if (!assetId) throw new Error('Sin imagen');
  if (state.images.has(assetId)) return state.images.get(assetId);
  const asset = state.assets.get(assetId);
  if (!asset) throw new Error('Imagen no encontrada');
  const img = await loadImage(asset.dataUrl);
  state.images.set(assetId, img);
  return img;
}

/* ------------------------------------------------------------------ */
/* Piezas                                                             */
/* ------------------------------------------------------------------ */

export function isValidGenerator(value) {
  return /^\d+$/.test(String(value ?? '').trim());
}

export function getLastMeta() {
  const meta = state.project?.lastMeta || {};
  const numEstimacion = String(meta.numEstimacion ?? '').trim();
  const numGenerador = String(meta.numGenerador ?? '').trim();
  return {
    numEstimacion,
    numGenerador: isValidGenerator(numGenerador) ? numGenerador : ''
  };
}

export function rememberMeta(pieza) {
  if (!state.project) return;
  const numEstimacion = String(pieza?.numEstimacion ?? '').trim();
  const numGenerador = String(pieza?.numGenerador ?? '').trim();
  if (!numEstimacion || !isValidGenerator(numGenerador)) return;
  state.project.lastMeta = { numEstimacion, numGenerador };
}

export function hasRequired(pieza) {
  return Boolean(
    String(pieza?.numEstimacion ?? '').trim() &&
    isValidGenerator(pieza?.numGenerador)
  );
}

export function missingRequired(pieza) {
  const missing = [];
  if (!String(pieza?.numEstimacion ?? '').trim()) missing.push('Núm. de estimación');
  if (!String(pieza?.numGenerador ?? '').trim()) missing.push('Núm. de generador');
  return missing;
}

export function missingOptional(pieza) {
  const missing = [];
  if (!String(pieza?.clave ?? '').trim()) missing.push('Clave');
  if (!String(pieza?.area ?? '').trim()) missing.push('Área');
  if (!String(pieza?.referencia ?? '').trim()) missing.push('Referencia');
  return missing;
}

export function computeAreaFor(croquis, polygon) {
  const cal = croquis?.calibracion;
  if (!cal || !(cal.real > 0)) return null;
  const dist = Math.hypot(cal.x2 - cal.x1, cal.y2 - cal.y1);
  if (dist <= 0) return null;
  const pxPerMeter = dist / cal.real;
  const areaPx = Math.abs(polygonArea(polygon));
  return areaPx / (pxPerMeter * pxPerMeter);
}

export function suggestedArea(pieza) {
  const croquis = getCroquis();
  if (!croquis) return null;
  return computeAreaFor(croquis, pieza.polygon);
}

function makeThumbForPiece(img, croquis, pieza) {
  const bbox = pieza.bbox || bboxOf(pieza.polygon);
  const pad = Math.max(8, Math.min(bbox.w, bbox.h) * 0.08);
  const source = {
    x: croquis.crop.x + bbox.x - pad,
    y: croquis.crop.y + bbox.y - pad,
    w: bbox.w + pad * 2,
    h: bbox.h + pad * 2
  };
  return makeThumb(img, source);
}

function makePieceObject(croquis, polygon, source) {
  const bbox = bboxOf(polygon);
  const areaAuto = computeAreaFor(croquis, polygon);
  const meta = source === 'manual'
    ? getLastMeta()
    : { numEstimacion: '', numGenerador: '' };
  return {
    id: uid(),
    polygon: polygon.map((point) => ({ x: point.x, y: point.y })),
    bbox,
    areaAuto,
    clave: '',
    area: areaAuto != null ? areaAuto.toFixed(2) : '',
    referencia: '',
    numEstimacion: meta.numEstimacion,
    numGenerador: meta.numGenerador,
    placed: false,
    marker: null,
    status: 'detectada',
    source,
    thumb: null,
    createdAt: Date.now(),
    updatedAt: Date.now()
  };
}

export async function addPiece(polygon, source = 'manual') {
  const croquis = getCroquis();
  if (!croquis || !polygon || polygon.length < 3) return null;
  const pieza = makePieceObject(croquis, polygon, source);
  try {
    const img = await getImage(croquis.assetId);
    pieza.thumb = makeThumbForPiece(img, croquis, pieza);
  } catch (error) {
    console.warn(error);
  }
  croquis.piezas.push(pieza);
  selectPieza(pieza.id);
  scheduleSave();
  notify();
  return pieza;
}

export async function addPieces(polygons, source = 'auto') {
  const croquis = getCroquis();
  if (!croquis || !polygons?.length) return [];
  let img = null;
  try { img = await getImage(croquis.assetId); } catch (error) { console.warn(error); }
  const created = [];
  for (const polygon of polygons) {
    if (!polygon || polygon.length < 3) continue;
    const pieza = makePieceObject(croquis, polygon, source);
    if (img) pieza.thumb = makeThumbForPiece(img, croquis, pieza);
    croquis.piezas.push(pieza);
    created.push(pieza);
  }
  scheduleSave();
  notify();
  return created;
}

export function updatePiece(piezaId, patch) {
  const found = findPieza(piezaId);
  if (!found) return null;
  Object.assign(found.pieza, patch, { updatedAt: Date.now() });
  rememberMeta(found.pieza);
  scheduleSave();
  notify();
  return found.pieza;
}

export function setPiecePolygon(piezaId, polygon, { save = false } = {}) {
  const found = findPieza(piezaId);
  if (!found) return;
  const { pieza, croquis } = found;
  pieza.polygon = polygon.map((point) => ({ x: point.x, y: point.y }));
  pieza.bbox = bboxOf(pieza.polygon);
  pieza.areaAuto = computeAreaFor(croquis, pieza.polygon);
  pieza.updatedAt = Date.now();
  if (save) {
    try {
      const img = state.images.get(croquis.assetId);
      if (img) pieza.thumb = makeThumbForPiece(img, croquis, pieza);
    } catch (error) { console.warn(error); }
    scheduleSave();
  }
  notify();
}

export async function finalizePieceGeometry(piezaId) {
  const found = findPieza(piezaId);
  if (!found) return;
  const { pieza, croquis } = found;
  pieza.bbox = bboxOf(pieza.polygon);
  pieza.areaAuto = computeAreaFor(croquis, pieza.polygon);
  pieza.updatedAt = Date.now();
  try {
    const img = await getImage(croquis.assetId);
    pieza.thumb = makeThumbForPiece(img, croquis, pieza);
  } catch (error) { console.warn(error); }
  scheduleSave();
  notify();
}

export function deletePiece(piezaId) {
  const found = findPieza(piezaId);
  if (!found) return;
  const index = found.croquis.piezas.findIndex((pieza) => pieza.id === piezaId);
  if (index >= 0) found.croquis.piezas.splice(index, 1);
  if (state.sel.piezaId === piezaId) state.sel.piezaId = null;
  scheduleSave();
  notify();
}

export function placePiece(piezaId, x, y) {
  const found = findPieza(piezaId);
  if (!found) return;
  const { pieza, croquis } = found;
  const point = {
    x: clamp(Number(x) || 0, 0, croquis.crop.w),
    y: clamp(Number(y) || 0, 0, croquis.crop.h)
  };
  pieza.placed = true;
  pieza.marker = point;
  pieza.status = 'registrada';
  pieza.updatedAt = Date.now();
  rememberMeta(pieza);
  selectPieza(piezaId);
  scheduleSave();
  notify();
}

export function unplacePiece(piezaId) {
  const found = findPieza(piezaId);
  if (!found) return;
  found.pieza.placed = false;
  found.pieza.marker = null;
  found.pieza.status = 'detectada';
  found.pieza.updatedAt = Date.now();
  scheduleSave();
  notify();
}

/* ------------------------------------------------------------------ */
/* Export / import / reset                                            */
/* ------------------------------------------------------------------ */

export async function exportProject() {
  await flushSave();
  const payload = {
    app: 'piezas-mvp',
    version: 1,
    exportedAt: new Date().toISOString(),
    project: state.project,
    assets: Array.from(state.assets.values())
  };
  const blob = new Blob([JSON.stringify(payload)], { type: 'application/json' });
  const stamp = new Date().toISOString().slice(0, 10);
  downloadBlob(blob, `piezas-${stamp}.json`);
}

async function replaceAll(project, assets) {
  await new Promise((resolve, reject) => {
    const transaction = db.transaction(['project', 'assets'], 'readwrite');
    transaction.objectStore('project').clear();
    transaction.objectStore('assets').clear();
    transaction.oncomplete = resolve;
    transaction.onerror = () => reject(transaction.error);
  });
  for (const asset of assets || []) {
    await requestPromise(store('assets', 'readwrite').put(asset, asset.id));
  }
  state.project = project;
  if (!state.project.lastMeta || typeof state.project.lastMeta !== 'object') {
    state.project.lastMeta = deriveLastMeta();
  }
  await saveProject(state.project);
  state.assets = new Map((assets || []).map((asset) => [asset.id, asset]));
  state.images.clear();
  state.sel = { edificioId: null, bloqueId: null, croquisId: null, piezaId: null };
  state.trayTab = 'pending';
  ensureSelection();
  resetView();
  await preloadSelection();
  notify();
}

export async function importProject(file) {
  const text = await file.text();
  const payload = JSON.parse(text);
  if (!payload || !payload.project || !Array.isArray(payload.project.edificios)) {
    throw new Error('El archivo no tiene un proyecto válido.');
  }
  await replaceAll(payload.project, payload.assets || []);
}

export async function resetProject() {
  await replaceAll(emptyProject(), []);
}

export function isEmptyProject() {
  return !state.project?.edificios?.length;
}
