#pragma once

// Modal dialogs for crop, cue editor, plant editor, text prompts and help
// (PLAN.md §7.2, §8.1, §10, hito 5-7). All modal state lives in App::modal.

#include "app.h"

function void
UiModal_DrawBand(R_DrawList *dl, Rng2F32 page, F32 scale, S32 x, S32 y, S32 w, S32 h,
                 Vec4F32 color, F32 thickness)
{
    F32 sx = page.p0.x + (F32)x * scale;
    F32 sy = page.p0.y + (F32)y * scale;
    F32 sw = Max(3.0f, (F32)w * scale);
    F32 sh = Max(3.0f, (F32)h * scale);
    Rng2F32 rect = Rng2F32_FromXYWH(sx, sy, sw, sh);
    Vec4F32 fill = color;
    fill.a = 0.22f;
    R_PushRect(dl, rect, fill);
    Vec4F32 border = color;
    border.a = 1.0f;
    R_PushRect(dl, Rng2F32_FromXYWH(sx, sy, sw, thickness), border);
    R_PushRect(dl, Rng2F32_FromXYWH(sx, sy + sh - thickness, sw, thickness), border);
    R_PushRect(dl, Rng2F32_FromXYWH(sx, sy, thickness, sh), border);
    R_PushRect(dl, Rng2F32_FromXYWH(sx + sw - thickness, sy, thickness, sh), border);
}

function void
UiModal_DrawBandLabel(R_DrawList *dl, Rng2F32 bounds, Rng2F32 band, String8 label, Vec4F32 color)
{
    if(label.len == 0) return;
    Font *font = UI_FontAtSize(g_ui.font_atlas, 11);
    if(!font) return;
    Vec2F32 measured = TT_FontMeasureText(font, label);
    F32 w = Min(Rng2F32_Width(bounds) - 8.0f, measured.x + 10.0f);
    F32 h = 17.0f;
    if(w < 20.0f) return;
    F32 x = Clamp(bounds.p0.x + 4.0f, band.p0.x, Max(bounds.p0.x + 4.0f, bounds.p1.x - w - 4.0f));
    F32 y = band.p0.y > bounds.p0.y + 22.0f ? band.p0.y - h - 3.0f : Min(bounds.p1.y - h - 3.0f, band.p1.y + 3.0f);
    Rng2F32 pill = Rng2F32_FromXYWH(x, y, w, h);
    R_PushRect(dl, pill, V4(0.04f, 0.07f, 0.13f, 0.88f));
    R_PushRect(dl, Rng2F32_FromXYWH(x, y, 3.0f, h), color);
    F32 baseline = y + (h + (font->ascent - font->descent)) * 0.5f - 1.0f;
    R_PushTextClipped(dl, font, x + 6.0f, baseline, label, w - 9.0f, Theme_Text);
}

function void
UiModal_CropDraw(R_DrawList *dl, UI_Box *box, Rng2F32 rect, Rng2F32 clip, void *user)
{
    (void)box;
    (void)user;
    App *app = &g_capp;
    ModalState *modal = &app->modal;
    if(modal->kind != Modal_Crop) return;
    CropModalState *crop = &modal->crop;

    R_SetClip(dl, clip);
    R_PushRect(dl, rect, V4(0.02f, 0.03f, 0.055f, 1.0f));
    if(crop->image_w == 0 || crop->image_h == 0) return;

    F32 scale = Min(Rng2F32_Width(rect) / (F32)crop->image_w,
                    Rng2F32_Height(rect) / (F32)crop->image_h);
    if(scale <= 0.0f) return;
    F32 dw = (F32)crop->image_w * scale;
    F32 dh = (F32)crop->image_h * scale;
    F32 dx = rect.p0.x + (Rng2F32_Width(rect) - dw) * 0.5f;
    F32 dy = rect.p0.y + (Rng2F32_Height(rect) - dh) * 0.5f;
    Rng2F32 page = Rng2F32_FromXYWH(dx, dy, dw, dh);
    R_PushRect(dl, page, Theme_Page);
    if(crop->preview_ok && crop->preview_tex.srv)
    {
        Rng2F32 uv = Rng2F32_FromXYWH(0.0f, 0.0f, 1.0f, 1.0f);
        R_PushImage(dl, &crop->preview_tex, page, uv, V4(1.0f, 1.0f, 1.0f, 1.0f));
    }
    else
    {
        R_PushRect(dl, Rng2F32_FromXYWH(dx + dw * 0.5f - 80.0f, dy + dh * 0.5f - 10.0f, 160.0f, 20.0f),
                   Theme_Alpha(Theme_Bg, 0.75f));
    }

    F32 x0 = dx + Clamp(0.0f, crop->sel_x, (F32)crop->image_w) * scale;
    F32 y0 = dy + Clamp(0.0f, crop->sel_y, (F32)crop->image_h) * scale;
    F32 x1 = dx + Clamp(0.0f, crop->sel_x + crop->sel_w, (F32)crop->image_w) * scale;
    F32 y1 = dy + Clamp(0.0f, crop->sel_y + crop->sel_h, (F32)crop->image_h) * scale;
    if(x1 < x0) { F32 t = x0; x0 = x1; x1 = t; }
    if(y1 < y0) { F32 t = y0; y0 = y1; y1 = t; }

    Vec4F32 dim = V4(0.02f, 0.03f, 0.06f, 0.62f);
    if(x0 > dx) R_PushRect(dl, Rng2F32_FromXYWH(dx, dy, x0 - dx, dh), dim);
    if(x1 < dx + dw) R_PushRect(dl, Rng2F32_FromXYWH(x1, dy, dx + dw - x1, dh), dim);
    if(y0 > dy) R_PushRect(dl, Rng2F32_FromXYWH(dx, dy, dw, y0 - dy), dim);
    if(y1 < dy + dh) R_PushRect(dl, Rng2F32_FromXYWH(dx, y1, dw, dy + dh - y1), dim);

    Rng2F32 sel = Rng2F32_FromXYWH(x0, y0, Max(1.0f, x1 - x0), Max(1.0f, y1 - y0));
    Vec4F32 border = Theme_Accent;
    R_PushRect(dl, Rng2F32_FromXYWH(sel.p0.x, sel.p0.y, sel.p1.x - sel.p0.x, 2.0f), border);
    R_PushRect(dl, Rng2F32_FromXYWH(sel.p0.x, sel.p1.y - 2.0f, sel.p1.x - sel.p0.x, 2.0f), border);
    R_PushRect(dl, Rng2F32_FromXYWH(sel.p0.x, sel.p0.y, 2.0f, sel.p1.y - sel.p0.y), border);
    R_PushRect(dl, Rng2F32_FromXYWH(sel.p1.x - 2.0f, sel.p0.y, 2.0f, sel.p1.y - sel.p0.y), border);
    R_SetClip(dl, clip);
}

function Rng2F32
UiModal_ContainRect(Rng2F32 stage, U32 image_w, U32 image_h, F32 *out_scale)
{
    F32 scale = Min(Rng2F32_Width(stage) / (F32)image_w,
                    Rng2F32_Height(stage) / (F32)image_h);
    if(scale <= 0.0f) scale = 1.0f;
    if(out_scale) *out_scale = scale;
    F32 dw = (F32)image_w * scale;
    F32 dh = (F32)image_h * scale;
    F32 dx = stage.p0.x + (Rng2F32_Width(stage) - dw) * 0.5f;
    F32 dy = stage.p0.y + (Rng2F32_Height(stage) - dh) * 0.5f;
    return Rng2F32_FromXYWH(dx, dy, dw, dh);
}

function void
UiModal_CueDraw(R_DrawList *dl, UI_Box *box, Rng2F32 rect, Rng2F32 clip, void *user)
{
    (void)box;
    (void)user;
    App *app = &g_capp;
    ModalState *modal = &app->modal;
    if(modal->kind != Modal_CueEditor) return;
    U32 doc_index = App_FindDocById(app, modal->cue.doc_id);
    if(doc_index == APP_NO_DOC) return;
    Doc *doc = &app->docs[doc_index];
    Asset *asset = Model_FindAsset(&doc->model, modal->cue.planta_asset_id);

    R_SetClip(dl, clip);
    R_PushRect(dl, rect, V4(0.02f, 0.03f, 0.055f, 1.0f));
    if(!asset || asset->width == 0 || asset->height == 0)
    {
        Font *font = UI_FontAtSize(g_ui.font_atlas, 13);
        if(font) R_PushText(dl, font, rect.p0.x + 18.0f, rect.p0.y + 34.0f,
                            S("Imagen de planta no disponible"), Theme_Muted);
        return;
    }
    F32 scale = 1.0f;
    Rng2F32 page = UiModal_ContainRect(rect, asset->width, asset->height, &scale);
    R_PushRect(dl, page, Theme_Page);
    R_Texture *tex = App_TextureLookup(doc, asset->id);
    if(tex)
    {
        Rng2F32 uv = Rng2F32_FromXYWH(0.0f, 0.0f, 1.0f, 1.0f);
        R_PushImage(dl, tex, page, uv, V4(1.0f, 1.0f, 1.0f, 1.0f));
    }

    Edificio *e = Model_FindEdificio(&doc->model, modal->cue.edificio_id);
    Croquis *current = null;
    if(e)
    {
        for(U32 bi = 0; bi < e->bloque_count; bi += 1)
        {
            Bloque *b = &e->bloques[bi];
            for(U32 ci = 0; ci < b->croquis_count; ci += 1)
            {
                Croquis *c = &b->croquis[ci];
                if(c->id == modal->cue.croquis_id) current = c;
                if(c->id == modal->cue.croquis_id) continue;
                if(c->planta_id != modal->cue.planta_id || !c->has_cue) continue;
                UiModal_DrawBand(dl, page, scale, c->cue.x, c->cue.y, c->cue.w, c->cue.h,
                                 Theme_Accent, 1.8f);
                F32 bw = Max(3.0f, (F32)c->cue.w * scale);
                Rng2F32 band = Rng2F32_FromXYWH(page.p0.x + (F32)c->cue.x * scale,
                                                page.p0.y + (F32)c->cue.y * scale, bw,
                                                Max(3.0f, (F32)c->cue.h * scale));
                UiModal_DrawBandLabel(dl, page, band, ModelStr512_View(&c->nombre), Theme_Accent);
            }
        }
    }

    if(modal->cue.has_cue)
    {
        S32 x = (S32)Floor(modal->cue.cue_x + 0.5f);
        S32 y = (S32)Floor(modal->cue.cue_y + 0.5f);
        S32 w = (S32)Floor(modal->cue.cue_w + 0.5f);
        S32 h = (S32)Floor(modal->cue.cue_h + 0.5f);
        if(w < 1) w = 1;
        if(h < 1) h = 1;
        UiModal_DrawBand(dl, page, scale, x, y, w, h, V4(0.94f, 0.27f, 0.27f, 1.0f), 2.0f);
        if(current)
        {
            Rng2F32 band = Rng2F32_FromXYWH(page.p0.x + (F32)x * scale,
                                            page.p0.y + (F32)y * scale,
                                            Max(3.0f, (F32)w * scale),
                                            Max(3.0f, (F32)h * scale));
            UiModal_DrawBandLabel(dl, page, band, ModelStr512_View(&current->nombre),
                                  V4(0.94f, 0.27f, 0.27f, 1.0f));
        }
    }
    R_SetClip(dl, clip);
}

function B8
UiModal_EnsureDocTexture(App *app, Doc *doc, U64 asset_id, U64 now_ms)
{
    if(!doc || asset_id == 0) return false;
    if(App_TextureLookup(doc, asset_id)) return true;
    ErrorStatus err = {};
    if(App_TextureEnsure(doc, asset_id, &err)) return true;
    if(!doc->textures.warned_error)
    {
        doc->textures.warned_error = true;
        App_ToastError(app, "No se pudo cargar una imagen", &err, now_ms);
    }
    return false;
}

function UI_Signal
UiModal_ImageBox(Arena *arena, R_Texture *tex, Rng2F32 uv, UI_Size width, UI_Size height)
{
    (void)arena;
    UI_SetNextPrefSize(Axis2_X, width);
    UI_SetNextPrefSize(Axis2_Y, height);
    UI_SetNextFlags(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_DrawImage);
    UI_SetNextBg(Theme_Page);
    UI_SetNextBorderColor(Theme_Line);
    if(!tex) return UI_Signal{};
    return UI_ImageBox(tex, uv, UI_ImageFit_Contain);
}

//
// Modal builders (each one fills the viewport and blocks the shell).
//

function void
UiModal_BuildCrop(App *app, U64 now_ms, AppUiAction *action)
{
    (void)now_ms;
    CropModalState *crop = &app->modal.crop;
    F32 viewport_w = Rng2F32_Width(g_ui.viewport);
    F32 panel_w = Clamp(560.0f, viewport_w - 90.0f, 920.0f);

    UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_Pct(1.0f, 1.0f));
    UI_SetNextPad(0.0f);
    UI_SetNextLayoutKind(UI_Layout_Overlay);
    UI_SetNextAlign(Axis2_X, UI_Align_Center);
    UI_SetNextAlign(Axis2_Y, UI_Align_Center);
    UI_SetNextBg(Theme_Alpha(Theme_Bg, 0.74f));
    UI_Box *dim = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_Clickable, S("###crop_dim"));
    UI_Parent(dim)
    {
        UI_SetNextSelfAlign(Axis2_X, UI_Align_Center);
        UI_SetNextSelfAlign(Axis2_Y, UI_Align_Center);
        UI_SetNextPrefSize(Axis2_X, UI_Px(panel_w, 1.0f));
        UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
        UI_SetNextPadding(UI_InsetsMake(18.0f, 16.0f, 18.0f, 16.0f));
        UI_SetNextGap(8.0f);
        UI_SetNextLayoutKind(UI_Layout_Column);
        UI_SetNextBg(Theme_Panel2);
        UI_SetNextBorderColor(Theme_Line);
        UI_Box *panel = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_Clip,
                                   S("###crop_panel"));
        UI_Parent(panel)
        {
            String8 title = crop->purpose == CropPurpose_Croquis ? S("Recortar croquis")
                                                                : S("Recortar planta esquemática");
            Ui_HeaderText(title, Theme_Text, 19.0f);
            String8 note = crop->purpose == CropPurpose_Croquis
                               ? S("Arrastrá sobre la imagen para dejar solo el área de dibujo. Excluí título, leyenda y planta esquemática si están en la misma hoja.")
                               : S("Arrastrá sobre la imagen para quedarte solo con la planta. Ese recorte será la referencia de ubicación.");
            Ui_HintText(note);

            UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
            UI_SetNextPrefSize(Axis2_Y, UI_Px(420.0f, 1.0f));
            UI_SetNextPad(0.0f);
            UI_Box *stage = UI_BoxMake(UI_BoxFlag_Clickable | UI_BoxFlag_Focusable |
                                       UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder |
                                       UI_BoxFlag_Clip,
                                       S("###crop_stage"));
            stage->custom_draw = UiModal_CropDraw;
            UI_Signal sig = UI_SignalFromBox(stage);
            Rng2F32 stage_rect = stage->rect;
            F32 sw = Rng2F32_Width(stage_rect);
            F32 sh = Rng2F32_Height(stage_rect);
            if(sw > 0.0f && sh > 0.0f && crop->image_w && crop->image_h)
            {
                F32 scale = Min(sw / (F32)crop->image_w, sh / (F32)crop->image_h);
                F32 dx = stage_rect.p0.x + (sw - (F32)crop->image_w * scale) * 0.5f;
                F32 dy = stage_rect.p0.y + (sh - (F32)crop->image_h * scale) * 0.5f;
                F32 mx = Clamp(0.0f, (g_ui.input.mouse.x - dx) / scale, (F32)crop->image_w);
                F32 my = Clamp(0.0f, (g_ui.input.mouse.y - dy) / scale, (F32)crop->image_h);
                if(UI_SigPressed(sig) && g_ui.input.left_pressed && stage->hovered)
                {
                    crop->dragging = true;
                    crop->drag_x = mx;
                    crop->drag_y = my;
                    crop->sel_x = mx;
                    crop->sel_y = my;
                    crop->sel_w = 1.0f;
                    crop->sel_h = 1.0f;
                }
                if(crop->dragging && g_ui.input.left_down)
                {
                    crop->sel_x = Min(crop->drag_x, mx);
                    crop->sel_y = Min(crop->drag_y, my);
                    crop->sel_w = Max(1.0f, Abs(mx - crop->drag_x));
                    crop->sel_h = Max(1.0f, Abs(my - crop->drag_y));
                }
                if(!g_ui.input.left_down || g_ui.input.left_released)
                {
                    crop->dragging = false;
                }
            }

            RectPx rounded = RectPx_RoundAndClamp(crop->sel_x, crop->sel_y, crop->sel_w,
                                                  crop->sel_h, (S32)crop->image_w,
                                                  (S32)crop->image_h);
            UI_TextSize(12.0f)
            {
                UI_TextColor(Theme_Muted)
                {
                    UI_Text(String8_Format(g_ui.frame_arena,
                                           "Selección: %d, %d  ·  %d x %d px   |   Imagen original: %u x %u px###crop_info",
                                           rounded.x, rounded.y, rounded.w, rounded.h,
                                           crop->image_w, crop->image_h));
                }
            }

            UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
            UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
            UI_SetNextLayoutKind(UI_Layout_Row);
            UI_SetNextGap(8.0f);
            UI_SetNextPad(0.0f);
            UI_Box *buttons = UI_BoxMake(0, S("###crop_buttons"));
            UI_Parent(buttons)
            {
                if(UI_SigClicked(Ui_SmallButtonGhost(S("Imagen completa##crop_full"), false)))
                {
                    crop->sel_x = 0.0f;
                    crop->sel_y = 0.0f;
                    crop->sel_w = (F32)crop->image_w;
                    crop->sel_h = (F32)crop->image_h;
                }
                UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
                UI_SetNextPrefSize(Axis2_Y, UI_Px(1.0f, 0.0f));
                UI_SetNextPad(0.0f);
                UI_BoxMake(0, S("###crop_buttons_fill"));
                if(UI_SigClicked(Theme_ButtonNeutral(S("Cancelar##crop_cancel"), false)))
                {
                    action->kind = AppAction_CropCancel;
                }
                String8 confirm_label = crop->purpose == CropPurpose_Croquis
                                            ? S("Usar recorte##crop_accept")
                                            : S("Recortar planta##crop_accept");
                if(UI_SigClicked(Theme_ButtonPrimary(confirm_label, false)))
                {
                    action->kind = AppAction_CropAccept;
                }
            }
        }
    }
}

function void
UiModal_BuildCue(App *app, U64 now_ms, AppUiAction *action)
{
    CueModalState *cue = &app->modal.cue;
    U32 doc_index = App_FindDocById(app, cue->doc_id);
    Doc *doc = doc_index != APP_NO_DOC ? &app->docs[doc_index] : null;
    Asset *asset = doc ? Model_FindAsset(&doc->model, cue->planta_asset_id) : null;
    Planta *planta = null;
    Edificio *edif = null;
    if(doc) App_FindPlantaRef(doc, cue->planta_id, &edif, &planta);
    Croquis *croquis = null;
    if(doc)
    {
        Edificio *e2 = null;
        Bloque *b2 = null;
        App_FindCroquisRef(doc, cue->croquis_id, &e2, &b2, &croquis);
    }
    if(doc && asset) UiModal_EnsureDocTexture(app, doc, asset->id, now_ms);

    F32 viewport_w = Rng2F32_Width(g_ui.viewport);
    F32 panel_w = Clamp(560.0f, viewport_w - 80.0f, 940.0f);

    UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_Pct(1.0f, 1.0f));
    UI_SetNextPad(0.0f);
    UI_SetNextLayoutKind(UI_Layout_Overlay);
    UI_SetNextAlign(Axis2_X, UI_Align_Center);
    UI_SetNextAlign(Axis2_Y, UI_Align_Center);
    UI_SetNextBg(Theme_Alpha(Theme_Bg, 0.74f));
    UI_Box *dim = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_Clickable, S("###cue_dim"));
    UI_Parent(dim)
    {
        UI_SetNextSelfAlign(Axis2_X, UI_Align_Center);
        UI_SetNextSelfAlign(Axis2_Y, UI_Align_Center);
        UI_SetNextPrefSize(Axis2_X, UI_Px(panel_w, 1.0f));
        UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
        UI_SetNextPadding(UI_InsetsMake(18.0f, 16.0f, 18.0f, 16.0f));
        UI_SetNextGap(8.0f);
        UI_SetNextLayoutKind(UI_Layout_Column);
        UI_SetNextBg(Theme_Panel2);
        UI_SetNextBorderColor(Theme_Line);
        UI_Box *panel = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_Clip,
                                   S("###cue_panel"));
        UI_Parent(panel)
        {
            Ui_HeaderText(S("Ubicación en la planta esquemática"), Theme_Text, 19.0f);
            Ui_HintText(S("Arrastrá sobre la planta para marcar la fachada o vista que representa este croquis. Podés ajustar la banda volviendo a arrastrar."));

            UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
            UI_SetNextPrefSize(Axis2_Y, UI_Px(390.0f, 1.0f));
            UI_SetNextPad(0.0f);
            UI_Box *stage = UI_BoxMake(UI_BoxFlag_Clickable | UI_BoxFlag_Focusable |
                                       UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder |
                                       UI_BoxFlag_Clip,
                                       S("###cue_stage"));
            stage->custom_draw = UiModal_CueDraw;
            UI_Signal sig = UI_SignalFromBox(stage);
            Rng2F32 stage_rect = stage->rect;
            if(asset && asset->width && asset->height && Rng2F32_Width(stage_rect) > 0.0f &&
               Rng2F32_Height(stage_rect) > 0.0f)
            {
                F32 scale = 1.0f;
                Rng2F32 page = UiModal_ContainRect(stage_rect, asset->width, asset->height, &scale);
                F32 mx = Clamp(0.0f, (g_ui.input.mouse.x - page.p0.x) / scale, (F32)asset->width);
                F32 my = Clamp(0.0f, (g_ui.input.mouse.y - page.p0.y) / scale, (F32)asset->height);
                if(UI_SigPressed(sig) && g_ui.input.left_pressed && stage->hovered)
                {
                    cue->prev_has_cue = cue->has_cue;
                    cue->prev_x = cue->cue_x;
                    cue->prev_y = cue->cue_y;
                    cue->prev_w = cue->cue_w;
                    cue->prev_h = cue->cue_h;
                    cue->dragging = true;
                    cue->drag_x = mx;
                    cue->drag_y = my;
                    cue->has_cue = true;
                    cue->cue_x = mx;
                    cue->cue_y = my;
                    cue->cue_w = 1.0f;
                    cue->cue_h = 1.0f;
                }
                if(cue->dragging && g_ui.input.left_down)
                {
                    cue->cue_x = Min(cue->drag_x, mx);
                    cue->cue_y = Min(cue->drag_y, my);
                    cue->cue_w = Max(1.0f, Abs(mx - cue->drag_x));
                    cue->cue_h = Max(1.0f, Abs(my - cue->drag_y));
                }
                if(cue->dragging && (!g_ui.input.left_down || g_ui.input.left_released))
                {
                    cue->dragging = false;
                    if(cue->cue_w < 4.0f || cue->cue_h < 4.0f)
                    {
                        cue->has_cue = cue->prev_has_cue;
                        cue->cue_x = cue->prev_x;
                        cue->cue_y = cue->prev_y;
                        cue->cue_w = cue->prev_w;
                        cue->cue_h = cue->prev_h;
                        App_ToastF(app, Toast_Warn, now_ms,
                                   "Arrastrá para dibujar una banda un poco más grande.");
                    }
                }
            }

            String8 planta_name = planta ? ModelStr512_View(&planta->nombre) : S("Sin planta");
            UI_TextSize(12.0f)
            {
                UI_TextColor(Theme_Muted)
                {
                    if(asset)
                    {
                        UI_Text(String8_Format(g_ui.frame_arena,
                                               "Planta: %.*s  ·  %u x %u px###cue_info",
                                               (int)planta_name.len, (char *)planta_name.data,
                                               asset->width, asset->height));
                    }
                    else
                    {
                        UI_Text(S("Imagen de planta no disponible.###cue_info"));
                    }
                }
            }

            UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
            UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
            UI_SetNextLayoutKind(UI_Layout_Row);
            UI_SetNextGap(8.0f);
            UI_SetNextPad(0.0f);
            UI_Box *buttons = UI_BoxMake(0, S("###cue_buttons"));
            UI_Parent(buttons)
            {
                if(cue->has_cue)
                {
                    if(UI_SigClicked(Ui_SmallButtonDanger(S("Quitar ubicación##cue_clear"), false)))
                    {
                        action->kind = AppAction_CueClearRequest;
                    }
                }
                UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
                UI_SetNextPrefSize(Axis2_Y, UI_Px(1.0f, 0.0f));
                UI_SetNextPad(0.0f);
                UI_BoxMake(0, S("###cue_buttons_fill"));
                if(UI_SigClicked(Theme_ButtonNeutral(S("Cancelar##cue_cancel"), false)))
                {
                    action->kind = AppAction_CueCancel;
                }
                if(UI_SigClicked(Theme_ButtonPrimary(S("Guardar ubicación##cue_accept"), false)))
                {
                    action->kind = AppAction_CueAccept;
                }
            }
        }
    }
}

function void
UiModal_BuildPlantaEditor(App *app, U64 now_ms, AppUiAction *action)
{
    PlantaEditorState *pe = &app->modal.planta;
    U32 doc_index = App_FindDocById(app, pe->doc_id);
    Doc *doc = doc_index != APP_NO_DOC ? &app->docs[doc_index] : null;
    R_Texture *tex = null;
    if(doc)
    {
        if(UiModal_EnsureDocTexture(app, doc, pe->asset_id, now_ms))
        {
            tex = App_TextureLookup(doc, pe->asset_id);
        }
    }

    F32 viewport_w = Rng2F32_Width(g_ui.viewport);
    F32 panel_w = Clamp(500.0f, viewport_w - 120.0f, 700.0f);

    UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_Pct(1.0f, 1.0f));
    UI_SetNextPad(0.0f);
    UI_SetNextLayoutKind(UI_Layout_Overlay);
    UI_SetNextAlign(Axis2_X, UI_Align_Center);
    UI_SetNextAlign(Axis2_Y, UI_Align_Center);
    UI_SetNextBg(Theme_Alpha(Theme_Bg, 0.74f));
    UI_Box *dim = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_Clickable, S("###planta_dim"));
    UI_Parent(dim)
    {
        UI_SetNextSelfAlign(Axis2_X, UI_Align_Center);
        UI_SetNextSelfAlign(Axis2_Y, UI_Align_Center);
        UI_SetNextPrefSize(Axis2_X, UI_Px(panel_w, 1.0f));
        UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
        UI_SetNextPadding(UI_InsetsMake(18.0f, 16.0f, 18.0f, 16.0f));
        UI_SetNextGap(8.0f);
        UI_SetNextLayoutKind(UI_Layout_Column);
        UI_SetNextBg(Theme_Panel2);
        UI_SetNextBorderColor(Theme_Line);
        UI_Box *panel = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_Clip,
                                   S("###planta_panel"));
        UI_Parent(panel)
        {
            Ui_HeaderText(S("Planta esquemática"), Theme_Text, 19.0f);
            Ui_SectionLabel(S("Nombre de la planta"));
            UI_SetNextBorderColor(Theme_Line);
            UI_Signal name_sig = UI_TextInput(Ui_Key("###planta_name_input"), &pe->name_edit, 0,
                                              UI_Fill(1.0f, 0.0f), UI_Px(34.0f, 0.0f));
            (void)name_sig;

            if(tex)
            {
                Rng2F32 uv = Rng2F32_FromXYWH(0.0f, 0.0f, 1.0f, 1.0f);
                UiModal_ImageBox(null, tex, uv, UI_Pct(1.0f, 1.0f), UI_Px(280.0f, 1.0f));
            }
            else
            {
                UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
                UI_SetNextPrefSize(Axis2_Y, UI_Px(120.0f, 1.0f));
                UI_SetNextBg(Theme_Panel);
                UI_SetNextBorderColor(Theme_Line);
                UI_TextSize(13.0f)
                {
                    UI_TextColor(Theme_Muted)
                    {
                        UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_DrawText |
                                       UI_BoxFlag_TextCenter,
                                   S("Imagen no disponible###planta_no_img"));
                    }
                }
            }
            Ui_HintText(S("Para cambiar la imagen, creá otra planta y reasigná los croquis."));

            UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
            UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
            UI_SetNextLayoutKind(UI_Layout_Row);
            UI_SetNextGap(8.0f);
            UI_SetNextPad(0.0f);
            UI_Box *buttons = UI_BoxMake(0, S("###planta_buttons"));
            UI_Parent(buttons)
            {
                if(UI_SigClicked(Ui_SmallButtonDanger(S("Eliminar planta##planta_delete"), false)))
                {
                    action->kind = AppAction_PlantaEditorDelete;
                }
                UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
                UI_SetNextPrefSize(Axis2_Y, UI_Px(1.0f, 0.0f));
                UI_SetNextPad(0.0f);
                UI_BoxMake(0, S("###planta_buttons_fill"));
                if(UI_SigClicked(Theme_ButtonNeutral(S("Cancelar##planta_cancel"), false)))
                {
                    action->kind = AppAction_PlantaEditorCancel;
                }
                if(UI_SigClicked(Theme_ButtonPrimary(S("Guardar##planta_accept"), false)))
                {
                    action->kind = AppAction_PlantaEditorAccept;
                }
            }
        }
    }
}

function void
UiModal_BuildPrompt(App *app, U64 now_ms, AppUiAction *action)
{
    (void)now_ms;
    TextPromptState *prompt = &app->modal.prompt;
    F32 viewport_w = Rng2F32_Width(g_ui.viewport);
    F32 panel_w = Clamp(380.0f, viewport_w - 180.0f, 540.0f);

    UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_Pct(1.0f, 1.0f));
    UI_SetNextPad(0.0f);
    UI_SetNextLayoutKind(UI_Layout_Overlay);
    UI_SetNextAlign(Axis2_X, UI_Align_Center);
    UI_SetNextAlign(Axis2_Y, UI_Align_Center);
    UI_SetNextBg(Theme_Alpha(Theme_Bg, 0.74f));
    UI_Box *dim = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_Clickable, S("###prompt_dim"));
    UI_Parent(dim)
    {
        UI_SetNextSelfAlign(Axis2_X, UI_Align_Center);
        UI_SetNextSelfAlign(Axis2_Y, UI_Align_Center);
        UI_SetNextPrefSize(Axis2_X, UI_Px(panel_w, 1.0f));
        UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
        UI_SetNextPadding(UI_InsetsMake(18.0f, 16.0f, 18.0f, 16.0f));
        UI_SetNextGap(8.0f);
        UI_SetNextLayoutKind(UI_Layout_Column);
        UI_SetNextBg(Theme_Panel2);
        UI_SetNextBorderColor(Theme_Line);
        UI_Box *panel = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_Clip,
                                   S("###prompt_panel"));
        UI_Parent(panel)
        {
            Ui_HeaderText(App_TextView(prompt->title, prompt->title_len), Theme_Text, 18.0f);
            Ui_SectionLabel(App_TextView(prompt->label, prompt->label_len));
            UI_SetNextBorderColor(Theme_Line);
            UI_TextSize(14.0f)
            {
                UI_TextColor(Theme_Text)
                {
                    UI_Signal sig = UI_TextInput(Ui_Key("###prompt_input"), &prompt->edit, 0,
                                                 UI_Fill(1.0f, 0.0f), UI_Px(34.0f, 0.0f));
                    if(prompt->focus_pending)
                    {
                        g_ui.focus_key = sig.box->key;
                        prompt->focus_pending = false;
                    }
                }
            }
            UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
            UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
            UI_SetNextLayoutKind(UI_Layout_Row);
            UI_SetNextGap(8.0f);
            UI_SetNextPad(0.0f);
            UI_Box *buttons = UI_BoxMake(0, S("###prompt_buttons"));
            UI_Parent(buttons)
            {
                UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
                UI_SetNextPrefSize(Axis2_Y, UI_Px(1.0f, 0.0f));
                UI_SetNextPad(0.0f);
                UI_BoxMake(0, S("###prompt_buttons_fill"));
                if(UI_SigClicked(Theme_ButtonNeutral(S("Cancelar##prompt_cancel"), false)))
                {
                    action->kind = AppAction_PromptCancel;
                }
                String8 confirm = App_TextView(prompt->confirm_label, prompt->confirm_len);
                if(UI_SigClicked(Theme_ButtonPrimary(
                        String8_Format(g_ui.frame_arena, "%.*s##prompt_accept", (int)confirm.len,
                                       (char *)confirm.data), false)))
                {
                    action->kind = AppAction_PromptAccept;
                }
            }
        }
    }
}

function void
UiModal_BuildGuide(App *app, U64 now_ms, AppUiAction *action)
{
    (void)app;
    (void)now_ms;
    const char *lines[] = {
        "1. Creá un edificio / cuerpo con + Edificio al final del árbol (o clic derecho). Se crea con un bloque inicial.",
        "2. Clic derecho en un nodo del árbol para Nuevo bloque, Nueva planta, Renombrar o Eliminar.",
        "3. Clic derecho en un bloque y elegí Añadir croquis; recortalo para dejar solo el área de dibujo.",
        "4. Agregá una planta esquemática desde el menú contextual del edificio y recortala; se guarda como PNG.",
        "5. Asigná la planta al croquis en el inspector y pulsá Ubicar para marcar la fachada.",
        "6. Dibujá piezas con la herramienta Pieza (P): clic agrega vértices; doble clic, Enter o clic en el primer vértice cierra.",
        "7. Seleccioná una pieza para editar clave, eje, área, referencia y números. El generador acepta solo dígitos.",
        "8. Guardá ficha para validar; los obligatorios son Núm. de estimación y Núm. de generador.",
        "9. Arrastrá vértices de la pieza seleccionada para ajustar el polígono; Supr elimina la pieza con confirmación.",
        "10. El autoguardado escribe patches cada pocos segundos; Guardar o Ctrl+S compactan el archivo .cbor.",
        "Atajos: F2 renombrar nodo seleccionado · clic derecho acciones del árbol · V seleccionar · P pieza · F ajustar · + / - zoom · Ctrl+S guardar · Ctrl+O abrir · Ctrl+W cerrar.",
    };
    F32 viewport_w = Rng2F32_Width(g_ui.viewport);
    F32 panel_w = Clamp(520.0f, viewport_w - 140.0f, 720.0f);

    UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_Pct(1.0f, 1.0f));
    UI_SetNextPad(0.0f);
    UI_SetNextLayoutKind(UI_Layout_Overlay);
    UI_SetNextAlign(Axis2_X, UI_Align_Center);
    UI_SetNextAlign(Axis2_Y, UI_Align_Center);
    UI_SetNextBg(Theme_Alpha(Theme_Bg, 0.74f));
    UI_Box *dim = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_Clickable, S("###guide_dim"));
    UI_Parent(dim)
    {
        UI_SetNextSelfAlign(Axis2_X, UI_Align_Center);
        UI_SetNextSelfAlign(Axis2_Y, UI_Align_Center);
        UI_SetNextPrefSize(Axis2_X, UI_Px(panel_w, 1.0f));
        UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
        UI_SetNextPadding(UI_InsetsMake(18.0f, 18.0f, 18.0f, 18.0f));
        UI_SetNextGap(8.0f);
        UI_SetNextLayoutKind(UI_Layout_Column);
        UI_SetNextBg(Theme_Panel2);
        UI_SetNextBorderColor(Theme_Line);
        UI_Box *panel = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_Clip,
                                   S("###guide_panel"));
        UI_Parent(panel)
        {
            Ui_HeaderText(S("Guía rápida"), Theme_Text, 20.0f);
            UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
            UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
            UI_SetNextPad(0.0f);
            UI_SetNextLayoutKind(UI_Layout_Column);
            UI_Box *list = UI_BoxMake(0, S("###guide_list"));
            UI_Parent(list)
            {
                for(U32 i = 0; i < ArrayCount(lines); i += 1)
                {
                    Ui_WrappedText(String8_FromCString(lines[i]), panel_w - 44.0f, 13.0f, Theme_Text,
                                   String8_Format(g_ui.frame_arena, "guide_%u", i));
                }
            }
            UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
            UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
            UI_SetNextLayoutKind(UI_Layout_Row);
            UI_SetNextPad(0.0f);
            UI_Box *buttons = UI_BoxMake(0, S("###guide_buttons"));
            UI_Parent(buttons)
            {
                UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
                UI_SetNextPrefSize(Axis2_Y, UI_Px(1.0f, 0.0f));
                UI_SetNextPad(0.0f);
                UI_BoxMake(0, S("###guide_buttons_fill"));
                if(UI_SigClicked(Theme_ButtonPrimary(S("Cerrar##guide_close"), false)))
                {
                    action->kind = AppAction_GuideClose;
                }
            }
        }
    }
}

function void
UiModal_Build(App *app, U64 now_ms, AppUiAction *action)
{
    switch(app->modal.kind)
    {
        case Modal_Crop: UiModal_BuildCrop(app, now_ms, action); break;
        case Modal_CueEditor: UiModal_BuildCue(app, now_ms, action); break;
        case Modal_PlantaEditor: UiModal_BuildPlantaEditor(app, now_ms, action); break;
        case Modal_TextPrompt: UiModal_BuildPrompt(app, now_ms, action); break;
        case Modal_Guide: UiModal_BuildGuide(app, now_ms, action); break;
        default: break;
    }
}
