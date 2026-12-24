#pragma once

// Contextual right inspector: building, sketch, plant location and piece form
// (hito 6-7).

#include "app.h"

function void
UiInspector_EnsureEdits(App *app, Doc *doc, Croquis *croquis, Pieza *pieza)
{
    InspectorEdits *ed = &app->inspector;
    if(ed->inited && ed->doc_id == doc->id && ed->croquis_id == croquis->id &&
       ed->pieza_id == pieza->id)
    {
        return;
    }
    if(app->inspector_arena.base) Arena_SetPos(&app->inspector_arena, 0);
    Platform_MemZero(ed, sizeof(*ed));
    ed->doc_id = doc->id;
    ed->croquis_id = croquis->id;
    ed->pieza_id = pieza->id;
    ed->inited = true;
    UI_TextEditInit(&app->inspector_arena, &ed->clave, DOC_TEXT_FIELD_CAP - 1,
                    ModelStr256_View(&pieza->clave));
    UI_TextEditInit(&app->inspector_arena, &ed->eje, DOC_TEXT_FIELD_CAP - 1,
                    ModelStr256_View(&pieza->eje));
    UI_TextEditInit(&app->inspector_arena, &ed->area, DOC_TEXT_FIELD_CAP - 1,
                    ModelStr256_View(&pieza->area));
    UI_TextEditInit(&app->inspector_arena, &ed->referencia, DOC_TEXT_FIELD_CAP - 1,
                    ModelStr256_View(&pieza->referencia));
    UI_TextEditInit(&app->inspector_arena, &ed->estimacion, DOC_TEXT_FIELD_CAP - 1,
                    ModelStr256_View(&pieza->num_estimacion));
    UI_TextEditInit(&app->inspector_arena, &ed->generador, DOC_TEXT_FIELD_CAP - 1,
                    ModelStr256_View(&pieza->num_generador));
}

function B8
UiInspector_TextField(App *app, Doc *doc, const char *label, B8 required, UI_TextEdit *edit,
                      const char *key_suffix, const char *label_suffix, FixStr256 *dst,
                      B8 invalid, InspectorField field, U64 now_ms)
{
    UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
    UI_SetNextLayoutKind(UI_Layout_Column);
    UI_SetNextGap(4.0f);
    UI_SetNextPad(0.0f);
    UI_Box *wrap = UI_BoxMake(0, String8_Format(g_ui.frame_arena, "###insp_field_%s", label_suffix));
    UI_Parent(wrap)
    {
        UI_TextSize(12.0f)
        {
            UI_TextColor(required ? Theme_Text : Theme_Muted)
            {
                UI_Text(String8_Format(g_ui.frame_arena, "%s%s###insp_label_%s", label,
                                       required ? " *" : "", label_suffix));
            }
        }
        UI_SetNextBorderColor(invalid ? Theme_Danger : Theme_Line);
        UI_TextSize(14.0f)
        {
            UI_TextColor(Theme_Text)
            {
                UI_Signal sig = UI_TextInput(Ui_Key(key_suffix), edit, 0, UI_Fill(1.0f, 0.0f),
                                             UI_Px(32.0f, 0.0f));
                if(app->inspector.focus_request == field && sig.box)
                {
                    g_ui.focus_key = sig.box->key;
                    app->inspector.focus_request = InspField_None;
                }
            }
        }
    }
    String8 view = String8Buffer_View(&edit->text);
    String8 model = ModelStr256_View(dst);
    if(!String8_Equal(view, model))
    {
        ModelStr256_Set(dst, view, null);
        Autosave_MarkDirty(&doc->save, now_ms);
        return true;
    }
    return false;
}

function void
UiInspector_PieceThumb(Doc *doc, Croquis *croquis, Pieza *pieza)
{
    Asset *asset = Model_FindAsset(&doc->model, croquis->asset_id);
    R_Texture *tex = App_TextureLookup(doc, croquis->asset_id);
    UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_Px(132.0f, 1.0f));
    if(tex && asset)
    {
        PiezaBBox bbox = Pieza_BBox(pieza);
        Rng2F32 uv = Image_ThumbUV(asset, croquis->crop, bbox);
        if(uv.p1.x <= uv.p0.x || uv.p1.y <= uv.p0.y)
        {
            uv = Rng2F32_FromXYWH(0.0f, 0.0f, 1.0f, 1.0f);
        }
        UI_SetNextFlags(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_DrawImage);
        UI_SetNextBg(Theme_Page);
        UI_SetNextBorderColor(Theme_Line);
        UI_ImageBox(tex, uv, UI_ImageFit_Contain);
    }
    else
    {
        UI_SetNextBg(Theme_Panel);
        UI_SetNextBorderColor(Theme_Line);
        UI_TextSize(13.0f)
        {
            UI_TextColor(Theme_Muted)
            {
                UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_DrawText |
                               UI_BoxFlag_TextCenter | UI_BoxFlag_Clip,
                           S("Sin miniatura###insp_no_thumb"));
            }
        }
    }
}

function String8
UiInspector_MissingList(Arena *arena, const char **names, const B8 *missing, U32 count)
{
    String8Buffer buf = String8Buffer_Alloc(arena, 128);
    B8 first = true;
    for(U32 i = 0; i < count; i += 1)
    {
        if(!missing[i]) continue;
        if(!first) String8Buffer_PushV(arena, &buf, ", ");
        String8Buffer_PushV(arena, &buf, "%s", names[i]);
        first = false;
    }
    return String8Buffer_View(&buf);
}

function void
UiInspector_PlantaSelector(App *app, Doc *doc, Edificio *e, Croquis *croquis, AppUiAction *action,
                           U64 now_ms)
{
    (void)app;
    Planta *current = Edificio_FindPlanta(e, croquis->planta_id);
    String8 label = current ? ModelStr512_View(&current->nombre) : S("- Sin planta -");
    UI_Signal trigger = Ui_FullSelectButton(
        String8_Format(g_ui.frame_arena, "Planta: %.*s  v###croquis_planta_trigger",
                       (int)label.len, (char *)label.data), false);
    if(UI_DropdownToggle(trigger))
    {
        Vec2F32 anchor = V2(trigger.box->rect.p0.x, trigger.box->rect.p1.y + 2.0f);
        UI_Key popup_key = UI_KeyFromString(trigger.box->key, S("###popup"));
        UI_Box *popup = UI_PopupBegin(popup_key, anchor);
        UI_Parent(popup)
        {
            UI_SetNextPrefSize(Axis2_X, UI_SizeAuto());
            UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
            UI_SetNextPadding(UI_InsetsMake(7.0f, 7.0f, 7.0f, 7.0f));
            UI_SetNextLayoutKind(UI_Layout_Column);
            UI_SetNextGap(3.0f);
            UI_Box *list = UI_BoxMake(0, S("###planta_popup_list"));
            UI_Parent(list)
            {
                B8 none_selected = croquis->planta_id == 0;
                UI_SetNextPrefSize(Axis2_X, UI_Px(266.0f, 0.0f));
                UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
                UI_SetNextPadding(UI_InsetsMake(8.0f, 5.0f, 8.0f, 5.0f));
                UI_SetNextBg(none_selected ? Theme_Alpha(Theme_Accent, 0.16f) : Theme_Alpha(Theme_Panel, 0.0f));
                UI_SetNextBorderColor(none_selected ? Theme_Alpha(Theme_Accent, 0.55f) : Theme_Alpha(Theme_Line, 0.0f));
                UI_SetNextTextColor(none_selected ? Theme_Text : Theme_Muted);
                UI_TextSize(13.0f)
                {
                    UI_Box *opt = UI_BoxMake(UI_BoxFlag_Clickable | UI_BoxFlag_Focusable |
                                             UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder |
                                             UI_BoxFlag_DrawText | UI_BoxFlag_DrawHotEffects |
                                             UI_BoxFlag_Clip,
                                             S("- Sin planta -###planta_opt_none"));
                    if(UI_SigClicked(UI_SignalFromBox(opt)))
                    {
                        action->kind = AppAction_SetCroquisPlanta;
                        action->id = 0;
                        g_ui.open_popup_key = UI_KeyZero();
                    }
                }
                for(U32 pi = 0; pi < e->planta_count; pi += 1)
                {
                    Planta *p = &e->plantas[pi];
                    B8 selected = p->id == croquis->planta_id;
                    String8 pname = ModelStr512_View(&p->nombre);
                    UI_SetNextPrefSize(Axis2_X, UI_Px(266.0f, 0.0f));
                    UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
                    UI_SetNextPadding(UI_InsetsMake(8.0f, 5.0f, 8.0f, 5.0f));
                    UI_SetNextBg(selected ? Theme_Alpha(Theme_Accent, 0.16f) : Theme_Alpha(Theme_Panel, 0.0f));
                    UI_SetNextBorderColor(selected ? Theme_Alpha(Theme_Accent, 0.55f) : Theme_Alpha(Theme_Line, 0.0f));
                    UI_SetNextTextColor(selected ? Theme_Text : Theme_Muted);
                    UI_TextSize(13.0f)
                    {
                        UI_Box *opt = UI_BoxMake(UI_BoxFlag_Clickable | UI_BoxFlag_Focusable |
                                                 UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder |
                                                 UI_BoxFlag_DrawText | UI_BoxFlag_DrawHotEffects |
                                                 UI_BoxFlag_Clip,
                                                 String8_Format(g_ui.frame_arena, "%.*s###planta_opt_%llu",
                                                                (int)pname.len, (char *)pname.data,
                                                                (unsigned long long)p->id));
                        if(UI_SigClicked(UI_SignalFromBox(opt)))
                        {
                            action->kind = AppAction_SetCroquisPlanta;
                            action->id = p->id;
                            g_ui.open_popup_key = UI_KeyZero();
                        }
                    }
                }
            }
        }
        UI_PopupEnd();
    }
    (void)doc;
    (void)now_ms;
}

function void
UiInspector_BuildPiece(App *app, Doc *doc, Edificio *e, Bloque *b, Croquis *croquis, Pieza *pieza,
                       AppUiAction *action)
{
    (void)e;
    (void)b;
    U64 now_ms = app->now_ms;
    UiInspector_EnsureEdits(app, doc, croquis, pieza);
    InspectorEdits *ed = &app->inspector;
    UiCanvas_EnsureTexture(app, doc, croquis->asset_id, now_ms);

    B8 complete = Pieza_HasRequired(pieza);
    String8 clave = Model_Trim(ModelStr256_View(&pieza->clave));
    String8 title = clave.len ? clave : S("Sin clave");

    UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
    UI_SetNextLayoutKind(UI_Layout_Row);
    UI_SetNextAlign(Axis2_Y, UI_Align_Center);
    UI_SetNextGap(8.0f);
    UI_SetNextPad(0.0f);
    UI_Box *head = UI_BoxMake(0, S("###insp_piece_head"));
    UI_Parent(head)
    {
        UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
        UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
        UI_SetNextLayoutKind(UI_Layout_Column);
        UI_SetNextGap(2.0f);
        UI_SetNextPad(0.0f);
        UI_Box *titles = UI_BoxMake(0, S("###insp_piece_titles"));
        UI_Parent(titles)
        {
            Ui_SectionLabel(S("Pieza seleccionada"));
            Ui_HeaderText(title, Theme_Text, 18.0f);
        }
        UI_SetNextHoverText(S("Eliminar pieza (Supr)"));
        if(UI_SigClicked(Ui_SmallButtonDanger(S("Eliminar##insp_del_piece"), false)))
        {
            action->kind = AppAction_RequestDeletePieza;
            action->id = croquis->id;
            action->id2 = pieza->id;
        }
    }

    UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
    UI_SetNextLayoutKind(UI_Layout_Row);
    UI_SetNextAlign(Axis2_Y, UI_Align_Center);
    UI_SetNextGap(8.0f);
    UI_SetNextPad(0.0f);
    UI_Box *status_row = UI_BoxMake(0, S("###insp_piece_status_row"));
    UI_Parent(status_row)
    {
        UI_TextSize(12.0f)
        {
            UI_TextColor(complete ? Theme_Ok : Theme_Danger)
            {
                UI_Text(String8_Format(g_ui.frame_arena, "%s###insp_piece_status",
                                       complete ? "Completa" : "Incompleta"));
            }
        }
        Ui_HintText(String8_Format(g_ui.frame_arena, "%u vértices",
                                   pieza->polygon_count));
    }

    UiInspector_PieceThumb(doc, croquis, pieza);

    PiezaValidation v = Pieza_Validate(pieza);
    if(!v.required_ok)
    {
        char msg[256];
        String8Buffer buf = String8Buffer_Fixed(msg, sizeof(msg) - 1);
        if(v.generador_invalid)
        {
            String8Buffer_PushV(g_ui.frame_arena, &buf,
                                "El Núm. de generador debe contener solo dígitos (0-9).");
        }
        else
        {
            const char *names[2] = {"Núm. de estimación", "Núm. de generador"};
            B8 missing[2] = {v.estimacion_missing, v.generador_missing};
            String8 list = UiInspector_MissingList(g_ui.frame_arena, names, missing, 2);
            String8Buffer_PushV(g_ui.frame_arena, &buf, "Faltan campos obligatorios: %.*s.",
                                (int)list.len, (char *)list.data);
        }
        Ui_AlertBox(String8{buf.data, buf.len}, Theme_Danger);
    }
    if(!v.optional_complete)
    {
        const char *names[4] = {"Clave", "Eje", "Área", "Referencia"};
        B8 missing[4] = {v.clave_missing, v.eje_missing, v.area_missing, v.referencia_missing};
        String8 list = UiInspector_MissingList(g_ui.frame_arena, names, missing, 4);
        String8 text = String8_Format(g_ui.frame_arena, "Campos opcionales vacíos: %.*s.",
                                      (int)list.len, (char *)list.data);
        Ui_AlertBox(text, Theme_Amber);
    }

    UiInspector_TextField(app, doc, "Clave", false, &ed->clave, "###insp_clave", "clave",
                          &pieza->clave, false, InspField_Clave, now_ms);
    UiInspector_TextField(app, doc, "Eje", false, &ed->eje, "###insp_eje", "eje",
                          &pieza->eje, false, InspField_Eje, now_ms);
    UiInspector_TextField(app, doc, "Área", false, &ed->area, "###insp_area", "area",
                          &pieza->area, false, InspField_Area, now_ms);
    UiInspector_TextField(app, doc, "Referencia", false, &ed->referencia, "###insp_ref",
                          "referencia", &pieza->referencia, false, InspField_Referencia, now_ms);
    UiInspector_TextField(app, doc, "Núm. de estimación", true, &ed->estimacion, "###insp_est",
                          "estimacion", &pieza->num_estimacion, v.estimacion_missing,
                          InspField_Estimacion, now_ms);
    UiInspector_TextField(app, doc, "Núm. de generador", true, &ed->generador, "###insp_gen",
                          "generador", &pieza->num_generador,
                          v.generador_missing || v.generador_invalid, InspField_Generador, now_ms);
    Ui_HintText(S("Estimación admite texto (por ejemplo 1 rev. 3). Generador: solo números."));

    UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
    UI_SetNextLayoutKind(UI_Layout_Row);
    UI_SetNextGap(8.0f);
    UI_SetNextPad(0.0f);
    UI_Box *save_row = UI_BoxMake(0, S("###insp_piece_save_row"));
    UI_Parent(save_row)
    {
        if(UI_SigClicked(Theme_ButtonPrimary(S("Guardar ficha##insp_save_piece"), false)))
        {
            action->kind = AppAction_SavePieza;
        }
    }
    Ui_HintText(S("Guardar ficha recorta espacios y valida los campos obligatorios y opcionales."));
}

function void
UiInspector_BuildCroquis(App *app, Doc *doc, Edificio *e, Bloque *b, Croquis *croquis,
                         AppUiAction *action)
{
    String8 ename = ModelStr512_View(&e->nombre);
    String8 bname = b ? ModelStr512_View(&b->nombre) : S("-");
    String8 cname = ModelStr512_View(&croquis->nombre);
    Ui_SectionLabel(String8_Format(g_ui.frame_arena, "%.*s / %.*s",
                                   (int)ename.len, (char *)ename.data,
                                   (int)bname.len, (char *)bname.data));
    Ui_HeaderText(cname, Theme_Text, 19.0f);
    Ui_HintText(String8_Format(g_ui.frame_arena, "Área de dibujo %d x %d px",
                               croquis->crop.w, croquis->crop.h));

    //--- Ubicación en planta
    Ui_HeaderText(S("Ubicación en planta"), Theme_Text, 14.0f);
    Ui_SectionLabel(S("Planta esquemática"));
    UiInspector_PlantaSelector(app, doc, e, croquis, action, app->now_ms);
    Planta *planta = Edificio_FindPlanta(e, croquis->planta_id);
    const char *location_hint = null;
    if(!planta) location_hint = "Este edificio todavía no tiene plantas o el croquis no tiene una asignada.";
    else if(croquis->has_cue) location_hint = "Ubicación marcada. Podés ajustarla cuando quieras.";
    else location_hint = "La planta está asignada, pero falta marcar la fachada.";
    Ui_HintText(String8_FromCString(location_hint));

    UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
    UI_SetNextLayoutKind(UI_Layout_Row);
    UI_SetNextGap(6.0f);
    UI_SetNextPad(0.0f);
    UI_Box *loc_actions = UI_BoxMake(0, S("###insp_loc_actions"));
    UI_Parent(loc_actions)
    {
        if(UI_SigClicked(Ui_SmallButtonPrimary(S("Ubicar en planta##insp_open_cue"), !planta)))
        {
            action->kind = AppAction_OpenCueEditor;
        }
        if(e->planta_count == 0)
        {
            if(UI_SigClicked(Ui_SmallButtonNeutral(S("+ Planta##insp_add_planta"), false)))
            {
                action->kind = AppAction_AddPlanta;
                action->id = e->id;
            }
        }
    }

    //--- Resumen
    Ui_HeaderText(S("Resumen"), Theme_Text, 14.0f);
    U32 total = croquis->pieza_count;
    U32 complete = 0;
    for(U32 i = 0; i < croquis->pieza_count; i += 1)
    {
        if(Pieza_HasRequired(&croquis->piezas[i])) complete += 1;
    }
    UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
    UI_SetNextLayoutKind(UI_Layout_Row);
    UI_SetNextGap(6.0f);
    UI_SetNextPad(0.0f);
    UI_Box *stats = UI_BoxMake(0, S("###insp_stats"));
    UI_Parent(stats)
    {
        const char *labels[3] = {"Total", "Completas", "Incompletas"};
        U32 values[3] = {total, complete, total - complete};
        Vec4F32 colors[3] = {Theme_Text, Theme_Ok, Theme_Danger};
        for(U32 i = 0; i < 3; i += 1)
        {
            UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
            UI_SetNextPrefSize(Axis2_Y, UI_Px(52.0f, 0.0f));
            UI_SetNextPadding(UI_InsetsMake(6.0f, 4.0f, 6.0f, 4.0f));
            UI_SetNextLayoutKind(UI_Layout_Column);
            UI_SetNextAlign(Axis2_X, UI_Align_Center);
            UI_SetNextGap(1.0f);
            UI_SetNextBg(Theme_Panel2);
            UI_SetNextBorderColor(Theme_Line);
            UI_TextSize(12.0f)
            {
                UI_Box *box = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder |
                                         UI_BoxFlag_Clip,
                                         String8_Format(g_ui.frame_arena, "###insp_stat_%u", i));
                UI_Parent(box)
                {
                    UI_TextSize(16.0f)
                    {
                        UI_TextColor(colors[i])
                        {
                            UI_Text(String8_Format(g_ui.frame_arena, "%u###insp_stat_val_%u", values[i], i));
                        }
                    }
                    UI_TextColor(Theme_Muted)
                    {
                        UI_Text(String8_Format(g_ui.frame_arena, "%s###insp_stat_lbl_%u", labels[i], i));
                    }
                }
            }
        }
    }

    UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
    UI_SetNextLayoutKind(UI_Layout_Row);
    UI_SetNextGap(8.0f);
    UI_SetNextPad(0.0f);
    UI_Box *summary_actions = UI_BoxMake(0, S("###insp_summary_actions"));
    UI_Parent(summary_actions)
    {
        if(UI_SigClicked(Theme_ButtonPrimary(S("Dibujar pieza##insp_draw"), false)))
        {
            action->kind = AppAction_SetTool;
            action->id = (U64)Tool_Polygon;
        }
    }
    Ui_HintText(S("Con la herramienta Pieza: clic agrega vértices; doble clic, Enter o clic en el primer vértice cierra. Esc cancela."));
}

function void
UiInspector_Build(App *app, AppUiAction *action)
{
    Doc *doc = App_ActiveDoc(app);
    F32 viewport_w = Rng2F32_Width(g_ui.viewport);
    F32 inspector_w = (viewport_w <= 1250.0f) ? 300.0f : 344.0f;

    UI_SetNextPrefSize(Axis2_X, UI_Px(inspector_w, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_Pct(1.0f, 1.0f));
    UI_SetNextPadding(UI_InsetsMake(14.0f, 14.0f, 14.0f, 14.0f));
    UI_SetNextGap(10.0f);
    UI_SetNextLayoutKind(UI_Layout_Column);
    UI_SetNextBg(Theme_Panel);
    UI_SetNextBorderColor(Theme_Line);
    UI_Box *inspector = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_Clip,
                                   S("###inspector"));
    UI_Parent(inspector)
    {
        Ui_HeaderText(S("Inspector"), Theme_Text, 16.0f);

        UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
        UI_SetNextPrefSize(Axis2_Y, UI_Fill(1.0f, 1.0f));
        UI_SetNextPad(0.0f);
        UI_SetNextGap(8.0f);
        UI_SetNextLayoutKind(UI_Layout_Column);
        UI_Box *scroll = UI_BoxMake(UI_BoxFlag_ScrollY | UI_BoxFlag_AllowOverflowY |
                                    UI_BoxFlag_Clip | UI_BoxFlag_ScrollbarGutter,
                                    S("###inspector_scroll"));
        UI_Parent(scroll)
        {
            if(!doc)
            {
                Ui_HintText(S("Sin documento activo."));
            }
            else
            {
                Edificio *e = Model_FindEdificio(&doc->model, doc->ui.sel_edificio);
                if(!e) e = doc->model.proyecto.edificio_count ? &doc->model.proyecto.edificios[0] : null;
                if(!e)
                {
                    Ui_SectionLabel(S("Proyecto"));
                    Ui_HeaderText(S("Sin edificios"), Theme_Text, 19.0f);
                    Ui_HintText(S("Creá un edificio / cuerpo para empezar."));
                    if(UI_SigClicked(Theme_ButtonPrimary(S("Nuevo edificio##insp_new_edif"), false)))
                    {
                        action->kind = AppAction_AddEdificio;
                    }
                }
                else
                {
                    Bloque *b = Edificio_FindBloque(e, doc->ui.sel_bloque);
                    if(!b && e->bloque_count) b = &e->bloques[0];
                    Croquis *croquis = b ? Bloque_FindCroquis(b, doc->ui.sel_croquis) : null;
                    if(!croquis && b && b->croquis_count) croquis = &b->croquis[0];
                    Pieza *pieza = croquis ? Croquis_FindPieza(croquis, doc->ui.sel_pieza) : null;
                    if(pieza)
                    {
                        UiInspector_BuildPiece(app, doc, e, b, croquis, pieza, action);
                    }
                    else if(croquis)
                    {
                        UiInspector_BuildCroquis(app, doc, e, b, croquis, action);
                    }
                    else
                    {
                        Ui_SectionLabel(S("Edificio"));
                        Ui_HeaderText(ModelStr512_View(&e->nombre), Theme_Text, 19.0f);
                        Ui_HintText(b ? String8_Format(g_ui.frame_arena, "Bloque: %.*s",
                                                       (int)ModelStr512_View(&b->nombre).len,
                                                       (char *)ModelStr512_View(&b->nombre).data)
                                      : S("Sin bloques"));

                        Ui_HeaderText(S("Bloques"), Theme_Text, 14.0f);
                        Ui_HintText(String8_Format(g_ui.frame_arena,
                                                   "%u bloques  ·  %u plantas",
                                                   e->bloque_count, e->planta_count));
                        UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
                        UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
                        UI_SetNextLayoutKind(UI_Layout_Row);
                        UI_SetNextGap(6.0f);
                        UI_SetNextPad(0.0f);
                        UI_Box *actions_row = UI_BoxMake(0, S("###insp_building_actions"));
                        UI_Parent(actions_row)
                        {
                            if(UI_SigClicked(Ui_SmallButtonNeutral(S("+ Bloque##insp_add_bloque"), false)))
                            {
                                action->kind = AppAction_AddBloque;
                                action->id = e->id;
                            }
                            if(UI_SigClicked(Ui_SmallButtonNeutral(S("+ Planta##insp_add_planta2"), false)))
                            {
                                action->kind = AppAction_AddPlanta;
                                action->id = e->id;
                            }
                        }

                        Ui_HeaderText(S("Croquis"), Theme_Text, 14.0f);
                        if(!b)
                        {
                            Ui_HintText(S("Creá un bloque para poder subir croquis."));
                        }
                        else if(b->croquis_count == 0)
                        {
                            Ui_HintText(S("Este bloque todavía no tiene croquis."));
                            if(UI_SigClicked(Theme_ButtonPrimary(S("Subir croquis##insp_add_croq"), false)))
                            {
                                action->kind = AppAction_AddCroquis;
                                action->id = e->id;
                                action->id2 = b->id;
                            }
                        }
                        else
                        {
                            Ui_HintText(S("Elegí un croquis en Estructura para ver su detalle."));
                        }
                    }
                }
            }
            UI_Scrollbar(scroll, Axis2_Y);
        }
    }
}
