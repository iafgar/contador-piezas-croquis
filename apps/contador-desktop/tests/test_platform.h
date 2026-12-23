#pragma once

// Test-only platform layer: real Win32 file primitives (no D3D, no UI) plus
// harmless stubs for logging/dialogs/clipboard. Included after base.h by
// contador_test.cpp.

function void
Platform_LogWrite(LogLevel level, String8 message)
{
    (void)level;
    (void)message;
}

function void
Platform_ErrorDialog(String8 title, String8 message)
{
    (void)title;
    (void)message;
}

function String8
Platform_ClipboardGetText(Arena *arena, ErrorStatus *err)
{
    (void)arena;
    (void)err;
    return String8{};
}

function B8
Platform_ClipboardSetText(Arena *arena, String8 text, ErrorStatus *err)
{
    (void)arena;
    (void)text;
    (void)err;
    return false;
}

function B8
Test_WidePathZ(String8 path, WCHAR *out, int cap)
{
    if(!path.data || path.len == 0) return false;
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)path.data, (int)path.len, out, cap - 1);
    if(n <= 0) return false;
    out[n] = 0;
    return true;
}

function B8
Platform_FileGetInfo(String8 path, PlatformFileInfo *info, ErrorStatus *err)
{
    if(!info)
    {
        ErrorStatus_Set(err, ErrorCode_InvalidArgument, "Platform_FileGetInfo: invalid info");
        return false;
    }
    *info = {};
    WCHAR wide[2048];
    if(!Test_WidePathZ(path, wide, (int)ArrayCount(wide)))
    {
        ErrorStatus_Set(err, ErrorCode_InvalidArgument, "Invalid test path");
        return false;
    }

    WIN32_FILE_ATTRIBUTE_DATA data = {};
    if(!GetFileAttributesExW(wide, GetFileExInfoStandard, &data))
    {
        U32 win_err = GetLastError();
        if(win_err == ERROR_FILE_NOT_FOUND || win_err == ERROR_PATH_NOT_FOUND)
        {
            info->exists = false;
            return true;
        }
        ErrorStatus_SetWin32(err, ErrorCode_Platform_FileOpen, win_err, "GetFileAttributesExW failed");
        return false;
    }
    info->exists = true;
    info->size = ((U64)data.nFileSizeHigh << 32) | (U64)data.nFileSizeLow;
    info->mtime = ((U64)data.ftLastWriteTime.dwHighDateTime << 32) | (U64)data.ftLastWriteTime.dwLowDateTime;
    return true;
}

function B8
Platform_FileDelete(String8 path, ErrorStatus *err)
{
    WCHAR wide[2048];
    if(!Test_WidePathZ(path, wide, (int)ArrayCount(wide)))
    {
        ErrorStatus_Set(err, ErrorCode_InvalidArgument, "Invalid test path");
        return false;
    }
    if(!DeleteFileW(wide))
    {
        U32 win_err = GetLastError();
        if(win_err == ERROR_FILE_NOT_FOUND || win_err == ERROR_PATH_NOT_FOUND) return true;
        ErrorStatus_SetWin32(err, ErrorCode_Platform_FileWrite, win_err, "DeleteFileW failed");
        return false;
    }
    return true;
}

function B8
Platform_FileWriteAtomic(String8 path, const void *bytes, USize size, ErrorStatus *err)
{
    WCHAR wide[2048];
    WCHAR tmp[2050];
    if(!Test_WidePathZ(path, wide, (int)ArrayCount(wide)))
    {
        ErrorStatus_Set(err, ErrorCode_InvalidArgument, "Invalid test path");
        return false;
    }
    {
        USize len = 0;
        while(wide[len]) len += 1;
        if(len + 5 >= ArrayCount(tmp))
        {
            ErrorStatus_Set(err, ErrorCode_InvalidArgument, "Test path too long");
            return false;
        }
        for(USize i = 0; i < len; i += 1) tmp[i] = wide[i];
        tmp[len + 0] = L'.';
        tmp[len + 1] = L't';
        tmp[len + 2] = L'm';
        tmp[len + 3] = L'p';
        tmp[len + 4] = 0;
    }

    HANDLE handle = CreateFileW(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if(handle == INVALID_HANDLE_VALUE)
    {
        ErrorStatus_SetWin32(err, ErrorCode_Platform_FileWrite, GetLastError(), "Could not create temp file");
        return false;
    }

    const U8 *src = (const U8 *)bytes;
    USize at = 0;
    B8 write_ok = true;
    U32 write_err = 0;
    while(at < size)
    {
        USize remaining = size - at;
        DWORD chunk = (DWORD)(remaining < 0x40000000 ? remaining : 0x40000000);
        DWORD written = 0;
        if(!WriteFile(handle, src + at, chunk, &written, NULL) || written == 0)
        {
            write_err = GetLastError();
            write_ok = false;
            break;
        }
        at += written;
    }
    if(write_ok && !FlushFileBuffers(handle))
    {
        write_err = GetLastError();
        write_ok = false;
    }
    CloseHandle(handle);
    if(!write_ok)
    {
        DeleteFileW(tmp);
        ErrorStatus_SetWin32(err, ErrorCode_Platform_FileWrite, write_err, "Could not write temp file");
        return false;
    }
    if(!MoveFileExW(tmp, wide, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        U32 win_err = GetLastError();
        DeleteFileW(tmp);
        ErrorStatus_SetWin32(err, ErrorCode_Platform_FileWrite, win_err, "MoveFileExW failed");
        return false;
    }
    return true;
}

function B8
Platform_FileOpenAppend(String8 path, PlatformFileHandle *out, ErrorStatus *err)
{
    if(!out)
    {
        ErrorStatus_Set(err, ErrorCode_InvalidArgument, "Platform_FileOpenAppend: invalid out");
        return false;
    }
    *out = {};
    WCHAR wide[2048];
    if(!Test_WidePathZ(path, wide, (int)ArrayCount(wide)))
    {
        ErrorStatus_Set(err, ErrorCode_InvalidArgument, "Invalid test path");
        return false;
    }
    HANDLE handle = CreateFileW(wide, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if(handle == INVALID_HANDLE_VALUE)
    {
        ErrorStatus_SetWin32(err, ErrorCode_Platform_FileOpen, GetLastError(), "CreateFileW failed");
        return false;
    }
    LARGE_INTEGER zero = {};
    if(!SetFilePointerEx(handle, zero, NULL, FILE_END))
    {
        U32 win_err = GetLastError();
        CloseHandle(handle);
        ErrorStatus_SetWin32(err, ErrorCode_Platform_FileWrite, win_err, "SetFilePointerEx failed");
        return false;
    }
    out->handle = (void *)handle;
    return true;
}

function B8
Platform_FileWrite(PlatformFileHandle *file, const void *bytes, USize size, ErrorStatus *err)
{
    if(!file || !file->handle || (size > 0 && !bytes))
    {
        ErrorStatus_Set(err, ErrorCode_InvalidArgument, "Platform_FileWrite: invalid argument");
        return false;
    }
    const U8 *src = (const U8 *)bytes;
    USize at = 0;
    while(at < size)
    {
        USize remaining = size - at;
        DWORD chunk = (DWORD)(remaining < 0x40000000 ? remaining : 0x40000000);
        DWORD written = 0;
        if(!WriteFile((HANDLE)file->handle, src + at, chunk, &written, NULL) || written == 0)
        {
            ErrorStatus_SetWin32(err, ErrorCode_Platform_FileWrite, GetLastError(), "WriteFile failed");
            return false;
        }
        at += written;
    }
    return true;
}

function B8
Platform_FileFlush(PlatformFileHandle *file, ErrorStatus *err)
{
    if(!file || !file->handle)
    {
        ErrorStatus_Set(err, ErrorCode_InvalidArgument, "Platform_FileFlush: invalid argument");
        return false;
    }
    if(!FlushFileBuffers((HANDLE)file->handle))
    {
        ErrorStatus_SetWin32(err, ErrorCode_Platform_FileWrite, GetLastError(), "FlushFileBuffers failed");
        return false;
    }
    return true;
}

function B8
Platform_FileTruncate(PlatformFileHandle *file, U64 size, ErrorStatus *err)
{
    if(!file || !file->handle)
    {
        ErrorStatus_Set(err, ErrorCode_InvalidArgument, "Platform_FileTruncate: invalid argument");
        return false;
    }
    HANDLE handle = (HANDLE)file->handle;
    LARGE_INTEGER pos = {};
    pos.QuadPart = (LONGLONG)size;
    if(!SetFilePointerEx(handle, pos, NULL, FILE_BEGIN) ||
       !SetEndOfFile(handle) ||
       !SetFilePointerEx(handle, pos, NULL, FILE_BEGIN) ||
       !FlushFileBuffers(handle))
    {
        ErrorStatus_SetWin32(err, ErrorCode_Platform_FileWrite, GetLastError(), "Truncate failed");
        return false;
    }
    return true;
}

function void
Platform_FileClose(PlatformFileHandle *file)
{
    if(!file) return;
    if(file->handle) CloseHandle((HANDLE)file->handle);
    file->handle = null;
}

function B8
Platform_DialogOpenFile(Arena *arena, PlatformFileDialogKind kind, B8 multi, PlatformPathList *out, ErrorStatus *err)
{
    (void)arena;
    (void)kind;
    (void)multi;
    (void)out;
    (void)err;
    return false;
}

function B8
Platform_DialogSaveFile(Arena *arena, String8 default_name, PlatformFileDialogKind kind, String8 *out_path, ErrorStatus *err)
{
    (void)arena;
    (void)default_name;
    (void)kind;
    (void)out_path;
    (void)err;
    return false;
}
