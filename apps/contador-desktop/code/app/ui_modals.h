#pragma once

// Modal dialogs for crop, cue editor, plant editor, text prompts and help
// (PLAN.md §7.2, §8.1, §10, hito 5-7). All modal state lives in ContadorApp::modal.

#include "app.h"

function void
UiModal_CueDraw(R_DrawList *dl, UI_Box *box, Rng2F32 rect, Rng2F32 clip, void *user)
{
    (void)box;
    (void)user;
    ContadorApp *app = &g_capp;
    ModalState *modal = &app->modal;
    if(modal->kind != Modal_CueEditor) return;
    U32 doc_index = Contador_FindDocById(app, modal->cue.doc_id);
    if(doc_index == CONTADOR_NO_DOC) return;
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
    Rng2F32 page = UI_RectContain(rect, (F32)asset->width, (F32)asset->height, &scale);
    R_PushRect(dl, page, Theme_Page);
    R_Texture *tex = Contador_TextureLookup(doc, asset->id);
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
                UI_PushImageBand(dl, page, scale, c->cue.x, c->cue.y, c->cue.w, c->cue.h,
                                 Theme_Accent, 1.8f);
                F32 bw = Max(3.0f, (F32)c->cue.w * scale);
                Rng2F32 band = Rng2F32_FromXYWH(page.p0.x + (F32)c->cue.x * scale,
                                                page.p0.y + (F32)c->cue.y * scale, bw,
                                                Max(3.0f, (F32)c->cue.h * scale));
                UI_PushImageBandLabel(dl, page, band, ModelStr512_View(&c->nombre), Theme_Accent);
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
        UI_PushImageBand(dl, page, scale, x, y, w, h, V4(0.94f, 0.27f, 0.27f, 1.0f), 2.0f);
        if(current)
        {
            Rng2F32 band = Rng2F32_FromXYWH(page.p0.x + (F32)x * scale,
                                            page.p0.y + (F32)y * scale,
                                            Max(3.0f, (F32)w * scale),
                                            Max(3.0f, (F32)h * scale));
            UI_PushImageBandLabel(dl, page, band, ModelStr512_View(&current->nombre),
                                  V4(0.94f, 0.27f, 0.27f, 1.0f));
        }
    }
    R_SetClip(dl, clip);
}

function B8
UiModal_EnsureDocTexture(ContadorApp *app, Doc *doc, U64 asset_id, U64 now_ms)
{
    if(!doc || asset_id == 0) return false;
    if(Contador_TextureLookup(doc, asset_id)) return true;
    ErrorStatus err = {};
    if(Contador_TextureEnsure(doc, asset_id, &err)) return true;
    if(!doc->textures.warned_error)
    {
        doc->textures.warned_error = true;
        Contador_ToastError(app, "No se pudo cargar una imagen", &err, now_ms);
    }
    return false;
}

//
// Modal builders (each one fills the viewport and blocks the shell).
//

function void
UiModal_BuildCrop(ContadorApp *app, U64 now_ms, ContadorActionQueue *actions)
{
    (void)now_ms;
    CropModalState *crop = &app->modal.crop;
    String8 title = crop->purpose == CropPurpose_Croquis ? S("Recortar croquis")
                                                         : S("Recortar planta esquemática");
    String8 note = crop->purpose == CropPurpose_Croquis
                       ? S("Arrastrá sobre la imagen para dejar solo el área de dibujo. Excluí título, leyenda y planta esquemática si están en la misma hoja.")
                       : S("Arrastrá sobre la imagen para quedarte solo con la planta. Ese recorte será la referencia de ubicación.");
    String8 confirm_label = crop->purpose == CropPurpose_Croquis ? S("Usar recorte")
                                                                 : S("Recortar planta");
    UI_Key key = UI_KeyFromCString("###image_crop_modal");
    UI_ModalResult result = UI_ImageCropModal(key, &crop->image, title, note, confirm_label, null);
    if(result == UI_ModalResult_Cancel)
    {
        Contador_ActionPush(actions, ContadorAction_CropCancel);
    }
    else if(result == UI_ModalResult_Accept)
    {
        Contador_ActionPush(actions, ContadorAction_CropAccept);
    }
}

function void
UiModal_BuildCue(ContadorApp *app, U64 now_ms, ContadorActionQueue *actions)
{
    CueModalState *cue = &app->modal.cue;
    U32 doc_index = Contador_FindDocById(app, cue->doc_id);
    Doc *doc = doc_index != CONTADOR_NO_DOC ? &app->docs[doc_index] : null;
    Asset *asset = doc ? Model_FindAsset(&doc->model, cue->planta_asset_id) : null;
    Planta *planta = null;
    Edificio *edif = null;
    if(doc) Contador_FindPlantaRef(doc, cue->planta_id, &edif, &planta);
    Croquis *croquis = null;
    if(doc)
    {
        Edificio *e2 = null;
        Bloque *b2 = null;
        Contador_FindCroquisRef(doc, cue->croquis_id, &e2, &b2, &croquis);
    }
    if(doc && asset) UiModal_EnsureDocTexture(app, doc, asset->id, now_ms);

    UI_ModalOpt opt = UI_ModalOptDefault();
    opt.min_width = 560.0f;
    opt.max_width = 940.0f;
    opt.side_margin = 80.0f;
    UI_ModalBegin(UI_KeyFromCString("###cue_modal"), opt);
    Ui_HeaderText(S("Ubicación en la planta esquemática"), Theme_Text, 19.0f);
    Ui_HintText(S("Arrastrá sobre la planta para marcar la fachada o vista que representa este croquis. Podés ajustar la banda volviendo a arrastrar."));

            UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
            UI_SetNextPrefSize(Axis2_Y, UI_Px(390.0f, 1.0f));
            UI_SetNextPad(0.0f);
            UI_Box *stage = UI_BoxMake(UI_BoxFlag_Clickable |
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
                Rng2F32 page = UI_RectContain(stage_rect, (F32)asset->width, (F32)asset->height, &scale);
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
                        Contador_ToastF(app, UI_Toast_Warn, now_ms,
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
                        Contador_ActionPush(actions, ContadorAction_CueClearRequest);
                    }
                }
                UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
                UI_SetNextPrefSize(Axis2_Y, UI_Px(1.0f, 0.0f));
                UI_SetNextPad(0.0f);
                UI_BoxMake(0, S("###cue_buttons_fill"));
                if(UI_SigClicked(Theme_ButtonNeutral(S("Cancelar##cue_cancel"), false)))
                {
                    Contador_ActionPush(actions, ContadorAction_CueCancel);
                }
                if(UI_SigClicked(Theme_ButtonPrimary(S("Guardar ubicación##cue_accept"), false)))
                {
                    Contador_ActionPush(actions, ContadorAction_CueAccept);
                }
            }
    UI_ModalEnd();
}

function void
UiModal_BuildPlantaEditor(ContadorApp *app, U64 now_ms, ContadorActionQueue *actions)
{
    PlantaEditorState *pe = &app->modal.planta;
    U32 doc_index = Contador_FindDocById(app, pe->doc_id);
    Doc *doc = doc_index != CONTADOR_NO_DOC ? &app->docs[doc_index] : null;
    R_Texture *tex = null;
    if(doc)
    {
        if(UiModal_EnsureDocTexture(app, doc, pe->asset_id, now_ms))
        {
            tex = Contador_TextureLookup(doc, pe->asset_id);
        }
    }

    UI_ModalOpt opt = UI_ModalOptDefault();
    opt.min_width = 500.0f;
    opt.max_width = 700.0f;
    opt.side_margin = 120.0f;
    UI_ModalBegin(UI_KeyFromCString("###planta_modal"), opt);
            Ui_HeaderText(S("Planta esquemática"), Theme_Text, 19.0f);
            Ui_SectionLabel(S("Nombre de la planta"));
            UI_SetNextBorderColor(Theme_Line);
            UI_SetNextCornerRadius(Theme_Radius_Sm);
            UI_Signal name_sig = UI_TextInput(UI_KeyFromCString("###planta_name_input"), &pe->name_edit, 0,
                                              UI_Fill(1.0f, 0.0f), UI_Px(34.0f, 0.0f));
            (void)name_sig;

            if(tex)
            {
                Rng2F32 uv = Rng2F32_FromXYWH(0.0f, 0.0f, 1.0f, 1.0f);
                UI_ImagePanel(tex, uv, UI_Pct(1.0f, 1.0f), UI_Px(280.0f, 1.0f));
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
                    Contador_ActionPush(actions, ContadorAction_PlantaEditorDelete);
                }
                UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
                UI_SetNextPrefSize(Axis2_Y, UI_Px(1.0f, 0.0f));
                UI_SetNextPad(0.0f);
                UI_BoxMake(0, S("###planta_buttons_fill"));
                if(UI_SigClicked(Theme_ButtonNeutral(S("Cancelar##planta_cancel"), false)))
                {
                    Contador_ActionPush(actions, ContadorAction_PlantaEditorCancel);
                }
                if(UI_SigClicked(Theme_ButtonPrimary(S("Guardar##planta_accept"), false)))
                {
                    Contador_ActionPush(actions, ContadorAction_PlantaEditorAccept);
                }
            }
    UI_ModalEnd();
}

function void
UiModal_BuildPrompt(ContadorApp *app, U64 now_ms, ContadorActionQueue *actions)
{
    (void)now_ms;
    TextPromptState *prompt = &app->modal.prompt;
    UI_Key key = UI_KeyFromCString("###prompt_modal");
    UI_ModalResult result = UI_TextPromptDialog(
        key,
        Contador_TextView(prompt->title, prompt->title_len),
        Contador_TextView(prompt->label, prompt->label_len),
        &prompt->edit,
        &prompt->focus_pending,
        Contador_TextView(prompt->confirm_label, prompt->confirm_len));
    if(result == UI_ModalResult_Cancel)
    {
        Contador_ActionPush(actions, ContadorAction_PromptCancel);
    }
    else if(result == UI_ModalResult_Accept)
    {
        Contador_ActionPush(actions, ContadorAction_PromptAccept);
    }
}

function void
UiModal_BuildGuide(ContadorApp *app, U64 now_ms, ContadorActionQueue *actions)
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

    UI_ModalOpt opt = UI_ModalOptDefault();
    opt.min_width = 520.0f;
    opt.max_width = 720.0f;
    opt.side_margin = 140.0f;
    opt.pad_y = 18.0f;
    UI_ModalBegin(UI_KeyFromCString("###guide_modal"), opt);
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
                    Contador_ActionPush(actions, ContadorAction_GuideClose);
                }
            }
    UI_ModalEnd();
}

function void
UiModal_Build(ContadorApp *app, U64 now_ms, ContadorActionQueue *actions)
{
    switch(app->modal.kind)
    {
        case Modal_Crop: UiModal_BuildCrop(app, now_ms, actions); break;
        case Modal_CueEditor: UiModal_BuildCue(app, now_ms, actions); break;
        case Modal_PlantaEditor: UiModal_BuildPlantaEditor(app, now_ms, actions); break;
        case Modal_TextPrompt: UiModal_BuildPrompt(app, now_ms, actions); break;
        case Modal_Guide: UiModal_BuildGuide(app, now_ms, actions); break;
        default: break;
    }
}
