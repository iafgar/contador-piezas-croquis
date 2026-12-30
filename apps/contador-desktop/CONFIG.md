# config.json

`config.json` vive junto al ejecutable (misma carpeta que `app_log.txt`). Se
lee al arrancar; si no existe, se crea con los defaults. Si está mal formado, la
app usa defaults, registra un warning y no lo sobrescribe en esa sesión.

```json
{
  "theme": "light",
  "autosave": {
    "enabled": true,
    "debounce_ms": 280,
    "interval_ms": 5000,
    "max_dirty_ms": 10000
  }
}
```

- `theme`: `"light"`, `"dark"` o `"auto"` (sigue el tema claro/oscuro de
  Windows; en el archivo se guarda `"auto"`, no el valor resuelto). Default:
  `"light"`. También se puede cambiar desde `Ver > Tema` en la barra de menús;
  la app aplica el tema y guarda `config.json`.
- `autosave.enabled`: default `true`. Con `false` no se escribe nada
  automáticamente (ni timer, ni cambio de pestaña, ni pérdida de foco, ni
  cierre); `Guardar`/`Ctrl+S` sigue funcionando y cerrar con cambios sin
  guardar pide confirmación.
- `autosave.debounce_ms`, `interval_ms`, `max_dirty_ms`: enteros en
  `[1..3600000]`. Defaults: 280, 5000 y 10000.

Los campos inválidos se ignoran individualmente con un warning (se usa su
default). Al guardar desde la app se relee el archivo, se actualizan solo los
campos conocidos y se conservan claves desconocidas y su orden. Si el archivo
dejó de ser JSON válido, no se pisa.
