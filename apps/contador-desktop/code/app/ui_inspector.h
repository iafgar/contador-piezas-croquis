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
UiInspector_TextField(App *app, Doc *doc, String8 label, B8 required, UI_TextEdit *edit,
                      UI_Key key, FixStr256 *dst, B8 invalid, InspectorField field, U64 now_ms)
{
    UI_FieldOpt opt = UI_FieldOptDefault();
    opt.label = label;
    opt.required = required;
    opt.invalid = invalid;
    UI_Signal sig = UI_LabeledTextInput(key, edit, opt);
    if(app->inspector.focus_request == field && sig.box)
    {
        g_ui.focus_key = sig.box->key;
        app->inspector.focus_request = InspField_None;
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
    Rng2F32 uv = {};
    if(tex && asset)
    {
        PiezaBBox bbox = Pieza_BBox(pieza);
        uv = Image_ThumbUV(asset, croquis->crop, bbox);
        if(uv.p1.x <= uv.p0.x || uv.p1.y <= uv.p0.y)
        {
            uv = Rng2F32_FromXYWH(0.0f, 0.0f, 1.0f, 1.0f);
        }
    }
    Ui_ImageThumb(tex, uv, UI_Fill(1.0f, 1.0f), UI_Px(132.0f, 1.0f),
                  S("Sin miniatura###insp_no_thumb"));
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
    (void)doc;
    (void)now_ms;
    Planta *current = Edificio_FindPlanta(e, croquis->planta_id);
    String8 label = current ? ModelStr512_View(&current->nombre) : S("- Sin planta -");
    String8 trigger_label = String8_Format(g_ui.frame_arena, "Planta: %.*s  v",
                                           (int)label.len, (char *)label.data);

    U32 option_count = e->planta_count + 1;
    UI_SelectOption *options = PushArrayZero(g_ui.frame_arena, UI_SelectOption, option_count);
    options[0].label = S("- Sin planta -");
    options[0].value = 0;
    for(U32 pi = 0; pi < e->planta_count; pi += 1)
    {
        Planta *p = &e->plantas[pi];
        options[pi + 1].label = ModelStr512_View(&p->nombre);
        options[pi + 1].value = p->id;
    }

    UI_SelectOpt opt = UI_SelectOptDefault();
    UI_SelectResult picked = UI_Select(UI_KeyFromCString("###croquis_planta_select"),
                                       trigger_label, options, option_count,
                                       croquis->planta_id, opt);
    if(picked.changed)
    {
        action->kind = AppAction_SetCroquisPlanta;
        action->id = picked.value;
    }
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

    UiInspector_TextField(app, doc, S("Clave"), false, &ed->clave,
                          UI_KeyFromCString("###insp_clave"), &pieza->clave, false,
                          InspField_Clave, now_ms);
    UiInspector_TextField(app, doc, S("Eje"), false, &ed->eje,
                          UI_KeyFromCString("###insp_eje"), &pieza->eje, false,
                          InspField_Eje, now_ms);
    UiInspector_TextField(app, doc, S("Área"), false, &ed->area,
                          UI_KeyFromCString("###insp_area"), &pieza->area, false,
                          InspField_Area, now_ms);
    UiInspector_TextField(app, doc, S("Referencia"), false, &ed->referencia,
                          UI_KeyFromCString("###insp_ref"), &pieza->referencia, false,
                          InspField_Referencia, now_ms);
    UiInspector_TextField(app, doc, S("Núm. de estimación"), true, &ed->estimacion,
                          UI_KeyFromCString("###insp_est"), &pieza->num_estimacion,
                          v.estimacion_missing, InspField_Estimacion, now_ms);
    UiInspector_TextField(app, doc, S("Núm. de generador"), true, &ed->generador,
                          UI_KeyFromCString("###insp_gen"), &pieza->num_generador,
                          v.generador_missing || v.generador_invalid,
                          InspField_Generador, now_ms);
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
            UI_SetNextCornerRadius(Theme_Radius_Sm);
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
                if(!e)
                {
                    Ui_SectionLabel(S("Proyecto"));
                    if(doc->model.proyecto.edificio_count == 0)
                    {
                        Ui_HeaderText(S("Sin edificios"), Theme_Text, 19.0f);
                        Ui_HintText(S("Usá + Edificio al final del árbol para empezar."));
                    }
                    else
                    {
                        Ui_HeaderText(S("Sin selección"), Theme_Text, 19.0f);
                        Ui_HintText(S("Seleccioná un edificio, bloque o croquis en el árbol."));
                    }
                }
                else
                {
                    Bloque *b = Edificio_FindBloque(e, doc->ui.sel_bloque);
                    Croquis *croquis = b ? Bloque_FindCroquis(b, doc->ui.sel_croquis) : null;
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

                        Ui_HeaderText(S("Croquis"), Theme_Text, 14.0f);
                        if(!b)
                        {
                            Ui_HintText(S("Clic derecho en el edificio para crear un bloque."));
                        }
                        else if(b->croquis_count == 0)
                        {
                            Ui_HintText(S("Este bloque todavía no tiene croquis. Clic derecho en el bloque para añadir uno."));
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
