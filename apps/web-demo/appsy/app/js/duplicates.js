import { allPieces, navigateToPieza } from './core.js';
import { el, openModal, toast } from './dom.js';
import { normalizeKey } from './util.js';

export function openDuplicates() {
  const rows = allPieces();
  let mode = 'clave';
  let tableHost = null;
  let summary = null;

  const select = el('select', { class: 'input', style: { maxWidth: '180px' } },
    el('option', { value: 'clave' }, 'Por clave'),
    el('option', { value: 'referencia' }, 'Por referencia')
  );

  const body = el('div', {},
    el('div', { style: { display: 'flex', alignItems: 'center', justifyContent: 'space-between', gap: '12px', marginBottom: '12px' } },
      el('div', { class: 'hint' }, 'Agrupa las piezas registradas que comparten clave o referencia.'),
      select
    ),
    summary = el('div', { class: 'hint', style: { marginBottom: '10px' } }),
    tableHost = el('div')
  );

  const render = () => {
    tableHost.innerHTML = '';
    const groups = new Map();

    for (const item of rows) {
      const value = mode === 'clave' ? item.pieza.clave : item.pieza.referencia;
      const key = normalizeKey(value);
      if (!key) continue;
      if (!groups.has(key)) groups.set(key, []);
      groups.get(key).push(item);
    }

    const repeated = Array.from(groups.entries())
      .filter(([, items]) => items.length > 1)
      .sort((a, b) => b[1].length - a[1].length || a[0].localeCompare(b[0]));

    const totalPieces = repeated.reduce((sum, [, items]) => sum + items.length, 0);
    summary.textContent = repeated.length
      ? `${repeated.length} grupos repetidos · ${totalPieces} piezas`
      : 'Todavía no hay piezas repetidas.';

    if (!repeated.length) {
      tableHost.append(el('div', { class: 'insp-empty' }, 'Cuando registres dos piezas con la misma clave o referencia, aparecerán aquí.'));
      return;
    }

    const table = el('table', { class: 'dupes' });
    const head = el('tr', {},
      el('th', {}, mode === 'clave' ? 'Clave' : 'Referencia'),
      el('th', {}, 'Estimaciones'),
      el('th', {}, 'Piezas'),
      el('th', {}, 'Ubicación')
    );
    const thead = el('thead', {}, head);
    const tbody = el('tbody');

    for (const [key, items] of repeated) {
      const estimates = Array.from(new Set(items.map((item) => String(item.pieza.numEstimacion || '').trim()).filter(Boolean)));
      const locations = el('div', { style: { display: 'flex', flexDirection: 'column', gap: '3px' } });
      for (const item of items) {
        const label = `${item.edificio.nombre} / ${item.bloque.nombre} / ${item.croquis.nombre}`;
        locations.append(el('div', { style: { display: 'flex', alignItems: 'center', gap: '6px' } },
          el('span', { class: 'muted small', style: { flex: '1', overflow: 'hidden', textOverflow: 'ellipsis', whiteSpace: 'nowrap' } }, label),
          el('button', {
            class: 'btn small ghost', type: 'button', onclick: () => {
              const ok = navigateToPieza(item.pieza.id);
              if (ok) {
                toast(`Pieza ${item.pieza.clave || ''} seleccionada.`, 'info');
                close();
              }
            }
          }, 'Ver')
        ));
      }

      const refs = Array.from(new Set(items.map((item) => String(item.pieza.referencia || '').trim()).filter(Boolean)));
      const areas = Array.from(new Set(items.map((item) => String(item.pieza.area || '').trim()).filter(Boolean)));
      const row = el('tr', {},
        el('td', {},
          el('div', { class: 'mono', style: { fontWeight: '700' } }, key),
          refs.length ? el('div', { class: 'muted small' }, refs.join(' · ')) : null,
          areas.length ? el('div', { class: 'muted small' }, `Área: ${areas.join(' · ')} m²`) : null
        ),
        el('td', {}, estimates.length
          ? estimates.map((estimate) => el('span', { class: 'chip' }, `Est. ${estimate}`))
          : el('span', { class: 'muted small' }, '—')
        ),
        el('td', {}, el('b', {}, String(items.length))),
        el('td', {}, locations)
      );
      tbody.append(row);
    }

    table.append(thead, tbody);
    tableHost.append(el('div', { class: 'table-wrap' }, table));
  };

  select.addEventListener('change', () => {
    mode = select.value;
    render();
  });

  let close = () => {};
  const modal = openModal({
    title: 'Piezas repetidas',
    body,
    wide: true,
    actions: [{ label: 'Cerrar', kind: 'ghost' }]
  });
  close = modal.close;
  render();
}
