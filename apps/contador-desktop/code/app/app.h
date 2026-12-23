#pragma once

// Multi-document application state, document operations and frame entry point
// (PLAN.md §3.3, §6, §7.2, §8.1). The actual UI shell lives in ui_shell.h.

#include "../big-dog-fw/base.h"
#include "../big-dog-fw/ui.h"
#include "model.h"
#include "doc_file.h"
#include "autosave.h"
#include "ui_theme.h"

#define APP_NO_DOC 0xFFFFFFFFu
#define APP_TOAST_CAP 8
#define APP_TOAST_TEXT_CAP 220
#define APP_CONFIRM_TEXT_CAP 560

typedef struct View2D
{
    F32 scale, x, y;
    B8 ready;
} View2D;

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

typedef struct DocUi
{
    U64 sel_edificio;
    U64 sel_bloque;
    U64 sel_croquis;
    U64 sel_pieza;
    View2D view;
    ToolKind tool;
    DraftPolygon drawing;
} DocUi;

typedef struct Doc
{
    U64 id;              // stable id for UI keys and deferred actions
    String8 path;
    Arena *arena;        // persistent arena struct (owns model + path copies)
    DocModel model;
    DocFile file;
    AutosaveState save;
    DocUi ui;
} Doc;

typedef enum ToastKind
{
    Toast_Info,
    Toast_Success,
    Toast_Warn,
    Toast_Error,
} ToastKind;

typedef struct Toast
{
    ToastKind kind;
    U32 text_len;
    char text[APP_TOAST_TEXT_CAP];
    U64 created_ms;
    U64 expire_ms;
} Toast;

typedef struct ToastQueue
{
    Toast items[APP_TOAST_CAP];
    U32 count;
} ToastQueue;

typedef enum ConfirmAction
{
    Confirm_None,
    Confirm_CloseDocForce,
    Confirm_CloseWindowForce,
} ConfirmAction;

typedef struct ConfirmModal
{
    B8 active;
    ConfirmAction action;
    U64 doc_id;
    U32 title_len;
    char title[128];
    U32 message_len;
    char message[APP_CONFIRM_TEXT_CAP];
    U32 confirm_len;
    char confirm_label[64];
    U32 cancel_len;
    char cancel_label[64];
    U64 opened_ms;
} ConfirmModal;

typedef struct App
{
    Doc *docs;
    U32 doc_count;
    U32 doc_cap;
    U32 active_doc;

    U64 next_doc_id;
    Arena persist_arena; // doc array + stable arena structs

    ToastQueue toasts;
    ConfirmModal confirm;

    U64 now_ms;
    B8 quit_requested;
} App;

global_var App g_capp = {};

// Forward declaration; implemented in ui_shell.h.
typedef enum AppActionKind
{
    AppAction_None,
    AppAction_NewDoc,
    AppAction_OpenDialog,
    AppAction_CloseDoc,
    AppAction_SwitchTab,
    AppAction_Save,
    AppAction_Export,
    AppAction_AddEdificio,
    AppAction_SelectEdificio,
    AppAction_ConfirmAccept,
    AppAction_ConfirmCancel,
    AppAction_ShowRepetidas,
    AppAction_ShowExample,
} AppActionKind;

typedef struct AppUiAction
{
    AppActionKind kind;
    U32 index;
    U64 id;
} AppUiAction;

function void UI_ShellBuild(App *app, U64 now_ms, AppUiAction *action);

//
// Small text / path / toast helpers
//

function void
App_SetText(char *dst, U32 cap, U32 *out_len, String8 src)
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
App_TextView(const char *data, U32 len)
{
    String8 view = {(U8 *)data, (USize)len};
    return view;
}

function String8
App_PathBasename(String8 path)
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
App_PathEqual(String8 a, String8 b)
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
App_MakeExportName(Arena *arena, String8 path)
{
    String8 base = App_PathBasename(path);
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

function U32
Toast_DurationMs(ToastKind kind)
{
    switch(kind)
    {
        case Toast_Success: return 3200;
        case Toast_Warn: return 4500;
        case Toast_Error: return 6500;
        default: return 3500;
    }
}

function void
ToastQueue_Prune(ToastQueue *queue, U64 now_ms)
{
    U32 write = 0;
    for(U32 i = 0; i < queue->count; i += 1)
    {
        if(queue->items[i].expire_ms > now_ms)
        {
            if(write != i) queue->items[write] = queue->items[i];
            write += 1;
        }
    }
    queue->count = write;
}

function void
ToastQueue_Push(ToastQueue *queue, ToastKind kind, String8 text, U64 now_ms)
{
    ToastQueue_Prune(queue, now_ms);
    if(queue->count == APP_TOAST_CAP)
    {
        Platform_MemMove(&queue->items[0], &queue->items[1], sizeof(Toast) * (APP_TOAST_CAP - 1));
        queue->count -= 1;
    }
    Toast *toast = &queue->items[queue->count++];
    *toast = {};
    toast->kind = kind;
    App_SetText(toast->text, ArrayCount(toast->text), &toast->text_len, text);
    toast->created_ms = now_ms;
    toast->expire_ms = now_ms + Toast_DurationMs(kind);
}

function void
App_ToastV(App *app, ToastKind kind, U64 now_ms, const char *fmt, va_list args)
{
    char temp[APP_TOAST_TEXT_CAP];
    String8Buffer buf = String8Buffer_Fixed(temp, sizeof(temp) - 1);
    String8Buffer_PushVList(null, &buf, fmt, args);
    ToastQueue_Push(&app->toasts, kind, String8{buf.data, buf.len}, now_ms);
}

function void
App_ToastF(App *app, ToastKind kind, U64 now_ms, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    App_ToastV(app, kind, now_ms, fmt, args);
    va_end(args);
}

function void
App_ToastError(App *app, const char *prefix, ErrorStatus *err, U64 now_ms)
{
    String8 msg = ErrorStatus_Message(err);
    if(msg.len == 0) msg = S("sin detalle");
    App_ToastF(app, Toast_Error, now_ms, "%s: %.*s", prefix, (int)msg.len, (char *)msg.data);
}

function void
Confirm_Open(ConfirmModal *modal, ConfirmAction action, U64 doc_id, String8 title, String8 message,
             String8 confirm_label, String8 cancel_label, U64 now_ms)
{
    *modal = {};
    modal->active = true;
    modal->action = action;
    modal->doc_id = doc_id;
    App_SetText(modal->title, ArrayCount(modal->title), &modal->title_len, title);
    App_SetText(modal->message, ArrayCount(modal->message), &modal->message_len, message);
    App_SetText(modal->confirm_label, ArrayCount(modal->confirm_label), &modal->confirm_len, confirm_label);
    App_SetText(modal->cancel_label, ArrayCount(modal->cancel_label), &modal->cancel_len, cancel_label);
    modal->opened_ms = now_ms;
}

function Doc *
App_ActiveDoc(App *app)
{
    if(!app || app->active_doc == APP_NO_DOC || app->active_doc >= app->doc_count) return null;
    return &app->docs[app->active_doc];
}

function U32
App_FindDocById(App *app, U64 id)
{
    for(U32 i = 0; i < app->doc_count; i += 1)
    {
        if(app->docs[i].id == id) return i;
    }
    return APP_NO_DOC;
}

function U32
App_FindDocByPath(App *app, String8 path)
{
    for(U32 i = 0; i < app->doc_count; i += 1)
    {
        if(App_PathEqual(app->docs[i].path, path)) return i;
    }
    return APP_NO_DOC;
}

//
// Document list / lifecycle
//

function U32
App_AppendDoc(App *app, Doc *doc)
{
    app->docs = (Doc *)Model_ArrayGrow(&app->persist_arena, app->docs, app->doc_count, &app->doc_cap,
                                       app->doc_count + 1, sizeof(Doc));
    U32 index = app->doc_count++;
    app->docs[index] = *doc;
    return index;
}

function void
App_RemoveDocAt(App *app, U32 index)
{
    if(index >= app->doc_count) return;
    Doc *doc = &app->docs[index];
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
        app->active_doc = APP_NO_DOC;
    }
    else if(app->active_doc == index)
    {
        if(index >= app->doc_count) app->active_doc = app->doc_count - 1;
    }
    else if(app->active_doc != APP_NO_DOC && app->active_doc > index)
    {
        app->active_doc -= 1;
    }
}

function void
App_RemoveAllDocsForce(App *app)
{
    while(app->doc_count > 0)
    {
        App_RemoveDocAt(app, app->doc_count - 1);
    }
    app->active_doc = APP_NO_DOC;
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
App_DetectFileKind(String8 path, ErrorStatus *err)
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
App_CreateNewDoc(App *app, String8 path, U64 now_ms)
{
    U32 existing = App_FindDocByPath(app, path);
    if(existing != APP_NO_DOC)
    {
        app->active_doc = existing;
        App_ToastF(app, Toast_Info, now_ms, "El archivo ya está abierto.");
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
    doc.ui.tool = Tool_Select;

    ErrorStatus err = {};
    if(!DocFile_WriteSnapshot(path, &doc.model, &err))
    {
        App_ToastError(app, "No se pudo crear el documento", &err, now_ms);
        Arena_Release(doc_arena);
        return false;
    }
    if(!DocFile_Open(path, &doc.file, &doc.model, &err))
    {
        App_ToastError(app, "No se pudo abrir el documento creado", &err, now_ms);
        Arena_Release(doc_arena);
        return false;
    }

    app->next_doc_id += 1;
    U32 index = App_AppendDoc(app, &doc);
    app->active_doc = index;
    app->confirm.active = false;
    App_ToastF(app, Toast_Success, now_ms, "Documento creado.");
    return true;
}

function B8
App_OpenDocument(App *app, String8 path, U64 now_ms)
{
    U32 existing = App_FindDocByPath(app, path);
    if(existing != APP_NO_DOC)
    {
        app->active_doc = existing;
        App_ToastF(app, Toast_Info, now_ms, "El archivo ya está abierto.");
        return true;
    }

    ErrorStatus err = {};
    DocFileKind kind = App_DetectFileKind(path, &err);
    if(kind == DocFileKind_LegacyJson)
    {
        App_ToastF(app, Toast_Warn, now_ms, "El archivo es JSON legacy; la importación llega en el hito 8.");
        return false;
    }
    if(kind != DocFileKind_Cbor)
    {
        if(ErrorStatus_IsNone(&err))
        {
            ErrorStatus_Set(&err, ErrorCode_File_Format, "El archivo no es un documento .cbor válido");
        }
        App_ToastError(app, "No se pudo abrir el archivo", &err, now_ms);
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
    doc.ui.tool = Tool_Select;

    if(!DocFile_Open(path, &doc.file, &doc.model, &err))
    {
        App_ToastError(app, "No se pudo abrir el archivo", &err, now_ms);
        Arena_Release(doc_arena);
        return false;
    }

    if(doc.model.proyecto.edificio_count > 0)
    {
        doc.ui.sel_edificio = doc.model.proyecto.edificios[0].id;
    }
    B8 had_tail = doc.file.discarded_tail;
    String8 warning = doc.file.warning;
    app->next_doc_id += 1;
    U32 index = App_AppendDoc(app, &doc);
    app->active_doc = index;
    app->confirm.active = false;
    if(had_tail)
    {
        App_ToastF(app, Toast_Warn, now_ms, "%.*s", (int)warning.len, (char *)warning.data);
    }
    else
    {
        App_ToastF(app, Toast_Success, now_ms, "Documento abierto.");
    }
    return true;
}

function B8
App_TryCloseDoc(App *app, U32 index, U64 now_ms)
{
    if(index >= app->doc_count) return true;
    Doc *doc = &app->docs[index];
    if(Autosave_IsPending(&doc->save))
    {
        ErrorStatus err = {};
        if(!Autosave_Flush(&doc->save, &doc->file, &doc->model, now_ms, &err))
        {
            App_ToastError(app, "No se pudo guardar el documento", &err, now_ms);
            String8 name = App_PathBasename(doc->path);
            if(name.len > 32) name.len = 32;
            char text[APP_CONFIRM_TEXT_CAP];
            String8Buffer buf = String8Buffer_Fixed(text, sizeof(text) - 1);
            String8Buffer_PushV(null, &buf, "No se pudo guardar '%.*s'. ¿Cerrar sin guardar?",
                                (int)name.len, (char *)name.data);
            Confirm_Open(&app->confirm, Confirm_CloseDocForce, doc->id,
                         S("No se pudo guardar"), String8{buf.data, buf.len},
                         S("Cerrar sin guardar"), S("Cancelar"), now_ms);
            return false;
        }
    }
    App_RemoveDocAt(app, index);
    return true;
}

function void
App_SwitchTab(App *app, U32 index, U64 now_ms)
{
    if(index >= app->doc_count || index == app->active_doc) return;
    if(app->active_doc != APP_NO_DOC && app->active_doc < app->doc_count)
    {
        Doc *outgoing = &app->docs[app->active_doc];
        if(Autosave_IsPending(&outgoing->save))
        {
            ErrorStatus err = {};
            if(!Autosave_Flush(&outgoing->save, &outgoing->file, &outgoing->model, now_ms, &err))
            {
                App_ToastError(app, "No se pudo guardar el documento", &err, now_ms);
            }
        }
        outgoing->ui.tool = Tool_Select;
    }
    app->active_doc = index;
}

function void
App_SaveActive(App *app, U64 now_ms)
{
    Doc *doc = App_ActiveDoc(app);
    if(!doc)
    {
        App_ToastF(app, Toast_Info, now_ms, "No hay ningún documento activo.");
        return;
    }
    ErrorStatus err = {};
    if(!Autosave_ManualSave(&doc->save, &doc->file, &doc->model, now_ms, &err))
    {
        App_ToastError(app, "No se pudo guardar el proyecto", &err, now_ms);
        return;
    }
    App_ToastF(app, Toast_Success, now_ms, "Proyecto guardado.");
}

function void
App_ExportActive(App *app, U64 now_ms)
{
    Doc *doc = App_ActiveDoc(app);
    if(!doc)
    {
        App_ToastF(app, Toast_Info, now_ms, "No hay ningún documento activo para exportar.");
        return;
    }

    if(Autosave_IsPending(&doc->save))
    {
        ErrorStatus flush_err = {};
        if(!Autosave_Flush(&doc->save, &doc->file, &doc->model, now_ms, &flush_err))
        {
            App_ToastError(app, "No se pudo guardar antes de exportar", &flush_err, now_ms);
            return;
        }
    }

    String8 default_name = App_MakeExportName(g_ui.frame_arena, doc->path);
    String8 out_path = {};
    ErrorStatus err = {};
    if(!Platform_DialogSaveFile(g_ui.frame_arena, default_name, PlatformFileDialog_Projects, &out_path, &err))
    {
        if(!ErrorStatus_IsNone(&err))
        {
            App_ToastError(app, "No se pudo elegir el destino de exportación", &err, now_ms);
        }
        return;
    }
    if(out_path.len == 0) return;

    if(App_PathEqual(out_path, doc->path))
    {
        App_ToastF(app, Toast_Error, now_ms, "Elegí un archivo distinto al documento abierto.");
        return;
    }

    if(!DocFile_WriteSnapshot(out_path, &doc->model, &err))
    {
        App_ToastError(app, "No se pudo exportar el proyecto", &err, now_ms);
        return;
    }
    App_ToastF(app, Toast_Success, now_ms, "Copia exportada.");
}

function void
App_NewDialog(App *app, U64 now_ms)
{
    String8 path = {};
    ErrorStatus err = {};
    if(!Platform_DialogSaveFile(g_ui.frame_arena, S("nuevo.cbor"), PlatformFileDialog_Projects, &path, &err))
    {
        if(!ErrorStatus_IsNone(&err))
        {
            App_ToastError(app, "No se pudo elegir el archivo nuevo", &err, now_ms);
        }
        return;
    }
    if(path.len == 0) return;
    App_CreateNewDoc(app, path, now_ms);
}

function void
App_OpenDialog(App *app, U64 now_ms)
{
    PlatformPathList list = {};
    ErrorStatus err = {};
    if(!Platform_DialogOpenFile(g_ui.frame_arena, PlatformFileDialog_Projects, true, &list, &err))
    {
        if(!ErrorStatus_IsNone(&err))
        {
            App_ToastError(app, "No se pudo abrir el diálogo de archivos", &err, now_ms);
        }
        return;
    }
    for(U32 i = 0; i < list.count; i += 1)
    {
        App_OpenDocument(app, list.paths[i], now_ms);
    }
}

function void
App_AddEdificio(App *app, U64 now_ms)
{
    Doc *doc = App_ActiveDoc(app);
    if(!doc) return;
    U32 number = doc->model.proyecto.edificio_count + 1;
    String8 name = String8_Format(g_ui.frame_arena, "Edificio %u", number);
    U64 id = Model_AllocId(&doc->model);
    Model_AddEdificio(&doc->model, id, name);
    doc->ui.sel_edificio = id;
    doc->ui.sel_bloque = 0;
    doc->ui.sel_croquis = 0;
    doc->ui.sel_pieza = 0;
    Autosave_MarkDirty(&doc->save, now_ms);
}

function B8
App_RequestWindowClose(void)
{
    App *app = &g_capp;
    U64 now_ms = app->now_ms;
    ErrorStatus first_err = {};
    U64 failed_doc_id = 0;
    B8 failed = false;

    for(U32 i = 0; i < app->doc_count; i += 1)
    {
        Doc *doc = &app->docs[i];
        if(!Autosave_IsPending(&doc->save)) continue;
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

    if(failed)
    {
        App_ToastError(app, "Error al guardar", &first_err, now_ms);
        Confirm_Open(&app->confirm, Confirm_CloseWindowForce, failed_doc_id,
                     S("No se pudieron guardar los cambios"),
                     S("¿Cerrar la ventana de todos modos? Se pueden perder cambios."),
                     S("Cerrar sin guardar"), S("Cancelar"), now_ms);
        return false;
    }
    return true;
}

function B8
App_TakeQuitRequest(void)
{
    B8 result = g_capp.quit_requested;
    g_capp.quit_requested = false;
    return result;
}

function void
App_ApplyAction(App *app, AppUiAction *action, U64 now_ms)
{
    if(!action || action->kind == AppAction_None) return;

    switch(action->kind)
    {
        case AppAction_NewDoc:
        {
            App_NewDialog(app, now_ms);
        } break;

        case AppAction_OpenDialog:
        {
            App_OpenDialog(app, now_ms);
        } break;

        case AppAction_CloseDoc:
        {
            App_TryCloseDoc(app, action->index, now_ms);
        } break;

        case AppAction_SwitchTab:
        {
            App_SwitchTab(app, action->index, now_ms);
        } break;

        case AppAction_Save:
        {
            App_SaveActive(app, now_ms);
        } break;

        case AppAction_Export:
        {
            App_ExportActive(app, now_ms);
        } break;

        case AppAction_AddEdificio:
        {
            App_AddEdificio(app, now_ms);
        } break;

        case AppAction_SelectEdificio:
        {
            Doc *doc = App_ActiveDoc(app);
            if(doc)
            {
                doc->ui.sel_edificio = action->id;
                doc->ui.sel_bloque = 0;
                doc->ui.sel_croquis = 0;
                doc->ui.sel_pieza = 0;
            }
        } break;

        case AppAction_ConfirmAccept:
        {
            if(!app->confirm.active) break;
            ConfirmAction confirm_action = app->confirm.action;
            U64 doc_id = app->confirm.doc_id;
            app->confirm.active = false;
            if(confirm_action == Confirm_CloseDocForce)
            {
                U32 index = App_FindDocById(app, doc_id);
                if(index != APP_NO_DOC) App_RemoveDocAt(app, index);
            }
            else if(confirm_action == Confirm_CloseWindowForce)
            {
                App_RemoveAllDocsForce(app);
                app->quit_requested = true;
            }
        } break;

        case AppAction_ConfirmCancel:
        {
            app->confirm.active = false;
        } break;

        case AppAction_ShowRepetidas:
        {
            App_ToastF(app, Toast_Info, now_ms, "Las piezas repetidas se implementan en el hito 9.");
        } break;

        case AppAction_ShowExample:
        {
            App_ToastF(app, Toast_Info, now_ms, "El documento Ejemplo se implementa en el hito 9.");
        } break;

        default: break;
    }
}

//
// Autosave loop / hotkeys / frame entry point
//

function void
App_RunAutosave(App *app, U64 now_ms, B8 focus_lost)
{
    for(U32 i = 0; i < app->doc_count; i += 1)
    {
        Doc *doc = &app->docs[i];
        DocSaveState previous = doc->save.state;
        ErrorStatus err = {};
        B8 ok = focus_lost
                    ? Autosave_Flush(&doc->save, &doc->file, &doc->model, now_ms, &err)
                    : Autosave_Update(&doc->save, &doc->file, &doc->model, now_ms, &err);
        if(!ok && previous != DocSaveState_Error)
        {
            App_ToastError(app, "Error al guardar", &err, now_ms);
        }
    }
}

function void
App_HandleHotkeys(App *app, AppUiAction *action)
{
    if(UI_WantsKeyboard()) return;
    UI_Input *in = &g_ui.input;
    for(U32 i = 0; i < in->event_count; i += 1)
    {
        UI_Event *ev = &in->events[i];
        if(ev->kind != UI_EventKind_Key || ev->repeated) continue;
        if((ev->mods & UI_Mod_Ctrl) == 0) continue;
        if(ev->key == 'S')
        {
            action->kind = AppAction_Save;
            return;
        }
        if(ev->key == 'O')
        {
            action->kind = AppAction_OpenDialog;
            return;
        }
        if(ev->key == 'W')
        {
            if(app->doc_count > 0 && app->active_doc != APP_NO_DOC)
            {
                action->kind = AppAction_CloseDoc;
                action->index = app->active_doc;
            }
            return;
        }
    }
}

function void
App_Init(void)
{
    g_capp = {};
    g_capp.persist_arena = Arena_Alloc(Mebibyte(8), 8);
    g_capp.active_doc = APP_NO_DOC;
    g_capp.next_doc_id = 1;
}

function void
App_Build(U64 now_ms, B8 focus_lost)
{
    App *app = &g_capp;
    app->now_ms = now_ms;
    ToastQueue_Prune(&app->toasts, now_ms);

    if(app->confirm.active && g_ui.input.cancel_pressed)
    {
        app->confirm.active = false;
    }

    App_RunAutosave(app, now_ms, focus_lost);

    AppUiAction pre_action = {};
    if(!app->confirm.active)
    {
        App_HandleHotkeys(app, &pre_action);
        if(pre_action.kind != AppAction_None)
        {
            App_ApplyAction(app, &pre_action, now_ms);
        }
    }

    AppUiAction action = {};
    UI_ShellBuild(app, now_ms, &action);
    if(action.kind != AppAction_None && !app->confirm.active)
    {
        App_ApplyAction(app, &action, now_ms);
    }
    else if(action.kind == AppAction_ConfirmAccept || action.kind == AppAction_ConfirmCancel)
    {
        App_ApplyAction(app, &action, now_ms);
    }
}

function void
App_Shutdown(void)
{
    App *app = &g_capp;
    U64 now_ms = app->now_ms;
    for(U32 i = 0; i < app->doc_count; i += 1)
    {
        Doc *doc = &app->docs[i];
        if(Autosave_IsPending(&doc->save))
        {
            ErrorStatus ignored = {};
            Autosave_Flush(&doc->save, &doc->file, &doc->model, now_ms, &ignored);
        }
    }
    App_RemoveAllDocsForce(app);
    if(app->persist_arena.base)
    {
        Arena_Release(&app->persist_arena);
    }
    g_capp = {};
}
