#pragma once

// Dark theme tokens and small reusable styled controls (PLAN.md §8.4).

#include "../big-dog-fw/base.h"
#include "../big-dog-fw/ui.h"

global_var const Vec4F32 Theme_Bg     = {0.027451f, 0.047059f, 0.086275f, 1.0f}; // #070c16
global_var const Vec4F32 Theme_Panel  = {0.043137f, 0.070588f, 0.125490f, 1.0f}; // #0b1220
global_var const Vec4F32 Theme_Panel2 = {0.058824f, 0.098039f, 0.168627f, 1.0f}; // #0f192b
global_var const Vec4F32 Theme_Line   = {0.133333f, 0.200000f, 0.329412f, 1.0f}; // #223354
global_var const Vec4F32 Theme_Text   = {0.909804f, 0.933333f, 0.976471f, 1.0f}; // #e8eef9
global_var const Vec4F32 Theme_Muted  = {0.560784f, 0.635294f, 0.768627f, 1.0f}; // #8fa2c4
global_var const Vec4F32 Theme_Accent = {0.219608f, 0.741176f, 0.972549f, 1.0f}; // #38bdf8
global_var const Vec4F32 Theme_Ok     = {0.203922f, 0.827451f, 0.600000f, 1.0f}; // #34d399
global_var const Vec4F32 Theme_Amber  = {0.984314f, 0.749020f, 0.141176f, 1.0f}; // #fbbf24
global_var const Vec4F32 Theme_Danger = {0.984314f, 0.443137f, 0.521569f, 1.0f}; // #fb7185
global_var const Vec4F32 Theme_Page   = {1.0f, 1.0f, 1.0f, 1.0f};               // #ffffff

function Vec4F32
Theme_Alpha(Vec4F32 color, F32 alpha)
{
    color.a = alpha;
    return color;
}

function UI_Signal
Theme_Button(String8 label, Vec4F32 bg, Vec4F32 border, Vec4F32 text_color, B8 disabled)
{
    UI_SetNextBg(bg);
    UI_SetNextBorderColor(border);
    UI_SetNextTextColor(text_color);
    if(disabled) UI_SetNextFlags(UI_BoxFlag_Disabled);
    return UI_Button(label);
}

function UI_Signal
Theme_ButtonPrimary(String8 label, B8 disabled)
{
    return Theme_Button(label, Theme_Alpha(Theme_Accent, 0.16f), Theme_Alpha(Theme_Accent, 0.70f),
                        Theme_Accent, disabled);
}

function UI_Signal
Theme_ButtonNeutral(String8 label, B8 disabled)
{
    return Theme_Button(label, Theme_Panel2, Theme_Line, Theme_Text, disabled);
}

function UI_Signal
Theme_ButtonDanger(String8 label, B8 disabled)
{
    return Theme_Button(label, Theme_Alpha(Theme_Danger, 0.14f), Theme_Alpha(Theme_Danger, 0.70f),
                        Theme_Danger, disabled);
}

function UI_Signal
Theme_ButtonGhost(String8 label, B8 disabled)
{
    return Theme_Button(label, Theme_Panel, Theme_Alpha(Theme_Line, 0.60f), Theme_Muted, disabled);
}
