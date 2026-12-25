#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../zlib/zlib.h"
#include "../libs/stb/stb_truetype.h"
#define VK_NO_PROTOTYPES
#include "../renderercommon/vulkan/vulkan_core.h"
#include "launcher_steam.h"
#include "launcher_security.h"
#include "launcher_art.h"
#include "launcher_locales.h"
#include "launcher_commands.h"
#include "launcher_season.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#define COBJMACROS
#include <windows.h>
#include <winioctl.h>
#include <winhttp.h>
#include <dwmapi.h>
#include <objbase.h>
#include <shobjidl.h>
#include <shlguid.h>
#include <shlobj.h>
#include <tlhelp32.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/file.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#endif
#ifdef __APPLE__
#include <libproc.h>
#include <limits.h>
#include <mach-o/dyld.h>
#endif

#ifndef PRODUCT_VERSION
#define PRODUCT_VERSION "dev"
#endif

#if defined(_M_ARM64) || defined(__aarch64__)
#define GAME_ARCH "arm64"
#define PACKAGE_ARCH "arm64"
#elif defined(_M_X64) || defined(__x86_64__)
#define GAME_ARCH "x86_64"
#ifdef _WIN32
#define PACKAGE_ARCH "x64"
#else
#define PACKAGE_ARCH "x86_64"
#endif
#else
#define GAME_ARCH "x86"
#define PACKAGE_ARCH "x86"
#endif

#ifdef _WIN32
#define GAME_EXT ".exe"
#define LIB_EXT ".dll"
#define PACKAGE_OS "windows"
#define LINK_NAME "Quake Zero.lnk"
#define OLD_LINK_NAMES "ioquakezero.lnk", "ioquakelive.lnk"
#elif defined(__APPLE__)
#define GAME_EXT ""
#define LIB_EXT ".dylib"
#define PACKAGE_OS "macos"
#define LINK_NAME "Quake Zero"
#define OLD_LINK_NAMES "ioquakezero", "ioquakelive"
#else
#define GAME_EXT ""
#define LIB_EXT ".so"
#define PACKAGE_OS "linux"
#define LINK_NAME "quakezero.desktop"
#define OLD_LINK_NAMES "ioquakezero.desktop", "ioquakelive.desktop"
#endif

#define UI_W 1280
#define UI_H 720
#define UI_STEP 16.0f
#define UI_FILL_W 0.76f
#define UI_FILL_H 0.80f
#define UI_GROW 1.35f
#define ART_SNAP 1.04f
#define FONT_SHIFTS 4
#define EXTRA_MAX 2048
#define EXTRA_SLOTS 4096
#define EXTRA_PAGES 4
#define EXTRA_SIDE 1024
#define NAME_RUNES 96
#define TEXT_INK 0.7f
#define TEXT_INK_OUTFIT 0.42f
#define COL_WIDE 1184.0f
#define COL_LEFT ((UI_W - COL_WIDE) * 0.5f)
#define COL_W COL_WIDE
#define COL_X COL_LEFT
#define LOGO_X COL_LEFT
#define TOP_MID 31.0f
#define BAR_H 62.0f
#define CTRL_R (WIN_R - CTRL_W * 2.0f - 10.0f)
#define WIN_R (UI_W - 10.0f)
#define CTRL_W 44.0f
#define CTRL_H 40.0f
#define CTRL_Y (TOP_MID - CTRL_H * 0.5f)
#define PANEL_LOW 316.0f
#define PANEL_HIGH 80.0f
#define PANEL_Y panelTop
#define HEAD_H 48.0f
#define PANEL_END UI_H

#define PLAY_H 52.0f
#define BUTTON_R 14.0f
#define PILL 999.0f
#define PANEL_R 20.0f
#define ROW_R 12.0f
#define SHAPE_MAX 72
#define SHADE_STEPS 16
#define SHADE_INK 0.045f
#define LOGO 28.0f
#define MORE_ICON 18.0f
#define ITEM_R 9.0f
#define MENU_PAD 6.0f
#define NOTES_LINE 23.0f
#define NOTES_PAD 4.0f
#define NOTES_SIDE 208.0f
#define NOTES_W 820.0f
#define NOTES_RUN 2048
#define CHECK_ICON 16.0f
#define SORT_ICON 10.0f
#define SORT_NAME 15
#define CLOSE_ICON 12.0f
#ifdef _WIN32
#define OPTS_ROWS 13
#else
#define OPTS_ROWS 11
#endif
#define CMD_GROUPS 9
#define CMD_SIDE 236.0f
#define CMD_CAT 40.0f
#define CMD_LINE 22.0f
#define FIND_H 44.0f
#define CHIP_H 30.0f
#define SEG_H 40.0f
#define GAME_ROW 54.0f
#define OPTS_TOGGLES 6
#define OPTS_COL 312.0f
#define AUTO_ROOM 404.0f
#define AUTO_TIP_W 404.0f
#define SWITCH_W 30.0f
#define SWITCH_H 18.0f
#define OPTS_HEAD 36.0f
#define OPTS_LINES 7
#define OPTS_W (OPTS_COL * 2.0f + MENU_PAD * 5.0f)
#define OPTS_ROW 40.0f
#define OPTS_GAP 10.0f
#define OPTS_X (CTRL_R - OPTS_W)
#define OPTS_Y (BAR_H + 8.0f)
#define OPTS_H (OPTS_HEAD * 2.0f + OPTS_ROW * OPTS_LINES + OPTS_GAP + MENU_PAD * 3.0f)
#define LANG_W 196.0f
#define LANG_X (buttons[BTN_LANG].x + CTRL_W - LANG_W)
#define LANG_H (OPTS_ROW * LANG_COUNT + MENU_PAD * 2.0f)
#define GEAR_ICON 20.0f
#define TOP_FLAG 26.0f
#define TOP_FACE 32.0f
#define TOP_NAME 104.0f
#define TOP_GAP 14.0f
#define SEARCH_ICON 17.0f
#define SRV_MAX 40
#define SHOT_MAX 48
#define THUMB_W 64.0f
#define THUMB_R 8.0f
#define SOFT_W 160
#define SOFT_LIGHT 74
#define SOFT_PEAK 180
#define SIDE_ROWS 3
#define STEAM_ICON 17.0f
#define DISCORD_ICON 21.0f
#define SEAL_ICON 15.0f
#define BOX_SEAL 18.0f
#define ART_END 517.0f
#define NEWS_LEAST 30
#define JOIN_H 34.0f
#define LOCAL_MAX 512
#define LOCAL_ROW 56.0f
#define BOX_W 600.0f
#define BOX_R 20.0f
#define COVER_H 184.0f
#define BOX_BTN_H 40.0f
#define BOX_FOOT 84.0f
#define BOX_ROW 34.0f
#define REPORT_IMAGES 4
#define REPORT_CHECKS 5
#define LIVE_MAX 64
#define PIC_MAX 512
#define PIC_JOBS 32
#define PIC_WORKERS 8
#define PIC_BYTES 0x80000
#define TAKE_NS 1500000u
#define SLOT_FRESH 300000u
#define FLAG_SIDE 22.0f
#define CLAN_IMAGE "https://www.quakeclub.com/_next/image?url="
#define CLAN_DEFAULT "/clans-avatars/clan-default.png"
#define CLAN_DEFAULT_URL "https://www.quakeclub.com/clans-avatars/clan-default.png"
#define LIVE_API "https://www.quakeclub.com/api/server-live/"
#define SITE_SERVER "https://www.quakeclub.com/browser/"
#define SITE "https://www.quakeclub.com"
#define PRO_TEXT 0x40000
#define HUB_X COL_X
#define HUB_W COL_W
#define HUB_Y PANEL_HIGH
#define HUB_BODY (HUB_Y + HEAD_H)
#define HUB_IN (HUB_X + 24.0f)
#define HUB_CW (HUB_W - 48.0f)
#define HUB_PAD 24.0f
#define HUB_SECTION 40.0f
#define HUB_R 20.0f
#define HUB_MODES 8
#define HUB_SEASONS 3
#define HUB_RANK_MODES 5
#define HUB_ELO_MAX 400
#define HUB_RECENT 5
#define HUB_PAGE 30
#define HUB_MEN 32
#define HUB_RANK_PAGE 50
#define RANK_ROW 32.0f
#define HUB_DEMO_PAGE 40
#define HUB_DEMO_MINI 5
#define HUB_DEMO_MODES 6
#define DEMO_ROW 56.0f
#define SRV_ROW 56.0f
#define SRV_MODES 7
#define SRV_TABS (SRV_MODES + 4)
#define DEMO_DAY 40.0f
#define HUB_ROWS 128
#define HUB_TEXT 0x40000
#define HUB_CLAN_MAX 100
#define HUB_CLAN_MEN 64
#define HUB_CLAN_GAMES 12
#define HUB_FOUND_MAX 20
#define CLAN_ROW 32.0f
#define ROSTER_ROW 40.0f
#define FIND_MIN 2
#define FIND_WIDE 210.0f
#define FIND_THIN 130.0f
#define SEEK_W 700.0f
#define SEEK_H 476.0f
#define SEEK_PAD 12.0f
#define SEEK_TOP 54.0f
#define SEEK_ROOM (SEEK_H - SEEK_TOP - SEEK_PAD)
#define SEEK_LIST 372.0f
#define SEEK_HEAD 30.0f
#define SEEK_ROW 36.0f
#define SEEK_BEST 54.0f
#define SEEK_ROWS 11
#define FIND_WAIT_MS 300
#define HUB_CHART_PTS 1100
#define TRACK_HEAD 1.6f
#define TRACK_CAPS 1.5f
#define TRACK_BUTTON 1.2f
#define TRACK_NAV 1.4f
#define NAV_ITEMS 7
#define NAV_GAP 24.0f
#define NAV_X (LOGO_X + 212.0f)
#define NAV_PILL 12.0f
#define MORE_W 224.0f
#define BASE_Y 540.0f
#define TITLE_H 58.0f
#define FRONT_MEN 8
#define MAN_ROW 30.0f
#define MAN_W 240.0f
#define FRONT_EVERY 30000u
#define MAN_FACE 24.0f
#define BACK_MIN 900
#define BACK_BYTES 0x400000
#define PULL_MAX 40.0f
#define ROLL_MAX 64
#define TOAST_MAX 4
#define TOAST_H 42.0f
#define TOAST_LIFE 4.0f
#define FR_W 288.0f
#define FR_X (COL_LEFT + COL_WIDE - FR_W)
#define FR_Y 100.0f
#define FR_H 390.0f
#define FR_RAIL 36.0f
#define FR_HEAD HEAD_H
#define FR_ROW 50.0f
#define FR_ROW_GAME 68.0f
#define FR_SECTION 30.0f
#define FR_GAP 6.0f
#define FR_AVATAR 32.0f
#define FR_CARD_W 264.0f
#define FR_CARD_ROW 38.0f
#define FR_CARD_HEAD 64.0f
#define FR_ROWS 48
#define FR_SPOTS 512
#define FR_SPOT_EVERY 45000
#define FR_SAMPLE_ID 76561199990000000ull
#define BOX_INVITES 16

#define STABLE_API "https://api.github.com/repos/foressssst/quakezero/releases/latest"
#define BETA_API "https://api.github.com/repos/foressssst/quakezero/releases?per_page=1"
#define TAG_API "https://api.github.com/repos/foressssst/quakezero/releases/tags/v"
#define NOTES_URL "https://github.com/foressssst/quakezero/releases/download/"
#define SERVERS_API "https://www.quakeclub.com/api/servers-status"
#define STORE_URL "steam://store/282440"
#define RELEASE_PAGE "https://github.com/foressssst/quakezero/releases/tag/"
#define PACKAGE "quakezero-" PACKAGE_OS "-" PACKAGE_ARCH ".zip"
#define PACKAGE_NOTE "quakezero "
#define PART_NAME "quakezero-download.part"
#define BASE_DIR "baseqz"
#define BASE_LEGACY "baseq3"
#ifdef __APPLE__
#define SELF_APP "quakezero-launcher.app"
#define SELF_APP_LEGACY "ioquakelive-launcher.app"
#define SELF_NAME SELF_APP "/Contents/MacOS/quakezero-launcher"
#define SELF_LEGACY SELF_APP_LEGACY "/Contents/MacOS/ioquakelive-launcher"
#define GAME_NAME "quakezero.app/Contents/MacOS/quakezero"
#define GAME_LEGACY "ioquakelive.app/Contents/MacOS/ioquakelive"
#define PAK_OURS "quakezero.app/Contents/Resources/" BASE_DIR "/pak01.pk3"
#define PAK_CODE "quakezero.app/Contents/Resources/" BASE_DIR "/qzbin.pk3"
#else
#define SELF_NAME "quakezero-launcher" GAME_EXT
#define SELF_LEGACY "ioquakelive-launcher" GAME_EXT
#define SELF_WIDE L"quakezero-launcher.exe"
#define SELF_WIDE_LEGACY L"ioquakelive-launcher.exe"
#define GAME_NAME "quakezero." GAME_ARCH GAME_EXT
#define GAME_LEGACY "ioquakelive." GAME_ARCH GAME_EXT
#define PAK_OURS BASE_DIR "/pak01.pk3"
#define PAK_CODE BASE_DIR "/qzbin.pk3"
#endif
#define VULKAN_NAME "quakezero-vulkan." GAME_ARCH GAME_EXT
#define VULKAN_LEGACY "ioquakelive-vulkan." GAME_ARCH GAME_EXT
#define BIN_DIR "bin/"
#define SET_TEXT 640.0f
#define SET_W 560.0f
#define SET_X ((UI_W - SET_W) * 0.5f)
#define SET_ROW 40.0f
#define SET_ROW_TALL 54.0f
#define SET_MID 236.0f
#define SET_HIGH 156.0f
#define SET_PLAY_W 300.0f
#define SET_PLAY_Y 540.0f
#define SET_SECOND_H 36.0f
#define SET_STAGES 4
#define SET_STAGE_W 46.0f
#define SET_STAGE_GAP 4.0f
#define SET_STAGE_Y 676.0f
#define FIELD_H 44.0f
#ifdef _WIN32
#define PAK_EXAMPLE "C:/Program Files (x86)/Steam/steamapps/common/Quake Live/baseq3"
#elif defined(__APPLE__)
#define PAK_EXAMPLE "Steam/steamapps/common/Quake Live/baseq3"
#else
#define PAK_EXAMPLE "~/.local/share/Steam/steamapps/common/Quake Live/baseq3"
#endif
#define FILES_ROOT "https://pub-ad23407a3c15497799842a38688c8ab4.r2.dev/"
#define STABLE_MIRROR FILES_ROOT "launcher/release-latest.json"
#define BETA_MIRROR FILES_ROOT "launcher/release-beta.json"

#define FOLDER_NAME "quakezero"
#define ZIP_TAIL (65536 + 22)
#define ZIP_BLOCK 0x10000
#define PAK_GAME "baseqz/pak00.pk3"
#define ART_CUSTOM "baseqz/launcher.jpg"
#define OPEN_FILE "quakezero-abrir.txt"
#define OPEN_NAME 112
#define PAK_MAX_FILE 0x4000000
#define HTTP_MAX 0x40000
#define NOTES_MAX 65536
#define PAK_GAME_SIZE 962052238
#define COPY_BLOCK 0x100000

#define COL_BLACK 0x000000FF
#define COL_PURE 0xFFFFFFFF
#define COL_PAGE 0x131313FF
#define COL_P1 0x1C1C1CFF
#define COL_P2 0x252525FF
#define COL_P3 0x2E2E2EFF
#define COL_P4 0x383838FF
#define COL_WHITE 0xF0F0F0FF
#define COL_W85 0xF0F0F0E6
#define COL_W70 0xA3A3A3FF
#define COL_NAV 0xC4C4C4FF
#define COL_W40 0xA3A3A399
#define COL_DOT 0x666666FF
#define COL_INK 0x141310FF
#define COL_OK 0x5DB872FF
#define COL_MAL 0xDC5C54FF
#define COL_LINE 0x4D4D4DFF
#define COL_GOLD 0xC8A95FFF
#define COL_RED 0xD65A52FF
#define COL_BLUE 0x4D86D9FF
#define COL_HUSH 0x00000066
#define COL_RING 0xFFFFFF14
#define COL_SHADE 0x00000008

enum { CHECK_RUNNING, CHECK_DONE, CHECK_FAILED };
enum {
    FONT_PLAY,
    FONT_BRAND,
    FONT_PANEL,
    FONT_HEAD,
    FONT_TEXT,
    FONT_BODY,
    FONT_SCORE,
    FONT_BIG,
    FONT_SMALL,
    FONT_SMALLB,
    FONT_BOXNAME,
    FONT_BOXBTN,
    FONT_TINY,
    FONT_HERO,
    FONT_SV_NAME,
    FONT_SV_SCORE,
    FONT_SV_HEAD,
    FONT_SV_LIST,
    FONT_SV_META,
    FONT_SV_COUNT,
    FONT_SV_OF,
    FONT_SV_SIDE,
    FONT_SV_MAP,
    FONT_NAV,
    FONT_HUB_NAME,
    FONT_HUB_TITLE,
    FONT_HUB_DATA,
    FONT_HUB_SEASON,
    FONT_HUB_SECTION,
    FONT_HUB_ASIDE,
    FONT_HUB_LABEL,
    FONT_HUB_FIGURE,
    FONT_HUB_BIO,
    FONT_HUB_AXIS,
    FONT_HUB_WEAPON,
    FONT_HUB_DATO,
    FONT_HUB_RESULT,
    FONT_HUB_MAPLINE,
    FONT_HUB_MONO,
    FONT_HUB_PAGE,
    FONT_HUB_NUM,
    FONT_HUB_NUMB,
    FONT_HUB_RIVAL,
    FONT_HUB_MARK,
    FONT_HUB_GLOBE,
    FONT_HUB_GLOBEB,
    FONT_HUB_RANKNAME,
    FONT_HUB_RANKNUM,
    FONT_HUB_RANKSTAT,
    FONT_HUB_MANNAME,
    FONT_NOTE,
    FONT_NOTEB,
    FONT_HUB_SCORE,
    FONT_HUB_INITIAL,
    FONT_COUNT
};
#define FONT_HUB_FIRST FONT_HUB_NAME
enum { FACE_TEXT, FACE_BOLD, FACE_DISPLAY, FACE_REGULAR, FACE_MEDIUM, FACE_STRONG, FACE_COUNT };
enum { LINE_BLANK, LINE_HEAD, LINE_TITLE, LINE_BULLET, LINE_TEXT };
enum { INK_PLAIN, INK_BOLD, INK_CODE };
enum { VULKAN_PROBING, VULKAN_USABLE, VULKAN_MISSING };
#define VULKAN_CHECK "--vulkan-check"
enum { LANG_ES, LANG_EN, LANG_PT, LANG_RU, LANG_DE, LANG_ZH, LANG_JA, LANG_COUNT };
enum { SEEK_ALL, SEEK_PLAYERS, SEEK_CLANS, SEEK_SERVERS, SEEK_TABS };
enum { FOUND_PLAYER, FOUND_CLAN, FOUND_SERVER, FOUND_ME };
enum { GO_OPEN, GO_FIRST, GO_SECOND };
enum { FRA_JOIN, FRA_SEE, FRA_INVITE, FRA_CLUB, FRA_STEAM, FRA_CHAT, FRA_COUNT };
enum {
    BTN_PLAY,
    BTN_UPDATE,
    BTN_AUTO,
    BTN_CRASH,
    BTN_SERVERS,
    BTN_FRONT_JOIN,
    BTN_FRONT_INFO,
    BTN_NEWS,
    BTN_REND_0,
    BTN_REND_1,
    BTN_NEXT,
    BTN_ALT,
    BTN_BACK,
    BTN_OPT_A,
    BTN_OPT_B,
    BTN_OPT_C,
    BTN_OPT_D,
    BTN_ME,
    BTN_SEARCH,
    BTN_DISCORD,
    BTN_LANG,
    BTN_OPTS,
    BTN_MIN,
    BTN_CLOSE,
    BTN_NAV_0,
    BTN_NAV_LAST = BTN_NAV_0 + NAV_ITEMS - 1,
    BTN_NAV_MORE,
    BTN_MENU_0,
    BTN_MENU_LAST = BTN_MENU_0 + OPTS_ROWS - 1,
    BTN_LANG_0,
    BTN_LANG_LAST = BTN_LANG_0 + LANG_COUNT - 1,
    BTN_SIDE_0,
    BTN_SIDE_LAST = BTN_SIDE_0 + SIDE_ROWS - 1,
    BTN_MAN_0,
    BTN_MAN_MORE = BTN_MAN_0 + FRONT_MEN,
    BTN_PLR_0,
    BTN_PLR_LAST = BTN_PLR_0 + LIVE_MAX - 1,
    BTN_INV_0,
    BTN_INV_LAST = BTN_INV_0 + BOX_INVITES - 1,
    BTN_CONNECT,
    BTN_SEE_SERVER,
    BTN_INVITE,
    BTN_BOX_CLOSE,
    BTN_BOX_ADDR,
    BTN_BOX,
    BTN_VEIL,
    BTN_HUB_CLOSE,
    BTN_HUB_SITE,
    BTN_HUB_MODE_0,
    BTN_HUB_SEASON_0 = BTN_HUB_MODE_0 + SRV_TABS,
    BTN_HUB_SUB_0 = BTN_HUB_SEASON_0 + HUB_SEASONS,
    BTN_HUB_ALL = BTN_HUB_SUB_0 + 4,
    BTN_HUB_RANKLINK,
    BTN_HUB_PREV,
    BTN_HUB_NEXT,
    BTN_HUB_BACK,
    BTN_HUB_DEMOS_ALL,
    BTN_HUB_FOLDER,
    BTN_SRV_SORT_0,
    BTN_SRV_SORT_LAST = BTN_SRV_SORT_0 + 3,
    BTN_HUB_ROW_0,
    BTN_HUB = BTN_HUB_ROW_0 + HUB_ROWS,
    BTN_FR_ACT_0,
    BTN_FR_CARD = BTN_FR_ACT_0 + FRA_COUNT,
    BTN_FR_STEAM,
    BTN_FR_FOLD,
    BTN_FR_RAIL,
    BTN_FR_JOIN_0,
    BTN_FR_ROW_0 = BTN_FR_JOIN_0 + FR_ROWS,
    BTN_FR_INV_0 = BTN_FR_ROW_0 + FR_ROWS,
    BTN_FR_PANEL = BTN_FR_INV_0 + FR_ROWS,
    BTN_FIND_TAB_0,
    BTN_FIND_PEEK_0 = BTN_FIND_TAB_0 + SEEK_TABS,
    BTN_FIND_ROW_0 = BTN_FIND_PEEK_0 + SEEK_ROWS + 1,
    BTN_FIND_ACT_0 = BTN_FIND_ROW_0 + SEEK_ROWS + 1,
    BTN_FIND_SHEET = BTN_FIND_ACT_0 + 2,
    BTN_REPORT_TEXT,
    BTN_REPORT_NAME,
    BTN_REPORT_ATTACH,
    BTN_REPORT_RECENT,
    BTN_REPORT_IMG_0,
    BTN_REPORT_CHK_0 = BTN_REPORT_IMG_0 + REPORT_IMAGES,
    BTN_REPORT_PREVIEW = BTN_REPORT_CHK_0 + REPORT_CHECKS,
    BTN_REPORT_SEND,
    BTN_REPORT_CANCEL,
    BTN_BETA_FIELD,
    BTN_BETA_PASTE,
    BTN_BETA_GO,
    BTN_BETA_CANCEL,
    BTN_COUNT
};
enum { STEP_NONE, STEP_FILES, STEP_SETTINGS, STEP_DEMOS, STEP_PREFS };
enum { KIND_CONFIG, KIND_HUD, KIND_DEMOS, KIND_COUNT };
enum { JOB_SCAN, JOB_FILES, JOB_SETTINGS, JOB_DEMOS, JOB_INSTALL, JOB_UPDATE, JOB_REPAIR };
enum { RUN_IDLE, RUN_BUSY, RUN_OK, RUN_FAIL };
enum { FAIL_NONE, FAIL_FOLDER, FAIL_NET, FAIL_FILE, FAIL_BUSY };
enum { PHASE_DOWNLOAD, PHASE_INSTALL };
#define X(id) id,
enum {
#include "launcher_text_ids.h"
    TXT_COUNT
};
#undef X

typedef struct {
    int ax, ay, w, h, ox, oy;
} cell_t;

typedef struct {
    cell_t cells[FONT_SHIFTS];
    float advance;
    bool color;
} glyph_t;

typedef struct {
    SDL_Texture* tex;
    glyph_t glyphs[224];
    float ascent;
    float height;
    float cap;
    float scale;
    float em;
    int face;
} font_t;

typedef struct {
    Uint32 cp;
    int font;
    int page;
    glyph_t glyph;
} extra_t;

typedef struct {
    const char* file;
    bool bold;
    bool tried;
    unsigned char* data;
    stbtt_fontinfo info;
} fallback_t;

typedef struct {
    Uint32 cp;
    Uint32 col;
} nameRune_t;

typedef struct {
    float x, y, w, h;
    bool visible;
} button_t;

typedef struct {
    SDL_Texture* tex;
    int w, h;
} image_t;

typedef struct {
    float x[SHAPE_MAX], y[SHAPE_MAX], mx[SHAPE_MAX], my[SHAPE_MAX];
    int n;
} shape_t;

typedef struct {
    SDL_Vertex v[SHAPE_MAX * 4 + 8];
    int idx[SHAPE_MAX * 12 + 24];
    int nv, ni;
} mesh_t;

typedef struct {
    int step;
    bool found, picked, canLink, failed, wrongFile, share;
    bool want[2];
    char ql[1024];
    char pak[1024];
    char user[1024];
    int count[KIND_COUNT];
    Sint64 bytes[KIND_COUNT];
} setup_t;

typedef struct {
    const char* to;
    int kind;
    int depth;
    bool link;
    bool ok;
} walk_t;

typedef struct {
    bool active, local, adopt, done;
    int fail;
    char dir[1024];
    char zip[1024];
    char have[32];
} install_t;

typedef struct {
    char version[32];
    char dir[64];
    char name[32];
    char url[512];
    char hash[65];
    Sint64 size;
    bool unsignedYet;
} pack_t;

unsigned char* Launcher_DecodeJpeg(const unsigned char* data, unsigned long size, int* width, int* height, int denom);
extern const unsigned char launcherFontText[];
extern const unsigned char launcherFontBold[];
extern const unsigned char launcherFontDisplay[];
extern const unsigned char launcherFontRegular[];
extern const unsigned char launcherFontMedium[];
extern const unsigned char launcherFontStrong[];
extern const unsigned char launcherLogo[];
extern const unsigned int launcherLogoSize;
extern const unsigned char launcherSteam[];
extern const unsigned int launcherSteamSize;
extern const unsigned char launcherDiscord[];
extern const unsigned int launcherDiscordSize;
extern const unsigned char launcherSeal[];
extern const unsigned int launcherSealSize;
extern const char launcherFlagCodes[];
extern const unsigned int launcherFlagEnds[];
extern const unsigned char launcherFlags[];

static SDL_Window* window;
static SDL_Renderer* renderer;
static image_t hero, logo, iconMore, iconCheck, iconSlash, iconGear, iconSteam, iconDiscord, iconPlay, iconSeal, iconSearch, iconSort;
static float uiScale = 1.0f;
static const float artBox[4] = {-12.0f, -26.0f, UI_W + 24.0f, UI_H + 24.0f};
static const char* basePath = "";
static font_t fonts[FONT_COUNT];
static bool fontsReady;
static stbtt_fontinfo faceInfo[FACE_COUNT];
static extra_t extras[EXTRA_MAX];
static Uint16 extraSlots[EXTRA_SLOTS];
static SDL_Texture* extraPages[EXTRA_PAGES];
static int extraCount, extraPageCount, extraX, extraY, extraRow;
static fallback_t fallbacks[] = {
#if defined(_WIN32)
    {"segoeui.ttf", false}, {"segoeuib.ttf", true}, {"seguisym.ttf", false}, {"YuGothM.ttc", false}, {"YuGothB.ttc", true},
    {"malgun.ttf", false},  {"malgunbd.ttf", true}, {"msyh.ttc", false},     {"msyhbd.ttc", true},  {"Nirmala.ttc", false},
    {"LeelawUI.ttf", false}, {"ebrima.ttf", false}, {"gadugi.ttf", false},   {"seguihis.ttf", false}, {"cambria.ttc", false},
    {"seguiemj.ttf", false},
#elif defined(__APPLE__)
    {"/System/Library/Fonts/Supplemental/Arial.ttf", false},
    {"/System/Library/Fonts/Supplemental/Arial Bold.ttf", true},
    {"/System/Library/Fonts/Supplemental/Arial Unicode.ttf", false},
    {"/System/Library/Fonts/Apple Symbols.ttf", false},
    {"/Library/Fonts/Arial Unicode.ttf", false},
    {"/System/Library/Fonts/PingFang.ttc", false},
    {"/System/Library/Fonts/Hiragino Sans GB.ttc", false},
    {"/System/Library/Fonts/ヒラギノ角ゴシック W3.ttc", false},
    {"/System/Library/Fonts/ヒラギノ角ゴシック W6.ttc", true},
#else
    {"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", false},
    {"/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", true},
    {"/usr/share/fonts/TTF/DejaVuSans.ttf", false},
    {"/usr/share/fonts/TTF/DejaVuSans-Bold.ttf", true},
    {"/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf", false},
    {"/usr/share/fonts/dejavu-sans-fonts/DejaVuSans-Bold.ttf", true},
    {"/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf", false},
    {"/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf", true},
    {"/usr/share/fonts/noto/NotoSans-Regular.ttf", false},
    {"/usr/share/fonts/noto/NotoSans-Bold.ttf", true},
    {"/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc", false},
    {"/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc", true},
    {"/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc", false},
    {"/usr/share/fonts/noto-cjk/NotoSansCJK-Bold.ttc", true},
    {"/usr/share/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc", false},
    {"/usr/share/fonts/google-noto-cjk/NotoSansCJK-Bold.ttc", true},
    {"/usr/share/fonts/truetype/noto/NotoSansSymbols2-Regular.ttf", false},
    {"/usr/share/fonts/noto/NotoSansSymbols2-Regular.ttf", false},
    {"/usr/share/fonts/truetype/noto/NotoSansSymbols-Regular.ttf", false},
    {"/usr/share/fonts/noto/NotoSansSymbols-Regular.ttf", false},
    {"/usr/share/fonts/truetype/noto/NotoSansMath-Regular.ttf", false},
    {"/usr/share/fonts/noto/NotoSansMath-Regular.ttf", false},
    {"/usr/share/fonts/truetype/droid/DroidSansFallbackFull.ttf", false},
    {"/usr/share/fonts/google-droid-sans-fonts/DroidSansFallbackFull.ttf", false},
    {"/usr/share/fonts/truetype/wqy/wqy-microhei.ttc", false},
    {"/usr/share/fonts/wenquanyi/wqy-microhei/wqy-microhei.ttc", false},
#endif
};
static button_t buttons[BTN_COUNT];
static float heat[BTN_COUNT];
static SDL_Cursor* cursorArrow;
static SDL_Cursor* cursorHand;
static int hotButton = -1;
static float navLit[NAV_ITEMS], navX[NAV_ITEMS], navW[NAV_ITEMS], pillX = -1.0f, pillW;
static bool gameFound, vulkanFound, firstRun;
static int rendererHint = -1;
static int rendererPref = -1;
static SDL_AtomicInt vulkanState;
static char** gameArgs;
static int gameArgCount;
static float introHeat, dragStart, dragFrom, textTrack;
static bool hubDrag;
static float notesHeat;
static float stepHeat = 1.0f, slideX, slideFade = 1.0f;
typedef struct {
    char key[48];
    float from, goal;
    Uint64 at;
} roll_t;
static roll_t rolls[ROLL_MAX];
static int rollCount;
static Uint64 rollUntil;
typedef struct {
    char text[128];
    Uint64 at;
    float y;
} toast_t;
static toast_t toasts[TOAST_MAX];
static bool checkAsked;
static bool runePlain;
static int stepDir, stepFrom;
static float setupBodyEnd;
static Uint64 stepStart;
static float panelTop = PANEL_LOW;
static bool qlNameOn;
static bool optsOpen, betaChannel, startMinimized, startupOn, autoTried, prefStartup, prefBeta, prefShortcut, prefDemos, demosOn, checkPending, trayOnGame;
static bool autoUpdateOn = true;
static float optsHeat;
static bool moreOpen, findOpen;
static float findHeat;
static int findTab, findPick;
static float moreHeat, moreX;
static char connectTo[64], demoTo[128], joinNow[64];
static char srvText[64];

typedef struct {
    const char* name;
    const char* def;
    const char* range;
    const char* text[LANG_COUNT];
    int group;
    float high;
} command_t;

typedef struct {
    const char* name;
    const char* value;
    int tip;
} commandTip_t;

static char* cmdData;
static command_t* cmdList;
static int cmdCount, cmdGroup;
static bool cmdFailed;
static char cmdText[64];
static bool srvNoEmpty, srvNoFull, favSteamDone;
#define FAV_MAX 64
#define REC_MAX 16
#define SRV_FAV_TAB (SRV_MODES + 2)
#define SRV_REC_TAB (SRV_MODES + 3)
static char favAddr[FAV_MAX][48];
static int favCount;
static char recAddr[REC_MAX][48];
static int recCount;
static int srvPing;
enum { SORT_SERVERS, SORT_LOCAL, SORT_CLANS, SORT_ROSTER, SORT_SUMMARY, SORT_WEAPONS, SORT_FLAGS, SORT_LISTS };
typedef struct {
    int col;
    bool flip;
} sortBy_t;
static const sortBy_t sortStart[SORT_LISTS] = {{0, false}, {1, false}, {0, false}, {0, false}, {0, false}, {-1, false}, {-1, false}};
static sortBy_t sortBy[SORT_LISTS] = {{0, false}, {1, false}, {0, false}, {0, false}, {0, false}, {-1, false}, {-1, false}};
static Sint64 crashSeen, crashAt;
static bool reportOpen;
static bool betaOpen;
static float betaHeat;
static Uint64 setupArmed;
static void Crash_Clear(void);
static const int srvPings[] = {0, 25, 50, 75, 100, 150, 200};
static SDL_Thread* checkThread;
typedef struct {
    char name[96], map[32], mode[64], addr[48];
    int players, max;
} server_t;
typedef struct {
    char map[32];
    image_t img, mini, soft;
    float heat;
} shot_t;
typedef struct {
    char name[64], raw[96], avatar[160], country[4], clanTag[24], clanPic[160], steamId[24];
    int team, score;
    bool clan, qz;
} player_t;
typedef struct {
    char key[200];
    image_t img;
    float heat;
    Uint64 again;
    int tries;
    bool done;
} pic_t;
typedef struct {
    char steamId[24], raw[128], title[96], country[4], clanTag[24], clanName[96], avatar[200], banner[200], flag[200], thumb[200];
    Uint32 titleColor;
    int status, elo, rank, total, left, kind;
    float kd, lg, rg;
    bool clan, haveKd, haveLg, haveRg, linked;
} profile_t;
typedef struct {
    char key[200];
    unsigned char* data;
    size_t size;
    unsigned char* rgba;
    int w, h;
    bool got;
} picNew_t;
typedef struct {
    unsigned char* rgba;
    int w, h;
} pixels_t;
typedef struct {
    char map[32];
    pixels_t img, mini, soft;
} shotNew_t;
static shot_t shots[SHOT_MAX];
static shotNew_t shotsNew[SHOT_MAX];
static char shotsTried[SHOT_MAX][32], shotsJob[SHOT_MAX][32];
static int shotCount, shotsNewCount, shotsNewNext, shotsTriedCount, shotsJobCount;
static SDL_AtomicInt shotsState;
static SDL_Thread* shotsThread;
static server_t servers[SRV_MAX], serversNext[SRV_MAX];
typedef struct {
    server_t s;
    char tags[128];
    char need[24];
    int ping, arena;
    bool club;
} listed_t;
static listed_t srvList[STEAMW_MAX];
static int srvView[STEAMW_MAX];
static int srvCount, sidePick[SIDE_ROWS], sideCount, srvShown[48], srvShownCount;
static Uint64 srvAt;
static int serverCount, serversNextCount, serversTotal;
static SDL_AtomicInt serversState;
static SDL_Thread* serversThread;
static Uint64 serversWhen;
static bool serversLoaded, serversFailed;
static char serversText[65536];
static server_t boxServer;
static bool boxOpen, boxForeign, boxInvite, liveLoaded, liveFailed, liveAgain;
static Uint64 boxInviteId[BOX_INVITES], boxInvited[64];
static int boxInvitedCount;
static float boxHeat, boxGoal, boxView, boxMost, boxPull;
static player_t livePlayers[LIVE_MAX], liveNext[LIVE_MAX];
typedef struct {
    player_t men[LIVE_MAX];
    int count, score[2];
    char game[24], addr[48];
} live_t;
static live_t frontLive;
static char frontAsked[48];
static Uint64 frontAskedAt;
static float frontHeat, frontDim;
static bool frontClub;
static bool Front_Due(void);
static const listed_t* Front_Server(void);
static int liveCount, liveNextCount, liveScore[2], liveNextScore[2], boxWant;
static char liveGame[24], liveNextGame[24], liveNextAddr[48];
static char liveText[65536];
static SDL_AtomicInt liveState;
static SDL_Thread* liveThread;
static pic_t pics[PIC_MAX];
static picNew_t picsNew[PIC_JOBS];
static char picsJob[PIC_JOBS][200];
static int picCount, picsJobCount;
static SDL_AtomicInt picsState;
static SDL_Thread* picsThread;
static Uint64 liveWhen;
static profile_t meProfile, meNext;
static SDL_AtomicInt meState;
static SDL_Thread* meThread;
static float boxClipTop, boxClipBottom;
static bool waitLock;
static bool movedNow;
#ifdef _WIN32
static HANDLE instanceLock;
#else
static int instanceLock = -1;
#endif

static SDL_AtomicInt checkState;
static SDL_AtomicInt seasonRemote;
enum { SEASON_AUTO, SEASON_ON, SEASON_OFF };
static char httpText[HTTP_MAX];
static char latestTag[32];
static char latestVersion[32];
static char latestShown[32];
static char installedShown[32];
static char betaCode[24];
static char checkCode[24];
static char betaDir[64];
static bool betaOver;
static bool betaOff;
static bool updateAvailable;
static char latestNotes[NOTES_MAX];
static char langNotes[LANG_COUNT][NOTES_MAX];
static char notesFetched[NOTES_MAX];
static char notesNew[LANG_COUNT][NOTES_MAX];
static SDL_AtomicInt notesReady, checkAlive, checkStop;

static setup_t setup;
static int setupSaved;
static int wrapMost;
static bool wrapCenter;
static image_t backNow, backOld;
static char backMap[32], backLast[32], backJob[32], frontAddr[48];
static float backHeat;
static SDL_AtomicInt backState;
static SDL_Thread* backThread;
static unsigned char* backPixels;
static int backW, backH;
static bool frWide, frRail, srvClub;
static Uint64 frPick;
static float frPickMid, frPickHeat, frCardX, frCardY, frCardH;
static SDL_AtomicInt jobRun, jobKb, jobStop, pickState, jobTotal, jobPhase, jobFail;
static SDL_Thread* jobThread;
static int jobKind;
static Sint64 jobBytes;
static install_t install;
static pack_t packLatest, packJob;
static char jobText[HTTP_MAX];
static char jobVersion[32];
static char installedVersion[32] = PRODUCT_VERSION;
static char selfPath[1024];
#ifdef __APPLE__
static char selfApp[1024];
static char appRoot[1024];
#endif
static char pickPath[1024];
static Sint64 userWhen;
static bool steamMissing, steamSignedIn;
static Uint64 steamChecked, steamLaunch, steamReady;

enum { FRG_QL, FRG_ONLINE, FRG_OFFLINE, FRG_COUNT };

typedef struct {
    Uint64 id;
    image_t img;
    float heat;
} frAvatar_t;

typedef struct {
    Uint64 id;
    char addr[48];
} frSpot_t;

static steamFriend_t frList[STEAMF_MAX];
static char frMeName[64];
static char frPlain[STEAMF_MAX][96];
static int frCount, frOrder[STEAMF_MAX], frVersion = -1, frOnline, frState, frAvatarCount, frGroupSize[FRG_COUNT];
static frAvatar_t frAvatars[STEAMF_MAX];
static frSpot_t frSpots[FR_SPOTS], frSpotsNext[FR_SPOTS];
static char frSpotAddrs[SRV_MAX][48];
static char frSpotText[65536];
static int frSpotCount, frSpotsNextCount, frSpotAddrCount;
static bool frSpotted[STEAMF_MAX];
static SDL_AtomicInt frSpotState;
static SDL_Thread* frSpotThread;
static Uint64 frSpotWhen, frCardWant, frRowId[FR_ROWS];
static bool frOpen, frFold = true, frSample, frForce, frCardInvite;
static Uint64 frProbeUntil;
static float frListGoal, frListView, frListPull, frListMost;
static bool Friends_Over(float x, float y);
static bool Friends_Card(float x, float y);
static Uint64 frLast;
static bool Fr_CanInvite(void);
static bool Fr_Addr(const char* s);
static float Box_Invite(float x, float y, float w, bool draw);
static float Box_Friends(float x, float y, float w, bool draw);
static void Fr_Enrich(void);
static int Live_Query(const char* addr, player_t* out, int max);
#ifdef _WIN32
static void Ping_Sockets(void);
#endif

static const char* textsLang[LANG_COUNT][TXT_COUNT];
static const char** texts = textsLang[LANG_ES];
static const char* const langCodes[LANG_COUNT] = {"es", "en", "pt", "ru", "de", "zh", "ja"};
static int lang = LANG_ES;
static bool langChosen, langOpen;
static float langHeat;
static image_t langFlags[LANG_COUNT];
static void Date_Text(char* out, size_t size, const char* pattern, int weekday, int day, int month, int year);

#define X(id) #id,
static const char* const textIds[TXT_COUNT] = {
#include "launcher_text_ids.h"
};
#undef X

#define T(id) texts[id]

static unsigned Rd16(const unsigned char* p) {
    return (unsigned)p[0] | ((unsigned)p[1] << 8);
}

static unsigned Rd32(const unsigned char* p) {
    return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}

#include "parts/render.c"
#include "parts/text.c"
#include "parts/net.c"
#include "parts/install.c"
#include "parts/data.c"
#include "parts/app.c"
#include "parts/home.c"
#include "parts/notes.c"
#include "parts/front.c"
#include "parts/sort.c"
#include "parts/hub_views.c"
#include "parts/servers.c"
#include "parts/matches.c"
#include "parts/hub.c"
#include "parts/friends.c"
#include "parts/search.c"
#include "parts/report.c"
#include "parts/beta.c"
#include "parts/frame.c"
#include "parts/main.c"
