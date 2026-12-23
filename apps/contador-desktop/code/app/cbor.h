#pragma once

// Minimal CBOR codec used by the document container (see PLAN.md §5).
// Only definite-length items are produced. The reader accepts definite-length
// items in any key order and rejects indefinite lengths, truncated payloads
// and invalid UTF-8 text.

#include "../big-dog-fw/base.h"

global_var const ErrorCode ErrorCode_Cbor_Truncated = ErrorCode_Make(ErrorFacility_App, 1);
global_var const ErrorCode ErrorCode_Cbor_Malformed = ErrorCode_Make(ErrorFacility_App, 2);
global_var const ErrorCode ErrorCode_Cbor_Depth = ErrorCode_Make(ErrorFacility_App, 3);
global_var const ErrorCode ErrorCode_Cbor_Unsupported = ErrorCode_Make(ErrorFacility_App, 4);

#define CBOR_MAX_DEPTH 32

//
// CRC32 (IEEE 802.3, reflected polynomial 0xEDB88320)
//

function U32
Crc32_Compute(const void *data, USize size)
{
    U32 table[256];
    for(U32 i = 0; i < 256; i += 1)
    {
        U32 c = i;
        for(U32 bit = 0; bit < 8; bit += 1)
        {
            c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        }
        table[i] = c;
    }

    U32 crc = 0xFFFFFFFFu;
    const U8 *bytes = (const U8 *)data;
    for(USize i = 0; i < size; i += 1)
    {
        crc = table[(crc ^ bytes[i]) & 0xFFu] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFFu;
}

//
// Writer
//

typedef struct CborWriter
{
    Arena *arena;
    String8Buffer buf;
} CborWriter;

function void
CborWriter_Begin(Arena *arena, CborWriter *w)
{
    w->arena = arena;
    w->buf = String8Buffer_Alloc(arena, 256);
}

function void
CborWriter_PushBytes(CborWriter *w, const void *bytes, USize len)
{
    String8Buffer_PushBytes(w->arena, &w->buf, bytes, len);
}

function void
CborWriter_PushByte(CborWriter *w, U8 byte)
{
    CborWriter_PushBytes(w, &byte, 1);
}

function void
CborWriter_WriteArg(CborWriter *w, U8 major, U64 arg)
{
    U8 prefix = (U8)(major << 5);
    if(arg < 24)
    {
        CborWriter_PushByte(w, (U8)(prefix | (U8)arg));
    }
    else if(arg <= 0xFFu)
    {
        U8 bytes[2] = {(U8)(prefix | 24), (U8)arg};
        CborWriter_PushBytes(w, bytes, 2);
    }
    else if(arg <= 0xFFFFu)
    {
        U8 bytes[3] = {(U8)(prefix | 25), (U8)(arg >> 8), (U8)arg};
        CborWriter_PushBytes(w, bytes, 3);
    }
    else if(arg <= 0xFFFFFFFFu)
    {
        U8 bytes[5] = {(U8)(prefix | 26), (U8)(arg >> 24), (U8)(arg >> 16), (U8)(arg >> 8), (U8)arg};
        CborWriter_PushBytes(w, bytes, 5);
    }
    else
    {
        U8 bytes[9];
        bytes[0] = (U8)(prefix | 27);
        for(U32 i = 0; i < 8; i += 1)
        {
            bytes[1 + i] = (U8)(arg >> (56 - i * 8));
        }
        CborWriter_PushBytes(w, bytes, 9);
    }
}

function void
CborWriter_Map(CborWriter *w, U32 count)
{
    CborWriter_WriteArg(w, 5, (U64)count);
}

function void
CborWriter_Array(CborWriter *w, U32 count)
{
    CborWriter_WriteArg(w, 4, (U64)count);
}

function void
CborWriter_Text(CborWriter *w, String8 text)
{
    CborWriter_WriteArg(w, 3, (U64)text.len);
    if(text.len) CborWriter_PushBytes(w, text.data, text.len);
}

function void
CborWriter_Bytes(CborWriter *w, const void *bytes, USize len)
{
    CborWriter_WriteArg(w, 2, (U64)len);
    if(len) CborWriter_PushBytes(w, bytes, len);
}

function void
CborWriter_U64(CborWriter *w, U64 value)
{
    CborWriter_WriteArg(w, 0, value);
}

function void
CborWriter_I64(CborWriter *w, S64 value)
{
    if(value >= 0)
    {
        CborWriter_WriteArg(w, 0, (U64)value);
    }
    else
    {
        CborWriter_WriteArg(w, 1, (U64)(-(value + 1)));
    }
}

function void
CborWriter_F32(CborWriter *w, F32 value)
{
    U32 bits = 0;
    Platform_MemCopy(&bits, &value, sizeof(bits));
    U8 bytes[5];
    bytes[0] = (U8)((7u << 5) | 26u);
    for(U32 i = 0; i < 4; i += 1)
    {
        bytes[1 + i] = (U8)(bits >> (24 - i * 8));
    }
    CborWriter_PushBytes(w, bytes, 5);
}

function void
CborWriter_F64(CborWriter *w, F64 value)
{
    U64 bits = 0;
    Platform_MemCopy(&bits, &value, sizeof(bits));
    U8 bytes[9];
    bytes[0] = (U8)((7u << 5) | 27u);
    for(U32 i = 0; i < 8; i += 1)
    {
        bytes[1 + i] = (U8)(bits >> (56 - i * 8));
    }
    CborWriter_PushBytes(w, bytes, 9);
}

function void
CborWriter_Bool(CborWriter *w, B8 value)
{
    CborWriter_PushByte(w, value ? 0xF5u : 0xF4u);
}

function void
CborWriter_Null(CborWriter *w)
{
    CborWriter_PushByte(w, 0xF6u);
}

function String8
CborWriter_End(CborWriter *w)
{
    return String8Buffer_View(&w->buf);
}

//
// Reader
//

typedef struct CborReader
{
    const U8 *data;
    USize size;
    USize pos;
    U32 depth;
    U32 max_depth;
} CborReader;

function CborReader
CborReader_Init(const void *data, USize size)
{
    CborReader r = {};
    r.data = (const U8 *)data;
    r.size = size;
    r.max_depth = CBOR_MAX_DEPTH;
    return r;
}

function CborReader
CborReader_InitEx(const void *data, USize size, U32 max_depth)
{
    CborReader r = CborReader_Init(data, size);
    r.max_depth = max_depth ? max_depth : 1;
    return r;
}

typedef struct CborHead
{
    U8 major;
    U8 ai;
    U64 arg;
} CborHead;

function B8
CborReader_PeekMajor(const CborReader *r, U8 *major, ErrorStatus *err)
{
    if(r->pos >= r->size)
    {
        ErrorStatus_Set(err, ErrorCode_Cbor_Truncated, "CBOR truncated at byte %llu", (unsigned long long)r->pos);
        return false;
    }
    *major = (U8)(r->data[r->pos] >> 5);
    return true;
}

function B8
CborReader_ReadHead(CborReader *r, CborHead *out, ErrorStatus *err)
{
    if(r->pos >= r->size)
    {
        ErrorStatus_Set(err, ErrorCode_Cbor_Truncated, "CBOR truncated at byte %llu", (unsigned long long)r->pos);
        return false;
    }

    U64 start = (U64)r->pos;
    U8 head = r->data[r->pos++];
    U8 major = (U8)(head >> 5);
    U8 ai = (U8)(head & 0x1Fu);
    U64 arg = 0;
    U32 extra = 0;

    if(ai < 24)
    {
        arg = ai;
    }
    else if(ai == 24) extra = 1;
    else if(ai == 25) extra = 2;
    else if(ai == 26) extra = 4;
    else if(ai == 27) extra = 8;
    else if(ai < 31)
    {
        ErrorStatus_Set(err, ErrorCode_Cbor_Malformed, "CBOR reserved additional info %u at byte %llu", (unsigned)ai, (unsigned long long)start);
        return false;
    }
    else
    {
        ErrorStatus_Set(err, ErrorCode_Cbor_Unsupported, "CBOR indefinite-length item at byte %llu", (unsigned long long)start);
        return false;
    }

    if(extra)
    {
        if(r->size - r->pos < extra)
        {
            ErrorStatus_Set(err, ErrorCode_Cbor_Truncated, "CBOR truncated argument at byte %llu", (unsigned long long)start);
            return false;
        }
        for(U32 i = 0; i < extra; i += 1)
        {
            arg = (arg << 8) | r->data[r->pos + i];
        }
        r->pos += extra;
    }

    out->major = major;
    out->ai = ai;
    out->arg = arg;
    return true;
}

function B8
CborReader_ReadMap(CborReader *r, U32 *count, ErrorStatus *err)
{
    CborHead h = {};
    if(!CborReader_ReadHead(r, &h, err)) return false;
    if(h.major != 5 || h.arg > U32_Max)
    {
        ErrorStatus_Set(err, ErrorCode_Cbor_Malformed, "CBOR expected map at byte %llu", (unsigned long long)r->pos);
        return false;
    }
    if(h.arg > (U64)(r->size - r->pos) / 2)
    {
        ErrorStatus_Set(err, ErrorCode_Cbor_Truncated, "CBOR map length exceeds payload at byte %llu", (unsigned long long)r->pos);
        return false;
    }
    if(r->depth >= r->max_depth)
    {
        ErrorStatus_Set(err, ErrorCode_Cbor_Depth, "CBOR nesting exceeds %u levels", (unsigned)r->max_depth);
        return false;
    }
    r->depth += 1;
    *count = (U32)h.arg;
    return true;
}

function B8
CborReader_ReadArray(CborReader *r, U32 *count, ErrorStatus *err)
{
    CborHead h = {};
    if(!CborReader_ReadHead(r, &h, err)) return false;
    if(h.major != 4 || h.arg > U32_Max)
    {
        ErrorStatus_Set(err, ErrorCode_Cbor_Malformed, "CBOR expected array at byte %llu", (unsigned long long)r->pos);
        return false;
    }
    if(h.arg > (U64)(r->size - r->pos))
    {
        ErrorStatus_Set(err, ErrorCode_Cbor_Truncated, "CBOR array length exceeds payload at byte %llu", (unsigned long long)r->pos);
        return false;
    }
    if(r->depth >= r->max_depth)
    {
        ErrorStatus_Set(err, ErrorCode_Cbor_Depth, "CBOR nesting exceeds %u levels", (unsigned)r->max_depth);
        return false;
    }
    r->depth += 1;
    *count = (U32)h.arg;
    return true;
}

function void
CborReader_LeaveContainer(CborReader *r)
{
    if(r->depth > 0) r->depth -= 1;
}

function B8
CborReader_ReadText(CborReader *r, String8 *out, ErrorStatus *err)
{
    *out = {};
    CborHead h = {};
    if(!CborReader_ReadHead(r, &h, err)) return false;
    if(h.major != 3)
    {
        ErrorStatus_Set(err, ErrorCode_Cbor_Malformed, "CBOR expected text at byte %llu", (unsigned long long)r->pos);
        return false;
    }
    if(h.arg > (U64)(r->size - r->pos))
    {
        ErrorStatus_Set(err, ErrorCode_Cbor_Truncated, "CBOR text length exceeds payload at byte %llu", (unsigned long long)r->pos);
        return false;
    }

    String8 text = {(U8 *)(r->data + r->pos), (USize)h.arg};
    USize bad_offset = 0;
    if(!String8_ValidateUTF8(text, &bad_offset))
    {
        ErrorStatus_Set(err, ErrorCode_Cbor_Malformed, "CBOR text is not valid UTF-8 (offset %llu)", (unsigned long long)bad_offset);
        return false;
    }
    r->pos += (USize)h.arg;
    *out = text;
    return true;
}

function B8
CborReader_ReadBytes(CborReader *r, const U8 **bytes, USize *len, ErrorStatus *err)
{
    *bytes = null;
    *len = 0;
    CborHead h = {};
    if(!CborReader_ReadHead(r, &h, err)) return false;
    if(h.major != 2)
    {
        ErrorStatus_Set(err, ErrorCode_Cbor_Malformed, "CBOR expected byte string at byte %llu", (unsigned long long)r->pos);
        return false;
    }
    if(h.arg > (U64)(r->size - r->pos))
    {
        ErrorStatus_Set(err, ErrorCode_Cbor_Truncated, "CBOR byte string length exceeds payload at byte %llu", (unsigned long long)r->pos);
        return false;
    }
    *bytes = r->data + r->pos;
    *len = (USize)h.arg;
    r->pos += (USize)h.arg;
    return true;
}

function B8
CborReader_ReadU64(CborReader *r, U64 *out, ErrorStatus *err)
{
    CborHead h = {};
    if(!CborReader_ReadHead(r, &h, err)) return false;
    if(h.major != 0)
    {
        ErrorStatus_Set(err, ErrorCode_Cbor_Malformed, "CBOR expected unsigned integer at byte %llu", (unsigned long long)r->pos);
        return false;
    }
    *out = h.arg;
    return true;
}

function B8
CborReader_ReadI64(CborReader *r, S64 *out, ErrorStatus *err)
{
    CborHead h = {};
    if(!CborReader_ReadHead(r, &h, err)) return false;
    if(h.major == 0)
    {
        if(h.arg > (U64)S64_Max)
        {
            ErrorStatus_Set(err, ErrorCode_Cbor_Malformed, "CBOR integer out of signed 64-bit range");
            return false;
        }
        *out = (S64)h.arg;
        return true;
    }
    if(h.major == 1)
    {
        if(h.arg > (U64)S64_Max)
        {
            ErrorStatus_Set(err, ErrorCode_Cbor_Malformed, "CBOR negative integer out of signed 64-bit range");
            return false;
        }
        *out = -1 - (S64)h.arg;
        return true;
    }
    ErrorStatus_Set(err, ErrorCode_Cbor_Malformed, "CBOR expected integer at byte %llu", (unsigned long long)r->pos);
    return false;
}

function F32
Cbor_BitsToF32(U32 bits)
{
    F32 value = 0.0f;
    Platform_MemCopy(&value, &bits, sizeof(value));
    return value;
}

function F64
Cbor_BitsToF64(U64 bits)
{
    F64 value = 0.0;
    Platform_MemCopy(&value, &bits, sizeof(value));
    return value;
}

function B8
CborReader_ReadF64(CborReader *r, F64 *out, ErrorStatus *err)
{
    CborHead h = {};
    if(!CborReader_ReadHead(r, &h, err)) return false;
    if(h.major == 7 && h.ai == 26)
    {
        *out = (F64)Cbor_BitsToF32((U32)h.arg);
        return true;
    }
    if(h.major == 7 && h.ai == 27)
    {
        *out = Cbor_BitsToF64(h.arg);
        return true;
    }
    ErrorStatus_Set(err, ErrorCode_Cbor_Malformed, "CBOR expected float at byte %llu", (unsigned long long)r->pos);
    return false;
}

function B8
CborReader_ReadF32(CborReader *r, F32 *out, ErrorStatus *err)
{
    F64 value = 0.0;
    if(!CborReader_ReadF64(r, &value, err)) return false;
    *out = (F32)value;
    return true;
}

function B8
CborReader_ReadBool(CborReader *r, B8 *out, ErrorStatus *err)
{
    CborHead h = {};
    if(!CborReader_ReadHead(r, &h, err)) return false;
    if(h.major == 7 && (h.ai == 20 || h.ai == 21))
    {
        *out = (h.ai == 21);
        return true;
    }
    ErrorStatus_Set(err, ErrorCode_Cbor_Malformed, "CBOR expected bool at byte %llu", (unsigned long long)r->pos);
    return false;
}

function B8
CborReader_ReadNull(CborReader *r, ErrorStatus *err)
{
    CborHead h = {};
    if(!CborReader_ReadHead(r, &h, err)) return false;
    if(h.major == 7 && h.ai == 22)
    {
        return true;
    }
    ErrorStatus_Set(err, ErrorCode_Cbor_Malformed, "CBOR expected null at byte %llu", (unsigned long long)r->pos);
    return false;
}

function B8
CborReader_Skip(CborReader *r, ErrorStatus *err);

function B8
CborReader_SkipContainerItems(CborReader *r, U64 items, ErrorStatus *err)
{
    for(U64 i = 0; i < items; i += 1)
    {
        if(!CborReader_Skip(r, err)) return false;
    }
    return true;
}

function B8
CborReader_Skip(CborReader *r, ErrorStatus *err)
{
    CborHead h = {};
    if(!CborReader_ReadHead(r, &h, err)) return false;

    if(h.major == 2 || h.major == 3)
    {
        if(h.arg > (U64)(r->size - r->pos))
        {
            ErrorStatus_Set(err, ErrorCode_Cbor_Truncated, "CBOR string length exceeds payload at byte %llu", (unsigned long long)r->pos);
            return false;
        }
        r->pos += (USize)h.arg;
        return true;
    }
    if(h.major == 4 || h.major == 5)
    {
        if(r->depth >= r->max_depth)
        {
            ErrorStatus_Set(err, ErrorCode_Cbor_Depth, "CBOR nesting exceeds %u levels", (unsigned)r->max_depth);
            return false;
        }
        r->depth += 1;
        B8 ok = true;
        if(h.major == 4)
        {
            ok = CborReader_SkipContainerItems(r, h.arg, err);
        }
        else
        {
            for(U64 i = 0; i < h.arg && ok; i += 1)
            {
                ok = CborReader_Skip(r, err) && CborReader_Skip(r, err);
            }
        }
        CborReader_LeaveContainer(r);
        return ok;
    }
    if(h.major == 6)
    {
        return CborReader_Skip(r, err);
    }
    return true;
}
