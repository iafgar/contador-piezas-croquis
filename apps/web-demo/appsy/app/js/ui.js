import {
  state, getEdificio, getBloque, getCroquis, getPieza, currentPlanta, findPieza,
  addEdificio, updateEdificio, deleteEdificio, addBloque, updateBloque, deleteBloque,
  addCroquis, updateCroquis, deleteCroquis, addPlanta, updatePlanta, deletePlanta,
  setPlantaForCroquis, addAsset, addAssetFromCrop, selectEdificio, selectBloque,
  selectCroquis, selectPieza, getImage, importProject, exportProject, resetProject,
  pieceCounts, hasRequired, missingRequired, missingOptional, suggestedArea,
  deletePiece, placePiece, unplacePiece, updatePiece, scheduleSave, flushSave, notify,
  ensureSelection, isValidGenerator, rememberMeta
} from './core.js';
import { $, $$, el, clear, toast, openModal, alertDialog, confirmDialog, askText } from './dom.js';
import { initCanvas, renderCanvas, fitView, zoomBy, isOverCanvas, screenToImage } from './canvas.js';
import { renderMiniMap, openCueEditor, openPlantaEditor } from './planta.js';
import { runDetection } from './detect.js';
import { openDuplicates } from './duplicates.js';
import { loadDemo } from './demo.js';
import { openCropModal } from './crop.js';
import {
  fileToDataURL, loadImage, polygonCentroid, clamp, normalizeKey
} from './util.js';

let sidebar = null;
let inspector = null;
let trayList = null;
let crumbs = null;
let saveState = null;
let tree = null;
let fileCroquis = null;
let filePlanta = null;
let fileImport = null;
let toolbar = null;

const fieldByLabel = {
  'Clave': 'clave',
  'Área': 'area',
  'Referencia': 'referencia',
  'Núm. de estimación': 'numEstimacion',
  'Núm. de generador': 'numGenerador'
};

export function initUI() {
  sidebar = $('.sidebar');
  inspector = $('#inspector');
  trayList = $('#tray-list');
  crumbs = $('#crumbs');
  saveState = $('#save-state');
  tree = $('#tree');
  fileCroquis = $('#file-croquis');
  filePlanta = $('#file-planta');
  fileImport = $('#file-import');
  toolbar = $('#toolbar');

  initCanvas();

  wireHeader();
  wireToolbar();
  wireTree();
  wireInspector();
  wireTray();
  wireFiles();

  document.querySelectorAll('.tab').forEach((tab) => {
    tab.addEventListener('click', () => {
      state.trayTab = tab.dataset.tray;
      notify();
    });
  });

  document.addEventListener('keydown', (event) => {
    if ((event.ctrlKey || event.metaKey) && event.key.toLowerCase() === 's') {
      event.preventDefault();
      flushSave().then(() => toast('Proyecto guardado.', 'success', 1800));
    }
  });

  window.addEventListener('beforeunload', () => { flushSave(); });
}

/* ------------------------------------------------------------------ */
/* Header                                                             */
/* ------------------------------------------------------------------ */

function wireHeader() {
  $('#btn-add-edificio')?.addEventListener('click', promptAddEdificio);
  $('#btn-duplicates')?.addEventListener('click', openDuplicates);
  $('#btn-export')?.addEventListener('click', async () => {
    try {
      await exportProject();
      toast('Proyecto exportado.', 'success');
    } catch (error) {
      toast(`No se pudo exportar: ${error.message}`, 'error');
    }
  });
  $('#btn-import')?.addEventListener('click', () => fileImport?.click());
  $('#btn-demo')?.addEventListener('click', loadDemo);
  $('#btn-help')?.addEventListener('click', openHelp);
  $('#btn-empty-demo')?.addEventListener('click', loadDemo);
  $('#btn-empty-new')?.addEventListener('click', promptAddEdificio);
}

function renderHeader() {
  if (!crumbs) return;
  clear(crumbs);
  const edificio = getEdificio();
  const bloque = getBloque();
  const croquis = getCroquis();
  if (!edificio) {
    crumbs.append(el('span', { class: 'crumb current' }, 'Sin proyecto'));
  } else {
    crumbs.append(el('span', { class: 'crumb' }, edificio.nombre));
    if (bloque) {
      crumbs.append(el('span', { class: 'sep' }, '/'), el('span', { class: 'crumb' }, bloque.nombre));
    }
    if (croquis) {
      crumbs.append(el('span', { class: 'sep' }, '/'), el('span', { class: 'crumb current' }, croquis.nombre));
    }
  }
  if (saveState) {
    saveState.className = `save-state ${state.saveState}`;
    saveState.textContent = state.saveState === 'saving'
      ? 'Guardando…'
      : state.saveState === 'error'
        ? 'Error al guardar'
        : 'Guardado';
  }
}

/* ------------------------------------------------------------------ */
/* Toolbar                                                            */
/* ------------------------------------------------------------------ */

function wireToolbar() {
  $$('#toolbar [data-tool]').forEach((button) => {
    button.addEventListener('click', () => {
      state.tool = button.dataset.tool;
      state.drawing = null;
      state.calibrationDraft = null;
      if (state.tool === 'polygon') toast('Haz clic para añadir vértices. Doble clic o Enter para cerrar.', 'info', 2800);
      if (state.tool === 'calibrate') toast('Haz clic en dos puntos de una cota conocida.', 'info', 2800);
      notify();
    });
  });
  $('#btn-detect')?.addEventListener('click', runDetection);
  $('#btn-fit')?.addEventListener('click', () => fitView());
  $('#btn-zoom-in')?.addEventListener('click', () => zoomBy(1.22));
  $('#btn-zoom-out')?.addEventListener('click', () => zoomBy(1 / 1.22));
}

function renderToolbar() {
  if (!toolbar) return;
  $$('#toolbar [data-tool]').forEach((button) => {
    button.classList.toggle('active', button.dataset.tool === state.tool);
  });
  const detect = $('#btn-detect');
  if (detect) {
    const croquis = getCroquis();
    detect.disabled = !croquis || state.detectBusy;
    detect.classList.toggle('busy', state.detectBusy);
    detect.innerHTML = state.detectBusy ? '⏳<span class="lbl">Detectando…</span>' : '✦<span class="lbl">Detectar</span>';
    detect.title = croquis ? 'Detectar piezas por bordes y color' : 'Selecciona un croquis';
  }
}

/* ------------------------------------------------------------------ */
/* Sidebar tree                                                       */
/* ------------------------------------------------------------------ */

function row({ type, id, label, selected, caret, count, actions = [], extra = {} }) {
  const node = el('div', {
    class: `tree-row ${type}${selected ? ' selected' : ''}`,
    dataset: { select: type, ...id, ...extra },
    title: label
  });
  node.append(el('span', { class: 'caret' }, caret || ''));
  node.append(el('span', { class: 'tree-label' }, label));
  if (count != null) node.append(el('span', { class: 'count' }, String(count)));
  const actionWrap = el('span', { class: 'row-actions' });
  for (const action of actions) {
    actionWrap.append(el('button', {
      class: 'row-btn',
      type: 'button',
      title: action.title || action.label,
      dataset: { action: action.action, ...id, ...(action.extra || {}) }
    }, action.label));
  }
  node.append(actionWrap);
  return node;
}

function renderSidebar() {
  if (!tree) return;
  clear(tree);
  const edificios = state.project?.edificios || [];
  if (!edificios.length) {
    tree.append(el('div', { class: 'tree-empty' },
      'Sin edificios todavía.',
      el('div', { style: { marginTop: '8px' } },
        el('button', { class: 'btn small primary', type: 'button', onclick: promptAddEdificio }, 'Crear el primero')
      )
    ));
    return;
  }

  for (const edificio of edificios) {
    const selected = edificio.id === state.sel.edificioId;
    const edRow = row({
      type: 'edificio',
      id: { ed: edificio.id },
      label: edificio.nombre,
      selected,
      caret: selected ? '▾' : '▸',
      actions: [
        { action: 'add-bloque', label: '+B', title: 'Nuevo bloque' },
        { action: 'add-planta', label: '+P', title: 'Nueva planta' },
        { action: 'rename-edificio', label: '✎', title: 'Renombrar' },
        { action: 'delete-edificio', label: '×', title: 'Eliminar' }
      ]
    });
    tree.append(edRow);

    if (!selected) continue;

    const children = el('div', { class: 'tree-children' });
    for (const bloque of edificio.bloques) {
      const bloqueSelected = bloque.id === state.sel.bloqueId;
      children.append(row({
        type: 'bloque',
        id: { ed: edificio.id, bl: bloque.id },
        label: bloque.nombre,
        selected: bloqueSelected,
        caret: bloqueSelected ? '▾' : '▸',
        count: bloque.croquis.length,
        actions: [
          { action: 'add-croquis', label: '+C', title: 'Nuevo croquis' },
          { action: 'rename-bloque', label: '✎', title: 'Renombrar' },
          { action: 'delete-bloque', label: '×', title: 'Eliminar' }
        ]
      }));

      if (bloqueSelected) {
        const croquisWrap = el('div', { class: 'tree-children' });
        if (!bloque.croquis.length) {
          croquisWrap.append(el('div', { class: 'tree-empty' }, 'Sin croquis. Usa +C para subir uno.'));
        } else {
          for (const croquis of bloque.croquis) {
            croquisWrap.append(row({
              type: 'croquis',
              id: { ed: edificio.id, bl: bloque.id, cr: croquis.id },
              label: croquis.nombre,
              selected: croquis.id === state.sel.croquisId,
              caret: '·',
              count: croquis.piezas.length || null,
              actions: [
                { action: 'rename-croquis', label: '✎', title: 'Renombrar' },
                { action: 'delete-croquis', label: '×', title: 'Eliminar' }
              ]
            }));
          }
        }
        children.append(croquisWrap);
      }
    }

    const plantsHeader = el('div', { class: 'tree-section' },
      el('span', {}, 'Plantas'),
      el('button', {
        class: 'row-btn', type: 'button', title: 'Nueva planta',
        dataset: { action: 'add-planta', ed: edificio.id }
      }, '+')
    );
    children.append(plantsHeader);

    if (!edificio.plantas.length) {
      children.append(el('div', { class: 'tree-empty' }, 'Sin plantas. Usa +P para subir una.'));
    } else {
      for (const planta of edificio.plantas) {
        children.append(row({
          type: 'planta',
          id: { ed: edificio.id, pl: planta.id },
          label: planta.nombre,
          selected: false,
          caret: '▤',
          actions: [
            { action: 'edit-planta', label: '✎', title: 'Editar planta' }
          ]
        }));
      }
    }

    tree.append(children);
  }
}

function wireTree() {
  tree.addEventListener('click', async (event) => {
    const actionButton = event.target.closest('[data-action]');
    if (actionButton) {
      event.stopPropagation();
      await handleTreeAction(actionButton.dataset);
      return;
    }
    const rowNode = event.target.closest('[data-select]');
    if (!rowNode) return;
    const dataset = rowNode.dataset;
    if (dataset.select === 'edificio') {
      selectEdificio(dataset.ed);
    } else if (dataset.select === 'bloque') {
      selectEdificio(dataset.ed);
      selectBloque(dataset.bl);
    } else if (dataset.select === 'croquis') {
      selectCroquis(dataset.ed, dataset.bl, dataset.cr);
    } else if (dataset.select === 'planta') {
      openPlantaEditor(dataset.pl);
    }
  });
}

async function handleTreeAction(dataset) {
  const { action, ed, bl, cr, pl } = dataset;
  if (action === 'add-bloque') {
    const name = await askText({ title: 'Nuevo bloque', label: 'Nombre del bloque', value: `Bloque ${(getEdificio(ed)?.bloques.length || 0) + 1}` });
    if (name) addBloque(ed, name);
    return;
  }
  if (action === 'add-planta') {
    promptAddPlanta(ed);
    return;
  }
  if (action === 'add-croquis') {
    promptAddCroquis(ed, bl);
    return;
  }
  if (action === 'rename-edificio') {
    const edificio = getEdificio(ed);
    const name = await askText({ title: 'Renombrar edificio', label: 'Nombre', value: edificio?.nombre || '' });
    if (name) updateEdificio(ed, { nombre: name });
    return;
  }
  if (action === 'delete-edificio') {
    const edificio = getEdificio(ed);
    const ok = await confirmDialog(`¿Eliminar ${edificio?.nombre || 'el edificio'} y todos sus bloques y croquis?`, {
      title: 'Eliminar edificio', confirmLabel: 'Eliminar', kind: 'danger'
    });
    if (ok) deleteEdificio(ed);
    return;
  }
  if (action === 'rename-bloque') {
    const bloque = getBloque(bl, getEdificio(ed));
    const name = await askText({ title: 'Renombrar bloque', label: 'Nombre', value: bloque?.nombre || '' });
    if (name) updateBloque(ed, bl, { nombre: name });
    return;
  }
  if (action === 'delete-bloque') {
    const bloque = getBloque(bl, getEdificio(ed));
    const ok = await confirmDialog(`¿Eliminar ${bloque?.nombre || 'el bloque'} y sus croquis?`, {
      title: 'Eliminar bloque', confirmLabel: 'Eliminar', kind: 'danger'
    });
    if (ok) deleteBloque(ed, bl);
    return;
  }
  if (action === 'rename-croquis') {
    const croquis = getCroquis(cr);
    const name = await askText({ title: 'Renombrar croquis', label: 'Nombre de la vista / fachada', value: croquis?.nombre || '' });
    if (name) updateCroquis(cr, { nombre: name });
    return;
  }
  if (action === 'delete-croquis') {
    const croquis = getCroquis(cr);
    const ok = await confirmDialog(`¿Eliminar el croquis ${croquis?.nombre || ''} y sus piezas?`, {
      title: 'Eliminar croquis', confirmLabel: 'Eliminar', kind: 'danger'
    });
    if (ok) deleteCroquis(cr);
    return;
  }
  if (action === 'edit-planta') {
    openPlantaEditor(pl);
  }
}

async function promptAddEdificio() {
  const name = await askText({
    title: 'Nuevo edificio / cuerpo',
    label: 'Nombre',
    value: `Cuerpo ${String.fromCharCode(65 + (state.project?.edificios.length || 0))}`,
    placeholder: 'Cuerpo A'
  });
  if (name) addEdificio(name);
}

function promptAddPlanta(edificioId) {
  const edificio = getEdificio(edificioId);
  if (!edificio) return;
  state.pendingUpload = { type: 'planta', edificioId };
  filePlanta.value = '';
  filePlanta.click();
}

function promptAddCroquis(edificioId, bloqueId) {
  const edificio = getEdificio(edificioId);
  if (!edificio) return;
  let bloque = getBloque(bloqueId, edificio);
  if (!bloque) {
    bloque = edificio.bloques[0];
    if (!bloque) {
      toast('Crea un bloque primero.', 'warn');
      return;
    }
  }
  state.pendingUpload = { type: 'croquis', edificioId, bloqueId: bloque.id };
  fileCroquis.value = '';
  fileCroquis.click();
}

/* ------------------------------------------------------------------ */
/* Files                                                              */
/* ------------------------------------------------------------------ */

function wireFiles() {
  fileCroquis?.addEventListener('change', async () => {
    const file = fileCroquis.files?.[0];
    const pending = state.pendingUpload;
    fileCroquis.value = '';
    state.pendingUpload = null;
    if (!file || !pending || pending.type !== 'croquis') return;
    await addCroquisFromFile(file, pending);
  });

  filePlanta?.addEventListener('change', async () => {
    const file = filePlanta.files?.[0];
    const pending = state.pendingUpload;
    filePlanta.value = '';
    state.pendingUpload = null;
    if (!file || !pending || pending.type !== 'planta') return;
    await addPlantaFromFile(file, pending);
  });

  fileImport?.addEventListener('change', async () => {
    const file = fileImport.files?.[0];
    fileImport.value = '';
    if (!file) return;
    const ok = await confirmDialog('Se reemplazará el proyecto actual por el archivo importado. ¿Continuar?', {
      title: 'Importar proyecto', confirmLabel: 'Importar', kind: 'primary'
    });
    if (!ok) return;
    try {
      await importProject(file);
      toast('Proyecto importado.', 'success');
    } catch (error) {
      console.error(error);
      toast(`No se pudo importar: ${error.message}`, 'error', 5200);
    }
  });
}

function baseName(file) {
  return String(file?.name || '').replace(/\.[^.]+$/, '').replace(/[-_]+/g, ' ').trim() || 'Croquis';
}

async function addCroquisFromFile(file, pending) {
  try {
    const dataUrl = await fileToDataURL(file);
    const img = await loadImage(dataUrl);
    const crop = await openCropModal({
      title: 'Recortar croquis',
      dataUrl,
      defaultRect: { x: 0, y: 0, w: img.naturalWidth, h: img.naturalHeight },
      note: 'Arrastra sobre la imagen para dejar solo el área de dibujo. Excluye título, leyenda y planta esquemática si están en la misma hoja.'
    });
    if (!crop) return;

    const asset = await addAsset({
      name: file.name,
      dataUrl,
      width: img.naturalWidth,
      height: img.naturalHeight
    });
    const edificio = getEdificio(pending.edificioId);
    const croquis = addCroquis(pending.edificioId, pending.bloqueId, {
      nombre: baseName(file),
      assetId: asset.id,
      crop,
      plantaId: edificio?.plantas.length === 1 ? edificio.plantas[0].id : null
    });
    if (!croquis) return;

    if (edificio?.plantas.length === 1) {
      toast('Croquis creado. Marca su ubicación en la planta con “Ubicar”.', 'success', 4600);
    } else {
      toast('Croquis creado. Asígnale una planta y marca su ubicación.', 'success', 4600);
    }
  } catch (error) {
    console.error(error);
    toast(`No se pudo crear el croquis: ${error.message}`, 'error', 5200);
  }
}

async function addPlantaFromFile(file, pending) {
  try {
    const dataUrl = await fileToDataURL(file);
    const img = await loadImage(dataUrl);
    const crop = await openCropModal({
      title: 'Recortar planta esquemática',
      dataUrl,
      defaultRect: { x: 0, y: 0, w: img.naturalWidth, h: img.naturalHeight },
      note: 'Arrastra sobre la imagen para quedarte solo con la planta. Ese recorte será la referencia de ubicación.'
    });
    if (!crop) return;

    const asset = await addAssetFromCrop(img, crop, file.name);
    addPlanta(pending.edificioId, {
      nombre: baseName(file) || 'Planta esquemática',
      assetId: asset.id
    });
    toast('Planta agregada. Asigna la planta a un croquis y marca su ubicación.', 'success', 4800);
  } catch (error) {
    console.error(error);
    toast(`No se pudo crear la planta: ${error.message}`, 'error', 5200);
  }
}

/* ------------------------------------------------------------------ */
/* Inspector                                                          */
/* ------------------------------------------------------------------ */

function wireInspector() {
  inspector.addEventListener('click', async (event) => {
    const button = event.target.closest('[data-action]');
    if (!button) return;
    const action = button.dataset.action;
    const pieza = getPieza();
    const croquis = getCroquis();
    const edificio = getEdificio();

    if (action === 'new-edificio') { promptAddEdificio(); return; }
    if (action === 'new-bloque') { if (edificio) handleTreeAction({ action: 'add-bloque', ed: edificio.id }); return; }
    if (action === 'new-croquis') { if (edificio) promptAddCroquis(edificio.id, state.sel.bloqueId); return; }
    if (action === 'new-planta') { if (edificio) promptAddPlanta(edificio.id); return; }
    if (action === 'open-cue') { openCueEditor(); return; }
    if (action === 'detect') { runDetection(); return; }
    if (action === 'draw') {
      state.tool = 'polygon';
      state.drawing = null;
      toast('Haz clic para añadir vértices. Doble clic o Enter para cerrar.', 'info', 2800);
      notify();
      return;
    }
    if (action === 'calibrate') {
      state.tool = 'calibrate';
      state.calibrationDraft = null;
      toast('Haz clic en dos puntos de una cota conocida.', 'info', 3000);
      notify();
      return;
    }
    if (action === 'clear-auto') {
      const target = getCroquis();
      if (!target) return;
      const unused = target.piezas.filter(isUnusedAuto);
      if (!unused.length) return;
      const ok = await confirmDialog(`Se quitarán ${unused.length} candidatos automáticos sin datos. ¿Continuar?`, {
        title: 'Limpiar candidatos', confirmLabel: 'Quitar', kind: 'danger'
      });
      if (!ok) return;
      target.piezas = target.piezas.filter((pieza) => !isUnusedAuto(pieza));
      if (state.sel.piezaId && !target.piezas.some((pieza) => pieza.id === state.sel.piezaId)) {
        state.sel.piezaId = null;
      }
      scheduleSave();
      notify();
      toast(`${unused.length} candidatos quitados.`, 'info', 2600);
      return;
    }
    if (!pieza) return;

    if (action === 'save-piece') {
      await savePieceForm(pieza);
      return;
    }
    if (action === 'use-area') {
      const suggested = suggestedArea(pieza);
      if (suggested != null) {
        updatePiece(pieza.id, { area: suggested.toFixed(2) });
        toast('Área aplicada.', 'success', 2200);
      }
      return;
    }
    if (action === 'place-piece') {
      placeAtCentroid(pieza);
      return;
    }
    if (action === 'unplace-piece') {
      unplacePiece(pieza.id);
      toast('Thumbstack quitado del croquis.', 'info', 2200);
      return;
    }
    if (action === 'delete-piece') {
      const ok = await confirmDialog(`¿Eliminar la pieza${pieza.clave ? ` ${pieza.clave}` : ''}?`, {
        title: 'Eliminar pieza', confirmLabel: 'Eliminar', kind: 'danger'
      });
      if (ok) deletePiece(pieza.id);
    }
  });

  inspector.addEventListener('input', (event) => {
    const input = event.target.closest('[data-field]');
    if (!input) return;
    const pieza = getPieza();
    if (!pieza) return;
    pieza[input.dataset.field] = input.value;
    pieza.updatedAt = Date.now();
    if (input.dataset.field === 'numEstimacion' || input.dataset.field === 'numGenerador') {
      input.classList.remove('invalid');
    }
    rememberMeta(pieza);
    scheduleSave();
  });

  inspector.addEventListener('change', (event) => {
    const select = event.target.closest('[data-planta-select]');
    if (select) {
      const croquis = getCroquis();
      if (croquis) {
        setPlantaForCroquis(croquis.id, select.value || null);
        if (select.value) toast('Abre “Ubicar” para marcar la fachada en la planta.', 'info', 3200);
      }
    }
  });

  inspector.addEventListener('focusout', (event) => {
    if (event.target.closest('[data-field]')) {
      setTimeout(() => notify(), 0);
    }
  });
}

function syncPieceFromForm(pieza) {
  for (const input of inspector.querySelectorAll('[data-field]')) {
    pieza[input.dataset.field] = input.value;
  }
}

function isUnusedAuto(pieza) {
  return pieza.source === 'auto' &&
    !pieza.placed &&
    !String(pieza.clave || '').trim() &&
    !String(pieza.referencia || '').trim() &&
    !String(pieza.numEstimacion || '').trim() &&
    !String(pieza.numGenerador || '').trim();
}

async function savePieceForm(pieza) {
  syncPieceFromForm(pieza);
  for (const key of ['clave', 'referencia', 'numEstimacion', 'numGenerador']) {
    pieza[key] = String(pieza[key] ?? '').trim();
  }
  pieza.area = String(pieza.area ?? '').trim();
  pieza.updatedAt = Date.now();

  const required = missingRequired(pieza);
  for (const key of ['numEstimacion', 'numGenerador']) {
    const input = inspector.querySelector(`[data-field="${key}"]`);
    input?.classList.toggle('invalid', !String(pieza[key] || '').trim());
  }
  if (required.length) {
    await alertDialog(`Faltan campos obligatorios: ${required.join(', ')}.`, {
      title: 'Datos incompletos'
    });
    focusField(required[0]);
    return;
  }

  const generator = String(pieza.numGenerador || '').trim();
  if (generator && !isValidGenerator(generator)) {
    const input = inspector.querySelector('[data-field="numGenerador"]');
    input?.classList.add('invalid');
    await alertDialog('El núm. de generador debe contener solo números (sin letras, espacios ni signos).', {
      title: 'Núm. de generador inválido'
    });
    input?.focus();
    return;
  }

  const optional = missingOptional(pieza);
  if (optional.length) {
    const ok = await confirmDialog(
      `Faltan campos opcionales: ${optional.join(', ')}.\n¿Guardar la ficha igualmente?`,
      { title: 'Campos opcionales', confirmLabel: 'Guardar igualmente', kind: 'primary' }
    );
    if (!ok) {
      focusField(optional[0]);
      return;
    }
  }

  rememberMeta(pieza);
  scheduleSave();
  renderInspector(true);
  notify();
  toast('Ficha guardada.', 'success', 2200);
}

function focusField(label) {
  const key = fieldByLabel[label];
  if (!key) return;
  const input = inspector.querySelector(`[data-field="${key}"]`);
  input?.focus();
}

function placeAtCentroid(pieza) {
  const center = polygonCentroid(pieza.polygon);
  const y = Math.max(0, (pieza.bbox?.y ?? center.y) - 10);
  placePiece(pieza.id, center.x, y);
  if (!hasRequired(pieza)) {
    toast('Pieza ubicada. Completa estimación y generador.', 'warn', 4600);
  } else {
    toast('Pieza ubicada en el croquis.', 'success', 2400);
  }
}

function renderInspector(force = false) {
  if (!inspector) return;
  const active = document.activeElement;
  if (!force && state.sel.piezaId && inspector.dataset.pieceId === state.sel.piezaId &&
    active && inspector.contains(active) && /^(INPUT|TEXTAREA|SELECT)$/.test(active.tagName)) {
    return;
  }

  const edificio = getEdificio();
  const bloque = getBloque();
  const croquis = getCroquis();
  const pieza = getPieza();
  inspector.dataset.pieceId = state.sel.piezaId || '';
  clear(inspector);

  if (!edificio) {
    inspector.append(
      el('div', { class: 'insp-kicker' }, 'Proyecto'),
      el('h2', { class: 'insp-title' }, 'Sin edificios'),
      el('p', { class: 'insp-sub' }, 'Crea un edificio / cuerpo para empezar.'),
      el('div', { class: 'insp-actions' },
        el('button', { class: 'btn primary', type: 'button', dataset: { action: 'new-edificio' } }, 'Nuevo edificio')
      )
    );
    return;
  }

  if (!croquis) {
    inspector.append(
      el('div', { class: 'insp-kicker' }, 'Edificio'),
      el('h2', { class: 'insp-title' }, edificio.nombre),
      el('p', { class: 'insp-sub' }, bloque ? `Bloque: ${bloque.nombre}` : 'Sin bloques'),
      el('div', { class: 'insp-section' },
        el('h3', {}, 'Bloques'),
        el('div', { class: 'hint' }, `${edificio.bloques.length} bloques · ${edificio.plantas.length} plantas`),
        el('div', { class: 'insp-actions' },
          el('button', { class: 'btn small', type: 'button', dataset: { action: 'new-bloque' } }, '+ Bloque'),
          el('button', { class: 'btn small', type: 'button', dataset: { action: 'new-planta' } }, '+ Planta')
        )
      ),
      el('div', { class: 'insp-section' },
        el('h3', {}, 'Croquis'),
        el('div', { class: 'hint' }, 'Este bloque todavía no tiene croquis.'),
        el('div', { class: 'insp-actions' },
          el('button', { class: 'btn primary', type: 'button', dataset: { action: 'new-croquis' } }, 'Subir croquis')
        )
      )
    );
    return;
  }

  if (pieza) {
    renderPieceInspector(edificio, croquis, pieza);
    return;
  }

  const counts = pieceCounts(croquis);
  const unusedAuto = croquis.piezas.filter(isUnusedAuto).length;
  const plantas = edificio.plantas;
  const plantaSelect = el('select', { class: 'input', dataset: { plantaSelect: '1' } },
    el('option', { value: '' }, '— Sin planta —'),
    ...plantas.map((planta) => el('option', { value: planta.id }, planta.nombre))
  );
  plantaSelect.value = croquis.plantaId || '';
  const planta = currentPlanta();

  const scale = croquis.calibracion;
  const pxPerMeter = scale ? Math.hypot(scale.x2 - scale.x1, scale.y2 - scale.y1) / scale.real : null;

  inspector.append(
    el('div', { class: 'insp-kicker' }, `${edificio.nombre}${bloque ? ` · ${bloque.nombre}` : ''}`),
    el('h2', { class: 'insp-title' }, croquis.nombre),
    el('p', { class: 'insp-sub' }, `Área de dibujo ${Math.round(croquis.crop.w)} × ${Math.round(croquis.crop.h)} px`),

    el('div', { class: 'insp-section' },
      el('h3', {}, 'Ubicación en planta'),
      el('label', { class: 'field' }, el('span', {}, 'Planta esquemática'), plantaSelect),
      el('div', { class: 'hint', style: { marginBottom: '8px' } },
        planta
          ? croquis.cue
            ? 'Ubicación marcada. Puedes ajustarla cuando quieras.'
            : 'La planta está asignada, pero falta marcar la fachada.'
          : 'Este edificio todavía no tiene plantas.'
      ),
      el('div', { class: 'insp-actions' },
        el('button', { class: 'btn', type: 'button', dataset: { action: 'open-cue' } }, 'Ubicar en planta'),
        !plantas.length
          ? el('button', { class: 'btn small', type: 'button', dataset: { action: 'new-planta' } }, '+ Planta')
          : null
      )
    ),

    el('div', { class: 'insp-section' },
      el('h3', {}, 'Escala y área'),
      el('div', { class: 'hint', style: { marginBottom: '8px' } },
        scale
          ? `Calibrada: ${pxPerMeter.toFixed(1)} px/m · referencia ${scale.real} m`
          : 'Sin calibrar. Puedes dibujar y registrar piezas; el área se escribe a mano.'
      ),
      el('div', { class: 'insp-actions' },
        el('button', { class: 'btn small', type: 'button', dataset: { action: 'calibrate' } },
          scale ? 'Recalibrar' : 'Calibrar con 2 puntos'
        )
      )
    ),

    el('div', { class: 'insp-section' },
      el('h3', {}, 'Resumen'),
      el('div', { class: 'stat-grid' },
        el('div', { class: 'stat' }, el('b', {}, String(counts.total)), el('span', {}, 'Piezas')),
        el('div', { class: 'stat' }, el('b', {}, String(counts.placed)), el('span', {}, 'Colocadas')),
        el('div', { class: 'stat' }, el('b', {}, String(counts.pending)), el('span', {}, 'En bandeja')),
        el('div', { class: 'stat' }, el('b', {}, String(counts.incomplete)), el('span', {}, 'Incompletas'))
      ),
      el('div', { class: 'insp-actions' },
        el('button', { class: 'btn primary', type: 'button', dataset: { action: 'detect' } }, 'Detectar piezas'),
        el('button', { class: 'btn', type: 'button', dataset: { action: 'draw' } }, 'Dibujar pieza'),
        unusedAuto
          ? el('button', { class: 'btn small ghost', type: 'button', dataset: { action: 'clear-auto' } }, `Limpiar candidatos (${unusedAuto})`)
          : null
      ),
      el('p', { class: 'hint', style: { marginTop: '10px' } },
        'Después de detectar o dibujar, arrastra la miniatura desde la bandeja hasta el croquis y completa la ficha.'
      )
    )
  );
}

function renderPieceInspector(edificio, croquis, pieza) {
  const complete = hasRequired(pieza);
  const statusClass = !pieza.placed ? 'warn' : complete ? 'ok' : 'bad';
  const statusText = !pieza.placed ? 'Pendiente de ubicar' : complete ? 'Registrada' : 'Incompleta';
  const required = missingRequired(pieza);
  const optional = missingOptional(pieza);
  const suggested = suggestedArea(pieza);
  const generatorValue = String(pieza.numGenerador || '').trim();
  const invalidGenerator = Boolean(generatorValue) && !isValidGenerator(generatorValue);

  const form = el('div', {});
  form.append(field('clave', 'Clave', 'ABG204', false, pieza.clave));
  form.append(el('div', { class: 'field-row' },
    field('area', 'Área (m²)', '12.40', false, pieza.area),
    field('referencia', 'Referencia', 'Ref. plano', false, pieza.referencia)
  ));
  form.append(el('div', { class: 'field-row' },
    field('numEstimacion', 'Núm. de estimación', '1 rev. 3', true, pieza.numEstimacion),
    field('numGenerador', 'Núm. de generador', '7', true, pieza.numGenerador)
  ));
  if (invalidGenerator) {
    form.querySelector('[data-field="numGenerador"]')?.classList.add('invalid');
  }

  const nodes = [
    el('div', { class: 'insp-head' },
      el('div', {},
        el('div', { class: 'insp-kicker' }, 'Pieza seleccionada'),
        el('h2', { class: 'insp-title' }, pieza.clave || 'Sin clave')
      ),
      el('button', { class: 'icon-btn', type: 'button', title: 'Eliminar pieza', dataset: { action: 'delete-piece' } }, '×')
    ),
    el('div', { style: { display: 'flex', alignItems: 'center', gap: '8px', marginBottom: '10px' } },
      el('span', { class: `piece-status ${statusClass}` }, statusText),
      el('span', { class: 'hint' }, `${Math.round(pieza.polygon.length)} vértices`)
    ),
    pieza.thumb
      ? el('img', { class: 'piece-thumb', src: pieza.thumb, alt: '' })
      : el('div', { class: 'piece-thumb', style: { display: 'grid', placeItems: 'center', color: '#64748b' } }, 'Sin miniatura'),

    required.length
      ? el('div', { class: 'danger-box' }, `Faltan campos obligatorios: ${required.join(', ')}.`)
      : null,
    invalidGenerator
      ? el('div', { class: 'danger-box' }, 'El núm. de generador debe contener solo números.')
      : null,
    optional.length
      ? el('div', { class: 'warn-box' }, `Campos opcionales vacíos: ${optional.join(', ')}.`)
      : null,

    el('div', { class: 'insp-section' }, form),

    suggested != null
      ? el('div', { class: 'area-suggest' },
          el('span', {}, 'Área calculada: ', el('b', {}, `${suggested.toFixed(2)} m²`)),
          el('button', { class: 'btn small ghost', type: 'button', dataset: { action: 'use-area' } }, 'Usar')
        )
      : null,

    el('div', { class: 'insp-actions' },
      el('button', { class: 'btn primary', type: 'button', dataset: { action: 'save-piece' } }, 'Guardar ficha'),
      pieza.placed
        ? el('button', { class: 'btn ghost', type: 'button', dataset: { action: 'unplace-piece' } }, 'Quitar thumbstack')
        : el('button', { class: 'btn', type: 'button', dataset: { action: 'place-piece' } }, 'Colocar thumbstack')
    ),
    el('p', { class: 'hint', style: { marginTop: '10px' } },
      pieza.placed
        ? 'Puedes arrastrar el thumbstack sobre el croquis para reubicarlo.'
        : 'También puedes arrastrar la tarjeta desde la bandeja hasta el croquis.'
    )
  ];
  inspector.append(...nodes.filter(Boolean));
}

function field(key, label, placeholder, required, value) {
  const isGenerator = key === 'numGenerador';
  const wrap = el('label', { class: 'field' },
    el('span', {}, label, required ? el('span', { class: 'req' }, ' *') : null),
    el('input', {
      class: 'input',
      type: 'text',
      value: value ?? '',
      placeholder,
      dataset: { field: key },
      autocomplete: 'off',
      inputmode: isGenerator ? 'numeric' : 'text',
      pattern: isGenerator ? '[0-9]*' : null
    }),
    key === 'numEstimacion'
      ? el('span', { class: 'hint' }, 'Admite texto: 1 rev. 3 · 1 rev. 5 ins')
      : isGenerator
        ? el('span', { class: 'hint' }, 'Solo números')
        : null
  );
  return wrap;
}

/* ------------------------------------------------------------------ */
/* Tray                                                               */
/* ------------------------------------------------------------------ */

function renderTray() {
  if (!trayList) return;
  const croquis = getCroquis();
  const pieces = croquis?.piezas || [];
  const pending = pieces.filter((pieza) => !pieza.placed);
  const placed = pieces.filter((pieza) => pieza.placed);
  const current = state.trayTab === 'placed' ? placed : state.trayTab === 'all' ? pieces : pending;

  $('#count-pending').textContent = String(pending.length);
  $('#count-placed').textContent = String(placed.length);
  $('#count-all').textContent = String(pieces.length);
  $$('.tab').forEach((tab) => tab.classList.toggle('active', tab.dataset.tray === state.trayTab));

  clear(trayList);

  if (!croquis) {
    trayList.append(el('div', { class: 'tray-empty' }, 'Selecciona un croquis para ver sus piezas.'));
    return;
  }
  if (!current.length) {
    trayList.append(el('div', { class: 'tray-empty' },
      state.trayTab === 'placed'
        ? 'Todavía no hay thumbstacks colocados.'
        : state.trayTab === 'all'
          ? 'Sin piezas. Usa Detectar o Dibujar pieza.'
          : 'Bandeja vacía. Detecta piezas o dibuja una a mano.'
    ));
    return;
  }

  const counts = new Map();
  for (const pieza of pieces) {
    const key = normalizeKey(pieza.clave);
    if (key) counts.set(key, (counts.get(key) || 0) + 1);
  }

  for (const pieza of current) {
    const key = normalizeKey(pieza.clave);
    const duplicates = key ? counts.get(key) || 0 : 0;
    const card = el('div', {
      class: `thumb-card${pieza.id === state.sel.piezaId ? ' selected' : ''}`,
      dataset: { pieceId: pieza.id },
      title: `${pieza.clave || 'Sin clave'} · Est. ${pieza.numEstimacion || '—'} · Gen. ${pieza.numGenerador || '—'}`
    });

    if (pieza.thumb) {
      card.append(el('img', { src: pieza.thumb, alt: '' }));
    } else {
      card.append(el('div', { class: 'thumb-ph' }, (pieza.clave || '?').slice(0, 2).toUpperCase()));
    }

    const dotClass = !pieza.placed ? 'warn' : hasRequired(pieza) ? 'ok' : 'bad';
    const main = el('div', { class: 'tc-main' },
      el('div', { class: 'tc-title' }, pieza.clave || 'Sin clave'),
      el('div', { class: 'tc-sub' }, `Est. ${pieza.numEstimacion || '—'} · Gen. ${pieza.numGenerador || '—'}`),
      el('div', { class: 'tc-sub' },
        el('span', { class: `tc-dot ${dotClass}` }),
        pieza.placed ? ' Colocada' : ' Sin ubicar',
        duplicates > 1 ? ` · ×${duplicates}` : ''
      ),
      el('div', { class: 'tc-actions' },
        pieza.placed
          ? el('button', { class: 'tc-btn', type: 'button', dataset: { action: 'unplace' } }, 'Quitar')
          : el('button', { class: 'tc-btn primary', type: 'button', dataset: { action: 'place' } }, 'Colocar'),
        el('button', { class: 'tc-btn', type: 'button', dataset: { action: 'delete' }, title: 'Eliminar' }, '×')
      )
    );
    card.append(main);
    if (duplicates > 1) card.append(el('span', { class: 'tc-badge' }, `×${duplicates}`));
    trayList.append(card);
  }
}

function wireTray() {
  trayList.addEventListener('click', async (event) => {
    const button = event.target.closest('[data-action]');
    if (!button) return;
    event.stopPropagation();
    const card = button.closest('.thumb-card');
    if (!card) return;
    const found = findPieza(card.dataset.pieceId);
    if (!found) return;
    const action = button.dataset.action;

    if (action === 'place') {
      placeAtCentroid(found.pieza);
    } else if (action === 'unplace') {
      unplacePiece(found.pieza.id);
      toast('Thumbstack quitado del croquis.', 'info', 2200);
    } else if (action === 'delete') {
      const ok = await confirmDialog(`¿Eliminar la pieza${found.pieza.clave ? ` ${found.pieza.clave}` : ''}?`, {
        title: 'Eliminar pieza', confirmLabel: 'Eliminar', kind: 'danger'
      });
      if (ok) deletePiece(found.pieza.id);
    }
  });

  trayList.addEventListener('click', (event) => {
    if (event.target.closest('button')) return;
    const card = event.target.closest('.thumb-card');
    if (card?.dataset.pieceId) selectPieza(card.dataset.pieceId);
  });

  trayList.addEventListener('pointerdown', (event) => {
    if (event.button !== 0) return;
    if (event.target.closest('button')) return;
    const card = event.target.closest('.thumb-card');
    if (!card) return;
    const found = findPieza(card.dataset.pieceId);
    if (!found) return;

    event.preventDefault();
    const startX = event.clientX;
    const startY = event.clientY;
    let moved = false;
    let ghost = null;
    const shell = $('#canvas-shell');

    try { card.setPointerCapture(event.pointerId); } catch { /* ignore */ }
    card.classList.add('dragging');

    const makeGhost = () => {
      ghost = card.cloneNode(true);
      ghost.classList.remove('dragging', 'selected');
      ghost.classList.add('drag-ghost');
      ghost.style.left = `${event.clientX - 78}px`;
      ghost.style.top = `${event.clientY - 28}px`;
      document.body.append(ghost);
    };

    const onMove = (moveEvent) => {
      if (!moved && Math.hypot(moveEvent.clientX - startX, moveEvent.clientY - startY) > 4) {
        moved = true;
        makeGhost();
      }
      if (!moved) return;
      ghost.style.left = `${moveEvent.clientX - 78}px`;
      ghost.style.top = `${moveEvent.clientY - 28}px`;
      const over = isOverCanvas(moveEvent.clientX, moveEvent.clientY);
      shell.classList.toggle('drop-target', over);
    };

    const onUp = (upEvent) => {
      card.removeEventListener('pointermove', onMove);
      card.removeEventListener('pointerup', onUp);
      card.removeEventListener('pointercancel', onUp);
      try { card.releasePointerCapture(event.pointerId); } catch { /* ignore */ }
      card.classList.remove('dragging');
      shell.classList.remove('drop-target');
      ghost?.remove();

      if (!moved) {
        selectPieza(found.pieza.id);
        return;
      }
      if (!isOverCanvas(upEvent.clientX, upEvent.clientY)) return;

      const point = screenToImage(upEvent.clientX, upEvent.clientY);
      placePiece(found.pieza.id, point.x, point.y);
      if (!hasRequired(found.pieza)) {
        toast('Pieza ubicada. Completa estimación y generador.', 'warn', 4600);
      } else {
        toast('Pieza ubicada en el croquis.', 'success', 2400);
      }
    };

    card.addEventListener('pointermove', onMove);
    card.addEventListener('pointerup', onUp);
    card.addEventListener('pointercancel', onUp);
  });
}

/* ------------------------------------------------------------------ */
/* Help                                                               */
/* ------------------------------------------------------------------ */

function openHelp() {
  const body = el('div', {},
    el('p', { class: 'modal-text', style: { marginBottom: '10px' } },
      'Flujo recomendado para registrar y comparar piezas prefabricadas.'
    ),
    el('ol', { class: 'help-list' },
      el('li', {}, 'Crea un edificio / cuerpo. Se crea con un bloque por defecto.'),
      el('li', {}, 'Agrega una planta esquemática y recórtala para dejar solo la planta.'),
      el('li', {}, 'Sube el croquis de localización y recorta el área de dibujo.'),
      el('li', {}, 'Asigna la planta y pulsa “Ubicar” para marcar la fachada con una banda.'),
      el('li', {}, 'Pulsa “Detectar” y revisa los candidatos, o dibuja piezas a mano.'),
      el('li', {}, 'Arrastra cada miniatura desde la bandeja hasta el croquis.'),
      el('li', {}, 'Completa clave, área, referencia, núm. de estimación y núm. de generador.'),
      el('li', {}, 'Revisa “Repetidas” para ver piezas con la misma clave o referencia.')
    ),
    el('p', { class: 'hint', style: { marginTop: '12px' } },
      'La estimación admite texto (por ejemplo “1 rev. 3”); el generador solo números. Al dibujar una pieza nueva se reutilizan los últimos números válidos.'
    ),
    el('p', { class: 'hint', style: { marginTop: '12px' } },
      'Atajos: ', el('span', { class: 'kbd' }, 'V'), ' seleccionar · ',
      el('span', { class: 'kbd' }, 'P'), ' polígono · ',
      el('span', { class: 'kbd' }, 'C'), ' calibrar · ',
      el('span', { class: 'kbd' }, 'F'), ' ajustar · ',
      el('span', { class: 'kbd' }, 'Supr'), ' eliminar · ',
      el('span', { class: 'kbd' }, 'Esc'), ' cancelar.'
    ),
    el('p', { class: 'hint' }, 'Los datos se guardan en este equipo (IndexedDB). Usa Exportar para respaldar el proyecto.')
  );
  openModal({
    title: 'Guía rápida',
    body,
    wide: true,
    actions: [{ label: 'Entendido', kind: 'primary' }]
  });
}

/* ------------------------------------------------------------------ */
/* Render everything                                                  */
/* ------------------------------------------------------------------ */

export function renderAll() {
  renderHeader();
  renderSidebar();
  renderToolbar();
  renderInspector();
  renderTray();
  renderCanvas();
  renderMiniMap();
}
