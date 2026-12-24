#pragma once

// Autosave state machine (PLAN.md §6). Time is always supplied by the caller
// (milliseconds, monotonic) so the logic is deterministic and testable.

#include "../big-dog-fw/base.h"
#include "doc_file.h"

#ifndef AUTOSAVE_INTERVAL_MS
#define AUTOSAVE_INTERVAL_MS 5000
#endif
#ifndef AUTOSAVE_DEBOUNCE_MS
#define AUTOSAVE_DEBOUNCE_MS 280
#endif
#ifndef AUTOSAVE_MAX_DIRTY_MS
#define AUTOSAVE_MAX_DIRTY_MS 10000
#endif

#define COMPACT_PATCH_RATIO DOCFILE_COMPACT_PATCH_RATIO
#define COMPACT_PATCH_COUNT_MAX DOCFILE_COMPACT_PATCH_COUNT_MAX

typedef enum DocSaveState
{
    DocSaveState_Saved,
    DocSaveState_Dirty,
    DocSaveState_Saving,
    DocSaveState_Error,
} DocSaveState;

typedef struct AutosaveState
{
    DocSaveState state;
    U64 last_edit_ms;
    U64 dirty_since_ms;
    U64 next_save_ms;
    ErrorStatus save_error;
} AutosaveState;

function void
Autosave_Init(AutosaveState *save)
{
    if(!save) return;
    *save = {};
    save->state = DocSaveState_Saved;
}

function B8
Autosave_IsPending(const AutosaveState *save)
{
    if(!save) return false;
    return save->state == DocSaveState_Dirty ||
           save->state == DocSaveState_Error ||
           save->state == DocSaveState_Saving;
}

function void
Autosave_ClearError(AutosaveState *save)
{
    ErrorStatus_Clear(&save->save_error);
}

function void
Autosave_MarkSaved(AutosaveState *save)
{
    save->state = DocSaveState_Saved;
    save->dirty_since_ms = 0;
    save->next_save_ms = 0;
    Autosave_ClearError(save);
}

function void
Autosave_MarkDirty(AutosaveState *save, U64 now_ms)
{
    if(!save) return;
    if(save->state == DocSaveState_Dirty || save->state == DocSaveState_Error)
    {
        save->last_edit_ms = now_ms;
        return;
    }

    // Saved (or a transient Saving state): a fresh dirty period starts now.
    save->state = DocSaveState_Dirty;
    save->dirty_since_ms = now_ms;
    save->last_edit_ms = now_ms;
    save->next_save_ms = now_ms + AUTOSAVE_INTERVAL_MS;
    Autosave_ClearError(save);
}

// Earliest absolute time (ms) at which Autosave_Update would write, or 0 when
// no write is pending (clean/saving). Uses the same conditions as
// Autosave_CanWriteNow so the event loop can sleep until the deadline.
function U64
Autosave_NextDeadlineMs(const AutosaveState *save)
{
    if(!save) return 0;
    if(save->state != DocSaveState_Dirty && save->state != DocSaveState_Error) return 0;

    U64 debounce_at = save->last_edit_ms + AUTOSAVE_DEBOUNCE_MS;
    U64 max_dirty_at = save->dirty_since_ms + AUTOSAVE_MAX_DIRTY_MS;
    U64 edit_ready_at = (debounce_at < max_dirty_at) ? debounce_at : max_dirty_at;
    return (save->next_save_ms > edit_ready_at) ? save->next_save_ms : edit_ready_at;
}

function B8
Autosave_CanWriteNow(const AutosaveState *save, U64 now_ms)
{
    if(!save) return false;
    if(save->state != DocSaveState_Dirty && save->state != DocSaveState_Error) return false;
    if(now_ms < save->next_save_ms) return false;

    if(now_ms >= save->last_edit_ms && (now_ms - save->last_edit_ms) >= AUTOSAVE_DEBOUNCE_MS)
    {
        return true;
    }
    if(now_ms >= save->dirty_since_ms && (now_ms - save->dirty_since_ms) >= AUTOSAVE_MAX_DIRTY_MS)
    {
        return true;
    }
    return false;
}

function B8
Autosave_AttemptPatch(AutosaveState *save, DocFile *file, DocModel *model, U64 now_ms, ErrorStatus *out_err)
{
    save->state = DocSaveState_Saving;
    ErrorStatus err = {};
    B8 ok = DocFile_AppendPatch(file, model, &err);
    if(ok)
    {
        Autosave_MarkSaved(save);
        if(out_err) ErrorStatus_Clear(out_err);
        return true;
    }

    save->state = DocSaveState_Error;
    save->save_error = err;
    // Keep dirty timers; retry on the next 5 s tick (or immediately on flush/manual save).
    save->next_save_ms = now_ms + AUTOSAVE_INTERVAL_MS;
    if(out_err) *out_err = err;
    return false;
}

// Called once per frame for every open document.
function B8
Autosave_Update(AutosaveState *save, DocFile *file, DocModel *model, U64 now_ms, ErrorStatus *out_err)
{
    if(!Autosave_CanWriteNow(save, now_ms)) return true;
    return Autosave_AttemptPatch(save, file, model, now_ms, out_err);
}

// Immediate patch flush (tab switch, tab close, focus loss, window close).
function B8
Autosave_Flush(AutosaveState *save, DocFile *file, DocModel *model, U64 now_ms, ErrorStatus *out_err)
{
    if(!save) return true;
    if(save->state == DocSaveState_Dirty || save->state == DocSaveState_Error)
    {
        return Autosave_AttemptPatch(save, file, model, now_ms, out_err);
    }
    return true;
}

// Guardar / Ctrl+S: always writes a compacted snapshot, even when clean.
function B8
Autosave_ManualSave(AutosaveState *save, DocFile *file, DocModel *model, U64 now_ms, ErrorStatus *out_err)
{
    DocSaveState previous = save->state;
    save->state = DocSaveState_Saving;

    ErrorStatus err = {};
    B8 ok = DocFile_Compact(file, model, &err);
    if(ok)
    {
        Autosave_MarkSaved(save);
        if(out_err) ErrorStatus_Clear(out_err);
        return true;
    }

    save->state = DocSaveState_Error;
    save->save_error = err;
    if(previous == DocSaveState_Saved)
    {
        save->dirty_since_ms = now_ms;
        save->last_edit_ms = now_ms;
    }
    save->next_save_ms = now_ms + AUTOSAVE_INTERVAL_MS;
    if(out_err) *out_err = err;
    return false;
}
