import { initStore, onChange, preloadSelection, ensureSelection } from './core.js';
import { initUI, renderAll } from './ui.js';
import { initPlanta } from './planta.js';

async function main() {
  try {
    await initStore();
    onChange(renderAll);
    initUI();
    initPlanta();
    ensureSelection();
    await preloadSelection();
    renderAll();
  } catch (error) {
    console.error(error);
    const empty = document.getElementById('canvas-empty');
    if (empty) {
      empty.classList.add('show');
      empty.innerHTML = '';
      const card = document.createElement('div');
      card.className = 'empty-card';
      card.innerHTML = `<h2>No se pudo iniciar</h2><p>${String(error.message || error)}</p>
        <p class="hint">Comprueba que la app se abrió con el lanzador (localhost), no como archivo suelto.</p>`;
      empty.append(card);
    }
  }
}

main();
