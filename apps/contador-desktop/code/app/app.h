#pragma once

// Multi-document application state, document operations and frame entry point
// (PLAN.md §3.3, §6, §7.2, §8.1). The actual UI shell lives in ui_shell.h.

#include "../big-dog-fw/fw.h"
#include "model.h"
#include "doc_file.h"
#include "autosave.h"
#include "settings.h"
#include "images.h"

#define CONTADOR_NO_DOC 0xFFFFFFFFu
#define CONTADOR_CONFIRM_TEXT_CAP 560

typedef enum ToolKind
{
    Tool_Select,
    Tool_Polygon,
} ToolKind;

typedef struct DraftPolygon
{
    Vec2F32 *points;
    U32 count;
    U32 cap;
} DraftPolygon;

typedef enum TreeNodeKind
{
    TreeNode_None,
    TreeNode_Edificio,
    TreeNode_Bloque,
    TreeNode_Croquis,
    TreeNode_Planta,
} TreeNodeKind;

typedef struct IdList
{
    U64 *items;
    U32 count;
    U32 cap;
} IdList;

typedef struct DocUi
{
    U64 sel_edificio;
    U64 sel_bloque;
    U64 sel_croquis;
    U64 sel_pieza;
    U64 sel_planta;
    TreeNodeKind tree_sel_kind; // explicit selected tree node for F2
    IdList expanded_edificios;
    IdList expanded_bloques;
    UI_View2D view;
    ToolKind tool;
    DraftPolygon drawing;
    Vec2F32 drawing_pointer;
    B8 drawing_has_pointer;

    // Canvas gestures (kept in DocUi so switching tabs never shares them).
    // Persistent fields (selection, expanded lists, view, tool, drawing
    // polygon, minimap_collapsed) only change through queued actions at the
    // start of a frame. These gesture fields plus drawing_pointer/has_pointer,
    // last_canvas_click_* and canvas_rect are transient UI-local state that the
    // canvas builder may touch directly.
    B8 pan_pending;
    B8 panning;
    Vec2F32 pan_start_mouse;
    F32 pan_start_view_x;
    F32 pan_start_view_y;
    B8 vertex_dragging;
    U64 drag_pieza_id;
    U32 drag_vertex_index;
    F64 last_canvas_click_time;
    Vec2F32 last_canvas_click_pos;
    Rng2F32 canvas_rect;

    B8 minimap_collapsed;
} DocUi;

typedef struct AssetTextureEntry
{
    U64 asset_id;
    R_Texture tex;
    B8 attempted;
    B8 ok;
} AssetTextureEntry;

typedef struct AssetTextureCache
{
    AssetTextureEntry *entries;
    U32 count;
    U32 cap;
    B8 warned_error;
} AssetTextureCache;

typedef struct Doc
{
    U64 id;              // stable id for UI keys and deferred actions
    String8 path;
    Arena *arena;        // persistent arena struct (owns model + path copies)
    DocModel model;
    DocFile file;
    AutosaveState save;
    DocUi ui;
    AssetTextureCache textures;
} Doc;

typedef enum ConfirmAction
{
    Confirm_None,
    Confirm_CloseDocForce,
    Confirm_CloseWindowForce,
    Confirm_DeleteEdificio,
    Confirm_DeleteBloque,
    Confirm_DeleteCroquis,
    Confirm_DeletePieza,
    Confirm_DeletePlanta,
    Confirm_RemoveCue,
    Confirm_SavePiezaOptional,
} ConfirmAction;

typedef struct ConfirmModal
{
    B8 active;
    ConfirmAction action;
    U64 doc_id;
    U64 target_id;
    U64 target_id2;
    U64 target_id3;
    U32 title_len;
    char title[128];
    U32 message_len;
    char message[CONTADOR_CONFIRM_TEXT_CAP];
    U32 confirm_len;
    char confirm_label[64];
    U32 cancel_len;
    char cancel_label[64];
    U64 opened_ms;
} ConfirmModal;

typedef enum ModalKind
{
    Modal_None,
    Modal_Crop,
    Modal_CueEditor,
    Modal_PlantaEditor,
    Modal_TextPrompt,
    Modal_Guide,
} ModalKind;

typedef enum CropPurpose
{
    CropPurpose_Croquis,
    CropPurpose_Planta,
} CropPurpose;

typedef struct CropModalState
{
    CropPurpose purpose;
    U64 doc_id;
    U64 edificio_id;
    U64 bloque_id;
    U8 *bytes;
    USize size;
    U32 name_len;
    char name[512];
    UI_ImageCropState image;
} CropModalState;

typedef struct CueModalState
{
    U64 doc_id;
    U64 edificio_id;
    U64 croquis_id;
    U64 planta_id;
    U64 planta_asset_id;
    F32 cue_x, cue_y, cue_w, cue_h;
    B8 has_cue;
    B8 dragging;
    F32 drag_x, drag_y;
    B8 prev_has_cue;
    F32 prev_x, prev_y, prev_w, prev_h;
} CueModalState;

typedef struct PlantaEditorState
{
    U64 doc_id;
    U64 edificio_id;
    U64 planta_id;
    U64 asset_id;
    UI_TextEdit name_edit;
} PlantaEditorState;

typedef enum TextPromptKind
{
    Prompt_AddEdificio,
    Prompt_AddBloque,
    Prompt_RenameEdificio,
    Prompt_RenameBloque,
    Prompt_RenameCroquis,
} TextPromptKind;

typedef struct TextPromptState
{
    TextPromptKind kind;
    U64 doc_id;
    U64 edificio_id;
    U64 bloque_id;
    U64 croquis_id;
    UI_TextEdit edit;
    B8 focus_pending;
    U32 title_len;
    char title[128];
    U32 label_len;
    char label[128];
    U32 confirm_len;
    char confirm_label[64];
} TextPromptState;

typedef struct ModalState
{
    ModalKind kind;
    U64 opened_ms;
    CropModalState crop;
    CueModalState cue;
    PlantaEditorState planta;
    TextPromptState prompt;
} ModalState;

typedef enum InspectorField
{
    InspField_None,
    InspField_Clave,
    InspField_Eje,
    InspField_Area,
    InspField_Referencia,
    InspField_Estimacion,
    InspField_Generador,
} InspectorField;

typedef struct InspectorEdits
{
    UI_TextEdit clave;
    UI_TextEdit eje;
    UI_TextEdit area;
    UI_TextEdit referencia;
    UI_TextEdit estimacion;
    UI_TextEdit generador;
    U64 doc_id;
    U64 croquis_id;
    U64 pieza_id;
    B8 inited;
    InspectorField focus_request;
} InspectorEdits;

typedef struct TreeContextMenu
{
    B8 open;
    U64 doc_id;
    TreeNodeKind kind;
    U64 edificio_id;
    U64 bloque_id;
    U64 croquis_id;
    U64 planta_id;
} TreeContextMenu;

typedef struct InlineRenameState
{
    U64 doc_id;
    TreeNodeKind kind;
    U64 edificio_id;
    U64 bloque_id;
    U64 croquis_id;
    UI_TreeRename rename;
} InlineRenameState;

typedef enum ContadorActionKind
{
    ContadorAction_None,
    ContadorAction_NewDoc,
    ContadorAction_OpenDialog,
    ContadorAction_CloseDoc,
    ContadorAction_SwitchTab,
    ContadorAction_MoveTab,
    ContadorAction_Save,
    ContadorAction_Export,
    ContadorAction_Quit,
    ContadorAction_SetTheme,
    ContadorAction_AddEdificio,
    ContadorAction_SelectEdificio,
    ContadorAction_ConfirmAccept,
    ContadorAction_ConfirmCancel,
    ContadorAction_ShowRepetidas,
    ContadorAction_ShowExample,

    // Tree / building / block / sketch actions.
    ContadorAction_AddBloque,
    ContadorAction_AddPlanta,
    ContadorAction_AddCroquis,
    ContadorAction_SelectBloque,
    ContadorAction_SelectCroquis,
    ContadorAction_RenameEdificio,
    ContadorAction_RenameBloque,
    ContadorAction_RenameCroquis,
    ContadorAction_RequestDeleteEdificio,
    ContadorAction_RequestDeleteBloque,
    ContadorAction_RequestDeleteCroquis,
    ContadorAction_RequestDeletePieza,
    ContadorAction_RequestDeletePlanta,
    ContadorAction_OpenPlantaEditor,

    // Canvas / inspector actions.
    ContadorAction_SetTool,
    ContadorAction_FitView,
    ContadorAction_ZoomIn,
    ContadorAction_ZoomOut,
    ContadorAction_CancelInteraction,
    ContadorAction_FinishPolygon,
    ContadorAction_SavePieza,
    ContadorAction_SetCroquisPlanta,
    ContadorAction_OpenCueEditor,
    ContadorAction_OpenGuide,
    ContadorAction_SelectPieza,
    ContadorAction_SelectPlanta,
    ContadorAction_TreeSetEdificioExpanded,
    ContadorAction_TreeSetBloqueExpanded,
    ContadorAction_OpenTreeMenu,
    ContadorAction_ToggleMinimap,
    ContadorAction_CanvasFitView,
    ContadorAction_CanvasZoomAt,
    ContadorAction_CanvasPanTo,
    ContadorAction_CanvasDraftPush,
    ContadorAction_CanvasMoveVertex,
    ContadorAction_DocMarkDirty,
    ContadorAction_SetPiezaField,

    // Modal actions.
    ContadorAction_CropAccept,
    ContadorAction_CropCancel,
    ContadorAction_CueAccept,
    ContadorAction_CueCancel,
    ContadorAction_CueClearRequest,
    ContadorAction_PlantaEditorAccept,
    ContadorAction_PlantaEditorCancel,
    ContadorAction_PlantaEditorDelete,
    ContadorAction_PromptAccept,
    ContadorAction_PromptCancel,
    ContadorAction_GuideClose,

    // Inline rename lifecycle (queued by the post-build check, applied before
    // the next frame's build).
    ContadorAction_InlineRenameCommit,
    ContadorAction_InlineRenameCancel,
} ContadorActionKind;

#define CONTADOR_ACTION_TEXT_CAP 256

typedef struct ContadorUiAction
{
    ContadorActionKind kind;
    U32 index;
    U32 index2;
    U32 aux;
    U64 doc_id;
    U64 id;
    U64 id2;
    U64 id3;
    U64 id4;
    Vec2F32 point;
    Rng2F32 rect;
    F32 value;
    char text[CONTADOR_ACTION_TEXT_CAP];
    U32 text_len;
} ContadorUiAction;

#define CONTADOR_ACTION_QUEUE_CAP 64

// Actions emitted during a frame are queued and applied at the start of the
// next frame, before any UI is built. This keeps the build -> layout -> draw
// interval read-only with respect to authoritative app state.
typedef struct ContadorActionQueue
{
    ContadorUiAction items[CONTADOR_ACTION_QUEUE_CAP];
    U32 count;
} ContadorActionQueue;

function ContadorUiAction *
Contador_ActionPush(ContadorActionQueue *queue, ContadorActionKind kind)
{
    if(!queue) return null;
    if(queue->count >= CONTADOR_ACTION_QUEUE_CAP)
    {
        Assertion(false);
        return &queue->items[CONTADOR_ACTION_QUEUE_CAP - 1];
    }
    ContadorUiAction *action = &queue->items[queue->count++];
    *action = {};
    action->kind = kind;
    return action;
}

function ContadorUiAction *
Contador_ActionPushFront(ContadorActionQueue *queue, ContadorActionKind kind)
{
    if(!queue) return null;
    if(queue->count >= CONTADOR_ACTION_QUEUE_CAP)
    {
        Assertion(false);
        return Contador_ActionPush(queue, kind);
    }
    if(queue->count > 0)
    {
        Platform_MemMove(&queue->items[1], &queue->items[0], queue->count * sizeof(ContadorUiAction));
    }
    queue->count += 1;
    ContadorUiAction *action = &queue->items[0];
    *action = {};
    action->kind = kind;
    return action;
}

typedef struct ContadorApp
{
    AppSettings settings;
    Doc *docs;
    U32 doc_count;
    U32 doc_cap;
    U32 active_doc;

    U64 next_doc_id;
    Arena persist_arena; // doc array + stable arena structs
    Arena modal_arena;   // transient modal data (uploaded bytes, prompt edits)
    Arena inline_arena;  // inline tree rename buffer
    Arena inspector_arena; // inspector text edit buffers

    UI_ToastQueue toasts;
    UI_TabStripState tab_strip;
    ConfirmModal confirm;
    ModalState modal;
    TreeContextMenu tree_menu;
    InlineRenameState inline_rename;
    InspectorEdits inspector;

    ContadorActionQueue pending_actions;

    U64 now_ms;
} ContadorApp;

global_var ContadorApp g_capp = {};

// Forward declaration; implemented in ui_shell.h.
function void UI_ShellBuild(ContadorApp *app, U64 now_ms, ContadorActionQueue *actions);

//
// Small text / path / toast helpers
//

function void
Contador_SetText(char *dst, U32 cap, U32 *out_len, String8 src)
{
    B8 truncated = false;
    if(ModelText_CopyBytes(dst, cap, out_len, src, &truncated)) return;

    // Invalid UTF-8 should not reach UI strings, but never leave garbage.
    USize len = src.len;
    if(len > (USize)cap - 1) len = (USize)cap - 1;
    if(len && src.data) Platform_MemCopy(dst, src.data, len);
    dst[len] = 0;
    *out_len = (U32)len;
}

function String8
Contador_TextView(const char *data, U32 len)
{
    String8 view = {(U8 *)data, (USize)len};
    return view;
}

function String8
Contador_PathBasename(String8 path)
{
    USize start = 0;
    for(USize i = 0; i < path.len; i += 1)
    {
        if(path.data[i] == '\\' || path.data[i] == '/') start = i + 1;
    }
    String8 result = {path.data + start, path.len - start};
    return result;
}

function B8
Contador_PathEqual(String8 a, String8 b)
{
    if(a.len != b.len) return false;
    for(USize i = 0; i < a.len; i += 1)
    {
        U8 ca = a.data[i];
        U8 cb = b.data[i];
        if(ca == '/') ca = '\\';
        if(cb == '/') cb = '\\';
        if(ca >= 'A' && ca <= 'Z') ca = (U8)(ca - 'A' + 'a');
        if(cb >= 'A' && cb <= 'Z') cb = (U8)(cb - 'A' + 'a');
        if(ca != cb) return false;
    }
    return true;
}

function String8
Contador_MakeExportName(Arena *arena, String8 path)
{
    String8 base = Contador_PathBasename(path);
    if(base.len == 0) return String8_Format(arena, "documento-export.cbor");

    USize dot = base.len;
    for(USize i = base.len; i > 0; i -= 1)
    {
        if(base.data[i - 1] == '.')
        {
            dot = i - 1;
            break;
        }
    }
    if(dot > 0 && dot < base.len)
    {
        String8 stem = {base.data, dot};
        String8 ext = {base.data + dot, base.len - dot};
        return String8_Format(arena, "%.*s-export%.*s", (int)stem.len, (char *)stem.data,
                              (int)ext.len, (char *)ext.data);
    }
    return String8_Format(arena, "%.*s-export.cbor", (int)base.len, (char *)base.data);
}

function void
Contador_ToastV(ContadorApp *app, UI_ToastKind kind, U64 now_ms, const char *fmt, va_list args)
{
    char temp[UI_TOAST_TEXT_CAP];
    String8Buffer buf = String8Buffer_Fixed(temp, sizeof(temp) - 1);
    String8Buffer_PushVList(null, &buf, fmt, args);
    UI_ToastQueue_Push(&app->toasts, kind, String8{buf.data, buf.len}, now_ms);
}

function void
Contador_ToastF(ContadorApp *app, UI_ToastKind kind, U64 now_ms, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    Contador_ToastV(app, kind, now_ms, fmt, args);
    va_end(args);
}

function void
Contador_ToastError(ContadorApp *app, const char *prefix, ErrorStatus *err, U64 now_ms)
{
    String8 msg = ErrorStatus_Message(err);
    if(msg.len == 0) msg = S("sin detalle");
    Contador_ToastF(app, UI_Toast_Error, now_ms, "%s: %.*s", prefix, (int)msg.len, (char *)msg.data);
}

function void
Confirm_Open(ConfirmModal *modal, ConfirmAction action, U64 doc_id, String8 title, String8 message,
             String8 confirm_label, String8 cancel_label, U64 now_ms)
{
    *modal = {};
    modal->active = true;
    modal->action = action;
    modal->doc_id = doc_id;
    Contador_SetText(modal->title, ArrayCount(modal->title), &modal->title_len, title);
    Contador_SetText(modal->message, ArrayCount(modal->message), &modal->message_len, message);
    Contador_SetText(modal->confirm_label, ArrayCount(modal->confirm_label), &modal->confirm_len, confirm_label);
    Contador_SetText(modal->cancel_label, ArrayCount(modal->cancel_label), &modal->cancel_len, cancel_label);
    modal->opened_ms = now_ms;
}

function Doc *
Contador_ActiveDoc(ContadorApp *app)
{
    if(!app || app->active_doc == CONTADOR_NO_DOC || app->active_doc >= app->doc_count) return null;
    return &app->docs[app->active_doc];
}

function U32
Contador_FindDocById(ContadorApp *app, U64 id)
{
    for(U32 i = 0; i < app->doc_count; i += 1)
    {
        if(app->docs[i].id == id) return i;
    }
    return CONTADOR_NO_DOC;
}

function U32
Contador_FindDocByPath(ContadorApp *app, String8 path)
{
    for(U32 i = 0; i < app->doc_count; i += 1)
    {
        if(Contador_PathEqual(app->docs[i].path, path)) return i;
    }
    return CONTADOR_NO_DOC;
}

function String8
Contador_NameFromPath(Arena *arena, String8 path, const char *fallback)
{
    String8 base = Contador_PathBasename(path);
    USize dot = base.len;
    for(USize i = base.len; i > 0; i -= 1)
    {
        if(base.data[i - 1] == '.')
        {
            dot = i - 1;
            break;
        }
    }
    String8 stem = {base.data, dot};
    String8Buffer buf = String8Buffer_Alloc(arena, stem.len + 8);
    B8 pending_space = false;
    for(USize i = 0; i < stem.len; i += 1)
    {
        U8 c = stem.data[i];
        if(c == '-' || c == '_' || c == '\t' || c == '\r' || c == '\n')
        {
            if(buf.len > 0) pending_space = true;
            continue;
        }
        if(pending_space)
        {
            String8Buffer_PushBytes(arena, &buf, " ", 1);
            pending_space = false;
        }
        String8Buffer_PushBytes(arena, &buf, &c, 1);
    }
    String8 result = String8Buffer_View(&buf);
    result = Model_Trim(result);
    if(result.len == 0)
    {
        result = String8_FromCString(fallback ? fallback : "imagen");
    }
    // Ensure the returned view lives in the arena (the buffer does, but trim
    // advances the pointer, which is still inside the same allocation).
    return result;
}

function void
Contador_DraftClear(DocUi *ui)
{
    if(!ui) return;
    ui->drawing.count = 0;
    ui->drawing_has_pointer = false;
}

function void
Contador_DraftPush(Doc *doc, Vec2F32 point)
{
    if(!doc) return;
    DraftPolygon *draft = &doc->ui.drawing;
    draft->points = (Vec2F32 *)Model_ArrayGrow(doc->arena, draft->points, draft->count,
                                              &draft->cap, draft->count + 1, sizeof(Vec2F32));
    draft->points[draft->count++] = point;
}

function B8
IdList_Contains(const IdList *list, U64 id)
{
    if(!list || id == 0) return false;
    for(U32 i = 0; i < list->count; i += 1)
    {
        if(list->items[i] == id) return true;
    }
    return false;
}

function void
IdList_Add(Arena *arena, IdList *list, U64 id)
{
    if(!arena || !list || id == 0 || IdList_Contains(list, id)) return;
    list->items = (U64 *)Model_ArrayGrow(arena, list->items, list->count, &list->cap,
                                         list->count + 1, sizeof(U64));
    list->items[list->count++] = id;
}

function void
IdList_Remove(IdList *list, U64 id)
{
    if(!list || id == 0) return;
    for(U32 i = 0; i < list->count; i += 1)
    {
        if(list->items[i] == id)
        {
            list->items[i] = list->items[list->count - 1];
            list->count -= 1;
            return;
        }
    }
}

function B8
Contador_TreeEdificioExpanded(const Doc *doc, U64 edificio_id)
{
    return doc && IdList_Contains(&doc->ui.expanded_edificios, edificio_id);
}

function B8
Contador_TreeBloqueExpanded(const Doc *doc, U64 bloque_id)
{
    return doc && IdList_Contains(&doc->ui.expanded_bloques, bloque_id);
}

function void
Contador_TreeSetEdificioExpanded(Doc *doc, U64 edificio_id, B8 expanded)
{
    if(!doc) return;
    if(expanded) IdList_Add(doc->arena, &doc->ui.expanded_edificios, edificio_id);
    else IdList_Remove(&doc->ui.expanded_edificios, edificio_id);
}

function void
Contador_TreeSetBloqueExpanded(Doc *doc, U64 bloque_id, B8 expanded)
{
    if(!doc) return;
    if(expanded) IdList_Add(doc->arena, &doc->ui.expanded_bloques, bloque_id);
    else IdList_Remove(&doc->ui.expanded_bloques, bloque_id);
}

function UI_Key
Contador_TreeMenuKey(void)
{
    return UI_KeyFromString(UI_KeyZero(), S("###tree_context_menu"));
}

function void
Contador_TreeMenuDismiss(ContadorApp *app)
{
    if(!app) return;
    if(app->tree_menu.open && UI_KeyMatch(g_ui.open_popup_key, Contador_TreeMenuKey()))
    {
        UI_MenuClose();
    }
    app->tree_menu = {};
}

function void
Contador_ResetView(Doc *doc)
{
    if(!doc) return;
    doc->ui.view.ready = false;
    doc->ui.view.scale = 1.0f;
    doc->ui.view.x = 0.0f;
    doc->ui.view.y = 0.0f;
    doc->ui.tool = Tool_Select;
    Contador_DraftClear(&doc->ui);
    doc->ui.pan_pending = false;
    doc->ui.panning = false;
    doc->ui.vertex_dragging = false;
    doc->ui.drag_pieza_id = 0;
    doc->ui.drag_vertex_index = 0;
}

function B8
Contador_FindCroquisRef(Doc *doc, U64 croquis_id, Edificio **out_e, Bloque **out_b, Croquis **out_c)
{
    if(out_e) *out_e = null;
    if(out_b) *out_b = null;
    if(out_c) *out_c = null;
    if(!doc || croquis_id == 0) return false;
    Proyecto *project = &doc->model.proyecto;
    for(U32 ei = 0; ei < project->edificio_count; ei += 1)
    {
        Edificio *e = &project->edificios[ei];
        for(U32 bi = 0; bi < e->bloque_count; bi += 1)
        {
            Bloque *b = &e->bloques[bi];
            for(U32 ci = 0; ci < b->croquis_count; ci += 1)
            {
                if(b->croquis[ci].id == croquis_id)
                {
                    if(out_e) *out_e = e;
                    if(out_b) *out_b = b;
                    if(out_c) *out_c = &b->croquis[ci];
                    return true;
                }
            }
        }
    }
    return false;
}

function B8
Contador_FindBloqueRef(Doc *doc, U64 bloque_id, Edificio **out_e, Bloque **out_b)
{
    if(out_e) *out_e = null;
    if(out_b) *out_b = null;
    if(!doc || bloque_id == 0) return false;
    Proyecto *project = &doc->model.proyecto;
    for(U32 ei = 0; ei < project->edificio_count; ei += 1)
    {
        Edificio *e = &project->edificios[ei];
        for(U32 bi = 0; bi < e->bloque_count; bi += 1)
        {
            if(e->bloques[bi].id == bloque_id)
            {
                if(out_e) *out_e = e;
                if(out_b) *out_b = &e->bloques[bi];
                return true;
            }
        }
    }
    return false;
}

function B8
Contador_FindPlantaRef(Doc *doc, U64 planta_id, Edificio **out_e, Planta **out_p)
{
    if(out_e) *out_e = null;
    if(out_p) *out_p = null;
    if(!doc || planta_id == 0) return false;
    Proyecto *project = &doc->model.proyecto;
    for(U32 ei = 0; ei < project->edificio_count; ei += 1)
    {
        Edificio *e = &project->edificios[ei];
        for(U32 pi = 0; pi < e->planta_count; pi += 1)
        {
            if(e->plantas[pi].id == planta_id)
            {
                if(out_e) *out_e = e;
                if(out_p) *out_p = &e->plantas[pi];
                return true;
            }
        }
    }
    return false;
}

function B8
Contador_FindPiezaRef(Doc *doc, U64 croquis_id, U64 pieza_id, Edificio **out_e, Bloque **out_b,
                 Croquis **out_c, Pieza **out_p)
{
    if(out_e) *out_e = null;
    if(out_b) *out_b = null;
    if(out_c) *out_c = null;
    if(out_p) *out_p = null;
    Croquis *c = null;
    Edificio *e = null;
    Bloque *b = null;
    if(!Contador_FindCroquisRef(doc, croquis_id, &e, &b, &c)) return false;
    Pieza *p = null;
    if(croquis_id != 0)
    {
        p = Croquis_FindPieza(c, pieza_id);
    }
    if(!p)
    {
        // Fall back to searching the whole document by piece id.
        Proyecto *project = &doc->model.proyecto;
        for(U32 ei = 0; ei < project->edificio_count && !p; ei += 1)
        {
            Edificio *ee = &project->edificios[ei];
            for(U32 bi = 0; bi < ee->bloque_count && !p; bi += 1)
            {
                Bloque *bb = &ee->bloques[bi];
                for(U32 ci = 0; ci < bb->croquis_count && !p; ci += 1)
                {
                    Croquis *cc = &bb->croquis[ci];
                    for(U32 pi = 0; pi < cc->pieza_count; pi += 1)
                    {
                        if(cc->piezas[pi].id == pieza_id)
                        {
                            e = ee;
                            b = bb;
                            c = cc;
                            p = &cc->piezas[pi];
                            break;
                        }
                    }
                }
            }
        }
    }
    if(!p || !c) return false;
    if(out_e) *out_e = e;
    if(out_b) *out_b = b;
    if(out_c) *out_c = c;
    if(out_p) *out_p = p;
    return true;
}

function Croquis *
Contador_SelectedCroquis(Doc *doc, Edificio **out_e, Bloque **out_b)
{
    if(out_e) *out_e = null;
    if(out_b) *out_b = null;
    if(!doc) return null;
    Edificio *e = Model_FindEdificio(&doc->model, doc->ui.sel_edificio);
    if(!e) return null;
    Bloque *b = Edificio_FindBloque(e, doc->ui.sel_bloque);
    if(!b) return null;
    Croquis *c = Bloque_FindCroquis(b, doc->ui.sel_croquis);
    if(!c) return null;
    if(out_e) *out_e = e;
    if(out_b) *out_b = b;
    return c;
}

function Pieza *
Contador_SelectedPieza(Doc *doc, Edificio **out_e, Bloque **out_b, Croquis **out_c)
{
    Croquis *c = Contador_SelectedCroquis(doc, out_e, out_b);
    if(!c) return null;
    Pieza *p = Croquis_FindPieza(c, doc->ui.sel_pieza);
    if(!p && doc->ui.sel_pieza) doc->ui.sel_pieza = 0;
    if(out_c) *out_c = c;
    return p;
}

// Validates the current selection. A document with no active selection stays
// that way (all collapsed / empty canvas), so this never picks the first node
// of a non-empty document; within an already selected building it fills in the
// first block/sketch as before.
function void
Contador_EnsureSelection(Doc *doc)
{
    if(!doc) return;
    if(doc->ui.sel_edificio == 0)
    {
        doc->ui.sel_bloque = 0;
        doc->ui.sel_croquis = 0;
        doc->ui.sel_pieza = 0;
        doc->ui.sel_planta = 0;
        doc->ui.tree_sel_kind = TreeNode_None;
        return;
    }

    Edificio *e = Model_FindEdificio(&doc->model, doc->ui.sel_edificio);
    if(!e)
    {
        doc->ui.sel_edificio = 0;
        doc->ui.sel_bloque = 0;
        doc->ui.sel_croquis = 0;
        doc->ui.sel_pieza = 0;
        doc->ui.sel_planta = 0;
        doc->ui.tree_sel_kind = TreeNode_None;
        return;
    }

    Bloque *b = null;
    Croquis *c = null;
    if(doc->ui.sel_croquis != 0)
    {
        for(U32 bi = 0; bi < e->bloque_count; bi += 1)
        {
            Croquis *found = Bloque_FindCroquis(&e->bloques[bi], doc->ui.sel_croquis);
            if(found)
            {
                b = &e->bloques[bi];
                c = found;
                break;
            }
        }
    }
    if(!b)
    {
        b = Edificio_FindBloque(e, doc->ui.sel_bloque);
        if(!b && e->bloque_count) b = &e->bloques[0];
    }
    if(!b)
    {
        doc->ui.sel_bloque = 0;
        doc->ui.sel_croquis = 0;
        doc->ui.sel_pieza = 0;
        if(doc->ui.tree_sel_kind == TreeNode_Bloque ||
           doc->ui.tree_sel_kind == TreeNode_Croquis)
        {
            doc->ui.tree_sel_kind = TreeNode_Edificio;
        }
        return;
    }
    doc->ui.sel_bloque = b->id;

    if(!c)
    {
        c = doc->ui.sel_croquis ? Bloque_FindCroquis(b, doc->ui.sel_croquis) : null;
        if(!c && b->croquis_count) c = &b->croquis[0];
    }
    if(!c)
    {
        doc->ui.sel_croquis = 0;
        doc->ui.sel_pieza = 0;
        if(doc->ui.tree_sel_kind == TreeNode_Croquis)
        {
            doc->ui.tree_sel_kind = TreeNode_Bloque;
        }
        return;
    }
    doc->ui.sel_croquis = c->id;
    if(doc->ui.sel_pieza != 0 && !Croquis_FindPieza(c, doc->ui.sel_pieza))
    {
        doc->ui.sel_pieza = 0;
    }
}

function void
Contador_SelectEdificio(Doc *doc, U64 edificio_id)
{
    if(!doc) return;
    Edificio *e = Model_FindEdificio(&doc->model, edificio_id);
    if(!e) return;
    doc->ui.sel_edificio = e->id;
    doc->ui.sel_bloque = 0;
    doc->ui.sel_croquis = 0;
    doc->ui.sel_pieza = 0;
    doc->ui.sel_planta = 0;
    doc->ui.tree_sel_kind = TreeNode_Edificio;
    Contador_EnsureSelection(doc);
    Contador_ResetView(doc);
}

function void
Contador_SelectBloque(Doc *doc, U64 bloque_id)
{
    if(!doc) return;
    Edificio *e = null;
    Bloque *b = null;
    if(!Contador_FindBloqueRef(doc, bloque_id, &e, &b)) return;
    doc->ui.sel_edificio = e->id;
    doc->ui.sel_bloque = b->id;
    doc->ui.sel_croquis = 0;
    doc->ui.sel_pieza = 0;
    doc->ui.sel_planta = 0;
    doc->ui.tree_sel_kind = TreeNode_Bloque;
    Contador_EnsureSelection(doc);
    Contador_ResetView(doc);
}

function void
Contador_SelectCroquis(Doc *doc, U64 croquis_id)
{
    if(!doc) return;
    Edificio *e = null;
    Bloque *b = null;
    Croquis *c = null;
    if(!Contador_FindCroquisRef(doc, croquis_id, &e, &b, &c)) return;
    doc->ui.sel_edificio = e->id;
    doc->ui.sel_bloque = b->id;
    doc->ui.sel_croquis = c->id;
    doc->ui.sel_pieza = 0;
    doc->ui.sel_planta = 0;
    doc->ui.tree_sel_kind = TreeNode_Croquis;
    Contador_EnsureSelection(doc);
    Contador_ResetView(doc);
}

//
// Per-document asset texture cache (lazy, released on close)
//

function void
Contador_TexturesRelease(Doc *doc)
{
    if(!doc) return;
    for(U32 i = 0; i < doc->textures.count; i += 1)
    {
        if(doc->textures.entries[i].ok)
        {
            R_TextureRelease(&doc->textures.entries[i].tex);
        }
    }
    doc->textures.entries = null;
    doc->textures.count = 0;
    doc->textures.cap = 0;
    doc->textures.warned_error = false;
}

function R_Texture *
Contador_TextureLookup(Doc *doc, U64 asset_id)
{
    if(!doc || asset_id == 0) return null;
    for(U32 i = 0; i < doc->textures.count; i += 1)
    {
        AssetTextureEntry *entry = &doc->textures.entries[i];
        if(entry->asset_id == asset_id)
        {
            return (entry->attempted && entry->ok) ? &entry->tex : null;
        }
    }
    return null;
}

function R_Texture *
Contador_TextureEnsure(Doc *doc, U64 asset_id, ErrorStatus *err)
{
    if(!doc || asset_id == 0) return null;
    AssetTextureCache *cache = &doc->textures;
    for(U32 i = 0; i < cache->count; i += 1)
    {
        if(cache->entries[i].asset_id == asset_id)
        {
            return (cache->entries[i].attempted && cache->entries[i].ok)
                       ? &cache->entries[i].tex
                       : null;
        }
    }

    cache->entries = (AssetTextureEntry *)Model_ArrayGrow(doc->arena, cache->entries, cache->count,
                                                          &cache->cap, cache->count + 1,
                                                          sizeof(AssetTextureEntry));
    U32 index = cache->count++;
    AssetTextureEntry *entry = &cache->entries[index];
    *entry = {};
    entry->asset_id = asset_id;
    entry->attempted = true;

    Asset *asset = Model_FindAsset(&doc->model, asset_id);
    if(!asset)
    {
        entry->ok = false;
        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "El asset %llu no existe en el documento",
                        (unsigned long long)asset_id);
        return null;
    }

    R_Texture tex = {};
    ErrorStatus local_err = {};
    if(asset->bytes && asset->size &&
       R_TextureFromImageMemory(asset->bytes, asset->size, false, &tex, &local_err))
    {
        entry->tex = tex;
        entry->ok = true;
        return &entry->tex;
    }

    entry->ok = false;
    if(err)
    {
        if(ErrorStatus_IsNone(&local_err))
        {
            ErrorStatus_Set(&local_err, ErrorCode_Image_Decode, "No se pudo decodificar la imagen del asset");
        }
        *err = local_err;
    }
    return null;
}

//
// Document list / lifecycle
//

function U32
Contador_AppendDoc(ContadorApp *app, Doc *doc)
{
    app->docs = (Doc *)Model_ArrayGrow(&app->persist_arena, app->docs, app->doc_count, &app->doc_cap,
                                       app->doc_count + 1, sizeof(Doc));
    U32 index = app->doc_count++;
    app->docs[index] = *doc;
    return index;
}

function void
Contador_RemoveDocAt(ContadorApp *app, U32 index)
{
    if(index >= app->doc_count) return;
    Doc *doc = &app->docs[index];
    Contador_TexturesRelease(doc);
    DocFile_Close(&doc->file);
    if(doc->arena)
    {
        Arena_Release(doc->arena);
        doc->arena = null;
    }

    if(index + 1 < app->doc_count)
    {
        Platform_MemMove(&app->docs[index], &app->docs[index + 1],
                         sizeof(Doc) * (USize)(app->doc_count - index - 1));
    }
    app->doc_count -= 1;
    if(app->doc_count > 0) app->docs[app->doc_count] = {};

    if(app->doc_count == 0)
    {
        app->active_doc = CONTADOR_NO_DOC;
    }
    else if(app->active_doc == index)
    {
        if(index >= app->doc_count) app->active_doc = app->doc_count - 1;
    }
    else if(app->active_doc != CONTADOR_NO_DOC && app->active_doc > index)
    {
        app->active_doc -= 1;
    }
}

function void
Contador_RemoveAllDocsForce(ContadorApp *app)
{
    while(app->doc_count > 0)
    {
        Contador_RemoveDocAt(app, app->doc_count - 1);
    }
    app->active_doc = CONTADOR_NO_DOC;
}

//
// Document operations
//

typedef enum DocFileKind
{
    DocFileKind_Unknown,
    DocFileKind_Cbor,
    DocFileKind_LegacyJson,
} DocFileKind;

function DocFileKind
Contador_DetectFileKind(String8 path, ErrorStatus *err)
{
    PlatformFileInfo info = {};
    if(!Platform_FileGetInfo(path, &info, err)) return DocFileKind_Unknown;
    if(!info.exists)
    {
        ErrorStatus_Set(err, ErrorCode_Platform_FileNotFound, "No existe el archivo '%.*s'",
                        (int)path.len, (char *)path.data);
        return DocFileKind_Unknown;
    }

    USize cap = (USize)info.size + Kibibyte(64);
    if(cap < Mebibyte(1)) cap = Mebibyte(1);
    Arena temp = Arena_Alloc(cap, 8);
    File raw = {};
    DocFileKind kind = DocFileKind_Unknown;
    if(!Platform_FileLoad(&temp, path, &raw, err))
    {
        Arena_Release(&temp);
        return DocFileKind_Unknown;
    }

    if(raw.size >= 4 && raw.content[0] == 'P' && raw.content[1] == 'Z' &&
       raw.content[2] == 'C' && raw.content[3] == 'B')
    {
        kind = DocFileKind_Cbor;
    }
    else
    {
        USize at = 0;
        if(raw.size >= 3 && raw.content[0] == 0xEF && raw.content[1] == 0xBB && raw.content[2] == 0xBF)
        {
            at = 3;
        }
        while(at < raw.size && (raw.content[at] == ' ' || raw.content[at] == '\t' ||
                                raw.content[at] == '\r' || raw.content[at] == '\n'))
        {
            at += 1;
        }
        if(at < raw.size && (raw.content[at] == '{' || raw.content[at] == '['))
        {
            kind = DocFileKind_LegacyJson;
        }
        else
        {
            ErrorStatus_Set(err, ErrorCode_File_Format, "El archivo no es un documento .cbor válido");
        }
    }

    Arena_Release(&temp);
    return kind;
}

function B8
Contador_CreateNewDoc(ContadorApp *app, String8 path, U64 now_ms)
{
    U32 existing = Contador_FindDocByPath(app, path);
    if(existing != CONTADOR_NO_DOC)
    {
        app->active_doc = existing;
        Contador_ToastF(app, UI_Toast_Info, now_ms, "El archivo ya está abierto.");
        return true;
    }

    Arena *doc_arena = PushStruct(&app->persist_arena, Arena);
    *doc_arena = Arena_Alloc(0, 0);

    Doc doc = {};
    doc.id = app->next_doc_id;
    doc.arena = doc_arena;
    Model_Init(&doc.model, doc_arena);
    doc.path = String8_Clone(doc_arena, path);
    Autosave_Init(&doc.save);
    Autosave_SetSettings(&doc.save, &app->settings.autosave);
    doc.ui.tool = Tool_Select;

    ErrorStatus err = {};
    if(!DocFile_WriteSnapshot(path, &doc.model, &err))
    {
        Contador_ToastError(app, "No se pudo crear el documento", &err, now_ms);
        Arena_Release(doc_arena);
        return false;
    }
    if(!DocFile_Open(path, &doc.file, &doc.model, &err))
    {
        Contador_ToastError(app, "No se pudo abrir el documento creado", &err, now_ms);
        Arena_Release(doc_arena);
        return false;
    }

    app->next_doc_id += 1;
    U32 index = Contador_AppendDoc(app, &doc);
    app->active_doc = index;
    app->confirm.active = false;
    Contador_ToastF(app, UI_Toast_Success, now_ms, "Documento creado.");
    return true;
}

function B8
Contador_OpenDocument(ContadorApp *app, String8 path, U64 now_ms)
{
    U32 existing = Contador_FindDocByPath(app, path);
    if(existing != CONTADOR_NO_DOC)
    {
        app->active_doc = existing;
        Contador_ToastF(app, UI_Toast_Info, now_ms, "El archivo ya está abierto.");
        return true;
    }

    ErrorStatus err = {};
    DocFileKind kind = Contador_DetectFileKind(path, &err);
    if(kind == DocFileKind_LegacyJson)
    {
        Contador_ToastF(app, UI_Toast_Warn, now_ms, "El archivo es JSON legacy; la importación llega en el hito 8.");
        return false;
    }
    if(kind != DocFileKind_Cbor)
    {
        if(ErrorStatus_IsNone(&err))
        {
            ErrorStatus_Set(&err, ErrorCode_File_Format, "El archivo no es un documento .cbor válido");
        }
        Contador_ToastError(app, "No se pudo abrir el archivo", &err, now_ms);
        return false;
    }

    Arena *doc_arena = PushStruct(&app->persist_arena, Arena);
    *doc_arena = Arena_Alloc(0, 0);

    Doc doc = {};
    doc.id = app->next_doc_id;
    doc.arena = doc_arena;
    Model_Init(&doc.model, doc_arena);
    doc.path = String8_Clone(doc_arena, path);
    Autosave_Init(&doc.save);
    Autosave_SetSettings(&doc.save, &app->settings.autosave);
    doc.ui.tool = Tool_Select;

    if(!DocFile_Open(path, &doc.file, &doc.model, &err))
    {
        Contador_ToastError(app, "No se pudo abrir el archivo", &err, now_ms);
        Arena_Release(doc_arena);
        return false;
    }

    Contador_EnsureSelection(&doc);
    B8 had_tail = doc.file.discarded_tail;
    String8 warning = doc.file.warning;
    app->next_doc_id += 1;
    U32 index = Contador_AppendDoc(app, &doc);
    app->active_doc = index;
    app->confirm.active = false;
    if(had_tail)
    {
        Contador_ToastF(app, UI_Toast_Warn, now_ms, "%.*s", (int)warning.len, (char *)warning.data);
    }
    else
    {
        Contador_ToastF(app, UI_Toast_Success, now_ms, "Documento abierto.");
    }
    return true;
}

function void
Contador_OpenUnsavedDocConfirm(ContadorApp *app, Doc *doc, U64 now_ms)
{
    String8 name = Contador_PathBasename(doc->path);
    if(name.len > 32) name.len = 32;
    char text[CONTADOR_CONFIRM_TEXT_CAP];
    String8Buffer buf = String8Buffer_Fixed(text, sizeof(text) - 1);
    String8Buffer_PushV(null, &buf,
                        "El documento '%.*s' tiene cambios sin guardar. Cerrar sin guardar?",
                        (int)name.len, (char *)name.data);
    Confirm_Open(&app->confirm, Confirm_CloseDocForce, doc->id,
                 S("Cambios sin guardar"), String8{buf.data, buf.len},
                 S("Cerrar sin guardar"), S("Cancelar"), now_ms);
}

function B8
Contador_TryCloseDoc(ContadorApp *app, U32 index, U64 now_ms)
{
    if(index >= app->doc_count) return true;
    Doc *doc = &app->docs[index];
    if(Autosave_IsPending(&doc->save))
    {
        if(!Autosave_AutoEnabled(&doc->save))
        {
            Contador_OpenUnsavedDocConfirm(app, doc, now_ms);
            return false;
        }

        ErrorStatus err = {};
        if(!Autosave_Flush(&doc->save, &doc->file, &doc->model, now_ms, &err))
        {
            Contador_ToastError(app, "No se pudo guardar el documento", &err, now_ms);
            String8 name = Contador_PathBasename(doc->path);
            if(name.len > 32) name.len = 32;
            char text[CONTADOR_CONFIRM_TEXT_CAP];
            String8Buffer buf = String8Buffer_Fixed(text, sizeof(text) - 1);
            String8Buffer_PushV(null, &buf, "No se pudo guardar '%.*s'. ¿Cerrar sin guardar?",
                                (int)name.len, (char *)name.data);
            Confirm_Open(&app->confirm, Confirm_CloseDocForce, doc->id,
                         S("No se pudo guardar"), String8{buf.data, buf.len},
                         S("Cerrar sin guardar"), S("Cancelar"), now_ms);
            return false;
        }
    }
    Contador_RemoveDocAt(app, index);
    return true;
}

function void
Contador_SwitchTab(ContadorApp *app, U32 index, U64 now_ms)
{
    if(index >= app->doc_count || index == app->active_doc) return;
    if(app->active_doc != CONTADOR_NO_DOC && app->active_doc < app->doc_count)
    {
        Doc *outgoing = &app->docs[app->active_doc];
        if(Autosave_IsPending(&outgoing->save) && Autosave_AutoEnabled(&outgoing->save))
        {
            ErrorStatus err = {};
            if(!Autosave_Flush(&outgoing->save, &outgoing->file, &outgoing->model, now_ms, &err))
            {
                Contador_ToastError(app, "No se pudo guardar el documento", &err, now_ms);
            }
        }
        outgoing->ui.tool = Tool_Select;
        Contador_DraftClear(&outgoing->ui);
        outgoing->ui.pan_pending = false;
        outgoing->ui.panning = false;
        outgoing->ui.vertex_dragging = false;
        outgoing->ui.drag_pieza_id = 0;
    }
    app->active_doc = index;
}

function void
Contador_MoveTab(ContadorApp *app, U32 from, U32 to)
{
    if(from >= app->doc_count || to >= app->doc_count || from == to) return;
    Doc moved = app->docs[from];
    if(from < to)
    {
        for(U32 i = from; i < to; i += 1)
        {
            app->docs[i] = app->docs[i + 1];
        }
    }
    else
    {
        for(U32 i = from; i > to; i -= 1)
        {
            app->docs[i] = app->docs[i - 1];
        }
    }
    app->docs[to] = moved;

    if(app->active_doc == from)
    {
        app->active_doc = to;
    }
    else if(from < to)
    {
        if(app->active_doc > from && app->active_doc <= to)
        {
            app->active_doc -= 1;
        }
    }
    else
    {
        if(app->active_doc >= to && app->active_doc < from)
        {
            app->active_doc += 1;
        }
    }
}

function void
Contador_SaveActive(ContadorApp *app, U64 now_ms)
{
    Doc *doc = Contador_ActiveDoc(app);
    if(!doc)
    {
        Contador_ToastF(app, UI_Toast_Info, now_ms, "No hay ningún documento activo.");
        return;
    }
    ErrorStatus err = {};
    if(!Autosave_ManualSave(&doc->save, &doc->file, &doc->model, now_ms, &err))
    {
        Contador_ToastError(app, "No se pudo guardar el proyecto", &err, now_ms);
        return;
    }
    Contador_ToastF(app, UI_Toast_Success, now_ms, "Proyecto guardado.");
}

function void
Contador_ExportActive(ContadorApp *app, U64 now_ms)
{
    Doc *doc = Contador_ActiveDoc(app);
    if(!doc)
    {
        Contador_ToastF(app, UI_Toast_Info, now_ms, "No hay ningún documento activo para exportar.");
        return;
    }

    if(Autosave_IsPending(&doc->save) && Autosave_AutoEnabled(&doc->save))
    {
        ErrorStatus flush_err = {};
        if(!Autosave_Flush(&doc->save, &doc->file, &doc->model, now_ms, &flush_err))
        {
            Contador_ToastError(app, "No se pudo guardar antes de exportar", &flush_err, now_ms);
            return;
        }
    }

    String8 default_name = Contador_MakeExportName(g_ui.frame_arena, doc->path);
    String8 out_path = {};
    ErrorStatus err = {};
    if(!Platform_DialogSaveFile(g_ui.frame_arena, default_name, PlatformFileDialog_Projects, &out_path, &err))
    {
        if(!ErrorStatus_IsNone(&err))
        {
            Contador_ToastError(app, "No se pudo elegir el destino de exportación", &err, now_ms);
        }
        return;
    }
    if(out_path.len == 0) return;

    if(Contador_PathEqual(out_path, doc->path))
    {
        Contador_ToastF(app, UI_Toast_Error, now_ms, "Elegí un archivo distinto al documento abierto.");
        return;
    }

    if(!DocFile_WriteSnapshot(out_path, &doc->model, &err))
    {
        Contador_ToastError(app, "No se pudo exportar el proyecto", &err, now_ms);
        return;
    }
    Contador_ToastF(app, UI_Toast_Success, now_ms, "Copia exportada.");
}

function void
Contador_NewDialog(ContadorApp *app, U64 now_ms)
{
    String8 path = {};
    ErrorStatus err = {};
    if(!Platform_DialogSaveFile(g_ui.frame_arena, S("nuevo.cbor"), PlatformFileDialog_Projects, &path, &err))
    {
        if(!ErrorStatus_IsNone(&err))
        {
            Contador_ToastError(app, "No se pudo elegir el archivo nuevo", &err, now_ms);
        }
        return;
    }
    if(path.len == 0) return;
    Contador_CreateNewDoc(app, path, now_ms);
}

function void
Contador_OpenDialog(ContadorApp *app, U64 now_ms)
{
    PlatformPathList list = {};
    ErrorStatus err = {};
    if(!Platform_DialogOpenFile(g_ui.frame_arena, PlatformFileDialog_Projects, true, &list, &err))
    {
        if(!ErrorStatus_IsNone(&err))
        {
            Contador_ToastError(app, "No se pudo abrir el diálogo de archivos", &err, now_ms);
        }
        return;
    }
    for(U32 i = 0; i < list.count; i += 1)
    {
        Contador_OpenDocument(app, list.paths[i], now_ms);
    }
}

function void
Confirm_OpenTargets(ConfirmModal *modal, ConfirmAction action, U64 doc_id, U64 target_id,
                    U64 target_id2, U64 target_id3, String8 title, String8 message,
                    String8 confirm_label, String8 cancel_label, U64 now_ms)
{
    Confirm_Open(modal, action, doc_id, title, message, confirm_label, cancel_label, now_ms);
    modal->target_id = target_id;
    modal->target_id2 = target_id2;
    modal->target_id3 = target_id3;
}

function void
Contador_ModalClose(ContadorApp *app)
{
    if(!app) return;
    if(app->modal.kind == Modal_Crop && app->modal.crop.image.preview_ok)
    {
        R_TextureRelease(&app->modal.crop.image.preview_tex);
    }
    Platform_MemZero(&app->modal, sizeof(app->modal));
    if(app->modal_arena.base)
    {
        Arena_SetPos(&app->modal_arena, 0);
    }
}

function U32
Contador_BlockCharForIndex(U32 index)
{
    return 'A' + (index % 26);
}

function void
Contador_OpenTextPrompt(ContadorApp *app, TextPromptKind kind, U64 doc_id, U64 edificio_id, U64 bloque_id,
                   U64 croquis_id, String8 title, String8 label, String8 initial,
                   String8 confirm_label, U64 now_ms)
{
    Contador_ModalClose(app);
    ModalState *modal = &app->modal;
    modal->kind = Modal_TextPrompt;
    modal->opened_ms = now_ms;
    modal->prompt.kind = kind;
    modal->prompt.doc_id = doc_id;
    modal->prompt.edificio_id = edificio_id;
    modal->prompt.bloque_id = bloque_id;
    modal->prompt.croquis_id = croquis_id;
    Contador_SetText(modal->prompt.title, ArrayCount(modal->prompt.title), &modal->prompt.title_len, title);
    Contador_SetText(modal->prompt.label, ArrayCount(modal->prompt.label), &modal->prompt.label_len, label);
    Contador_SetText(modal->prompt.confirm_label, ArrayCount(modal->prompt.confirm_label),
                &modal->prompt.confirm_len, confirm_label);
    modal->prompt.focus_pending = true;
    UI_TextEditInit(&app->modal_arena, &modal->prompt.edit, DOC_TEXT_NAME_CAP - 1, initial);
}

function UI_Key
Contador_InlineRenameKey(void)
{
    return UI_KeyFromString(UI_KeyZero(), S("###tree_inline_name"));
}

function void
Contador_InlineRenameEnd(ContadorApp *app)
{
    if(!app || !app->inline_rename.rename.active) return;
    if(UI_FocusEffectiveMatch(Contador_InlineRenameKey()))
    {
        UI_FocusClear();
    }
    app->inline_rename = {};
    Host_RequestFrame();
}

function void
Contador_InlineRenameCancel(ContadorApp *app)
{
    Contador_InlineRenameEnd(app);
}

// Returns false when the name is empty: the caller keeps editing in place.
function B8
Contador_InlineRenameCommit(ContadorApp *app, U64 now_ms)
{
    InlineRenameState *st = &app->inline_rename;
    if(!st->rename.active) return true;

    U32 doc_index = Contador_FindDocById(app, st->doc_id);
    if(doc_index == CONTADOR_NO_DOC)
    {
        Contador_InlineRenameEnd(app);
        return true;
    }
    Doc *doc = &app->docs[doc_index];

    String8 name = Model_Trim(String8Buffer_View(&st->rename.edit.text));
    if(name.len == 0)
    {
        Contador_ToastF(app, UI_Toast_Warn, now_ms, "El nombre no puede estar vacío.");
        return false;
    }

    B8 changed = false;
    const char *toast_text = null;
    if(st->kind == TreeNode_Edificio)
    {
        Edificio *e = Model_FindEdificio(&doc->model, st->edificio_id);
        if(!e)
        {
            Contador_InlineRenameEnd(app);
            return true;
        }
        if(!String8_Equal(ModelStr512_View(&e->nombre), name))
        {
            ModelStr512_Set(&e->nombre, name, null);
            changed = true;
        }
        toast_text = "Edificio renombrado.";
    }
    else if(st->kind == TreeNode_Bloque)
    {
        Edificio *e = Model_FindEdificio(&doc->model, st->edificio_id);
        Bloque *b = Edificio_FindBloque(e, st->bloque_id);
        if(!e || !b)
        {
            Contador_InlineRenameEnd(app);
            return true;
        }
        if(!String8_Equal(ModelStr512_View(&b->nombre), name))
        {
            ModelStr512_Set(&b->nombre, name, null);
            changed = true;
        }
        toast_text = "Bloque renombrado.";
    }
    else if(st->kind == TreeNode_Croquis)
    {
        Edificio *e = null;
        Bloque *b = null;
        Croquis *c = null;
        if(!Contador_FindCroquisRef(doc, st->croquis_id, &e, &b, &c))
        {
            Contador_InlineRenameEnd(app);
            return true;
        }
        if(!String8_Equal(ModelStr512_View(&c->nombre), name))
        {
            ModelStr512_Set(&c->nombre, name, null);
            changed = true;
        }
        toast_text = "Croquis renombrado.";
    }

    if(changed)
    {
        Autosave_MarkDirty(&doc->save, now_ms);
        if(toast_text)
        {
            Contador_ToastF(app, UI_Toast_Success, now_ms, "%s", toast_text);
        }
    }
    Contador_InlineRenameEnd(app);
    return true;
}

function void
Contador_BeginInlineRename(ContadorApp *app, Doc *doc, TreeNodeKind kind, U64 edificio_id, U64 bloque_id,
                      U64 croquis_id, U64 now_ms)
{
    if(!app || !doc) return;
    if(app->inline_rename.rename.active)
    {
        if(!Contador_InlineRenameCommit(app, now_ms)) return;
    }

    String8 initial = {};
    if(kind == TreeNode_Edificio)
    {
        Edificio *e = Model_FindEdificio(&doc->model, edificio_id);
        if(!e) return;
        initial = ModelStr512_View(&e->nombre);
    }
    else if(kind == TreeNode_Bloque)
    {
        Edificio *e = Model_FindEdificio(&doc->model, edificio_id);
        Bloque *b = Edificio_FindBloque(e, bloque_id);
        if(!e || !b) return;
        Contador_TreeSetEdificioExpanded(doc, e->id, true);
        initial = ModelStr512_View(&b->nombre);
    }
    else if(kind == TreeNode_Croquis)
    {
        Edificio *e = null;
        Bloque *b = null;
        Croquis *c = null;
        if(!Contador_FindCroquisRef(doc, croquis_id, &e, &b, &c)) return;
        Contador_TreeSetEdificioExpanded(doc, e->id, true);
        Contador_TreeSetBloqueExpanded(doc, b->id, true);
        initial = ModelStr512_View(&c->nombre);
    }
    else
    {
        return;
    }

    if(app->inline_arena.base)
    {
        Arena_SetPos(&app->inline_arena, 0);
    }

    InlineRenameState *st = &app->inline_rename;
    Platform_MemZero(st, sizeof(*st));
    st->rename.active = true;
    st->doc_id = doc->id;
    st->kind = kind;
    st->edificio_id = edificio_id;
    st->bloque_id = bloque_id;
    st->croquis_id = croquis_id;
    st->rename.focus_pending = true;
    UI_TextEditInit(&app->inline_arena, &st->rename.edit, DOC_TEXT_NAME_CAP - 1, initial);
    st->rename.edit.mark = 0;
    st->rename.edit.cursor = st->rename.edit.text.len;
    UI_TextUpdatePreferredColumn(&st->rename.edit);
    st->rename.edit.blink_t = 0.0f;
}

function void
Contador_InlineRenameAfterBuild(ContadorApp *app, ContadorActionQueue *actions, U64 now_ms, B8 focus_lost)
{
    (void)now_ms;
    InlineRenameState *st = &app->inline_rename;
    if(!st->rename.active) return;
    if(!st->rename.built_this_frame)
    {
        Contador_ActionPushFront(actions, ContadorAction_InlineRenameCancel);
        return;
    }

    B8 enter_event = false;
    B8 esc_event = false;
    if(st->rename.edit.was_focused)
    {
        for(U32 i = 0; i < g_ui.input.event_count; i += 1)
        {
            UI_Event *ev = &g_ui.input.events[i];
            if(ev->kind != UI_EventKind_Key || ev->repeated) continue;
            if(ev->key == VK_ESCAPE)
            {
                esc_event = true;
            }
            else if(ev->key == VK_RETURN && !(ev->mods & (UI_Mod_Ctrl | UI_Mod_Alt)))
            {
                enter_event = true;
            }
        }
    }

    if(esc_event)
    {
        Contador_ActionPushFront(actions, ContadorAction_InlineRenameCancel);
        return;
    }
    if(enter_event)
    {
        String8 name = Model_Trim(String8Buffer_View(&st->rename.edit.text));
        if(name.len == 0)
        {
            // The commit will be rejected next frame; swallow any action
            // captured behind the rename field during this frame.
            actions->count = 0;
        }
        Contador_ActionPushFront(actions, ContadorAction_InlineRenameCommit);
        return;
    }

    B8 focused_now = UI_FocusEffectiveMatch(Contador_InlineRenameKey());
    B8 clicked_outside = (g_ui.input.left_pressed || g_ui.input.right_pressed) &&
                         !st->rename.click_inside;
    B8 should_end = clicked_outside || !focused_now || focus_lost;
    if(should_end)
    {
        String8 name = Model_Trim(String8Buffer_View(&st->rename.edit.text));
        if(name.len == 0)
        {
            actions->count = 0;
        }
        Contador_ActionPushFront(actions, ContadorAction_InlineRenameCommit);
    }
}

function void
Contador_PromptAddEdificio(ContadorApp *app, U64 now_ms)
{
    Doc *doc = Contador_ActiveDoc(app);
    if(!doc) return;
    U32 number = doc->model.proyecto.edificio_count;
    String8 initial = String8_Format(g_ui.frame_arena, "Cuerpo %c", (char)Contador_BlockCharForIndex(number));
    Contador_OpenTextPrompt(app, Prompt_AddEdificio, doc->id, 0, 0, 0,
                       S("Nuevo edificio / cuerpo"), S("Nombre"), initial, S("Crear"), now_ms);
}

function void
Contador_PromptAddBloque(ContadorApp *app, Doc *doc, U64 edificio_id, U64 now_ms)
{
    if(!doc) return;
    Edificio *e = Model_FindEdificio(&doc->model, edificio_id);
    if(!e) return;
    String8 initial = String8_Format(g_ui.frame_arena, "Bloque %u", e->bloque_count + 1);
    Contador_OpenTextPrompt(app, Prompt_AddBloque, doc->id, edificio_id, 0, 0,
                       S("Nuevo bloque"), S("Nombre del bloque"), initial, S("Crear"), now_ms);
}

function void
Contador_OpenImageDialog(ContadorApp *app, CropPurpose purpose, U64 doc_id, U64 edificio_id, U64 bloque_id,
                    U64 now_ms)
{
    U32 doc_index = Contador_FindDocById(app, doc_id);
    if(doc_index == CONTADOR_NO_DOC) return;
    PlatformPathList list = {};
    ErrorStatus err = {};
    if(!Platform_DialogOpenFile(g_ui.frame_arena, PlatformFileDialog_Images, false, &list, &err))
    {
        if(!ErrorStatus_IsNone(&err))
        {
            Contador_ToastError(app, "No se pudo elegir la imagen", &err, now_ms);
        }
        return;
    }
    if(list.count == 0 || list.paths[0].len == 0) return;
    String8 path = list.paths[0];

    Contador_ModalClose(app);
    File file = {};
    if(!Platform_FileLoad(&app->modal_arena, path, &file, &err))
    {
        Contador_ToastError(app, "No se pudo leer la imagen", &err, now_ms);
        Arena_SetPos(&app->modal_arena, 0);
        return;
    }
    U32 iw = 0, ih = 0;
    if(!Image_InfoFromMemory(file.content, file.size, &iw, &ih, &err))
    {
        Contador_ToastError(app, "No se pudo abrir la imagen", &err, now_ms);
        Arena_SetPos(&app->modal_arena, 0);
        return;
    }

    ModalState *modal = &app->modal;
    modal->kind = Modal_Crop;
    modal->opened_ms = now_ms;
    modal->crop.purpose = purpose;
    modal->crop.doc_id = doc_id;
    modal->crop.edificio_id = edificio_id;
    modal->crop.bloque_id = bloque_id;
    modal->crop.bytes = file.content;
    modal->crop.size = file.size;
    String8 base = Contador_PathBasename(path);
    Contador_SetText(modal->crop.name, ArrayCount(modal->crop.name), &modal->crop.name_len, base);
    UI_ImageCropState_Init(&modal->crop.image, iw, ih);

    R_Texture preview = {};
    if(R_TextureFromImageMemory(file.content, file.size, false, &preview, &err))
    {
        modal->crop.image.preview_tex = preview;
        modal->crop.image.preview_ok = true;
    }
    else
    {
        Contador_ToastError(app, "No se pudo preparar la vista previa", &err, now_ms);
        Contador_ModalClose(app);
    }
}

function void
Contador_SyncInspectorEditsFromPieza(ContadorApp *app, const Pieza *pieza)
{
    if(!app || !pieza || !app->inspector.inited || app->inspector.pieza_id != pieza->id) return;
    InspectorEdits *ed = &app->inspector;
    String8 views[6] = {
        ModelStr256_View(&pieza->clave),
        ModelStr256_View(&pieza->eje),
        ModelStr256_View(&pieza->area),
        ModelStr256_View(&pieza->referencia),
        ModelStr256_View(&pieza->num_estimacion),
        ModelStr256_View(&pieza->num_generador),
    };
    UI_TextEdit *edits[6] = {&ed->clave, &ed->eje, &ed->area, &ed->referencia,
                             &ed->estimacion, &ed->generador};
    for(U32 i = 0; i < 6; i += 1)
    {
        String8Buffer_Set(&edits[i]->text, views[i]);
        String8Buffer_Set(&edits[i]->original, views[i]);
        edits[i]->cursor = edits[i]->mark = edits[i]->text.len;
        UI_TextUpdatePreferredColumn(edits[i]);
    }
}

function void
Contador_CommitCropModal(ContadorApp *app, U64 now_ms)
{
    ModalState *modal = &app->modal;
    if(modal->kind != Modal_Crop) return;
    CropModalState crop_state = modal->crop; // copy pointers before closing
    U32 doc_index = Contador_FindDocById(app, crop_state.doc_id);
    if(doc_index == CONTADOR_NO_DOC)
    {
        Contador_ModalClose(app);
        return;
    }
    Doc *doc = &app->docs[doc_index];
    RectPx crop = RectPx_RoundAndClamp(crop_state.image.sel_x, crop_state.image.sel_y,
                                      crop_state.image.sel_w, crop_state.image.sel_h,
                                      (S32)crop_state.image.image_w,
                                      (S32)crop_state.image.image_h);
    if(crop.w < 12 || crop.h < 12)
    {
        Contador_ToastF(app, UI_Toast_Warn, now_ms, "El recorte es demasiado pequeño (mínimo 12 x 12 px).");
        return;
    }

    String8 file_name = Contador_TextView(crop_state.name, crop_state.name_len);
    if(crop_state.purpose == CropPurpose_Croquis)
    {
        Edificio *e = Model_FindEdificio(&doc->model, crop_state.edificio_id);
        Bloque *b = Edificio_FindBloque(e, crop_state.bloque_id);
        if(!e || !b)
        {
            Contador_ToastF(app, UI_Toast_Warn, now_ms, "El bloque ya no existe.");
            Contador_ModalClose(app);
            return;
        }
        U64 asset_id = Model_AllocId(&doc->model);
        Model_AddAsset(&doc->model, asset_id, file_name, crop_state.bytes, crop_state.size,
                       crop_state.image.image_w, crop_state.image.image_h);
        String8 name = Contador_NameFromPath(g_ui.frame_arena, file_name, "Croquis");
        U64 croquis_id = Model_AllocId(&doc->model);
        Croquis *croquis = Bloque_AddCroquis(doc->model.arena, b, croquis_id, name, asset_id, crop);
        if(e->planta_count == 1)
        {
            croquis->planta_id = e->plantas[0].id;
        }
        doc->ui.sel_edificio = e->id;
        doc->ui.sel_bloque = b->id;
        doc->ui.sel_croquis = croquis_id;
        doc->ui.sel_pieza = 0;
        doc->ui.sel_planta = 0;
        doc->ui.tree_sel_kind = TreeNode_Croquis;
        Contador_TreeSetEdificioExpanded(doc, e->id, true);
        Contador_TreeSetBloqueExpanded(doc, b->id, true);
        Contador_ResetView(doc);
        Autosave_MarkDirty(&doc->save, now_ms);
        Contador_ModalClose(app);
        if(e->planta_count == 1)
        {
            Contador_ToastF(app, UI_Toast_Success, now_ms,
                       "Croquis creado. Marcá su ubicación en la planta con Ubicar.");
        }
        else
        {
            Contador_ToastF(app, UI_Toast_Success, now_ms,
                       "Croquis creado. Asígnale una planta y marcá su ubicación.");
        }
        return;
    }

    Edificio *e = Model_FindEdificio(&doc->model, crop_state.edificio_id);
    if(!e)
    {
        Contador_ToastF(app, UI_Toast_Warn, now_ms, "El edificio ya no existe.");
        Contador_ModalClose(app);
        return;
    }

    Arena temp = Arena_Alloc(0, 0);
    ImagePixels decoded = {};
    ImagePixels cropped = {};
    String8 png = {};
    ErrorStatus err = {};
    B8 ok = true;
    if(ok && !Image_DecodeMemory(&temp, crop_state.bytes, crop_state.size, &decoded, &err)) ok = false;
    if(ok && !Image_CropRGBA(&temp, decoded.pixels, decoded.width, decoded.height, crop, &cropped, &err)) ok = false;
    if(ok && !Image_EncodePNG(&temp, cropped.pixels, cropped.width, cropped.height, &png, &err)) ok = false;
    if(!ok)
    {
        Contador_ToastError(app, "No se pudo recortar la planta", &err, now_ms);
        Arena_Release(&temp);
        return;
    }

    U64 asset_id = Model_AllocId(&doc->model);
    Model_AddAsset(&doc->model, asset_id, file_name, png.data, png.len, cropped.width, cropped.height);
    String8 name = Contador_NameFromPath(g_ui.frame_arena, file_name, "Planta esquemática");
    U64 planta_id = Model_AllocId(&doc->model);
    Edificio_AddPlanta(doc->model.arena, e, planta_id, name, asset_id);
    Contador_TreeSetEdificioExpanded(doc, e->id, true);
    if(doc->ui.sel_edificio != e->id)
    {
        doc->ui.sel_edificio = e->id;
        doc->ui.sel_bloque = 0;
        doc->ui.sel_croquis = 0;
        doc->ui.sel_pieza = 0;
        doc->ui.tree_sel_kind = TreeNode_Edificio;
        Contador_EnsureSelection(doc);
        Contador_ResetView(doc);
    }
    doc->ui.sel_planta = planta_id;
    doc->ui.tree_sel_kind = TreeNode_Planta;
    Autosave_MarkDirty(&doc->save, now_ms);
    Arena_Release(&temp);
    Contador_ModalClose(app);
    Contador_ToastF(app, UI_Toast_Success, now_ms,
               "Planta agregada. Asigná la planta a un croquis y marcá su ubicación.");
}

function void
Contador_OpenCueEditor(ContadorApp *app, Doc *doc, U64 now_ms)
{
    if(!doc) return;
    Edificio *e = null;
    Bloque *b = null;
    Croquis *c = Contador_SelectedCroquis(doc, &e, &b);
    if(!c)
    {
        Contador_ToastF(app, UI_Toast_Warn, now_ms, "Seleccioná un croquis primero.");
        return;
    }
    Planta *planta = e ? Edificio_FindPlanta(e, c->planta_id) : null;
    if(!planta)
    {
        Contador_ToastF(app, UI_Toast_Warn, now_ms,
                   "Asigná una planta al croquis (o agregá una planta al edificio) antes de ubicarlo.");
        return;
    }
    if(!Model_FindAsset(&doc->model, planta->asset_id))
    {
        Contador_ToastF(app, UI_Toast_Warn, now_ms, "La imagen de la planta no está disponible.");
        return;
    }

    Contador_ModalClose(app);
    ModalState *modal = &app->modal;
    modal->kind = Modal_CueEditor;
    modal->opened_ms = now_ms;
    modal->cue.doc_id = doc->id;
    modal->cue.edificio_id = e ? e->id : doc->ui.sel_edificio;
    modal->cue.croquis_id = c->id;
    modal->cue.planta_id = planta->id;
    modal->cue.planta_asset_id = planta->asset_id;
    modal->cue.has_cue = c->has_cue;
    modal->cue.cue_x = (F32)c->cue.x;
    modal->cue.cue_y = (F32)c->cue.y;
    modal->cue.cue_w = (F32)c->cue.w;
    modal->cue.cue_h = (F32)c->cue.h;
    modal->cue.prev_has_cue = c->has_cue;
    modal->cue.prev_x = modal->cue.cue_x;
    modal->cue.prev_y = modal->cue.cue_y;
    modal->cue.prev_w = modal->cue.cue_w;
    modal->cue.prev_h = modal->cue.cue_h;
}

function void
Contador_CueAccept(ContadorApp *app, U64 now_ms)
{
    ModalState *modal = &app->modal;
    if(modal->kind != Modal_CueEditor) return;
    U32 doc_index = Contador_FindDocById(app, modal->cue.doc_id);
    if(doc_index == CONTADOR_NO_DOC)
    {
        Contador_ModalClose(app);
        return;
    }
    Doc *doc = &app->docs[doc_index];
    Edificio *e = null;
    Bloque *b = null;
    Croquis *c = null;
    if(!Contador_FindCroquisRef(doc, modal->cue.croquis_id, &e, &b, &c))
    {
        Contador_ToastF(app, UI_Toast_Warn, now_ms, "El croquis ya no existe.");
        Contador_ModalClose(app);
        return;
    }
    Planta *planta = null;
    Contador_FindPlantaRef(doc, modal->cue.planta_id, &e, &planta);
    Asset *asset = planta ? Model_FindAsset(&doc->model, planta->asset_id) : null;
    if(!planta || !asset)
    {
        Contador_ToastF(app, UI_Toast_Warn, now_ms, "La planta ya no existe.");
        Contador_ModalClose(app);
        return;
    }
    if(!modal->cue.has_cue)
    {
        Contador_ToastF(app, UI_Toast_Warn, now_ms, "Dibujá una banda sobre la planta para guardar la ubicación.");
        return;
    }
    RectPx rect = RectPx_RoundAndClamp(modal->cue.cue_x, modal->cue.cue_y, modal->cue.cue_w,
                                      modal->cue.cue_h, (S32)asset->width, (S32)asset->height);
    if(rect.w < 3 || rect.h < 3)
    {
        Contador_ToastF(app, UI_Toast_Warn, now_ms, "La banda es demasiado pequeña.");
        return;
    }
    c->planta_id = planta->id;
    c->cue = rect;
    c->has_cue = true;
    Autosave_MarkDirty(&doc->save, now_ms);
    Contador_ModalClose(app);
    Contador_ToastF(app, UI_Toast_Success, now_ms, "Ubicación guardada.");
}

function void
Contador_OpenPlantaEditor(ContadorApp *app, U64 planta_id, U64 now_ms)
{
    Doc *doc = Contador_ActiveDoc(app);
    if(!doc) return;
    Edificio *e = null;
    Planta *p = null;
    if(!Contador_FindPlantaRef(doc, planta_id, &e, &p))
    {
        Contador_ToastF(app, UI_Toast_Warn, now_ms, "La planta ya no existe.");
        return;
    }
    Contador_ModalClose(app);
    ModalState *modal = &app->modal;
    modal->kind = Modal_PlantaEditor;
    modal->opened_ms = now_ms;
    modal->planta.doc_id = doc->id;
    modal->planta.edificio_id = e->id;
    modal->planta.planta_id = p->id;
    modal->planta.asset_id = p->asset_id;
    UI_TextEditInit(&app->modal_arena, &modal->planta.name_edit, DOC_TEXT_NAME_CAP - 1,
                    ModelStr512_View(&p->nombre));
}

function void
Contador_PlantaEditorAccept(ContadorApp *app, U64 now_ms)
{
    ModalState *modal = &app->modal;
    if(modal->kind != Modal_PlantaEditor) return;
    U32 doc_index = Contador_FindDocById(app, modal->planta.doc_id);
    if(doc_index == CONTADOR_NO_DOC)
    {
        Contador_ModalClose(app);
        return;
    }
    Doc *doc = &app->docs[doc_index];
    Edificio *e = Model_FindEdificio(&doc->model, modal->planta.edificio_id);
    Planta *p = Edificio_FindPlanta(e, modal->planta.planta_id);
    if(!p)
    {
        Contador_ModalClose(app);
        return;
    }
    String8 name = Model_Trim(String8Buffer_View(&modal->planta.name_edit.text));
    if(name.len == 0)
    {
        Contador_ToastF(app, UI_Toast_Warn, now_ms, "El nombre de la planta no puede estar vacío.");
        return;
    }
    ModelStr512_Set(&p->nombre, name, null);
    Autosave_MarkDirty(&doc->save, now_ms);
    Contador_ModalClose(app);
    Contador_ToastF(app, UI_Toast_Success, now_ms, "Planta actualizada.");
}

function void
Contador_PromptAccept(ContadorApp *app, U64 now_ms)
{
    ModalState *modal = &app->modal;
    if(modal->kind != Modal_TextPrompt) return;
    U32 doc_index = Contador_FindDocById(app, modal->prompt.doc_id);
    if(doc_index == CONTADOR_NO_DOC)
    {
        Contador_ModalClose(app);
        return;
    }
    Doc *doc = &app->docs[doc_index];
    String8 text = Model_Trim(String8Buffer_View(&modal->prompt.edit.text));
    if(text.len == 0)
    {
        Contador_ToastF(app, UI_Toast_Warn, now_ms, "El nombre no puede estar vacío.");
        modal->prompt.focus_pending = true;
        return;
    }

    TextPromptKind kind = modal->prompt.kind;
    U64 edif_id = modal->prompt.edificio_id;
    U64 bloq_id = modal->prompt.bloque_id;
    U64 croq_id = modal->prompt.croquis_id;

    if(kind == Prompt_AddEdificio)
    {
        U64 id = Model_AllocId(&doc->model);
        Edificio *e = Model_AddEdificio(&doc->model, id, text);
        U64 bloque_id = Model_AllocId(&doc->model);
        Edificio_AddBloque(doc->model.arena, e, bloque_id, S("Bloque 1"));
        doc->ui.sel_edificio = id;
        doc->ui.sel_bloque = bloque_id;
        doc->ui.sel_croquis = 0;
        doc->ui.sel_pieza = 0;
        doc->ui.sel_planta = 0;
        doc->ui.tree_sel_kind = TreeNode_Edificio;
        Contador_TreeSetEdificioExpanded(doc, id, true);
        Contador_EnsureSelection(doc);
        Contador_ResetView(doc);
        Autosave_MarkDirty(&doc->save, now_ms);
        Contador_ModalClose(app);
        Contador_ToastF(app, UI_Toast_Success, now_ms, "Edificio creado.");
        return;
    }
    if(kind == Prompt_AddBloque)
    {
        Edificio *e = Model_FindEdificio(&doc->model, edif_id);
        if(!e)
        {
            Contador_ModalClose(app);
            return;
        }
        U64 id = Model_AllocId(&doc->model);
        Edificio_AddBloque(doc->model.arena, e, id, text);
        doc->ui.sel_edificio = e->id;
        doc->ui.sel_bloque = id;
        doc->ui.sel_croquis = 0;
        doc->ui.sel_pieza = 0;
        doc->ui.sel_planta = 0;
        doc->ui.tree_sel_kind = TreeNode_Bloque;
        Contador_TreeSetEdificioExpanded(doc, e->id, true);
        Contador_EnsureSelection(doc);
        Contador_ResetView(doc);
        Autosave_MarkDirty(&doc->save, now_ms);
        Contador_ModalClose(app);
        Contador_ToastF(app, UI_Toast_Success, now_ms, "Bloque creado.");
        return;
    }

    if(kind == Prompt_RenameEdificio)
    {
        Edificio *e = Model_FindEdificio(&doc->model, edif_id);
        if(e)
        {
            ModelStr512_Set(&e->nombre, text, null);
            Autosave_MarkDirty(&doc->save, now_ms);
            Contador_ToastF(app, UI_Toast_Success, now_ms, "Edificio renombrado.");
        }
    }
    else if(kind == Prompt_RenameBloque)
    {
        Edificio *e = Model_FindEdificio(&doc->model, edif_id);
        Bloque *b = Edificio_FindBloque(e, bloq_id);
        if(b)
        {
            ModelStr512_Set(&b->nombre, text, null);
            Autosave_MarkDirty(&doc->save, now_ms);
            Contador_ToastF(app, UI_Toast_Success, now_ms, "Bloque renombrado.");
        }
    }
    else if(kind == Prompt_RenameCroquis)
    {
        Edificio *e = null;
        Bloque *b = null;
        Croquis *c = null;
        if(Contador_FindCroquisRef(doc, croq_id, &e, &b, &c))
        {
            ModelStr512_Set(&c->nombre, text, null);
            Autosave_MarkDirty(&doc->save, now_ms);
            Contador_ToastF(app, UI_Toast_Success, now_ms, "Croquis renombrado.");
        }
    }
    Contador_ModalClose(app);
}

function void
Contador_RequestDeletePieza(ContadorApp *app, Doc *doc, U64 croquis_id, U64 pieza_id, U64 now_ms)
{
    if(!doc) return;
    Edificio *e = null;
    Bloque *b = null;
    Croquis *c = null;
    Pieza *p = null;
    if(!Contador_FindPiezaRef(doc, croquis_id, pieza_id, &e, &b, &c, &p)) return;
    String8 clave = Model_Trim(ModelStr256_View(&p->clave));
    char msg[CONTADOR_CONFIRM_TEXT_CAP];
    String8Buffer buf = String8Buffer_Fixed(msg, sizeof(msg) - 1);
    if(clave.len)
    {
        String8Buffer_PushV(g_ui.frame_arena, &buf, "¿Eliminar la pieza '%.*s'?", (int)clave.len,
                            (char *)clave.data);
    }
    else
    {
        String8Buffer_PushV(g_ui.frame_arena, &buf, "¿Eliminar la pieza seleccionada?");
    }
    Confirm_OpenTargets(&app->confirm, Confirm_DeletePieza, doc->id, c->id, p->id, 0,
                        S("Eliminar pieza"), String8{buf.data, buf.len}, S("Eliminar"),
                        S("Cancelar"), now_ms);
}

function void
Contador_FinishPolygon(ContadorApp *app, U64 now_ms)
{
    Doc *doc = Contador_ActiveDoc(app);
    if(!doc) return;
    Edificio *e = null;
    Bloque *b = null;
    Croquis *c = Contador_SelectedCroquis(doc, &e, &b);
    DraftPolygon *draft = &doc->ui.drawing;
    if(!c || draft->count < 3)
    {
        Contador_ToastF(app, UI_Toast_Warn, now_ms, "Un polígono necesita al menos 3 puntos.");
        Contador_DraftClear(&doc->ui);
        doc->ui.tool = Tool_Select;
        return;
    }
    PiezaBBox bbox = Pieza_BBoxFromPoints(draft->points, draft->count);
    F32 area = Pieza_PolygonArea(draft->points, draft->count);
    B8 degenerate = !bbox.valid || (bbox.max_x - bbox.min_x) < 4.0f ||
                    (bbox.max_y - bbox.min_y) < 4.0f || area < 12.0f ||
                    !Pieza_PolygonIsValid(draft->points, draft->count);
    if(degenerate)
    {
        Contador_ToastF(app, UI_Toast_Warn, now_ms,
                   "El polígono es demasiado pequeño o está fuera del área de dibujo.");
        Contador_DraftClear(&doc->ui);
        doc->ui.tool = Tool_Select;
        return;
    }
    U64 pieza_id = Model_AllocId(&doc->model);
    Croquis_AddPieza(doc->model.arena, c, pieza_id, draft->points, draft->count);
    doc->ui.sel_pieza = pieza_id;
    Contador_DraftClear(&doc->ui);
    doc->ui.tool = Tool_Select;
    Autosave_MarkDirty(&doc->save, now_ms);
    Contador_ToastF(app, UI_Toast_Success, now_ms, "Pieza creada. Completá su ficha en el inspector.");
}

function void
Contador_SavePiezaAction(ContadorApp *app, U64 now_ms)
{
    Doc *doc = Contador_ActiveDoc(app);
    if(!doc) return;
    Edificio *e = null;
    Bloque *b = null;
    Croquis *c = null;
    Pieza *p = Contador_SelectedPieza(doc, &e, &b, &c);
    if(!p) return;

    Pieza_TrimFields(p);
    Contador_SyncInspectorEditsFromPieza(app, p);
    Autosave_MarkDirty(&doc->save, now_ms);

    PiezaValidation v = Pieza_Validate(p);
    if(!v.required_ok)
    {
        B8 missing_est = v.estimacion_missing;
        B8 missing_gen = (v.generador_missing || v.generador_invalid);
        char msg[256];
        String8Buffer buf = String8Buffer_Fixed(msg, sizeof(msg) - 1);
        if(missing_est && missing_gen)
            String8Buffer_PushV(g_ui.frame_arena, &buf, "Completá Núm. de estimación y Núm. de generador (solo dígitos).");
        else if(missing_est)
            String8Buffer_PushV(g_ui.frame_arena, &buf, "Completá Núm. de estimación (obligatorio).");
        else
            String8Buffer_PushV(g_ui.frame_arena, &buf,
                                "Completá Núm. de generador con dígitos (0-9).");
        app->inspector.focus_request = missing_est ? InspField_Estimacion : InspField_Generador;
        Contador_ToastF(app, UI_Toast_Warn, now_ms, "%.*s", (int)buf.len, (char *)buf.data);
        return;
    }

    if(!v.optional_complete)
    {
        char list[256];
        String8Buffer list_buf = String8Buffer_Fixed(list, sizeof(list) - 1);
        B8 first = true;
        const char *names[4] = {"Clave", "Eje", "Área", "Referencia"};
        B8 missing[4] = {v.clave_missing, v.eje_missing, v.area_missing, v.referencia_missing};
        for(U32 i = 0; i < 4; i += 1)
        {
            if(!missing[i]) continue;
            if(!first) String8Buffer_PushV(g_ui.frame_arena, &list_buf, ", ");
            String8Buffer_PushV(g_ui.frame_arena, &list_buf, "%s", names[i]);
            first = false;
        }
        char msg[CONTADOR_CONFIRM_TEXT_CAP];
        String8Buffer buf = String8Buffer_Fixed(msg, sizeof(msg) - 1);
        String8Buffer_PushV(g_ui.frame_arena, &buf,
                            "Campos opcionales vacíos: %.*s.\n¿Guardar la ficha igualmente?",
                            (int)list_buf.len, (char *)list_buf.data);
        Confirm_OpenTargets(&app->confirm, Confirm_SavePiezaOptional, doc->id, c->id, p->id, 0,
                            S("Campos opcionales vacíos"), String8{buf.data, buf.len},
                            S("Guardar igualmente"), S("Revisar"), now_ms);
        return;
    }
    Contador_ToastF(app, UI_Toast_Success, now_ms, "Ficha guardada.");
}

function void
Contador_ApplyConfirmAccept(ContadorApp *app, U64 now_ms)
{
    if(!app->confirm.active) return;
    ConfirmAction confirm_action = app->confirm.action;
    U64 doc_id = app->confirm.doc_id;
    U64 target_id = app->confirm.target_id;
    U64 target_id2 = app->confirm.target_id2;
    app->confirm.active = false;

    if(confirm_action == Confirm_CloseDocForce)
    {
        U32 index = Contador_FindDocById(app, doc_id);
        if(index != CONTADOR_NO_DOC) Contador_RemoveDocAt(app, index);
        return;
    }
    if(confirm_action == Confirm_CloseWindowForce)
    {
        Contador_RemoveAllDocsForce(app);
        Host_RequestQuit();
        return;
    }

    U32 doc_index = Contador_FindDocById(app, doc_id);
    if(doc_index == CONTADOR_NO_DOC) return;
    Doc *doc = &app->docs[doc_index];

    if(confirm_action == Confirm_DeleteEdificio)
    {
        Edificio *doomed = Model_FindEdificio(&doc->model, target_id);
        if(doomed)
        {
            IdList_Remove(&doc->ui.expanded_edificios, doomed->id);
            for(U32 bi = 0; bi < doomed->bloque_count; bi += 1)
            {
                IdList_Remove(&doc->ui.expanded_bloques, doomed->bloques[bi].id);
            }
            if(doc->ui.tree_sel_kind == TreeNode_Planta)
            {
                for(U32 pi = 0; pi < doomed->planta_count; pi += 1)
                {
                    if(doomed->plantas[pi].id == doc->ui.sel_planta)
                    {
                        doc->ui.sel_planta = 0;
                        doc->ui.tree_sel_kind = TreeNode_None;
                        break;
                    }
                }
            }
        }
        if(Model_RemoveEdificio(&doc->model, target_id))
        {
            Contador_EnsureSelection(doc);
            Contador_ResetView(doc);
            Autosave_MarkDirty(&doc->save, now_ms);
            Contador_ToastF(app, UI_Toast_Info, now_ms, "Edificio eliminado.");
        }
    }
    else if(confirm_action == Confirm_DeleteBloque)
    {
        Edificio *e = Model_FindEdificio(&doc->model, target_id);
        if(Edificio_RemoveBloque(e, target_id2))
        {
            IdList_Remove(&doc->ui.expanded_bloques, target_id2);
            Contador_EnsureSelection(doc);
            Contador_ResetView(doc);
            Autosave_MarkDirty(&doc->save, now_ms);
            Contador_ToastF(app, UI_Toast_Info, now_ms, "Bloque eliminado.");
        }
    }
    else if(confirm_action == Confirm_DeleteCroquis)
    {
        Edificio *e = null;
        Bloque *b = null;
        Croquis *c = null;
        if(Contador_FindCroquisRef(doc, target_id, &e, &b, &c))
        {
            Bloque_RemoveCroquis(b, target_id);
            doc->ui.sel_croquis = 0;
            doc->ui.sel_pieza = 0;
            Contador_EnsureSelection(doc);
            Contador_ResetView(doc);
            Autosave_MarkDirty(&doc->save, now_ms);
            Contador_ToastF(app, UI_Toast_Info, now_ms, "Croquis eliminado.");
        }
    }
    else if(confirm_action == Confirm_DeletePieza)
    {
        Edificio *e = null;
        Bloque *b = null;
        Croquis *c = null;
        Pieza *p = null;
        if(Contador_FindPiezaRef(doc, target_id, target_id2, &e, &b, &c, &p))
        {
            Croquis_RemovePieza(c, target_id2);
            if(doc->ui.sel_pieza == target_id2) doc->ui.sel_pieza = 0;
            Autosave_MarkDirty(&doc->save, now_ms);
            Contador_ToastF(app, UI_Toast_Info, now_ms, "Pieza eliminada.");
        }
    }
    else if(confirm_action == Confirm_DeletePlanta)
    {
        Edificio *e = Model_FindEdificio(&doc->model, target_id);
        if(Edificio_RemovePlanta(e, target_id2))
        {
            if(doc->ui.sel_planta == target_id2)
            {
                doc->ui.sel_planta = 0;
                if(doc->ui.tree_sel_kind == TreeNode_Planta) doc->ui.tree_sel_kind = TreeNode_None;
            }
            Proyecto *project = &doc->model.proyecto;
            for(U32 ei = 0; ei < project->edificio_count; ei += 1)
            {
                Edificio *ee = &project->edificios[ei];
                for(U32 bi = 0; bi < ee->bloque_count; bi += 1)
                {
                    Bloque *bb = &ee->bloques[bi];
                    for(U32 ci = 0; ci < bb->croquis_count; ci += 1)
                    {
                        Croquis *cc = &bb->croquis[ci];
                        if(cc->planta_id == target_id2)
                        {
                            cc->planta_id = 0;
                            cc->has_cue = false;
                            cc->cue = RectPx{};
                        }
                    }
                }
            }
            Autosave_MarkDirty(&doc->save, now_ms);
            Contador_ToastF(app, UI_Toast_Info, now_ms, "Planta eliminada.");
        }
    }
    else if(confirm_action == Confirm_RemoveCue)
    {
        Edificio *e = null;
        Bloque *b = null;
        Croquis *c = null;
        if(Contador_FindCroquisRef(doc, target_id, &e, &b, &c))
        {
            c->has_cue = false;
            c->cue = RectPx{};
            Autosave_MarkDirty(&doc->save, now_ms);
            Contador_ToastF(app, UI_Toast_Info, now_ms, "Ubicación quitada.");
        }
    }
    else if(confirm_action == Confirm_SavePiezaOptional)
    {
        Edificio *e = null;
        Bloque *b = null;
        Croquis *c = null;
        Pieza *p = null;
        if(Contador_FindPiezaRef(doc, target_id, target_id2, &e, &b, &c, &p))
        {
            Pieza_TrimFields(p);
            Contador_SyncInspectorEditsFromPieza(app, p);
            Autosave_MarkDirty(&doc->save, now_ms);
            Contador_ToastF(app, UI_Toast_Success, now_ms, "Ficha guardada.");
        }
    }
}

function void
Contador_ZoomActive(Doc *doc, F32 factor)
{
    if(!doc) return;
    Rng2F32 rect = doc->ui.canvas_rect;
    F32 w = Rng2F32_Width(rect);
    F32 h = Rng2F32_Height(rect);
    if(w <= 0.0f || h <= 0.0f) return;
    UI_View2D_ZoomAt(&doc->ui.view, rect,
                     V2(rect.p0.x + w * 0.5f, rect.p0.y + h * 0.5f),
                     factor, 0.05f, 8.0f);
}

function B8
Contador_OnCloseRequest(void)
{
    ContadorApp *app = &g_capp;
    U64 now_ms = g_host_loop.now_ms;
    app->now_ms = now_ms;
    ErrorStatus first_err = {};
    U64 failed_doc_id = 0;
    B8 failed = false;
    B8 has_unsaved_disabled = false;

    for(U32 i = 0; i < app->doc_count; i += 1)
    {
        Doc *doc = &app->docs[i];
        if(!Autosave_IsPending(&doc->save)) continue;
        if(!Autosave_AutoEnabled(&doc->save))
        {
            has_unsaved_disabled = true;
            continue;
        }
        ErrorStatus err = {};
        if(!Autosave_Flush(&doc->save, &doc->file, &doc->model, now_ms, &err))
        {
            if(!failed)
            {
                failed = true;
                first_err = err;
                failed_doc_id = doc->id;
            }
        }
    }

    if(has_unsaved_disabled)
    {
        Confirm_Open(&app->confirm, Confirm_CloseWindowForce, 0,
                     S("Cambios sin guardar"),
                     S("Hay documentos con cambios sin guardar. Cerrar la ventana de todos modos?"),
                     S("Cerrar sin guardar"), S("Cancelar"), now_ms);
        return false;
    }

    if(failed)
    {
        Contador_ToastError(app, "Error al guardar", &first_err, now_ms);
        Confirm_Open(&app->confirm, Confirm_CloseWindowForce, failed_doc_id,
                     S("No se pudieron guardar los cambios"),
                     S("¿Cerrar la ventana de todos modos? Se pueden perder cambios."),
                     S("Cerrar sin guardar"), S("Cancelar"), now_ms);
        return false;
    }
    return true;
}

// Milliseconds until the next timer-driven redraw (autosave, toast expiry or
// UI deadline), or HOST_WAKE_NEVER_MS when the app can sleep until input.
function U32
Contador_NextWakeMs(ContadorApp *app, U64 now_ms)
{
    U64 earliest = 0; // absolute ms, 0 = none

    for(U32 i = 0; i < app->toasts.count; i += 1)
    {
        U64 deadline = app->toasts.items[i].expire_ms;
        if(earliest == 0 || deadline < earliest) earliest = deadline;
    }

    for(U32 i = 0; i < app->doc_count; i += 1)
    {
        U64 deadline = Autosave_NextDeadlineMs(&app->docs[i].save);
        if(deadline != 0 && (earliest == 0 || deadline < earliest))
        {
            earliest = deadline;
        }
    }

    U32 best = HOST_WAKE_NEVER_MS;
    if(earliest != 0)
    {
        U64 rel = (earliest > now_ms) ? (earliest - now_ms) : 0;
        best = (rel > 0xFFFFFFFEu) ? HOST_WAKE_NEVER_MS : (U32)rel;
    }

    U32 ui_ms = UI_NextWakeMs();
    if(ui_ms < best) best = ui_ms;

    return best;
}

function void
Contador_ApplyAction(ContadorApp *app, ContadorUiAction *action, U64 now_ms)
{
    if(!action || action->kind == ContadorAction_None) return;
    Doc *doc = Contador_ActiveDoc(app);

    switch(action->kind)
    {
        case ContadorAction_NewDoc:
        {
            Contador_NewDialog(app, now_ms);
        } break;

        case ContadorAction_OpenDialog:
        {
            Contador_OpenDialog(app, now_ms);
        } break;

        case ContadorAction_CloseDoc:
        {
            Contador_TryCloseDoc(app, action->index, now_ms);
        } break;

        case ContadorAction_SwitchTab:
        {
            Contador_SwitchTab(app, action->index, now_ms);
        } break;

        case ContadorAction_MoveTab:
        {
            Contador_MoveTab(app, action->index, action->index2);
        } break;

        case ContadorAction_Save:
        {
            Contador_SaveActive(app, now_ms);
        } break;

        case ContadorAction_Export:
        {
            Contador_ExportActive(app, now_ms);
        } break;

        case ContadorAction_Quit:
        {
            if(Contador_OnCloseRequest()) Host_RequestQuit();
        } break;

        case ContadorAction_SetTheme:
        {
            app->settings.theme = (AppThemePreference)action->aux;
            ErrorStatus save_err = {};
            if(!Settings_Save(&app->settings, &save_err))
            {
                Contador_ToastError(app, "No se pudo guardar config.json", &save_err, now_ms);
            }
        } break;

        case ContadorAction_AddEdificio:
        {
            Contador_PromptAddEdificio(app, now_ms);
        } break;

        case ContadorAction_AddBloque:
        {
            Contador_PromptAddBloque(app, doc, action->id, now_ms);
        } break;

        case ContadorAction_AddPlanta:
        {
            if(doc) Contador_OpenImageDialog(app, CropPurpose_Planta, doc->id, action->id, 0, now_ms);
        } break;

        case ContadorAction_AddCroquis:
        {
            if(doc) Contador_OpenImageDialog(app, CropPurpose_Croquis, doc->id, action->id, action->id2, now_ms);
        } break;

        case ContadorAction_SelectEdificio:
        {
            if(doc) Contador_SelectEdificio(doc, action->id);
        } break;

        case ContadorAction_SelectBloque:
        {
            if(doc) Contador_SelectBloque(doc, action->id);
        } break;

        case ContadorAction_SelectCroquis:
        {
            if(doc) Contador_SelectCroquis(doc, action->id3);
        } break;

        case ContadorAction_RenameEdificio:
        {
            if(!doc) break;
            Edificio *e = Model_FindEdificio(&doc->model, action->id);
            if(e)
            {
                Contador_BeginInlineRename(app, doc, TreeNode_Edificio, e->id, 0, 0, now_ms);
            }
        } break;

        case ContadorAction_RenameBloque:
        {
            if(!doc) break;
            Edificio *e = Model_FindEdificio(&doc->model, action->id);
            Bloque *b = Edificio_FindBloque(e, action->id2);
            if(e && b)
            {
                Contador_BeginInlineRename(app, doc, TreeNode_Bloque, e->id, b->id, 0, now_ms);
            }
        } break;

        case ContadorAction_RenameCroquis:
        {
            if(!doc) break;
            Edificio *e = null;
            Bloque *b = null;
            Croquis *c = null;
            if(Contador_FindCroquisRef(doc, action->id, &e, &b, &c))
            {
                Contador_BeginInlineRename(app, doc, TreeNode_Croquis, e ? e->id : 0,
                                      b ? b->id : 0, c->id, now_ms);
            }
        } break;

        case ContadorAction_RequestDeleteEdificio:
        {
            if(!doc) break;
            Edificio *e = Model_FindEdificio(&doc->model, action->id);
            if(!e) break;
            String8 name = ModelStr512_View(&e->nombre);
            char msg[CONTADOR_CONFIRM_TEXT_CAP];
            String8Buffer buf = String8Buffer_Fixed(msg, sizeof(msg) - 1);
            String8Buffer_PushV(g_ui.frame_arena, &buf,
                                "¿Eliminar '%.*s' y todos sus bloques, croquis, piezas y plantas?",
                                (int)name.len, (char *)name.data);
            Confirm_OpenTargets(&app->confirm, Confirm_DeleteEdificio, doc->id, e->id, 0, 0,
                                S("Eliminar edificio"), String8{buf.data, buf.len},
                                S("Eliminar"), S("Cancelar"), now_ms);
        } break;

        case ContadorAction_RequestDeleteBloque:
        {
            if(!doc) break;
            Edificio *e = Model_FindEdificio(&doc->model, action->id);
            Bloque *b = Edificio_FindBloque(e, action->id2);
            if(!e || !b) break;
            String8 name = ModelStr512_View(&b->nombre);
            char msg[CONTADOR_CONFIRM_TEXT_CAP];
            String8Buffer buf = String8Buffer_Fixed(msg, sizeof(msg) - 1);
            String8Buffer_PushV(g_ui.frame_arena, &buf,
                                "¿Eliminar '%.*s' y sus %u croquis?", (int)name.len,
                                (char *)name.data, b->croquis_count);
            Confirm_OpenTargets(&app->confirm, Confirm_DeleteBloque, doc->id, e->id, b->id, 0,
                                S("Eliminar bloque"), String8{buf.data, buf.len},
                                S("Eliminar"), S("Cancelar"), now_ms);
        } break;

        case ContadorAction_RequestDeleteCroquis:
        {
            if(!doc) break;
            Edificio *e = null;
            Bloque *b = null;
            Croquis *c = null;
            if(!Contador_FindCroquisRef(doc, action->id, &e, &b, &c)) break;
            String8 name = ModelStr512_View(&c->nombre);
            char msg[CONTADOR_CONFIRM_TEXT_CAP];
            String8Buffer buf = String8Buffer_Fixed(msg, sizeof(msg) - 1);
            String8Buffer_PushV(g_ui.frame_arena, &buf,
                                "¿Eliminar el croquis '%.*s' y sus %u piezas?", (int)name.len,
                                (char *)name.data, c->pieza_count);
            Confirm_OpenTargets(&app->confirm, Confirm_DeleteCroquis, doc->id, c->id, 0, 0,
                                S("Eliminar croquis"), String8{buf.data, buf.len},
                                S("Eliminar"), S("Cancelar"), now_ms);
        } break;

        case ContadorAction_RequestDeletePieza:
        {
            Contador_RequestDeletePieza(app, doc, action->id, action->id2, now_ms);
        } break;

        case ContadorAction_RequestDeletePlanta:
        {
            if(!doc) break;
            Edificio *e = null;
            Planta *p = null;
            if(!Contador_FindPlantaRef(doc, action->id, &e, &p)) break;
            String8 name = ModelStr512_View(&p->nombre);
            char msg[CONTADOR_CONFIRM_TEXT_CAP];
            String8Buffer buf = String8Buffer_Fixed(msg, sizeof(msg) - 1);
            String8Buffer_PushV(g_ui.frame_arena, &buf,
                                "Se eliminará la planta '%.*s' y se quitará la ubicación de los croquis que la usan. ¿Continuar?",
                                (int)name.len, (char *)name.data);
            Confirm_OpenTargets(&app->confirm, Confirm_DeletePlanta, doc->id,
                                e ? e->id : 0, p->id, 0, S("Eliminar planta"),
                                String8{buf.data, buf.len}, S("Eliminar"), S("Cancelar"), now_ms);
        } break;

        case ContadorAction_OpenPlantaEditor:
        {
            Contador_OpenPlantaEditor(app, action->id, now_ms);
        } break;

        case ContadorAction_SelectPieza:
        {
            U32 doc_index = Contador_FindDocById(app, action->doc_id);
            if(doc_index == CONTADOR_NO_DOC) break;
            Doc *d = &app->docs[doc_index];
            U64 pieza_id = action->id2;
            if(pieza_id != 0)
            {
                Edificio *e = null;
                Bloque *b = null;
                Croquis *c = null;
                Pieza *p = null;
                if(!Contador_FindPiezaRef(d, action->id, pieza_id, &e, &b, &c, &p)) break;
            }
            d->ui.sel_pieza = pieza_id;
        } break;

        case ContadorAction_SelectPlanta:
        {
            U32 doc_index = Contador_FindDocById(app, action->doc_id);
            if(doc_index == CONTADOR_NO_DOC) break;
            Doc *d = &app->docs[doc_index];
            d->ui.sel_planta = action->id;
            d->ui.tree_sel_kind = TreeNode_Planta;
        } break;

        case ContadorAction_TreeSetEdificioExpanded:
        {
            U32 doc_index = Contador_FindDocById(app, action->doc_id);
            if(doc_index == CONTADOR_NO_DOC) break;
            Contador_TreeSetEdificioExpanded(&app->docs[doc_index], action->id, action->aux != 0);
        } break;

        case ContadorAction_TreeSetBloqueExpanded:
        {
            U32 doc_index = Contador_FindDocById(app, action->doc_id);
            if(doc_index == CONTADOR_NO_DOC) break;
            Contador_TreeSetBloqueExpanded(&app->docs[doc_index], action->id, action->aux != 0);
        } break;

        case ContadorAction_OpenTreeMenu:
        {
            U32 doc_index = Contador_FindDocById(app, action->doc_id);
            if(doc_index == CONTADOR_NO_DOC) break;
            Doc *d = &app->docs[doc_index];
            app->tree_menu.open = true;
            app->tree_menu.doc_id = d->id;
            app->tree_menu.kind = (TreeNodeKind)action->aux;
            app->tree_menu.edificio_id = action->id;
            app->tree_menu.bloque_id = action->id2;
            app->tree_menu.croquis_id = action->id3;
            app->tree_menu.planta_id = action->id4;
            UI_MenuOpen(Contador_TreeMenuKey(), action->point);
        } break;

        case ContadorAction_ToggleMinimap:
        {
            U32 doc_index = Contador_FindDocById(app, action->doc_id);
            if(doc_index == CONTADOR_NO_DOC) break;
            Doc *d = &app->docs[doc_index];
            d->ui.minimap_collapsed = !d->ui.minimap_collapsed;
        } break;

        case ContadorAction_CanvasFitView:
        {
            U32 doc_index = Contador_FindDocById(app, action->doc_id);
            if(doc_index == CONTADOR_NO_DOC) break;
            Doc *d = &app->docs[doc_index];
            Edificio *e = null;
            Bloque *b = null;
            Croquis *c = Contador_SelectedCroquis(d, &e, &b);
            if(!c) break;
            UI_View2D_Fit(&d->ui.view, action->rect, (F32)MaxS32(1, c->crop.w),
                          (F32)MaxS32(1, c->crop.h), 56.0f);
        } break;

        case ContadorAction_CanvasZoomAt:
        {
            U32 doc_index = Contador_FindDocById(app, action->doc_id);
            if(doc_index == CONTADOR_NO_DOC) break;
            Doc *d = &app->docs[doc_index];
            UI_View2D_ZoomAt(&d->ui.view, action->rect, action->point, action->value, 0.05f, 8.0f);
        } break;

        case ContadorAction_CanvasPanTo:
        {
            U32 doc_index = Contador_FindDocById(app, action->doc_id);
            if(doc_index == CONTADOR_NO_DOC) break;
            Doc *d = &app->docs[doc_index];
            d->ui.view.x = action->point.x;
            d->ui.view.y = action->point.y;
        } break;

        case ContadorAction_CanvasDraftPush:
        {
            U32 doc_index = Contador_FindDocById(app, action->doc_id);
            if(doc_index == CONTADOR_NO_DOC) break;
            Contador_DraftPush(&app->docs[doc_index], action->point);
        } break;

        case ContadorAction_CanvasMoveVertex:
        {
            U32 doc_index = Contador_FindDocById(app, action->doc_id);
            if(doc_index == CONTADOR_NO_DOC) break;
            Doc *d = &app->docs[doc_index];
            Edificio *e = null;
            Bloque *b = null;
            Croquis *c = null;
            Pieza *p = null;
            if(!Contador_FindPiezaRef(d, action->id, action->id2, &e, &b, &c, &p)) break;
            if(!p->polygon || action->index >= p->polygon_count) break;
            p->polygon[action->index] = action->point;
        } break;

        case ContadorAction_DocMarkDirty:
        {
            U32 doc_index = Contador_FindDocById(app, action->doc_id);
            if(doc_index == CONTADOR_NO_DOC) break;
            Autosave_MarkDirty(&app->docs[doc_index].save, now_ms);
        } break;

        case ContadorAction_SetPiezaField:
        {
            U32 doc_index = Contador_FindDocById(app, action->doc_id);
            if(doc_index == CONTADOR_NO_DOC) break;
            Doc *d = &app->docs[doc_index];
            Edificio *e = null;
            Bloque *b = null;
            Croquis *c = null;
            Pieza *p = null;
            if(!Contador_FindPiezaRef(d, action->id, action->id2, &e, &b, &c, &p)) break;
            String8 text = { (U8 *)action->text, action->text_len };
            switch((InspectorField)action->aux)
            {
                case InspField_Clave: ModelStr256_Set(&p->clave, text, null); break;
                case InspField_Eje: ModelStr256_Set(&p->eje, text, null); break;
                case InspField_Area: ModelStr256_Set(&p->area, text, null); break;
                case InspField_Referencia: ModelStr256_Set(&p->referencia, text, null); break;
                case InspField_Estimacion: ModelStr256_Set(&p->num_estimacion, text, null); break;
                case InspField_Generador: ModelStr256_Set(&p->num_generador, text, null); break;
                default: break;
            }
            Autosave_MarkDirty(&d->save, now_ms);
        } break;

        case ContadorAction_SetTool:
        {
            if(!doc) break;
            ToolKind tool = (action->id == (U64)Tool_Polygon) ? Tool_Polygon : Tool_Select;
            Edificio *e = null;
            Bloque *b = null;
            Croquis *c = Contador_SelectedCroquis(doc, &e, &b);
            if(tool == Tool_Polygon && !c)
            {
                Contador_ToastF(app, UI_Toast_Warn, now_ms, "Seleccioná o subí un croquis antes de dibujar.");
                break;
            }
            doc->ui.tool = tool;
            Contador_DraftClear(&doc->ui);
        } break;

        case ContadorAction_FitView:
        {
            if(!doc) break;
            Edificio *e = null;
            Bloque *b = null;
            Croquis *c = Contador_SelectedCroquis(doc, &e, &b);
            B8 rect_valid = Rng2F32_Width(doc->ui.canvas_rect) > 1.0f &&
                            Rng2F32_Height(doc->ui.canvas_rect) > 1.0f;
            if(c && rect_valid)
            {
                UI_View2D_Fit(&doc->ui.view, doc->ui.canvas_rect, (F32)MaxS32(1, c->crop.w),
                              (F32)MaxS32(1, c->crop.h), 56.0f);
            }
            else
            {
                doc->ui.view.ready = false;
            }
        } break;

        case ContadorAction_ZoomIn:
        {
            Contador_ZoomActive(doc, 1.15f);
        } break;

        case ContadorAction_ZoomOut:
        {
            Contador_ZoomActive(doc, 1.0f / 1.15f);
        } break;

        case ContadorAction_CancelInteraction:
        {
            if(!doc) break;
            if(doc->ui.drawing.count > 0 || doc->ui.tool == Tool_Polygon)
            {
                Contador_DraftClear(&doc->ui);
                doc->ui.tool = Tool_Select;
            }
            else if(doc->ui.sel_pieza != 0)
            {
                doc->ui.sel_pieza = 0;
            }
        } break;

        case ContadorAction_FinishPolygon:
        {
            Contador_FinishPolygon(app, now_ms);
        } break;

        case ContadorAction_SavePieza:
        {
            Contador_SavePiezaAction(app, now_ms);
        } break;

        case ContadorAction_SetCroquisPlanta:
        {
            if(!doc) break;
            Edificio *e = null;
            Bloque *b = null;
            Croquis *c = Contador_SelectedCroquis(doc, &e, &b);
            if(!c) break;
            U64 new_planta = action->id;
            if(new_planta != 0 && (!e || !Edificio_FindPlanta(e, new_planta))) new_planta = 0;
            if(c->planta_id == new_planta) break;
            c->planta_id = new_planta;
            c->has_cue = false;
            c->cue = RectPx{};
            Autosave_MarkDirty(&doc->save, now_ms);
            Contador_ToastF(app, UI_Toast_Info, now_ms,
                       new_planta ? "Planta asignada. Marcá la ubicación con Ubicar."
                                  : "Planta quitada del croquis.");
        } break;

        case ContadorAction_OpenCueEditor:
        {
            Contador_OpenCueEditor(app, doc, now_ms);
        } break;

        case ContadorAction_OpenGuide:
        {
            Contador_ModalClose(app);
            app->modal.kind = Modal_Guide;
            app->modal.opened_ms = now_ms;
        } break;

        case ContadorAction_CropAccept:
        {
            Contador_CommitCropModal(app, now_ms);
        } break;

        case ContadorAction_CropCancel:
        {
            Contador_ModalClose(app);
        } break;

        case ContadorAction_CueAccept:
        {
            Contador_CueAccept(app, now_ms);
        } break;

        case ContadorAction_CueCancel:
        {
            Contador_ModalClose(app);
        } break;

        case ContadorAction_CueClearRequest:
        {
            if(app->modal.kind == Modal_CueEditor)
            {
                U64 doc_id = app->modal.cue.doc_id;
                U64 croquis_id = app->modal.cue.croquis_id;
                Contador_ModalClose(app);
                Confirm_OpenTargets(&app->confirm, Confirm_RemoveCue, doc_id, croquis_id, 0, 0,
                                    S("Quitar ubicación"),
                                    S("¿Quitar la ubicación marcada de este croquis en la planta?"),
                                    S("Quitar ubicación"), S("Cancelar"), now_ms);
            }
        } break;

        case ContadorAction_PlantaEditorAccept:
        {
            Contador_PlantaEditorAccept(app, now_ms);
        } break;

        case ContadorAction_PlantaEditorCancel:
        {
            Contador_ModalClose(app);
        } break;

        case ContadorAction_PlantaEditorDelete:
        {
            if(app->modal.kind == Modal_PlantaEditor)
            {
                U64 doc_id = app->modal.planta.doc_id;
                U64 edif_id = app->modal.planta.edificio_id;
                U64 planta_id = app->modal.planta.planta_id;
                Contador_ModalClose(app);
                U32 doc_index = Contador_FindDocById(app, doc_id);
                if(doc_index != CONTADOR_NO_DOC)
                {
                    Doc *d = &app->docs[doc_index];
                    Edificio *e = Model_FindEdificio(&d->model, edif_id);
                    Planta *p = Edificio_FindPlanta(e, planta_id);
                    String8 name = p ? ModelStr512_View(&p->nombre) : S("la planta");
                    char msg[CONTADOR_CONFIRM_TEXT_CAP];
                    String8Buffer buf = String8Buffer_Fixed(msg, sizeof(msg) - 1);
                    String8Buffer_PushV(g_ui.frame_arena, &buf,
                                        "Se eliminará '%.*s' y se quitará la ubicación de los croquis que la usan. ¿Continuar?",
                                        (int)name.len, (char *)name.data);
                    Confirm_OpenTargets(&app->confirm, Confirm_DeletePlanta, doc_id, edif_id,
                                        planta_id, 0, S("Eliminar planta"),
                                        String8{buf.data, buf.len}, S("Eliminar"),
                                        S("Cancelar"), now_ms);
                }
            }
        } break;

        case ContadorAction_PromptAccept:
        {
            Contador_PromptAccept(app, now_ms);
        } break;

        case ContadorAction_PromptCancel:
        {
            Contador_ModalClose(app);
        } break;

        case ContadorAction_GuideClose:
        {
            Contador_ModalClose(app);
        } break;

        case ContadorAction_ConfirmAccept:
        {
            Contador_ApplyConfirmAccept(app, now_ms);
        } break;

        case ContadorAction_ConfirmCancel:
        {
            app->confirm.active = false;
        } break;

        case ContadorAction_InlineRenameCommit:
        {
            if(app->inline_rename.rename.active)
            {
                if(!Contador_InlineRenameCommit(app, now_ms))
                {
                    UI_FocusSet(Contador_InlineRenameKey());
                    app->inline_rename.rename.focus_pending = true;
                }
            }
        } break;

        case ContadorAction_InlineRenameCancel:
        {
            Contador_InlineRenameCancel(app);
        } break;

        case ContadorAction_ShowRepetidas:
        {
            Contador_ToastF(app, UI_Toast_Info, now_ms, "Las piezas repetidas se implementan en el hito 9.");
        } break;

        case ContadorAction_ShowExample:
        {
            Contador_ToastF(app, UI_Toast_Info, now_ms, "El documento Ejemplo se implementa en el hito 9.");
        } break;

        default: break;
    }
}

// Applies all actions queued during the previous frame, then clears the queue.
// Runs at the start of Contador_Build, before this frame's UI is constructed,
// so queued actions never mutate state while a frame's boxes are built/drawn.
function void
Contador_ApplyPendingActions(ContadorApp *app, U64 now_ms)
{
    ContadorActionQueue *queue = &app->pending_actions;
    U32 count = queue->count;
    if(count == 0) return;

    ContadorUiAction actions[CONTADOR_ACTION_QUEUE_CAP];
    Platform_MemCopy(actions, queue->items, count * sizeof(ContadorUiAction));
    queue->count = 0;

    for(U32 i = 0; i < count; i += 1)
    {
        ContadorUiAction *action = &actions[i];
        B8 confirm_action = action->kind == ContadorAction_ConfirmAccept ||
                            action->kind == ContadorAction_ConfirmCancel;
        if(app->confirm.active && !confirm_action)
        {
            continue;
        }
        Contador_ApplyAction(app, action, now_ms);
    }
}

//
// Autosave loop / hotkeys / frame entry point
//

function void
Contador_RunAutosave(ContadorApp *app, U64 now_ms, B8 focus_lost)
{
    for(U32 i = 0; i < app->doc_count; i += 1)
    {
        Doc *doc = &app->docs[i];
        if(!Autosave_AutoEnabled(&doc->save)) continue;
        DocSaveState previous = doc->save.state;
        ErrorStatus err = {};
        B8 ok = focus_lost
                    ? Autosave_Flush(&doc->save, &doc->file, &doc->model, now_ms, &err)
                    : Autosave_Update(&doc->save, &doc->file, &doc->model, now_ms, &err);
        if(!ok && previous != DocSaveState_Error)
        {
            Contador_ToastError(app, "Error al guardar", &err, now_ms);
        }
    }
}

function void
Contador_HandleHotkeys(ContadorApp *app, ContadorUiAction *action)
{
    if(UI_WantsKeyboard()) return;
    if(g_ui.menu_kb_mode) return;
    UI_Box *focus_box = UI_BoxFromKey(g_ui.focus_key);
    B8 menu_trigger_focused = focus_box && (focus_box->flags & UI_BoxFlag_MenuBarTrigger) != 0;
    if(menu_trigger_focused) return;
    UI_Input *in = &g_ui.input;
    Doc *doc = Contador_ActiveDoc(app);
    for(U32 i = 0; i < in->event_count; i += 1)
    {
        UI_Event *ev = &in->events[i];
        if(ev->kind != UI_EventKind_Key || ev->repeated) continue;
        B8 ctrl = (ev->mods & UI_Mod_Ctrl) != 0;
        B8 alt = (ev->mods & UI_Mod_Alt) != 0;
        if(ctrl)
        {
            if(ev->key == 'S')
            {
                action->kind = ContadorAction_Save;
                return;
            }
            if(ev->key == 'N')
            {
                action->kind = ContadorAction_NewDoc;
                return;
            }
            if(ev->key == 'O')
            {
                action->kind = ContadorAction_OpenDialog;
                return;
            }
            if(ev->key == 'W')
            {
                if(app->doc_count > 0 && app->active_doc != CONTADOR_NO_DOC)
                {
                    action->kind = ContadorAction_CloseDoc;
                    action->index = app->active_doc;
                }
                return;
            }
            continue;
        }
        if(alt) continue;

        switch(ev->key)
        {
            case VK_F2:
            {
                if(!doc) break;
                if(doc->ui.tree_sel_kind == TreeNode_Edificio)
                {
                    Edificio *e = Model_FindEdificio(&doc->model, doc->ui.sel_edificio);
                    if(e)
                    {
                        action->kind = ContadorAction_RenameEdificio;
                        action->id = e->id;
                        return;
                    }
                }
                else if(doc->ui.tree_sel_kind == TreeNode_Bloque)
                {
                    Edificio *e = Model_FindEdificio(&doc->model, doc->ui.sel_edificio);
                    Bloque *b = Edificio_FindBloque(e, doc->ui.sel_bloque);
                    if(e && b)
                    {
                        action->kind = ContadorAction_RenameBloque;
                        action->id = e->id;
                        action->id2 = b->id;
                        return;
                    }
                }
                else if(doc->ui.tree_sel_kind == TreeNode_Croquis)
                {
                    Edificio *e = null;
                    Bloque *b = null;
                    Croquis *c = null;
                    if(Contador_FindCroquisRef(doc, doc->ui.sel_croquis, &e, &b, &c))
                    {
                        action->kind = ContadorAction_RenameCroquis;
                        action->id = c->id;
                        return;
                    }
                }
            } break;
            case VK_ESCAPE:
            {
                action->kind = ContadorAction_CancelInteraction;
                return;
            }
            case VK_RETURN:
            {
                if(doc && doc->ui.tool == Tool_Polygon && doc->ui.drawing.count > 0)
                {
                    action->kind = ContadorAction_FinishPolygon;
                    return;
                }
            } break;
            case VK_DELETE:
            case VK_BACK:
            {
                if(doc && doc->ui.sel_pieza != 0)
                {
                    Edificio *e = null;
                    Bloque *b = null;
                    Croquis *c = Contador_SelectedCroquis(doc, &e, &b);
                    if(c)
                    {
                        action->kind = ContadorAction_RequestDeletePieza;
                        action->id = c->id;
                        action->id2 = doc->ui.sel_pieza;
                        return;
                    }
                }
            } break;
            case 'V':
            {
                action->kind = ContadorAction_SetTool;
                action->id = (U64)Tool_Select;
                return;
            }
            case 'P':
            {
                action->kind = ContadorAction_SetTool;
                action->id = (U64)Tool_Polygon;
                return;
            }
            case 'F':
            {
                action->kind = ContadorAction_FitView;
                return;
            }
            case VK_OEM_PLUS:
            case VK_ADD:
            case '=':
            {
                action->kind = ContadorAction_ZoomIn;
                return;
            }
            case VK_OEM_MINUS:
            case VK_SUBTRACT:
            {
                action->kind = ContadorAction_ZoomOut;
                return;
            }
            default: break;
        }
    }
}

function ThemeMode
Contador_ResolveThemePreference(AppThemePreference preference)
{
    if(preference == AppTheme_Dark) return ThemeMode_Dark;
    if(preference == AppTheme_Auto && Platform_SystemPrefersDark()) return ThemeMode_Dark;
    return ThemeMode_Light;
}

function void
Contador_Init(const AppSettings *settings)
{
    g_capp = {};
    if(settings)
    {
        g_capp.settings = *settings;
    }
    else
    {
        g_capp.settings = Settings_Default();
    }
    g_capp.persist_arena = Arena_Alloc(Mebibyte(8), 8);
    g_capp.modal_arena = Arena_Alloc(0, 0);
    g_capp.inline_arena = Arena_Alloc(0, 0);
    g_capp.inspector_arena = Arena_Alloc(0, 0);
    g_capp.active_doc = CONTADOR_NO_DOC;
    g_capp.next_doc_id = 1;
}

function void
Contador_Build(U64 now_ms, B8 focus_lost)
{
    ContadorApp *app = &g_capp;
    app->now_ms = now_ms;

    Contador_ApplyPendingActions(app, now_ms);

    ThemeMode resolved_theme = Contador_ResolveThemePreference(app->settings.theme);
    if(g_theme_mode != resolved_theme)
    {
        Theme_SetMode(resolved_theme);
    }

    UI_ToastQueue_Prune(&app->toasts, now_ms);

    if(app->tree_menu.open)
    {
        Doc *menu_doc = Contador_ActiveDoc(app);
        B32 menu_still_open = UI_KeyMatch(g_ui.open_popup_key, Contador_TreeMenuKey());
        if(!menu_still_open || !menu_doc || app->tree_menu.doc_id != menu_doc->id ||
           app->confirm.active || app->modal.kind != Modal_None)
        {
            Contador_TreeMenuDismiss(app);
        }
    }

    if(app->inline_rename.rename.active &&
       (app->confirm.active || app->modal.kind != Modal_None))
    {
        Contador_InlineRenameCancel(app);
    }

    if(app->confirm.active && g_ui.input.cancel_pressed)
    {
        app->confirm.active = false;
    }
    if(!app->confirm.active && (app->modal.kind != Modal_None) && g_ui.input.cancel_pressed && !UI_WantsKeyboard())
    {
        Contador_ModalClose(app);
    }

    Contador_RunAutosave(app, now_ms, focus_lost);

    B8 blocked = app->confirm.active || (app->modal.kind != Modal_None);
    ContadorUiAction pre_action = {};
    if(!blocked && !g_ui.popup_open && !app->inline_rename.rename.active)
    {
        Contador_HandleHotkeys(app, &pre_action);
        if(pre_action.kind != ContadorAction_None)
        {
            Contador_ApplyAction(app, &pre_action, now_ms);
        }
    }

    if(app->inline_rename.rename.active)
    {
        app->inline_rename.rename.click_inside = false;
        app->inline_rename.rename.built_this_frame = false;
    }

    B8 enter_pressed = false;
    if(app->confirm.active || app->modal.kind != Modal_None)
    {
        for(U32 i = 0; i < g_ui.input.event_count; i += 1)
        {
            UI_Event *ev = &g_ui.input.events[i];
            if(ev->kind == UI_EventKind_Key && !ev->repeated && ev->key == VK_RETURN &&
               !(ev->mods & (UI_Mod_Ctrl | UI_Mod_Alt)))
            {
                enter_pressed = true;
                break;
            }
        }
    }

    ContadorActionQueue *actions = &app->pending_actions;
    UI_ShellBuild(app, now_ms, actions);
    Contador_InlineRenameAfterBuild(app, actions, now_ms, focus_lost);

    if(actions->count == 0 && enter_pressed && !g_ui.accept_eaten)
    {
        if(app->confirm.active)
        {
            Contador_ActionPush(actions, ContadorAction_ConfirmAccept);
        }
        else
        {
            switch(app->modal.kind)
            {
                case Modal_TextPrompt: Contador_ActionPush(actions, ContadorAction_PromptAccept); break;
                case Modal_Crop: Contador_ActionPush(actions, ContadorAction_CropAccept); break;
                case Modal_CueEditor: Contador_ActionPush(actions, ContadorAction_CueAccept); break;
                case Modal_PlantaEditor: Contador_ActionPush(actions, ContadorAction_PlantaEditorAccept); break;
                case Modal_Guide: Contador_ActionPush(actions, ContadorAction_GuideClose); break;
                default: break;
            }
        }
    }

    if(actions->count > 0)
    {
        Host_RequestFrame();
    }
}

function void
Contador_Shutdown(void)
{
    ContadorApp *app = &g_capp;
    U64 now_ms = app->now_ms;
    Contador_ModalClose(app);
    for(U32 i = 0; i < app->doc_count; i += 1)
    {
        Doc *doc = &app->docs[i];
        if(Autosave_IsPending(&doc->save) && Autosave_AutoEnabled(&doc->save))
        {
            ErrorStatus ignored = {};
            Autosave_Flush(&doc->save, &doc->file, &doc->model, now_ms, &ignored);
        }
    }
    Contador_RemoveAllDocsForce(app);
    if(app->persist_arena.base) Arena_Release(&app->persist_arena);
    if(app->modal_arena.base) Arena_Release(&app->modal_arena);
    if(app->inline_arena.base) Arena_Release(&app->inline_arena);
    if(app->inspector_arena.base) Arena_Release(&app->inspector_arena);
    g_capp = {};
}
