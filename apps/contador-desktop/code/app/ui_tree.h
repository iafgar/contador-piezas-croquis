#pragma once

// Left sidebar: collapsible Estructura tree + Plantas + quick guide button.
// Node actions live in the right-click context menu; the only inline buttons
// left are the muted add buttons at the end of each level.

#include "app.h"

// Hover/pressed overlay for tree rows. Rows without selection have a fully
// transparent background, so the core hot tint has no alpha to modulate; this
// draws a themed accent wash driven by the animated hot/active values.
function void
UiTree_NodeRowDraw(R_DrawList *dl, UI_Box *box, Rng2F32 rect, Rng2F32 clip, void *user)
{
    (void)user;
    F32 hot = Clamp(0.0f, box->hot_t, 1.0f);
    F32 active = Clamp(0.0f, box->active_t, 1.0f);
    if(hot <= 0.001f && active <= 0.001f) return;

    Vec4F32 wash = Theme_Alpha(Theme_Accent, 0.09f * hot + 0.11f * active);
    wash = UI_ColorOpacity(wash, box->opacity);
    R_SetClip(dl, clip);
    R_PushRect(dl, rect, wash);
    R_SetClip(dl, clip);
}

function UI_Signal
UiTree_NodeRow(String8 label, B8 selected, F32 pad_left, F32 font_size,
               F32 selected_bg_alpha, F32 selected_border_alpha)
{
    UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
    UI_SetNextPadding(UI_InsetsMake(pad_left, 6.0f, 8.0f, 6.0f));
    UI_SetNextBg(selected ? Theme_Alpha(Theme_Accent, selected_bg_alpha)
                          : Theme_Alpha(Theme_Panel, 0.0f));
    UI_SetNextBorderColor(selected ? Theme_Alpha(Theme_Accent, selected_border_alpha)
                                   : Theme_Alpha(Theme_Line, 0.0f));
    UI_SetNextTextColor(selected ? Theme_Text : Theme_Muted);
    UI_SetNextCustomDraw(UiTree_NodeRowDraw, null);
    UI_Signal sig = {};
    UI_TextSize(font_size)
    {
        UI_Box *row = UI_BoxMake(UI_BoxFlag_Clickable | UI_BoxFlag_Focusable |
                                 UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder |
                                 UI_BoxFlag_DrawText | UI_BoxFlag_DrawHotEffects |
                                 UI_BoxFlag_Clip, label);
        sig = UI_SignalFromBox(row);
    }
    return sig;
}

function UI_Signal
UiTree_AddButton(String8 label, F32 pad_left)
{
    UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
    UI_SetNextPadding(UI_InsetsMake(pad_left, 5.0f, 8.0f, 5.0f));
    UI_SetNextBg(Theme_Alpha(Theme_Panel2, 0.45f));
    UI_SetNextBorderColor(Theme_Alpha(Theme_Line, 0.45f));
    UI_SetNextTextColor(Theme_Alpha(Theme_Muted, 0.75f));
    UI_Signal sig = {};
    UI_TextSize(12.0f)
    {
        UI_Box *box = UI_BoxMake(UI_BoxFlag_Clickable | UI_BoxFlag_Focusable |
                                 UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder |
                                 UI_BoxFlag_DrawText | UI_BoxFlag_DrawHotEffects |
                                 UI_BoxFlag_DrawActiveEffects | UI_BoxFlag_Clip, label);
        sig = UI_SignalFromBox(box);
    }
    return sig;
}

// The inline rename editor replaces the node label in place, keeping the
// node's indentation and selection background. Only one node edits at a time.
function void
UiTree_InlineRenameRow(App *app, F32 pad_left, F32 font_size, F32 bg_alpha, F32 border_alpha)
{
    InlineRenameState *st = &app->inline_rename;
    if(!st->active) return;
    st->built_this_frame = true;

    UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
    UI_SetNextPadding(UI_InsetsMake(pad_left, 1.0f, 8.0f, 1.0f));
    UI_SetNextLayoutKind(UI_Layout_Row);
    UI_SetNextAlign(Axis2_Y, UI_Align_Center);
    UI_SetNextGap(0.0f);
    UI_SetNextBg(Theme_Alpha(Theme_Accent, bg_alpha));
    UI_SetNextBorderColor(Theme_Alpha(Theme_Accent, border_alpha));
    UI_Box *row = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_Clip,
                             S("###tree_inline_row"));
    UI_Parent(row)
    {
        UI_TextColor(Theme_Text)
        {
            UI_SetNextBorderColor(Theme_Alpha(Theme_Accent, 0.75f));
            UI_TextSize(font_size)
            {
                UI_Signal sig = UI_TextInput(App_InlineRenameKey(), &st->edit, 0,
                                             UI_Fill(1.0f, 0.0f), UI_Px(28.0f, 0.0f));
                if(st->focus_pending && sig.box)
                {
                    g_ui.focus_key = sig.box->key;
                    st->focus_pending = false;
                }
                if(sig.box && (UI_SigPressed(sig) ||
                               (UI_SigMouseOver(sig) &&
                                (g_ui.input.left_pressed || g_ui.input.right_pressed))))
                {
                    st->click_inside = true;
                }
            }
        }
    }
}

// Builds a child group with a vertical guide line and returns the inner
// column (already parented under the container) so the caller can push it and
// lay out the child rows inside.
function UI_Box *
UiTree_MakeChildrenColumn(String8 container_key, String8 line_key, String8 column_key, F32 pad_left)
{
    UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
    UI_SetNextPadding(UI_InsetsMake(pad_left, 0.0f, 0.0f, 0.0f));
    UI_SetNextLayoutKind(UI_Layout_Row);
    UI_SetNextGap(6.0f);
    UI_Box *container = UI_BoxMake(0, container_key);
    UI_PushParent(container);
    {
        UI_SetNextPrefSize(Axis2_X, UI_Px(1.0f, 1.0f));
        UI_SetNextPrefSize(Axis2_Y, UI_Fill(1.0f, 1.0f));
        UI_SetNextPad(0.0f);
        UI_SetNextBg(Theme_Alpha(Theme_Line, 0.85f));
        UI_BoxMake(UI_BoxFlag_DrawBackground, line_key);

        UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
        UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
        UI_SetNextLayoutKind(UI_Layout_Column);
        UI_SetNextGap(3.0f);
        UI_SetNextPad(0.0f);
        UI_Box *column = UI_BoxMake(0, column_key);
        UI_PopParent();
        return column;
    }
}

function void
UiTree_OpenMenu(App *app, Doc *doc, TreeNodeKind kind, U64 edificio_id, U64 bloque_id,
                U64 croquis_id, U64 planta_id, Vec2F32 mouse)
{
    app->tree_menu.open = true;
    app->tree_menu.doc_id = doc->id;
    app->tree_menu.kind = kind;
    app->tree_menu.edificio_id = edificio_id;
    app->tree_menu.bloque_id = bloque_id;
    app->tree_menu.croquis_id = croquis_id;
    app->tree_menu.planta_id = planta_id;
    UI_MenuOpen(App_TreeMenuKey(), mouse);
}

function void
UiTree_BuildContextMenu(App *app, AppUiAction *action)
{
    if(!app || !action || !app->tree_menu.open) return;
    Doc *doc = App_ActiveDoc(app);
    TreeContextMenu *menu = &app->tree_menu;
    if(!doc || menu->doc_id != doc->id)
    {
        app->tree_menu = {};
        if(UI_KeyMatch(g_ui.open_popup_key, App_TreeMenuKey())) UI_MenuClose();
        return;
    }

    B8 valid = false;
    switch(menu->kind)
    {
        case TreeNode_Edificio:
        {
            valid = Model_FindEdificio(&doc->model, menu->edificio_id) != null;
        } break;
        case TreeNode_Bloque:
        {
            Edificio *e = Model_FindEdificio(&doc->model, menu->edificio_id);
            valid = Edificio_FindBloque(e, menu->bloque_id) != null;
        } break;
        case TreeNode_Croquis:
        {
            Edificio *e = null;
            Bloque *b = null;
            Croquis *c = null;
            valid = App_FindCroquisRef(doc, menu->croquis_id, &e, &b, &c);
        } break;
        case TreeNode_Planta:
        {
            Edificio *e = null;
            Planta *p = null;
            valid = App_FindPlantaRef(doc, menu->planta_id, &e, &p);
        } break;
        default: break;
    }
    if(!valid)
    {
        app->tree_menu = {};
        if(UI_KeyMatch(g_ui.open_popup_key, App_TreeMenuKey())) UI_MenuClose();
        return;
    }

    if(!UI_MenuBegin(App_TreeMenuKey()))
    {
        app->tree_menu = {};
        return;
    }

    B8 chosen = false;
    if(menu->kind == TreeNode_Edificio)
    {
        if(UI_MenuItem(S("Nuevo bloque"), true, S("")))
        {
            action->kind = AppAction_AddBloque;
            action->id = menu->edificio_id;
            chosen = true;
        }
        if(UI_MenuItem(S("Nueva planta"), true, S("")))
        {
            action->kind = AppAction_AddPlanta;
            action->id = menu->edificio_id;
            chosen = true;
        }
        UI_MenuSeparator();
        if(UI_MenuItem(S("Renombrar"), true, S("F2")))
        {
            action->kind = AppAction_RenameEdificio;
            action->id = menu->edificio_id;
            chosen = true;
        }
        if(UI_MenuItem(S("Eliminar"), true, S("")))
        {
            action->kind = AppAction_RequestDeleteEdificio;
            action->id = menu->edificio_id;
            chosen = true;
        }
    }
    else if(menu->kind == TreeNode_Bloque)
    {
        if(UI_MenuItem(S("Añadir croquis"), true, S("")))
        {
            action->kind = AppAction_AddCroquis;
            action->id = menu->edificio_id;
            action->id2 = menu->bloque_id;
            chosen = true;
        }
        if(UI_MenuItem(S("Renombrar"), true, S("F2")))
        {
            action->kind = AppAction_RenameBloque;
            action->id = menu->edificio_id;
            action->id2 = menu->bloque_id;
            chosen = true;
        }
        if(UI_MenuItem(S("Eliminar"), true, S("")))
        {
            action->kind = AppAction_RequestDeleteBloque;
            action->id = menu->edificio_id;
            action->id2 = menu->bloque_id;
            chosen = true;
        }
    }
    else if(menu->kind == TreeNode_Croquis)
    {
        if(UI_MenuItem(S("Renombrar"), true, S("F2")))
        {
            action->kind = AppAction_RenameCroquis;
            action->id = menu->croquis_id;
            chosen = true;
        }
        if(UI_MenuItem(S("Eliminar"), true, S("")))
        {
            action->kind = AppAction_RequestDeleteCroquis;
            action->id = menu->croquis_id;
            chosen = true;
        }
    }
    else if(menu->kind == TreeNode_Planta)
    {
        if(UI_MenuItem(S("Editar planta"), true, S("")))
        {
            action->kind = AppAction_OpenPlantaEditor;
            action->id = menu->planta_id;
            chosen = true;
        }
        if(UI_MenuItem(S("Eliminar planta"), true, S("")))
        {
            action->kind = AppAction_RequestDeletePlanta;
            action->id = menu->planta_id;
            chosen = true;
        }
    }

    UI_MenuEnd();
    if(chosen)
    {
        UI_MenuClose();
        app->tree_menu = {};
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
        }

        if(!doc)
        {
            Ui_HintText(S("Sin documento abierto."));
            Ui_HintText(S("Creá o abrí un .cbor para empezar."));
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
                if(project->edificio_count == 0)
                {
                    Ui_HintText(S("Todavía no hay edificios."));
                }

                for(U32 i = 0; i < project->edificio_count; i += 1)
                {
                    Edificio *e = &project->edificios[i];
                    B8 editing = (app->inline_rename.active &&
                                  app->inline_rename.doc_id == doc->id &&
                                  app->inline_rename.kind == TreeNode_Edificio &&
                                  app->inline_rename.edificio_id == e->id);
                    if(editing)
                    {
                        UiTree_InlineRenameRow(app, 10.0f, 13.0f, 0.14f, 0.55f);
                    }
                    else
                    {
                        B8 selected = (e->id == doc->ui.sel_edificio);
                        String8 name = ModelStr512_View(&e->nombre);
                        String8 row_label = String8_Format(g_ui.frame_arena, "%.*s###edif_row_%llu",
                                                           (int)name.len, (char *)name.data,
                                                           (unsigned long long)e->id);
                        UI_Signal row_sig = UiTree_NodeRow(row_label, selected, 10.0f, 13.0f, 0.14f, 0.55f);
                        B8 already = (doc->ui.tree_sel_kind == TreeNode_Edificio &&
                                      doc->ui.sel_edificio == e->id);
                        if(UI_SigClicked(row_sig))
                        {
                            App_TreeSetEdificioExpanded(doc, e->id,
                                                        !App_TreeEdificioExpanded(doc, e->id));
                            if(!already)
                            {
                                action->kind = AppAction_SelectEdificio;
                                action->id = e->id;
                            }
                        }
                        if(UI_SigRightClicked(row_sig))
                        {
                            UiTree_OpenMenu(app, doc, TreeNode_Edificio, e->id, 0, 0, 0, row_sig.mouse);
                            if(!already)
                            {
                                action->kind = AppAction_SelectEdificio;
                                action->id = e->id;
                            }
                        }
                    }

                    if(App_TreeEdificioExpanded(doc, e->id))
                    {
                        String8 ckey = String8_Format(g_ui.frame_arena,
                                                      "###tree_edif_children_%llu",
                                                      (unsigned long long)e->id);
                        String8 lkey = String8_Format(g_ui.frame_arena,
                                                      "###tree_edif_line_%llu",
                                                      (unsigned long long)e->id);
                        String8 colkey = String8_Format(g_ui.frame_arena,
                                                        "###tree_edif_col_%llu",
                                                        (unsigned long long)e->id);
                        UI_Box *col = UiTree_MakeChildrenColumn(ckey, lkey, colkey, 22.0f);
                        UI_PushParent(col);
                        {
                            for(U32 bi = 0; bi < e->bloque_count; bi += 1)
                            {
                                Bloque *b = &e->bloques[bi];
                                B8 editing = (app->inline_rename.active &&
                                              app->inline_rename.doc_id == doc->id &&
                                              app->inline_rename.kind == TreeNode_Bloque &&
                                              app->inline_rename.edificio_id == e->id &&
                                              app->inline_rename.bloque_id == b->id);
                                if(editing)
                                {
                                    UiTree_InlineRenameRow(app, 2.0f, 12.0f, 0.10f, 0.40f);
                                }
                                else
                                {
                                    B8 bloque_sel = (b->id == doc->ui.sel_bloque);
                                    String8 bname = ModelStr512_View(&b->nombre);
                                    String8 b_label = String8_Format(g_ui.frame_arena,
                                                                     "%.*s  (%u)###bloque_row_%llu",
                                                                     (int)bname.len, (char *)bname.data,
                                                                     b->croquis_count,
                                                                     (unsigned long long)b->id);
                                    UI_Signal b_sig = UiTree_NodeRow(b_label, bloque_sel, 2.0f,
                                                                     12.0f, 0.10f, 0.40f);
                                    B8 b_already = (doc->ui.tree_sel_kind == TreeNode_Bloque &&
                                                    doc->ui.sel_bloque == b->id &&
                                                    doc->ui.sel_edificio == e->id);
                                    if(UI_SigClicked(b_sig))
                                    {
                                        App_TreeSetBloqueExpanded(doc, b->id,
                                                                  !App_TreeBloqueExpanded(doc, b->id));
                                        if(!b_already)
                                        {
                                            action->kind = AppAction_SelectBloque;
                                            action->id = b->id;
                                        }
                                    }
                                    if(UI_SigRightClicked(b_sig))
                                    {
                                        UiTree_OpenMenu(app, doc, TreeNode_Bloque, e->id, b->id,
                                                        0, 0, b_sig.mouse);
                                        if(!b_already)
                                        {
                                            action->kind = AppAction_SelectBloque;
                                            action->id = b->id;
                                        }
                                    }
                                }

                                if(App_TreeBloqueExpanded(doc, b->id))
                                {
                                    String8 bckey = String8_Format(g_ui.frame_arena,
                                                                   "###tree_bloque_children_%llu",
                                                                   (unsigned long long)b->id);
                                    String8 blkey = String8_Format(g_ui.frame_arena,
                                                                   "###tree_bloque_line_%llu",
                                                                   (unsigned long long)b->id);
                                    String8 bcolkey = String8_Format(g_ui.frame_arena,
                                                                     "###tree_bloque_col_%llu",
                                                                     (unsigned long long)b->id);
                                    UI_Box *bcol = UiTree_MakeChildrenColumn(bckey, blkey, bcolkey, 16.0f);
                                    UI_PushParent(bcol);
                                    {
                                        for(U32 ci = 0; ci < b->croquis_count; ci += 1)
                                        {
                                            Croquis *c = &b->croquis[ci];
                                            B8 editing = (app->inline_rename.active &&
                                                          app->inline_rename.doc_id == doc->id &&
                                                          app->inline_rename.kind == TreeNode_Croquis &&
                                                          app->inline_rename.edificio_id == e->id &&
                                                          app->inline_rename.bloque_id == b->id &&
                                                          app->inline_rename.croquis_id == c->id);
                                            if(editing)
                                            {
                                                UiTree_InlineRenameRow(app, 2.0f, 12.0f, 0.18f, 0.60f);
                                            }
                                            else
                                            {
                                                B8 croq_sel = (c->id == doc->ui.sel_croquis);
                                                String8 cname = ModelStr512_View(&c->nombre);
                                                String8 c_label = String8_Format(g_ui.frame_arena,
                                                                                 "%.*s  ·  %u###croquis_row_%llu",
                                                                                 (int)cname.len, (char *)cname.data,
                                                                                 c->pieza_count,
                                                                                 (unsigned long long)c->id);
                                                UI_Signal c_sig = UiTree_NodeRow(c_label, croq_sel, 2.0f,
                                                                                 12.0f, 0.18f, 0.60f);
                                                if(UI_SigClicked(c_sig))
                                                {
                                                    action->kind = AppAction_SelectCroquis;
                                                    action->id3 = c->id;
                                                }
                                                if(UI_SigRightClicked(c_sig))
                                                {
                                                    UiTree_OpenMenu(app, doc, TreeNode_Croquis,
                                                                    e->id, b->id, c->id, 0, c_sig.mouse);
                                                    B8 c_already = (doc->ui.tree_sel_kind == TreeNode_Croquis &&
                                                                    doc->ui.sel_croquis == c->id);
                                                    if(!c_already)
                                                    {
                                                        action->kind = AppAction_SelectCroquis;
                                                        action->id3 = c->id;
                                                    }
                                                }
                                            }
                                        }
                                        if(b->croquis_count == 0)
                                        {
                                            String8 add_label = String8_Format(g_ui.frame_arena,
                                                                               "+ Croquis###tree_add_croq_%llu",
                                                                               (unsigned long long)b->id);
                                            if(UI_SigClicked(UiTree_AddButton(add_label, 2.0f)))
                                            {
                                                action->kind = AppAction_AddCroquis;
                                                action->id = e->id;
                                                action->id2 = b->id;
                                            }
                                        }
                                    }
                                    UI_PopParent();
                                }
                            }

                            String8 add_bloque = String8_Format(g_ui.frame_arena,
                                                                "+ Bloque###tree_add_bloque_%llu",
                                                                (unsigned long long)e->id);
                            if(UI_SigClicked(UiTree_AddButton(add_bloque, 2.0f)))
                            {
                                action->kind = AppAction_AddBloque;
                                action->id = e->id;
                            }

                            UI_SetNextPadding(UI_InsetsMake(2.0f, 10.0f, 2.0f, 2.0f));
                            Ui_SectionLabel(S("Plantas"));
                            if(e->planta_count == 0)
                            {
                                UI_SetNextPadding(UI_InsetsMake(2.0f, 2.0f, 4.0f, 2.0f));
                                Ui_HintText(S("Sin plantas."));
                            }
                            for(U32 pi = 0; pi < e->planta_count; pi += 1)
                            {
                                Planta *p = &e->plantas[pi];
                                String8 pname = ModelStr512_View(&p->nombre);
                                String8 p_label = String8_Format(g_ui.frame_arena,
                                                                 "%.*s###planta_row_%llu",
                                                                 (int)pname.len, (char *)pname.data,
                                                                 (unsigned long long)p->id);
                                B8 planta_sel = (doc->ui.tree_sel_kind == TreeNode_Planta &&
                                                 doc->ui.sel_planta == p->id);
                                UI_Signal p_sig = UiTree_NodeRow(p_label, planta_sel, 2.0f,
                                                                 12.0f, 0.18f, 0.60f);
                                if(UI_SigClicked(p_sig))
                                {
                                    doc->ui.sel_planta = p->id;
                                    doc->ui.tree_sel_kind = TreeNode_Planta;
                                    action->kind = AppAction_OpenPlantaEditor;
                                    action->id = p->id;
                                }
                                if(UI_SigRightClicked(p_sig))
                                {
                                    doc->ui.sel_planta = p->id;
                                    doc->ui.tree_sel_kind = TreeNode_Planta;
                                    UiTree_OpenMenu(app, doc, TreeNode_Planta, e->id, 0, 0,
                                                    p->id, p_sig.mouse);
                                }
                            }
                        }
                        UI_PopParent();
                    }
                }

                if(UI_SigClicked(UiTree_AddButton(S("+ Edificio###tree_add_edificio"), 10.0f)))
                {
                    action->kind = AppAction_AddEdificio;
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
