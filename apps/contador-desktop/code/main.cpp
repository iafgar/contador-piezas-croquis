// Application entry hooks. The framework host owns the Win32/D3D11 bootstrap,
// input pump, frame loop and framework modules (see big-dog-fw/fw_host.h).

#include "big-dog-fw/fw_host.h"

#include "app\cbor.h"
#include "app\model.h"
#include "app\images.h"
#include "app\doc_file.h"
#include "app\autosave.h"
#include "app\settings.h"
#include "app\app.h"
#include "app\ui_modals.h"
#include "app\ui_tree.h"
#include "app\ui_canvas.h"
#include "app\ui_tray.h"
#include "app\ui_inspector.h"
#include "app\ui_shell.h"

static char g_config_font_path[MAX_PATH];
static AppFontOption g_config_fonts[1];
static F32 g_config_font_sizes[] = { 12.0f, 13.0f, 14.0f, 17.0f, 20.0f, 22.0f };
static char g_config_path[MAX_PATH];
static AppSettings g_app_settings;

function AppConfig
App_Config(void)
{
    Platform_Path(g_config_font_path, sizeof(g_config_font_path),
                  "..\\assets\\fonts\\JetBrainsMono-2.304\\fonts\\ttf\\JetBrainsMono-Regular.ttf");
    g_config_fonts[0].path = String8_FromCString(g_config_font_path);

    Platform_Path(g_config_path, sizeof(g_config_path), SETTINGS_CONFIG_FILENAME);
    Arena config_arena = Arena_Alloc(Mebibyte(1), 8);
    Settings_Load(&g_app_settings, String8_FromCString(g_config_path), &config_arena);
    Arena_Release(&config_arena);

    B8 explicit_dark = (g_app_settings.theme == AppTheme_Dark);
    B8 auto_dark = (g_app_settings.theme == AppTheme_Auto) && Platform_SystemPrefersDark();
    B8 prefers_dark = explicit_dark || auto_dark;

    ThemeMode initial_theme = ThemeMode_Light;
    if(prefers_dark)
    {
        initial_theme = ThemeMode_Dark;
    }

    AppConfig config = {};
    config.window_title = S("Contador de piezas");
    config.mode = HostMode_App;
    config.theme = initial_theme;
    config.msaa_samples = 1;
    config.depth_stencil = HostToggle_Off;
    config.default_font_size = APP_CONF_FONT_SIZE_DEFAULT;
    config.fonts = g_config_fonts;
    config.font_count = ArrayCount(g_config_fonts);
    config.font_sizes = g_config_font_sizes;
    config.font_size_count = ArrayCount(g_config_font_sizes);
    return config;
}

function B8
App_Init(ErrorStatus *err)
{
    (void)err;
    Contador_Init(&g_app_settings);

    if(g_app_settings.config_missing && !g_app_settings.config_malformed)
    {
        ErrorStatus save_err = {};
        if(!Settings_Save(&g_app_settings, &save_err))
        {
            String8 msg = ErrorStatus_Message(&save_err);
            Log_WriteF(LogLevel_Warn, "config: could not create '%s': %.*s",
                       g_app_settings.path, (int)msg.len, (char *)msg.data);
        }
    }
    return true;
}

function void
App_ProcessInput(const HostInput *input)
{
    (void)input;
    // No-op until the platform-independent input refactor.
}

function void
App_Update(const HostFrame *frame)
{
    Contador_Build(frame->now_ms, frame->focus_lost);
}

function void
App_DrawFrame(R_DrawList *draw_list, const HostFrame *frame)
{
    (void)draw_list;
    (void)frame;
    // No-op until custom app rendering is needed.
}

function B8
App_OnCloseRequest(void)
{
    return Contador_OnCloseRequest();
}

function U32
App_NextWakeMs(U64 now_ms)
{
    return Contador_NextWakeMs(&g_capp, now_ms);
}

function void
App_Shutdown(void)
{
    Contador_Shutdown();
}
