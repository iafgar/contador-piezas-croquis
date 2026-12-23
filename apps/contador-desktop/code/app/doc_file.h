#pragma once

// Self-contained .cbor document container (PLAN.md §5):
//   header "PZCB" + version u16 + flags u16
//   record* : kind u8, reserved u8[3], size u32, crc32 u32, payload[size]
// The first record is a base snapshot (kind 0); later records are patches
// (kind 1) carrying the full project and the assets added since the last
// base/patch. Payloads are definite-length CBOR maps.

#include "../big-dog-fw/base.h"
#include "cbor.h"
#include "model.h"

#define DOCFILE_MAGIC_0 'P'
#define DOCFILE_MAGIC_1 'Z'
#define DOCFILE_MAGIC_2 'C'
#define DOCFILE_MAGIC_3 'B'
#define DOCFILE_VERSION 1
#define DOCFILE_HEADER_SIZE 8
#define DOCFILE_RECORD_HEADER_SIZE 12
#define DOCFILE_MAX_POLYGON_POINTS 65536
#define DOCFILE_COMPACT_PATCH_RATIO 0.40
#define DOCFILE_COMPACT_PATCH_COUNT_MAX 100

global_var const ErrorCode ErrorCode_File_Format = ErrorCode_Make(ErrorFacility_App, 10);
global_var const ErrorCode ErrorCode_File_Corrupt = ErrorCode_Make(ErrorFacility_App, 11);
global_var const ErrorCode ErrorCode_File_Modified = ErrorCode_Make(ErrorFacility_App, 12);
global_var const ErrorCode ErrorCode_File_Unsupported = ErrorCode_Make(ErrorFacility_App, 13);
global_var const ErrorCode ErrorCode_File_TooLarge = ErrorCode_Make(ErrorFacility_App, 14);
global_var const ErrorCode ErrorCode_File_Sequence = ErrorCode_Make(ErrorFacility_App, 15);

typedef struct DocFile
{
    String8 path; // cloned in the model arena
    PlatformFileHandle handle;
    B8 has_handle;
    U64 base_size;      // bytes occupied by the base record (header + record header + payload)
    U64 file_size;      // last valid byte offset (end of the last valid record)
    U64 patches_bytes;  // sum of patch record sizes (header + payload)
    U32 patch_count;
    U64 last_seq;
    U32 assets_in_file;
    U64 mtime;          // reference mtime from the platform
    B8 discarded_tail;
    String8 warning;
} DocFile;

//
// Little-endian helpers
//

function U16
DocFile_ReadU16LE(const U8 *p)
{
    return (U16)((U16)p[0] | ((U16)p[1] << 8));
}

function U32
DocFile_ReadU32LE(const U8 *p)
{
    return (U32)p[0] | ((U32)p[1] << 8) | ((U32)p[2] << 16) | ((U32)p[3] << 24);
}

function void
DocFile_WriteU16LE(U8 *p, U16 v)
{
    p[0] = (U8)v;
    p[1] = (U8)(v >> 8);
}

function void
DocFile_WriteU32LE(U8 *p, U32 v)
{
    p[0] = (U8)v;
    p[1] = (U8)(v >> 8);
    p[2] = (U8)(v >> 16);
    p[3] = (U8)(v >> 24);
}

function void
DocFile_WriteRecordHeader(U8 *p, U8 kind, U32 size, U32 crc)
{
    p[0] = kind;
    p[1] = 0;
    p[2] = 0;
    p[3] = 0;
    DocFile_WriteU32LE(p + 4, size);
    DocFile_WriteU32LE(p + 8, crc);
}

function B8
DocFile_BytesEqual(const U8 *a, const char *literal, USize len)
{
    for(USize i = 0; i < len; i += 1)
    {
        if(a[i] != (U8)literal[i]) return false;
    }
    return true;
}

//
// CBOR writers (fixed key order)
//

function void
DocFile_WriteRect(CborWriter *w, RectPx r)
{
    CborWriter_Map(w, 4);
    CborWriter_Text(w, S("x"));
    CborWriter_I64(w, (S64)r.x);
    CborWriter_Text(w, S("y"));
    CborWriter_I64(w, (S64)r.y);
    CborWriter_Text(w, S("w"));
    CborWriter_I64(w, (S64)r.w);
    CborWriter_Text(w, S("h"));
    CborWriter_I64(w, (S64)r.h);
}

function void
DocFile_WriteAsset(CborWriter *w, const Asset *asset)
{
    CborWriter_Map(w, 5);
    CborWriter_Text(w, S("id"));
    CborWriter_U64(w, asset->id);
    CborWriter_Text(w, S("name"));
    CborWriter_Text(w, ModelStr512_View(&asset->nombre));
    CborWriter_Text(w, S("width"));
    CborWriter_U64(w, (U64)asset->width);
    CborWriter_Text(w, S("height"));
    CborWriter_U64(w, (U64)asset->height);
    CborWriter_Text(w, S("bytes"));
    CborWriter_Bytes(w, asset->bytes, asset->size);
}

function void
DocFile_WritePieza(CborWriter *w, const Pieza *p)
{
    CborWriter_Map(w, 8);
    CborWriter_Text(w, S("id"));
    CborWriter_U64(w, p->id);
    CborWriter_Text(w, S("polygon"));
    CborWriter_Array(w, p->polygon_count);
    for(U32 i = 0; i < p->polygon_count; i += 1)
    {
        // Polygon points are two-element float arrays: [x, y].
        CborWriter_Array(w, 2);
        CborWriter_F32(w, p->polygon[i].x);
        CborWriter_F32(w, p->polygon[i].y);
    }
    CborWriter_Text(w, S("clave"));
    CborWriter_Text(w, ModelStr256_View(&p->clave));
    CborWriter_Text(w, S("eje"));
    CborWriter_Text(w, ModelStr256_View(&p->eje));
    CborWriter_Text(w, S("area"));
    CborWriter_Text(w, ModelStr256_View(&p->area));
    CborWriter_Text(w, S("referencia"));
    CborWriter_Text(w, ModelStr256_View(&p->referencia));
    CborWriter_Text(w, S("numEstimacion"));
    CborWriter_Text(w, ModelStr256_View(&p->num_estimacion));
    CborWriter_Text(w, S("numGenerador"));
    CborWriter_Text(w, ModelStr256_View(&p->num_generador));
}

function void
DocFile_WriteCroquis(CborWriter *w, const Croquis *c)
{
    U32 keys = 5;
    if(c->planta_id != 0) keys += 1;
    if(c->has_cue) keys += 1;
    CborWriter_Map(w, keys);
    CborWriter_Text(w, S("id"));
    CborWriter_U64(w, c->id);
    CborWriter_Text(w, S("nombre"));
    CborWriter_Text(w, ModelStr512_View(&c->nombre));
    CborWriter_Text(w, S("assetId"));
    CborWriter_U64(w, c->asset_id);
    CborWriter_Text(w, S("crop"));
    DocFile_WriteRect(w, c->crop);
    if(c->planta_id != 0)
    {
        CborWriter_Text(w, S("plantaId"));
        CborWriter_U64(w, c->planta_id);
    }
    if(c->has_cue)
    {
        CborWriter_Text(w, S("cue"));
        DocFile_WriteRect(w, c->cue);
    }
    CborWriter_Text(w, S("piezas"));
    CborWriter_Array(w, c->pieza_count);
    for(U32 i = 0; i < c->pieza_count; i += 1)
    {
        DocFile_WritePieza(w, &c->piezas[i]);
    }
}

function void
DocFile_WriteBloque(CborWriter *w, const Bloque *b)
{
    CborWriter_Map(w, 3);
    CborWriter_Text(w, S("id"));
    CborWriter_U64(w, b->id);
    CborWriter_Text(w, S("nombre"));
    CborWriter_Text(w, ModelStr512_View(&b->nombre));
    CborWriter_Text(w, S("croquis"));
    CborWriter_Array(w, b->croquis_count);
    for(U32 i = 0; i < b->croquis_count; i += 1)
    {
        DocFile_WriteCroquis(w, &b->croquis[i]);
    }
}

function void
DocFile_WritePlanta(CborWriter *w, const Planta *p)
{
    CborWriter_Map(w, 3);
    CborWriter_Text(w, S("id"));
    CborWriter_U64(w, p->id);
    CborWriter_Text(w, S("nombre"));
    CborWriter_Text(w, ModelStr512_View(&p->nombre));
    CborWriter_Text(w, S("assetId"));
    CborWriter_U64(w, p->asset_id);
}

function void
DocFile_WriteEdificio(CborWriter *w, const Edificio *e)
{
    CborWriter_Map(w, 4);
    CborWriter_Text(w, S("id"));
    CborWriter_U64(w, e->id);
    CborWriter_Text(w, S("nombre"));
    CborWriter_Text(w, ModelStr512_View(&e->nombre));
    CborWriter_Text(w, S("plantas"));
    CborWriter_Array(w, e->planta_count);
    for(U32 i = 0; i < e->planta_count; i += 1)
    {
        DocFile_WritePlanta(w, &e->plantas[i]);
    }
    CborWriter_Text(w, S("bloques"));
    CborWriter_Array(w, e->bloque_count);
    for(U32 i = 0; i < e->bloque_count; i += 1)
    {
        DocFile_WriteBloque(w, &e->bloques[i]);
    }
}

function void
DocFile_WriteProjectMap(CborWriter *w, const Proyecto *project)
{
    CborWriter_Map(w, 1);
    CborWriter_Text(w, S("edificios"));
    CborWriter_Array(w, project->edificio_count);
    for(U32 i = 0; i < project->edificio_count; i += 1)
    {
        DocFile_WriteEdificio(w, &project->edificios[i]);
    }
}

function void
DocFile_WriteBasePayload(CborWriter *w, const DocModel *model)
{
    CborWriter_Map(w, 3);
    CborWriter_Text(w, S("format"));
    CborWriter_Text(w, S("piezas"));
    CborWriter_Text(w, S("project"));
    DocFile_WriteProjectMap(w, &model->proyecto);
    CborWriter_Text(w, S("assets"));
    CborWriter_Array(w, model->asset_count);
    for(U32 i = 0; i < model->asset_count; i += 1)
    {
        DocFile_WriteAsset(w, &model->assets[i]);
    }
}

function void
DocFile_WritePatchPayload(CborWriter *w, const DocModel *model, U32 assets_start, U64 seq)
{
    U32 new_asset_count = (assets_start <= model->asset_count) ? (model->asset_count - assets_start) : 0;
    CborWriter_Map(w, 3);
    CborWriter_Text(w, S("seq"));
    CborWriter_U64(w, seq);
    CborWriter_Text(w, S("project"));
    DocFile_WriteProjectMap(w, &model->proyecto);
    CborWriter_Text(w, S("assets_added"));
    CborWriter_Array(w, new_asset_count);
    for(U32 i = 0; i < new_asset_count; i += 1)
    {
        DocFile_WriteAsset(w, &model->assets[assets_start + i]);
    }
}

//
// CBOR decoders + validation
//

function B8
DocFile_DecodeText(CborReader *r, U32 cap, String8 *out, ErrorStatus *err)
{
    if(!CborReader_ReadText(r, out, err)) return false;
    if(out->len > (USize)cap - 1)
    {
        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Text field exceeds %u bytes", (unsigned)cap);
        return false;
    }
    return true;
}

function B8
DocFile_SetStr256(FixStr256 *dst, String8 text, ErrorStatus *err)
{
    B8 truncated = false;
    if(!ModelStr256_Set(dst, text, &truncated) || truncated)
    {
        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Invalid or oversized text field");
        return false;
    }
    return true;
}

function B8
DocFile_SetStr512(FixStr512 *dst, String8 text, ErrorStatus *err)
{
    B8 truncated = false;
    if(!ModelStr512_Set(dst, text, &truncated) || truncated)
    {
        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Invalid or oversized name field");
        return false;
    }
    return true;
}

function B8
DocFile_DecodeRect(CborReader *r, RectPx *out, ErrorStatus *err)
{
    *out = {};
    U32 count = 0;
    if(!CborReader_ReadMap(r, &count, err)) return false;
    B8 seen_x = false, seen_y = false, seen_w = false, seen_h = false;
    S64 x = 0, y = 0, w = 0, h = 0;
    for(U32 i = 0; i < count; i += 1)
    {
        String8 key = {};
        if(!CborReader_ReadText(r, &key, err)) return false;
        if(String8_Equal(key, S("x")) || String8_Equal(key, S("y")) ||
           String8_Equal(key, S("w")) || String8_Equal(key, S("h")))
        {
            B8 is_x = String8_Equal(key, S("x"));
            B8 is_y = String8_Equal(key, S("y"));
            B8 is_w = String8_Equal(key, S("w"));
            B8 *seen = is_x ? &seen_x : (is_y ? &seen_y : (is_w ? &seen_w : &seen_h));
            if(*seen)
            {
                ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate rect key");
                return false;
            }
            *seen = true;
            S64 v = 0;
            if(!CborReader_ReadI64(r, &v, err)) return false;
            if(v < (S64)S32_Min || v > (S64)S32_Max)
            {
                ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Rect value out of S32 range");
                return false;
            }
            if(is_x) x = v;
            else if(is_y) y = v;
            else if(is_w) w = v;
            else h = v;
        }
        else
        {
            if(!CborReader_Skip(r, err)) return false;
        }
    }
    CborReader_LeaveContainer(r);
    if(!seen_x || !seen_y || !seen_w || !seen_h)
    {
        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Rect is missing fields");
        return false;
    }
    out->x = (S32)x;
    out->y = (S32)y;
    out->w = (S32)w;
    out->h = (S32)h;
    return true;
}

function B8
DocFile_DecodeAsset(CborReader *r, Arena *arena, Asset *out, ErrorStatus *err)
{
    *out = {};
    U32 count = 0;
    if(!CborReader_ReadMap(r, &count, err)) return false;

    B8 seen_id = false, seen_name = false, seen_width = false, seen_height = false, seen_bytes = false;
    U64 id = 0;
    String8 name = {};
    U64 width = 0;
    U64 height = 0;
    const U8 *bytes = null;
    USize bytes_len = 0;

    for(U32 i = 0; i < count; i += 1)
    {
        String8 key = {};
        if(!CborReader_ReadText(r, &key, err)) return false;
        if(String8_Equal(key, S("id")))
        {
            if(seen_id) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate asset id key"); return false; }
            seen_id = true;
            if(!CborReader_ReadU64(r, &id, err)) return false;
        }
        else if(String8_Equal(key, S("name")))
        {
            if(seen_name) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate asset name key"); return false; }
            seen_name = true;
            if(!DocFile_DecodeText(r, DOC_TEXT_NAME_CAP, &name, err)) return false;
        }
        else if(String8_Equal(key, S("width")))
        {
            if(seen_width) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate asset width key"); return false; }
            seen_width = true;
            if(!CborReader_ReadU64(r, &width, err)) return false;
        }
        else if(String8_Equal(key, S("height")))
        {
            if(seen_height) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate asset height key"); return false; }
            seen_height = true;
            if(!CborReader_ReadU64(r, &height, err)) return false;
        }
        else if(String8_Equal(key, S("bytes")))
        {
            if(seen_bytes) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate asset bytes key"); return false; }
            seen_bytes = true;
            if(!CborReader_ReadBytes(r, &bytes, &bytes_len, err)) return false;
        }
        else
        {
            if(!CborReader_Skip(r, err)) return false;
        }
    }
    CborReader_LeaveContainer(r);

    if(!seen_id || !seen_name || !seen_width || !seen_height || !seen_bytes)
    {
        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Asset is missing required fields");
        return false;
    }
    if(id == 0)
    {
        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Asset id must not be zero");
        return false;
    }
    if(width == 0 || width > U32_Max || height == 0 || height > U32_Max)
    {
        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Asset dimensions are invalid");
        return false;
    }
    if(bytes_len == 0)
    {
        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Asset has no image bytes");
        return false;
    }

    out->id = id;
    if(!DocFile_SetStr512(&out->nombre, name, err)) return false;
    out->bytes = (U8 *)Arena_PushCopy(arena, (void *)bytes, bytes_len, 8);
    out->size = bytes_len;
    out->width = (U32)width;
    out->height = (U32)height;
    return true;
}

function B8
DocFile_AssetIdExists(const Asset *assets, U32 count, U64 id)
{
    for(U32 i = 0; i < count; i += 1)
    {
        if(assets[i].id == id) return true;
    }
    return false;
}

function void
DocFile_ModelAppendAssetMove(DocModel *model, const Asset *asset)
{
    model->assets = (Asset *)Model_ArrayGrow(model->arena, model->assets, model->asset_count, &model->asset_cap, model->asset_count + 1, sizeof(Asset));
    model->assets[model->asset_count++] = *asset;
    Model_NoteId(model, asset->id);
}

function B8
DocFile_DecodeAssetArray(CborReader *r, Arena *arena, DocModel *target, const DocModel *already, ErrorStatus *err)
{
    U32 count = 0;
    if(!CborReader_ReadArray(r, &count, err)) return false;
    for(U32 i = 0; i < count; i += 1)
    {
        Asset asset = {};
        if(!DocFile_DecodeAsset(r, arena, &asset, err)) return false;
        if(DocFile_AssetIdExists(target->assets, target->asset_count, asset.id) ||
           (already && DocFile_AssetIdExists(already->assets, already->asset_count, asset.id)))
        {
            ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate asset id %llu", (unsigned long long)asset.id);
            return false;
        }
        DocFile_ModelAppendAssetMove(target, &asset);
    }
    CborReader_LeaveContainer(r);
    return true;
}

function B8
DocFile_DecodePolygon(CborReader *r, Arena *arena, Vec2F32 **out_polygon, U32 *out_count, ErrorStatus *err)
{
    *out_polygon = null;
    *out_count = 0;
    U32 count = 0;
    if(!CborReader_ReadArray(r, &count, err)) return false;
    if(count < 3 || count > DOCFILE_MAX_POLYGON_POINTS)
    {
        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Polygon point count %u is invalid", (unsigned)count);
        return false;
    }
    Vec2F32 *poly = PushArray(arena, Vec2F32, count);
    for(U32 i = 0; i < count; i += 1)
    {
        U8 major = 0;
        if(!CborReader_PeekMajor(r, &major, err)) return false;
        Vec2F32 pt = {};
        if(major == 4)
        {
            U32 coord_count = 0;
            if(!CborReader_ReadArray(r, &coord_count, err)) return false;
            if(coord_count != 2)
            {
                ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Polygon point array must have 2 coordinates");
                return false;
            }
            if(!CborReader_ReadF32(r, &pt.x, err) || !CborReader_ReadF32(r, &pt.y, err)) return false;
            CborReader_LeaveContainer(r);
        }
        else if(major == 5)
        {
            U32 map_count = 0;
            if(!CborReader_ReadMap(r, &map_count, err)) return false;
            B8 seen_x = false, seen_y = false;
            for(U32 k = 0; k < map_count; k += 1)
            {
                String8 key = {};
                if(!CborReader_ReadText(r, &key, err)) return false;
                if(String8_Equal(key, S("x")) || String8_Equal(key, S("y")))
                {
                    B8 is_x = String8_Equal(key, S("x"));
                    B8 *seen = is_x ? &seen_x : &seen_y;
                    if(*seen)
                    {
                        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate polygon point key");
                        return false;
                    }
                    *seen = true;
                    if(!CborReader_ReadF32(r, is_x ? &pt.x : &pt.y, err)) return false;
                }
                else
                {
                    if(!CborReader_Skip(r, err)) return false;
                }
            }
            CborReader_LeaveContainer(r);
            if(!seen_x || !seen_y)
            {
                ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Polygon point is missing coordinates");
                return false;
            }
        }
        else
        {
            ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Polygon point must be an array or map");
            return false;
        }
        poly[i] = pt;
    }
    CborReader_LeaveContainer(r);

    if(!Pieza_PolygonIsValid(poly, count))
    {
        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Polygon is degenerate or has non-finite coordinates");
        return false;
    }
    *out_polygon = poly;
    *out_count = count;
    return true;
}

function B8
DocFile_DecodePieza(CborReader *r, Arena *arena, Pieza *out, ErrorStatus *err)
{
    *out = {};
    U32 count = 0;
    if(!CborReader_ReadMap(r, &count, err)) return false;

    B8 seen_id = false, seen_poly = false;
    B8 seen_clave = false, seen_eje = false, seen_area = false, seen_ref = false;
    B8 seen_est = false, seen_gen = false;
    U64 id = 0;
    Vec2F32 *poly = null;
    U32 poly_count = 0;
    String8 clave = {}, eje = {}, area = {}, referencia = {}, est = {}, gen = {};

    for(U32 i = 0; i < count; i += 1)
    {
        String8 key = {};
        if(!CborReader_ReadText(r, &key, err)) return false;
        if(String8_Equal(key, S("id")))
        {
            if(seen_id) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate pieza id key"); return false; }
            seen_id = true;
            if(!CborReader_ReadU64(r, &id, err)) return false;
        }
        else if(String8_Equal(key, S("polygon")))
        {
            if(seen_poly) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate pieza polygon key"); return false; }
            seen_poly = true;
            if(!DocFile_DecodePolygon(r, arena, &poly, &poly_count, err)) return false;
        }
        else if(String8_Equal(key, S("clave")) || String8_Equal(key, S("eje")) ||
                String8_Equal(key, S("area")) || String8_Equal(key, S("referencia")) ||
                String8_Equal(key, S("numEstimacion")) || String8_Equal(key, S("numGenerador")))
        {
            String8 *dst = null;
            B8 *seen = null;
            if(String8_Equal(key, S("clave"))) { dst = &clave; seen = &seen_clave; }
            else if(String8_Equal(key, S("eje"))) { dst = &eje; seen = &seen_eje; }
            else if(String8_Equal(key, S("area"))) { dst = &area; seen = &seen_area; }
            else if(String8_Equal(key, S("referencia"))) { dst = &referencia; seen = &seen_ref; }
            else if(String8_Equal(key, S("numEstimacion"))) { dst = &est; seen = &seen_est; }
            else { dst = &gen; seen = &seen_gen; }
            if(*seen) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate pieza text key"); return false; }
            *seen = true;
            if(!DocFile_DecodeText(r, DOC_TEXT_FIELD_CAP, dst, err)) return false;
        }
        else
        {
            if(!CborReader_Skip(r, err)) return false;
        }
    }
    CborReader_LeaveContainer(r);

    if(!seen_id || !seen_poly || id == 0)
    {
        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Pieza is missing id or polygon");
        return false;
    }

    out->id = id;
    out->polygon = poly;
    out->polygon_count = poly_count;
    if(!DocFile_SetStr256(&out->clave, clave, err)) return false;
    if(!DocFile_SetStr256(&out->eje, eje, err)) return false;
    if(!DocFile_SetStr256(&out->area, area, err)) return false;
    if(!DocFile_SetStr256(&out->referencia, referencia, err)) return false;
    if(!DocFile_SetStr256(&out->num_estimacion, est, err)) return false;
    if(!DocFile_SetStr256(&out->num_generador, gen, err)) return false;
    return true;
}

function Croquis *
DocFile_BloqueAddCroquisSlot(Bloque *b, Arena *arena)
{
    b->croquis = (Croquis *)Model_ArrayGrow(arena, b->croquis, b->croquis_count, &b->croquis_cap, b->croquis_count + 1, sizeof(Croquis));
    Croquis *c = &b->croquis[b->croquis_count++];
    *c = {};
    return c;
}

function B8
DocFile_DecodeCroquis(CborReader *r, Arena *arena, Croquis *out, ErrorStatus *err)
{
    *out = {};
    U32 count = 0;
    if(!CborReader_ReadMap(r, &count, err)) return false;

    B8 seen_id = false, seen_nombre = false, seen_asset = false, seen_crop = false;
    B8 seen_planta = false, seen_cue = false, seen_piezas = false;
    U64 id = 0, asset_id = 0, planta_id = 0;
    String8 nombre = {};
    RectPx crop = {};
    RectPx cue = {};
    B8 has_cue = false;

    for(U32 i = 0; i < count; i += 1)
    {
        String8 key = {};
        if(!CborReader_ReadText(r, &key, err)) return false;
        if(String8_Equal(key, S("id")))
        {
            if(seen_id) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate croquis id key"); return false; }
            seen_id = true;
            if(!CborReader_ReadU64(r, &id, err)) return false;
        }
        else if(String8_Equal(key, S("nombre")))
        {
            if(seen_nombre) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate croquis name key"); return false; }
            seen_nombre = true;
            if(!DocFile_DecodeText(r, DOC_TEXT_NAME_CAP, &nombre, err)) return false;
        }
        else if(String8_Equal(key, S("assetId")))
        {
            if(seen_asset) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate croquis assetId key"); return false; }
            seen_asset = true;
            if(!CborReader_ReadU64(r, &asset_id, err)) return false;
        }
        else if(String8_Equal(key, S("crop")))
        {
            if(seen_crop) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate croquis crop key"); return false; }
            seen_crop = true;
            if(!DocFile_DecodeRect(r, &crop, err)) return false;
        }
        else if(String8_Equal(key, S("plantaId")))
        {
            if(seen_planta) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate croquis plantaId key"); return false; }
            seen_planta = true;
            if(!CborReader_ReadU64(r, &planta_id, err)) return false;
        }
        else if(String8_Equal(key, S("cue")))
        {
            if(seen_cue) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate croquis cue key"); return false; }
            seen_cue = true;
            has_cue = true;
            if(!DocFile_DecodeRect(r, &cue, err)) return false;
        }
        else if(String8_Equal(key, S("piezas")))
        {
            if(seen_piezas) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate croquis piezas key"); return false; }
            seen_piezas = true;
            U32 pcount = 0;
            if(!CborReader_ReadArray(r, &pcount, err)) return false;
            for(U32 pi = 0; pi < pcount; pi += 1)
            {
                Pieza p = {};
                if(!DocFile_DecodePieza(r, arena, &p, err)) return false;
                out->piezas = (Pieza *)Model_ArrayGrow(arena, out->piezas, out->pieza_count, &out->pieza_cap, out->pieza_count + 1, sizeof(Pieza));
                out->piezas[out->pieza_count++] = p;
            }
            CborReader_LeaveContainer(r);
        }
        else
        {
            if(!CborReader_Skip(r, err)) return false;
        }
    }
    CborReader_LeaveContainer(r);

    if(!seen_id || !seen_nombre || !seen_crop || id == 0)
    {
        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Croquis is missing required fields");
        return false;
    }

    out->id = id;
    if(!DocFile_SetStr512(&out->nombre, nombre, err)) return false;
    out->asset_id = asset_id;
    out->crop = crop;
    out->planta_id = planta_id;
    out->cue = cue;
    out->has_cue = has_cue;
    return true;
}

function B8
DocFile_DecodeBloque(CborReader *r, Arena *arena, Bloque *out, ErrorStatus *err)
{
    *out = {};
    U32 count = 0;
    if(!CborReader_ReadMap(r, &count, err)) return false;
    B8 seen_id = false, seen_nombre = false, seen_croquis = false;
    U64 id = 0;
    String8 nombre = {};
    for(U32 i = 0; i < count; i += 1)
    {
        String8 key = {};
        if(!CborReader_ReadText(r, &key, err)) return false;
        if(String8_Equal(key, S("id")))
        {
            if(seen_id) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate bloque id key"); return false; }
            seen_id = true;
            if(!CborReader_ReadU64(r, &id, err)) return false;
        }
        else if(String8_Equal(key, S("nombre")))
        {
            if(seen_nombre) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate bloque name key"); return false; }
            seen_nombre = true;
            if(!DocFile_DecodeText(r, DOC_TEXT_NAME_CAP, &nombre, err)) return false;
        }
        else if(String8_Equal(key, S("croquis")))
        {
            if(seen_croquis) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate bloque croquis key"); return false; }
            seen_croquis = true;
            U32 ccount = 0;
            if(!CborReader_ReadArray(r, &ccount, err)) return false;
            for(U32 ci = 0; ci < ccount; ci += 1)
            {
                Croquis c = {};
                if(!DocFile_DecodeCroquis(r, arena, &c, err)) return false;
                Croquis *slot = DocFile_BloqueAddCroquisSlot(out, arena);
                *slot = c;
            }
            CborReader_LeaveContainer(r);
        }
        else
        {
            if(!CborReader_Skip(r, err)) return false;
        }
    }
    CborReader_LeaveContainer(r);

    if(!seen_id || !seen_nombre || id == 0)
    {
        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Bloque is missing id or nombre");
        return false;
    }
    out->id = id;
    if(!DocFile_SetStr512(&out->nombre, nombre, err)) return false;
    return true;
}

function Planta *
DocFile_EdificioAddPlantaSlot(Edificio *e, Arena *arena)
{
    e->plantas = (Planta *)Model_ArrayGrow(arena, e->plantas, e->planta_count, &e->planta_cap, e->planta_count + 1, sizeof(Planta));
    Planta *p = &e->plantas[e->planta_count++];
    *p = {};
    return p;
}

function Bloque *
DocFile_EdificioAddBloqueSlot(Edificio *e, Arena *arena)
{
    e->bloques = (Bloque *)Model_ArrayGrow(arena, e->bloques, e->bloque_count, &e->bloque_cap, e->bloque_count + 1, sizeof(Bloque));
    Bloque *b = &e->bloques[e->bloque_count++];
    *b = {};
    return b;
}

function B8
DocFile_DecodePlanta(CborReader *r, Planta *out, ErrorStatus *err)
{
    *out = {};
    U32 count = 0;
    if(!CborReader_ReadMap(r, &count, err)) return false;
    B8 seen_id = false, seen_nombre = false, seen_asset = false;
    U64 id = 0, asset_id = 0;
    String8 nombre = {};
    for(U32 i = 0; i < count; i += 1)
    {
        String8 key = {};
        if(!CborReader_ReadText(r, &key, err)) return false;
        if(String8_Equal(key, S("id")))
        {
            if(seen_id) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate planta id key"); return false; }
            seen_id = true;
            if(!CborReader_ReadU64(r, &id, err)) return false;
        }
        else if(String8_Equal(key, S("nombre")))
        {
            if(seen_nombre) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate planta name key"); return false; }
            seen_nombre = true;
            if(!DocFile_DecodeText(r, DOC_TEXT_NAME_CAP, &nombre, err)) return false;
        }
        else if(String8_Equal(key, S("assetId")))
        {
            if(seen_asset) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate planta assetId key"); return false; }
            seen_asset = true;
            if(!CborReader_ReadU64(r, &asset_id, err)) return false;
        }
        else
        {
            if(!CborReader_Skip(r, err)) return false;
        }
    }
    CborReader_LeaveContainer(r);
    if(!seen_id || !seen_nombre || id == 0)
    {
        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Planta is missing id or nombre");
        return false;
    }
    out->id = id;
    if(!DocFile_SetStr512(&out->nombre, nombre, err)) return false;
    out->asset_id = asset_id;
    return true;
}

function B8
DocFile_DecodeEdificio(CborReader *r, Arena *arena, Edificio *out, ErrorStatus *err)
{
    *out = {};
    U32 count = 0;
    if(!CborReader_ReadMap(r, &count, err)) return false;
    B8 seen_id = false, seen_nombre = false, seen_plantas = false, seen_bloques = false;
    U64 id = 0;
    String8 nombre = {};

    for(U32 i = 0; i < count; i += 1)
    {
        String8 key = {};
        if(!CborReader_ReadText(r, &key, err)) return false;
        if(String8_Equal(key, S("id")))
        {
            if(seen_id) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate edificio id key"); return false; }
            seen_id = true;
            if(!CborReader_ReadU64(r, &id, err)) return false;
        }
        else if(String8_Equal(key, S("nombre")))
        {
            if(seen_nombre) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate edificio name key"); return false; }
            seen_nombre = true;
            if(!DocFile_DecodeText(r, DOC_TEXT_NAME_CAP, &nombre, err)) return false;
        }
        else if(String8_Equal(key, S("plantas")))
        {
            if(seen_plantas) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate edificio plantas key"); return false; }
            seen_plantas = true;
            U32 pcount = 0;
            if(!CborReader_ReadArray(r, &pcount, err)) return false;
            for(U32 pi = 0; pi < pcount; pi += 1)
            {
                Planta p = {};
                if(!DocFile_DecodePlanta(r, &p, err)) return false;
                Planta *slot = DocFile_EdificioAddPlantaSlot(out, arena);
                *slot = p;
            }
            CborReader_LeaveContainer(r);
        }
        else if(String8_Equal(key, S("bloques")))
        {
            if(seen_bloques) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate edificio bloques key"); return false; }
            seen_bloques = true;
            U32 bcount = 0;
            if(!CborReader_ReadArray(r, &bcount, err)) return false;
            for(U32 bi = 0; bi < bcount; bi += 1)
            {
                Bloque b = {};
                if(!DocFile_DecodeBloque(r, arena, &b, err)) return false;
                Bloque *slot = DocFile_EdificioAddBloqueSlot(out, arena);
                *slot = b;
            }
            CborReader_LeaveContainer(r);
        }
        else
        {
            if(!CborReader_Skip(r, err)) return false;
        }
    }
    CborReader_LeaveContainer(r);

    if(!seen_id || !seen_nombre || id == 0)
    {
        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Edificio is missing id or nombre");
        return false;
    }
    out->id = id;
    if(!DocFile_SetStr512(&out->nombre, nombre, err)) return false;
    return true;
}

function B8
DocFile_DecodeProyecto(CborReader *r, Arena *arena, Proyecto *out, ErrorStatus *err)
{
    *out = {};
    U32 count = 0;
    if(!CborReader_ReadMap(r, &count, err)) return false;
    B8 seen_edificios = false;
    for(U32 i = 0; i < count; i += 1)
    {
        String8 key = {};
        if(!CborReader_ReadText(r, &key, err)) return false;
        if(String8_Equal(key, S("edificios")))
        {
            if(seen_edificios) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate project edificios key"); return false; }
            seen_edificios = true;
            U32 ecount = 0;
            if(!CborReader_ReadArray(r, &ecount, err)) return false;
            for(U32 ei = 0; ei < ecount; ei += 1)
            {
                Edificio e = {};
                if(!DocFile_DecodeEdificio(r, arena, &e, err)) return false;
                out->edificios = (Edificio *)Model_ArrayGrow(arena, out->edificios, out->edificio_count, &out->edificio_cap, out->edificio_count + 1, sizeof(Edificio));
                out->edificios[out->edificio_count++] = e;
            }
            CborReader_LeaveContainer(r);
        }
        else
        {
            if(!CborReader_Skip(r, err)) return false;
        }
    }
    CborReader_LeaveContainer(r);
    if(!seen_edificios)
    {
        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Project is missing edificios");
        return false;
    }
    return true;
}

function void
DocFile_NoteProjectIds(DocModel *model, const Proyecto *project)
{
    for(U32 ei = 0; ei < project->edificio_count; ei += 1)
    {
        const Edificio *e = &project->edificios[ei];
        Model_NoteId(model, e->id);
        for(U32 pi = 0; pi < e->planta_count; pi += 1) Model_NoteId(model, e->plantas[pi].id);
        for(U32 bi = 0; bi < e->bloque_count; bi += 1)
        {
            const Bloque *b = &e->bloques[bi];
            Model_NoteId(model, b->id);
            for(U32 ci = 0; ci < b->croquis_count; ci += 1)
            {
                const Croquis *c = &b->croquis[ci];
                Model_NoteId(model, c->id);
                for(U32 i = 0; i < c->pieza_count; i += 1) Model_NoteId(model, c->piezas[i].id);
            }
        }
    }
}

function B8
DocFile_ProjectIdsUnique(Arena *arena, const Proyecto *project, ErrorStatus *err)
{
    USize total = 0;
    for(U32 ei = 0; ei < project->edificio_count; ei += 1)
    {
        const Edificio *e = &project->edificios[ei];
        total += 1 + (USize)e->planta_count;
        for(U32 bi = 0; bi < e->bloque_count; bi += 1)
        {
            const Bloque *b = &e->bloques[bi];
            total += 1;
            for(U32 ci = 0; ci < b->croquis_count; ci += 1)
            {
                total += 1 + (USize)b->croquis[ci].pieza_count;
            }
        }
    }
    if(total == 0) return true;

    U64 *ids = PushArray(arena, U64, total);
    USize at = 0;
    for(U32 ei = 0; ei < project->edificio_count; ei += 1)
    {
        const Edificio *e = &project->edificios[ei];
        ids[at++] = e->id;
        for(U32 pi = 0; pi < e->planta_count; pi += 1) ids[at++] = e->plantas[pi].id;
        for(U32 bi = 0; bi < e->bloque_count; bi += 1)
        {
            const Bloque *b = &e->bloques[bi];
            ids[at++] = b->id;
            for(U32 ci = 0; ci < b->croquis_count; ci += 1)
            {
                const Croquis *c = &b->croquis[ci];
                ids[at++] = c->id;
                for(U32 i = 0; i < c->pieza_count; i += 1) ids[at++] = c->piezas[i].id;
            }
        }
    }
    for(USize i = 0; i < total; i += 1)
    {
        if(ids[i] == 0)
        {
            ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Entity id must not be zero");
            return false;
        }
        for(USize j = 0; j < i; j += 1)
        {
            if(ids[i] == ids[j])
            {
                ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate entity id %llu", (unsigned long long)ids[i]);
                return false;
            }
        }
    }
    return true;
}

function B8
DocFile_AssetExistsCombined(const Asset *a, U32 a_count, const Asset *b, U32 b_count, U64 id)
{
    if(DocFile_AssetIdExists(a, a_count, id)) return true;
    if(b && DocFile_AssetIdExists(b, b_count, id)) return true;
    return false;
}

function B8
DocFile_ValidateProject(Arena *arena, Proyecto *project, const Asset *assets_a, U32 a_count,
                        const Asset *assets_b, U32 b_count, ErrorStatus *err)
{
    if(!DocFile_ProjectIdsUnique(arena, project, err)) return false;
    for(U32 ei = 0; ei < project->edificio_count; ei += 1)
    {
        Edificio *e = &project->edificios[ei];
        for(U32 pi = 0; pi < e->planta_count; pi += 1)
        {
            Planta *pl = &e->plantas[pi];
            if(!DocFile_AssetExistsCombined(assets_a, a_count, assets_b, b_count, pl->asset_id))
            {
                ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Planta %llu references missing asset %llu",
                                (unsigned long long)pl->id, (unsigned long long)pl->asset_id);
                return false;
            }
        }
        for(U32 bi = 0; bi < e->bloque_count; bi += 1)
        {
            Bloque *b = &e->bloques[bi];
            for(U32 ci = 0; ci < b->croquis_count; ci += 1)
            {
                Croquis *c = &b->croquis[ci];
                if(!DocFile_AssetExistsCombined(assets_a, a_count, assets_b, b_count, c->asset_id))
                {
                    ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Croquis %llu references missing asset %llu",
                                    (unsigned long long)c->id, (unsigned long long)c->asset_id);
                    return false;
                }
                if(c->planta_id != 0)
                {
                    B8 found = false;
                    for(U32 pi = 0; pi < e->planta_count; pi += 1)
                    {
                        if(e->plantas[pi].id == c->planta_id)
                        {
                            found = true;
                            break;
                        }
                    }
                    if(!found) c->planta_id = 0;
                }
            }
        }
    }
    return true;
}

function B8
DocFile_DecodeBasePayload(const U8 *payload, USize size, DocModel *out, ErrorStatus *err)
{
    CborReader r = CborReader_Init(payload, size);
    U32 count = 0;
    if(!CborReader_ReadMap(&r, &count, err)) return false;

    B8 seen_format = false, seen_project = false, seen_assets = false;
    B8 format_ok = false;
    for(U32 i = 0; i < count; i += 1)
    {
        String8 key = {};
        if(!CborReader_ReadText(&r, &key, err)) return false;
        if(String8_Equal(key, S("format")))
        {
            if(seen_format) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate format key"); return false; }
            seen_format = true;
            String8 format = {};
            if(!CborReader_ReadText(&r, &format, err)) return false;
            format_ok = String8_Equal(format, S("piezas"));
            if(!format_ok)
            {
                ErrorStatus_Set(err, ErrorCode_File_Format, "Unsupported CBOR document format");
                return false;
            }
        }
        else if(String8_Equal(key, S("project")))
        {
            if(seen_project) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate project key"); return false; }
            seen_project = true;
            if(!DocFile_DecodeProyecto(&r, out->arena, &out->proyecto, err)) return false;
        }
        else if(String8_Equal(key, S("assets")))
        {
            if(seen_assets) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate assets key"); return false; }
            seen_assets = true;
            if(!DocFile_DecodeAssetArray(&r, out->arena, out, null, err)) return false;
        }
        else
        {
            if(!CborReader_Skip(&r, err)) return false;
        }
    }
    CborReader_LeaveContainer(&r);

    if(!seen_format || !seen_project || !seen_assets)
    {
        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Base snapshot is missing required fields");
        return false;
    }
    if(r.pos != r.size)
    {
        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Base snapshot has trailing CBOR bytes");
        return false;
    }
    if(!DocFile_ValidateProject(out->arena, &out->proyecto, out->assets, out->asset_count, null, 0, err))
    {
        return false;
    }
    return true;
}

function B8
DocFile_DecodePatchPayload(const U8 *payload, USize size, const DocModel *existing, U64 expected_seq,
                           Arena *arena, Proyecto *out_project, DocModel *out_added, ErrorStatus *err)
{
    *out_project = {};
    Model_Init(out_added, arena);

    CborReader r = CborReader_Init(payload, size);
    U32 count = 0;
    if(!CborReader_ReadMap(&r, &count, err)) return false;
    B8 seen_seq = false, seen_project = false, seen_assets = false;
    U64 seq = 0;
    for(U32 i = 0; i < count; i += 1)
    {
        String8 key = {};
        if(!CborReader_ReadText(&r, &key, err)) return false;
        if(String8_Equal(key, S("seq")))
        {
            if(seen_seq) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate patch seq key"); return false; }
            seen_seq = true;
            if(!CborReader_ReadU64(&r, &seq, err)) return false;
        }
        else if(String8_Equal(key, S("project")))
        {
            if(seen_project) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate patch project key"); return false; }
            seen_project = true;
            if(!DocFile_DecodeProyecto(&r, arena, out_project, err)) return false;
        }
        else if(String8_Equal(key, S("assets_added")))
        {
            if(seen_assets) { ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Duplicate patch assets_added key"); return false; }
            seen_assets = true;
            if(!DocFile_DecodeAssetArray(&r, arena, out_added, existing, err)) return false;
        }
        else
        {
            if(!CborReader_Skip(&r, err)) return false;
        }
    }
    CborReader_LeaveContainer(&r);

    if(!seen_seq || !seen_project)
    {
        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Patch is missing seq or project");
        return false;
    }
    if(r.pos != r.size)
    {
        ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Patch has trailing CBOR bytes");
        return false;
    }
    if(seq != expected_seq)
    {
        ErrorStatus_Set(err, ErrorCode_File_Sequence, "Patch seq %llu does not follow %llu",
                        (unsigned long long)seq, (unsigned long long)(expected_seq > 0 ? expected_seq - 1 : 0));
        return false;
    }
    if(!DocFile_ValidateProject(arena, out_project, existing->assets, existing->asset_count,
                                out_added->assets, out_added->asset_count, err))
    {
        return false;
    }
    return true;
}

//
// Building snapshot bytes
//

function USize
DocFile_EstimateArena(const DocModel *model)
{
    USize cap = Mebibyte(4);
    for(U32 i = 0; i < model->asset_count; i += 1)
    {
        USize sz = model->assets[i].size;
        if(sz > (Tebibyte(2) - cap) / 3) return Tebibyte(2);
        cap += sz * 3 + 2048;
    }
    return cap;
}

function B8
DocFile_BuildSnapshotBytes(Arena *arena, const DocModel *model, String8 *out_bytes, ErrorStatus *err)
{
    *out_bytes = {};
    CborWriter w = {};
    CborWriter_Begin(arena, &w);
    DocFile_WriteBasePayload(&w, model);
    String8 payload = CborWriter_End(&w);
    if(payload.len > U32_Max)
    {
        ErrorStatus_Set(err, ErrorCode_File_TooLarge, "Snapshot payload exceeds 4 GiB");
        return false;
    }

    USize total = (USize)DOCFILE_HEADER_SIZE + (USize)DOCFILE_RECORD_HEADER_SIZE + payload.len;
    U8 *file = PushArray(arena, U8, total);
    file[0] = DOCFILE_MAGIC_0;
    file[1] = DOCFILE_MAGIC_1;
    file[2] = DOCFILE_MAGIC_2;
    file[3] = DOCFILE_MAGIC_3;
    DocFile_WriteU16LE(file + 4, DOCFILE_VERSION);
    DocFile_WriteU16LE(file + 6, 0);
    U32 crc = Crc32_Compute(payload.data, payload.len);
    DocFile_WriteRecordHeader(file + DOCFILE_HEADER_SIZE, 0, (U32)payload.len, crc);
    if(payload.len) Platform_MemCopy(file + DOCFILE_HEADER_SIZE + DOCFILE_RECORD_HEADER_SIZE, payload.data, payload.len);

    out_bytes->data = file;
    out_bytes->len = total;
    return true;
}

function B8
DocFile_BuildPatchRecord(Arena *arena, const DocModel *model, U32 assets_start, U64 seq, String8 *out_record, ErrorStatus *err)
{
    *out_record = {};
    CborWriter w = {};
    CborWriter_Begin(arena, &w);
    DocFile_WritePatchPayload(&w, model, assets_start, seq);
    String8 payload = CborWriter_End(&w);
    if(payload.len > U32_Max)
    {
        ErrorStatus_Set(err, ErrorCode_File_TooLarge, "Patch payload exceeds 4 GiB");
        return false;
    }

    USize total = (USize)DOCFILE_RECORD_HEADER_SIZE + payload.len;
    U8 *record = PushArray(arena, U8, total);
    U32 crc = Crc32_Compute(payload.data, payload.len);
    DocFile_WriteRecordHeader(record, 1, (U32)payload.len, crc);
    if(payload.len) Platform_MemCopy(record + DOCFILE_RECORD_HEADER_SIZE, payload.data, payload.len);
    out_record->data = record;
    out_record->len = total;
    return true;
}

//
// Public API
//

function B8
DocFile_WriteSnapshot(String8 path, const DocModel *model, ErrorStatus *err)
{
    if(path.len == 0 || !model)
    {
        ErrorStatus_Set(err, ErrorCode_InvalidArgument, "DocFile_WriteSnapshot: invalid argument");
        return false;
    }
    Arena temp = Arena_Alloc(DocFile_EstimateArena(model), 8);
    String8 bytes = {};
    B8 ok = false;
    if(DocFile_BuildSnapshotBytes(&temp, model, &bytes, err))
    {
        ok = Platform_FileWriteAtomic(path, bytes.data, bytes.len, err);
    }
    Arena_Release(&temp);
    return ok;
}

function B8
DocFile_CheckNotModified(const DocFile *file, ErrorStatus *err)
{
    PlatformFileInfo info = {};
    if(!Platform_FileGetInfo(file->path, &info, err))
    {
        ErrorStatus_AddContext(err, "DocFile: checking '%s'", "file");
        return false;
    }
    if(!info.exists || info.size != file->file_size || info.mtime != file->mtime)
    {
        ErrorStatus_Set(err, ErrorCode_File_Modified,
                        "File '%.*s' changed outside the application",
                        (int)file->path.len, (char *)file->path.data);
        return false;
    }
    return true;
}

function B8
DocFile_EnsureHandle(DocFile *file, ErrorStatus *err)
{
    if(file->has_handle && file->handle.handle) return true;
    if(!Platform_FileOpenAppend(file->path, &file->handle, err)) return false;
    file->has_handle = true;
    return true;
}

function B8
DocFile_Open(String8 path, DocFile *file, DocModel *model, ErrorStatus *err)
{
    if(!file || !model || !model->arena || path.len == 0 || !path.data)
    {
        ErrorStatus_Set(err, ErrorCode_InvalidArgument, "DocFile_Open: invalid argument");
        return false;
    }
    *file = {};

    String8 path_copy = String8_Clone(model->arena, path);

    PlatformFileInfo info = {};
    if(!Platform_FileGetInfo(path, &info, err)) return false;
    if(!info.exists)
    {
        ErrorStatus_Set(err, ErrorCode_Platform_FileNotFound, "Could not open file '%.*s'",
                        (int)path.len, (char *)path.data);
        return false;
    }

    USize temp_cap = (USize)info.size + Kibibyte(64);
    if(temp_cap < Mebibyte(1)) temp_cap = Mebibyte(1);
    Arena temp = Arena_Alloc(temp_cap, 8);
    File raw = {};
    PlatformFileHandle handle = {};

    B8 ok = false;
    DocModel parsed = {};
    parsed.arena = model->arena;
    parsed.next_id = 1;
    U64 base_end = 0;
    U64 offset = 0;
    U64 last_seq = 0;
    U32 patch_count = 0;
    U64 patches_bytes = 0;
    B8 discarded = false;
    PlatformFileInfo final_info = {};
    DocFile result = {};

    if(!Platform_FileLoad(&temp, path, &raw, err)) goto cleanup;

    if(raw.size < DOCFILE_HEADER_SIZE + DOCFILE_RECORD_HEADER_SIZE ||
       !DocFile_BytesEqual(raw.content, "PZCB", 4))
    {
        ErrorStatus_Set(err, ErrorCode_File_Format, "File '%.*s' is not a PZCB document",
                        (int)path.len, (char *)path.data);
        goto cleanup;
    }
    {
        U16 version = DocFile_ReadU16LE(raw.content + 4);
        U16 flags = DocFile_ReadU16LE(raw.content + 6);
        if(version != DOCFILE_VERSION || flags != 0)
        {
            ErrorStatus_Set(err, ErrorCode_File_Unsupported,
                            "Unsupported PZCB version %u (flags %u)", (unsigned)version, (unsigned)flags);
            goto cleanup;
        }
    }

    // Base record.
    {
        const U8 *rec = raw.content + DOCFILE_HEADER_SIZE;
        U8 kind = rec[0];
        U32 size = DocFile_ReadU32LE(rec + 4);
        U32 crc = DocFile_ReadU32LE(rec + 8);
        if(kind != 0 || rec[1] != 0 || rec[2] != 0 || rec[3] != 0)
        {
            ErrorStatus_Set(err, ErrorCode_File_Corrupt, "First record is not a valid base snapshot");
            goto cleanup;
        }
        if((U64)size > (U64)(raw.size - DOCFILE_HEADER_SIZE - DOCFILE_RECORD_HEADER_SIZE))
        {
            ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Base snapshot is truncated");
            goto cleanup;
        }
        const U8 *payload = rec + DOCFILE_RECORD_HEADER_SIZE;
        if(Crc32_Compute(payload, size) != crc)
        {
            ErrorStatus_Set(err, ErrorCode_File_Corrupt, "Base snapshot CRC mismatch");
            goto cleanup;
        }
        if(!DocFile_DecodeBasePayload(payload, size, &parsed, err))
        {
            ErrorStatus_AddContext(err, "base snapshot");
            goto cleanup;
        }
        DocFile_NoteProjectIds(&parsed, &parsed.proyecto);
        base_end = DOCFILE_HEADER_SIZE + DOCFILE_RECORD_HEADER_SIZE + (U64)size;
    }

    // Patch replay. Any invalid/truncated trailing record is discarded and the
    // last valid state is kept.
    offset = base_end;
    while(offset < raw.size)
    {
        if(raw.size - offset < DOCFILE_RECORD_HEADER_SIZE)
        {
            discarded = true;
            break;
        }
        const U8 *rec = raw.content + offset;
        U8 kind = rec[0];
        U32 size = DocFile_ReadU32LE(rec + 4);
        U32 crc = DocFile_ReadU32LE(rec + 8);
        if(kind != 1 || rec[1] != 0 || rec[2] != 0 || rec[3] != 0 ||
           (U64)size > (U64)(raw.size - offset - DOCFILE_RECORD_HEADER_SIZE))
        {
            discarded = true;
            break;
        }
        const U8 *payload = rec + DOCFILE_RECORD_HEADER_SIZE;
        if(Crc32_Compute(payload, size) != crc)
        {
            discarded = true;
            break;
        }

        Proyecto new_project = {};
        DocModel added = {};
        ErrorStatus patch_err = {};
        if(!DocFile_DecodePatchPayload(payload, size, &parsed, last_seq + 1, model->arena,
                                       &new_project, &added, &patch_err))
        {
            discarded = true;
            break;
        }

        for(U32 ai = 0; ai < added.asset_count; ai += 1)
        {
            DocFile_ModelAppendAssetMove(&parsed, &added.assets[ai]);
        }
        parsed.proyecto = new_project;
        // Keep the highest id ever seen so removed entities are never reused.
        DocFile_NoteProjectIds(&parsed, &parsed.proyecto);
        last_seq += 1;
        patch_count += 1;
        patches_bytes += (U64)DOCFILE_RECORD_HEADER_SIZE + (U64)size;
        offset += (U64)DOCFILE_RECORD_HEADER_SIZE + (U64)size;
    }

    if(!Platform_FileOpenAppend(path, &handle, err)) goto cleanup;
    if(offset < raw.size)
    {
        if(!Platform_FileTruncate(&handle, offset, err)) goto cleanup;
    }

    if(!Platform_FileGetInfo(path, &final_info, err)) goto cleanup;

    result.path = path_copy;
    result.handle = handle;
    result.has_handle = true;
    result.base_size = base_end;
    result.file_size = offset;
    result.patches_bytes = patches_bytes;
    result.patch_count = patch_count;
    result.last_seq = last_seq;
    result.assets_in_file = parsed.asset_count;
    result.mtime = final_info.mtime;
    result.discarded_tail = discarded;
    if(discarded)
    {
        result.warning = S("Se descartó el último guardado parcial.");
    }

    *model = parsed;
    *file = result;
    handle = {};
    ok = true;

cleanup:
    if(handle.handle) Platform_FileClose(&handle);
    Arena_Release(&temp);
    return ok;
}

function B8 DocFile_ShouldCompact(const DocFile *file);
function B8 DocFile_Compact(DocFile *file, DocModel *model, ErrorStatus *err);

function B8
DocFile_AppendPatch(DocFile *file, DocModel *model, ErrorStatus *err)
{
    if(!file || !model || !model->arena || !file->has_handle || !file->path.data)
    {
        ErrorStatus_Set(err, ErrorCode_InvalidArgument, "DocFile_AppendPatch: invalid argument");
        return false;
    }
    if(file->last_seq == U64_Max)
    {
        ErrorStatus_Set(err, ErrorCode_File_TooLarge, "Patch sequence overflow");
        return false;
    }
    if(!DocFile_CheckNotModified(file, err)) return false;

    // If assets were removed from the model, the append-only tail assumption
    // no longer holds; a compacted snapshot is the safe way to persist it.
    if(file->assets_in_file > model->asset_count)
    {
        return DocFile_Compact(file, model, err);
    }
    if(!DocFile_EnsureHandle(file, err)) return false;

    U32 assets_start = file->assets_in_file;
    U64 seq = file->last_seq + 1;

    Arena temp = Arena_Alloc(DocFile_EstimateArena(model), 8);
    String8 record = {};
    B8 ok = false;
    if(!DocFile_BuildPatchRecord(&temp, model, assets_start, seq, &record, err))
    {
        Arena_Release(&temp);
        return false;
    }

    if(!Platform_FileWrite(&file->handle, record.data, record.len, err))
    {
        ErrorStatus rollback_err = {};
        Platform_FileTruncate(&file->handle, file->file_size, &rollback_err);
        goto cleanup;
    }
    {
        ErrorStatus flush_err = {};
        if(!Platform_FileFlush(&file->handle, &flush_err))
        {
            ErrorStatus rollback_err = {};
            Platform_FileTruncate(&file->handle, file->file_size, &rollback_err);
            *err = flush_err;
            ErrorStatus_AddContext(err, "DocFile: flushing patch");
            goto cleanup;
        }
    }

    file->file_size += (U64)record.len;
    file->last_seq = seq;
    file->patch_count += 1;
    file->patches_bytes += (U64)record.len;
    file->assets_in_file = model->asset_count;
    file->discarded_tail = false;
    file->warning = {};

    {
        PlatformFileInfo info = {};
        if(Platform_FileGetInfo(file->path, &info, err))
        {
            file->mtime = info.mtime;
        }
        else
        {
            goto cleanup;
        }
    }

    if(DocFile_ShouldCompact(file))
    {
        if(!DocFile_Compact(file, model, err)) goto cleanup;
    }
    ok = true;

cleanup:
    Arena_Release(&temp);
    return ok;
}

function B8
DocFile_ShouldCompact(const DocFile *file)
{
    if(!file) return false;
    if(file->patch_count > DOCFILE_COMPACT_PATCH_COUNT_MAX) return true;
    if(file->patches_bytes > 0 && file->base_size > 0 &&
       (F64)file->patches_bytes >= (F64)file->base_size * DOCFILE_COMPACT_PATCH_RATIO)
    {
        return true;
    }
    return false;
}

function B8
DocFile_Compact(DocFile *file, DocModel *model, ErrorStatus *err)
{
    if(!file || !model || !model->arena || !file->path.data)
    {
        ErrorStatus_Set(err, ErrorCode_InvalidArgument, "DocFile_Compact: invalid argument");
        return false;
    }
    if(!DocFile_CheckNotModified(file, err)) return false;

    // Drop dead assets from memory before writing the clean snapshot.
    Model_PruneUnreferencedAssets(model);

    if(file->has_handle || file->handle.handle)
    {
        Platform_FileClose(&file->handle);
        file->has_handle = false;
    }

    if(!DocFile_WriteSnapshot(file->path, model, err))
    {
        // Keep the document usable if the snapshot write failed.
        ErrorStatus reopen_err = {};
        if(Platform_FileOpenAppend(file->path, &file->handle, &reopen_err))
        {
            file->has_handle = true;
        }
        return false;
    }

    PlatformFileInfo info = {};
    if(!Platform_FileGetInfo(file->path, &info, err)) return false;

    file->file_size = info.size;
    file->base_size = info.size;
    file->mtime = info.mtime;
    file->patches_bytes = 0;
    file->patch_count = 0;
    file->last_seq = 0;
    file->assets_in_file = model->asset_count;
    file->discarded_tail = false;
    file->warning = {};

    if(!Platform_FileOpenAppend(file->path, &file->handle, err)) return false;
    file->has_handle = true;
    return true;
}

function B8
DocFile_Flush(DocFile *file, ErrorStatus *err)
{
    if(!file)
    {
        ErrorStatus_Set(err, ErrorCode_InvalidArgument, "DocFile_Flush: invalid argument");
        return false;
    }
    if(!file->has_handle || !file->handle.handle)
    {
        return true;
    }
    if(!Platform_FileFlush(&file->handle, err)) return false;
    PlatformFileInfo info = {};
    if(Platform_FileGetInfo(file->path, &info, err))
    {
        file->mtime = info.mtime;
        file->file_size = info.size;
    }
    return true;
}

function void
DocFile_Close(DocFile *file)
{
    if(!file) return;
    if(file->handle.handle || file->has_handle)
    {
        Platform_FileClose(&file->handle);
    }
    *file = {};
}
