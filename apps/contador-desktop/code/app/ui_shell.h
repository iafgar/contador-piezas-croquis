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
UiShell_Topbar(ContadorApp *app, ContadorActionQueue *actions)
{
    Doc *doc = Contador_ActiveDoc(app);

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
            Contador_ActionPush(actions, ContadorAction_ShowRepetidas);
        }

        UI_SetNextHoverText(S("Guardar y compactar (Ctrl+S)"));
        if(UI_SigClicked(Theme_ButtonPrimary(S("Guardar##top_save"), doc == null)))
        {
            Contador_ActionPush(actions, ContadorAction_Save);
        }

        UI_SetNextHoverText(S("Exportar una copia CBOR limpia"));
        if(UI_SigClicked(Theme_ButtonNeutral(S("Exportar##top_export"), doc == null)))
        {
            Contador_ActionPush(actions, ContadorAction_Export);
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
UiShell_Tabs(ContadorApp *app, ContadorActionQueue *actions)
{
    U32 actions_before = actions->count;
    UI_TabStripOpt opt = UI_TabStripOptDefault();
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
            UI_Box *shell = UI_BoxMake(0, S("###app_shell"));
            UI_Parent(shell)
            {
                UiShell_Topbar(app, actions);
                UiShell_Tabs(app, actions);
                UiShell_Body(app, actions);
            }
        }

        // Toasts are built last so they stay readable above the modal dim layer.
        UI_ToastQueue_Draw(&app->toasts, now_ms);
    }

    if(app->tree_menu.open && !app->confirm.active && app->modal.kind == Modal_None)
    {
        UiTree_BuildContextMenu(app, actions);
    }
}
