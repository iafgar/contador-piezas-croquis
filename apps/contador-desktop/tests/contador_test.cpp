#include <string.h>
#include "../code/big-dog-fw/base.h"
#include "../code/big-dog-fw/platform.h"
#include "../code/app/cbor.h"
#include "../code/app/model.h"

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../code/big-dog-fw/deps/stb/stb_image.h"
#include "../code/big-dog-fw/deps/stb/stb_image_write.h"
#include "../code/app/images.h"
#include "../code/app/doc_file.h"
#include "../code/app/autosave.h"
#define JSON_IMPLEMENTATION
#include "../code/big-dog-fw/deps/json.h"
#include "../code/app/settings.h"

static int g_checks = 0;
static int g_failures = 0;

function B8
Test_WidePathZ(String8 path, WCHAR *out, int cap)
{
    if(!path.data || path.len == 0) return false;
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)path.data, (int)path.len, out, cap - 1);
    if(n <= 0) return false;
    out[n] = 0;
    return true;
}

#define Check(expr) \
    do { \
        g_checks += 1; \
        if(!(expr)) { \
            g_failures += 1; \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); \
        } \
    } while(false)

function B8
CheckNear(F32 actual, F32 expected, F32 eps)
{
    F32 d = actual - expected;
    if(d < 0.0f) d = -d;
    return d <= eps;
}

function B8
Test_BytesEqual(const U8 *a, USize a_len, const U8 *b, USize b_len)
{
    if(a_len != b_len) return false;
    for(USize i = 0; i < a_len; i += 1)
    {
        if(a[i] != b[i]) return false;
    }
    return true;
}

//
// CBOR + CRC tests
//

function void
TestCborAndCrc(Arena *arena)
{
    ArenaTemp mark = ArenaTemp_Begin(arena);

    Check(Crc32_Compute("123456789", 9) == 0xCBF43926u);
    Check(Crc32_Compute("", 0) == 0x00000000u);
    Check(Crc32_Compute("a", 1) == 0xE8B7BE43u);

    U8 raw_bytes[4] = {0x00, 0x01, 0x00, 0xFF};
    CborWriter w = {};
    CborWriter_Begin(arena, &w);
    CborWriter_Map(&w, 9);
    CborWriter_Text(&w, S("text"));
    CborWriter_Text(&w, S("Hola ñandú"));
    CborWriter_Text(&w, S("bytes"));
    CborWriter_Bytes(&w, raw_bytes, sizeof(raw_bytes));
    CborWriter_Text(&w, S("u64"));
    CborWriter_U64(&w, 1234567890123ull);
    CborWriter_Text(&w, S("neg"));
    CborWriter_I64(&w, -42);
    CborWriter_Text(&w, S("f32"));
    CborWriter_F32(&w, 1.5f);
    CborWriter_Text(&w, S("f64"));
    CborWriter_F64(&w, 3.25);
    CborWriter_Text(&w, S("bool"));
    CborWriter_Bool(&w, true);
    CborWriter_Text(&w, S("null"));
    CborWriter_Null(&w);
    CborWriter_Text(&w, S("arr"));
    CborWriter_Array(&w, 2);
    CborWriter_U64(&w, 1);
    CborWriter_I64(&w, -7);
    String8 encoded = CborWriter_End(&w);
    Check(encoded.len > 0);

    CborReader r = CborReader_Init(encoded.data, encoded.len);
    ErrorStatus err = {};
    U32 count = 0;
    Check(CborReader_ReadMap(&r, &count, &err));
    Check(count == 9);
    B8 seen_text = false, seen_bytes = false, seen_u64 = false, seen_neg = false;
    B8 seen_f32 = false, seen_f64 = false, seen_bool = false, seen_null = false, seen_arr = false;
    for(U32 i = 0; i < count; i += 1)
    {
        String8 key = {};
        Check(CborReader_ReadText(&r, &key, &err));
        if(String8_Equal(key, S("text")))
        {
            String8 v = {};
            Check(CborReader_ReadText(&r, &v, &err));
            Check(String8_Equal(v, S("Hola ñandú")));
            seen_text = true;
        }
        else if(String8_Equal(key, S("bytes")))
        {
            const U8 *bytes = null;
            USize len = 0;
            Check(CborReader_ReadBytes(&r, &bytes, &len, &err));
            Check(len == 4 && bytes[0] == 0 && bytes[1] == 1 && bytes[2] == 0 && bytes[3] == 0xFF);
            seen_bytes = true;
        }
        else if(String8_Equal(key, S("u64")))
        {
            U64 v = 0;
            Check(CborReader_ReadU64(&r, &v, &err));
            Check(v == 1234567890123ull);
            seen_u64 = true;
        }
        else if(String8_Equal(key, S("neg")))
        {
            S64 v = 0;
            Check(CborReader_ReadI64(&r, &v, &err));
            Check(v == -42);
            seen_neg = true;
        }
        else if(String8_Equal(key, S("f32")))
        {
            F32 v = 0.0f;
            Check(CborReader_ReadF32(&r, &v, &err));
            Check(v == 1.5f);
            seen_f32 = true;
        }
        else if(String8_Equal(key, S("f64")))
        {
            F64 v = 0.0;
            Check(CborReader_ReadF64(&r, &v, &err));
            Check(v == 3.25);
            seen_f64 = true;
        }
        else if(String8_Equal(key, S("bool")))
        {
            B8 v = false;
            Check(CborReader_ReadBool(&r, &v, &err));
            Check(v != 0);
            seen_bool = true;
        }
        else if(String8_Equal(key, S("null")))
        {
            Check(CborReader_ReadNull(&r, &err));
            seen_null = true;
        }
        else if(String8_Equal(key, S("arr")))
        {
            U32 ac = 0;
            Check(CborReader_ReadArray(&r, &ac, &err));
            Check(ac == 2);
            U64 a0 = 0;
            S64 a1 = 0;
            Check(CborReader_ReadU64(&r, &a0, &err));
            Check(CborReader_ReadI64(&r, &a1, &err));
            Check(a0 == 1 && a1 == -7);
            CborReader_LeaveContainer(&r);
            seen_arr = true;
        }
    }
    CborReader_LeaveContainer(&r);
    Check(ErrorStatus_IsNone(&err));
    Check(r.pos == r.size);
    Check(seen_text && seen_bytes && seen_u64 && seen_neg && seen_f32 && seen_f64 && seen_bool && seen_null && seen_arr);

    // F64 decoded through ReadF32.
    {
        CborWriter w2 = {};
        CborWriter_Begin(arena, &w2);
        CborWriter_Map(&w2, 1);
        CborWriter_Text(&w2, S("v"));
        CborWriter_F64(&w2, 2.5);
        String8 enc2 = CborWriter_End(&w2);
        CborReader r2 = CborReader_Init(enc2.data, enc2.len);
        U32 mc = 0;
        String8 k = {};
        F32 fv = 0.0f;
        ErrorStatus e2 = {};
        Check(CborReader_ReadMap(&r2, &mc, &e2));
        Check(CborReader_ReadText(&r2, &k, &e2));
        Check(CborReader_ReadF32(&r2, &fv, &e2));
        CborReader_LeaveContainer(&r2);
        Check(fv == 2.5f && ErrorStatus_IsNone(&e2));
    }

    // Unknown fields can be skipped.
    {
        CborWriter w3 = {};
        CborWriter_Begin(arena, &w3);
        CborWriter_Map(&w3, 3);
        CborWriter_Text(&w3, S("known"));
        CborWriter_U64(&w3, 7);
        CborWriter_Text(&w3, S("ignored"));
        CborWriter_Array(&w3, 2);
        CborWriter_Map(&w3, 1);
        CborWriter_Text(&w3, S("x"));
        CborWriter_Bool(&w3, false);
        CborWriter_Text(&w3, S("tail"));
        CborWriter_Text(&w3, S("known"));
        CborWriter_U64(&w3, 9);
        String8 enc3 = CborWriter_End(&w3);
        CborReader r3 = CborReader_Init(enc3.data, enc3.len);
        ErrorStatus e3 = {};
        U32 mc3 = 0;
        U64 sum = 0;
        Check(CborReader_ReadMap(&r3, &mc3, &e3));
        for(U32 i = 0; i < mc3; i += 1)
        {
            String8 key = {};
            Check(CborReader_ReadText(&r3, &key, &e3));
            if(String8_Equal(key, S("known")))
            {
                U64 v = 0;
                Check(CborReader_ReadU64(&r3, &v, &e3));
                sum += v;
            }
            else
            {
                Check(CborReader_Skip(&r3, &e3));
            }
        }
        CborReader_LeaveContainer(&r3);
        Check(ErrorStatus_IsNone(&e3) && sum == 16 && r3.pos == r3.size);
    }

    // Truncated text / array.
    {
        U8 trunc_text[] = {0x43, 'a', 'b'};
        CborReader rt = CborReader_Init(trunc_text, sizeof(trunc_text));
        ErrorStatus et = {};
        String8 out = {};
        Check(!CborReader_ReadText(&rt, &out, &et));
        Check(et.code != 0);

        U8 trunc_arr[] = {0x82, 0x01, 0x18};
        CborReader ra = CborReader_Init(trunc_arr, sizeof(trunc_arr));
        ErrorStatus ea = {};
        U32 ac = 0;
        U64 v = 0;
        Check(CborReader_ReadArray(&ra, &ac, &ea));
        Check(CborReader_ReadU64(&ra, &v, &ea));
        Check(!CborReader_ReadU64(&ra, &v, &ea));
        Check(ea.code != 0);
    }

    // Indefinite lengths are rejected.
    {
        U8 ind_arr[] = {0x9F, 0xFF};
        CborReader ri = CborReader_Init(ind_arr, sizeof(ind_arr));
        ErrorStatus ei = {};
        U32 c = 0;
        Check(!CborReader_ReadArray(&ri, &c, &ei));
        Check(ei.code != 0);

        U8 ind_map[] = {0xBF, 0xFF};
        CborReader rm = CborReader_Init(ind_map, sizeof(ind_map));
        ErrorStatus em = {};
        Check(!CborReader_ReadMap(&rm, &c, &em));
        Check(em.code != 0);
    }

    // Invalid UTF-8 text and oversized length.
    {
        U8 bad_utf8[] = {0x61, 0xFF};
        CborReader rb = CborReader_Init(bad_utf8, sizeof(bad_utf8));
        ErrorStatus eb = {};
        String8 out = {};
        Check(!CborReader_ReadText(&rb, &out, &eb));
        Check(eb.code != 0);

        U8 huge_bytes[] = {0x5A, 0x7F, 0xFF, 0xFF, 0xFF};
        CborReader rh = CborReader_Init(huge_bytes, sizeof(huge_bytes));
        ErrorStatus eh = {};
        const U8 *bp = null;
        USize bl = 0;
        Check(!CborReader_ReadBytes(&rh, &bp, &bl, &eh));
        Check(eh.code != 0);
    }

    // Signed 64-bit range checks.
    {
        U8 neg_overflow[] = {0x3B, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
        CborReader rn = CborReader_Init(neg_overflow, sizeof(neg_overflow));
        ErrorStatus en = {};
        S64 sv = 0;
        Check(!CborReader_ReadI64(&rn, &sv, &en));
        Check(en.code != 0);

        U8 pos_overflow[] = {0x1B, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
        CborReader rp = CborReader_Init(pos_overflow, sizeof(pos_overflow));
        ErrorStatus ep = {};
        Check(!CborReader_ReadI64(&rp, &sv, &ep));
        Check(ep.code != 0);

        ErrorStatus emin = {};
        U8 min_neg[] = {0x3B, 0x7F, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
        CborReader rmin = CborReader_Init(min_neg, sizeof(min_neg));
        Check(CborReader_ReadI64(&rmin, &sv, &emin));
        Check(sv == S64_Min && ErrorStatus_IsNone(&emin));
    }

    // Depth limit.
    {
        CborWriter wd = {};
        CborWriter_Begin(arena, &wd);
        for(U32 i = 0; i < 40; i += 1) CborWriter_Array(&wd, 1);
        CborWriter_U64(&wd, 1);
        String8 encd = CborWriter_End(&wd);
        CborReader rd = CborReader_Init(encd.data, encd.len);
        ErrorStatus ed = {};
        B8 failed = false;
        for(U32 i = 0; i < 40; i += 1)
        {
            U32 n = 0;
            if(!CborReader_ReadArray(&rd, &n, &ed))
            {
                failed = true;
                break;
            }
        }
        Check(failed);
        Check(ed.code != 0);

        CborReader rs = CborReader_Init(encd.data, encd.len);
        ErrorStatus es = {};
        Check(!CborReader_Skip(&rs, &es));
        Check(es.code != 0);
    }

    ArenaTemp_End(&mark);
}

//
// Model tests
//

#define TEST_ASSET_SIZE 4096

function void
Test_FillBytes(U8 *dst, USize size, U8 seed)
{
    for(USize i = 0; i < size; i += 1)
    {
        dst[i] = (U8)(seed + (U8)(i * 7u) + (U8)(i >> 3));
    }
}

function void
Test_SetPiezaFields(Pieza *p, String8 clave, String8 eje, String8 area, String8 ref, String8 est, String8 gen)
{
    ModelStr256_Set(&p->clave, clave, null);
    ModelStr256_Set(&p->eje, eje, null);
    ModelStr256_Set(&p->area, area, null);
    ModelStr256_Set(&p->referencia, ref, null);
    ModelStr256_Set(&p->num_estimacion, est, null);
    ModelStr256_Set(&p->num_generador, gen, null);
}

function void
Test_BuildSampleModel(Arena *arena, DocModel *model, B8 with_unused_asset)
{
    Model_Init(model, arena);
    U8 bytes[TEST_ASSET_SIZE];
    Test_FillBytes(bytes, sizeof(bytes), 13);

    U64 asset1 = Model_AllocId(model);
    Model_AddAsset(model, asset1, S("plano.png"), bytes, sizeof(bytes), 1000, 800);
    if(with_unused_asset)
    {
        Test_FillBytes(bytes, sizeof(bytes), 91);
        U64 asset2 = Model_AllocId(model);
        Model_AddAsset(model, asset2, S("muerto.png"), bytes, sizeof(bytes), 10, 10);
    }

    U64 e_id = Model_AllocId(model);
    Edificio *e = Model_AddEdificio(model, e_id, S("Cuerpo A"));
    U64 pl_id = Model_AllocId(model);
    Edificio_AddPlanta(arena, e, pl_id, S("Planta 1"), asset1);
    U64 b_id = Model_AllocId(model);
    Bloque *b = Edificio_AddBloque(arena, e, b_id, S("Bloque 1"));
    U64 c_id = Model_AllocId(model);
    Croquis *c = Bloque_AddCroquis(arena, b, c_id, S("Posterior"), asset1, RectPx_Make(10, 20, 900, 600));
    c->planta_id = pl_id;
    c->cue = RectPx_Make(5, 6, 70, 12);
    c->has_cue = true;

    Vec2F32 poly1[4] = {V2(100.0f, 100.0f), V2(220.0f, 100.0f), V2(220.0f, 180.0f), V2(100.0f, 180.0f)};
    U64 p1_id = Model_AllocId(model);
    Pieza *p1 = Croquis_AddPieza(arena, c, p1_id, poly1, 4);
    Test_SetPiezaFields(p1, S("Clave ñ"), S("Eje Á"), S("12.5"), S("REF-1"), S("  10 "), S("000123"));

    Vec2F32 poly2[4] = {V2(300.0f, 100.0f), V2(390.0f, 100.0f), V2(390.0f, 150.0f), V2(300.0f, 150.0f)};
    U64 p2_id = Model_AllocId(model);
    Pieza *p2 = Croquis_AddPieza(arena, c, p2_id, poly2, 4);
    Test_SetPiezaFields(p2, S("  clave   ñ "), S("Eje B"), S("8"), S("ref-1"), S("010"), S("000124"));
}

function void
Test_CheckRect(RectPx a, RectPx b)
{
    Check(a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h);
}

function void
Test_CheckModelsEqual(const DocModel *a, const DocModel *b)
{
    Check(a->asset_count == b->asset_count);
    Check(a->next_id == b->next_id);
    for(U32 i = 0; i < a->asset_count && i < b->asset_count; i += 1)
    {
        const Asset *aa = &a->assets[i];
        const Asset *bb = &b->assets[i];
        Check(aa->id == bb->id);
        Check(String8_Equal(ModelStr512_View(&aa->nombre), ModelStr512_View(&bb->nombre)));
        Check(aa->width == bb->width && aa->height == bb->height && aa->size == bb->size);
        Check(Test_BytesEqual(aa->bytes, aa->size, bb->bytes, bb->size));
    }

    const Proyecto *pa = &a->proyecto;
    const Proyecto *pb = &b->proyecto;
    Check(pa->edificio_count == pb->edificio_count);
    for(U32 ei = 0; ei < pa->edificio_count && ei < pb->edificio_count; ei += 1)
    {
        const Edificio *ea = &pa->edificios[ei];
        const Edificio *eb = &pb->edificios[ei];
        Check(ea->id == eb->id);
        Check(String8_Equal(ModelStr512_View(&ea->nombre), ModelStr512_View(&eb->nombre)));
        Check(ea->planta_count == eb->planta_count);
        for(U32 pi = 0; pi < ea->planta_count && pi < eb->planta_count; pi += 1)
        {
            const Planta *pla = &ea->plantas[pi];
            const Planta *plb = &eb->plantas[pi];
            Check(pla->id == plb->id);
            Check(String8_Equal(ModelStr512_View(&pla->nombre), ModelStr512_View(&plb->nombre)));
            Check(pla->asset_id == plb->asset_id);
        }
        Check(ea->bloque_count == eb->bloque_count);
        for(U32 bi = 0; bi < ea->bloque_count && bi < eb->bloque_count; bi += 1)
        {
            const Bloque *ba = &ea->bloques[bi];
            const Bloque *bb = &eb->bloques[bi];
            Check(ba->id == bb->id);
            Check(String8_Equal(ModelStr512_View(&ba->nombre), ModelStr512_View(&bb->nombre)));
            Check(ba->croquis_count == bb->croquis_count);
            for(U32 ci = 0; ci < ba->croquis_count && ci < bb->croquis_count; ci += 1)
            {
                const Croquis *ca = &ba->croquis[ci];
                const Croquis *cb = &bb->croquis[ci];
                Check(ca->id == cb->id);
                Check(String8_Equal(ModelStr512_View(&ca->nombre), ModelStr512_View(&cb->nombre)));
                Check(ca->asset_id == cb->asset_id);
                Test_CheckRect(ca->crop, cb->crop);
                Check(ca->planta_id == cb->planta_id);
                Check(ca->has_cue == cb->has_cue);
                Test_CheckRect(ca->cue, cb->cue);
                Check(ca->pieza_count == cb->pieza_count);
                for(U32 i = 0; i < ca->pieza_count && i < cb->pieza_count; i += 1)
                {
                    const Pieza *pia = &ca->piezas[i];
                    const Pieza *pib = &cb->piezas[i];
                    Check(pia->id == pib->id);
                    Check(pia->polygon_count == pib->polygon_count);
                    for(U32 v = 0; v < pia->polygon_count && v < pib->polygon_count; v += 1)
                    {
                        Check(pia->polygon[v].x == pib->polygon[v].x);
                        Check(pia->polygon[v].y == pib->polygon[v].y);
                    }
                    Check(String8_Equal(ModelStr256_View(&pia->clave), ModelStr256_View(&pib->clave)));
                    Check(String8_Equal(ModelStr256_View(&pia->eje), ModelStr256_View(&pib->eje)));
                    Check(String8_Equal(ModelStr256_View(&pia->area), ModelStr256_View(&pib->area)));
                    Check(String8_Equal(ModelStr256_View(&pia->referencia), ModelStr256_View(&pib->referencia)));
                    Check(String8_Equal(ModelStr256_View(&pia->num_estimacion), ModelStr256_View(&pib->num_estimacion)));
                    Check(String8_Equal(ModelStr256_View(&pia->num_generador), ModelStr256_View(&pib->num_generador)));
                }
            }
        }
    }
}

function void
TestModel(Arena *arena)
{
    ArenaTemp mark = ArenaTemp_Begin(arena);

    // Fixed text capacity and UTF-8 codepoint truncation.
    {
        FixStr256 s = {};
        B8 truncated = false;
        U8 big[400];
        for(U32 i = 0; i < 200; i += 1)
        {
            big[i * 2] = 0xC3;
            big[i * 2 + 1] = 0xA1; // á
        }
        String8 big_str = {big, sizeof(big)};
        Check(ModelStr256_Set(&s, big_str, &truncated));
        Check(truncated);
        Check(s.len == 254); // 127 two-byte codepoints fit before the 255 byte limit
        Check(s.data[s.len] == 0);
        String8 view = ModelStr256_View(&s);
        Check(String8_ValidateUTF8(view, null));

        U8 bad_utf8[] = {0x61, 0xFF, 0x62};
        String8 bad = {bad_utf8, sizeof(bad_utf8)};
        Check(!ModelStr256_Set(&s, bad, &truncated));
    }

    // Sample model, normalization, validation, duplicates and pruning.
    {
        DocModel model = {};
        Test_BuildSampleModel(arena, &model, true);
        Check(model.asset_count == 2);
        Check(model.next_id > 8);
        U64 next_before = model.next_id;

        Edificio *e = &model.proyecto.edificios[0];
        Check(e->id == 3 && e->plantas[0].id == 4 && e->bloques[0].id == 5);
        Croquis *c = &e->bloques[0].croquis[0];
        Check(c->id == 6 && c->pieza_count == 2 && c->has_cue);
        Check(c->piezas[0].id == 7 && c->piezas[1].id == 8);

        String8 norm = Pieza_NormalizeKey(arena, S("  ábC   dE\tÑ  "));
        Check(String8_Equal(norm, S("ÁBC DE Ñ")));
        String8 norm2 = Pieza_NormalizeKey(arena, S("señal  de   tránsito"));
        Check(String8_Equal(norm2, S("SEÑAL DE TRÁNSITO")));
        String8 norm3 = Pieza_NormalizeKey(arena, S("   "));
        Check(norm3.len == 0);

        Pieza *p0 = &c->piezas[0];
        PiezaValidation v0 = Pieza_Validate(p0);
        Check(v0.required_ok && v0.optional_complete);
        Check(Pieza_HasRequired(p0));
        Check(Pieza_NumGeneradorValid(ModelStr256_View(&p0->num_generador)));
        Check(ModelStr256_View(&p0->num_generador).len == 6 && p0->num_generador.data[0] == '0');
        Check(Pieza_NumGeneradorValid(S("00123")));
        Check(!Pieza_NumGeneradorValid(S("12a")));
        Check(!Pieza_NumGeneradorValid(S(" 12")));
        Check(!Pieza_NumGeneradorValid(S("12 3")));
        Check(!Pieza_NumGeneradorValid(S("")));

        Pieza temp = {};
        Test_SetPiezaFields(&temp, S(" "), S(" "), S(" "), S(" "), S("   "), S("12a"));
        PiezaValidation tv = Pieza_Validate(&temp);
        Check(tv.estimacion_missing && tv.generador_invalid && !tv.generador_missing);
        Check(!tv.required_ok && !tv.optional_complete);
        Check(!Pieza_HasRequired(&temp));
        Test_SetPiezaFields(&temp, S("K"), S("E"), S("A"), S("R"), S("  x  "), S(" 0007 "));
        Pieza_TrimFields(&temp);
        Check(String8_Equal(ModelStr256_View(&temp.num_estimacion), S("x")));
        Check(String8_Equal(ModelStr256_View(&temp.num_generador), S("0007")));
        Check(Pieza_HasRequired(&temp));

        // Geometry: square.
        Vec2F32 square[4] = {V2(0, 0), V2(10, 0), V2(10, 10), V2(0, 10)};
        Pieza square_piece = {};
        square_piece.polygon = square;
        square_piece.polygon_count = 4;
        PiezaBBox box = Pieza_BBox(&square_piece);
        Check(box.valid && box.min_x == 0 && box.min_y == 0 && box.max_x == 10 && box.max_y == 10);
        Vec2F32 centroid = Pieza_Centroid(&square_piece);
        Check(centroid.x == 5.0f && centroid.y == 5.0f);
        Check(CheckNear(Pieza_PolygonArea(square, 4), 100.0f, 1e-4f));
        Check(Pieza_PointInPolygon(&square_piece, V2(5, 5)));
        Check(Pieza_PointInPolygon(&square_piece, V2(0, 5)));
        Check(Pieza_PointInPolygon(&square_piece, V2(10, 10)));
        Check(!Pieza_PointInPolygon(&square_piece, V2(15, 5)));
        Check(!Pieza_PointInPolygon(&square_piece, V2(-1, 5)));
        Check(Pieza_PolygonIsValid(square, 4));

        Vec2F32 line[3] = {V2(0, 0), V2(2, 0), V2(4, 0)};
        Pieza line_piece = {};
        line_piece.polygon = line;
        line_piece.polygon_count = 3;
        Vec2F32 line_c = Pieza_Centroid(&line_piece);
        Check(line_c.x == 2.0f && line_c.y == 0.0f);
        Check(!Pieza_PolygonIsValid(line, 3));

        // Rect clamp and round.
        Test_CheckRect(RectPx_Clamp(RectPx_Make(-5, -5, 20, 20), 10, 10), RectPx_Make(0, 0, 10, 10));
        Test_CheckRect(RectPx_Clamp(RectPx_Make(8, 8, 5, 5), 10, 10), RectPx_Make(8, 8, 2, 2));
        Test_CheckRect(RectPx_Clamp(RectPx_Make(20, 20, 5, 5), 10, 10), RectPx_Make(10, 10, 0, 0));
        Test_CheckRect(RectPx_Clamp(RectPx_Make(-10, 2, 5, 5), 10, 10), RectPx_Make(0, 2, 0, 5));
        Test_CheckRect(RectPx_RoundAndClamp(1.4, 2.6, 10.5, -3.0, 100, 100), RectPx_Make(1, 0, 11, 3));
        Test_CheckRect(RectPx_RoundAndClamp(-5.2, 90.0, 20.0, 20.0, 100, 100), RectPx_Make(0, 90, 15, 10));

        // Duplicates by normalized clave and referencia.
        Array_RepetidaGrupo groups = {};
        Model_CollectRepetidas(arena, &model, Repetidas_PorClave, &groups);
        Check(groups.count == 1);
        if(groups.count == 1)
        {
            Check(String8_Equal(groups.v[0].valor, S("CLAVE Ñ")));
            Check(groups.v[0].piezas.count == 2);
            Check(groups.v[0].piezas.v[0].pieza_id == 7 && groups.v[0].piezas.v[1].pieza_id == 8);
            Check(groups.v[0].piezas.v[0].croquis_id == 6);
        }
        Array_RepetidaGrupo groups_ref = {};
        Model_CollectRepetidas(arena, &model, Repetidas_PorReferencia, &groups_ref);
        Check(groups_ref.count == 1);
        if(groups_ref.count == 1)
        {
            Check(String8_Equal(groups_ref.v[0].valor, S("REF-1")));
            Check(groups_ref.v[0].piezas.count == 2);
        }

        // Prune dead assets.
        Check(RectPx_IsEmpty(RectPx_Make(5, 5, 0, 10)));
        U32 removed = Model_PruneUnreferencedAssets(&model);
        Check(removed == 1 && model.asset_count == 1);
        Check(model.assets[0].id == 1);
        Check(model.next_id == next_before); // ids are not reused
    }

    // Group sorting: higher count first, then key ascending.
    {
        DocModel m = {};
        Model_Init(&m, arena);
        Edificio *e = Model_AddEdificio(&m, 1, S("E"));
        Bloque *b = Edificio_AddBloque(arena, e, 2, S("B"));
        Croquis *c = Bloque_AddCroquis(arena, b, 3, S("C"), 1, RectPx_Make(0, 0, 10, 10));
        Vec2F32 tri[3] = {V2(0, 0), V2(10, 0), V2(0, 10)};
        U64 id = 10;
        const char *keys[] = {"B", "A", "B", "C", "B", "A", "A", "A"};
        for(U32 i = 0; i < ArrayCount(keys); i += 1)
        {
            Pieza *p = Croquis_AddPieza(arena, c, id++, tri, 3);
            Test_SetPiezaFields(p, String8_FromCString(keys[i]), S(""), S(""), S(""), S(""), S(""));
        }
        Array_RepetidaGrupo g = {};
        Model_CollectRepetidas(arena, &m, Repetidas_PorClave, &g);
        Check(g.count == 2);
        if(g.count == 2)
        {
            Check(String8_Equal(g.v[0].valor, S("A")) && g.v[0].piezas.count == 4);
            Check(String8_Equal(g.v[1].valor, S("B")) && g.v[1].piezas.count == 3);
        }
    }

    ArenaTemp_End(&mark);
}

//
// Image tests
//

function void
TestImages(Arena *arena)
{
    ArenaTemp mark = ArenaTemp_Begin(arena);

    U8 pixels[4 * 4 * 4];
    for(U32 i = 0; i < 16; i += 1)
    {
        pixels[i * 4 + 0] = (U8)(i * 10 + 1);
        pixels[i * 4 + 1] = (U8)(i * 10 + 2);
        pixels[i * 4 + 2] = (U8)(i * 10 + 3);
        pixels[i * 4 + 3] = 255;
    }

    ErrorStatus err = {};
    String8 png = {};
    Check(Image_EncodePNG(arena, pixels, 4, 4, &png, &err));
    Check(ErrorStatus_IsNone(&err));
    Check(png.len > 8 && png.data[0] == 0x89 && png.data[1] == 'P' && png.data[2] == 'N' && png.data[3] == 'G');

    U32 iw = 0, ih = 0;
    Check(Image_InfoFromMemory(png.data, png.len, &iw, &ih, &err));
    Check(iw == 4 && ih == 4 && ErrorStatus_IsNone(&err));

    ImagePixels decoded = {};
    Check(Image_DecodeMemory(arena, png.data, png.len, &decoded, &err));
    Check(decoded.width == 4 && decoded.height == 4);
    Check(Test_BytesEqual(decoded.pixels, 4 * 4 * 4, pixels, sizeof(pixels)));

    ImagePixels cropped = {};
    Check(Image_CropRGBA(arena, decoded.pixels, decoded.width, decoded.height, RectPx_Make(1, 1, 6, 6), &cropped, &err));
    Check(cropped.width == 3 && cropped.height == 3);
    Check(cropped.pixels[0] == pixels[(1 * 4 + 1) * 4]);
    Check(cropped.pixels[0] == decoded.pixels[(1 * 4 + 1) * 4]);

    ImagePixels bad_crop = {};
    Check(!Image_CropRGBA(arena, decoded.pixels, decoded.width, decoded.height, RectPx_Make(10, 10, 2, 2), &bad_crop, &err));

    Asset asset = {};
    asset.width = 100;
    asset.height = 100;
    PiezaBBox bbox = {};
    bbox.min_x = 22.0f;
    bbox.min_y = 32.0f;
    bbox.max_x = 30.0f;
    bbox.max_y = 40.0f;
    bbox.valid = true;
    Rng2F32 uv = Image_ThumbUV(&asset, RectPx_Make(10, 20, 50, 40), bbox);
    Check(CheckNear(uv.p0.x, 0.24f, 1e-4f));
    Check(CheckNear(uv.p0.y, 0.44f, 1e-4f));
    Check(CheckNear(uv.p1.x, 0.48f, 1e-4f));
    Check(CheckNear(uv.p1.y, 0.60f, 1e-4f));

    bbox.min_x = 0.0f;
    bbox.min_y = 0.0f;
    bbox.max_x = 5.0f;
    bbox.max_y = 5.0f;
    uv = Image_ThumbUV(&asset, RectPx_Make(10, 20, 50, 40), bbox);
    Check(CheckNear(uv.p0.x, 0.10f, 1e-4f));
    Check(CheckNear(uv.p0.y, 0.20f, 1e-4f));

    asset.width = 0;
    uv = Image_ThumbUV(&asset, RectPx_Make(0, 0, 10, 10), bbox);
    Check(uv.p0.x == 0.0f && uv.p0.y == 0.0f && uv.p1.x == 0.0f && uv.p1.y == 0.0f);

    ArenaTemp_End(&mark);
}

//
// .cbor container tests
//

function String8
Test_Path(Arena *arena, const char *name)
{
    return String8_Format(arena, "BUILD.out\\contador_test_tmp\\%s", name);
}

function B8
Test_CopyTruncated(Arena *arena, String8 src, String8 dst, USize cut, ErrorStatus *err)
{
    ArenaTemp temp = ArenaTemp_Begin(arena);
    File f = {};
    B8 ok = false;
    if(Platform_FileLoad(arena, src, &f, err))
    {
        USize new_size = cut >= f.size ? 0 : f.size - cut;
        ok = Platform_FileWriteAtomic(dst, f.content, new_size, err);
    }
    ArenaTemp_End(&temp);
    return ok;
}

function B8
Test_LoadFileBytes(Arena *arena, String8 path, U8 **out, USize *out_size, ErrorStatus *err)
{
    *out = null;
    *out_size = 0;
    WCHAR wide[2048];
    if(!Test_WidePathZ(path, wide, (int)ArrayCount(wide)))
    {
        ErrorStatus_Set(err, ErrorCode_InvalidArgument, "Invalid test path");
        return false;
    }
    HANDLE h = CreateFileW(wide, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if(h == INVALID_HANDLE_VALUE)
    {
        ErrorStatus_SetWin32(err, ErrorCode_Platform_FileOpen, GetLastError(), "Shared read open failed");
        return false;
    }
    LARGE_INTEGER size = {};
    if(!GetFileSizeEx(h, &size))
    {
        U32 win_err = GetLastError();
        CloseHandle(h);
        ErrorStatus_SetWin32(err, ErrorCode_Platform_FileRead, win_err, "GetFileSizeEx failed");
        return false;
    }
    USize n = (USize)size.QuadPart;
    U8 *buf = PushArrayZero(arena, U8, n + 1);
    USize at = 0;
    while(at < n)
    {
        DWORD chunk = (DWORD)((n - at) < 0x40000000 ? (n - at) : 0x40000000);
        DWORD got = 0;
        if(!ReadFile(h, buf + at, chunk, &got, NULL) || got == 0)
        {
            U32 win_err = GetLastError();
            CloseHandle(h);
            ErrorStatus_SetWin32(err, ErrorCode_Platform_FileRead, win_err, "ReadFile failed");
            return false;
        }
        at += got;
    }
    CloseHandle(h);
    *out = buf;
    *out_size = n;
    return true;
}

function B8
Test_WriteBytes(Arena *arena, String8 path, const U8 *bytes, USize size, ErrorStatus *err)
{
    (void)arena;
    return Platform_FileWriteAtomic(path, bytes, size, err);
}

function B8
Test_AppendRecord(String8 path, const U8 *bytes, USize size, ErrorStatus *err)
{
    PlatformFileHandle h = {};
    if(!Platform_FileOpenAppend(path, &h, err)) return false;
    B8 ok = Platform_FileWrite(&h, bytes, size, err);
    if(ok) ok = Platform_FileFlush(&h, err);
    Platform_FileClose(&h);
    return ok;
}

function void
TestDocFile(Arena *arena)
{
    ArenaTemp mark = ArenaTemp_Begin(arena);
    CreateDirectoryA("BUILD.out\\contador_test_tmp", NULL);
    ErrorStatus err = {};

    // 1. Snapshot roundtrip.
    {
        DocModel model = {};
        Test_BuildSampleModel(arena, &model, false);
        String8 path = Test_Path(arena, "snapshot.cbor");
        err = {};
        Check(DocFile_WriteSnapshot(path, &model, &err));
        Check(ErrorStatus_IsNone(&err));

        PlatformFileInfo info = {};
        Check(Platform_FileGetInfo(path, &info, &err));
        Check(info.exists && info.size > 0);

        U8 *raw = null;
        USize raw_size = 0;
        Check(Test_LoadFileBytes(arena, path, &raw, &raw_size, &err));
        Check(raw_size >= 20 && raw[0] == 'P' && raw[1] == 'Z' && raw[2] == 'C' && raw[3] == 'B');
        Check(raw[4] == 1 && raw[5] == 0 && raw[6] == 0 && raw[7] == 0);
        Check(raw[8] == 0); // base kind

        DocModel loaded = {};
        Model_Init(&loaded, arena);
        DocFile file = {};
        err = {};
        Check(DocFile_Open(path, &file, &loaded, &err));
        Check(ErrorStatus_IsNone(&err));
        Test_CheckModelsEqual(&loaded, &model);
        Check(file.patch_count == 0 && file.last_seq == 0 && file.patches_bytes == 0);
        Check(!file.discarded_tail && file.assets_in_file == model.asset_count);
        Check(file.base_size == info.size && file.file_size == info.size);
        Check(file.has_handle && file.handle.handle != null);
        DocFile_Close(&file);
    }

    // 2. Append patches, accumulated assets and reopen.
    {
        DocModel model = {};
        Test_BuildSampleModel(arena, &model, true);
        String8 path = Test_Path(arena, "append.cbor");
        err = {};
        Check(DocFile_WriteSnapshot(path, &model, &err));

        DocModel live = {};
        Model_Init(&live, arena);
        DocFile file = {};
        err = {};
        Check(DocFile_Open(path, &file, &live, &err));
        U64 initial_size = file.file_size;
        Check(file.patch_count == 0 && !file.discarded_tail);

        // Patch 1: rename building and add a new referenced asset.
        Check(ModelStr512_Set(&live.proyecto.edificios[0].nombre, S("Cuerpo A editado"), null));
        U8 extra_bytes[512];
        Test_FillBytes(extra_bytes, sizeof(extra_bytes), 55);
        U64 new_asset_id = Model_AllocId(&live);
        Model_AddAsset(&live, new_asset_id, S("nuevo.png"), extra_bytes, sizeof(extra_bytes), 320, 240);
        Edificio *e = &live.proyecto.edificios[0];
        Bloque *b = &e->bloques[0];
        U64 new_croquis_id = Model_AllocId(&live);
        Croquis *nc = Bloque_AddCroquis(arena, b, new_croquis_id, S("Nuevo croquis"), new_asset_id, RectPx_Make(0, 0, 320, 240));
        nc->planta_id = e->plantas[0].id;
        U64 old_assets = live.asset_count - 1;
        err = {};
        Check(DocFile_AppendPatch(&file, &live, &err));
        Check(ErrorStatus_IsNone(&err));
        Check(file.patch_count == 1 && file.last_seq == 1);
        Check(file.assets_in_file == live.asset_count);
        Check(file.file_size > initial_size);
        Check(file.assets_in_file == old_assets + 1);

        // Patch 2: add a piece; no new assets in this patch.
        Vec2F32 poly[4] = {V2(1, 1), V2(40, 1), V2(40, 30), V2(1, 30)};
        U64 new_piece_id = Model_AllocId(&live);
        Pieza *np = Croquis_AddPieza(arena, nc, new_piece_id, poly, 4);
        Test_SetPiezaFields(np, S("N-1"), S("Eje N"), S("4"), S("REF-N"), S("77"), S("000777"));
        err = {};
        Check(DocFile_AppendPatch(&file, &live, &err));
        Check(ErrorStatus_IsNone(&err));
        Check(file.patch_count == 2 && file.last_seq == 2);
        Check(file.assets_in_file == live.asset_count);
        U64 final_size = file.file_size;
        DocFile_Close(&file);

        // Reopen from disk.
        DocModel reopened = {};
        Model_Init(&reopened, arena);
        DocFile file2 = {};
        err = {};
        Check(DocFile_Open(path, &file2, &reopened, &err));
        Check(ErrorStatus_IsNone(&err));
        Test_CheckModelsEqual(&reopened, &live);
        Check(file2.patch_count == 2 && file2.last_seq == 2);
        Check(file2.assets_in_file == reopened.asset_count);
        Check(file2.file_size == final_size);
        Check(!file2.discarded_tail);
        DocFile_Close(&file2);
    }

    // 3. Truncated tail and corrupt CRC recovery.
    {
        DocModel base_model = {};
        Test_BuildSampleModel(arena, &base_model, false);
        String8 path = Test_Path(arena, "recover.cbor");
        err = {};
        Check(DocFile_WriteSnapshot(path, &base_model, &err));

        DocModel live = {};
        Model_Init(&live, arena);
        DocFile file = {};
        err = {};
        Check(DocFile_Open(path, &file, &live, &err));
        U64 size_base = file.file_size;

        Check(ModelStr512_Set(&live.proyecto.edificios[0].nombre, S("Estado 1"), null));
        err = {};
        Check(DocFile_AppendPatch(&file, &live, &err));
        U64 size_after_1 = file.file_size;
        Check(file.patch_count == 1);

        Check(ModelStr512_Set(&live.proyecto.edificios[0].nombre, S("Estado 2"), null));
        err = {};
        Check(DocFile_AppendPatch(&file, &live, &err));
        U64 size_after_2 = file.file_size;
        Check(file.patch_count == 2 && size_after_2 > size_after_1 && size_after_1 > size_base);
        DocFile_Close(&file);

        // Truncate last 5 bytes.
        String8 trunc_path = Test_Path(arena, "recover_trunc.cbor");
        err = {};
        Check(Test_CopyTruncated(arena, path, trunc_path, 5, &err));
        DocModel rec = {};
        Model_Init(&rec, arena);
        DocFile rf = {};
        err = {};
        Check(DocFile_Open(trunc_path, &rf, &rec, &err));
        Check(ErrorStatus_IsNone(&err));
        Check(rf.discarded_tail && rf.warning.len > 0);
        Check(rf.patch_count == 1 && rf.last_seq == 1);
        Check(rf.file_size == size_after_1);
        Check(String8_Equal(ModelStr512_View(&rec.proyecto.edificios[0].nombre), S("Estado 1")));
        PlatformFileInfo ti = {};
        Check(Platform_FileGetInfo(trunc_path, &ti, &err));
        Check(ti.exists && ti.size == size_after_1);

        // Appending after recovery truncates cleanly and continues at seq 2.
        Check(ModelStr512_Set(&rec.proyecto.edificios[0].nombre, S("Estado 3"), null));
        err = {};
        Check(DocFile_AppendPatch(&rf, &rec, &err));
        Check(ErrorStatus_IsNone(&err));
        Check(rf.patch_count == 2 && rf.last_seq == 2 && !rf.discarded_tail);
        DocFile_Close(&rf);

        DocModel rec2 = {};
        Model_Init(&rec2, arena);
        DocFile rf2 = {};
        err = {};
        Check(DocFile_Open(trunc_path, &rf2, &rec2, &err));
        Check(ErrorStatus_IsNone(&err));
        Check(!rf2.discarded_tail && rf2.patch_count == 2 && rf2.last_seq == 2);
        Check(String8_Equal(ModelStr512_View(&rec2.proyecto.edificios[0].nombre), S("Estado 3")));
        DocFile_Close(&rf2);

        // CRC corruption in last record.
        String8 badcrc_path = Test_Path(arena, "recover_crc.cbor");
        Check(Test_CopyTruncated(arena, path, badcrc_path, 0, &err));
        U8 *bytes = null;
        USize bytes_size = 0;
        Check(Test_LoadFileBytes(arena, badcrc_path, &bytes, &bytes_size, &err));
        Check(bytes_size == size_after_2 && bytes_size > 0);
        bytes[bytes_size - 1] ^= 0xFF;
        Check(Test_WriteBytes(arena, badcrc_path, bytes, bytes_size, &err));
        DocModel rc = {};
        Model_Init(&rc, arena);
        DocFile cf = {};
        err = {};
        Check(DocFile_Open(badcrc_path, &cf, &rc, &err));
        Check(ErrorStatus_IsNone(&err));
        Check(cf.discarded_tail && cf.patch_count == 1 && cf.last_seq == 1 && cf.file_size == size_after_1);
        Check(String8_Equal(ModelStr512_View(&rc.proyecto.edificios[0].nombre), S("Estado 1")));
        DocFile_Close(&cf);

        // Truncated in the middle of the record header.
        String8 short_path = Test_Path(arena, "recover_short.cbor");
        Check(Test_CopyTruncated(arena, path, short_path, (USize)(size_after_2 - size_after_1 - 4), &err));
        DocModel rshort = {};
        Model_Init(&rshort, arena);
        DocFile sf = {};
        err = {};
        Check(DocFile_Open(short_path, &sf, &rshort, &err));
        Check(ErrorStatus_IsNone(&err));
        Check(sf.discarded_tail && sf.patch_count == 1 && sf.file_size == size_after_1);
        DocFile_Close(&sf);
    }

    // 4. Invalid files.
    {
        U8 garbage[] = {'h', 'e', 'l', 'l', 'o'};
        String8 gpath = Test_Path(arena, "garbage.cbor");
        err = {};
        Check(Test_WriteBytes(arena, gpath, garbage, sizeof(garbage), &err));
        DocModel m = {};
        Model_Init(&m, arena);
        DocFile f = {};
        err = {};
        Check(!DocFile_Open(gpath, &f, &m, &err));
        Check(!ErrorStatus_IsNone(&err));
        Check(m.asset_count == 0 && m.proyecto.edificio_count == 0);
        Check(!f.has_handle && f.handle.handle == null);

        U8 header_only[8] = {'P', 'Z', 'C', 'B', 1, 0, 0, 0};
        String8 hpath = Test_Path(arena, "header_only.cbor");
        err = {};
        Check(Test_WriteBytes(arena, hpath, header_only, sizeof(header_only), &err));
        err = {};
        Check(!DocFile_Open(hpath, &f, &m, &err));
        Check(!ErrorStatus_IsNone(&err));

        // Valid header+record but kind 1 as first record.
        DocModel sample = {};
        Test_BuildSampleModel(arena, &sample, false);
        String8 spath = Test_Path(arena, "snapshot_badkind.cbor");
        err = {};
        Check(DocFile_WriteSnapshot(spath, &sample, &err));
        U8 *sb = null;
        USize sb_size = 0;
        Check(Test_LoadFileBytes(arena, spath, &sb, &sb_size, &err));
        sb[8] = 1;
        String8 bkpath = Test_Path(arena, "badkind.cbor");
        Check(Test_WriteBytes(arena, bkpath, sb, sb_size, &err));
        err = {};
        Check(!DocFile_Open(bkpath, &f, &m, &err));

        // Base CRC mismatch.
        sb[8] = 0;
        sb[sb_size - 1] ^= 0x01;
        String8 crcpath = Test_Path(arena, "base_badcrc.cbor");
        Check(Test_WriteBytes(arena, crcpath, sb, sb_size, &err));
        err = {};
        Check(!DocFile_Open(crcpath, &f, &m, &err));

        // Base references a missing asset.
        DocModel bad_model = {};
        Test_BuildSampleModel(arena, &bad_model, false);
        bad_model.proyecto.edificios[0].bloques[0].croquis[0].asset_id = 9999;
        String8 misspath = Test_Path(arena, "base_missing_asset.cbor");
        err = {};
        Check(DocFile_WriteSnapshot(misspath, &bad_model, &err));
        DocModel miss_loaded = {};
        Model_Init(&miss_loaded, arena);
        err = {};
        Check(!DocFile_Open(misspath, &f, &miss_loaded, &err));
        Check(!ErrorStatus_IsNone(&err));
    }

    // 5. Out-of-order seq and invalid trailing patch are discarded.
    {
        DocModel model = {};
        Test_BuildSampleModel(arena, &model, false);
        String8 path = Test_Path(arena, "seq.cbor");
        err = {};
        Check(DocFile_WriteSnapshot(path, &model, &err));
        DocModel live = {};
        Model_Init(&live, arena);
        DocFile file = {};
        err = {};
        Check(DocFile_Open(path, &file, &live, &err));
        Check(ModelStr512_Set(&live.proyecto.edificios[0].nombre, S("Seq 1"), null));
        err = {};
        Check(DocFile_AppendPatch(&file, &live, &err));
        U64 valid_size = file.file_size;
        DocFile_Close(&file);

        // Craft a patch record with seq 7.
        CborWriter w = {};
        CborWriter_Begin(arena, &w);
        CborWriter_Map(&w, 3);
        CborWriter_Text(&w, S("seq"));
        CborWriter_U64(&w, 7);
        CborWriter_Text(&w, S("project"));
        DocFile_WriteProjectMap(&w, &live.proyecto);
        CborWriter_Text(&w, S("assets_added"));
        CborWriter_Array(&w, 0);
        String8 payload = CborWriter_End(&w);
        USize rec_len = 12 + payload.len;
        U8 *rec = PushArray(arena, U8, rec_len);
        DocFile_WriteRecordHeader(rec, 1, (U32)payload.len, Crc32_Compute(payload.data, payload.len));
        Platform_MemCopy(rec + 12, payload.data, payload.len);
        err = {};
        Check(Test_AppendRecord(path, rec, rec_len, &err));

        DocModel loaded = {};
        Model_Init(&loaded, arena);
        DocFile file2 = {};
        err = {};
        Check(DocFile_Open(path, &file2, &loaded, &err));
        Check(ErrorStatus_IsNone(&err));
        Check(file2.discarded_tail && file2.patch_count == 1 && file2.last_seq == 1);
        Check(file2.file_size == valid_size);
        Check(String8_Equal(ModelStr512_View(&loaded.proyecto.edificios[0].nombre), S("Seq 1")));
        DocFile_Close(&file2);

        // Patch referencing a missing asset is also discarded as tail.
        CborWriter w3 = {};
        CborWriter_Begin(arena, &w3);
        CborWriter_Map(&w3, 3);
        CborWriter_Text(&w3, S("seq"));
        CborWriter_U64(&w3, 2);
        CborWriter_Text(&w3, S("project"));
        CborWriter_Map(&w3, 1);
        CborWriter_Text(&w3, S("edificios"));
        CborWriter_Array(&w3, 1);
        CborWriter_Map(&w3, 4);
        CborWriter_Text(&w3, S("id")); CborWriter_U64(&w3, 500);
        CborWriter_Text(&w3, S("nombre")); CborWriter_Text(&w3, S("E"));
        CborWriter_Text(&w3, S("plantas")); CborWriter_Array(&w3, 0);
        CborWriter_Text(&w3, S("bloques")); CborWriter_Array(&w3, 1);
        CborWriter_Map(&w3, 3);
        CborWriter_Text(&w3, S("id")); CborWriter_U64(&w3, 501);
        CborWriter_Text(&w3, S("nombre")); CborWriter_Text(&w3, S("B"));
        CborWriter_Text(&w3, S("croquis")); CborWriter_Array(&w3, 1);
        CborWriter_Map(&w3, 5);
        CborWriter_Text(&w3, S("id")); CborWriter_U64(&w3, 502);
        CborWriter_Text(&w3, S("nombre")); CborWriter_Text(&w3, S("C"));
        CborWriter_Text(&w3, S("assetId")); CborWriter_U64(&w3, 99999);
        CborWriter_Text(&w3, S("crop")); DocFile_WriteRect(&w3, RectPx_Make(0, 0, 10, 10));
        CborWriter_Text(&w3, S("piezas")); CborWriter_Array(&w3, 0);
        CborWriter_Text(&w3, S("assets_added")); CborWriter_Array(&w3, 0);
        String8 payload3 = CborWriter_End(&w3);
        USize rec3_len = 12 + payload3.len;
        U8 *rec3 = PushArray(arena, U8, rec3_len);
        DocFile_WriteRecordHeader(rec3, 1, (U32)payload3.len, Crc32_Compute(payload3.data, payload3.len));
        Platform_MemCopy(rec3 + 12, payload3.data, payload3.len);
        err = {};
        Check(Test_AppendRecord(path, rec3, rec3_len, &err));

        DocModel loaded3 = {};
        Model_Init(&loaded3, arena);
        DocFile file3 = {};
        err = {};
        Check(DocFile_Open(path, &file3, &loaded3, &err));
        Check(ErrorStatus_IsNone(&err));
        Check(file3.discarded_tail && file3.patch_count == 1 && file3.file_size == valid_size);
        DocFile_Close(&file3);
    }

    // 5b. Unknown plantaId is normalized to 0; ids never get reused.
    {
        DocModel model = {};
        Test_BuildSampleModel(arena, &model, false);
        String8 path = Test_Path(arena, "planta_invalid.cbor");
        err = {};
        Check(DocFile_WriteSnapshot(path, &model, &err));

        CborWriter w = {};
        CborWriter_Begin(arena, &w);
        CborWriter_Map(&w, 3);
        CborWriter_Text(&w, S("seq"));
        CborWriter_U64(&w, 1);
        CborWriter_Text(&w, S("project"));
        CborWriter_Map(&w, 1);
        CborWriter_Text(&w, S("edificios"));
        CborWriter_Array(&w, 1);
        CborWriter_Map(&w, 4);
        CborWriter_Text(&w, S("id")); CborWriter_U64(&w, 100);
        CborWriter_Text(&w, S("nombre")); CborWriter_Text(&w, S("Edificio nuevo"));
        CborWriter_Text(&w, S("plantas")); CborWriter_Array(&w, 0);
        CborWriter_Text(&w, S("bloques")); CborWriter_Array(&w, 1);
        CborWriter_Map(&w, 3);
        CborWriter_Text(&w, S("id")); CborWriter_U64(&w, 101);
        CborWriter_Text(&w, S("nombre")); CborWriter_Text(&w, S("Bloque nuevo"));
        CborWriter_Text(&w, S("croquis")); CborWriter_Array(&w, 1);
        CborWriter_Map(&w, 6);
        CborWriter_Text(&w, S("id")); CborWriter_U64(&w, 102);
        CborWriter_Text(&w, S("nombre")); CborWriter_Text(&w, S("Croquis nuevo"));
        CborWriter_Text(&w, S("assetId")); CborWriter_U64(&w, 1);
        CborWriter_Text(&w, S("crop")); DocFile_WriteRect(&w, RectPx_Make(0, 0, 100, 100));
        CborWriter_Text(&w, S("plantaId")); CborWriter_U64(&w, 999);
        CborWriter_Text(&w, S("piezas")); CborWriter_Array(&w, 0);
        CborWriter_Text(&w, S("assets_added")); CborWriter_Array(&w, 0);
        String8 payload = CborWriter_End(&w);
        USize rec_len = 12 + payload.len;
        U8 *rec = PushArray(arena, U8, rec_len);
        DocFile_WriteRecordHeader(rec, 1, (U32)payload.len, Crc32_Compute(payload.data, payload.len));
        Platform_MemCopy(rec + 12, payload.data, payload.len);
        err = {};
        Check(Test_AppendRecord(path, rec, rec_len, &err));

        DocModel loaded = {};
        Model_Init(&loaded, arena);
        DocFile f = {};
        err = {};
        Check(DocFile_Open(path, &f, &loaded, &err));
        Check(ErrorStatus_IsNone(&err));
        Check(!f.discarded_tail && f.patch_count == 1 && f.last_seq == 1);
        Check(loaded.proyecto.edificio_count == 1);
        if(loaded.proyecto.edificio_count == 1)
        {
            Croquis *c = &loaded.proyecto.edificios[0].bloques[0].croquis[0];
            Check(c->planta_id == 0);
            Check(!c->has_cue);
            Check(c->id == 102);
        }
        Check(loaded.next_id == 103);
        // Previous base ids (<= 8) are still remembered even though the patch replaced the project.
        Check(Model_AllocId(&loaded) == 103);
        DocFile_Close(&f);
    }

    // ShouldCompact thresholds.
    {
        DocFile fake = {};
        fake.base_size = 1000;
        fake.patch_count = 1;
        fake.patches_bytes = 399;
        Check(!DocFile_ShouldCompact(&fake));
        fake.patches_bytes = 400;
        Check(DocFile_ShouldCompact(&fake));
        fake.patches_bytes = 0;
        fake.base_size = 1000000;
        fake.patch_count = 100;
        Check(!DocFile_ShouldCompact(&fake));
        fake.patch_count = 101;
        Check(DocFile_ShouldCompact(&fake));
    }

    // 6. Compaction drops dead assets and patches; file stays appendable.
    {
        DocModel model = {};
        Test_BuildSampleModel(arena, &model, true);
        String8 path = Test_Path(arena, "compact.cbor");
        err = {};
        Check(DocFile_WriteSnapshot(path, &model, &err));
        PlatformFileInfo info_before = {};
        Check(Platform_FileGetInfo(path, &info_before, &err));

        DocModel live = {};
        Model_Init(&live, arena);
        DocFile file = {};
        err = {};
        Check(DocFile_Open(path, &file, &live, &err));
        U64 next_id_before = live.next_id;
        Check(ModelStr512_Set(&live.proyecto.edificios[0].nombre, S("Compactado"), null));
        err = {};
        Check(DocFile_AppendPatch(&file, &live, &err));
        Check(file.patch_count == 1);
        U64 size_with_patch = file.file_size;
        Check(size_with_patch > info_before.size);

        err = {};
        Check(DocFile_Compact(&file, &live, &err));
        Check(ErrorStatus_IsNone(&err));
        Check(live.asset_count == 1);
        Check(live.assets[0].id == 1);
        Check(live.next_id == next_id_before);
        Check(file.patch_count == 0 && file.last_seq == 0 && file.patches_bytes == 0);
        Check(file.base_size == file.file_size);
        Check(file.assets_in_file == 1 && !file.discarded_tail && file.has_handle);
        PlatformFileInfo info_after = {};
        Check(Platform_FileGetInfo(path, &info_after, &err));
        Check(info_after.size == file.file_size);
        Check(info_after.size < size_with_patch);

        // Raw file is exactly header + one base record.
        U8 *raw = null;
        USize raw_size = 0;
        Check(Test_LoadFileBytes(arena, path, &raw, &raw_size, &err));
        Check(raw_size == info_after.size);
        U32 base_payload_size = DocFile_ReadU32LE(raw + 12);
        Check((USize)8 + 12 + (USize)base_payload_size == raw_size);

        // Reopen and verify GC persisted.
        DocFile_Close(&file);
        DocModel reopened = {};
        Model_Init(&reopened, arena);
        DocFile rf = {};
        err = {};
        Check(DocFile_Open(path, &rf, &reopened, &err));
        Check(ErrorStatus_IsNone(&err));
        Check(reopened.asset_count == 1);
        Check(String8_Equal(ModelStr512_View(&reopened.proyecto.edificios[0].nombre), S("Compactado")));
        Check(rf.patch_count == 0 && rf.last_seq == 0);
        DocFile_Close(&rf);

        // Append after compaction starts at seq 1.
        DocModel live2 = {};
        Model_Init(&live2, arena);
        DocFile file2 = {};
        err = {};
        Check(DocFile_Open(path, &file2, &live2, &err));
        Check(ErrorStatus_IsNone(&err));
        Check(ModelStr512_Set(&live2.proyecto.edificios[0].nombre, S("Post compact"), null));
        err = {};
        Check(DocFile_AppendPatch(&file2, &live2, &err));
        Check(ErrorStatus_IsNone(&err));
        Check(file2.patch_count == 1 && file2.last_seq == 1);
        DocFile_Close(&file2);

        DocModel reopened2 = {};
        Model_Init(&reopened2, arena);
        DocFile rf2 = {};
        err = {};
        Check(DocFile_Open(path, &rf2, &reopened2, &err));
        Check(ErrorStatus_IsNone(&err));
        Test_CheckModelsEqual(&reopened2, &live2);
        DocFile_Close(&rf2);
    }

    // 7. Auto compaction threshold after append.
    {
        DocModel tiny = {};
        Model_Init(&tiny, arena);
        String8 path = Test_Path(arena, "autocompact.cbor");
        err = {};
        Check(DocFile_WriteSnapshot(path, &tiny, &err));

        DocModel live = {};
        Model_Init(&live, arena);
        DocFile file = {};
        err = {};
        Check(DocFile_Open(path, &file, &live, &err));
        U64 base_size = file.base_size;
        Model_AddEdificio(&live, Model_AllocId(&live), S("Un edificio con nombre largo para forzar compactacion"));
        err = {};
        Check(DocFile_AppendPatch(&file, &live, &err));
        Check(ErrorStatus_IsNone(&err));
        Check(file.patch_count == 0 && file.last_seq == 0 && file.patches_bytes == 0);
        Check(file.base_size == file.file_size && file.base_size > 0);
        Check(!DocFile_ShouldCompact(&file));
        (void)base_size;
        DocFile_Close(&file);

        DocModel reopened = {};
        Model_Init(&reopened, arena);
        DocFile rf = {};
        err = {};
        Check(DocFile_Open(path, &rf, &reopened, &err));
        Check(ErrorStatus_IsNone(&err));
        Check(reopened.proyecto.edificio_count == 1);
        Check(String8_Equal(ModelStr512_View(&reopened.proyecto.edificios[0].nombre), S("Un edificio con nombre largo para forzar compactacion")));
        DocFile_Close(&rf);
    }

    // 8. External modification detection.
    {
        DocModel model = {};
        Test_BuildSampleModel(arena, &model, false);
        String8 path = Test_Path(arena, "external.cbor");
        err = {};
        Check(DocFile_WriteSnapshot(path, &model, &err));
        DocModel live = {};
        Model_Init(&live, arena);
        DocFile file = {};
        err = {};
        Check(DocFile_Open(path, &file, &live, &err));

        // Mutate the file behind DocFile's back via its existing handle.
        const char *garbage = "EXTERNAL";
        err = {};
        Check(Platform_FileWrite(&file.handle, garbage, 8, &err));
        Check(Platform_FileFlush(&file.handle, &err));

        Check(ModelStr512_Set(&live.proyecto.edificios[0].nombre, S("No debe guardarse"), null));
        err = {};
        Check(!DocFile_AppendPatch(&file, &live, &err));
        Check(err.code == ErrorCode_File_Modified);
        Check(file.patch_count == 0 && file.last_seq == 0);

        err = {};
        Check(!DocFile_Compact(&file, &live, &err));
        Check(err.code == ErrorCode_File_Modified);
        DocFile_Close(&file);
    }

    // Clean up temporary document files (the directory is removed after autosave tests).
    {
        const char *files[] = {
            "snapshot.cbor", "append.cbor", "recover.cbor", "recover_trunc.cbor",
            "recover_crc.cbor", "recover_short.cbor", "garbage.cbor", "header_only.cbor",
            "snapshot_badkind.cbor", "badkind.cbor", "base_badcrc.cbor", "base_missing_asset.cbor",
            "seq.cbor", "planta_invalid.cbor", "compact.cbor", "autocompact.cbor", "external.cbor",
        };
        for(USize i = 0; i < ArrayCount(files); i += 1)
        {
            String8 p = Test_Path(arena, files[i]);
            ErrorStatus ignored = {};
            Platform_FileDelete(p, &ignored);
        }
    }

    ArenaTemp_End(&mark);
}

//
// Autosave tests (simulated clock)
//

function void
TestAutosave(Arena *arena)
{
    ArenaTemp mark = ArenaTemp_Begin(arena);
    ErrorStatus err = {};

    // Pure timer state machine.
    {
        AutosaveState s = {};
        Autosave_Init(&s);
        Check(s.state == DocSaveState_Saved && !Autosave_IsPending(&s));

        Autosave_MarkDirty(&s, 1000);
        Check(s.state == DocSaveState_Dirty);
        Check(s.dirty_since_ms == 1000 && s.last_edit_ms == 1000 && s.next_save_ms == 6000);
        Check(Autosave_IsPending(&s));
        Check(!Autosave_CanWriteNow(&s, 5999));
        Check(Autosave_CanWriteNow(&s, 6000));

        // Debounce: recent edit defers the 5 s tick until 280 ms of quiet.
        Autosave_MarkDirty(&s, 5900);
        Check(s.last_edit_ms == 5900 && s.dirty_since_ms == 1000 && s.next_save_ms == 6000);
        Check(!Autosave_CanWriteNow(&s, 6000));
        Check(!Autosave_CanWriteNow(&s, 6179));
        Check(Autosave_CanWriteNow(&s, 6180));

        // Max dirty time: continuous edits every 100 ms still force a write at 10 s.
        AutosaveState s2 = {};
        Autosave_Init(&s2);
        Autosave_MarkDirty(&s2, 0);
        for(U64 t = 100; t <= 9900; t += 100)
        {
            Autosave_MarkDirty(&s2, t);
        }
        Check(s2.dirty_since_ms == 0 && s2.last_edit_ms == 9900 && s2.next_save_ms == 5000);
        Check(!Autosave_CanWriteNow(&s2, 9999));
        Check(Autosave_CanWriteNow(&s2, 10000));
    }

    // Next-deadline helper matches the can-write conditions.
    {
        AutosaveState s = {};
        Autosave_Init(&s);
        Check(Autosave_NextDeadlineMs(&s) == 0);

        Autosave_MarkDirty(&s, 1000);
        // next_save = 6000, debounce = 1280, max dirty = 11000.
        Check(Autosave_NextDeadlineMs(&s) == 6000);

        Autosave_MarkDirty(&s, 5900);
        // debounce = 6180 defers the write past the 5 s tick.
        Check(Autosave_NextDeadlineMs(&s) == 6180);
        Check(!Autosave_CanWriteNow(&s, 6179));
        Check(Autosave_CanWriteNow(&s, 6180));

        Autosave_MarkDirty(&s, 10900);
        // max dirty at 11000 beats the 280 ms debounce (11180).
        Check(Autosave_NextDeadlineMs(&s) == 11000);

        s.state = DocSaveState_Error;
        s.next_save_ms = 15000;
        Check(Autosave_NextDeadlineMs(&s) == 15000);

        Autosave_MarkSaved(&s);
        Check(Autosave_NextDeadlineMs(&s) == 0);
    }

    // Runtime settings: custom debounce/interval/max dirty and disabled mode.
    {
        AutosaveState s = {};
        Autosave_Init(&s);
        AutosaveSettings cfg = {};
        cfg.debounce_ms = 50;
        cfg.interval_ms = 100;
        cfg.max_dirty_ms = 200;
        Autosave_SetSettings(&s, &cfg);
        Check(Autosave_AutoEnabled(&s));

        Autosave_MarkDirty(&s, 1000);
        Check(s.next_save_ms == 1100);
        Check(Autosave_NextDeadlineMs(&s) == 1100);
        Check(!Autosave_CanWriteNow(&s, 1099));
        Check(Autosave_CanWriteNow(&s, 1100));

        cfg.disabled = true;
        Autosave_SetSettings(&s, &cfg);
        Check(!Autosave_AutoEnabled(&s));
        Check(Autosave_NextDeadlineMs(&s) == 0);
        Check(!Autosave_CanWriteNow(&s, 100000));

        AutosaveState s_disabled = {};
        Autosave_Init(&s_disabled);
        Autosave_SetSettings(&s_disabled, &cfg);
        Autosave_MarkDirty(&s_disabled, 1000);
        Check(s_disabled.state == DocSaveState_Dirty);
        Check(s_disabled.next_save_ms == 0);
        Check(Autosave_NextDeadlineMs(&s_disabled) == 0);
        Check(!Autosave_CanWriteNow(&s_disabled, 100000));
    }

    // File-backed update, debounce, flush, manual save/compact and reopen.
    {
        DocModel model = {};
        Test_BuildSampleModel(arena, &model, false);
        String8 path = Test_Path(arena, "autosave.cbor");
        err = {};
        Check(DocFile_WriteSnapshot(path, &model, &err));

        DocModel live = {};
        Model_Init(&live, arena);
        DocFile file = {};
        err = {};
        Check(DocFile_Open(path, &file, &live, &err));
        AutosaveState save = {};
        Autosave_Init(&save);

        Check(ModelStr512_Set(&live.proyecto.edificios[0].nombre, S("Auto 1"), null));
        Autosave_MarkDirty(&save, 1000);
        err = {};
        Check(Autosave_Update(&save, &file, &live, 5999, &err));
        Check(save.state == DocSaveState_Dirty && file.patch_count == 0);
        err = {};
        Check(Autosave_Update(&save, &file, &live, 6000, &err));
        Check(save.state == DocSaveState_Saved && !Autosave_IsPending(&save));
        Check(save.dirty_since_ms == 0 && save.next_save_ms == 0 && ErrorStatus_IsNone(&save.save_error));
        Check(file.patch_count == 1 && file.last_seq == 1);

        // Debounce keeps deferring after an edit just before the 5 s tick (12000 + 5000 = 17000).
        Check(ModelStr512_Set(&live.proyecto.edificios[0].nombre, S("Auto 2"), null));
        Autosave_MarkDirty(&save, 12000);
        Autosave_MarkDirty(&save, 16900);
        err = {};
        Check(Autosave_Update(&save, &file, &live, 17000, &err));
        Check(save.state == DocSaveState_Dirty && file.patch_count == 1);
        err = {};
        Check(Autosave_Update(&save, &file, &live, 17180, &err));
        Check(save.state == DocSaveState_Saved && file.patch_count == 2);

        // Immediate flush ignores timers (tab switch/close/focus loss).
        Check(ModelStr512_Set(&live.proyecto.edificios[0].nombre, S("Auto 3"), null));
        Autosave_MarkDirty(&save, 20000);
        err = {};
        Check(Autosave_Flush(&save, &file, &live, 20010, &err));
        Check(save.state == DocSaveState_Saved && file.patch_count == 3 && file.last_seq == 3);

        // Manual save always compacts, even when clean.
        Check(ModelStr512_Set(&live.proyecto.edificios[0].nombre, S("Auto 4"), null));
        Autosave_MarkDirty(&save, 21000);
        err = {};
        Check(Autosave_ManualSave(&save, &file, &live, 21010, &err));
        Check(save.state == DocSaveState_Saved && ErrorStatus_IsNone(&err));
        Check(file.patch_count == 0 && file.last_seq == 0 && file.patches_bytes == 0);
        Check(file.base_size == file.file_size);
        err = {};
        Check(Autosave_ManualSave(&save, &file, &live, 21020, &err));
        Check(save.state == DocSaveState_Saved && file.patch_count == 0);
        DocFile_Close(&file);

        DocModel reopened = {};
        Model_Init(&reopened, arena);
        DocFile rf = {};
        err = {};
        Check(DocFile_Open(path, &rf, &reopened, &err));
        Check(ErrorStatus_IsNone(&err));
        Test_CheckModelsEqual(&reopened, &live);
        Check(rf.patch_count == 0 && rf.last_seq == 0);
        DocFile_Close(&rf);
    }

    // Write errors keep pending state and retry scheduling.
    {
        DocModel model = {};
        Test_BuildSampleModel(arena, &model, false);
        String8 path = Test_Path(arena, "autosave_error.cbor");
        err = {};
        Check(DocFile_WriteSnapshot(path, &model, &err));
        DocModel live = {};
        Model_Init(&live, arena);
        DocFile file = {};
        err = {};
        Check(DocFile_Open(path, &file, &live, &err));
        AutosaveState save = {};
        Autosave_Init(&save);

        Check(ModelStr512_Set(&live.proyecto.edificios[0].nombre, S("No guardado"), null));
        Autosave_MarkDirty(&save, 0);

        // Simulate an external mutation through the open handle.
        err = {};
        Check(Platform_FileWrite(&file.handle, "EXT", 3, &err));
        Check(Platform_FileFlush(&file.handle, &err));

        err = {};
        Check(!Autosave_Update(&save, &file, &live, 6000, &err));
        Check(save.state == DocSaveState_Error && !ErrorStatus_IsNone(&save.save_error));
        Check(!ErrorStatus_IsNone(&err));
        Check(Autosave_IsPending(&save));
        Check(save.dirty_since_ms == 0 && save.last_edit_ms == 0);
        Check(save.next_save_ms == 11000);
        Check(file.patch_count == 0);

        // Further edits keep the error state and preserve the original dirty start.
        Autosave_MarkDirty(&save, 7000);
        Check(save.state == DocSaveState_Error && save.dirty_since_ms == 0 && save.last_edit_ms == 7000);
        err = {};
        Check(!Autosave_Flush(&save, &file, &live, 7100, &err));
        Check(save.state == DocSaveState_Error && save.next_save_ms == 12100);
        Check(file.patch_count == 0);
        err = {};
        Check(!Autosave_ManualSave(&save, &file, &live, 7200, &err));
        Check(save.state == DocSaveState_Error && save.next_save_ms == 12200);
        Check(file.patch_count == 0);
        DocFile_Close(&file);
    }

    // Two documents autosave independently.
    {
        DocModel model_a = {};
        Test_BuildSampleModel(arena, &model_a, false);
        String8 path_a = Test_Path(arena, "autosave_a.cbor");
        err = {};
        Check(DocFile_WriteSnapshot(path_a, &model_a, &err));
        DocModel model_b = {};
        Test_BuildSampleModel(arena, &model_b, false);
        String8 path_b = Test_Path(arena, "autosave_b.cbor");
        err = {};
        Check(DocFile_WriteSnapshot(path_b, &model_b, &err));

        DocModel live_a = {};
        Model_Init(&live_a, arena);
        DocFile file_a = {};
        err = {};
        Check(DocFile_Open(path_a, &file_a, &live_a, &err));
        AutosaveState save_a = {};
        Autosave_Init(&save_a);

        DocModel live_b = {};
        Model_Init(&live_b, arena);
        DocFile file_b = {};
        err = {};
        Check(DocFile_Open(path_b, &file_b, &live_b, &err));
        AutosaveState save_b = {};
        Autosave_Init(&save_b);

        Check(ModelStr512_Set(&live_a.proyecto.edificios[0].nombre, S("Doc A"), null));
        Autosave_MarkDirty(&save_a, 0);
        Check(ModelStr512_Set(&live_b.proyecto.edificios[0].nombre, S("Doc B"), null));
        Autosave_MarkDirty(&save_b, 1000);

        err = {};
        Check(Autosave_Update(&save_a, &file_a, &live_a, 5000, &err));
        Check(Autosave_Update(&save_b, &file_b, &live_b, 5000, &err));
        Check(save_a.state == DocSaveState_Saved && file_a.patch_count == 1);
        Check(save_b.state == DocSaveState_Dirty && file_b.patch_count == 0);

        err = {};
        Check(Autosave_Update(&save_a, &file_a, &live_a, 6000, &err));
        Check(Autosave_Update(&save_b, &file_b, &live_b, 6000, &err));
        Check(save_a.state == DocSaveState_Saved && file_a.patch_count == 1);
        Check(save_b.state == DocSaveState_Saved && file_b.patch_count == 1);

        DocFile_Close(&file_a);
        DocFile_Close(&file_b);

        DocModel reopened_a = {};
        Model_Init(&reopened_a, arena);
        DocFile rf_a = {};
        err = {};
        Check(DocFile_Open(path_a, &rf_a, &reopened_a, &err));
        Check(String8_Equal(ModelStr512_View(&reopened_a.proyecto.edificios[0].nombre), S("Doc A")));
        DocFile_Close(&rf_a);

        DocModel reopened_b = {};
        Model_Init(&reopened_b, arena);
        DocFile rf_b = {};
        err = {};
        Check(DocFile_Open(path_b, &rf_b, &reopened_b, &err));
        Check(String8_Equal(ModelStr512_View(&reopened_b.proyecto.edificios[0].nombre), S("Doc B")));
        DocFile_Close(&rf_b);
    }

    // Disabled autosave: Update/Flush never write; ManualSave still writes.
    {
        DocModel model = {};
        Test_BuildSampleModel(arena, &model, false);
        String8 path = Test_Path(arena, "autosave_disabled.cbor");
        err = {};
        Check(DocFile_WriteSnapshot(path, &model, &err));

        DocModel live = {};
        Model_Init(&live, arena);
        DocFile file = {};
        err = {};
        Check(DocFile_Open(path, &file, &live, &err));

        AutosaveState save = {};
        Autosave_Init(&save);
        AutosaveSettings cfg = {};
        cfg.disabled = true;
        Autosave_SetSettings(&save, &cfg);

        Check(ModelStr512_Set(&live.proyecto.edificios[0].nombre, S("Auto off"), null));
        Autosave_MarkDirty(&save, 1000);
        Check(save.state == DocSaveState_Dirty && Autosave_IsPending(&save));
        Check(save.next_save_ms == 0);

        err = {};
        Check(Autosave_Update(&save, &file, &live, 5000, &err));
        Check(save.state == DocSaveState_Dirty && file.patch_count == 0);
        Check(Autosave_Update(&save, &file, &live, 100000, &err));
        Check(save.state == DocSaveState_Dirty && file.patch_count == 0);

        err = {};
        Check(Autosave_Flush(&save, &file, &live, 100000, &err));
        Check(save.state == DocSaveState_Dirty && file.patch_count == 0);

        err = {};
        Check(Autosave_ManualSave(&save, &file, &live, 100100, &err));
        Check(save.state == DocSaveState_Saved && ErrorStatus_IsNone(&err));
        DocFile_Close(&file);

        DocModel reopened = {};
        Model_Init(&reopened, arena);
        DocFile rf = {};
        err = {};
        Check(DocFile_Open(path, &rf, &reopened, &err));
        Check(String8_Equal(ModelStr512_View(&reopened.proyecto.edificios[0].nombre), S("Auto off")));
        DocFile_Close(&rf);
    }

    // Autosave tick with automatic compaction threshold.
    {
        DocModel tiny = {};
        Model_Init(&tiny, arena);
        String8 path = Test_Path(arena, "autosave_tiny.cbor");
        err = {};
        Check(DocFile_WriteSnapshot(path, &tiny, &err));
        DocModel live = {};
        Model_Init(&live, arena);
        DocFile file = {};
        err = {};
        Check(DocFile_Open(path, &file, &live, &err));
        AutosaveState save = {};
        Autosave_Init(&save);

        Model_AddEdificio(&live, Model_AllocId(&live), S("Edificio con nombre suficientemente largo para compactar"));
        Autosave_MarkDirty(&save, 0);
        err = {};
        Check(Autosave_Update(&save, &file, &live, 5000, &err));
        Check(save.state == DocSaveState_Saved && ErrorStatus_IsNone(&err));
        Check(file.patch_count == 0 && file.last_seq == 0 && file.base_size == file.file_size);
        DocFile_Close(&file);

        DocModel reopened = {};
        Model_Init(&reopened, arena);
        DocFile rf = {};
        err = {};
        Check(DocFile_Open(path, &rf, &reopened, &err));
        Check(reopened.proyecto.edificio_count == 1);
        Check(String8_Equal(ModelStr512_View(&reopened.proyecto.edificios[0].nombre),
                            S("Edificio con nombre suficientemente largo para compactar")));
        DocFile_Close(&rf);
    }

    // Clean up autosave temporary files.
    {
        const char *files[] = {
            "autosave.cbor", "autosave_error.cbor", "autosave_a.cbor", "autosave_b.cbor",
            "autosave_tiny.cbor", "autosave_disabled.cbor",
        };
        for(USize i = 0; i < ArrayCount(files); i += 1)
        {
            String8 p = Test_Path(arena, files[i]);
            ErrorStatus ignored = {};
            Platform_FileDelete(p, &ignored);
        }
        RemoveDirectoryA("BUILD.out\\contador_test_tmp");
    }

    ArenaTemp_End(&mark);
}

function B8
Test_TextContains(String8 text, const char *needle)
{
    USize needle_len = String8_CStringLength(needle);
    if(needle_len == 0) return true;
    if(needle_len > text.len) return false;
    for(USize i = 0; i + needle_len <= text.len; i += 1)
    {
        B8 match = true;
        for(USize j = 0; j < needle_len; j += 1)
        {
            if(text.data[i + j] != (U8)needle[j])
            {
                match = false;
                break;
            }
        }
        if(match) return true;
    }
    return false;
}

function B8
Test_WriteText(String8 path, const char *text)
{
    ErrorStatus err = {};
    USize len = String8_CStringLength(text);
    return Platform_FileWriteAtomic(path, text, len, &err) && ErrorStatus_IsNone(&err);
}

function B8
Test_ReadText(Arena *arena, String8 path, String8 *out)
{
    File file = {};
    ErrorStatus err = {};
    if(!Platform_FileLoad(arena, path, &file, &err)) return false;
    out->data = file.content;
    out->len = file.size;
    return true;
}

function void
TestSettings(Arena *arena)
{
    ArenaTemp mark = ArenaTemp_Begin(arena);
    CreateDirectoryA("BUILD.out\\contador_test_tmp", NULL);

    // Missing config -> defaults; saving creates a documented default file.
    {
        String8 path = Test_Path(arena, "config_missing.json");
        ErrorStatus ignored = {};
        Platform_FileDelete(path, &ignored);

        AppSettings settings = {};
        ArenaTemp scratch_mark = ArenaTemp_Begin(arena);
        Settings_Load(&settings, path, arena);
        ArenaTemp_End(&scratch_mark);
        Check(settings.config_missing && !settings.config_malformed);
        Check(settings.theme == AppTheme_Light);
        Check(!settings.autosave.disabled);
        Check(settings.autosave.debounce_ms == AUTOSAVE_DEBOUNCE_MS);
        Check(settings.autosave.interval_ms == AUTOSAVE_INTERVAL_MS);
        Check(settings.autosave.max_dirty_ms == AUTOSAVE_MAX_DIRTY_MS);
        Check(strcmp(settings.path, "BUILD.out\\contador_test_tmp\\config_missing.json") == 0);

        ErrorStatus err = {};
        Check(Settings_Save(&settings, &err));
        Check(ErrorStatus_IsNone(&err));
        Check(!settings.config_missing && !settings.config_malformed);

        ArenaTemp read_mark = ArenaTemp_Begin(arena);
        String8 text = {};
        Check(Test_ReadText(arena, path, &text));
        Check(Test_TextContains(text, "\"theme\": \"light\""));
        Check(Test_TextContains(text, "\"enabled\": true"));
        Check(Test_TextContains(text, "\"debounce_ms\": 280"));
        Check(Test_TextContains(text, "\"interval_ms\": 5000"));
        Check(Test_TextContains(text, "\"max_dirty_ms\": 10000"));
        ArenaTemp_End(&read_mark);

        AppSettings reloaded = {};
        Settings_Load(&reloaded, path, arena);
        Check(!reloaded.config_missing && !reloaded.config_malformed);
        Check(reloaded.theme == AppTheme_Light && reloaded.autosave.debounce_ms == 280);
    }

    // Valid config applies known fields; saving updates them and preserves
    // unknown keys and their order.
    {
        String8 path = Test_Path(arena, "config_custom.json");
        const char *initial =
            "{\n"
            "  \"unknown_top\": [1, 2],\n"
            "  \"theme\": \"dark\",\n"
            "  \"autosave\": {\n"
            "    \"enabled\": false,\n"
            "    \"debounce_ms\": 123,\n"
            "    \"interval_ms\": 456,\n"
            "    \"max_dirty_ms\": 789,\n"
            "    \"unknown_auto\": \"keep\"\n"
            "  }\n"
            "}\n";
        Check(Test_WriteText(path, initial));

        AppSettings settings = {};
        Settings_Load(&settings, path, arena);
        Check(!settings.config_missing && !settings.config_malformed);
        Check(settings.theme == AppTheme_Dark);
        Check(settings.autosave.disabled);
        Check(settings.autosave.debounce_ms == 123);
        Check(settings.autosave.interval_ms == 456);
        Check(settings.autosave.max_dirty_ms == 789);

        settings.theme = AppTheme_Auto;
        settings.autosave.disabled = false;
        settings.autosave.debounce_ms = 321;
        ErrorStatus err = {};
        Check(Settings_Save(&settings, &err));
        Check(ErrorStatus_IsNone(&err));

        ArenaTemp read_mark = ArenaTemp_Begin(arena);
        String8 text = {};
        Check(Test_ReadText(arena, path, &text));
        Check(Test_TextContains(text, "\"unknown_top\""));
        Check(Test_TextContains(text, "\"unknown_auto\""));
        Check(Test_TextContains(text, "\"theme\": \"auto\""));
        Check(Test_TextContains(text, "\"enabled\": true"));
        Check(Test_TextContains(text, "\"debounce_ms\": 321"));
        Check(Test_TextContains(text, "\"interval_ms\": 456"));
        Check(Test_TextContains(text, "\"max_dirty_ms\": 789"));
        const U8 *a = (const U8 *)strstr((const char *)text.data, "unknown_top");
        const U8 *b = (const U8 *)strstr((const char *)text.data, "\"theme\"");
        const U8 *c = (const U8 *)strstr((const char *)text.data, "\"autosave\"");
        Check(a && b && c && a < b && b < c);
        ArenaTemp_End(&read_mark);

        AppSettings reloaded = {};
        Settings_Load(&reloaded, path, arena);
        Check(!reloaded.config_malformed);
        Check(reloaded.theme == AppTheme_Auto && !reloaded.autosave.disabled);
        Check(reloaded.autosave.debounce_ms == 321);
    }

    // Invalid field values fall back individually without marking the file
    // malformed.
    {
        String8 path = Test_Path(arena, "config_invalid.json");
        const char *initial =
            "{\n"
            "  \"theme\": \"purple\",\n"
            "  \"autosave\": {\n"
            "    \"enabled\": \"yes\",\n"
            "    \"debounce_ms\": 0,\n"
            "    \"interval_ms\": 5000,\n"
            "    \"max_dirty_ms\": 99999999\n"
            "  },\n"
            "  \"x\": 1\n"
            "}\n";
        Check(Test_WriteText(path, initial));

        AppSettings settings = {};
        Settings_Load(&settings, path, arena);
        Check(!settings.config_missing && !settings.config_malformed);
        Check(settings.theme == AppTheme_Light);
        Check(settings.autosave.disabled == false);
        Check(settings.autosave.debounce_ms == AUTOSAVE_DEBOUNCE_MS);
        Check(settings.autosave.interval_ms == 5000);
        Check(settings.autosave.max_dirty_ms == AUTOSAVE_MAX_DIRTY_MS);
    }

    // Malformed JSON uses defaults and is never overwritten.
    {
        String8 path = Test_Path(arena, "config_broken.json");
        const char *broken = "{\"theme\": \"dark\",";
        Check(Test_WriteText(path, broken));

        AppSettings settings = {};
        Settings_Load(&settings, path, arena);
        Check(!settings.config_missing && settings.config_malformed);
        Check(settings.theme == AppTheme_Light);

        ErrorStatus err = {};
        Check(!Settings_Save(&settings, &err));
        Check(err.code == ErrorCode_Settings_Corrupt);

        ArenaTemp read_mark = ArenaTemp_Begin(arena);
        String8 text = {};
        Check(Test_ReadText(arena, path, &text));
        Check(text.len == String8_CStringLength(broken));
        Check(strncmp((const char *)text.data, broken, text.len) == 0);
        ArenaTemp_End(&read_mark);
    }

    // Clean up settings fixtures (TestAutosave removes the directory later).
    {
        const char *files[] = {
            "config_missing.json", "config_custom.json",
            "config_invalid.json", "config_broken.json",
        };
        for(USize i = 0; i < ArrayCount(files); i += 1)
        {
            String8 p = Test_Path(arena, files[i]);
            ErrorStatus ignored = {};
            Platform_FileDelete(p, &ignored);
        }
    }

    ArenaTemp_End(&mark);
}

int
main(void)
{
    Arena arena = Arena_Alloc(Mebibyte(32), 8);

    TestCborAndCrc(&arena);
    TestModel(&arena);
    TestImages(&arena);
    TestDocFile(&arena);
    TestSettings(&arena);
    TestAutosave(&arena);

    Arena_Release(&arena);

    printf("contador_test: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
