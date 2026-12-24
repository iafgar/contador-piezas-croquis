#pragma once

// Left sidebar: Estructura tree + Plantas + quick guide button (hito 6-7).

#include "app.h"

function void
UiTree_ActionRow(Arena *arena, AppUiAction *action, U32 depth, U64 edificio_id, U64 bloque_id)
{
    UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
    UI_SetNextPadding(UI_InsetsMake(8.0f + (F32)depth * 14.0f, 2.0f, 4.0f, 2.0f));
    UI_SetNextLayoutKind(UI_Layout_Row);
    UI_SetNextGap(5.0f);
    UI_SetNextPad(0.0f);
    UI_Box *row = UI_BoxMake(0, String8_Format(arena, "###tree_actions_%llu_%llu", 
                                               (unsigned long long)edificio_id,
                                               (unsigned long long)bloque_id));
    UI_Parent(row)
    {
        if(bloque_id == 0)
        {
            UI_SetNextHoverText(S("Nuevo bloque"));
            if(UI_SigClicked(Ui_SmallButtonPrimary(
                    String8_Format(arena, "+B##add_bloque_%llu", (unsigned long long)edificio_id), false)))
            {
                action->kind = AppAction_AddBloque;
                action->id = edificio_id;
            }
            UI_SetNextHoverText(S("Nueva planta esquemática"));
            if(UI_SigClicked(Ui_SmallButtonNeutral(
                    String8_Format(arena, "+P##add_planta_%llu", (unsigned long long)edificio_id), false)))
            {
                action->kind = AppAction_AddPlanta;
                action->id = edificio_id;
            }
            UI_SetNextHoverText(S("Renombrar edificio"));
            if(UI_SigClicked(Ui_SmallButtonGhost(
                    String8_Format(arena, "Ren##ren_edif_%llu", (unsigned long long)edificio_id), false)))
            {
                action->kind = AppAction_RenameEdificio;
                action->id = edificio_id;
            }
            UI_SetNextHoverText(S("Eliminar edificio"));
            if(UI_SigClicked(Ui_SmallButtonDanger(
                    String8_Format(arena, "Elim##del_edif_%llu", (unsigned long long)edificio_id), false)))
            {
                action->kind = AppAction_RequestDeleteEdificio;
                action->id = edificio_id;
            }
        }
        else
        {
            UI_SetNextHoverText(S("Subir croquis"));
            if(UI_SigClicked(Ui_SmallButtonPrimary(
                    String8_Format(arena, "+C##add_croq_%llu_%llu", (unsigned long long)edificio_id,
                                   (unsigned long long)bloque_id), false)))
            {
                action->kind = AppAction_AddCroquis;
                action->id = edificio_id;
                action->id2 = bloque_id;
            }
            UI_SetNextHoverText(S("Renombrar bloque"));
            if(UI_SigClicked(Ui_SmallButtonGhost(
                    String8_Format(arena, "Ren##ren_bloq_%llu_%llu", (unsigned long long)edificio_id,
                                   (unsigned long long)bloque_id), false)))
            {
                action->kind = AppAction_RenameBloque;
                action->id = edificio_id;
                action->id2 = bloque_id;
            }
            UI_SetNextHoverText(S("Eliminar bloque"));
            if(UI_SigClicked(Ui_SmallButtonDanger(
                    String8_Format(arena, "Elim##del_bloq_%llu_%llu", (unsigned long long)edificio_id,
                                   (unsigned long long)bloque_id), false)))
            {
                action->kind = AppAction_RequestDeleteBloque;
                action->id = edificio_id;
                action->id2 = bloque_id;
            }
        }
    }
}

function void
UiTree_CroquisActions(AppUiAction *action, U64 croquis_id)
{
    UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
    UI_SetNextPadding(UI_InsetsMake(34.0f, 2.0f, 4.0f, 2.0f));
    UI_SetNextLayoutKind(UI_Layout_Row);
    UI_SetNextGap(5.0f);
    UI_SetNextPad(0.0f);
    UI_Box *row = UI_BoxMake(0, String8_Format(g_ui.frame_arena, "###tree_croq_actions_%llu",
                                               (unsigned long long)croquis_id));
    UI_Parent(row)
    {
        if(UI_SigClicked(Ui_SmallButtonGhost(
                String8_Format(g_ui.frame_arena, "Ren##ren_croq_%llu", (unsigned long long)croquis_id), false)))
        {
            action->kind = AppAction_RenameCroquis;
            action->id = croquis_id;
        }
        if(UI_SigClicked(Ui_SmallButtonDanger(
                String8_Format(g_ui.frame_arena, "Elim##del_croq_%llu", (unsigned long long)croquis_id), false)))
        {
            action->kind = AppAction_RequestDeleteCroquis;
            action->id = croquis_id;
        }
    }
}

function void
UiTree_Sidebar(App *app, AppUiAction *action)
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
        UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
        UI_SetNextLayoutKind(UI_Layout_Row);
        UI_SetNextAlign(Axis2_Y, UI_Align_Center);
        UI_SetNextGap(6.0f);
        UI_SetNextPad(0.0f);
        UI_Box *header = UI_BoxMake(0, S("###sidebar_header"));
        UI_Parent(header)
        {
            Ui_HeaderText(S("Estructura"), Theme_Text, 16.0f);
            UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
            UI_SetNextPrefSize(Axis2_Y, UI_Px(1.0f, 0.0f));
            UI_SetNextPad(0.0f);
            UI_BoxMake(0, S("###sidebar_header_fill"));
            UI_SetNextHoverText(S("Nuevo edificio"));
            if(UI_SigClicked(Ui_SmallButtonGhost(S("+###side_add_edif"), doc == null)))
            {
                action->kind = AppAction_AddEdificio;
            }
        }

        if(!doc)
        {
            Ui_HintText(S("Sin documento abierto."));
            Ui_HintText(S("Creá o abrí un .cbor para empezar."));
        }
        else if(doc->model.proyecto.edificio_count == 0)
        {
            Ui_HintText(S("Todavía no hay edificios."));
            if(UI_SigClicked(Theme_ButtonPrimary(S("Crear el primero##side_crear"), false)))
            {
                action->kind = AppAction_AddEdificio;
            }
        }
        else
        {
            UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
            UI_SetNextPrefSize(Axis2_Y, UI_Fill(1.0f, 1.0f));
            UI_SetNextPad(0.0f);
            UI_SetNextGap(5.0f);
            UI_SetNextLayoutKind(UI_Layout_Column);
            UI_Box *list = UI_BoxMake(UI_BoxFlag_ScrollY | UI_BoxFlag_AllowOverflowY |
                                      UI_BoxFlag_Clip | UI_BoxFlag_ScrollbarGutter,
                                      S("###sidebar_list"));
            UI_Parent(list)
            {
                Proyecto *project = &doc->model.proyecto;
                for(U32 i = 0; i < project->edificio_count; i += 1)
                {
                    Edificio *e = &project->edificios[i];
                    B8 selected = (e->id == doc->ui.sel_edificio);
                    String8 name = ModelStr512_View(&e->nombre);
                    UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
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
                                                 String8_Format(g_ui.frame_arena, "%.*s###edif_row_%llu",
                                                                (int)name.len, (char *)name.data,
                                                                (unsigned long long)e->id));
                        if(UI_SigClicked(UI_SignalFromBox(row)))
                        {
                            action->kind = AppAction_SelectEdificio;
                            action->id = e->id;
                        }
                    }

                    if(!selected) continue;

                    UiTree_ActionRow(g_ui.frame_arena, action, 1, e->id, 0);

                    Ui_SectionLabel(S("Bloques"));
                    if(e->bloque_count == 0)
                    {
                        Ui_HintText(S("Sin bloques. Usá +Bloq."));
                    }
                    for(U32 bi = 0; bi < e->bloque_count; bi += 1)
                    {
                        Bloque *b = &e->bloques[bi];
                        B8 bloque_sel = (b->id == doc->ui.sel_bloque);
                        String8 bname = ModelStr512_View(&b->nombre);
                        UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
                        UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
                        UI_SetNextPadding(UI_InsetsMake(18.0f, 5.0f, 6.0f, 5.0f));
                        UI_SetNextBg(bloque_sel ? Theme_Alpha(Theme_Accent, 0.10f) : Theme_Alpha(Theme_Panel, 0.0f));
                        UI_SetNextBorderColor(bloque_sel ? Theme_Alpha(Theme_Accent, 0.40f) : Theme_Alpha(Theme_Line, 0.0f));
                        UI_SetNextTextColor(bloque_sel ? Theme_Text : Theme_Muted);
                        UI_TextSize(12.0f)
                        {
                            UI_Box *row = UI_BoxMake(UI_BoxFlag_Clickable | UI_BoxFlag_Focusable |
                                                     UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder |
                                                     UI_BoxFlag_DrawText | UI_BoxFlag_DrawHotEffects |
                                                     UI_BoxFlag_Clip,
                                                     String8_Format(g_ui.frame_arena, "%.*s  (%u)###bloque_row_%llu",
                                                                    (int)bname.len, (char *)bname.data,
                                                                    b->croquis_count,
                                                                    (unsigned long long)b->id));
                            if(UI_SigClicked(UI_SignalFromBox(row)))
                            {
                                action->kind = AppAction_SelectBloque;
                                action->id = b->id;
                            }
                        }

                        if(bloque_sel)
                        {
                            UiTree_ActionRow(g_ui.frame_arena, action, 2, e->id, b->id);
                            if(b->croquis_count == 0)
                            {
                                Ui_HintText(S("Sin croquis. Usá +Croq para subir uno."));
                            }
                            for(U32 ci = 0; ci < b->croquis_count; ci += 1)
                            {
                                Croquis *c = &b->croquis[ci];
                                B8 croq_sel = (c->id == doc->ui.sel_croquis);
                                String8 cname = ModelStr512_View(&c->nombre);
                                UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
                                UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
                                UI_SetNextPadding(UI_InsetsMake(30.0f, 5.0f, 6.0f, 5.0f));
                                UI_SetNextBg(croq_sel ? Theme_Alpha(Theme_Accent, 0.18f) : Theme_Alpha(Theme_Panel, 0.0f));
                                UI_SetNextBorderColor(croq_sel ? Theme_Alpha(Theme_Accent, 0.60f) : Theme_Alpha(Theme_Line, 0.0f));
                                UI_SetNextTextColor(croq_sel ? Theme_Text : Theme_Muted);
                                UI_TextSize(12.0f)
                                {
                                    UI_Box *row = UI_BoxMake(UI_BoxFlag_Clickable | UI_BoxFlag_Focusable |
                                                             UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder |
                                                             UI_BoxFlag_DrawText | UI_BoxFlag_DrawHotEffects |
                                                             UI_BoxFlag_Clip,
                                                             String8_Format(g_ui.frame_arena, "%.*s  ·  %u###croquis_row_%llu",
                                                                            (int)cname.len, (char *)cname.data,
                                                                            c->pieza_count,
                                                                            (unsigned long long)c->id));
                                    if(UI_SigClicked(UI_SignalFromBox(row)))
                                    {
                                        action->kind = AppAction_SelectCroquis;
                                        action->id3 = c->id;
                                    }
                                }
                                if(croq_sel)
                                {
                                    UiTree_CroquisActions(action, c->id);
                                }
                            }
                        }
                    }

                    UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
                    UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
                    UI_SetNextPadding(UI_InsetsMake(18.0f, 2.0f, 2.0f, 2.0f));
                    UI_SetNextLayoutKind(UI_Layout_Row);
                    UI_SetNextAlign(Axis2_Y, UI_Align_Center);
                    UI_SetNextGap(6.0f);
                    UI_SetNextPad(0.0f);
                    UI_Box *ph = UI_BoxMake(0, String8_Format(g_ui.frame_arena, "###plantas_header_%llu",
                                                              (unsigned long long)e->id));
                    UI_Parent(ph)
                    {
                        Ui_SectionLabel(S("Plantas"));
                        UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
                        UI_SetNextPrefSize(Axis2_Y, UI_Px(1.0f, 0.0f));
                        UI_SetNextPad(0.0f);
                        UI_BoxMake(0, S("###plantas_header_fill"));
                        UI_SetNextHoverText(S("Nueva planta esquemática"));
                        if(UI_SigClicked(Ui_SmallButtonGhost(
                                String8_Format(g_ui.frame_arena, "+###add_planta_side_%llu",
                                               (unsigned long long)e->id), false)))
                        {
                            action->kind = AppAction_AddPlanta;
                            action->id = e->id;
                        }
                    }
                    if(e->planta_count == 0)
                    {
                        Ui_HintText(S("Sin plantas. Usá + para subir una."));
                    }
                    for(U32 pi = 0; pi < e->planta_count; pi += 1)
                    {
                        Planta *p = &e->plantas[pi];
                        String8 pname = ModelStr512_View(&p->nombre);
                        UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
                        UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
                        UI_SetNextPadding(UI_InsetsMake(18.0f, 5.0f, 6.0f, 5.0f));
                        UI_SetNextBg(Theme_Alpha(Theme_Panel, 0.0f));
                        UI_SetNextBorderColor(Theme_Alpha(Theme_Line, 0.0f));
                        UI_SetNextTextColor(Theme_Muted);
                        UI_SetNextHoverText(S("Editar planta"));
                        UI_TextSize(12.0f)
                        {
                            UI_Box *row = UI_BoxMake(UI_BoxFlag_Clickable | UI_BoxFlag_Focusable |
                                                     UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder |
                                                     UI_BoxFlag_DrawText | UI_BoxFlag_DrawHotEffects |
                                                     UI_BoxFlag_Clip,
                                                     String8_Format(g_ui.frame_arena, "%.*s###planta_row_%llu",
                                                                    (int)pname.len, (char *)pname.data,
                                                                    (unsigned long long)p->id));
                            if(UI_SigClicked(UI_SignalFromBox(row)))
                            {
                                action->kind = AppAction_OpenPlantaEditor;
                                action->id = p->id;
                            }
                        }
                    }
                }
                UI_Scrollbar(list, Axis2_Y);
            }
        }

        UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
        UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
        UI_SetNextLayoutKind(UI_Layout_Row);
        UI_SetNextPad(0.0f);
        UI_Box *footer = UI_BoxMake(0, S("###sidebar_footer"));
        UI_Parent(footer)
        {
            if(UI_SigClicked(Theme_ButtonGhost(S("Guía rápida##side_guide"), false)))
            {
                action->kind = AppAction_OpenGuide;
            }
        }
    }
}
