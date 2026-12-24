#pragma once

// Single horizontal list of pieces for the active sketch (hito 6).

#include "app.h"

function String8
UiTray_OrDash(String8 text)
{
    String8 trimmed = Model_Trim(text);
    if(trimmed.len == 0) return S("-");
    return trimmed;
}

function void
UiTray_Build(App *app, AppUiAction *action)
{
    Doc *doc = App_ActiveDoc(app);
    Edificio *e = null;
    Bloque *b = null;
    Croquis *croquis = App_SelectedCroquis(doc, &e, &b);

    UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
    UI_SetNextPrefSize(Axis2_Y, UI_Px(170.0f, 1.0f));
    UI_SetNextPadding(UI_InsetsMake(10.0f, 10.0f, 10.0f, 10.0f));
    UI_SetNextGap(6.0f);
    UI_SetNextLayoutKind(UI_Layout_Column);
    UI_SetNextBg(Theme_Panel);
    UI_SetNextBorderColor(Theme_Line);
    UI_Box *tray = UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder | UI_BoxFlag_Clip,
                              S("###pieces_tray"));
    UI_Parent(tray)
    {
        U32 total = croquis ? croquis->pieza_count : 0;
        U32 complete = 0;
        if(croquis)
        {
            for(U32 i = 0; i < croquis->pieza_count; i += 1)
            {
                if(Pieza_HasRequired(&croquis->piezas[i])) complete += 1;
            }
        }
        UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
        UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
        UI_SetNextLayoutKind(UI_Layout_Row);
        UI_SetNextAlign(Axis2_Y, UI_Align_Center);
        UI_SetNextGap(8.0f);
        UI_SetNextPad(0.0f);
        UI_Box *header = UI_BoxMake(0, S("###tray_header"));
        UI_Parent(header)
        {
            Ui_HeaderText(String8_Format(g_ui.frame_arena, "Piezas (%u)", total), Theme_Text, 15.0f);
            UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
            UI_SetNextPrefSize(Axis2_Y, UI_Px(1.0f, 0.0f));
            UI_SetNextPad(0.0f);
            UI_BoxMake(0, S("###tray_header_fill"));
            if(croquis)
            {
                String8 counts_text = String8_Format(g_ui.frame_arena,
                                                     "Completas: %u  ·  Incompletas: %u###tray_counts",
                                                     complete, total - complete);
                UI_TextSize(12.0f)
                {
                    UI_TextColor(Theme_Muted)
                    {
                        UI_SetNextPrefSize(Axis2_X, UI_TextContent(0.0f, 1.0f));
                        UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
                        UI_Text(counts_text);
                    }
                }
            }
        }

        if(!croquis)
        {
            Ui_HintText(S("Seleccioná un croquis para ver sus piezas."));
        }
        else
        {
            UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
            UI_SetNextPrefSize(Axis2_Y, UI_Fill(1.0f, 1.0f));
            UI_SetNextPad(0.0f);
            UI_SetNextGap(10.0f);
            UI_SetNextLayoutKind(UI_Layout_Row);
            UI_SetNextAlign(Axis2_Y, UI_Align_Center);
            UI_Box *list = UI_BoxMake(UI_BoxFlag_ScrollX | UI_BoxFlag_AllowOverflowX |
                                      UI_BoxFlag_Clip | UI_BoxFlag_LayoutRow |
                                      UI_BoxFlag_ScrollbarGutter,
                                      S("###tray_scroll"));
            UI_Parent(list)
            {
            if(croquis->pieza_count == 0)
            {
                Ui_HintText(S("Todavía no hay piezas. Usá la herramienta Pieza (P) para dibujar una."));
            }

            Asset *asset = Model_FindAsset(&doc->model, croquis->asset_id);
            R_Texture *tex = App_TextureLookup(doc, croquis->asset_id);

            for(U32 i = 0; i < croquis->pieza_count; i += 1)
            {
                Pieza *pieza = &croquis->piezas[i];
                B8 selected = (pieza->id == doc->ui.sel_pieza);
                B8 complete = Pieza_HasRequired(pieza);
                String8 clave = Model_Trim(ModelStr256_View(&pieza->clave));
                String8 est = UiTray_OrDash(ModelStr256_View(&pieza->num_estimacion));
                String8 gen = UiTray_OrDash(ModelStr256_View(&pieza->num_generador));

                UI_SetNextPrefSize(Axis2_X, UI_Px(286.0f, 0.0f));
                UI_SetNextPrefSize(Axis2_Y, UI_Px(104.0f, 0.0f));
                UI_SetNextPadding(UI_InsetsMake(8.0f, 8.0f, 8.0f, 8.0f));
                UI_SetNextLayoutKind(UI_Layout_Row);
                UI_SetNextAlign(Axis2_Y, UI_Align_Center);
                UI_SetNextGap(8.0f);
                UI_SetNextBg(selected ? Theme_Alpha(Theme_Accent, 0.12f) : Theme_Panel2);
                UI_SetNextBorderColor(selected ? Theme_Alpha(Theme_Accent, 0.70f) : Theme_Line);
                UI_Box *card = UI_BoxMake(UI_BoxFlag_Clickable | UI_BoxFlag_Focusable |
                                          UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder |
                                          UI_BoxFlag_DrawHotEffects | UI_BoxFlag_Clip,
                                          String8_Format(g_ui.frame_arena, "###piece_card_%llu",
                                                         (unsigned long long)pieza->id));
                UI_Signal card_sig = UI_SignalFromBox(card);
                if(UI_SigClicked(card_sig))
                {
                    doc->ui.sel_pieza = pieza->id;
                }
                UI_Parent(card)
                {
                    UI_SetNextPrefSize(Axis2_X, UI_Px(94.0f, 0.0f));
                    UI_SetNextPrefSize(Axis2_Y, UI_Px(86.0f, 0.0f));
                    if(tex && asset)
                    {
                        PiezaBBox bbox = Pieza_BBox(pieza);
                        Rng2F32 uv = Image_ThumbUV(asset, croquis->crop, bbox);
                        if(uv.p1.x <= uv.p0.x || uv.p1.y <= uv.p0.y)
                        {
                            uv = Rng2F32_FromXYWH(0.0f, 0.0f, 1.0f, 1.0f);
                        }
                        UI_SetNextFlags(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder |
                                        UI_BoxFlag_DrawImage);
                        UI_SetNextBg(Theme_Page);
                        UI_SetNextBorderColor(Theme_Line);
                        UI_ImageBox(tex, uv, UI_ImageFit_Contain);
                    }
                    else
                    {
                        UI_SetNextBg(Theme_Panel);
                        UI_SetNextBorderColor(Theme_Line);
                        UI_SetNextTextColor(Theme_Muted);
                        UI_TextSize(14.0f)
                        {
                            UI_BoxMake(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder |
                                       UI_BoxFlag_DrawText | UI_BoxFlag_TextCenter | UI_BoxFlag_Clip,
                                       S("Sin miniatura###piece_no_thumb"));
                        }
                    }

                    UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 1.0f));
                    UI_SetNextPrefSize(Axis2_Y, UI_Pct(1.0f, 1.0f));
                    UI_SetNextLayoutKind(UI_Layout_Column);
                    UI_SetNextGap(2.0f);
                    UI_SetNextPad(0.0f);
                    UI_Box *info = UI_BoxMake(0, String8_Format(g_ui.frame_arena, "###piece_info_%llu",
                                                               (unsigned long long)pieza->id));
                    UI_Parent(info)
                    {
                        UI_SetNextPrefSize(Axis2_X, UI_Pct(1.0f, 1.0f));
                        UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
                        UI_SetNextLayoutKind(UI_Layout_Row);
                        UI_SetNextAlign(Axis2_Y, UI_Align_Center);
                        UI_SetNextGap(5.0f);
                        UI_SetNextPad(0.0f);
                        UI_Box *title_row = UI_BoxMake(0, String8_Format(g_ui.frame_arena, "###piece_title_row_%llu",
                                                                        (unsigned long long)pieza->id));
                        UI_Parent(title_row)
                        {
                            UI_TextSize(13.0f)
                            {
                                UI_TextColor(complete ? Theme_Text : Theme_Amber)
                                {
                                    UI_SetNextPad(0.0f);
                                    UI_SetNextPrefSize(Axis2_X, UI_Fill(1.0f, 0.0f));
                                    UI_SetNextPrefSize(Axis2_Y, UI_SizeAuto());
                                    if(clave.len)
                                    {
                                        UI_BoxMake(UI_BoxFlag_DrawText | UI_BoxFlag_Clip,
                                                   String8_Format(g_ui.frame_arena,
                                                                  "%.*s###piece_title_%llu",
                                                                  (int)clave.len,
                                                                  (char *)clave.data,
                                                                  (unsigned long long)pieza->id));
                                    }
                                    else
                                    {
                                        UI_BoxMake(UI_BoxFlag_DrawText | UI_BoxFlag_Clip,
                                                   String8_Format(g_ui.frame_arena,
                                                                  "Sin clave###piece_title_%llu",
                                                                  (unsigned long long)pieza->id));
                                    }
                                }
                            }
                            UI_SetNextHoverText(S("Eliminar pieza"));
                            if(UI_SigClicked(Ui_SmallButtonDanger(
                                    String8_Format(g_ui.frame_arena, "x##piece_del_%llu",
                                                   (unsigned long long)pieza->id), false)))
                            {
                                action->kind = AppAction_RequestDeletePieza;
                                action->id = croquis->id;
                                action->id2 = pieza->id;
                            }
                        }

                        UI_TextSize(12.0f)
                        {
                            UI_TextColor(Theme_Muted)
                            {
                                UI_Text(String8_Format(g_ui.frame_arena,
                                                       "Est. %.*s###piece_est_%llu",
                                                       (int)est.len, (char *)est.data,
                                                       (unsigned long long)pieza->id));
                                UI_Text(String8_Format(g_ui.frame_arena,
                                                       "Gen. %.*s###piece_gen_%llu",
                                                       (int)gen.len, (char *)gen.data,
                                                       (unsigned long long)pieza->id));
                            }
                        }

                        UI_TextSize(12.0f)
                        {
                            UI_TextColor(complete ? Theme_Ok : Theme_Danger)
                            {
                                UI_Text(String8_Format(g_ui.frame_arena, "%s###piece_status_%llu",
                                                       complete ? "Completa" : "Incompleta",
                                                       (unsigned long long)pieza->id));
                            }
                        }
                    }
                }
            }
            UI_Scrollbar(list, Axis2_X);
        }
        }
    }
}
