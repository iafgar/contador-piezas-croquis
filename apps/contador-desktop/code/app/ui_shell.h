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
    UI_SetNextPrefSize(Axis2_Y, UI_Px(46.0f, 1.0f));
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
                                  UI_BoxFlag_Clip | UI_BoxFlag_LayoutRow |
                                  UI_BoxFlag_ScrollbarGutter,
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
UiShell_EmptyHost(App *app, AppUiAction *action)
{
    Doc *doc = App_ActiveDoc(app);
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
            else
            {
                Edificio *e = Model_FindEdificio(&doc->model, doc->ui.sel_edificio);
                if(!e) e = doc->model.proyecto.edificio_count ? &doc->model.proyecto.edificios[0] : null;
                if(!e)
                {
                    Ui_HeaderText(S("Documento vacío"), Theme_Text, 21.0f);
                    UI_TextSize(14.0f)
                    {
                        UI_TextColor(Theme_Muted)
                        {
                            UI_Text(S("Agregá un edificio para empezar a organizar bloques, croquis y plantas."));
                        }
                    }
                    if(UI_SigClicked(Theme_ButtonPrimary(S("Nuevo edificio##empty_add"), false)))
                    {
                        action->kind = AppAction_AddEdificio;
                    }
                }
                else
                {
                    Bloque *b = Edificio_FindBloque(e, doc->ui.sel_bloque);
                    if(!b && e->bloque_count) b = &e->bloques[0];
                    Ui_HeaderText(S("Sin croquis seleccionado"), Theme_Text, 21.0f);
                    UI_TextSize(14.0f)
                    {
                        UI_TextColor(Theme_Muted)
                        {
                            String8 ename = ModelStr512_View(&e->nombre);
                            UI_Text(String8_Format(g_ui.frame_arena,
                                                   "Edificio: %.*s  ·  Bloques: %u  ·  Croquis: %u  ·  Plantas: %u",
                                                   (int)ename.len, (char *)ename.data,
                                                   e->bloque_count, b ? b->croquis_count : 0,
                                                   e->planta_count));
                            UI_Text(S("Subí un croquis desde el bloque o creá otro edificio."));
                        }
                    }
                    UI_SetNextPrefSize(Axis2_X, UI_ChildrenSum(0.0f));
                    UI_SetNextLayoutKind(UI_Layout_Row);
                    UI_SetNextGap(8.0f);
                    UI_SetNextPad(0.0f);
                    UI_Box *row = UI_BoxMake(0, S("###no_croquis_actions"));
                    UI_Parent(row)
                    {
                        if(b)
                        {
                            if(UI_SigClicked(Theme_ButtonPrimary(S("Subir croquis##empty_croq"), false)))
                            {
                                action->kind = AppAction_AddCroquis;
                                action->id = e->id;
                                action->id2 = b->id;
                            }
                        }
                        else
                        {
                            if(UI_SigClicked(Theme_ButtonPrimary(S("+ Bloque##empty_bloque"), false)))
                            {
                                action->kind = AppAction_AddBloque;
                                action->id = e->id;
                            }
                        }
                        if(UI_SigClicked(Theme_ButtonNeutral(S("Nuevo edificio##empty_add2"), false)))
                        {
                            action->kind = AppAction_AddEdificio;
                        }
                    }
                }
            }
        }
    }
}

function void
UiShell_CenterWork(App *app, AppUiAction *action)
{
    Doc *doc = App_ActiveDoc(app);
    Edificio *e = null;
    Bloque *b = null;
    Croquis *croquis = App_SelectedCroquis(doc, &e, &b);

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
            UiCanvas_Build(app, action);
        }
        else
        {
            UiShell_EmptyHost(app, action);
        }
        UiTray_Build(app, action);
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
        UiTree_Sidebar(app, action);
        UiShell_CenterWork(app, action);
        UiInspector_Build(app, action);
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
        UI_SetNextSelfAlign(Axis2_X, UI_Align_Center);
        UI_SetNextSelfAlign(Axis2_Y, UI_Align_Center);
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
            Ui_HeaderText(App_TextView(app->confirm.title, app->confirm.title_len), Theme_Text, 19.0f);
            Ui_HintText(App_TextView(app->confirm.message, app->confirm.message_len));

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
        if(app->confirm.active)
        {
            UiShell_Confirm(app, action);
        }
        else if((app->modal.kind != Modal_None))
        {
            UiModal_Build(app, now_ms, action);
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
                UiShell_Topbar(app, action);
                UiShell_Tabs(app, action);
                UiShell_Body(app, action);
            }
        }

        // Toasts are built last so they stay readable above the modal dim layer.
        UiShell_Toasts(app, now_ms);
    }
}
