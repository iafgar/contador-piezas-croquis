#pragma once

// Sketch canvas, toolbar, overlay badge and plant minimap (hito 6-7).

#include "app.h"

global_var U64 g_ui_canvas_doc_id = 0;

function Vec2F32
UiCanvas_ClampLocal(Vec2F32 p, const Croquis *croquis)
{
    if(!croquis) return p;
    return V2(Clamp(0.0f, p.x, (F32)MaxS32(0, croquis->crop.w)),
              Clamp(0.0f, p.y, (F32)MaxS32(0, croquis->crop.h)));
}

function void
UiCanvas_EnsureTexture(ContadorApp *app, Doc *doc, U64 asset_id, U64 now_ms)
{
    if(!doc || asset_id == 0) return;
    if(Contador_TextureLookup(doc, asset_id)) return;
    ErrorStatus err = {};
    if(Contador_TextureEnsure(doc, asset_id, &err)) return;
    if(!doc->textures.warned_error)
    {
        doc->textures.warned_error = true;
        Contador_ToastError(app, "No se pudo cargar una imagen", &err, now_ms);
    }
}

function void
UiCanvas_DrawKeyLabel(R_DrawList *dl, F32 cx, F32 cy, String8 text, B8 complete)
{
    if(text.len == 0) return;
    Font *font = UI_FontAtSize(g_ui.font_atlas, 11);
    if(!font) return;
    Vec2F32 measured = TT_FontMeasureText(font, text);
    F32 w = measured.x + 12.0f;
    F32 h = 18.0f;
    Rng2F32 pill = Rng2F32_FromXYWH(cx - w * 0.5f, cy - h * 0.5f, w, h);
    R_PushRoundRect(dl, pill, 4.0f, V4(0.04f, 0.07f, 0.13f, 0.88f));
    R_PushRect(dl, Rng2F32_FromXYWH(pill.p0.x + 4.0f, pill.p0.y, Max(0.0f, w - 8.0f), 1.0f),
               complete ? Theme_Alpha(Theme_Accent, 0.75f) : Theme_Alpha(Theme_Danger, 0.75f));
    F32 baseline = pill.p0.y + (h + (font->ascent - font->descent)) * 0.5f - 1.0f;
    F32 tw = Min(measured.x, w - 6.0f);
    R_PushTextClipped(dl, font, pill.p0.x + 6.0f, baseline, text, w - 10.0f,
                      complete ? Theme_Accent : Theme_Danger);
    (void)tw;
}

function void
UiCanvas_DrawPiece(R_DrawList *dl, const Croquis *croquis, const Pieza *pieza, Rng2F32 rect,
                   UI_View2D view, B8 selected)
{
    if(!croquis || !pieza || pieza->polygon_count < 2 || !pieza->polygon) return;
    B8 complete = Pieza_HasRequired(pieza);

    Vec4F32 fill = complete ? V4(0.22f, 0.74f, 0.97f, 0.10f) : V4(0.98f, 0.44f, 0.52f, 0.11f);
    Vec4F32 border = complete ? Theme_Accent : Theme_Danger;
    if(selected)
    {
        border = complete ? V4(0.62f, 0.88f, 1.0f, 1.0f) : V4(1.0f, 0.82f, 0.86f, 1.0f);
    }
    else
    {
        border.a = 0.82f;
    }
    F32 thickness = selected ? 2.6f : 1.7f;

    if(pieza->polygon_count <= R_POLYGON_MAX_POINTS)
    {
        Vec2F32 pts[R_POLYGON_MAX_POINTS];
        for(U32 i = 0; i < pieza->polygon_count; i += 1)
        {
            pts[i] = UI_View2D_ToScreen(rect, view, pieza->polygon[i]);
        }
        R_PushPolygonFill(dl, pts, pieza->polygon_count, fill);
    }

    for(U32 i = 0; i < pieza->polygon_count; i += 1)
    {
        Vec2F32 a = UI_View2D_ToScreen(rect, view, pieza->polygon[i]);
        Vec2F32 b = UI_View2D_ToScreen(rect, view, pieza->polygon[(i + 1) % pieza->polygon_count]);
        R_PushLine(dl, a, b, thickness, border);
    }

    if(selected)
    {
        for(U32 i = 0; i < pieza->polygon_count; i += 1)
        {
            Vec2F32 p = UI_View2D_ToScreen(rect, view, pieza->polygon[i]);
            F32 s = 9.0f;
            Rng2F32 handle = Rng2F32_FromXYWH(Floor(p.x) - s * 0.5f, Floor(p.y) - s * 0.5f, s, s);
            R_PushRect(dl, Rng2F32_FromXYWH(handle.p0.x - 1.0f, handle.p0.y - 1.0f, s + 2.0f, s + 2.0f),
                       V4(0.05f, 0.52f, 0.72f, 1.0f));
            R_PushRect(dl, handle, V4(0.97f, 0.98f, 0.99f, 1.0f));
        }
    }

    String8 clave = Model_Trim(ModelStr256_View(&pieza->clave));
    if(clave.len > 0 && view.scale > 0.32f)
    {
        Vec2F32 c = Pieza_Centroid(pieza);
        Vec2F32 screen = UI_View2D_ToScreen(rect, view, c);
        UiCanvas_DrawKeyLabel(dl, screen.x, screen.y, clave, complete);
    }
}

function void
UiCanvas_Draw(R_DrawList *dl, UI_Box *box, Rng2F32 rect, Rng2F32 clip, void *user)
{
    (void)box;
    (void)user;
    R_SetClip(dl, clip);
    R_PushRect(dl, rect, Theme_Bg);

    ContadorApp *app = &g_capp;
    U32 doc_index = Contador_FindDocById(app, g_ui_canvas_doc_id);
    if(doc_index == CONTADOR_NO_DOC) return;
    Doc *doc = &app->docs[doc_index];
    Edificio *e = null;
    Bloque *b = null;
    Croquis *croquis = Contador_SelectedCroquis(doc, &e, &b);
    if(!croquis) return;
    F32 cw = (F32)MaxS32(1, croquis->crop.w);
    F32 ch = (F32)MaxS32(1, croquis->crop.h);
    UI_View2D view = doc->ui.view;
    if(!view.ready)
    {
        // Local fit for display during the frame the fit action is queued;
        // the persisted view catches up before the next build.
        UI_View2D_Fit(&view, rect, cw, ch, 56.0f);
    }
    if(view.scale <= 0.0001f) return;

    F32 dx = rect.p0.x + view.x;
    F32 dy = rect.p0.y + view.y;
    Rng2F32 page = Rng2F32_FromXYWH(dx, dy, cw * view.scale, ch * view.scale);
    R_PushRect(dl, page, Theme_Page);

    Asset *asset = Model_FindAsset(&doc->model, croquis->asset_id);
    R_Texture *tex = Contador_TextureLookup(doc, croquis->asset_id);
    if(asset && tex && asset->width && asset->height)
    {
        RectPx crop = RectPx_Clamp(croquis->crop, (S32)asset->width, (S32)asset->height);
        F32 aw = (F32)asset->width;
        F32 ah = (F32)asset->height;
        Rng2F32 uv = Rng2F32_FromXYWH((F32)crop.x / aw, (F32)crop.y / ah,
                                      (F32)crop.w / aw, (F32)crop.h / ah);
        R_PushImage(dl, tex, page, uv, V4(1.0f, 1.0f, 1.0f, 1.0f));
    }
    else
    {
        Font *font = UI_FontAtSize(g_ui.font_atlas, 13);
        if(font)
        {
            R_PushText(dl, font, rect.p0.x + 24.0f, rect.p0.y + 34.0f,
                       S("Cargando croquis…"), Theme_Muted);
        }
    }

    // Page border.
    Vec4F32 edge = V4(0.58f, 0.64f, 0.72f, 0.35f);
    R_PushRect(dl, Rng2F32_FromXYWH(page.p0.x, page.p0.y, Rng2F32_Width(page), 1.0f), edge);
    R_PushRect(dl, Rng2F32_FromXYWH(page.p0.x, page.p1.y - 1.0f, Rng2F32_Width(page), 1.0f), edge);
    R_PushRect(dl, Rng2F32_FromXYWH(page.p0.x, page.p0.y, 1.0f, Rng2F32_Height(page)), edge);
    R_PushRect(dl, Rng2F32_FromXYWH(page.p1.x - 1.0f, page.p0.y, 1.0f, Rng2F32_Height(page)), edge);

    Pieza *selected = null;
    for(U32 i = 0; i < croquis->pieza_count; i += 1)
    {
        if(croquis->piezas[i].id == doc->ui.sel_pieza) selected = &croquis->piezas[i];
        else UiCanvas_DrawPiece(dl, croquis, &croquis->piezas[i], rect, view, false);
    }
    if(selected) UiCanvas_DrawPiece(dl, croquis, selected, rect, view, true);

    if(doc->ui.tool == Tool_Polygon && doc->ui.drawing.count > 0)
    {
        DraftPolygon *draft = &doc->ui.drawing;
        Vec4F32 draft_color = Theme_Accent;
        Vec2F32 prev = {};
        for(U32 i = 0; i < draft->count; i += 1)
        {
            Vec2F32 p = UI_View2D_ToScreen(rect, view, draft->points[i]);
            if(i > 0) R_PushLine(dl, prev, p, 2.0f, draft_color);
            prev = p;
        }
        if(doc->ui.drawing_has_pointer)
        {
            Vec2F32 pointer = UI_View2D_ToScreen(rect, view, doc->ui.drawing_pointer);
            R_PushLine(dl, prev, pointer, 2.0f, Theme_Alpha(draft_color, 0.85f));
            if(draft->count >= 2)
            {
                Vec2F32 first = UI_View2D_ToScreen(rect, view, draft->points[0]);
                R_PushLine(dl, pointer, first, 1.0f, Theme_Alpha(draft_color, 0.45f));
            }
            Rng2F32 ph = Rng2F32_FromXYWH(pointer.x - 4.0f, pointer.y - 4.0f, 8.0f, 8.0f);
            R_PushRect(dl, ph, V4(0.05f, 0.52f, 0.72f, 1.0f));
            R_PushRect(dl, Rng2F32_FromXYWH(pointer.x - 3.0f, pointer.y - 3.0f, 6.0f, 6.0f),
                       V4(0.97f, 0.98f, 0.99f, 1.0f));
        }
        for(U32 i = 0; i < draft->count; i += 1)
        {
            Vec2F32 p = UI_View2D_ToScreen(rect, view, draft->points[i]);
            Rng2F32 h = Rng2F32_FromXYWH(Floor(p.x) - 4.0f, Floor(p.y) - 4.0f, 8.0f, 8.0f);
            R_PushRect(dl, h, V4(0.05f, 0.52f, 0.72f, 1.0f));
            R_PushRect(dl, Rng2F32_FromXYWH(h.p0.x + 1.0f, h.p0.y + 1.0f, 6.0f, 6.0f),
                       V4(0.97f, 0.98f, 0.99f, 1.0f));
        }
    }

    R_SetClip(dl, clip);
}

function void
UiCanvas_MinimapDraw(R_DrawList *dl, UI_Box *box, Rng2F32 rect, Rng2F32 clip, void *user)
{
    (void)user;
    ContadorApp *app = &g_capp;
    R_SetClip(dl, clip);
    R_PushRoundRect(dl, rect, box->corner_radius, Theme_Alpha(Theme_Bg, 0.55f));

    U32 doc_index = Contador_FindDocById(app, g_ui_canvas_doc_id);
    if(doc_index == CONTADOR_NO_DOC) return;
    Doc *doc = &app->docs[doc_index];
    Edificio *e = null;
    Bloque *b = null;
    Croquis *croquis = Contador_SelectedCroquis(doc, &e, &b);
    Font *font = UI_FontAtSize(g_ui.font_atlas, 11);
    if(!croquis || !e)
    {
        if(font) R_PushText(dl, font, rect.p0.x + 10.0f, rect.p0.y + 24.0f,
                            S("Sin planta asignada"), Theme_Muted);
        return;
    }
    Planta *planta = Edificio_FindPlanta(e, croquis->planta_id);
    if(!planta)
    {
        if(font) R_PushText(dl, font, rect.p0.x + 10.0f, rect.p0.y + 24.0f,
                            S("Sin planta asignada"), Theme_Muted);
        return;
    }
    Asset *asset = Model_FindAsset(&doc->model, planta->asset_id);
    R_Texture *tex = Contador_TextureLookup(doc, planta->asset_id);
    if(!asset || !tex || asset->width == 0 || asset->height == 0)
    {
        if(font) R_PushText(dl, font, rect.p0.x + 10.0f, rect.p0.y + 24.0f,
                            S("Sin imagen de planta"), Theme_Muted);
        return;
    }

    Rng2F32 inner = Rng2F32_Make(V2(rect.p0.x + 2.0f, rect.p0.y + 2.0f),
                                 V2(rect.p1.x - 2.0f, rect.p1.y - 2.0f));
    F32 scale = 1.0f;
    Rng2F32 page = UI_RectContain(inner, (F32)asset->width, (F32)asset->height, &scale);
    R_PushRect(dl, page, Theme_Page);
    Rng2F32 uv = Rng2F32_FromXYWH(0.0f, 0.0f, 1.0f, 1.0f);
    R_PushImage(dl, tex, page, uv, V4(1.0f, 1.0f, 1.0f, 1.0f));

    Croquis *current = null;
    for(U32 bi = 0; bi < e->bloque_count; bi += 1)
    {
        Bloque *bl = &e->bloques[bi];
        for(U32 ci = 0; ci < bl->croquis_count; ci += 1)
        {
            Croquis *c = &bl->croquis[ci];
            if(c->id == croquis->id) current = c;
            if(c->planta_id != planta->id || !c->has_cue) continue;
            if(c->id == croquis->id) continue;
            UI_PushImageBand(dl, page, scale, c->cue.x, c->cue.y, c->cue.w, c->cue.h,
                             Theme_Accent, 1.4f);
        }
    }
    if(croquis->has_cue)
    {
        Vec4F32 red = V4(0.94f, 0.27f, 0.27f, 1.0f);
        UI_PushImageBand(dl, page, scale, croquis->cue.x, croquis->cue.y, croquis->cue.w,
                         croquis->cue.h, red, 1.8f);
        Rng2F32 band = Rng2F32_FromXYWH(page.p0.x + (F32)croquis->cue.x * scale,
                                        page.p0.y + (F32)croquis->cue.y * scale,
                                        Max(3.0f, (F32)croquis->cue.w * scale),
                                        Max(3.0f, (F32)croquis->cue.h * scale));
        UI_PushImageBandLabel(dl, page, band, ModelStr512_View(&croquis->nombre), red);
    }
    else
    {
        if(font)
        {
            String8 text = S("Sin ubicación marcada");
            Vec2F32 m = TT_FontMeasureText(font, text);
            F32 w = m.x + 14.0f;
            F32 x = rect.p0.x + (Rng2F32_Width(rect) - w) * 0.5f;
            F32 y = rect.p1.y - 24.0f;
            R_PushRect(dl, Rng2F32_FromXYWH(x, y, w, 18.0f), V4(0.04f, 0.07f, 0.13f, 0.85f));
            F32 baseline = y + (18.0f + (font->ascent - font->descent)) * 0.5f - 1.0f;
            R_PushText(dl, font, x + 7.0f, baseline, text, Theme_Danger);
        }
    }
    (void)current;
    R_SetClip(dl, clip);
}

function void
UiCanvas_HandleInput(ContadorApp *app, Doc *doc, Croquis *croquis, Rng2F32 rect, UI_Signal sig, ContadorActionQueue *actions)
{
    (void)app;
    if(!doc || !croquis) return;
    F32 rw = Rng2F32_Width(rect);
    F32 rh = Rng2F32_Height(rect);
    if(rw <= 1.0f || rh <= 1.0f) return;

    UI_Input *in = &g_ui.input;
    DocUi *ui = &doc->ui;
    if(!ui->view.ready)
    {
        ContadorUiAction *fit = Contador_ActionPush(actions, ContadorAction_CanvasFitView);
        fit->doc_id = doc->id;
        fit->rect = rect;
        return;
    }
    UI_View2D *view = &ui->view;

    if(in->focus_lost)
    {
        ui->pan_pending = false;
        ui->panning = false;
        ui->vertex_dragging = false;
        ui->drag_pieza_id = 0;
    }

    // Wheel zoom anchored at the pointer.
    if(sig.box && sig.box->hovered && in->wheel != 0.0f)
    {
        F32 wheel = in->wheel;
        if(wheel > 12.0f) wheel = 12.0f;
        if(wheel < -12.0f) wheel = -12.0f;
        F32 factor = powf(1.15f, wheel);
        ContadorUiAction *zoom = Contador_ActionPush(actions, ContadorAction_CanvasZoomAt);
        zoom->doc_id = doc->id;
        zoom->rect = rect;
        zoom->point = in->mouse;
        zoom->value = factor;
    }

    // Panning an empty drag.
    if(ui->pan_pending)
    {
        Vec2F32 delta = Vec2F32_Sub(in->mouse, ui->pan_start_mouse);
        if(in->left_down)
        {
            if(!ui->panning && (Abs(delta.x) > 3.0f || Abs(delta.y) > 3.0f)) ui->panning = true;
            if(ui->panning)
            {
                Vec2F32 target = V2(ui->pan_start_view_x + delta.x, ui->pan_start_view_y + delta.y);
                B8 moved = Abs(target.x - view->x) > 0.01f || Abs(target.y - view->y) > 0.01f;
                if(moved)
                {
                    ContadorUiAction *pan = Contador_ActionPush(actions, ContadorAction_CanvasPanTo);
                    pan->doc_id = doc->id;
                    pan->point = target;
                }
            }
        }
        if(!in->left_down || in->left_released)
        {
            ui->pan_pending = false;
            ui->panning = false;
        }
    }

    // Dragging a selected polygon vertex.
    if(ui->vertex_dragging)
    {
        Pieza *p = Croquis_FindPieza(croquis, ui->drag_pieza_id);
        if(p && ui->drag_vertex_index < p->polygon_count)
        {
            if(in->left_down)
            {
                Vec2F32 local = UiCanvas_ClampLocal(UI_View2D_ToLocal(rect, *view, in->mouse), croquis);
                Vec2F32 prev_point = p->polygon[ui->drag_vertex_index];
                B8 moved = Abs(local.x - prev_point.x) > 0.001f ||
                           Abs(local.y - prev_point.y) > 0.001f;
                if(moved)
                {
                    ContadorUiAction *move = Contador_ActionPush(actions, ContadorAction_CanvasMoveVertex);
                    move->doc_id = doc->id;
                    move->id = croquis->id;
                    move->id2 = ui->drag_pieza_id;
                    move->index = ui->drag_vertex_index;
                    move->point = local;
                }
            }
        }
        if(!in->left_down || in->left_released)
        {
            ui->vertex_dragging = false;
            ui->drag_pieza_id = 0;
            ContadorUiAction *dirty = Contador_ActionPush(actions, ContadorAction_DocMarkDirty);
            dirty->doc_id = doc->id;
        }
    }

    // Keep the polygon preview pointer fresh.
    if(ui->tool == Tool_Polygon)
    {
        ui->drawing_pointer = UiCanvas_ClampLocal(UI_View2D_ToLocal(rect, *view, in->mouse), croquis);
        ui->drawing_has_pointer = true;
    }
    else
    {
        ui->drawing_has_pointer = false;
    }

    B8 press = UI_SigPressed(sig) && in->left_pressed && sig.box && sig.box->hovered;
    if(!press) return;

    Vec2F32 local = UiCanvas_ClampLocal(UI_View2D_ToLocal(rect, *view, in->mouse), croquis);

    if(ui->tool == Tool_Polygon)
    {
        F64 now_time = (F64)g_ui.time;
        F32 dmx = in->mouse.x - ui->last_canvas_click_pos.x;
        F32 dmy = in->mouse.y - ui->last_canvas_click_pos.y;
        B8 is_double = (now_time - ui->last_canvas_click_time) < 0.35 &&
                       (dmx * dmx + dmy * dmy) < 36.0f;
        ui->last_canvas_click_time = now_time;
        ui->last_canvas_click_pos = in->mouse;

        if(is_double && ui->drawing.count >= 2)
        {
            // The first click already added the final vertex; the second click
            // only closes the polygon (same as the web demo's dblclick path).
            Contador_ActionPush(actions, ContadorAction_FinishPolygon);
            return;
        }

        ui->drawing_pointer = local;
        ui->drawing_has_pointer = true;

        B8 closes = false;
        if(ui->drawing.count >= 2 && ui->drawing.points)
        {
            Vec2F32 first = ui->drawing.points[0];
            F32 dx = (local.x - first.x) * view->scale;
            F32 dy = (local.y - first.y) * view->scale;
            closes = (dx * dx + dy * dy) <= 100.0f;
        }
        if(closes)
        {
            Contador_ActionPush(actions, ContadorAction_FinishPolygon);
            return;
        }

        ContadorUiAction *push = Contador_ActionPush(actions, ContadorAction_CanvasDraftPush);
        push->doc_id = doc->id;
        push->point = local;
        return;
    }

    // Select tool: vertex handles first, then pieces, then pan on empty space.
    Pieza *selected = Croquis_FindPieza(croquis, ui->sel_pieza);
    if(selected && selected->polygon)
    {
        for(U32 i = 0; i < selected->polygon_count; i += 1)
        {
            Vec2F32 s = UI_View2D_ToScreen(rect, *view, selected->polygon[i]);
            F32 dx = in->mouse.x - s.x;
            F32 dy = in->mouse.y - s.y;
            if(dx * dx + dy * dy <= 100.0f)
            {
                ui->vertex_dragging = true;
                ui->drag_pieza_id = selected->id;
                ui->drag_vertex_index = i;
                return;
            }
        }
    }

    B8 hit = false;
    for(U32 i = croquis->pieza_count; i > 0; i -= 1)
    {
        Pieza *p = &croquis->piezas[i - 1];
        if(Pieza_PointInPolygon(p, local))
        {
            ContadorUiAction *select = Contador_ActionPush(actions, ContadorAction_SelectPieza);
            select->doc_id = doc->id;
            select->id = croquis->id;
            select->id2 = p->id;
            hit = true;
            break;
        }
    }
    if(!hit)
    {
        ContadorUiAction *select = Contador_ActionPush(actions, ContadorAction_SelectPieza);
        select->doc_id = doc->id;
        select->id = croquis->id;
        select->id2 = 0;
        ui->pan_pending = true;
        ui->panning = false;
        ui->pan_start_mouse = in->mouse;
        ui->pan_start_view_x = view->x;
        ui->pan_start_view_y = view->y;
    }
}

function void
UiCanvas_BuildToolbar(ContadorApp *app, Doc *doc, Croquis *croquis, ContadorActionQueue *actions)
{
    (void)app;
    (void)croquis;
    F32 viewport_w = Rng2F32_Width(g_ui.viewport);
    B8 compact = viewport_w <= 1250.0f;

    UI_Attach attach = {};
    attach.self = UI_Anchor_TopLeft;
    attach.parent = UI_Anchor_TopLeft;
    attach.offset = V2(12.0f, 12.0f);
    attach.to_viewport = false;

    UI_SetNextFlags(UI_BoxFlag_Floating);
    UI_SetNextAttach(attach);
    UI_SetNextPrefSize(Axis2_X, UI_SizeAuto());
    UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
    UI_SetNextPadding(UI_InsetsMake(6.0f, 4.0f, 6.0f, 4.0f));
    UI_SetNextLayoutKind(UI_Layout_Row);
    UI_SetNextAlign(Axis2_Y, UI_Align_Center);
    UI_SetNextGap(5.0f);
    UI_SetNextCornerRadius(Theme_Radius_Md);
    UI_SetNextShadow(4.0f, 14.0f, 0.28f);
    UI_SetNextBg(Theme_Alpha(Theme_Panel2, 0.94f));
    UI_SetNextBorderColor(Theme_Line);
    UI_Box *bar = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_Clip,
                             S("###canvas_toolbar"));
    UI_Parent(bar)
    {
        UI_SetNextHoverText(S("Seleccionar y editar vértices (V)"));
        String8 select_label = String8_Format(g_ui.frame_arena, "%s##tool_select",
                                              compact ? "V" : "Seleccionar (V)");
        if(UI_SigClicked(Ui_SmallButtonToggle(select_label, doc->ui.tool == Tool_Select, false)))
        {
            ContadorUiAction *action = Contador_ActionPush(actions, ContadorAction_SetTool);
            action->id = (U64)Tool_Select;
        }

        UI_SetNextHoverText(S("Dibujar polígono de pieza (P)"));
        String8 polygon_label = String8_Format(g_ui.frame_arena, "%s##tool_polygon",
                                               compact ? "P" : "Pieza (P)");
        if(UI_SigClicked(Ui_SmallButtonToggle(polygon_label, doc->ui.tool == Tool_Polygon, false)))
        {
            ContadorUiAction *action = Contador_ActionPush(actions, ContadorAction_SetTool);
            action->id = (U64)Tool_Polygon;
        }

        UI_SetNextPrefSize(Axis2_X, UI_Px(1.0f, 0.0f));
        UI_SetNextPrefSize(Axis2_Y, UI_Px(18.0f, 0.0f));
        UI_SetNextPad(0.0f);
        UI_SetNextBg(Theme_Line);
        UI_BoxMake(UI_BoxFlag_DrawBackground, S("###toolbar_sep"));

        UI_SetNextHoverText(S("Ajustar croquis a la vista (F)"));
        if(UI_SigClicked(Ui_SmallButtonGhost(String8_Format(g_ui.frame_arena, "%s##tool_fit",
                                                            compact ? "Ajustar" : "Ajustar (F)"), false)))
        {
            Contador_ActionPush(actions, ContadorAction_FitView);
        }
        UI_SetNextHoverText(S("Acercar (+)"));
        if(UI_SigClicked(Ui_SmallButtonGhost(S("+##tool_zoom_in"), false)))
        {
            Contador_ActionPush(actions, ContadorAction_ZoomIn);
        }
        UI_SetNextHoverText(S("Alejar (-)"));
        if(UI_SigClicked(Ui_SmallButtonGhost(S("-##tool_zoom_out"), false)))
        {
            Contador_ActionPush(actions, ContadorAction_ZoomOut);
        }
    }
}

function void
UiCanvas_BuildBadge(Doc *doc, Croquis *croquis)
{
    UI_Attach attach = {};
    attach.self = UI_Anchor_BottomLeft;
    attach.parent = UI_Anchor_BottomLeft;
    attach.offset = V2(12.0f, -12.0f);
    attach.to_viewport = false;

    const char *tool_name = doc->ui.tool == Tool_Polygon ? "Pieza" : "Seleccionar";
    U32 total = croquis ? croquis->pieza_count : 0;
    U32 incomplete = 0;
    if(croquis)
    {
        for(U32 i = 0; i < croquis->pieza_count; i += 1)
        {
            if(!Pieza_HasRequired(&croquis->piezas[i])) incomplete += 1;
        }
    }
    S32 zoom_pct = (S32)(doc->ui.view.scale * 100.0f + 0.5f);
    String8 suffix = incomplete ? String8_Format(g_ui.frame_arena, "  ·  %u faltan", incomplete)
                                : S("");
    String8 text = String8_Format(g_ui.frame_arena, "%s  ·  Zoom %d%%  ·  %u piezas%.*s",
                                  tool_name, zoom_pct, total, (int)suffix.len, (char *)suffix.data);

    UI_SetNextFlags(UI_BoxFlag_Floating | UI_BoxFlag_PointerPassthrough);
    UI_SetNextAttach(attach);
    UI_SetNextPrefSize(Axis2_X, UI_SizeAuto());
    UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
    UI_SetNextPadding(UI_InsetsMake(10.0f, 5.0f, 10.0f, 5.0f));
    UI_SetNextCornerRadius(Theme_Radius_Sm);
    UI_SetNextShadow(3.0f, 10.0f, 0.22f);
    UI_SetNextBg(Theme_Alpha(Theme_Panel2, 0.88f));
    UI_SetNextBorderColor(Theme_Alpha(Theme_Line, 0.75f));
    UI_SetNextTextColor(Theme_Muted);
    UI_TextSize(12.0f)
    {
        UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_DrawText |
                       UI_BoxFlag_Clip,
                   String8_Format(g_ui.frame_arena, "%.*s###canvas_badge", (int)text.len,
                                  (char *)text.data));
    }
}

function void
UiCanvas_BuildMinimap(ContadorApp *app, Doc *doc, Edificio *e, Croquis *croquis, U64 now_ms,
                      ContadorActionQueue *actions)
{
    Planta *planta = e ? Edificio_FindPlanta(e, croquis->planta_id) : null;
    if(planta)
    {
        UiCanvas_EnsureTexture(app, doc, planta->asset_id, now_ms);
    }

    B8 collapsed = doc->ui.minimap_collapsed;
    F32 mm_w = collapsed ? 156.0f : 238.0f;

    UI_Attach attach = {};
    attach.self = UI_Anchor_BottomRight;
    attach.parent = UI_Anchor_BottomRight;
    attach.offset = V2(-12.0f, -12.0f);
    attach.to_viewport = false;

    UI_SetNextFlags(UI_BoxFlag_Floating);
    UI_SetNextAttach(attach);
    UI_SetNextPrefSize(Axis2_X, UI_Px(mm_w, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
    UI_SetNextPadding(UI_InsetsMake(8.0f, 7.0f, 8.0f, 7.0f));
    UI_SetNextLayoutKind(UI_Layout_Column);
    UI_SetNextGap(6.0f);
    UI_SetNextCornerRadius(Theme_Radius_Md);
    UI_SetNextShadow(5.0f, 16.0f, 0.30f);
    UI_SetNextBg(Theme_Alpha(Theme_Panel2, 0.95f));
    UI_SetNextBorderColor(Theme_Line);
    UI_Box *mini = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_Clip,
                              S("###minimap"));
    UI_Parent(mini)
    {
        UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
        UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
        UI_SetNextLayoutKind(UI_Layout_Row);
        UI_SetNextAlign(Axis2_Y, UI_Align_Center);
        UI_SetNextGap(6.0f);
        UI_SetNextPad(0.0f);
        UI_Box *header = UI_BoxMake(0, S("###minimap_header"));
        UI_Parent(header)
        {
            UI_TextSize(13.0f)
            {
                UI_TextColor(Theme_Text)
                {
                    UI_Text(S("Planta###minimap_title"));
                }
            }
            UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
            UI_SetNextPrefSize(Axis2_Y, UI_Px(1.0f, 0.0f));
            UI_SetNextPad(0.0f);
            UI_BoxMake(0, S("###minimap_header_fill"));
            UI_SetNextHoverText(collapsed ? S("Expandir minimapa") : S("Colapsar minimapa"));
            if(UI_SigClicked(Ui_SmallButtonGhost(
                    collapsed ? S("+##minimap_toggle") : S("-##minimap_toggle"), false)))
            {
                ContadorUiAction *toggle = Contador_ActionPush(actions, ContadorAction_ToggleMinimap);
                toggle->doc_id = doc->id;
            }
        }

        if(!collapsed)
        {
            UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
            UI_SetNextPrefSize(Axis2_Y, UI_Px(138.0f, 1.0f));
            UI_SetNextPad(0.0f);
            UI_SetNextCornerRadius(Theme_Radius_Sm);
            UI_Box *body = UI_BoxMake(UI_BoxFlag_Clickable | UI_BoxFlag_Focusable |
                                      UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder |
                                      UI_BoxFlag_Clip,
                                      S("###minimap_canvas"));
            body->custom_draw = UiCanvas_MinimapDraw;
            UI_Signal body_sig = UI_SignalFromBox(body);
            if(UI_SigClicked(body_sig))
            {
                Contador_ActionPush(actions, ContadorAction_OpenCueEditor);
            }

            UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
            UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
            if(UI_SigClicked(Theme_ButtonNeutral(S("Ubicar en planta##minimap_ubicar"), false)))
            {
                Contador_ActionPush(actions, ContadorAction_OpenCueEditor);
            }
        }
    }
}

function void
UiCanvas_Build(ContadorApp *app, ContadorActionQueue *actions)
{
    Doc *doc = Contador_ActiveDoc(app);
    if(!doc) return;
    Edificio *e = null;
    Bloque *b = null;
    Croquis *croquis = Contador_SelectedCroquis(doc, &e, &b);

    g_ui_canvas_doc_id = doc->id;
    if(croquis) UiCanvas_EnsureTexture(app, doc, croquis->asset_id, app->now_ms);

    UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_Fill(1.0f, 1.0f));
    UI_SetNextPad(0.0f);
    UI_SetNextGap(0.0f);
    UI_SetNextLayoutKind(UI_Layout_Overlay);
    UI_SetNextBg(Theme_Bg);
    UI_Box *host = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_Clip, S("###canvas_host"));
    UI_Parent(host)
    {
        UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
        UI_SetNextPrefSize(Axis2_Y, UI_Fill(1.0f, 1.0f));
        UI_SetNextPad(0.0f);
        UI_Box *surface = UI_BoxMake(UI_BoxFlag_Clickable | UI_BoxFlag_Focusable |
                                     UI_BoxFlag_DrawBackground | UI_BoxFlag_Clip,
                                     S("###canvas_surface"));
        surface->custom_draw = UiCanvas_Draw;
        UI_Signal sig = UI_SignalFromBox(surface);
        doc->ui.canvas_rect = surface->rect;

        if(croquis)
        {
            UiCanvas_HandleInput(app, doc, croquis, surface->rect, sig, actions);
            UiCanvas_BuildToolbar(app, doc, croquis, actions);
            UiCanvas_BuildBadge(doc, croquis);
            UiCanvas_BuildMinimap(app, doc, e, croquis, app->now_ms, actions);
        }
    }
}
