#pragma once

// Segunda mitad del shell: empty states, topbar/tabs, composición de paneles,
// toasts y confirmación modal. El árbol, canvas, bandeja e inspector viven en
// sus propios headers (hito 5-7).

#include "app.h"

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
    if(!e) return S("Sin selección");
    String8 en = ModelStr512_View(&e->nombre);

    Bloque *b = Edificio_FindBloque(e, doc->ui.sel_bloque);
    if(!b)
    {
        return String8_Format(arena, "%.*s / - / -", (int)en.len, (char *)en.data);
    }

    Croquis *c = Bloque_FindCroquis(b, doc->ui.sel_croquis);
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
UiShell_MenuBar(ContadorApp *app, Vec2F32 *out_anchors)
{
    Doc *doc = Contador_ActiveDoc(app);

    UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_Px(28.0f, 1.0f));
    UI_SetNextPadding(UI_InsetsMake(6.0f, 0.0f, 6.0f, 0.0f));
    UI_SetNextLayoutKind(UI_Layout_Row);
    UI_SetNextAlign(Axis2_Y, UI_Align_Center);
    UI_SetNextGap(2.0f);
    UI_SetNextBg(Theme_Panel);
    UI_SetNextBorderColor(Theme_Line);
    UI_SetNextBorders(UI_InsetsMake(0.0f, 0.0f, 0.0f, 1.0f));

    UI_Box *bar = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_Clip,
                             S("###topbar"));
    UI_Parent(bar)
    {
        UI_Key file_key = UI_KeyFromCString("###menu_file");
        UI_Key view_key = UI_KeyFromCString("###menu_view");
        UI_Key help_key = UI_KeyFromCString("###menu_help");

        UI_MenuBarItem(file_key, S("Archivo"), true, 'A', &out_anchors[0]);
        UI_MenuBarItem(view_key, S("Ver"), true, 'V', &out_anchors[1]);
        UI_MenuBarItem(help_key, S("Ayuda"), true, 'Y', &out_anchors[2]);
        UI_MenuBarEnd();

        // Push save status to the right.
        UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
        UI_SetNextPrefSize(Axis2_Y, UI_Px(1.0f, 0.0f));
        UI_SetNextPad(0.0f);
        UI_BoxMake(0, S("###menubar_fill"));

        UI_SetNextLayoutKind(UI_Layout_Row);
        UI_SetNextAlign(Axis2_Y, UI_Align_Center);
        UI_SetNextGap(6.0f);
        UI_SetNextPad(0.0f);
        UI_Box *status = UI_BoxMake(0, S("###menubar_status"));
        UI_Parent(status)
        {
            if(doc)
            {
                Vec4F32 state_color = UiShell_SaveColor(doc->save.state);
                String8 state_text = UiShell_SaveText(doc->save.state);

                UI_SetNextPrefSize(Axis2_X, UI_Px(7.0f, 0.0f));
                UI_SetNextPrefSize(Axis2_Y, UI_Px(7.0f, 0.0f));
                UI_SetNextPad(0.0f);
                UI_SetNextBg(state_color);
                UI_SetNextCornerRadius(3.5f);
                if(doc->save.state == DocSaveState_Error)
                {
                    String8 detail = ErrorStatus_Message(&doc->save.save_error);
                    UI_SetNextHoverText(detail);
                }
                UI_BoxMake(UI_BoxFlag_DrawBackground, S("###save_dot"));

                UI_TextSize(12.0f)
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
                UI_TextSize(12.0f)
                {
                    UI_TextColor(Theme_Muted)
                    {
                        UI_Text(S("Sin documento###save_state"));
                    }
                }
            }
        }

    }
}

// Popups are built after the main tree (like the tree context menu) so the
// pointer-owner occlusion pass (previous-frame paint order) sees them above
// tabs/content instead of underneath boxes built later in the frame.
function void
UiShell_MenuBarDropdowns(ContadorApp *app, ContadorActionQueue *actions, const Vec2F32 *anchors)
{
    Doc *doc = Contador_ActiveDoc(app);
    UI_Key file_key = UI_KeyFromCString("###menu_file");
    UI_Key view_key = UI_KeyFromCString("###menu_view");
    UI_Key help_key = UI_KeyFromCString("###menu_help");

    if(UI_MenuBeginAt(file_key, anchors[0]))
    {
        B8 chosen = false;
        if(UI_MenuItem(S("Nuevo"), true, S("Ctrl+N")))
        {
            Contador_ActionPush(actions, ContadorAction_NewDoc);
            chosen = true;
        }
        if(UI_MenuItem(S("Abrir..."), true, S("Ctrl+O")))
        {
            Contador_ActionPush(actions, ContadorAction_OpenDialog);
            chosen = true;
        }
        UI_MenuSeparator();
        if(UI_MenuItem(S("Guardar"), doc != null, S("Ctrl+S")))
        {
            Contador_ActionPush(actions, ContadorAction_Save);
            chosen = true;
        }
        if(UI_MenuItem(S("Exportar..."), doc != null, S("")))
        {
            Contador_ActionPush(actions, ContadorAction_Export);
            chosen = true;
        }
        if(UI_MenuItem(S("Cerrar pestaña"), doc != null, S("Ctrl+W")))
        {
            ContadorUiAction *action = Contador_ActionPush(actions, ContadorAction_CloseDoc);
            action->index = app->active_doc;
            chosen = true;
        }
        UI_MenuSeparator();
        if(UI_MenuItem(S("Salir"), true, S("")))
        {
            Contador_ActionPush(actions, ContadorAction_Quit);
            chosen = true;
        }
        UI_MenuEnd();
        if(chosen) UI_PopupRequestClose();
    }

    if(UI_MenuBeginAt(view_key, anchors[1]))
    {
        B8 chosen = false;
        if(UI_MenuItem(S("Repetidas"), true, S("")))
        {
            Contador_ActionPush(actions, ContadorAction_ShowRepetidas);
            chosen = true;
        }
        UI_MenuSeparator();
        if(UI_MenuSubmenuBegin(S("Tema")))
        {
            AppThemePreference current = app->settings.theme;
            if(UI_MenuItem(S("Claro"), true, current == AppTheme_Light ? S("actual") : S("")))
            {
                ContadorUiAction *action = Contador_ActionPush(actions, ContadorAction_SetTheme);
                action->aux = (U32)AppTheme_Light;
                chosen = true;
            }
            if(UI_MenuItem(S("Oscuro"), true, current == AppTheme_Dark ? S("actual") : S("")))
            {
                ContadorUiAction *action = Contador_ActionPush(actions, ContadorAction_SetTheme);
                action->aux = (U32)AppTheme_Dark;
                chosen = true;
            }
            if(UI_MenuItem(S("Auto"), true, current == AppTheme_Auto ? S("actual") : S("")))
            {
                ContadorUiAction *action = Contador_ActionPush(actions, ContadorAction_SetTheme);
                action->aux = (U32)AppTheme_Auto;
                chosen = true;
            }
        }
        UI_MenuSubmenuEnd();
        UI_MenuEnd();
        if(chosen) UI_PopupRequestClose();
    }

    if(UI_MenuBeginAt(help_key, anchors[2]))
    {
        B8 chosen = false;
        if(UI_MenuItem(S("Guía rápida"), true, S("")))
        {
            Contador_ActionPush(actions, ContadorAction_OpenGuide);
            chosen = true;
        }
        if(UI_MenuItem(S("Cargar ejemplo"), true, S("")))
        {
            Contador_ActionPush(actions, ContadorAction_ShowExample);
            chosen = true;
        }
        UI_MenuEnd();
        if(chosen) UI_PopupRequestClose();
    }
}

function void
UiShell_Tabs(ContadorApp *app, ContadorActionQueue *actions)
{
    U32 actions_before = actions->count;
    UI_TabStripOpt opt = UI_TabStripOptDefault();
    opt.height = 36.0f;
    UI_Box *strip = UI_TabStripBegin(UI_KeyFromCString("###tab_strip"), opt, &app->tab_strip);
    {
        UI_Box *tabs = UI_TabStripScrollBegin(UI_KeyFromString(strip->key, S("###tabs_scroll")));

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

            String8 base = Contador_PathBasename(doc->path);
            String8 label = base;
            if(base.len > 26)
            {
                label = String8_Format(g_ui.frame_arena, "%.*s...", 23, (char *)base.data);
            }

            UI_TabItemOpt item = {};
            item.label = label;
            item.active = active;
            item.closable = true;
            item.show_dot = (doc->save.state != DocSaveState_Saved);
            item.dot_color = UiShell_SaveColor(doc->save.state);

            UI_Key tab_key = UI_KeyFromString(tabs->key, String8_Format(g_ui.frame_arena,
                                                                        "###tab_%llu",
                                                                        (unsigned long long)doc->id));
            UI_TabItemResult tab = UI_TabItem(tab_key, item);
            if(UI_SigClicked(tab.sig))
            {
                ContadorUiAction *action = Contador_ActionPush(actions, ContadorAction_SwitchTab);
                action->index = i;
            }
            if(tab.close_clicked)
            {
                ContadorUiAction *action = Contador_ActionPush(actions, ContadorAction_CloseDoc);
                action->index = i;
            }
        }

        UI_TabStripScrollEnd(tabs);

        UI_SetNextHoverText(S("Nuevo documento (.cbor)"));
        if(UI_SigClicked(Theme_ButtonGhost(S("+##tab_new"), false)))
        {
            Contador_ActionPush(actions, ContadorAction_NewDoc);
        }

        UI_SetNextHoverText(S("Abrir documento .cbor (Ctrl+O)"));
        if(UI_SigClicked(Theme_ButtonGhost(S("Abrir...##tab_open"), false)))
        {
            Contador_ActionPush(actions, ContadorAction_OpenDialog);
        }

        // Compact breadcrumb on the right side of the tab strip; hidden on
        // narrow windows so tabs keep their space.
        F32 viewport_w = Rng2F32_Width(g_ui.viewport);
        Doc *active_doc = Contador_ActiveDoc(app);
        B8 show_crumbs = active_doc && viewport_w > 900.0f;
        if(show_crumbs)
        {
            String8 crumbs = UiShell_Breadcrumb(g_ui.frame_arena, active_doc);
            String8 crumbs_short = crumbs;
            if(crumbs_short.len > 44)
            {
                crumbs_short = String8_Format(g_ui.frame_arena, "%.*s...", 41,
                                              (char *)crumbs.data);
            }
            UI_SetNextPadding(UI_PaddingXY(8.0f, 0.0f));
            UI_SetNextHoverText(crumbs);
            UI_TextSize(12.0f)
            {
                UI_TextColor(Theme_Muted)
                {
                    UI_Text(String8_Format(g_ui.frame_arena, "%.*s###tabs_breadcrumb",
                                           (int)crumbs_short.len, (char *)crumbs_short.data));
                }
            }
        }
    }
    UI_TabStripResult strip_result = UI_TabStripEnd();
    if(actions->count == actions_before)
    {
        if(strip_result.activate_index >= 0)
        {
            ContadorUiAction *action = Contador_ActionPush(actions, ContadorAction_SwitchTab);
            action->index = (U32)strip_result.activate_index;
        }
        else if(strip_result.move_from >= 0 && strip_result.move_to >= 0)
        {
            ContadorUiAction *action = Contador_ActionPush(actions, ContadorAction_MoveTab);
            action->index = (U32)strip_result.move_from;
            action->index2 = (U32)strip_result.move_to;
        }
    }
}

function void
UiShell_EmptyHost(ContadorApp *app, ContadorActionQueue *actions)
{
    Doc *doc = Contador_ActiveDoc(app);
    UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_Fill(1.0f, 1.0f));
    UI_SetNextPad(0.0f);
    UI_SetNextLayoutKind(UI_Layout_Overlay);
    UI_SetNextAlign(Axis2_X, UI_Align_Center);
    UI_SetNextAlign(Axis2_Y, UI_Align_Center);
    UI_SetNextBg(Theme_Bg);
    UI_Box *host = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_Clip, S("###canvas_host"));
    UI_Parent(host)
    {
        UI_SetNextSelfAlign(Axis2_X, UI_Align_Center);
        UI_SetNextSelfAlign(Axis2_Y, UI_Align_Center);
        UI_SetNextPrefSize(Axis2_X, UI_Px(580.0f, 1.0f));
        UI_SetNextPad(UI_Em(1.4f));
        UI_SetNextGap(UI_Em(0.65f));
        UI_SetNextLayoutKind(UI_Layout_Column);
        UI_SetNextAlign(Axis2_X, UI_Align_Center);
        UI_SetNextCornerRadius(Theme_Radius_Lg);
        UI_SetNextShadow(5.0f, 18.0f, 0.28f);
        UI_SetNextBg(Theme_Panel);
        UI_SetNextBorderColor(Theme_Line);
        UI_Box *card = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_Clip,
                                  S("###center_card"));
        UI_Parent(card)
        {
            if(!doc)
            {
                Ui_HeaderText(S("Contador de piezas"), Theme_Text, 22.0f);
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
                        Contador_ActionPush(actions, ContadorAction_NewDoc);
                    }
                    if(UI_SigClicked(Theme_ButtonNeutral(S("Abrir...##welcome_open"), false)))
                    {
                        Contador_ActionPush(actions, ContadorAction_OpenDialog);
                    }
                    if(UI_SigClicked(Theme_ButtonGhost(S("Cargar ejemplo##welcome_example"), false)))
                    {
                        Contador_ActionPush(actions, ContadorAction_ShowExample);
                    }
                }
            }
            else
            {
                if(doc->model.proyecto.edificio_count == 0)
                {
                    Ui_HeaderText(S("Documento vacío"), Theme_Text, 21.0f);
                    UI_TextSize(14.0f)
                    {
                        UI_TextColor(Theme_Muted)
                        {
                            UI_Text(S("Usá + Edificio al final del árbol para empezar a organizar bloques, croquis y plantas."));
                        }
                    }
                }
                else
                {
                    Ui_HeaderText(S("Sin croquis seleccionado"), Theme_Text, 21.0f);
                    UI_TextSize(14.0f)
                    {
                        UI_TextColor(Theme_Muted)
                        {
                            UI_Text(S("Seleccioná un edificio, bloque o croquis en el árbol."));
                        }
                    }
                }
            }
        }
    }
}

function void
UiShell_CenterWork(ContadorApp *app, ContadorActionQueue *actions)
{
    Doc *doc = Contador_ActiveDoc(app);
    Edificio *e = null;
    Bloque *b = null;
    Croquis *croquis = Contador_SelectedCroquis(doc, &e, &b);

    UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_Pct(1.0f, 1.0f));
    UI_SetNextPad(0.0f);
    UI_SetNextGap(0.0f);
    UI_SetNextLayoutKind(UI_Layout_Column);
    UI_Box *center = UI_BoxMake(0, S("###center"));
    UI_Parent(center)
    {
        if(croquis)
        {
            UiCanvas_Build(app, actions);
        }
        else
        {
            UiShell_EmptyHost(app, actions);
        }
        UiTray_Build(app, actions);
    }
}

function void
UiShell_Body(ContadorApp *app, ContadorActionQueue *actions)
{
    UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_Fill(1.0f, 1.0f));
    UI_SetNextPad(0.0f);
    UI_SetNextGap(0.0f);
    UI_SetNextLayoutKind(UI_Layout_Row);

    UI_Box *body = UI_BoxMake(0, S("###body"));
    UI_Parent(body)
    {
        UiTree_Sidebar(app, actions);
        UiShell_CenterWork(app, actions);
        UiInspector_Build(app, actions);
    }
}

function void
UiShell_Confirm(ContadorApp *app, ContadorActionQueue *actions)
{
    UI_ModalResult result = UI_ConfirmDialog(
        UI_KeyFromCString("###confirm_modal"),
        Contador_TextView(app->confirm.title, app->confirm.title_len),
        Contador_TextView(app->confirm.message, app->confirm.message_len),
        Contador_TextView(app->confirm.confirm_label, app->confirm.confirm_len),
        Contador_TextView(app->confirm.cancel_label, app->confirm.cancel_len));
    if(result == UI_ModalResult_Accept)
    {
        Contador_ActionPush(actions, ContadorAction_ConfirmAccept);
    }
    else if(result == UI_ModalResult_Cancel)
    {
        Contador_ActionPush(actions, ContadorAction_ConfirmCancel);
    }
}

function void
UI_ShellBuild(ContadorApp *app, U64 now_ms, ContadorActionQueue *actions)
{
    UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_Pct(1.0f, 1.0f));
    UI_SetNextPad(0.0f);
    UI_SetNextGap(0.0f);
    UI_SetNextLayoutKind(UI_Layout_Overlay);
    UI_SetNextBg(Theme_Bg);

    UI_Box *root = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_Clip, S("###app_root"));
    UI_Parent(root)
    {
        if(app->confirm.active)
        {
            UiShell_Confirm(app, actions);
        }
        else if((app->modal.kind != Modal_None))
        {
            UiModal_Build(app, now_ms, actions);
        }
        else
        {
            UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
            UI_SetNextPrefSize(Axis2_Y, UI_Pct(1.0f, 1.0f));
            UI_SetNextPad(0.0f);
            UI_SetNextGap(0.0f);
            UI_SetNextLayoutKind(UI_Layout_Column);
            Vec2F32 menu_anchors[3] = {};
            UI_Box *shell = UI_BoxMake(0, S("###app_shell"));
            UI_Parent(shell)
            {
                UiShell_MenuBar(app, menu_anchors);
                UiShell_Tabs(app, actions);
                UiShell_Body(app, actions);
            }
            UiShell_MenuBarDropdowns(app, actions, menu_anchors);
        }

        // Toasts are built last so they stay readable above the modal dim layer.
        UI_ToastQueue_Draw(&app->toasts, now_ms);
    }

    if(app->tree_menu.open && !app->confirm.active && app->modal.kind == Modal_None)
    {
        UiTree_BuildContextMenu(app, actions);
    }
}
