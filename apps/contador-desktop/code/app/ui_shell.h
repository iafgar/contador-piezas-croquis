#pragma once

// Basic application shell for milestone 4: topbar, tab strip, empty states,
// empty panel layout, toasts and confirmation modal.

#include "app.h"

typedef struct UiShellCounts
{
    U32 edificios;
    U32 plantas;
    U32 bloques;
    U32 croquis;
    U32 piezas;
} UiShellCounts;

function UiShellCounts
UiShell_CountModel(const DocModel *model)
{
    UiShellCounts counts = {};
    if(!model) return counts;
    const Proyecto *project = &model->proyecto;
    counts.edificios = project->edificio_count;
    for(U32 ei = 0; ei < project->edificio_count; ei += 1)
    {
        const Edificio *e = &project->edificios[ei];
        counts.plantas += e->planta_count;
        counts.bloques += e->bloque_count;
        for(U32 bi = 0; bi < e->bloque_count; bi += 1)
        {
            const Bloque *b = &e->bloques[bi];
            counts.croquis += b->croquis_count;
            for(U32 ci = 0; ci < b->croquis_count; ci += 1)
            {
                counts.piezas += b->croquis[ci].pieza_count;
            }
        }
    }
    return counts;
}

function Vec4F32
UiShell_SaveColor(DocSaveState state)
{
    switch(state)
    {
        case DocSaveState_Dirty: return Theme_Amber;
        case DocSaveState_Saving: return Theme_Accent;
        case DocSaveState_Error: return Theme_Danger;
        default: return Theme_Ok;
    }
}

function String8
UiShell_SaveText(DocSaveState state)
{
    switch(state)
    {
        case DocSaveState_Dirty: return S("Cambios sin guardar");
        case DocSaveState_Saving: return S("Guardando…");
        case DocSaveState_Error: return S("Error al guardar");
        default: return S("Guardado");
    }
}

function String8
UiShell_Breadcrumb(Arena *arena, Doc *doc)
{
    if(!doc) return S("Sin documento");
    Proyecto *project = &doc->model.proyecto;
    if(project->edificio_count == 0) return S("Sin proyecto");

    Edificio *e = Model_FindEdificio(&doc->model, doc->ui.sel_edificio);
    if(!e) e = &project->edificios[0];
    String8 en = ModelStr512_View(&e->nombre);

    Bloque *b = null;
    if(doc->ui.sel_bloque != 0) b = Edificio_FindBloque(e, doc->ui.sel_bloque);
    if(!b && e->bloque_count > 0) b = &e->bloques[0];
    if(!b)
    {
        return String8_Format(arena, "%.*s / - / -", (int)en.len, (char *)en.data);
    }

    Croquis *c = null;
    if(doc->ui.sel_croquis != 0) c = Bloque_FindCroquis(b, doc->ui.sel_croquis);
    if(!c && b->croquis_count > 0) c = &b->croquis[0];
    String8 bn = ModelStr512_View(&b->nombre);
    if(!c)
    {
        return String8_Format(arena, "%.*s / %.*s / -", (int)en.len, (char *)en.data,
                              (int)bn.len, (char *)bn.data);
    }
    String8 cn = ModelStr512_View(&c->nombre);
    return String8_Format(arena, "%.*s / %.*s / %.*s", (int)en.len, (char *)en.data,
                          (int)bn.len, (char *)bn.data, (int)cn.len, (char *)cn.data);
}

function void
UiShell_PanelHeader(String8 title, Vec4F32 color, F32 size)
{
    UI_TextColor(color)
    {
        UI_TextSize(size)
        {
            UI_Text(title);
        }
    }
}

function void
UiShell_Topbar(App *app, AppUiAction *action)
{
    Doc *doc = App_ActiveDoc(app);

    UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_Px(58.0f, 1.0f));
    UI_SetNextPadding(UI_InsetsMake(14.0f, 0.0f, 14.0f, 0.0f));
    UI_SetNextLayoutKind(UI_Layout_Row);
    UI_SetNextAlign(Axis2_Y, UI_Align_Center);
    UI_SetNextGap(10.0f);
    UI_SetNextBg(Theme_Panel);
    UI_SetNextBorderColor(Theme_Line);

    UI_Box *bar = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_Clip,
                             S("###topbar"));
    UI_Parent(bar)
    {
        // Brand mark.
        UI_SetNextPrefSize(Axis2_X, UI_Px(32.0f, 1.0f));
        UI_SetNextPrefSize(Axis2_Y, UI_Px(32.0f, 1.0f));
        UI_SetNextPad(0.0f);
        UI_SetNextBg(Theme_Accent);
        UI_SetNextBorderColor(Theme_Accent);
        UI_SetNextTextColor(Theme_Bg);
        UI_TextSize(18.0f)
        {
            UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawText | UI_BoxFlag_TextCenter,
                       S("P##brand"));
        }

        UI_TextSize(17.0f)
        {
            UI_TextColor(Theme_Text)
            {
                UI_Text(S("Piezas###brand_title"));
            }
        }

        F32 viewport_w = Rng2F32_Width(g_ui.viewport);
        if(viewport_w > 1220.0f)
        {
            UI_TextSize(13.0f)
            {
                UI_TextColor(Theme_Muted)
                {
                    UI_Text(S("/ control de prefabricados###brand_sub"));
                }
            }
        }

        // Breadcrumbs (Edificio / Bloque / Croquis).
        UI_TextSize(13.0f)
        {
            UI_TextColor(Theme_Muted)
            {
                String8 crumbs = UiShell_Breadcrumb(g_ui.frame_arena, doc);
                UI_Text(String8_Format(g_ui.frame_arena, "%.*s###breadcrumbs",
                                       (int)crumbs.len, (char *)crumbs.data));
            }
        }

        // Push actions to the right.
        UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
        UI_SetNextPrefSize(Axis2_Y, UI_Px(1.0f, 0.0f));
        UI_SetNextPad(0.0f);
        UI_BoxMake(0, S("###topbar_fill"));

        UI_SetNextHoverText(S("Agrupa piezas por clave o referencia (hito 9)."));
        if(UI_SigClicked(Theme_ButtonGhost(S("Repetidas##top_rep"), false)))
        {
            action->kind = AppAction_ShowRepetidas;
        }

        UI_SetNextHoverText(S("Guardar y compactar (Ctrl+S)"));
        if(UI_SigClicked(Theme_ButtonPrimary(S("Guardar##top_save"), doc == null)))
        {
            action->kind = AppAction_Save;
        }

        UI_SetNextHoverText(S("Exportar una copia CBOR limpia"));
        if(UI_SigClicked(Theme_ButtonNeutral(S("Exportar##top_export"), doc == null)))
        {
            action->kind = AppAction_Export;
        }

        if(doc)
        {
            Vec4F32 state_color = UiShell_SaveColor(doc->save.state);
            String8 state_text = UiShell_SaveText(doc->save.state);

            UI_SetNextPrefSize(Axis2_X, UI_Px(8.0f, 0.0f));
            UI_SetNextPrefSize(Axis2_Y, UI_Px(8.0f, 0.0f));
            UI_SetNextPad(0.0f);
            UI_SetNextBg(state_color);
            UI_BoxMake(UI_BoxFlag_DrawBackground, S("###save_dot"));

            if(doc->save.state == DocSaveState_Error)
            {
                String8 detail = ErrorStatus_Message(&doc->save.save_error);
                UI_SetNextHoverText(detail);
            }
            UI_TextSize(13.0f)
            {
                UI_TextColor(state_color)
                {
                    UI_Text(String8_Format(g_ui.frame_arena, "%.*s###save_state",
                                           (int)state_text.len, (char *)state_text.data));
                }
            }
        }
        else
        {
            UI_TextSize(13.0f)
            {
                UI_TextColor(Theme_Muted)
                {
                    UI_Text(S("Sin documento activo###save_state"));
                }
            }
        }
    }
}

function void
UiShell_Tabs(App *app, AppUiAction *action)
{
    UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_Px(36.0f, 1.0f));
    UI_SetNextPadding(UI_InsetsMake(8.0f, 0.0f, 8.0f, 0.0f));
    UI_SetNextLayoutKind(UI_Layout_Row);
    UI_SetNextAlign(Axis2_Y, UI_Align_Center);
    UI_SetNextGap(6.0f);
    UI_SetNextBg(Theme_Panel);
    UI_SetNextBorderColor(Theme_Line);

    UI_Box *strip = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_Clip,
                               S("###tab_strip"));
    UI_Parent(strip)
    {
        UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
        UI_SetNextPrefSize(Axis2_Y, UI_Pct(1.0f, 1.0f));
        UI_SetNextPad(0.0f);
        UI_SetNextGap(3.0f);
        UI_SetNextLayoutKind(UI_Layout_Row);
        UI_SetNextAlign(Axis2_Y, UI_Align_Center);

        UI_Box *tabs = UI_BoxMake(UI_BoxFlag_ScrollX | UI_BoxFlag_AllowOverflowX |
                                  UI_BoxFlag_Clip | UI_BoxFlag_LayoutRow,
                                  S("###tabs_scroll"));
        UI_Parent(tabs)
        {
            if(app->doc_count == 0)
            {
                UI_SetNextPadding(UI_PaddingXY(8.0f, 0.0f));
                UI_TextSize(12.0f)
                {
                    UI_TextColor(Theme_Muted)
                    {
                        UI_Text(S("Sin documentos abiertos###tabs_empty"));
                    }
                }
            }

            for(U32 i = 0; i < app->doc_count; i += 1)
            {
                Doc *doc = &app->docs[i];
                B8 active = (i == app->active_doc);
                Vec4F32 state_color = UiShell_SaveColor(doc->save.state);

                UI_SetNextPrefSize(Axis2_X, UI_SizeAuto());
                UI_SetNextPrefSize(Axis2_Y, UI_Px(28.0f, 1.0f));
                UI_SetNextPadding(UI_InsetsMake(8.0f, 0.0f, 5.0f, 0.0f));
                UI_SetNextLayoutKind(UI_Layout_Row);
                UI_SetNextAlign(Axis2_Y, UI_Align_Center);
                UI_SetNextGap(6.0f);
                UI_SetNextBg(active ? Theme_Panel2 : Theme_Alpha(Theme_Panel, 0.0f));
                UI_SetNextBorderColor(active ? Theme_Line : Theme_Alpha(Theme_Line, 0.0f));

                UI_Box *tab = UI_BoxMake(UI_BoxFlag_Clickable | UI_BoxFlag_Focusable |
                                         UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder |
                                         UI_BoxFlag_DrawHotEffects | UI_BoxFlag_Clip,
                                         String8_Format(g_ui.frame_arena, "###tab_%llu", (unsigned long long)doc->id));

                // Register the tab hot area before children so the close button wins over it.
                UI_Signal tab_sig = UI_SignalFromBox(tab);
                if(UI_SigClicked(tab_sig))
                {
                    action->kind = AppAction_SwitchTab;
                    action->index = i;
                }

                UI_Parent(tab)
                {
                    String8 base = App_PathBasename(doc->path);
                    String8 label = {};
                    if(base.len <= 26)
                    {
                        label = String8_Format(g_ui.frame_arena, "%.*s###tab_label_%llu",
                                               (int)base.len, (char *)base.data, (unsigned long long)doc->id);
                    }
                    else
                    {
                        label = String8_Format(g_ui.frame_arena, "%.*s...###tab_label_%llu",
                                               23, (char *)base.data, (unsigned long long)doc->id);
                    }
                    UI_TextSize(13.0f)
                    {
                        UI_TextColor(active ? Theme_Text : Theme_Muted)
                        {
                            UI_Text(label);
                        }
                    }

                    F32 dot_alpha = (doc->save.state == DocSaveState_Saved) ? 0.0f : 1.0f;
                    UI_SetNextPrefSize(Axis2_X, UI_Px(7.0f, 0.0f));
                    UI_SetNextPrefSize(Axis2_Y, UI_Px(7.0f, 0.0f));
                    UI_SetNextPad(0.0f);
                    UI_SetNextBg(Theme_Alpha(state_color, dot_alpha));
                    UI_BoxMake(UI_BoxFlag_DrawBackground, S("###tab_state_dot"));

                    UI_SetNextPrefSize(Axis2_X, UI_Px(18.0f, 0.0f));
                    UI_SetNextPrefSize(Axis2_Y, UI_Px(18.0f, 0.0f));
                    UI_SetNextPad(0.0f);
                    UI_SetNextBg(Theme_Alpha(Theme_Panel2, 0.0f));
                    UI_SetNextBorderColor(Theme_Alpha(Theme_Line, 0.0f));
                    UI_SetNextTextColor(Theme_Muted);
                    UI_SetNextHoverText(S("Cerrar pestaña"));
                    UI_TextSize(12.0f)
                    {
                        UI_Box *close_box = UI_BoxMake(UI_BoxFlag_Clickable | UI_BoxFlag_Focusable |
                                                       UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder |
                                                       UI_BoxFlag_DrawText | UI_BoxFlag_DrawHotEffects |
                                                       UI_BoxFlag_TextCenter,
                                                       String8_Format(g_ui.frame_arena, "x###tab_close_%llu",
                                                                      (unsigned long long)doc->id));
                        UI_Signal close_sig = UI_SignalFromBox(close_box);
                        if(UI_SigClicked(close_sig))
                        {
                            action->kind = AppAction_CloseDoc;
                            action->index = i;
                        }
                    }
                }
            }

            UI_Scrollbar(tabs, Axis2_X);
        }

        UI_SetNextHoverText(S("Nuevo documento (.cbor)"));
        if(UI_SigClicked(Theme_ButtonGhost(S("+##tab_new"), false)))
        {
            action->kind = AppAction_NewDoc;
        }

        UI_SetNextHoverText(S("Abrir documento .cbor (Ctrl+O)"));
        if(UI_SigClicked(Theme_ButtonGhost(S("Abrir...##tab_open"), false)))
        {
            action->kind = AppAction_OpenDialog;
        }
    }
}

function void
UiShell_Sidebar(App *app, AppUiAction *action)
{
    Doc *doc = App_ActiveDoc(app);
    F32 viewport_w = Rng2F32_Width(g_ui.viewport);
    F32 sidebar_w = (viewport_w <= 1250.0f) ? 240.0f : 286.0f;

    UI_SetNextPrefSize(Axis2_X, UI_Px(sidebar_w, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_Pct(1.0f, 1.0f));
    UI_SetNextPadding(UI_InsetsMake(12.0f, 12.0f, 12.0f, 12.0f));
    UI_SetNextGap(8.0f);
    UI_SetNextLayoutKind(UI_Layout_Column);
    UI_SetNextBg(Theme_Panel);
    UI_SetNextBorderColor(Theme_Line);

    UI_Box *sidebar = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_Clip,
                                 S("###sidebar"));
    UI_Parent(sidebar)
    {
        UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
        UI_SetNextLayoutKind(UI_Layout_Row);
        UI_SetNextAlign(Axis2_Y, UI_Align_Center);
        UI_SetNextGap(6.0f);
        UI_SetNextPad(0.0f);
        UI_Box *header = UI_BoxMake(0, S("###sidebar_header"));
        UI_Parent(header)
        {
            UiShell_PanelHeader(S("Estructura"), Theme_Text, 16.0f);

            UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
            UI_SetNextPrefSize(Axis2_Y, UI_Px(1.0f, 0.0f));
            UI_SetNextPad(0.0f);
            UI_BoxMake(0, S("###sidebar_header_fill"));

            UI_SetNextHoverText(S("Nuevo edificio"));
            if(UI_SigClicked(Theme_ButtonGhost(S("+##side_add_edif"), doc == null)))
            {
                action->kind = AppAction_AddEdificio;
            }
        }

        if(!doc)
        {
            UI_TextSize(12.0f)
            {
                UI_TextColor(Theme_Muted)
                {
                    UI_Text(S("Sin documento abierto."));
                    UI_Text(S("Creá o abrí un .cbor para empezar."));
                }
            }
        }
        else if(doc->model.proyecto.edificio_count == 0)
        {
            UI_TextSize(12.0f)
            {
                UI_TextColor(Theme_Muted)
                {
                    UI_Text(S("Todavía no hay edificios."));
                }
            }
        }
        else
        {
            UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
            UI_SetNextPrefSize(Axis2_Y, UI_Fill(1.0f, 1.0f));
            UI_SetNextPad(0.0f);
            UI_SetNextGap(4.0f);
            UI_SetNextLayoutKind(UI_Layout_Column);
            UI_Box *list = UI_BoxMake(UI_BoxFlag_ScrollY | UI_BoxFlag_AllowOverflowY | UI_BoxFlag_Clip,
                                      S("###sidebar_list"));
            UI_Parent(list)
            {
                Proyecto *project = &doc->model.proyecto;
                for(U32 i = 0; i < project->edificio_count; i += 1)
                {
                    Edificio *e = &project->edificios[i];
                    B8 selected = (e->id == doc->ui.sel_edificio);
                    String8 name = ModelStr512_View(&e->nombre);

                    UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
                    UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
                    UI_SetNextPadding(UI_InsetsMake(8.0f, 6.0f, 8.0f, 6.0f));
                    UI_SetNextBg(selected ? Theme_Alpha(Theme_Accent, 0.14f) : Theme_Alpha(Theme_Panel, 0.0f));
                    UI_SetNextBorderColor(selected ? Theme_Alpha(Theme_Accent, 0.55f) : Theme_Alpha(Theme_Line, 0.0f));
                    UI_SetNextTextColor(selected ? Theme_Text : Theme_Muted);
                    UI_TextSize(13.0f)
                    {
                        UI_Box *row = UI_BoxMake(UI_BoxFlag_Clickable | UI_BoxFlag_Focusable |
                                                 UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder |
                                                 UI_BoxFlag_DrawText | UI_BoxFlag_DrawHotEffects |
                                                 UI_BoxFlag_Clip,
                                                 String8_Format(g_ui.frame_arena, "%.*s###edif_%llu",
                                                                (int)name.len, (char *)name.data,
                                                                (unsigned long long)e->id));
                        if(UI_SigClicked(UI_SignalFromBox(row)))
                        {
                            action->kind = AppAction_SelectEdificio;
                            action->id = e->id;
                        }
                    }
                }
                UI_Scrollbar(list, Axis2_Y);
            }
        }
    }
}

function void
UiShell_Center(App *app, AppUiAction *action)
{
    Doc *doc = App_ActiveDoc(app);

    UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_Pct(1.0f, 1.0f));
    UI_SetNextPad(0.0f);
    UI_SetNextGap(0.0f);
    UI_SetNextLayoutKind(UI_Layout_Column);
    UI_Box *center = UI_BoxMake(0, S("###center"));
    UI_Parent(center)
    {
        // Main canvas placeholder.
        UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
        UI_SetNextPrefSize(Axis2_Y, UI_Fill(1.0f, 1.0f));
        UI_SetNextPad(0.0f);
        UI_SetNextLayoutKind(UI_Layout_Overlay);
        UI_SetNextAlign(Axis2_X, UI_Align_Center);
        UI_SetNextAlign(Axis2_Y, UI_Align_Center);
        UI_SetNextBg(Theme_Bg);
        UI_Box *canvas_host = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_Clip,
                                         S("###canvas_host"));
        UI_Parent(canvas_host)
        {
            UI_SetNextPrefSize(Axis2_X, UI_Px(560.0f, 1.0f));
            UI_SetNextPad(UI_Em(1.4f));
            UI_SetNextGap(UI_Em(0.65f));
            UI_SetNextLayoutKind(UI_Layout_Column);
            UI_SetNextAlign(Axis2_X, UI_Align_Center);
            UI_SetNextBg(Theme_Panel);
            UI_SetNextBorderColor(Theme_Line);

            UI_Box *card = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_Clip,
                                      S("###center_card"));
            UI_Parent(card)
            {
                if(!doc)
                {
                    UiShell_PanelHeader(S("Contador de piezas"), Theme_Text, 22.0f);
                    UI_TextSize(14.0f)
                    {
                        UI_TextColor(Theme_Muted)
                        {
                            UI_Text(S("Creá un documento .cbor o abrí uno existente."));
                            UI_Text(S("Cada documento vive en su propia pestaña y se autoguarda."));
                        }
                    }

                    UI_SetNextPrefSize(Axis2_X, UI_ChildrenSum(0.0f));
                    UI_SetNextLayoutKind(UI_Layout_Row);
                    UI_SetNextGap(8.0f);
                    UI_SetNextPad(0.0f);
                    UI_Box *row = UI_BoxMake(0, S("###welcome_actions"));
                    UI_Parent(row)
                    {
                        if(UI_SigClicked(Theme_ButtonPrimary(S("Nuevo##welcome_new"), false)))
                        {
                            action->kind = AppAction_NewDoc;
                        }
                        if(UI_SigClicked(Theme_ButtonNeutral(S("Abrir...##welcome_open"), false)))
                        {
                            action->kind = AppAction_OpenDialog;
                        }
                        if(UI_SigClicked(Theme_ButtonGhost(S("Cargar ejemplo##welcome_example"), false)))
                        {
                            action->kind = AppAction_ShowExample;
                        }
                    }
                }
                else if(doc->model.proyecto.edificio_count == 0)
                {
                    UiShell_PanelHeader(S("Documento vacío"), Theme_Text, 21.0f);
                    UI_TextSize(14.0f)
                    {
                        UI_TextColor(Theme_Muted)
                        {
                            UI_Text(S("Agregá un edificio para empezar a organizar bloques y croquis."));
                        }
                    }
                    if(UI_SigClicked(Theme_ButtonPrimary(S("Nuevo edificio##empty_add"), false)))
                    {
                        action->kind = AppAction_AddEdificio;
                    }
                }
                else
                {
                    UiShellCounts counts = UiShell_CountModel(&doc->model);
                    UiShell_PanelHeader(S("Sin croquis seleccionado"), Theme_Text, 21.0f);
                    UI_TextSize(14.0f)
                    {
                        UI_TextColor(Theme_Muted)
                        {
                            UI_Text(String8_Format(g_ui.frame_arena,
                                                   "Edificios: %u  ·  Bloques: %u  ·  Croquis: %u  ·  Piezas: %u",
                                                   counts.edificios, counts.bloques, counts.croquis, counts.piezas));
                            UI_Text(S("El árbol completo, el canvas y el inspector llegan en el hito 6."));
                        }
                    }
                }
            }
        }

        // Pieces tray placeholder.
        UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
        UI_SetNextPrefSize(Axis2_Y, UI_Px(170.0f, 1.0f));
        UI_SetNextPadding(UI_InsetsMake(12.0f, 12.0f, 12.0f, 12.0f));
        UI_SetNextGap(6.0f);
        UI_SetNextLayoutKind(UI_Layout_Column);
        UI_SetNextBg(Theme_Panel);
        UI_SetNextBorderColor(Theme_Line);
        UI_Box *tray = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_Clip,
                                  S("###pieces_tray"));
        UI_Parent(tray)
        {
            UiShell_PanelHeader(S("Piezas (0)"), Theme_Text, 15.0f);
            UI_TextSize(12.0f)
            {
                UI_TextColor(Theme_Muted)
                {
                    UI_Text(S("Las piezas del croquis activo aparecerán en esta lista."));
                }
            }
        }
    }
}

function void
UiShell_Inspector(App *app)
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
        UiShell_PanelHeader(S("Inspector"), Theme_Text, 16.0f);

        if(!doc)
        {
            UI_TextSize(13.0f)
            {
                UI_TextColor(Theme_Muted)
                {
                    UI_Text(S("Sin documento activo."));
                }
            }
        }
        else
        {
            Edificio *e = Model_FindEdificio(&doc->model, doc->ui.sel_edificio);
            if(!e)
            {
                UI_TextSize(13.0f)
                {
                    UI_TextColor(Theme_Muted)
                    {
                        UI_Text(S("Sin selección."));
                        UI_Text(S("Elegí un edificio en Estructura o creá uno nuevo."));
                    }
                }
            }
            else
            {
                UiShell_PanelHeader(S("Edificio seleccionado"), Theme_Muted, 12.0f);
                String8 name = ModelStr512_View(&e->nombre);
                UI_TextSize(16.0f)
                {
                    UI_TextColor(Theme_Text)
                    {
                        UI_Text(String8_Format(g_ui.frame_arena, "%.*s###insp_edif_name",
                                               (int)name.len, (char *)name.data));
                    }
                }
                UI_TextSize(13.0f)
                {
                    UI_TextColor(Theme_Muted)
                    {
                        UI_Text(String8_Format(g_ui.frame_arena, "Bloques: %u  ·  Plantas: %u",
                                               e->bloque_count, e->planta_count));
                        UI_Text(S("La edición completa del inspector llega en el hito 6."));
                    }
                }
            }
        }
    }
}

function void
UiShell_Body(App *app, AppUiAction *action)
{
    UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_Fill(1.0f, 1.0f));
    UI_SetNextPad(0.0f);
    UI_SetNextGap(0.0f);
    UI_SetNextLayoutKind(UI_Layout_Row);

    UI_Box *body = UI_BoxMake(0, S("###body"));
    UI_Parent(body)
    {
        UiShell_Sidebar(app, action);
        UiShell_Center(app, action);
        UiShell_Inspector(app);
    }
}

function void
UiShell_Toasts(App *app, U64 now_ms)
{
    (void)now_ms;
    if(app->toasts.count == 0) return;

    UI_SetNextFlags(UI_BoxFlag_Floating | UI_BoxFlag_PointerPassthrough);
    UI_SetNextAttachViewport(UI_Anchor_BottomCenter, UI_Anchor_BottomCenter, V2(0.0f, -18.0f));
    UI_SetNextLayoutKind(UI_Layout_Column);
    UI_SetNextAlign(Axis2_X, UI_Align_Center);
    UI_SetNextGap(6.0f);
    UI_SetNextPad(0.0f);
    UI_Box *stack = UI_BoxMake(0, S("###toast_stack"));
    UI_Parent(stack)
    {
        for(U32 i = 0; i < app->toasts.count; i += 1)
        {
            Toast *toast = &app->toasts.items[i];
            Vec4F32 accent = Theme_Accent;
            switch(toast->kind)
            {
                case Toast_Success: accent = Theme_Ok; break;
                case Toast_Warn: accent = Theme_Amber; break;
                case Toast_Error: accent = Theme_Danger; break;
                default: break;
            }

            UI_SetNextFlags(UI_BoxFlag_PointerPassthrough);
            UI_SetNextPadding(UI_InsetsMake(14.0f, 9.0f, 14.0f, 9.0f));
            UI_SetNextBg(Theme_Panel2);
            UI_SetNextBorderColor(accent);
            UI_SetNextTextColor(Theme_Text);
            UI_TextSize(13.0f)
            {
                String8 label = String8_Format(g_ui.frame_arena, "%.*s###toast_%llu_%u",
                                               (int)toast->text_len, toast->text,
                                               (unsigned long long)toast->created_ms, i);
                UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder |
                           UI_BoxFlag_DrawText | UI_BoxFlag_TextCenter | UI_BoxFlag_Clip,
                           label);
            }
        }
    }
}

function void
UiShell_Confirm(App *app, AppUiAction *action)
{
    // Ignore any action captured behind the modal this frame.
    *action = {};

    UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_Pct(1.0f, 1.0f));
    UI_SetNextPad(0.0f);
    UI_SetNextLayoutKind(UI_Layout_Overlay);
    UI_SetNextAlign(Axis2_X, UI_Align_Center);
    UI_SetNextAlign(Axis2_Y, UI_Align_Center);
    UI_SetNextBg(Theme_Alpha(Theme_Bg, 0.72f));

    UI_Box *dim = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_Clickable, S("###confirm_dim"));
    UI_Parent(dim)
    {
        UI_SetNextPrefSize(Axis2_X, UI_Px(680.0f, 1.0f));
        UI_SetNextPad(UI_Em(1.3f));
        UI_SetNextGap(UI_Em(0.7f));
        UI_SetNextLayoutKind(UI_Layout_Column);
        UI_SetNextBg(Theme_Panel2);
        UI_SetNextBorderColor(Theme_Line);

        UI_Box *panel = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_Clip,
                                   S("###confirm_panel"));
        UI_Parent(panel)
        {
            UiShell_PanelHeader(App_TextView(app->confirm.title, app->confirm.title_len), Theme_Text, 19.0f);
            UI_TextSize(14.0f)
            {
                UI_TextColor(Theme_Muted)
                {
                    UI_Text(String8_Format(g_ui.frame_arena, "%.*s###confirm_message",
                                           (int)app->confirm.message_len, app->confirm.message));
                }
            }

            UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
            UI_SetNextLayoutKind(UI_Layout_Row);
            UI_SetNextGap(8.0f);
            UI_SetNextPad(0.0f);
            UI_Box *buttons = UI_BoxMake(0, S("###confirm_buttons"));
            UI_Parent(buttons)
            {
                UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
                UI_SetNextPrefSize(Axis2_Y, UI_Px(1.0f, 0.0f));
                UI_SetNextPad(0.0f);
                UI_BoxMake(0, S("###confirm_buttons_fill"));

                if(UI_SigClicked(Theme_ButtonNeutral(
                        String8_Format(g_ui.frame_arena, "%.*s##confirm_cancel",
                                       (int)app->confirm.cancel_len, app->confirm.cancel_label), false)))
                {
                    action->kind = AppAction_ConfirmCancel;
                }
                if(UI_SigClicked(Theme_ButtonDanger(
                        String8_Format(g_ui.frame_arena, "%.*s##confirm_accept",
                                       (int)app->confirm.confirm_len, app->confirm.confirm_label), false)))
                {
                    action->kind = AppAction_ConfirmAccept;
                }
            }
        }
    }
}

function void
UI_ShellBuild(App *app, U64 now_ms, AppUiAction *action)
{
    *action = {};

    UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_Pct(1.0f, 1.0f));
    UI_SetNextPad(0.0f);
    UI_SetNextGap(0.0f);
    UI_SetNextLayoutKind(UI_Layout_Overlay);
    UI_SetNextBg(Theme_Bg);

    UI_Box *root = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_Clip, S("###app_root"));
    UI_Parent(root)
    {
        UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
        UI_SetNextPrefSize(Axis2_Y, UI_Pct(1.0f, 1.0f));
        UI_SetNextPad(0.0f);
        UI_SetNextGap(0.0f);
        UI_SetNextLayoutKind(UI_Layout_Column);
        UI_Box *shell = UI_BoxMake(0, S("###app_shell"));
        UI_Parent(shell)
        {
            UiShell_Topbar(app, action);
            UiShell_Tabs(app, action);
            UiShell_Body(app, action);
        }

        if(app->confirm.active)
        {
            UiShell_Confirm(app, action);
        }

        // Toasts are built last so they stay readable above the modal dim layer.
        UiShell_Toasts(app, now_ms);
    }
}
