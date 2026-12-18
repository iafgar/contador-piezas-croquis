# Workflow de Git para desarrollo con agentes

## Principios

- `main` siempre queda limpio, lineal y construible.
- Solo se integra a `main` lo revisado y aceptado, con `merge --ff-only`.
- El plan es caro y durable: se versiona en `main` antes de implementar.
- La implementación es barata y desechable: cada intento vive en su propia rama y worktree local, sin `push`.
- Un commit limpio por feature aceptada en `main`. Los commits `wip:` solo viven en ramas `attempt/*` y se descartan al promover.
- Si un intento falla, se borran su worktree y su rama sin tocar `main` ni `origin`.

## Nomenclatura

### Ramas

Toda rama de trabajo nace como `attempt/<slug>`. Si el resultado se acepta, se promueve a su tipo definitivo:

| Prefijo | Uso |
| --- | --- |
| `plan/` | Plan aprobado de una feature (`plan/<slug>.md`) |
| `docs/` | Documentación |
| `feat/` | Nueva funcionalidad |
| `fix/` | Corrección de error |
| `refactor/` | Cambio interno sin cambio de comportamiento |
| `perf/` | Rendimiento |
| `test/` | Pruebas |
| `chore/` | Build, configuración y mantenimiento |

- `attempt/` nunca se integra a `main`.
- Un solo intento: `attempt/<slug>`.
- Varios intentos en paralelo: `attempt/<slug>-a`, `attempt/<slug>-b`, o un sufijo semántico si cambia el enfoque (`attempt/<slug>-canvas`).
- Al promover, se elimina el sufijo de variante: `attempt/<slug>-b` → `feat/<slug>`.
- `slug`: kebab-case, minúsculas, ASCII, igual al nombre del plan.

### Worktrees

Cada worktree vive fuera del checkout principal, en una carpeta hermana:

```text
../contador-piezas-croquis-worktrees/<slug>-<variante>/
```

- El nombre de la carpeta es el sufijo de la rama sin `attempt/`: rama `attempt/modales-b` → carpeta `modales-b`.
- No se usa el prefijo `attempt` en la carpeta: el directorio padre ya indica que son intentos.
- Al promover no hace falta renombrar la carpeta; se elimina al limpiar el intento.
- Configuración de OpenCode (`opencode.jsonc`):

```jsonc
{
  "worktree": {
    "directory": "../contador-piezas-croquis-worktrees"
  }
}
```

### Commits

Formato `tipo: resumen` (Conventional Commits) con resumen en español:

- `docs: agregar plan de modales`
- `feat: agregar inspector de pieza`
- `fix: corregir recorte al rotar imagen`

Tipos permitidos en `main`: `feat`, `fix`, `refactor`, `perf`, `docs`, `test`, `chore`.

## Flujo

### 1. Plan (modelo caro)

1. El modelo de planeación redacta el plan: objetivo, alcance, no-objetivos, criterios de aceptación, archivos/módulos afectados, verificación (build, pruebas, revisión manual) y riesgos.
2. Se revisa y aprueba el plan.
3. El plan se guarda como `plan/<slug>.md`, se commitea en una rama que nace como `attempt/<slug>-plan`, se promueve a `plan/<slug>` con commit `docs: agregar plan de <slug>` y se integra a `main` con `--ff-only`. Si el agente de planeación generó el plan fuera del repo, se copia a `plan/<slug>.md` antes de commitear.
4. Con el plan ya en `main`, la implementación parte de ese estado.

### 2. Implementación (modelos ligeros)

Crear uno o varios worktrees desde `main` actualizado:

```powershell
git switch main
git pull --ff-only origin main
git worktree add ..\contador-piezas-croquis-worktrees\<slug>-a -b attempt/<slug>-a main
git worktree add ..\contador-piezas-croquis-worktrees\<slug>-b -b attempt/<slug>-b main
```

Abrir una sesión de OpenCode por worktree (otra terminal con `opencode ..\contador-piezas-croquis-worktrees\<slug>-a`, o desde la TUI con `Ctrl+O` → proyecto → `→` → `Ctrl+N`).

Prompt base para cada intento:

```text
Implementa plan/<slug>.md siguiendo sus criterios de aceptación.
Trabaja únicamente en esta rama attempt/<slug>-<variante>.
Puedes hacer commits wip: de checkpoint.
No toques main, no hagas push y no modifiques otros worktrees.
Al terminar, deja el árbol limpio e informa: commits, build y pruebas ejecutadas.
```

- Cada intento usa una rama distinta; nunca dos worktrees sobre la misma rama.
- Se pueden variar modelos ligeros o enfoques entre intentos paralelos.
- Los subagentes no sirven para intentos paralelos sobre la misma feature: comparten el directorio de la sesión padre.

### 3. Evaluación

Comparar cada intento contra `main`:

```powershell
git diff main..attempt/<slug>-a
```

Revisar diff, build, pruebas y comportamiento en ejecución. Si un intento sirvió solo en parte, se hace `cherry-pick` de los commits buenos a un intento nuevo; no se promueve un intento a medias.

Si ningún intento sirve: se descartan todos, se ajusta el plan en `main` y se lanza una nueva ronda. `main` y `origin` no se tocaron.

### 4. Promoción e integración

En el worktree ganador, con el árbol limpio:

```powershell
git reset --soft main
git commit -m "feat: descripción de la feature"
git branch -m feat/<slug>
```

Si `main` avanzó mientras se trabajaba, rebasar el commit dentro del worktree:

```powershell
git rebase main
```

Luego, en el checkout principal:

```powershell
git switch main
git pull --ff-only origin main
git merge --ff-only feat/<slug>
git push origin main
```

Resultado: un commit limpio por feature aceptada, historia lineal en `main`.

### 5. Limpieza

Después del merge:

```powershell
git worktree remove ..\contador-piezas-croquis-worktrees\<slug>-a
git branch -d feat/<slug>
```

Intentos descartados:

```powershell
git worktree remove --force ..\contador-piezas-croquis-worktrees\<slug>-b
git branch -D attempt/<slug>-b
```

Las sesiones de OpenCode quedan en el historial local; se pueden archivar o dejar. Las snapshots de OpenCode no sustituyen commits ni respaldos.

## Deshacer cambios

- **Intento fallido no aceptado**: borrar worktree y rama. No afecta `main` ni `origin`.
- **Feature aceptada, aún sin push**: `git reset --hard <commit-anterior>` en `main`.
- **Feature aceptada y pusheada en repo personal**: solo como recuperación inmediata, `git reset --hard <commit-anterior>` y `git push --force-with-lease origin main`.
- **Feature ya usada o compartida**: no reescribir historia; `git revert <sha>` y commit nuevo.
- **Plan equivocado**: corregirlo con un commit de docs normal; los planes quedan versionados.

## Remoto

- `origin/main` solo recibe merges aceptados.
- Las ramas `attempt/*` no se pushean por defecto.
- Si se necesita respaldo remoto de un intento, pushear `wip/<slug>-<variante>` (nunca a `main`) y borrarla al descartar.
- `force-push` a `main` solo como recuperación en repo personal y siempre con `--force-with-lease`.

## Reglas para agentes

- No commitear ni pushear directamente a `main`; excepción solo si el humano lo pide explícitamente.
- Todo trabajo nace en `attempt/*` dentro de su worktree.
- No hacer `push` de ramas `attempt/*` salvo indicación explícita (`wip/*`).
- No hacer `force-push`.
- No usar `git clean -fd` en el checkout principal; los archivos valiosos sin rastrear pueden perderse. Los planes viven versionados en `main` y los temporales viven en el worktree del intento.
- Dejar el árbol limpio y reportar commits, build y pruebas ejecutadas.
