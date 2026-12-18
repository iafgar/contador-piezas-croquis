#pragma once

// Capa semántica de iconos de la UI sobre Material Icons.
//
// Regla: ningún botón usa ICON_MD_* directamente; todo pasa por UI_ICON_*.
// Son macros (literales de cadena) a propósito: así se concatenan en tiempo
// de compilación, igual que en la documentación de Dear ImGui:
//     ImGui::Button(UI_ICON_EDIT " Editar");
// El registro completo (nombre semántico -> glyph -> codepoint) está en
// docs/ui-icons.md.

#include "IconsMaterialDesign.h"

// Archivo / proyecto
#define UI_ICON_NUEVO       ICON_MD_NOTE_ADD      // action.new
#define UI_ICON_AGREGAR     ICON_MD_ADD           // action.add
#define UI_ICON_ABRIR       ICON_MD_FOLDER_OPEN   // action.open
#define UI_ICON_CARPETA     ICON_MD_FOLDER        // action.folder
#define UI_ICON_GUARDAR     ICON_MD_SAVE          // action.save

// Edición
#define UI_ICON_EDITAR      ICON_MD_EDIT          // action.edit
#define UI_ICON_CREAR       ICON_MD_CREATE        // action.create
#define UI_ICON_ELIMINAR    ICON_MD_DELETE        // action.delete
#define UI_ICON_COPIAR      ICON_MD_CONTENT_COPY  // action.copy
#define UI_ICON_CORTAR      ICON_MD_CONTENT_CUT   // action.cut
#define UI_ICON_PEGAR       ICON_MD_CONTENT_PASTE // action.paste
#define UI_ICON_DESHACER    ICON_MD_UNDO          // action.undo
#define UI_ICON_REHACER     ICON_MD_REDO          // action.redo

// Ventanas / navegación
#define UI_ICON_CERRAR      ICON_MD_CLOSE         // action.close
#define UI_ICON_CANCELAR    ICON_MD_CANCEL        // action.cancel
#define UI_ICON_LIMPIAR     ICON_MD_CLEAR         // action.clear
#define UI_ICON_CONFIRMAR   ICON_MD_CHECK         // action.confirm
#define UI_ICON_VOLVER      ICON_MD_ARROW_BACK    // action.back
#define UI_ICON_AJUSTES     ICON_MD_SETTINGS      // action.settings

// Vista
#define UI_ICON_BUSCAR      ICON_MD_SEARCH        // action.search
#define UI_ICON_ACTUALIZAR  ICON_MD_REFRESH       // action.refresh
#define UI_ICON_ACERCAR     ICON_MD_ZOOM_IN       // action.zoom_in
#define UI_ICON_ALEJAR      ICON_MD_ZOOM_OUT      // action.zoom_out
