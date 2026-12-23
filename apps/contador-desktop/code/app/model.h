#pragma once

// Document model, geometry helpers and validation rules (PLAN.md §4).

#include "../big-dog-fw/base.h"

#define DOC_TEXT_FIELD_CAP 256
#define DOC_TEXT_NAME_CAP 512

typedef struct FixStr256
{
    U32 len;
    char data[DOC_TEXT_FIELD_CAP];
} FixStr256;

typedef struct FixStr512
{
    U32 len;
    char data[DOC_TEXT_NAME_CAP];
} FixStr512;

typedef struct RectPx
{
    S32 x, y, w, h;
} RectPx;

typedef struct Asset
{
    U64 id;
    FixStr512 nombre;
    U8 *bytes;
    USize size;
    U32 width, height;
} Asset;

typedef struct Planta
{
    U64 id;
    FixStr512 nombre;
    U64 asset_id; // already cropped PNG asset
} Planta;

typedef struct Pieza
{
    U64 id;
    Vec2F32 *polygon;
    U32 polygon_count;
    FixStr256 clave;
    FixStr256 eje;
    FixStr256 area;
    FixStr256 referencia;
    FixStr256 num_estimacion;
    FixStr256 num_generador;
} Pieza;

typedef struct Croquis
{
    U64 id;
    FixStr512 nombre;
    U64 asset_id;
    RectPx crop;
    U64 planta_id; // 0 = none
    RectPx cue;
    B8 has_cue;
    Pieza *piezas;
    U32 pieza_count;
    U32 pieza_cap;
} Croquis;

typedef struct Bloque
{
    U64 id;
    FixStr512 nombre;
    Croquis *croquis;
    U32 croquis_count;
    U32 croquis_cap;
} Bloque;

typedef struct Edificio
{
    U64 id;
    FixStr512 nombre;
    Planta *plantas;
    U32 planta_count;
    U32 planta_cap;
    Bloque *bloques;
    U32 bloque_count;
    U32 bloque_cap;
} Edificio;

typedef struct Proyecto
{
    Edificio *edificios;
    U32 edificio_count;
    U32 edificio_cap;
} Proyecto;

typedef struct DocModel
{
    Arena *arena;
    Asset *assets;
    U32 asset_count;
    U32 asset_cap;
    Proyecto proyecto;
    U64 next_id;
} DocModel;

//
// Fixed text helpers
//

function B8
ModelText_CopyBytes(char *dst, U32 cap, U32 *out_len, String8 src, B8 *truncated)
{
    if(!dst || cap == 0 || !out_len) return false;
    if(truncated) *truncated = false;

    USize bad_offset = 0;
    if(!String8_ValidateUTF8(src, &bad_offset)) return false;

    USize max_bytes = (USize)cap - 1;
    USize used = 0;
    USize at = 0;
    while(at < src.len)
    {
        Codepoint cp = 0;
        USize size = 0;
        if(!String8_DecodeAtEx(src, at, &cp, &size) || size == 0) return false;
        if(used + size > max_bytes)
        {
            if(truncated) *truncated = true;
            break;
        }
        at += size;
        used += size;
    }

    if(used) Platform_MemCopy(dst, src.data, used);
    dst[used] = 0;
    *out_len = (U32)used;
    return true;
}

function B8
ModelStr256_Set(FixStr256 *str, String8 src, B8 *truncated)
{
    return ModelText_CopyBytes(str->data, ArrayCount(str->data), &str->len, src, truncated);
}

function B8
ModelStr512_Set(FixStr512 *str, String8 src, B8 *truncated)
{
    return ModelText_CopyBytes(str->data, ArrayCount(str->data), &str->len, src, truncated);
}

function String8
ModelStr256_View(const FixStr256 *str)
{
    String8 view = {(U8 *)str->data, (USize)str->len};
    return view;
}

function String8
ModelStr512_View(const FixStr512 *str)
{
    String8 view = {(U8 *)str->data, (USize)str->len};
    return view;
}

//
// Model and array helpers
//

function void
Model_Init(DocModel *model, Arena *arena)
{
    *model = {};
    model->arena = arena;
    model->next_id = 1;
}

function void
Model_Reset(DocModel *model)
{
    Arena *arena = model->arena;
    *model = {};
    model->arena = arena;
    model->next_id = 1;
}

function void *
Model_ArrayGrow(Arena *arena, void *old, U32 old_count, U32 *cap, U32 needed, USize item_size)
{
    if(needed <= *cap) return old;
    U32 new_cap = *cap ? *cap : 4;
    while(new_cap < needed)
    {
        if(new_cap > U32_Max / 2)
        {
            new_cap = needed;
            break;
        }
        new_cap *= 2;
    }
    void *mem = Arena_Push(arena, item_size * (USize)new_cap, 8);
    if(old_count && old)
    {
        Platform_MemCopy(mem, old, item_size * (USize)old_count);
    }
    *cap = new_cap;
    return mem;
}

function U64
Model_AllocId(DocModel *model)
{
    if(model->next_id == 0) model->next_id = 1;
    return model->next_id++;
}

function void
Model_NoteId(DocModel *model, U64 id)
{
    if(id >= model->next_id)
    {
        model->next_id = id + 1;
        if(model->next_id == 0) model->next_id = 1;
    }
}

function void
Model_RecomputeNextId(DocModel *model)
{
    U64 max_id = 0;
    for(U32 i = 0; i < model->asset_count; i += 1)
    {
        if(model->assets[i].id > max_id) max_id = model->assets[i].id;
    }
    const Proyecto *project = &model->proyecto;
    for(U32 ei = 0; ei < project->edificio_count; ei += 1)
    {
        const Edificio *e = &project->edificios[ei];
        if(e->id > max_id) max_id = e->id;
        for(U32 pi = 0; pi < e->planta_count; pi += 1)
        {
            if(e->plantas[pi].id > max_id) max_id = e->plantas[pi].id;
        }
        for(U32 bi = 0; bi < e->bloque_count; bi += 1)
        {
            const Bloque *b = &e->bloques[bi];
            if(b->id > max_id) max_id = b->id;
            for(U32 ci = 0; ci < b->croquis_count; ci += 1)
            {
                const Croquis *c = &b->croquis[ci];
                if(c->id > max_id) max_id = c->id;
                for(U32 i = 0; i < c->pieza_count; i += 1)
                {
                    if(c->piezas[i].id > max_id) max_id = c->piezas[i].id;
                }
            }
        }
    }
    model->next_id = (max_id == U64_Max) ? U64_Max : max_id + 1;
}

function Asset *
Model_AddAsset(DocModel *model, U64 id, String8 nombre, const U8 *bytes, USize size, U32 width, U32 height)
{
    Arena *arena = model->arena;
    model->assets = (Asset *)Model_ArrayGrow(arena, model->assets, model->asset_count, &model->asset_cap, model->asset_count + 1, sizeof(Asset));
    Asset *asset = &model->assets[model->asset_count++];
    *asset = {};
    asset->id = id;
    ModelStr512_Set(&asset->nombre, nombre, null);
    if(size)
    {
        asset->bytes = (U8 *)Arena_Push(arena, size, 8);
        if(bytes) Platform_MemCopy(asset->bytes, (void *)bytes, size);
        else Platform_MemZero(asset->bytes, size);
    }
    asset->size = size;
    asset->width = width;
    asset->height = height;
    Model_NoteId(model, id);
    return asset;
}

function Edificio *
Model_AddEdificio(DocModel *model, U64 id, String8 nombre)
{
    Arena *arena = model->arena;
    Proyecto *project = &model->proyecto;
    project->edificios = (Edificio *)Model_ArrayGrow(arena, project->edificios, project->edificio_count, &project->edificio_cap, project->edificio_count + 1, sizeof(Edificio));
    Edificio *e = &project->edificios[project->edificio_count++];
    *e = {};
    e->id = id;
    ModelStr512_Set(&e->nombre, nombre, null);
    Model_NoteId(model, id);
    return e;
}

function Planta *
Edificio_AddPlanta(Arena *arena, Edificio *e, U64 id, String8 nombre, U64 asset_id)
{
    e->plantas = (Planta *)Model_ArrayGrow(arena, e->plantas, e->planta_count, &e->planta_cap, e->planta_count + 1, sizeof(Planta));
    Planta *p = &e->plantas[e->planta_count++];
    *p = {};
    p->id = id;
    ModelStr512_Set(&p->nombre, nombre, null);
    p->asset_id = asset_id;
    return p;
}

function Bloque *
Edificio_AddBloque(Arena *arena, Edificio *e, U64 id, String8 nombre)
{
    e->bloques = (Bloque *)Model_ArrayGrow(arena, e->bloques, e->bloque_count, &e->bloque_cap, e->bloque_count + 1, sizeof(Bloque));
    Bloque *b = &e->bloques[e->bloque_count++];
    *b = {};
    b->id = id;
    ModelStr512_Set(&b->nombre, nombre, null);
    return b;
}

function Croquis *
Bloque_AddCroquis(Arena *arena, Bloque *b, U64 id, String8 nombre, U64 asset_id, RectPx crop)
{
    b->croquis = (Croquis *)Model_ArrayGrow(arena, b->croquis, b->croquis_count, &b->croquis_cap, b->croquis_count + 1, sizeof(Croquis));
    Croquis *c = &b->croquis[b->croquis_count++];
    *c = {};
    c->id = id;
    ModelStr512_Set(&c->nombre, nombre, null);
    c->asset_id = asset_id;
    c->crop = crop;
    return c;
}

function Pieza *
Croquis_AddPieza(Arena *arena, Croquis *c, U64 id, const Vec2F32 *polygon, U32 polygon_count)
{
    c->piezas = (Pieza *)Model_ArrayGrow(arena, c->piezas, c->pieza_count, &c->pieza_cap, c->pieza_count + 1, sizeof(Pieza));
    Pieza *p = &c->piezas[c->pieza_count++];
    *p = {};
    p->id = id;
    if(polygon && polygon_count)
    {
        p->polygon = (Vec2F32 *)Arena_PushCopy(arena, (void *)polygon, sizeof(Vec2F32) * (USize)polygon_count, 0);
        p->polygon_count = polygon_count;
    }
    return p;
}

function Asset *
Model_FindAsset(const DocModel *model, U64 id)
{
    for(U32 i = 0; i < model->asset_count; i += 1)
    {
        if(model->assets[i].id == id) return &model->assets[i];
    }
    return null;
}

function Edificio *
Model_FindEdificio(DocModel *model, U64 id)
{
    for(U32 i = 0; i < model->proyecto.edificio_count; i += 1)
    {
        if(model->proyecto.edificios[i].id == id) return &model->proyecto.edificios[i];
    }
    return null;
}

function Planta *
Edificio_FindPlanta(Edificio *e, U64 id)
{
    if(!e || id == 0) return null;
    for(U32 i = 0; i < e->planta_count; i += 1)
    {
        if(e->plantas[i].id == id) return &e->plantas[i];
    }
    return null;
}

function Bloque *
Edificio_FindBloque(Edificio *e, U64 id)
{
    if(!e) return null;
    for(U32 i = 0; i < e->bloque_count; i += 1)
    {
        if(e->bloques[i].id == id) return &e->bloques[i];
    }
    return null;
}

function Croquis *
Bloque_FindCroquis(Bloque *b, U64 id)
{
    if(!b) return null;
    for(U32 i = 0; i < b->croquis_count; i += 1)
    {
        if(b->croquis[i].id == id) return &b->croquis[i];
    }
    return null;
}

function Pieza *
Croquis_FindPieza(Croquis *c, U64 id)
{
    if(!c) return null;
    for(U32 i = 0; i < c->pieza_count; i += 1)
    {
        if(c->piezas[i].id == id) return &c->piezas[i];
    }
    return null;
}

function B8
Model_RemoveAsset(DocModel *model, U64 id)
{
    for(U32 i = 0; i < model->asset_count; i += 1)
    {
        if(model->assets[i].id == id)
        {
            Platform_MemMove(&model->assets[i], &model->assets[i + 1], sizeof(Asset) * (USize)(model->asset_count - i - 1));
            model->asset_count -= 1;
            return true;
        }
    }
    return false;
}

function B8
Model_RemoveEdificio(DocModel *model, U64 id)
{
    Proyecto *project = &model->proyecto;
    for(U32 i = 0; i < project->edificio_count; i += 1)
    {
        if(project->edificios[i].id == id)
        {
            Platform_MemMove(&project->edificios[i], &project->edificios[i + 1], sizeof(Edificio) * (USize)(project->edificio_count - i - 1));
            project->edificio_count -= 1;
            return true;
        }
    }
    return false;
}

function B8
Edificio_RemovePlanta(Edificio *e, U64 id)
{
    if(!e) return false;
    for(U32 i = 0; i < e->planta_count; i += 1)
    {
        if(e->plantas[i].id == id)
        {
            Platform_MemMove(&e->plantas[i], &e->plantas[i + 1], sizeof(Planta) * (USize)(e->planta_count - i - 1));
            e->planta_count -= 1;
            return true;
        }
    }
    return false;
}

function B8
Edificio_RemoveBloque(Edificio *e, U64 id)
{
    if(!e) return false;
    for(U32 i = 0; i < e->bloque_count; i += 1)
    {
        if(e->bloques[i].id == id)
        {
            Platform_MemMove(&e->bloques[i], &e->bloques[i + 1], sizeof(Bloque) * (USize)(e->bloque_count - i - 1));
            e->bloque_count -= 1;
            return true;
        }
    }
    return false;
}

function B8
Bloque_RemoveCroquis(Bloque *b, U64 id)
{
    if(!b) return false;
    for(U32 i = 0; i < b->croquis_count; i += 1)
    {
        if(b->croquis[i].id == id)
        {
            Platform_MemMove(&b->croquis[i], &b->croquis[i + 1], sizeof(Croquis) * (USize)(b->croquis_count - i - 1));
            b->croquis_count -= 1;
            return true;
        }
    }
    return false;
}

function B8
Croquis_RemovePieza(Croquis *c, U64 id)
{
    if(!c) return false;
    for(U32 i = 0; i < c->pieza_count; i += 1)
    {
        if(c->piezas[i].id == id)
        {
            Platform_MemMove(&c->piezas[i], &c->piezas[i + 1], sizeof(Pieza) * (USize)(c->pieza_count - i - 1));
            c->pieza_count -= 1;
            return true;
        }
    }
    return false;
}

function B8
Model_IsAssetReferenced(const DocModel *model, U64 asset_id)
{
    const Proyecto *project = &model->proyecto;
    for(U32 ei = 0; ei < project->edificio_count; ei += 1)
    {
        const Edificio *e = &project->edificios[ei];
        for(U32 pi = 0; pi < e->planta_count; pi += 1)
        {
            if(e->plantas[pi].asset_id == asset_id) return true;
        }
        for(U32 bi = 0; bi < e->bloque_count; bi += 1)
        {
            const Bloque *b = &e->bloques[bi];
            for(U32 ci = 0; ci < b->croquis_count; ci += 1)
            {
                if(b->croquis[ci].asset_id == asset_id) return true;
            }
        }
    }
    return false;
}

function U32
Model_PruneUnreferencedAssets(DocModel *model)
{
    U32 write = 0;
    for(U32 i = 0; i < model->asset_count; i += 1)
    {
        if(Model_IsAssetReferenced(model, model->assets[i].id))
        {
            if(write != i) model->assets[write] = model->assets[i];
            write += 1;
        }
    }
    U32 removed = model->asset_count - write;
    model->asset_count = write;
    return removed;
}

//
// Geometry
//

function RectPx
RectPx_Make(S32 x, S32 y, S32 w, S32 h)
{
    RectPx r = {x, y, w, h};
    return r;
}

function B8
RectPx_IsEmpty(RectPx r)
{
    return r.w <= 0 || r.h <= 0;
}

function S64
Model_ClampS64(S64 v, S64 lo, S64 hi)
{
    if(v < lo) return lo;
    if(v > hi) return hi;
    return v;
}

function RectPx
RectPx_Clamp(RectPx r, S32 bounds_w, S32 bounds_h)
{
    S64 bw = bounds_w > 0 ? (S64)bounds_w : 0;
    S64 bh = bounds_h > 0 ? (S64)bounds_h : 0;
    S64 x0 = (S64)r.x;
    S64 y0 = (S64)r.y;
    S64 x1 = (S64)r.x + (S64)r.w;
    S64 y1 = (S64)r.y + (S64)r.h;
    if(x1 < x0)
    {
        S64 t = x0;
        x0 = x1;
        x1 = t;
    }
    if(y1 < y0)
    {
        S64 t = y0;
        y0 = y1;
        y1 = t;
    }
    x0 = Model_ClampS64(x0, 0, bw);
    y0 = Model_ClampS64(y0, 0, bh);
    x1 = Model_ClampS64(x1, 0, bw);
    y1 = Model_ClampS64(y1, 0, bh);
    if(x1 < x0) x1 = x0;
    if(y1 < y0) y1 = y0;
    RectPx out = {};
    out.x = (S32)x0;
    out.y = (S32)y0;
    out.w = (S32)(x1 - x0);
    out.h = (S32)(y1 - y0);
    return out;
}

function S64
Model_RoundS64(F64 v)
{
    if(v != v) return 0;
    if(v >= 9.0e18) return 9000000000000000000ll;
    if(v <= -9.0e18) return -9000000000000000000ll;
    return (S64)(v >= 0.0 ? v + 0.5 : v - 0.5);
}

function RectPx
RectPx_RoundAndClamp(F64 x, F64 y, F64 w, F64 h, S32 bounds_w, S32 bounds_h)
{
    S64 bw = bounds_w > 0 ? (S64)bounds_w : 0;
    S64 bh = bounds_h > 0 ? (S64)bounds_h : 0;
    S64 x0 = Model_RoundS64(x);
    S64 y0 = Model_RoundS64(y);
    S64 rw = Model_RoundS64(w);
    S64 rh = Model_RoundS64(h);
    if(rw < 0)
    {
        x0 += rw;
        rw = -rw;
    }
    if(rh < 0)
    {
        y0 += rh;
        rh = -rh;
    }
    S64 x1 = x0 + rw;
    S64 y1 = y0 + rh;
    x0 = Model_ClampS64(x0, 0, bw);
    y0 = Model_ClampS64(y0, 0, bh);
    x1 = Model_ClampS64(x1, 0, bw);
    y1 = Model_ClampS64(y1, 0, bh);
    if(x1 < x0) x1 = x0;
    if(y1 < y0) y1 = y0;
    RectPx out = {};
    out.x = (S32)x0;
    out.y = (S32)y0;
    out.w = (S32)(x1 - x0);
    out.h = (S32)(y1 - y0);
    return out;
}

typedef struct PiezaBBox
{
    F32 min_x, min_y, max_x, max_y;
    B8 valid;
} PiezaBBox;

function PiezaBBox
Pieza_BBoxFromPoints(const Vec2F32 *polygon, U32 count)
{
    PiezaBBox box = {};
    if(!polygon || count == 0) return box;
    box.min_x = polygon[0].x;
    box.max_x = polygon[0].x;
    box.min_y = polygon[0].y;
    box.max_y = polygon[0].y;
    box.valid = true;
    for(U32 i = 1; i < count; i += 1)
    {
        Vec2F32 p = polygon[i];
        if(p.x < box.min_x) box.min_x = p.x;
        if(p.x > box.max_x) box.max_x = p.x;
        if(p.y < box.min_y) box.min_y = p.y;
        if(p.y > box.max_y) box.max_y = p.y;
    }
    return box;
}

function PiezaBBox
Pieza_BBox(const Pieza *pieza)
{
    if(!pieza) return PiezaBBox{};
    return Pieza_BBoxFromPoints(pieza->polygon, pieza->polygon_count);
}

function F32
Pieza_PolygonSignedArea2(const Vec2F32 *polygon, U32 count)
{
    if(!polygon || count < 3) return 0.0f;
    F32 sum = 0.0f;
    for(U32 i = 0; i < count; i += 1)
    {
        Vec2F32 p = polygon[i];
        Vec2F32 q = polygon[(i + 1) % count];
        sum += p.x * q.y - q.x * p.y;
    }
    return sum;
}

function F32
Pieza_PolygonArea(const Vec2F32 *polygon, U32 count)
{
    return Abs(Pieza_PolygonSignedArea2(polygon, count)) * 0.5f;
}

function Vec2F32
Pieza_CentroidFromPoints(const Vec2F32 *polygon, U32 count)
{
    Vec2F32 result = {};
    if(!polygon || count == 0) return result;

    F32 area2 = Pieza_PolygonSignedArea2(polygon, count);
    if(Abs(area2) < 1e-6f)
    {
        F32 sx = 0.0f;
        F32 sy = 0.0f;
        for(U32 i = 0; i < count; i += 1)
        {
            sx += polygon[i].x;
            sy += polygon[i].y;
        }
        result.x = sx / (F32)count;
        result.y = sy / (F32)count;
        return result;
    }

    F32 cx = 0.0f;
    F32 cy = 0.0f;
    for(U32 i = 0; i < count; i += 1)
    {
        Vec2F32 p = polygon[i];
        Vec2F32 q = polygon[(i + 1) % count];
        F32 cross = p.x * q.y - q.x * p.y;
        cx += (p.x + q.x) * cross;
        cy += (p.y + q.y) * cross;
    }
    result.x = cx / (3.0f * area2);
    result.y = cy / (3.0f * area2);
    return result;
}

function Vec2F32
Pieza_Centroid(const Pieza *pieza)
{
    if(!pieza) return Vec2F32{};
    return Pieza_CentroidFromPoints(pieza->polygon, pieza->polygon_count);
}

function B8
Pieza_PointInPolygonFromPoints(const Vec2F32 *polygon, U32 count, Vec2F32 pt)
{
    if(!polygon || count < 3) return false;

    // Boundary counts as inside so clicking near an edge still selects.
    for(U32 i = 0, j = count - 1; i < count; j = i, i += 1)
    {
        Vec2F32 a = polygon[j];
        Vec2F32 b = polygon[i];
        F32 abx = b.x - a.x;
        F32 aby = b.y - a.y;
        F32 apx = pt.x - a.x;
        F32 apy = pt.y - a.y;
        F32 cross = abx * apy - aby * apx;
        F32 len2 = abx * abx + aby * aby;
        if(Abs(cross) <= 1e-5f * Max(1.0f, len2) &&
           pt.x >= Min(a.x, b.x) - 1e-5f && pt.x <= Max(a.x, b.x) + 1e-5f &&
           pt.y >= Min(a.y, b.y) - 1e-5f && pt.y <= Max(a.y, b.y) + 1e-5f)
        {
            return true;
        }
    }

    B8 inside = false;
    for(U32 i = 0, j = count - 1; i < count; j = i, i += 1)
    {
        F32 xi = polygon[i].x, yi = polygon[i].y;
        F32 xj = polygon[j].x, yj = polygon[j].y;
        B8 intersect = ((yi > pt.y) != (yj > pt.y)) &&
                       (pt.x < ((xj - xi) * (pt.y - yi)) / (yj - yi + 1e-12f) + xi);
        if(intersect) inside = !inside;
    }
    return inside;
}

function B8
Pieza_PointInPolygon(const Pieza *pieza, Vec2F32 pt)
{
    if(!pieza) return false;
    return Pieza_PointInPolygonFromPoints(pieza->polygon, pieza->polygon_count, pt);
}

function B8
Pieza_PolygonIsValid(const Vec2F32 *polygon, U32 count)
{
    if(!polygon || count < 3) return false;
    for(U32 i = 0; i < count; i += 1)
    {
        F32 x = polygon[i].x;
        F32 y = polygon[i].y;
        if(x != x || y != y) return false;
        if(x > 1.0e20f || x < -1.0e20f || y > 1.0e20f || y < -1.0e20f) return false;
    }
    return Abs(Pieza_PolygonSignedArea2(polygon, count)) > 1e-5f;
}

function void
Pieza_SetPolygon(Arena *arena, Pieza *pieza, const Vec2F32 *polygon, U32 count)
{
    pieza->polygon = null;
    pieza->polygon_count = 0;
    if(polygon && count)
    {
        pieza->polygon = (Vec2F32 *)Arena_PushCopy(arena, (void *)polygon, sizeof(Vec2F32) * (USize)count, 0);
        pieza->polygon_count = count;
    }
}

//
// Text normalization and validation
//

function String8
Model_Trim(String8 str)
{
    USize start = 0;
    while(start < str.len)
    {
        Codepoint cp = 0;
        USize size = 0;
        if(!String8_DecodeAtEx(str, start, &cp, &size) || size == 0) break;
        if(!String8_CpIsSpace(cp)) break;
        start += size;
    }
    USize end = str.len;
    while(end > start)
    {
        USize prev = String8_PrevOffset(str, end);
        Codepoint cp = 0;
        USize size = 0;
        B8 ok = String8_DecodeAtEx(str, prev, &cp, &size);
        if(!ok)
        {
            end = prev;
            continue;
        }
        if(!String8_CpIsSpace(cp)) break;
        end = prev;
    }
    String8 out = {str.data + start, end - start};
    return out;
}

function Codepoint
Model_CodepointToUpper(Codepoint cp)
{
    if(cp >= 'a' && cp <= 'z') return cp - 32;
    if(cp >= 0xE0 && cp <= 0xF6 && cp != 0xF7) return cp - 32;
    if(cp >= 0xF8 && cp <= 0xFE) return cp - 32;
    if(cp == 0xFF) return 0x178; // ÿ -> Ÿ
    if(cp >= 0x100 && cp <= 0x17F)
    {
        if(cp == 0x131) return 'I';
        if(cp == 0x17F) return 'S';
        if(cp == 0x138 || cp == 0x149) return cp;
        if(cp & 1) return cp - 1;
    }
    return cp;
}

function USize
Model_NormalizeKeyToBuffer(String8 src, U8 *dst, USize cap)
{
    if(!dst || cap == 0) return 0;
    USize written = 0;
    B8 pending_space = false;
    USize at = 0;
    while(at < src.len)
    {
        USize size = 0;
        Codepoint cp = String8_DecodeAt(src, at, &size);
        if(size == 0) break;
        at += size;

        if(String8_CpIsSpace(cp))
        {
            if(written > 0) pending_space = true;
            continue;
        }
        if(pending_space)
        {
            if(written + 1 > cap) break;
            dst[written++] = ' ';
            pending_space = false;
        }
        cp = Model_CodepointToUpper(cp);
        U8 encoded[4];
        USize enc_size = String8_EncodeCodepoint(cp, encoded);
        if(enc_size == 0) continue;
        if(written + enc_size > cap) break;
        for(USize i = 0; i < enc_size; i += 1) dst[written++] = encoded[i];
    }
    return written;
}

function String8
Pieza_NormalizeKey(Arena *arena, String8 clave)
{
    String8 result = {};
    if(clave.len == 0) return result;
    U8 *mem = (U8 *)Arena_PushZero(arena, clave.len + 1, 0);
    USize len = Model_NormalizeKeyToBuffer(clave, mem, clave.len);
    result.data = mem;
    result.len = len;
    return result;
}

function B8
Pieza_NumGeneradorValid(String8 value)
{
    if(value.len == 0 || !value.data) return false;
    for(USize i = 0; i < value.len; i += 1)
    {
        if(value.data[i] < '0' || value.data[i] > '9') return false;
    }
    return true;
}

function B8
Pieza_EstimacionValid(String8 value)
{
    return Model_Trim(value).len > 0;
}

function B8
Pieza_HasRequired(const Pieza *pieza)
{
    if(!pieza) return false;
    return Pieza_EstimacionValid(ModelStr256_View(&pieza->num_estimacion)) &&
           Pieza_NumGeneradorValid(ModelStr256_View(&pieza->num_generador));
}

typedef struct PiezaValidation
{
    B8 estimacion_missing;
    B8 generador_missing;
    B8 generador_invalid;
    B8 clave_missing;
    B8 eje_missing;
    B8 area_missing;
    B8 referencia_missing;
    B8 required_ok;
    B8 optional_complete;
} PiezaValidation;

function PiezaValidation
Pieza_Validate(const Pieza *pieza)
{
    PiezaValidation v = {};
    if(!pieza) return v;

    String8 est = ModelStr256_View(&pieza->num_estimacion);
    String8 gen = ModelStr256_View(&pieza->num_generador);
    v.estimacion_missing = !Pieza_EstimacionValid(est);
    v.generador_missing = (gen.len == 0);
    v.generador_invalid = (gen.len > 0 && !Pieza_NumGeneradorValid(gen));

    v.clave_missing = Model_Trim(ModelStr256_View(&pieza->clave)).len == 0;
    v.eje_missing = Model_Trim(ModelStr256_View(&pieza->eje)).len == 0;
    v.area_missing = Model_Trim(ModelStr256_View(&pieza->area)).len == 0;
    v.referencia_missing = Model_Trim(ModelStr256_View(&pieza->referencia)).len == 0;
    v.required_ok = !v.estimacion_missing && !v.generador_missing && !v.generador_invalid;
    v.optional_complete = !v.clave_missing && !v.eje_missing && !v.area_missing && !v.referencia_missing;
    return v;
}

function void
ModelStr256_TrimInPlace(FixStr256 *str)
{
    String8 trimmed = Model_Trim(ModelStr256_View(str));
    if(trimmed.len != str->len)
    {
        ModelStr256_Set(str, trimmed, null);
    }
}

function void
Pieza_TrimFields(Pieza *pieza)
{
    if(!pieza) return;
    ModelStr256_TrimInPlace(&pieza->clave);
    ModelStr256_TrimInPlace(&pieza->eje);
    ModelStr256_TrimInPlace(&pieza->area);
    ModelStr256_TrimInPlace(&pieza->referencia);
    ModelStr256_TrimInPlace(&pieza->num_estimacion);
    ModelStr256_TrimInPlace(&pieza->num_generador);
}

//
// Repeated pieces grouping (by normalized clave or referencia)
//

typedef enum RepetidasKind
{
    Repetidas_PorClave,
    Repetidas_PorReferencia,
} RepetidasKind;

typedef struct PiezaRef
{
    U64 edificio_id;
    U64 bloque_id;
    U64 croquis_id;
    U64 pieza_id;
} PiezaRef;

Array_Declare(PiezaRef, Array_PiezaRef);

typedef struct RepetidaGrupo
{
    String8 valor; // normalized key, arena owned
    Array_PiezaRef piezas;
} RepetidaGrupo;

Array_Declare(RepetidaGrupo, Array_RepetidaGrupo);

function S32
Model_CompareBytes(String8 a, String8 b)
{
    USize min_len = a.len < b.len ? a.len : b.len;
    for(USize i = 0; i < min_len; i += 1)
    {
        if(a.data[i] < b.data[i]) return -1;
        if(a.data[i] > b.data[i]) return 1;
    }
    if(a.len < b.len) return -1;
    if(a.len > b.len) return 1;
    return 0;
}

function void
Model_CollectRepetidas(Arena *arena, const DocModel *model, RepetidasKind kind, Array_RepetidaGrupo *out)
{
    if(!out) return;
    *out = {};
    U8 key_buf[1024];

    const Proyecto *project = &model->proyecto;
    for(U32 ei = 0; ei < project->edificio_count; ei += 1)
    {
        const Edificio *e = &project->edificios[ei];
        for(U32 bi = 0; bi < e->bloque_count; bi += 1)
        {
            const Bloque *b = &e->bloques[bi];
            for(U32 ci = 0; ci < b->croquis_count; ci += 1)
            {
                const Croquis *c = &b->croquis[ci];
                for(U32 pi = 0; pi < c->pieza_count; pi += 1)
                {
                    const Pieza *p = &c->piezas[pi];
                    String8 value = (kind == Repetidas_PorClave)
                                        ? ModelStr256_View(&p->clave)
                                        : ModelStr256_View(&p->referencia);
                    USize klen = Model_NormalizeKeyToBuffer(value, key_buf, sizeof(key_buf));
                    if(klen == 0) continue;
                    String8 key = {key_buf, klen};

                    RepetidaGrupo *group = null;
                    for(USize gi = 0; gi < out->count; gi += 1)
                    {
                        if(Model_CompareBytes(out->v[gi].valor, key) == 0)
                        {
                            group = &out->v[gi];
                            break;
                        }
                    }
                    if(!group)
                    {
                        RepetidaGrupo fresh = {};
                        fresh.valor = String8_Alloc(arena, (const char *)key_buf, klen);
                        Array_Push(arena, *out, fresh);
                        group = &out->v[out->count - 1];
                    }
                    PiezaRef ref = {e->id, b->id, c->id, p->id};
                    Array_Push(arena, group->piezas, ref);
                }
            }
        }
    }

    // Keep only repeated groups.
    USize write = 0;
    for(USize i = 0; i < out->count; i += 1)
    {
        if(out->v[i].piezas.count > 1)
        {
            if(write != i) out->v[write] = out->v[i];
            write += 1;
        }
    }
    out->count = write;

    // Sort by count descending, then normalized key ascending.
    for(USize i = 1; i < out->count; i += 1)
    {
        RepetidaGrupo current = out->v[i];
        USize j = i;
        while(j > 0)
        {
            RepetidaGrupo *prev = &out->v[j - 1];
            B8 before = false;
            if(prev->piezas.count < current.piezas.count) before = true;
            else if(prev->piezas.count == current.piezas.count &&
                    Model_CompareBytes(prev->valor, current.valor) > 0) before = true;
            if(!before) break;
            out->v[j] = *prev;
            j -= 1;
        }
        out->v[j] = current;
    }
}
