#pragma once

// Application settings backed by config.json (next to the executable).
// The JSON parser/writer is the standalone big-dog-fw/deps/json.h; this file
// only maps between the JSON DOM and AppSettings, preserving unknown keys and
// object order when saving.

#include "../big-dog-fw/base.h"
#include "../big-dog-fw/platform.h"
#include "../big-dog-fw/deps/json.h"
#include "autosave.h"

#define SETTINGS_MAX_FILE_BYTES (64 * 1024)
#define SETTINGS_CONFIG_FILENAME "config.json"

global_var const ErrorCode ErrorCode_Settings_Corrupt = ErrorCode_Make(ErrorFacility_App, 20);

typedef enum AppThemePreference
{
    AppTheme_Light = 0, // default: preserves the light palette
    AppTheme_Dark,
    AppTheme_Auto,
} AppThemePreference;

typedef struct AppSettings
{
    AppThemePreference theme;
    AutosaveSettings autosave; // concrete values; zero still resolves to defaults

    char path[MAX_PATH];
    B8 config_missing;   // file did not exist at load time (create defaults)
    B8 config_malformed; // load failed; never overwrite the user's file
} AppSettings;

function AppSettings
Settings_Default(void)
{
    AppSettings settings = {};
    settings.theme = AppTheme_Light;
    settings.autosave.disabled = false;
    settings.autosave.debounce_ms = AUTOSAVE_DEBOUNCE_MS;
    settings.autosave.interval_ms = AUTOSAVE_INTERVAL_MS;
    settings.autosave.max_dirty_ms = AUTOSAVE_MAX_DIRTY_MS;
    return settings;
}

function const char *
Settings_ThemeName(AppThemePreference theme)
{
    switch(theme)
    {
        case AppTheme_Dark: return "dark";
        case AppTheme_Auto: return "auto";
        default: return "light";
    }
}

//
// Arena-backed json_allocator adapter
//

function void *
Settings_JsonAlloc(void *user, USize size, USize alignment)
{
    Arena *arena = (Arena *)user;
    if(alignment == 0) alignment = 8;
    return Arena_Push(arena, size, alignment);
}

function void
Settings_JsonFree(void *user, void *ptr, USize size)
{
    (void)user;
    (void)ptr;
    (void)size;
}

function json_allocator
Settings_JsonAllocator(Arena *arena)
{
    json_allocator alloc = {};
    alloc.user = arena;
    alloc.alloc = Settings_JsonAlloc;
    alloc.free = Settings_JsonFree;
    return alloc;
}

//
// JSON <-> AppSettings
//

function B8
Settings_JsonStringEquals(const json_value *value, const char *text)
{
    const char *data = null;
    USize len = 0;
    if(!json_get_string(value, &data, &len)) return false;
    USize text_len = String8_CStringLength(text);
    if(len != text_len) return false;
    for(USize i = 0; i < len; i += 1)
    {
        if(data[i] != text[i]) return false;
    }
    return true;
}

function void
Settings_WarnNumber(const char *key, U32 min_value, U32 max_value)
{
    Log_WriteF(LogLevel_Warn, "config: '%s' must be an integer in [%u..%u]; using default",
               key, min_value, max_value);
}

function B8
Settings_ApplyU32(const json_value *value, const char *key, U32 min_value, U32 max_value, U32 *out)
{
    if(!value || json_value_type(value) != JSON_TYPE_NUMBER)
    {
        Settings_WarnNumber(key, min_value, max_value);
        return false;
    }

    U64 number = 0;
    S64 signed_number = 0;
    B8 is_u64 = (B8)json_get_u64(value, &number);
    B8 is_i64 = (B8)json_get_i64(value, &signed_number);
    B8 valid = false;
    if(is_i64 && signed_number >= 0)
    {
        number = (U64)signed_number;
        valid = true;
    }
    else if(is_u64)
    {
        valid = true;
    }

    B8 in_range = valid && number >= min_value && number <= max_value;
    if(!in_range)
    {
        Settings_WarnNumber(key, min_value, max_value);
        return false;
    }

    *out = (U32)number;
    return true;
}

function B8
Settings_ApplyJson(AppSettings *settings, const json_value *root)
{
    B8 valid_args = settings && root && json_value_type(root) == JSON_TYPE_OBJECT;
    if(!valid_args)
    {
        Log_WriteF(LogLevel_Warn, "config: root must be a JSON object; using defaults");
        return false;
    }

    const json_value *theme = json_object_get(root, "theme", 5);
    if(theme)
    {
        if(Settings_JsonStringEquals(theme, "light"))
        {
            settings->theme = AppTheme_Light;
        }
        else if(Settings_JsonStringEquals(theme, "dark"))
        {
            settings->theme = AppTheme_Dark;
        }
        else if(Settings_JsonStringEquals(theme, "auto"))
        {
            settings->theme = AppTheme_Auto;
        }
        else
        {
            Log_WriteF(LogLevel_Warn,
                       "config: 'theme' must be \"light\", \"dark\" or \"auto\"; using default");
        }
    }

    const json_value *autosave = json_object_get(root, "autosave", 8);
    if(autosave)
    {
        if(json_value_type(autosave) != JSON_TYPE_OBJECT)
        {
            Log_WriteF(LogLevel_Warn, "config: 'autosave' must be an object; using defaults");
        }
        else
        {
            const json_value *enabled = json_object_get(autosave, "enabled", 7);
            if(enabled)
            {
                int enabled_value = 0;
                if(json_get_bool(enabled, &enabled_value))
                {
                    settings->autosave.disabled = enabled_value ? false : true;
                }
                else
                {
                    Log_WriteF(LogLevel_Warn,
                               "config: 'autosave.enabled' must be true or false; using default");
                }
            }

            const json_value *debounce = json_object_get(autosave, "debounce_ms", 11);
            if(debounce)
            {
                Settings_ApplyU32(debounce, "autosave.debounce_ms",
                                  AUTOSAVE_DEBOUNCE_MIN_MS, AUTOSAVE_DEBOUNCE_MAX_MS,
                                  &settings->autosave.debounce_ms);
            }

            const json_value *interval = json_object_get(autosave, "interval_ms", 11);
            if(interval)
            {
                Settings_ApplyU32(interval, "autosave.interval_ms",
                                  AUTOSAVE_INTERVAL_MIN_MS, AUTOSAVE_INTERVAL_MAX_MS,
                                  &settings->autosave.interval_ms);
            }

            const json_value *max_dirty = json_object_get(autosave, "max_dirty_ms", 12);
            if(max_dirty)
            {
                Settings_ApplyU32(max_dirty, "autosave.max_dirty_ms",
                                  AUTOSAVE_MAX_DIRTY_MIN_MS, AUTOSAVE_MAX_DIRTY_MAX_MS,
                                  &settings->autosave.max_dirty_ms);
            }
        }
    }

    return true;
}

//
// File load/save
//

function void
Settings_Load(AppSettings *settings, String8 path, Arena *scratch)
{
    if(!settings) return;

    AppSettings loaded = Settings_Default();
    USize path_len = path.len;
    if(path_len > ArrayCount(loaded.path) - 1) path_len = ArrayCount(loaded.path) - 1;
    if(path_len && path.data)
    {
        Platform_MemCopy(loaded.path, (void *)path.data, path_len);
    }
    loaded.path[path_len] = 0;
    *settings = loaded;

    if(!path.data || path.len == 0 || !scratch)
    {
        settings->config_malformed = true;
        return;
    }

    PlatformFileInfo info = {};
    ErrorStatus info_err = {};
    if(!Platform_FileGetInfo(path, &info, &info_err))
    {
        String8 msg = ErrorStatus_Message(&info_err);
        Log_WriteF(LogLevel_Warn, "config: could not inspect '%.*s': %.*s",
                   (int)path.len, (char *)path.data, (int)msg.len, (char *)msg.data);
        settings->config_malformed = true;
        return;
    }
    if(!info.exists)
    {
        settings->config_missing = true;
        return;
    }
    if(info.size > SETTINGS_MAX_FILE_BYTES)
    {
        Log_WriteF(LogLevel_Warn, "config: '%s' is too large (%llu bytes, max %u); using defaults",
                   loaded.path, (unsigned long long)info.size, (unsigned)SETTINGS_MAX_FILE_BYTES);
        settings->config_malformed = true;
        return;
    }

    ArenaTemp mark = ArenaTemp_Begin(scratch);
    File file = {};
    ErrorStatus read_err = {};
    if(!Platform_FileLoad(scratch, path, &file, &read_err))
    {
        String8 msg = ErrorStatus_Message(&read_err);
        Log_WriteF(LogLevel_Warn, "config: could not read '%s': %.*s",
                   loaded.path, (int)msg.len, (char *)msg.data);
        settings->config_malformed = true;
        ArenaTemp_End(&mark);
        return;
    }

    json_document doc = {};
    json_allocator alloc = Settings_JsonAllocator(scratch);
    json_error json_err = {};
    if(!json_parse(&doc, file.content, file.size, &alloc, &json_err))
    {
        Log_WriteF(LogLevel_Warn, "config: invalid JSON at %u:%u: %s",
                   json_err.line, json_err.column, json_error_string(json_err.code));
        settings->config_malformed = true;
        ArenaTemp_End(&mark);
        return;
    }

    const json_value *root = json_document_root(&doc);
    if(!Settings_ApplyJson(settings, root))
    {
        settings->config_malformed = true;
    }
    json_document_destroy(&doc);
    ArenaTemp_End(&mark);
}

function B8
Settings_ObjectSet(json_document *doc, json_value *object, const char *key,
                   const json_value *value)
{
    if(!value) return false;
    return (B8)json_object_set(doc, object, key, String8_CStringLength(key), (json_value *)value);
}

function B8
Settings_ObjectSetString(json_document *doc, json_value *object, const char *key,
                         const char *text)
{
    USize len = String8_CStringLength(text);
    json_value *value = json_new_string(doc, text, len);
    return Settings_ObjectSet(doc, object, key, value);
}

function B8
Settings_ObjectSetU32(json_document *doc, json_value *object, const char *key, U32 value)
{
    json_value *number = json_new_uint(doc, (U64)value);
    return Settings_ObjectSet(doc, object, key, number);
}

typedef struct SettingsWriteContext
{
    Arena *arena;
    String8Buffer buffer;
} SettingsWriteContext;

function int
Settings_WriteCallback(void *user, const char *data, size_t len)
{
    SettingsWriteContext *ctx = (SettingsWriteContext *)user;
    if(!ctx) return 0;
    return String8Buffer_PushBytes(ctx->arena, &ctx->buffer, data, (USize)len) ? 1 : 0;
}

function B8
Settings_Save(AppSettings *settings, ErrorStatus *err)
{
    if(!settings)
    {
        ErrorStatus_Set(err, ErrorCode_InvalidArgument, "Settings_Save: invalid argument");
        return false;
    }
    if(settings->config_malformed)
    {
        ErrorStatus_Set(err, ErrorCode_Settings_Corrupt,
                        "config.json is malformed; not overwriting '%s'", settings->path);
        return false;
    }

    String8 path = String8_FromCString(settings->path);
    B8 ok = false;
    Arena temp = Arena_Alloc(Mebibyte(1), 8);
    json_document doc = {};
    json_allocator alloc = Settings_JsonAllocator(&temp);
    B8 doc_ready = false;
    PlatformFileInfo info = {};
    ErrorStatus info_err = {};
    json_value *root = null;
    json_value *autosave = null;
    U32 debounce_ms = 0;
    U32 interval_ms = 0;
    U32 max_dirty_ms = 0;
    B8 updated = false;
    SettingsWriteContext ctx = {};
    B8 wrote = false;

    if(!json_document_init(&doc, &alloc))
    {
        ErrorStatus_Set(err, ErrorCode_OutOfMemory, "config: could not initialize JSON document");
        goto cleanup;
    }
    doc_ready = true;

    if(!Platform_FileGetInfo(path, &info, &info_err))
    {
        if(err && !ErrorStatus_IsNone(&info_err)) *err = info_err;
        goto cleanup;
    }

    if(info.exists)
    {
        if(info.size > SETTINGS_MAX_FILE_BYTES)
        {
            ErrorStatus_Set(err, ErrorCode_Settings_Corrupt,
                            "config.json is too large (%llu bytes); not overwriting",
                            (unsigned long long)info.size);
            goto cleanup;
        }

        File file = {};
        ErrorStatus read_err = {};
        if(!Platform_FileLoad(&temp, path, &file, &read_err))
        {
            if(err && !ErrorStatus_IsNone(&read_err)) *err = read_err;
            goto cleanup;
        }

        json_error json_err = {};
        if(!json_parse(&doc, file.content, file.size, &alloc, &json_err))
        {
            ErrorStatus_Set(err, ErrorCode_Settings_Corrupt,
                            "config.json is invalid at %u:%u: %s; not overwriting",
                            json_err.line, json_err.column, json_error_string(json_err.code));
            goto cleanup;
        }

        root = json_document_root_mut(&doc);
        if(!root || json_value_type(root) != JSON_TYPE_OBJECT)
        {
            ErrorStatus_Set(err, ErrorCode_Settings_Corrupt,
                            "config.json root is not an object; not overwriting");
            goto cleanup;
        }
    }
    else
    {
        root = json_new_object(&doc);
        if(!root || !json_document_set_root(&doc, root))
        {
            ErrorStatus_Set(err, ErrorCode_OutOfMemory, "config: out of memory");
            goto cleanup;
        }
    }

    if(!Settings_ObjectSetString(&doc, root, "theme", Settings_ThemeName(settings->theme)))
    {
        ErrorStatus_Set(err, ErrorCode_OutOfMemory, "config: out of memory");
        goto cleanup;
    }

    autosave = (json_value *)json_object_get(root, "autosave", 8);
    if(!autosave || json_value_type(autosave) != JSON_TYPE_OBJECT)
    {
        autosave = json_new_object(&doc);
        if(!autosave || !Settings_ObjectSet(&doc, root, "autosave", autosave))
        {
            ErrorStatus_Set(err, ErrorCode_OutOfMemory, "config: out of memory");
            goto cleanup;
        }
    }

    debounce_ms = AutosaveSettings_DebounceMs(&settings->autosave);
    interval_ms = AutosaveSettings_IntervalMs(&settings->autosave);
    max_dirty_ms = AutosaveSettings_MaxDirtyMs(&settings->autosave);
    updated = Settings_ObjectSet(&doc, autosave, "enabled",
                                 json_new_bool(&doc, settings->autosave.disabled ? 0 : 1)) &&
              Settings_ObjectSetU32(&doc, autosave, "debounce_ms", debounce_ms) &&
              Settings_ObjectSetU32(&doc, autosave, "interval_ms", interval_ms) &&
              Settings_ObjectSetU32(&doc, autosave, "max_dirty_ms", max_dirty_ms);
    if(!updated)
    {
        ErrorStatus_Set(err, ErrorCode_OutOfMemory, "config: out of memory");
        goto cleanup;
    }

    ctx.arena = &temp;
    ctx.buffer = String8Buffer_Alloc(&temp, 256);
    wrote = json_write(root, Settings_WriteCallback, &ctx, 2) ? true : false;
    if(wrote)
    {
        wrote = String8Buffer_PushCString(&temp, &ctx.buffer, "\n");
    }
    if(!wrote)
    {
        ErrorStatus_Set(err, ErrorCode_OutOfMemory, "config: could not serialize JSON");
        goto cleanup;
    }

    if(!Platform_FileWriteAtomic(path, ctx.buffer.data, ctx.buffer.len, err))
    {
        goto cleanup;
    }

    settings->config_missing = false;
    settings->config_malformed = false;
    ok = true;

cleanup:
    if(doc_ready) json_document_destroy(&doc);
    Arena_Release(&temp);
    return ok;
}
