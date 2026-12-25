#define SETTINGS_FILE "baseqz/launcher.toml"
#define SETTINGS_OLD "baseqz/launcher.cfg"

static void Settings_Path(char* path, size_t size) {
    SDL_snprintf(path, size, "%s" SETTINGS_FILE, basePath);
}

static void Cfg_Word(const char* text, const char* key, char* out, size_t size) {
    size_t n = strlen(key), i = 0;
    const char* p = text;

    out[0] = '\0';
    while (p && *p) {
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        if (!strncmp(p, key, n) && (p[n] == ' ' || p[n] == '\t' || p[n] == '=')) {
            const char* v = p + n;
            char quote = 0;

            while (*v == ' ' || *v == '\t') {
                v++;
            }
            if (*v == '=') {
                v++;
                while (*v == ' ' || *v == '\t') {
                    v++;
                }
                if (*v == '"' || *v == '\'') {
                    quote = *v++;
                }
            }
            for (; *v && *v != '\r' && *v != '\n' && i < size - 1; v++) {
                if (quote && *v == quote) {
                    break;
                }
                if (quote == '"' && *v == '\\' && v[1]) {
                    v++;
                } else if (!quote && (*v == '#' || *v == ' ' || *v == '\t')) {
                    break;
                }
                out[i++] = *v;
            }
            out[i] = '\0';
            return;
        }
        p = strchr(p, '\n');
        if (p) {
            p++;
        }
    }
}

static bool Game_Has(const char* root, const char* name) {
    char path[1200];

    SDL_snprintf(path, sizeof(path), "%s" BIN_DIR "%s", root, name);
    if (Path_IsFile(path)) {
        return true;
    }
    SDL_snprintf(path, sizeof(path), "%s%s", root, name);
    return Path_IsFile(path);
}

static bool Code_Has(const char* root) {
#ifdef __APPLE__
    return Game_Has(root, PAK_CODE);
#else
    char path[1200];

    SDL_snprintf(path, sizeof(path), "%s" PAK_CODE, root);
    return Path_IsFile(path);
#endif
}

static void Game_At(const char* root, const char* name, char* out, size_t size) {
    SDL_snprintf(out, size, "%s" BIN_DIR "%s", root, name);
    if (!Path_IsFile(out)) {
        SDL_snprintf(out, size, "%s%s", root, name);
    }
}

static bool Game_Version(const char* root, char* out, size_t size) {
    static const char* const marks[] = {"quakezero v", "ioquakezero ", "ioquakelive "};
    char path[1200];
    size_t length, i, n, m, k;
    char* data;

    Game_At(root, GAME_NAME, path, sizeof(path));
    data = SDL_LoadFile(path, &length);
    if (!data) {
        return false;
    }
    for (i = 0; i < length; i++) {
        if (data[i] != 'i' && data[i] != 'q') {
            continue;
        }
        for (k = 0; k < SDL_arraysize(marks); k++) {
            m = SDL_strlen(marks[k]);
            if (i + m < length && !SDL_memcmp(data + i, marks[k], m) && SDL_isdigit((unsigned char)data[i + m])) {
                break;
            }
        }
        if (k == SDL_arraysize(marks)) {
            continue;
        }
        i += m;
        for (n = 0; i < length && n + 1 < size && (SDL_isalnum((unsigned char)data[i]) || data[i] == '.' || data[i] == '-'); i++) {
            out[n++] = data[i];
        }
        out[n] = '\0';
        SDL_free(data);
        return true;
    }
    SDL_free(data);
    return false;
}

static const char* const sortNames[SORT_LISTS] = {"servers", "demos", "clans", "roster", "match", "weapons", "flags"};

static void Sort_Load(const char* text) {
    char key[32], word[16];
    int i;

    for (i = 1; i < SORT_LISTS; i++) {
        SDL_snprintf(key, sizeof(key), "sort_%s", sortNames[i]);
        Cfg_Word(text, key, word, sizeof(word));
        if (word[0]) {
            sortBy[i].col = SDL_clamp(SDL_atoi(word), -1, SORT_NAME);
            sortBy[i].flip = SDL_strchr(word, 'r') != NULL;
        }
    }
    Cfg_Word(text, "sort_servers", word, sizeof(word));
    sortBy[SORT_SERVERS].flip = SDL_strchr(word, 'r') != NULL;
}

static void Sort_Save(char* text, size_t size) {
    int i;

    for (i = 0; i < SORT_LISTS; i++) {
        if (sortBy[i].col != sortStart[i].col || sortBy[i].flip) {
            SDL_snprintf(text + SDL_strlen(text), size - SDL_strlen(text), "sort_%s = \"%d%s\"\n", sortNames[i], sortBy[i].col,
                         sortBy[i].flip ? "r" : "");
        }
    }
}

static bool Menus_Open(void) {
    return optsOpen || langOpen || moreOpen || findOpen || frPick;
}

static void Menus_Close(void) {
    optsOpen = false;
    langOpen = false;
    moreOpen = false;
    findOpen = false;
    frLast = frPick;
    frPick = 0;
}

static void Settings_Write(const char* root);
static void Fav_Add(const char* addr);
static void Rec_Add(const char* addr);
static void Addr_Parse(const char* list, void (*add)(const char*));

static void Settings_Load(void) {
    char path[1024], version[32] = "", by[32] = "", found[32], word[16], number[32], favs[FAV_MAX * 48];
    char* text;
    bool old = false;

    Settings_Path(path, sizeof(path));
    text = SDL_LoadFile(path, NULL);
    if (!text) {
        SDL_snprintf(path, sizeof(path), "%s" SETTINGS_OLD, basePath);
        text = SDL_LoadFile(path, NULL);
        old = text != NULL;
    }
    firstRun = !text;
    if (text) {
        Cfg_Word(text, "version", version, sizeof(version));
        Cfg_Word(text, "by", by, sizeof(by));
    }
    if (gameFound && Game_Version(basePath, found, sizeof(found))) {
        SDL_strlcpy(installedVersion, found, sizeof(installedVersion));
    } else if (version[0] && (!SDL_strcmp(by, PRODUCT_VERSION) || Version_Compare(version, PRODUCT_VERSION) >= 0)) {
        SDL_strlcpy(installedVersion, version, sizeof(installedVersion));
    } else if (gameFound) {
        SDL_strlcpy(installedVersion, "0", sizeof(installedVersion));
    }
    if (version[0] && !SDL_strcmp(version, installedVersion)) {
        Cfg_Word(text, "shown", installedShown, sizeof(installedShown));
    }
    Cfg_Word(text, "beta", number, sizeof(number));
    Beta_Code(number, betaCode, sizeof(betaCode));
    Cfg_Word(text, "setup", word, sizeof(word));
    setupSaved = !SDL_strcmp(word, "1")   ? STEP_FILES
                 : !SDL_strcmp(word, "2") ? STEP_SETTINGS
                 : !SDL_strcmp(word, "3") ? STEP_DEMOS
                 : !SDL_strcmp(word, "4") ? STEP_PREFS
                                          : STEP_NONE;
    Cfg_Word(text, "channel", word, sizeof(word));
    betaChannel = !SDL_strcmp(word, "beta");
    Cfg_Word(text, "language", word, sizeof(word));
#ifdef LAUNCHER_SHOT
    if (Lang_Find(SDL_getenv("LAUNCHER_LANG")) >= 0) {
        word[0] = '\0';
    }
#endif
    if (Lang_Find(word) >= 0) {
        Lang_Use(Lang_Find(word));
        langChosen = true;
    }
    Cfg_Word(text, "renderer", word, sizeof(word));
    rendererPref = !SDL_strcmp(word, "vulkan") ? 1 : !SDL_strcmp(word, "opengl") ? 0 : -1;
    Cfg_Word(text, "hide_empty", word, sizeof(word));
    srvNoEmpty = !SDL_strcmp(word, "1");
    Cfg_Word(text, "hide_full", word, sizeof(word));
    srvNoFull = !SDL_strcmp(word, "1");
    Cfg_Word(text, "favorites", favs, sizeof(favs));
    favCount = 0;
    Addr_Parse(favs, Fav_Add);
    Cfg_Word(text, "recent_servers", favs, sizeof(favs));
    recCount = 0;
    Addr_Parse(favs, Rec_Add);
    Cfg_Word(text, "favorites_steam", word, sizeof(word));
    favSteamDone = !SDL_strcmp(word, "1");
    Cfg_Word(text, "tray_game", word, sizeof(word));
    trayOnGame = !SDL_strcmp(word, "1");
    Cfg_Word(text, "quakelive_name", word, sizeof(word));
    qlNameOn = !SDL_strcmp(word, "1");
    Cfg_Word(text, "auto_update", word, sizeof(word));
    autoUpdateOn = SDL_strcmp(word, "0") != 0;
    Cfg_Word(text, "crash_seen", number, sizeof(number));
    crashSeen = SDL_strtoll(number, NULL, 10);
    Cfg_Word(text, "server_sort", word, sizeof(word));
    sortBy[SORT_SERVERS].col = !SDL_strcmp(word, "players") ? 1 : !SDL_strcmp(word, "mode") ? 2 : !SDL_strcmp(word, "name") ? 3 : 0;
    Sort_Load(text);
    Cfg_Word(text, "back_map", backLast, sizeof(backLast));
    Cfg_Word(text, "friends_open", word, sizeof(word));
    frWide = !SDL_strcmp(word, "1");
    Cfg_Word(text, "max_ping", word, sizeof(word));
    for (srvPing = (int)SDL_arraysize(srvPings) - 1; srvPing > 0 && srvPings[srvPing] != SDL_atoi(word); srvPing--) {
    }
    SDL_free(text);
    if (old) {
        char fresh[1024];

        Settings_Write(basePath);
        Settings_Path(fresh, sizeof(fresh));
        if (Path_IsFile(fresh)) {
            SDL_RemovePath(path);
        }
    }
}

static void Addr_Write(char* text, size_t size, const char* key, char (*list)[48], int count) {
    int i;

    if (!count) {
        return;
    }
    SDL_snprintf(text + strlen(text), size - strlen(text), "%s = \"", key);
    for (i = 0; i < count; i++) {
        SDL_strlcat(text, list[i], size);
        SDL_strlcat(text, i + 1 < count ? "," : "\"\n", size);
    }
}

static void Settings_Write(const char* root) {
    char path[1200], text[1000 + (FAV_MAX + REC_MAX) * 48];

    SDL_snprintf(text, sizeof(text), "version = \"%s\"\nby = \"" PRODUCT_VERSION "\"\nchannel = \"%s\"\n", installedVersion,
                 betaChannel ? "beta" : "stable");
    if (installedShown[0]) {
        SDL_snprintf(text + strlen(text), sizeof(text) - strlen(text), "shown = \"%s\"\n", installedShown);
    }
    if (betaCode[0] && !betaAsked) {
        SDL_snprintf(text + strlen(text), sizeof(text) - strlen(text), "beta = \"%s\"\n", betaCode);
    }
    if (setupSaved != STEP_NONE) {
        SDL_snprintf(text + strlen(text), sizeof(text) - strlen(text), "setup = %d\n", setupSaved);
    }
    if (langChosen) {
        SDL_snprintf(text + strlen(text), sizeof(text) - strlen(text), "language = \"%s\"\n", langCodes[lang]);
    }
    if (rendererPref >= 0) {
        SDL_snprintf(text + strlen(text), sizeof(text) - strlen(text), "renderer = \"%s\"\n", rendererPref ? "vulkan" : "opengl");
    }
    if (srvNoEmpty) {
        SDL_strlcat(text, "hide_empty = 1\n", sizeof(text));
    }
    if (srvNoFull) {
        SDL_strlcat(text, "hide_full = 1\n", sizeof(text));
    }
    if (srvPing) {
        SDL_snprintf(text + strlen(text), sizeof(text) - strlen(text), "max_ping = %d\n", srvPings[srvPing]);
    }
    if (sortBy[SORT_SERVERS].col) {
        SDL_snprintf(text + strlen(text), sizeof(text) - strlen(text), "server_sort = \"%s\"\n",
                     sortBy[SORT_SERVERS].col == 1 ? "players" : sortBy[SORT_SERVERS].col == 2 ? "mode" : "name");
    }
    Sort_Save(text, sizeof(text));
    if (backLast[0]) {
        SDL_snprintf(text + strlen(text), sizeof(text) - strlen(text), "back_map = \"%s\"\n", backLast);
    }
    if (frWide) {
        SDL_strlcat(text, "friends_open = 1\n", sizeof(text));
    }
    if (favSteamDone) {
        SDL_strlcat(text, "favorites_steam = 1\n", sizeof(text));
    }
    if (trayOnGame) {
        SDL_strlcat(text, "tray_game = 1\n", sizeof(text));
    }
    if (qlNameOn) {
        SDL_strlcat(text, "quakelive_name = 1\n", sizeof(text));
    }
    if (!autoUpdateOn) {
        SDL_strlcat(text, "auto_update = 0\n", sizeof(text));
    }
    if (crashSeen > 0) {
        SDL_snprintf(text + strlen(text), sizeof(text) - strlen(text), "crash_seen = %" SDL_PRIs64 "\n", crashSeen);
    }
    Addr_Write(text, sizeof(text), "favorites", favAddr, favCount);
    Addr_Write(text, sizeof(text), "recent_servers", recAddr, recCount);
    SDL_snprintf(path, sizeof(path), "%s" SETTINGS_FILE, root);
    SDL_SaveFile(path, text, strlen(text));
}

static void Settings_Save(void) {
#ifdef LAUNCHER_SHOT
    if (SDL_getenv("LAUNCHER_CLIC")) {
        return;
    }
#endif
    Settings_Write(basePath);
}

static bool Pak_Valid(const char* path) {
    SDL_PathInfo info;

    return SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE && info.size == PAK_GAME_SIZE;
}

static void Wake(void) {
    SDL_Event event;

    SDL_zero(event);
    event.type = SDL_EVENT_USER;
    SDL_PushEvent(&event);
}

static bool File_Link(const char* from, const char* to) {
#ifdef _WIN32
    wchar_t a[1024], b[1024];

    return MultiByteToWideChar(CP_UTF8, 0, from, -1, a, 1024) && MultiByteToWideChar(CP_UTF8, 0, to, -1, b, 1024) &&
           CreateHardLinkW(b, a, NULL);
#else
    return link(from, to) == 0;
#endif
}

static void File_Stamp(const char* from, const char* to) {
#ifdef _WIN32
    wchar_t a[1024], b[1024];
    WIN32_FILE_ATTRIBUTE_DATA data;
    HANDLE h;

    if (!MultiByteToWideChar(CP_UTF8, 0, from, -1, a, 1024) || !MultiByteToWideChar(CP_UTF8, 0, to, -1, b, 1024) ||
        !GetFileAttributesExW(a, GetFileExInfoStandard, &data)) {
        return;
    }
    h = CreateFileW(b, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        SetFileTime(h, NULL, NULL, &data.ftLastWriteTime);
        CloseHandle(h);
    }
#else
    struct stat st;
    struct timeval tv[2];

    if (stat(from, &st) == 0) {
        tv[0].tv_sec = st.st_atime;
        tv[0].tv_usec = 0;
        tv[1].tv_sec = st.st_mtime;
        tv[1].tv_usec = 0;
        utimes(to, tv);
    }
#endif
}

static bool File_Copy(const char* from, const char* to) {
    char part[1210];
    SDL_IOStream* in = SDL_IOFromFile(from, "rb");
    SDL_IOStream* out;
    char* block;
    size_t n;
    bool ok;

    SDL_snprintf(part, sizeof(part), "%s.part", to);
    out = in ? SDL_IOFromFile(part, "wb") : NULL;
    block = out ? malloc(COPY_BLOCK) : NULL;
    ok = block != NULL;
    while (ok && (n = SDL_ReadIO(in, block, COPY_BLOCK)) > 0) {
        ok = SDL_WriteIO(out, block, n) == n && !SDL_GetAtomicInt(&jobStop);
        SDL_AddAtomicInt(&jobKb, (int)(n >> 10));
    }
    ok = ok && SDL_GetIOStatus(in) == SDL_IO_STATUS_EOF;
    free(block);
    if (in) {
        SDL_CloseIO(in);
    }
    if (out && !SDL_CloseIO(out)) {
        ok = false;
    }
    if (ok) {
        ok = SDL_RenamePath(part, to);
    }
    if (!ok && out) {
        SDL_RemovePath(part);
    }
    return ok;
}

static bool File_Place(const char* from, const char* to, Sint64 size, bool link) {
    SDL_PathInfo info;

    if (SDL_GetPathInfo(to, &info) || (link && File_Link(from, to))) {
        SDL_AddAtomicInt(&jobKb, (int)(size >> 10));
        return true;
    }
    return File_Copy(from, to);
}

static SDL_EnumerationResult SDLCALL Tree_Each(void* userdata, const char* dir, const char* name) {
    walk_t* walk = userdata;
    char from[1200], to[1200], over[1200];
    SDL_PathInfo info;
    const char* ext = strrchr(name, '.');

    if (SDL_GetAtomicInt(&jobStop)) {
        return SDL_ENUM_SUCCESS;
    }
    SDL_snprintf(from, sizeof(from), "%s%s", dir, name);
    if (!SDL_GetPathInfo(from, &info)) {
        return SDL_ENUM_CONTINUE;
    }
    if (info.type == SDL_PATHTYPE_DIRECTORY) {
        if (walk->kind != KIND_CONFIG && walk->depth < 6) {
            walk_t inner = *walk;

            inner.depth++;
            if (walk->to) {
                SDL_snprintf(to, sizeof(to), "%s/%s", walk->to, name);
                inner.to = to;
            }
            if (walk->over) {
                SDL_snprintf(over, sizeof(over), "%s/%s", walk->over, name);
                inner.over = over;
            }
            SDL_EnumerateDirectory(from, Tree_Each, &inner);
            walk->ok = walk->ok && inner.ok;
        }
        return SDL_ENUM_CONTINUE;
    }
    if (info.type != SDL_PATHTYPE_FILE || (walk->kind == KIND_CONFIG && (!ext || SDL_strcasecmp(ext, ".cfg"))) ||
        (walk->kind == KIND_DEMOS && (!ext || SDL_strncasecmp(ext, ".dm_", 4)))) {
        return SDL_ENUM_CONTINUE;
    }
    if (walk->over) {
        SDL_snprintf(over, sizeof(over), "%s/%s", walk->over, name);
        if (SDL_GetPathInfo(over, NULL)) {
            return SDL_ENUM_CONTINUE;
        }
    }
    if (!walk->to) {
        setup.count[walk->kind]++;
        setup.bytes[walk->kind] += (Sint64)info.size;
        return SDL_ENUM_CONTINUE;
    }
    SDL_CreateDirectory(walk->to);
    SDL_snprintf(to, sizeof(to), "%s/%s", walk->to, name);
    if (!File_Place(from, to, (Sint64)info.size, walk->link)) {
        walk->ok = false;
    } else if (walk->kind == KIND_DEMOS) {
        File_Stamp(from, to);
    }
    return SDL_ENUM_CONTINUE;
}

static bool Tree_Walk(int kind, const char* to, bool link) {
    static const char* const folders[KIND_COUNT] = {"", "/ui", "/demos"};
    char from[1200], dest[1200], over[1200];
    walk_t walk;

    memset(&walk, 0, sizeof(walk));
    walk.kind = kind;
    walk.link = link;
    walk.ok = true;
    if (to) {
        SDL_snprintf(dest, sizeof(dest), "%s%s", to, folders[kind]);
        walk.to = dest;
    }
    if (setup.user[0]) {
        SDL_snprintf(from, sizeof(from), "%s%s", setup.user, folders[kind]);
        SDL_EnumerateDirectory(from, Tree_Each, &walk);
    }
    if (kind == KIND_HUD && setup.ql[0]) {
        if (setup.user[0]) {
            SDL_snprintf(over, sizeof(over), "%s%s", setup.user, folders[kind]);
            walk.over = over;
        }
        SDL_snprintf(from, sizeof(from), "%s/baseq3%s", setup.ql, folders[kind]);
        SDL_EnumerateDirectory(from, Tree_Each, &walk);
    }
    return walk.ok;
}

static bool Steam_Root(char* out, int size) {
#ifdef _WIN32
    wchar_t wide[1024];
    DWORD bytes = sizeof(wide);

    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", RRF_RT_REG_SZ, NULL, wide, &bytes) != ERROR_SUCCESS) {
        return false;
    }
    return WideCharToMultiByte(CP_UTF8, 0, wide, -1, out, size, NULL, NULL) > 0;
#elif defined(__linux__)
    static const char* const dirs[] = {".steam/steam", ".local/share/Steam", ".var/app/com.valvesoftware.Steam/.local/share/Steam"};
    const char* home = SDL_GetUserFolder(SDL_FOLDER_HOME);
    char path[1200];
    SDL_PathInfo info;
    int i;

    for (i = 0; home && i < (int)SDL_arraysize(dirs); i++) {
        SDL_snprintf(path, sizeof(path), "%s%s/steamapps", home, dirs[i]);
        if (SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY) {
            SDL_snprintf(out, size, "%s%s", home, dirs[i]);
            return true;
        }
    }
    return false;
#elif defined(__APPLE__)
    const char* home = SDL_GetUserFolder(SDL_FOLDER_HOME);
    char path[1200];
    SDL_PathInfo info;

    if (!home) {
        return false;
    }
    SDL_snprintf(path, sizeof(path), "%sLibrary/Application Support/Steam/steamapps", home);
    if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_DIRECTORY) {
        return false;
    }
    SDL_snprintf(out, size, "%sLibrary/Application Support/Steam", home);
    return true;
#else
    (void)out;
    (void)size;
    return false;
#endif
}

static bool Steam_Running(void) {
#ifdef _WIN32
    wchar_t image[1024];
    DWORD pid = 0, bytes = sizeof(pid), size = 1024;
    HANDLE process;
    bool running = false;

    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam\\ActiveProcess", L"pid", RRF_RT_REG_DWORD, NULL, &pid, &bytes) != ERROR_SUCCESS || !pid) {
        return false;
    }
    process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) {
        return false;
    }
    if (QueryFullProcessImageNameW(process, 0, image, &size) && size >= 10) {
        running = !_wcsicmp(image + size - 10, L"\\steam.exe");
    }
    CloseHandle(process);
    return running;
#elif defined(__linux__)
    const char* home = SDL_GetUserFolder(SDL_FOLDER_HOME);
    char path[1200];
    char comm[64];
    char* text;
    long pid;
    SDL_IOStream* f;
    size_t got;

    SDL_snprintf(path, sizeof(path), "%s.steam/steam.pid", home ? home : "/");
    text = SDL_LoadFile(path, NULL);
    if (!text) {
        return true;
    }
    pid = atol(text);
    SDL_free(text);
    if (pid <= 0) {
        return true;
    }
    SDL_snprintf(path, sizeof(path), "/proc/%ld/comm", pid);
    f = SDL_IOFromFile(path, "rb");
    if (!f) {
        return false;
    }
    got = SDL_ReadIO(f, comm, sizeof(comm) - 1);
    SDL_CloseIO(f);
    comm[got] = '\0';
    return !strncmp(comm, "steam", 5);
#else
    return true;
#endif
}

static bool Steam_LoggedIn(void) {
#ifdef _WIN32
    DWORD user = 0, bytes = sizeof(user);

    return RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam\\ActiveProcess", L"ActiveUser", RRF_RT_REG_DWORD, NULL, &user, &bytes) == ERROR_SUCCESS && user;
#else
    return true;
#endif
}

static void Steam_Poll(Uint64 now) {
    char root[1024];

    if (steamChecked && now - steamChecked < 2000) {
        return;
    }
    steamChecked = now ? now : 1;
    steamMissing = Steam_Root(root, sizeof(root)) && !Steam_Running();
#ifdef LAUNCHER_SHOT
    if (SDL_getenv("LAUNCHER_STEAMOFF")) {
        steamMissing = true;
    }
#endif
    steamSignedIn = !steamMissing && Steam_LoggedIn();
}

static bool QL_Try(const char* library) {
    char path[1200];

    SDL_snprintf(path, sizeof(path), "%s/steamapps/common/Quake Live/baseq3/pak00.pk3", library);
    if (!Pak_Valid(path)) {
        return false;
    }
    SDL_strlcpy(setup.pak, path, sizeof(setup.pak));
    SDL_snprintf(setup.ql, sizeof(setup.ql), "%s/steamapps/common/Quake Live", library);
    return true;
}

static bool QL_Find(void) {
    char root[1024], path[1200], library[1024];
    char* text;
    char* p;

#ifdef LAUNCHER_SHOT
    if (SDL_getenv("LAUNCHER_NOSTEAM")) {
        return false;
    }
    if (SDL_getenv("LAUNCHER_QL") && SDL_getenv("LAUNCHER_QL")[0]) {
        return QL_Try(SDL_getenv("LAUNCHER_QL"));
    }
#endif
    if (!Steam_Root(root, sizeof(root))) {
        return false;
    }
    if (QL_Try(root)) {
        return true;
    }
    SDL_snprintf(path, sizeof(path), "%s/steamapps/libraryfolders.vdf", root);
    text = SDL_LoadFile(path, NULL);
    if (!text) {
        return false;
    }
    for (p = text; (p = strstr(p, "\"path\"")) != NULL;) {
        int n = 0;

        p = strchr(p + 6, '"');
        if (!p) {
            break;
        }
        for (p++; *p && *p != '"' && n < (int)sizeof(library) - 1; p++) {
            if (p[0] == '\\' && p[1] == '\\') {
                p++;
            }
            library[n++] = *p;
        }
        library[n] = '\0';
        if (QL_Try(library)) {
            SDL_free(text);
            return true;
        }
    }
    SDL_free(text);
    return false;
}

static SDL_EnumerationResult SDLCALL User_Each(void* userdata, const char* dir, const char* name) {
    char path[1200];
    SDL_PathInfo info;
    const char* c;

    (void)userdata;
    for (c = name; *c; c++) {
        if (*c < '0' || *c > '9') {
            return SDL_ENUM_CONTINUE;
        }
    }
    SDL_snprintf(path, sizeof(path), "%s%s/baseq3/qzconfig.cfg", dir, name);
    if (SDL_GetPathInfo(path, &info) && (Sint64)info.modify_time > userWhen) {
        userWhen = (Sint64)info.modify_time;
        SDL_snprintf(setup.user, sizeof(setup.user), "%s%s/baseq3", dir, name);
    }
    return SDL_ENUM_CONTINUE;
}

static bool Dir_IsLink(const char* path);

static void Setup_Scan(void) {
    char test[1200];
    int kind;

    if (!setup.picked) {
        setup.found = QL_Find();
    }
    memset(setup.count, 0, sizeof(setup.count));
    memset(setup.bytes, 0, sizeof(setup.bytes));
    setup.user[0] = '\0';
    setup.canLink = false;
    if (!setup.found) {
        return;
    }
    SDL_snprintf(test, sizeof(test), "%s" PAK_GAME ".link", basePath);
    SDL_RemovePath(test);
    setup.canLink = File_Link(setup.pak, test);
    SDL_RemovePath(test);
    if (!setup.ql[0]) {
        return;
    }
    userWhen = 0;
    SDL_EnumerateDirectory(setup.ql, User_Each, NULL);
    SDL_snprintf(test, sizeof(test), "%s" BASE_DIR "/demos", basePath);
    setup.share = Dir_IsLink(test);
#ifdef LAUNCHER_SHOT
    if (SDL_getenv("LAUNCHER_COMPARTIR") && SDL_getenv("LAUNCHER_COMPARTIR")[0]) {
        setup.share = SDL_atoi(SDL_getenv("LAUNCHER_COMPARTIR")) != 0;
    }
#endif
    for (kind = 0; kind < KIND_COUNT; kind++) {
        Tree_Walk(kind, NULL, false);
    }
}

static bool Zip_Safe(const char* name) {
    const char* p;

    if (!name[0] || name[0] == '/') {
        return false;
    }
    for (p = name; *p; p++) {
        if (*p == '\\' || *p == ':' || (unsigned char)*p < 0x20) {
            return false;
        }
        if (p[0] == '.' && p[1] == '.' && (p == name || p[-1] == '/') && (p[2] == '/' || !p[2])) {
            return false;
        }
    }
    return true;
}

static bool Zip_Next(const unsigned char* dir, unsigned dirSize, const unsigned char** at, char* name, size_t size) {
    const unsigned char* p = *at;
    unsigned n;

    if (p + 46 > dir + dirSize || Rd32(p) != 0x02014b50) {
        return false;
    }
    n = Rd16(p + 28);
    if (p + 46 + n > dir + dirSize || n >= size) {
        return false;
    }
    memcpy(name, p + 46, n);
    name[n] = '\0';
    *at = p + 46 + n + Rd16(p + 30) + Rd16(p + 32);
    return true;
}

static void Zip_Folders(const char* root, const char* name) {
    char path[1400];
    const char* cut;

    for (cut = strchr(name, '/'); cut; cut = strchr(cut + 1, '/')) {
        SDL_snprintf(path, sizeof(path), "%s%.*s", root, (int)(cut - name), name);
        SDL_CreateDirectory(path);
    }
}

static bool Zip_Unpack(SDL_IOStream* io, const unsigned char* entry, const char* to) {
    unsigned method = Rd16(entry + 10), crc = Rd32(entry + 16), left = Rd32(entry + 20), size = Rd32(entry + 24), header = Rd32(entry + 42);
    unsigned char local[30];
    unsigned char* in = malloc(ZIP_BLOCK);
    unsigned char* out = malloc(ZIP_BLOCK);
    SDL_IOStream* file;
    z_stream zs;
    unsigned long sum = crc32(0L, Z_NULL, 0);
    unsigned done = 0;
    int result = Z_OK;
    bool packed = false;
    bool ok = in && out && (method == 0 || method == 8) && Pak_ReadAt(io, header, local, sizeof(local)) && Rd32(local) == 0x04034b50 &&
              SDL_SeekIO(io, (Sint64)header + 30 + Rd16(local + 26) + Rd16(local + 28), SDL_IO_SEEK_SET) >= 0;

    memset(&zs, 0, sizeof(zs));
    if (ok && method == 8) {
        packed = inflateInit2(&zs, -MAX_WBITS) == Z_OK;
        ok = packed;
    }
    file = ok ? SDL_IOFromFile(to, "wb") : NULL;
    ok = file != NULL;
    while (ok && result != Z_STREAM_END && (left > 0 || method == 8)) {
        size_t n = left < ZIP_BLOCK ? left : ZIP_BLOCK;

        if (!n || SDL_ReadIO(io, in, n) != n) {
            ok = false;
            break;
        }
        left -= (unsigned)n;
        if (method == 0) {
            ok = SDL_WriteIO(file, in, n) == n;
            sum = crc32(sum, in, (uInt)n);
            done += (unsigned)n;
            Job_Add(n);
        } else {
            zs.next_in = in;
            zs.avail_in = (uInt)n;
            do {
                size_t got;

                zs.next_out = out;
                zs.avail_out = ZIP_BLOCK;
                result = inflate(&zs, Z_NO_FLUSH);
                if (result != Z_OK && result != Z_STREAM_END && result != Z_BUF_ERROR) {
                    ok = false;
                    break;
                }
                got = ZIP_BLOCK - zs.avail_out;
                if (got) {
                    ok = SDL_WriteIO(file, out, got) == got;
                    sum = crc32(sum, out, (uInt)got);
                    done += (unsigned)got;
                    Job_Add(got);
                }
            } while (ok && result != Z_STREAM_END && zs.avail_out == 0);
        }
        ok = ok && !SDL_GetAtomicInt(&jobStop);
    }
    if (packed) {
        inflateEnd(&zs);
    }
    if (file && !SDL_CloseIO(file)) {
        ok = false;
    }
    free(in);
    free(out);
    ok = ok && done == size && (unsigned)sum == crc;
    if (!ok && file) {
        SDL_RemovePath(to);
    }
    return ok;
}

static bool File_Free(const char* path) {
    SDL_IOStream* io = SDL_IOFromFile(path, "r+b");

    if (!io) {
        return false;
    }
    SDL_CloseIO(io);
    return true;
}

static bool File_Wait(const char* path) {
    int i;

    for (i = 0; i < 50 && !SDL_GetAtomicInt(&jobStop); i++) {
        if (File_Free(path)) {
            return true;
        }
        SDL_Delay(100);
    }
    return false;
}

static void Zip_Mode(const unsigned char* entry, const char* path) {
#ifdef _WIN32
    (void)entry;
    (void)path;
#else
    unsigned mode = Rd32(entry + 38) >> 16 & 0777;

    if (entry[5] == 3 && mode) {
        chmod(path, (mode_t)mode);
    }
#endif
}

static void File_Exec(const char* path) {
#ifdef _WIN32
    (void)path;
#else
    chmod(path, 0755);
#endif
}

#ifdef __APPLE__
static bool Tree_Copy(const char* from, const char* to) {
    char a[1400], b[1400];
    char** names;
    char* cut;
    struct stat st;
    int count = 0, i;
    bool ok;

    names = SDL_GlobDirectory(from, NULL, 0, &count);
    ok = names != NULL && SDL_CreateDirectory(to);
    for (i = 0; ok && i < count; i++) {
        SDL_snprintf(a, sizeof(a), "%s/%s", from, names[i]);
        SDL_snprintf(b, sizeof(b), "%s/%s", to, names[i]);
        if (lstat(a, &st) != 0) {
            ok = false;
        } else if (S_ISDIR(st.st_mode)) {
            ok = SDL_CreateDirectory(b);
        } else if (S_ISREG(st.st_mode)) {
            cut = strrchr(b, '/');
            *cut = '\0';
            ok = SDL_CreateDirectory(b);
            *cut = '/';
            ok = ok && File_Copy(a, b) && chmod(b, st.st_mode & 0777) == 0;
        }
    }
    SDL_free(names);
    return ok;
}
#endif

static bool Self_Copy(const char* root, const char* exe) {
#ifdef __APPLE__
    char to[1200];

    if (selfApp[0]) {
        SDL_snprintf(to, sizeof(to), "%s" SELF_APP, root);
        return Tree_Copy(selfApp, to);
    }
#else
    (void)root;
#endif
    return File_Copy(selfPath, exe);
}

static bool Zip_Swap(const char* from, const char* to) {
    char old[1400];

    if (Path_Same(to, selfPath)) {
        SDL_snprintf(old, sizeof(old), "%s.old", to);
        SDL_RemovePath(old);
        if (!SDL_RenamePath(to, old)) {
            return false;
        }
    }
    return SDL_RenamePath(from, to);
}

static int Zip_Extract(const char* zip, const char* root, char* version, size_t versionSize) {
    char note[64], name[260], from[1400], to[1400];
    SDL_IOStream* io = SDL_IOFromFile(zip, "rb");
    unsigned char* dir = NULL;
    const unsigned char* p;
    const unsigned char* entry;
    unsigned count = 0, dirSize = 0, k;
    Sint64 total = 0;
    int fail = FAIL_NONE, pass;

    if (io) {
        dir = Zip_Dir(io, &count, &dirSize, note, sizeof(note));
    }
    if (!dir) {
        if (io) {
            SDL_CloseIO(io);
        }
        return FAIL_FILE;
    }
    for (pass = 0; pass < 5; pass++) {
        if (fail != FAIL_NONE && pass < 4) {
            pass = 3;
            continue;
        }
        if (pass == 4 && fail == FAIL_NONE) {
            break;
        }
        if (pass == 1) {
            jobBytes = 0;
            SDL_SetAtomicInt(&jobKb, 0);
            SDL_SetAtomicInt(&jobTotal, (int)(total >> 10));
        }
        p = dir;
        for (k = 0; k < count && (fail == FAIL_NONE || pass == 4); k++) {
            entry = p;
            if (!Zip_Next(dir, dirSize, &p, name, sizeof(name))) {
                fail = FAIL_FILE;
                break;
            }
            if (!name[0] || name[strlen(name) - 1] == '/') {
                continue;
            }
            SDL_snprintf(to, sizeof(to), "%s%s", root, name);
            SDL_snprintf(from, sizeof(from), "%s.new", to);
            switch (pass) {
                case 0:
                    if (!Zip_Safe(name)) {
                        fail = FAIL_FILE;
                    }
                    total += Rd32(entry + 24);
                    break;
                case 1:
                    Zip_Folders(root, name);
                    if (!Zip_Unpack(io, entry, from)) {
                        fail = FAIL_FILE;
                    }
                    Zip_Mode(entry, from);
                    break;
                case 2:
                    if (!Path_Same(to, selfPath) && Path_IsFile(to) && !File_Wait(to)) {
                        fail = FAIL_BUSY;
                    }
                    break;
                case 3:
                    if (!Zip_Swap(from, to)) {
                        fail = FAIL_FILE;
                    }
                    break;
                default:
                    SDL_RemovePath(from);
                    break;
            }
        }
    }
    free(dir);
    SDL_CloseIO(io);
    if (fail == FAIL_NONE && version && !strncmp(note, PACKAGE_NOTE, strlen(PACKAGE_NOTE))) {
        const char* v = note + strlen(PACKAGE_NOTE);
        size_t n = 0;

        while (n < versionSize - 1 && ((v[n] >= '0' && v[n] <= '9') || (v[n] >= 'a' && v[n] <= 'z') || v[n] == '.' || v[n] == '-')) {
            n++;
        }
        if (n) {
            memcpy(version, v, n);
            version[n] = '\0';
        }
    }
    return fail;
}

static SDL_EnumerationResult SDLCALL Tree_Drop(void* userdata, const char* dir, const char* name);
static bool Dir_IsLink(const char* path);
static bool Dir_Unlink(const char* path);

static void Tree_Remove(const char* path) {
    char bare[1400];
    size_t n;

    SDL_strlcpy(bare, path, sizeof(bare));
    n = SDL_strlen(bare);
    while (n > 1 && (bare[n - 1] == '/' || bare[n - 1] == '\\')) {
        bare[--n] = '\0';
    }
    if (Dir_IsLink(bare)) {
        if (!Dir_Unlink(bare)) {
            SDL_RemovePath(bare);
        }
        return;
    }
    SDL_EnumerateDirectory(path, Tree_Drop, NULL);
    SDL_RemovePath(path);
}

static SDL_EnumerationResult SDLCALL Tree_Drop(void* userdata, const char* dir, const char* name) {
    char path[1400];
    SDL_PathInfo info;

    (void)userdata;
    SDL_snprintf(path, sizeof(path), "%s%s", dir, name);
    if (Dir_IsLink(path)) {
        if (!Dir_Unlink(path)) {
            SDL_RemovePath(path);
        }
    } else if (SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY) {
        Tree_Remove(path);
    } else {
        SDL_RemovePath(path);
    }
    return SDL_ENUM_CONTINUE;
}

#ifndef __APPLE__
static void Legacy_Drop(const char* path) {
    int i;

    for (i = 0; i < 20 && Path_IsFile(path) && !SDL_RemovePath(path); i++) {
        SDL_Delay(100);
    }
}
#endif

static void Legacy_Tidy(const char* root) {
#ifdef __APPLE__
    static const char* const apps[][2] = {
        {SELF_APP, SELF_APP_LEGACY},
        {BIN_DIR "quakezero.app", BIN_DIR "ioquakelive.app"},
    };
#else
    static const char* const files[][2] = {
        {SELF_NAME, SELF_LEGACY},
        {BIN_DIR GAME_NAME, BIN_DIR GAME_LEGACY},
        {BIN_DIR VULKAN_NAME, BIN_DIR VULKAN_LEGACY},
    };
#endif
    static const char* const gone[] = {
        SELF_LEGACY ".old", "ioquakelive-download.part", "ioquakelive-abrir.txt", "ioquakelive-join.txt", BIN_DIR "ioquakelive-launcher-OFL.txt",
    };
    char from[1200], to[1200];
    size_t i;

#ifdef __APPLE__
    for (i = 0; i < SDL_arraysize(apps); i++) {
        SDL_PathInfo info;

        SDL_snprintf(from, sizeof(from), "%s%s", root, apps[i][1]);
        SDL_snprintf(to, sizeof(to), "%s%s", root, apps[i][0]);
        if (SDL_GetPathInfo(to, &info) && SDL_strncmp(selfPath, from, SDL_strlen(from))) {
            Tree_Remove(from);
        }
    }
#else
    for (i = 0; i < SDL_arraysize(files); i++) {
        SDL_snprintf(from, sizeof(from), "%s%s", root, files[i][1]);
        SDL_snprintf(to, sizeof(to), "%s%s", root, files[i][0]);
        if (Path_IsFile(from) && Path_IsFile(to) && !Path_Same(from, selfPath)) {
            Legacy_Drop(from);
        }
    }
#endif
    for (i = 0; i < SDL_arraysize(gone); i++) {
        SDL_snprintf(from, sizeof(from), "%s%s", root, gone[i]);
        SDL_RemovePath(from);
    }
}

static bool File_Same(const char* a, const char* b) {
    SDL_PathInfo x, y;
    void* p;
    void* q;
    size_t n = 0, m = 0;
    bool same;

    if (!SDL_GetPathInfo(a, &x) || !SDL_GetPathInfo(b, &y) || x.size != y.size) {
        return false;
    }
    if (x.size > PAK_MAX_FILE) {
        return true;
    }
    p = SDL_LoadFile(a, &n);
    q = SDL_LoadFile(b, &m);
    same = p && q && n == m && !SDL_memcmp(p, q, n);
    SDL_free(p);
    SDL_free(q);
    return same;
}

typedef struct {
    const char* to;
    bool top, link;
} base_t;

static SDL_EnumerationResult SDLCALL Base_Each(void* userdata, const char* dir, const char* name) {
    const base_t* base = userdata;
    char from[1400], to[1400], keep[1430];
    SDL_PathInfo info, there;
    const char* ext = SDL_strrchr(name, '.');
    bool ours = base->top && (!SDL_strcasecmp(name, "iobin.pk3") || !SDL_strcasecmp(name, "pak01.pk3"));
    bool taken;
    int i;

    SDL_snprintf(from, sizeof(from), "%s%s", dir, name);
    SDL_snprintf(to, sizeof(to), "%s/%s", base->to, name);
    if (!SDL_GetPathInfo(from, &info)) {
        return SDL_ENUM_CONTINUE;
    }
    taken = SDL_GetPathInfo(to, &there);
    if (base->top && !SDL_strcasecmp(name, "qzbin.pk3")) {
        if (!base->link) {
            SDL_RemovePath(from);
        }
        return SDL_ENUM_CONTINUE;
    }
    if (info.type == SDL_PATHTYPE_DIRECTORY) {
        if (!taken) {
            SDL_RenamePath(from, to);
        } else if (there.type == SDL_PATHTYPE_DIRECTORY) {
            base_t inner = {to, false, base->link};

            SDL_EnumerateDirectory(from, Base_Each, &inner);
            SDL_RemovePath(from);
        }
        return SDL_ENUM_CONTINUE;
    }
    if (ours && (taken || !SDL_strcasecmp(name, "iobin.pk3"))) {
        SDL_RemovePath(from);
    } else if (base->link && ext && !SDL_strcasecmp(ext, ".pk3")) {
        if (!taken) {
            File_Link(from, to);
        }
    } else if (!taken) {
        SDL_RenamePath(from, to);
    } else if (File_Same(from, to)) {
        SDL_RemovePath(from);
    } else {
        SDL_snprintf(keep, sizeof(keep), "%s." BASE_LEGACY, to);
        for (i = 2; i < 100 && SDL_GetPathInfo(keep, &there); i++) {
            SDL_snprintf(keep, sizeof(keep), "%s." BASE_LEGACY ".%d", to, i);
        }
        SDL_RenamePath(from, keep);
    }
    return SDL_ENUM_CONTINUE;
}

static void Base_Move(const char* root) {
    char from[1200], to[1200], path[1200];
    SDL_PathInfo info;
    base_t base = {to, true, false};
    int i;

    SDL_snprintf(from, sizeof(from), "%s" BASE_LEGACY, root);
    SDL_snprintf(to, sizeof(to), "%s" BASE_DIR, root);
    if (!SDL_GetPathInfo(from, &info) || info.type != SDL_PATHTYPE_DIRECTORY || !Code_Has(root)) {
        return;
    }
    SDL_snprintf(path, sizeof(path), "%squakelive_steam.exe", root);
    base.link = Path_IsFile(path);
    if (!base.link) {
        SDL_snprintf(path, sizeof(path), "%s/qzbin.pk3", from);
        SDL_RemovePath(path);
    }
    if (!base.link && !SDL_GetPathInfo(to, &info) && SDL_RenamePath(from, to)) {
        return;
    }
    SDL_CreateDirectory(to);
    for (i = 0; i < 25; i++) {
        SDL_EnumerateDirectory(from, Base_Each, &base);
        SDL_snprintf(path, sizeof(path), "%s/pak00.pk3", from);
        if (base.link || SDL_RemovePath(from) || !Path_IsFile(path)) {
            return;
        }
        SDL_Delay(200);
    }
}

static void Layout_Tidy(const char* root) {
    static const char* const old[] = {
#ifdef __APPLE__
        "ioquakelive.app",
        "quakezero.app",
#else
        GAME_NAME,
        VULKAN_NAME,
        GAME_LEGACY,
        VULKAN_LEGACY,
        "opengl1" GAME_ARCH LIB_EXT,
        "opengl2" GAME_ARCH LIB_EXT,
        "vulkan" GAME_ARCH LIB_EXT,
#ifdef _WIN32
        "SDL3.dll",
#else
        "libSDL3.so.0",
#endif
#endif
        "ioquakelive-launcher-OFL.txt",
    };
    char path[1200];
    size_t i;

    Legacy_Tidy(root);
    SDL_snprintf(path, sizeof(path), "%s" BIN_DIR GAME_NAME, root);
    if (!Path_IsFile(path)) {
        return;
    }
    for (i = 0; i < SDL_arraysize(old); i++) {
        SDL_snprintf(path, sizeof(path), "%s%s", root, old[i]);
        Tree_Remove(path);
    }
}

static void Zip_Note(const char* zip, char* out, size_t size) {
    char note[64];
    unsigned count = 0, dirSize = 0;
    SDL_IOStream* io = SDL_IOFromFile(zip, "rb");
    unsigned char* dir = io ? Zip_Dir(io, &count, &dirSize, note, sizeof(note)) : NULL;
    const char* v = note + strlen(PACKAGE_NOTE);
    size_t n = 0;

    out[0] = '\0';
    if (dir && !strncmp(note, PACKAGE_NOTE, strlen(PACKAGE_NOTE))) {
        while (n < size - 1 && ((v[n] >= '0' && v[n] <= '9') || (v[n] >= 'a' && v[n] <= 'z') || v[n] == '.' || v[n] == '-')) {
            out[n] = v[n];
            n++;
        }
        out[n] = '\0';
    }
    free(dir);
    if (io) {
        SDL_CloseIO(io);
    }
}

static bool Zip_HasBin(const char* zip) {
    char note[64], name[260];
    unsigned count = 0, dirSize = 0, k;
    const unsigned char* p;
    bool found = false;
    SDL_IOStream* io = SDL_IOFromFile(zip, "rb");
    unsigned char* dir = io ? Zip_Dir(io, &count, &dirSize, note, sizeof(note)) : NULL;

    for (p = dir, k = 0; dir && !found && k < count && Zip_Next(dir, dirSize, &p, name, sizeof(name)); k++) {
        found = !strncmp(name, BIN_DIR, strlen(BIN_DIR));
    }
    free(dir);
    if (io) {
        SDL_CloseIO(io);
    }
    return found;
}

static bool Local_Fresh(void) {
    return install.local && (SDL_GetAtomicInt(&checkState) != CHECK_DONE || (install.have[0] && Version_Compare(install.have, latestVersion) >= 0));
}

static void Install_Refresh(void) {
    char path[1200];

    SDL_snprintf(path, sizeof(path), "%s/", install.dir);
    install.adopt = Game_Has(path, GAME_NAME) && Code_Has(path);
    install.fail = FAIL_NONE;
}

static int Install_Work(bool update) {
    char root[1100], path[1200], exe[1200], hash[65], found[32];
    const char* source = install.zip;
    pack_t* pack = update ? &packLatest : &packJob;
    bool fetched = false, listed = false, hasBin, local = !update && install.local;
    int fail;
#ifdef LAUNCHER_SHOT
    const char* option = SDL_getenv("LAUNCHER_ZIP");

    if (update && option && option[0]) {
        source = option;
        local = true;
    }
#endif

    SDL_strlcpy(jobVersion, PRODUCT_VERSION, sizeof(jobVersion));
    if (update) {
        SDL_strlcpy(root, basePath, sizeof(root));
    } else {
        SDL_snprintf(root, sizeof(root), "%s/", install.dir);
        SDL_snprintf(path, sizeof(path), "%sbaseqz", root);
        SDL_snprintf(exe, sizeof(exe), "%s" PART_NAME, root);
        if (!SDL_CreateDirectory(path) || !SDL_SaveFile(exe, "", 0)) {
            return FAIL_FOLDER;
        }
        SDL_RemovePath(exe);
    }
    if (!update && install.adopt && !Game_Version(root, jobVersion, sizeof(jobVersion))) {
        SDL_strlcpy(jobVersion, "0", sizeof(jobVersion));
    }
    if (update || !install.adopt) {
        if (local && !update) {
            char have[32];

            Zip_Note(source, have, sizeof(have));
            SDL_strlcpy(jobVersion, have[0] ? have : "0", sizeof(jobVersion));
            if (Release_Fetch(jobText, sizeof(jobText)) && Package_Find(jobText, pack) && (!have[0] || Version_Compare(pack->version, have) > 0)) {
                local = false;
                listed = true;
                SDL_SetAtomicInt(&jobPhase, PHASE_DOWNLOAD);
            }
        }
        if (!local) {
            if (!update && !listed && (!Release_Fetch(jobText, sizeof(jobText)) || !Package_Find(jobText, pack)) &&
                !Package_Mirror(PRODUCT_VERSION, pack)) {
                return FAIL_NET;
            }
            if (jobKind == JOB_REPAIR) {
                SDL_snprintf(path, sizeof(path), TAG_API "%s", installedVersion);
                if ((Http_Get(path, jobText, sizeof(jobText)) && Package_Find(jobText, &packJob)) || Package_Mirror(installedVersion, &packJob)) {
                    pack = &packJob;
                } else if (!pack->url[0]) {
                    return FAIL_NET;
                }
            }
            SDL_snprintf(path, sizeof(path), "%s" PART_NAME, root);
            SDL_SetAtomicInt(&jobTotal, (int)(pack->size >> 10));
            hash[0] = '\0';
            if (!Http_File(pack->url, path, hash) || SDL_strcasecmp(hash, pack->hash)) {
                SDL_RemovePath(path);
                return FAIL_NET;
            }
            SDL_strlcpy(jobVersion, pack->version, sizeof(jobVersion));
            source = path;
            fetched = true;
        }
        SDL_SetAtomicInt(&jobPhase, PHASE_INSTALL);
        hasBin = Zip_HasBin(source);
        fail = Zip_Extract(source, root, fetched ? NULL : jobVersion, sizeof(jobVersion));
        if (fetched) {
            SDL_RemovePath(path);
        }
        if (fail != FAIL_NONE) {
            return fail;
        }
        SDL_snprintf(path, sizeof(path), "%s" BIN_DIR GAME_NAME, root);
        if (!hasBin && Path_IsFile(path)) {
            SDL_snprintf(path, sizeof(path), "%s" BIN_DIR, root);
            Tree_Remove(path);
        }
        if (hasBin) {
            Layout_Tidy(root);
        }
        Base_Move(root);
        if (SDL_strcmp(jobVersion, "0") && Game_Version(root, found, sizeof(found)) && Version_Compare(found, jobVersion)) {
            return FAIL_FILE;
        }
    }
    if (!update) {
        SDL_snprintf(exe, sizeof(exe), "%s" SELF_NAME, root);
        if ((install.adopt || !Path_IsFile(exe) || Version_Compare(PRODUCT_VERSION, jobVersion) > 0) && !Path_Same(exe, selfPath) && !Self_Copy(root, exe)) {
            return FAIL_FILE;
        }
        File_Exec(exe);
    }
    return FAIL_NONE;
}

static bool Bin_Place(void) {
    char from[1200], to[1200];
    const char* cut = SDL_strrchr(setup.pak, '/');
    const char* back = SDL_strrchr(setup.pak, '\\');
    SDL_PathInfo info;
    size_t dir;

    if (back && (!cut || back > cut)) {
        cut = back;
    }
    if (!cut) {
        return true;
    }
    dir = (size_t)(cut - setup.pak) + 1;
    if (dir + 8 >= sizeof(from)) {
        return true;
    }
    SDL_memcpy(from, setup.pak, dir);
    SDL_strlcpy(from + dir, "bin.pk3", sizeof(from) - dir);
    if (!SDL_GetPathInfo(from, &info) || info.type != SDL_PATHTYPE_FILE) {
        return true;
    }
    SDL_snprintf(to, sizeof(to), "%s" BASE_DIR "/bin.pk3", basePath);
    return File_Place(from, to, info.size, setup.canLink);
}

#ifdef _WIN32
typedef struct {
    DWORD tag;
    WORD size;
    WORD reserved;
    WORD subOffset;
    WORD subLength;
    WORD printOffset;
    WORD printLength;
    WCHAR path[2048];
} junction_t;
#endif

typedef struct {
    const char* to;
    bool ok;
} merge_t;

static bool Dir_IsLink(const char* path) {
#ifdef _WIN32
    wchar_t wide[1024];
    WIN32_FIND_DATAW data;
    HANDLE h;

    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, wide, 1024)) {
        return false;
    }
    h = FindFirstFileW(wide, &data);
    if (h == INVALID_HANDLE_VALUE) {
        return false;
    }
    FindClose(h);
    return (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
           (data.dwReserved0 == IO_REPARSE_TAG_MOUNT_POINT || data.dwReserved0 == IO_REPARSE_TAG_SYMLINK);
#else
    struct stat st;

    return lstat(path, &st) == 0 && S_ISLNK(st.st_mode);
#endif
}

static bool Dir_Unlink(const char* path) {
#ifdef _WIN32
    wchar_t wide[1024];

    return MultiByteToWideChar(CP_UTF8, 0, path, -1, wide, 1024) && RemoveDirectoryW(wide);
#else
    return unlink(path) == 0;
#endif
}

static bool Dir_Same(const char* a, const char* b) {
#ifdef _WIN32
    wchar_t wa[1024], wb[1024];
    BY_HANDLE_FILE_INFORMATION x, y;
    HANDLE ha, hb;
    bool same = false;

    if (!MultiByteToWideChar(CP_UTF8, 0, a, -1, wa, 1024) || !MultiByteToWideChar(CP_UTF8, 0, b, -1, wb, 1024)) {
        return false;
    }
    ha = CreateFileW(wa, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    hb = CreateFileW(wb, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (ha != INVALID_HANDLE_VALUE && hb != INVALID_HANDLE_VALUE && GetFileInformationByHandle(ha, &x) && GetFileInformationByHandle(hb, &y)) {
        same = x.dwVolumeSerialNumber == y.dwVolumeSerialNumber && x.nFileIndexHigh == y.nFileIndexHigh && x.nFileIndexLow == y.nFileIndexLow;
    }
    if (ha != INVALID_HANDLE_VALUE) {
        CloseHandle(ha);
    }
    if (hb != INVALID_HANDLE_VALUE) {
        CloseHandle(hb);
    }
    return same;
#else
    struct stat x, y;

    return stat(a, &x) == 0 && stat(b, &y) == 0 && x.st_dev == y.st_dev && x.st_ino == y.st_ino;
#endif
}

static bool Dir_MakeLink(const char* target, const char* link) {
#ifdef _WIN32
    wchar_t wide[1024], full[1024], at[1024];
    junction_t j;
    DWORD n, bytes;
    HANDLE h;
    bool ok;

    if (!MultiByteToWideChar(CP_UTF8, 0, target, -1, wide, 1024) || !MultiByteToWideChar(CP_UTF8, 0, link, -1, at, 1024)) {
        return false;
    }
    n = GetFullPathNameW(wide, 1024, full, NULL);
    if (!n || n >= 1000 || !CreateDirectoryW(at, NULL)) {
        return false;
    }
    SDL_zero(j);
    j.tag = IO_REPARSE_TAG_MOUNT_POINT;
    j.subLength = (WORD)((n + 4) * sizeof(WCHAR));
    j.printOffset = (WORD)(j.subLength + sizeof(WCHAR));
    j.printLength = (WORD)(n * sizeof(WCHAR));
    SDL_memcpy(j.path, L"\\??\\", 4 * sizeof(WCHAR));
    SDL_memcpy(j.path + 4, full, n * sizeof(WCHAR));
    SDL_memcpy(j.path + n + 5, full, n * sizeof(WCHAR));
    j.size = (WORD)(4 * sizeof(WORD) + j.subLength + j.printLength + 2 * sizeof(WCHAR));
    h = CreateFileW(at, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, NULL);
    ok = h != INVALID_HANDLE_VALUE && DeviceIoControl(h, FSCTL_SET_REPARSE_POINT, &j, (DWORD)j.size + 8, NULL, 0, &bytes, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        CloseHandle(h);
    }
    if (!ok) {
        RemoveDirectoryW(at);
    }
    return ok;
#else
    return symlink(target, link) == 0;
#endif
}

static bool File_Move(const char* from, const char* to) {
    SDL_PathInfo a, b;

    if (SDL_RenamePath(from, to)) {
        return true;
    }
    return SDL_GetPathInfo(from, &a) && File_Copy(from, to) && SDL_GetPathInfo(to, &b) && a.size == b.size && SDL_RemovePath(from);
}

static SDL_EnumerationResult SDLCALL Dir_MergeEach(void* userdata, const char* dir, const char* name) {
    merge_t* merge = userdata;
    char from[1200], to[1200];
    SDL_PathInfo info;
    const char* ext = SDL_strrchr(name, '.');
    int stem = ext ? (int)(ext - name) : (int)SDL_strlen(name), i;

    SDL_snprintf(from, sizeof(from), "%s%s", dir, name);
    SDL_snprintf(to, sizeof(to), "%s/%s", merge->to, name);
    if (!SDL_GetPathInfo(from, &info)) {
        merge->ok = false;
        return SDL_ENUM_CONTINUE;
    }
    if (info.type == SDL_PATHTYPE_DIRECTORY) {
        merge_t inner;

        if (Dir_IsLink(from)) {
            merge->ok = false;
            return SDL_ENUM_CONTINUE;
        }
        inner.to = to;
        inner.ok = true;
        SDL_CreateDirectory(to);
        SDL_EnumerateDirectory(from, Dir_MergeEach, &inner);
        merge->ok = inner.ok && SDL_RemovePath(from) && merge->ok;
        return SDL_ENUM_CONTINUE;
    }
    if (SDL_GetPathInfo(to, NULL)) {
        if (File_Same(from, to)) {
            merge->ok = SDL_RemovePath(from) && merge->ok;
            return SDL_ENUM_CONTINUE;
        }
        for (i = 2; i < 100; i++) {
            SDL_snprintf(to, sizeof(to), "%s/%.*s (%d)%s", merge->to, stem, name, i, ext ? ext : "");
            if (!SDL_GetPathInfo(to, NULL)) {
                break;
            }
        }
        if (i == 100) {
            merge->ok = false;
            return SDL_ENUM_CONTINUE;
        }
    }
    merge->ok = File_Move(from, to) && merge->ok;
    return SDL_ENUM_CONTINUE;
}

static bool Dir_Share(const char* name) {
    char from[1200], to[1200];
    SDL_PathInfo info;
    merge_t merge;

    SDL_snprintf(from, sizeof(from), "%s/%s", setup.user, name);
    SDL_snprintf(to, sizeof(to), "%s" BASE_DIR "/%s", basePath, name);
    SDL_CreateDirectory(from);
    if (!SDL_GetPathInfo(from, &info) || info.type != SDL_PATHTYPE_DIRECTORY) {
        return false;
    }
    if (Dir_IsLink(to)) {
        if (Dir_Same(from, to)) {
            return true;
        }
        if (!Dir_Unlink(to)) {
            return false;
        }
    } else if (SDL_GetPathInfo(to, &info)) {
        if (info.type != SDL_PATHTYPE_DIRECTORY) {
            return false;
        }
        merge.to = from;
        merge.ok = true;
        SDL_EnumerateDirectory(to, Dir_MergeEach, &merge);
        if (!merge.ok || !SDL_RemovePath(to)) {
            return false;
        }
    }
    return Dir_MakeLink(from, to);
}

static bool Dir_Unshare(const char* name) {
    char to[1200];

    SDL_snprintf(to, sizeof(to), "%s" BASE_DIR "/%s", basePath, name);
    return !Dir_IsLink(to) || (Dir_Unlink(to) && SDL_CreateDirectory(to));
}

static int SDLCALL Job_Thread(void* unused) {
    char to[1200];
    bool ok = true;
    int fail;

    (void)unused;
    SDL_snprintf(to, sizeof(to), "%sbaseqz", basePath);
    switch (jobKind) {
        case JOB_INSTALL:
        case JOB_UPDATE:
        case JOB_REPAIR:
            fail = Install_Work(jobKind != JOB_INSTALL);
            SDL_SetAtomicInt(&jobFail, fail);
            ok = fail == FAIL_NONE;
            break;
        case JOB_SCAN:
            Setup_Scan();
            break;
        case JOB_FILES:
            SDL_CreateDirectory(to);
            SDL_snprintf(to, sizeof(to), "%s" PAK_GAME, basePath);
            if (!Pak_Valid(to)) {
                SDL_RemovePath(to);
            }
            ok = File_Place(setup.pak, to, PAK_GAME_SIZE, setup.canLink) && Pak_Valid(to) && Bin_Place();
            break;
        case JOB_SETTINGS:
            if (setup.want[KIND_CONFIG]) {
                ok = Tree_Walk(KIND_CONFIG, to, false);
            }
            if (setup.want[KIND_HUD]) {
                ok = Tree_Walk(KIND_HUD, to, false) && ok;
            }
            break;
        default:
            if (setup.share) {
                ok = Dir_Share("demos");
                ok = Dir_Share("screenshots") && ok;
            } else {
                ok = Dir_Unshare("demos") && Dir_Unshare("screenshots");
                ok = Tree_Walk(KIND_DEMOS, to, setup.canLink) && ok;
            }
            break;
    }
    SDL_SetAtomicInt(&jobRun, ok && !SDL_GetAtomicInt(&jobStop) ? RUN_OK : RUN_FAIL);
    Wake();
    return 0;
}

static void Job_Start(int kind, Sint64 bytes) {
    if (SDL_GetAtomicInt(&jobRun) == RUN_BUSY) {
        return;
    }
    if (jobThread) {
        SDL_WaitThread(jobThread, NULL);
    }
    jobKind = kind;
    jobBytes = 0;
    SDL_SetAtomicInt(&jobTotal, (int)(bytes >> 10));
    SDL_SetAtomicInt(&jobKb, 0);
    SDL_SetAtomicInt(&jobFail, FAIL_NONE);
    SDL_SetAtomicInt(&jobPhase, kind == JOB_INSTALL && (Local_Fresh() || install.adopt) ? PHASE_INSTALL : PHASE_DOWNLOAD);
    SDL_SetAtomicInt(&jobRun, RUN_BUSY);
    jobThread = SDL_CreateThread(Job_Thread, "job", NULL);
    if (!jobThread) {
        SDL_SetAtomicInt(&jobRun, RUN_FAIL);
    }
}

static const char* Desktop_Folder(void) {
#ifdef LAUNCHER_SHOT
    const char* option = SDL_getenv("LAUNCHER_DESKTOP");

    if (option && option[0]) {
        return option;
    }
#endif
    return SDL_GetUserFolder(SDL_FOLDER_DESKTOP);
}

static void Link_Refresh(const char* path, bool autostart) {
#ifdef _WIN32
    if (autostart) {
        Autostart_Make(path);
    } else {
        Link_Save(selfPath, basePath, path, NULL, 0);
    }
#elif defined(__APPLE__)
    (void)autostart;
    unlink(path);
    symlink(selfApp, path);
#else
    if (autostart) {
        Autostart_Make(path);
    } else if (Desktop_Plain(selfPath) && Desktop_Plain(basePath)) {
        const char* home = SDL_GetUserFolder(SDL_FOLDER_HOME);
        char icon[1200];

        SDL_snprintf(icon, sizeof(icon), "%s.local/share/icons/quakezero.png", home ? home : "");
        if (!Path_IsFile(icon)) {
            SDL_SaveFile(icon, launcherLogo, launcherLogoSize);
        }
        Desktop_Write(path, selfPath, "", basePath, icon);
    }
#endif
}

static bool Link_Exists(const char* path) {
#ifdef _WIN32
    return SDL_GetPathInfo(path, NULL);
#else
    struct stat st;

    return lstat(path, &st) == 0;
#endif
}

static void Link_Rename(const char* path, bool autostart, bool force) {
    static const char* const old[] = {OLD_LINK_NAMES};
    char from[1200];
    size_t keep = SDL_strlen(path) - SDL_strlen(LINK_NAME), i;
    bool found = Link_Exists(path);

    for (i = 0; i < SDL_arraysize(old); i++) {
        if (keep + SDL_strlen(old[i]) + 1 > sizeof(from)) {
            continue;
        }
        SDL_memcpy(from, path, keep);
        SDL_strlcpy(from + keep, old[i], sizeof(from) - keep);
        if (!Link_Exists(from)) {
            continue;
        }
        if (found) {
            SDL_RemovePath(from);
        } else {
            found = SDL_RenamePath(from, path);
        }
        force = true;
    }
    if (found && force) {
        Link_Refresh(path, autostart);
    }
}

static void Links_Rename(bool force) {
    const char* desktop = Desktop_Folder();
    char path[1200];

#ifdef _WIN32
    if (Programs_Folder(path, sizeof(path))) {
        SDL_strlcat(path, "\\" LINK_NAME, sizeof(path));
        Link_Rename(path, false, force);
    }
#elif !defined(__APPLE__)
    if (SDL_GetUserFolder(SDL_FOLDER_HOME)) {
        SDL_snprintf(path, sizeof(path), "%s.local/share/applications/" LINK_NAME, SDL_GetUserFolder(SDL_FOLDER_HOME));
        Link_Rename(path, false, force);
    }
#endif
    if (desktop) {
        SDL_snprintf(path, sizeof(path), "%s" LINK_NAME, desktop);
        Link_Rename(path, false, force);
    }
#ifndef __APPLE__
    if (Autostart_Path(path, sizeof(path))) {
        Link_Rename(path, true, force);
    }
#endif
#ifdef _WIN32
    {
        wchar_t have[64];

        if (Reg_Read(DEMO_EXT, NULL, have, 64) && (!wcscmp(have, DEMO_LEGACY) || (force && !wcscmp(have, DEMO_PROGID) && !Demos_On()))) {
            Demos_Set(true);
        }
        RegDeleteKeyValueW(HKEY_CURRENT_USER, DEMO_EXT L"\\OpenWithProgids", DEMO_LEGACY);
        RegDeleteTreeW(HKEY_CURRENT_USER, CLASSES DEMO_LEGACY);
    }
#elif defined(__APPLE__)
    if (SDL_GetUserFolder(SDL_FOLDER_HOME)) {
        SDL_snprintf(path, sizeof(path), "%sLibrary/LaunchAgents/com.ioquakelive.launcher.plist", SDL_GetUserFolder(SDL_FOLDER_HOME));
        force = Link_Exists(path) && SDL_RemovePath(path);
        if ((force || Autostart_On()) && Autostart_Path(path, sizeof(path))) {
            Autostart_Make(path);
        }
    }
#else
    if (force && SDL_GetUserFolder(SDL_FOLDER_HOME)) {
        SDL_snprintf(path, sizeof(path), "%s.local/share/icons/ioquakelive.png", SDL_GetUserFolder(SDL_FOLDER_HOME));
        SDL_RemovePath(path);
    }
#endif
}

static void Setup_Enter(int step) {
    if (step != STEP_NONE && setup.step != STEP_NONE && step != setup.step) {
        stepDir = step > setup.step ? 1 : -1;
        stepFrom = setup.step;
        stepHeat = 0.0f;
        stepStart = SDL_GetTicksNS();
    }
    if (step == STEP_PREFS) {
        prefShortcut = true;
        prefDemos = false;
        prefStartup = Autostart_On();
        prefBeta = betaChannel;
    }
    setup.step = step;
    setup.failed = false;
    setup.wrongFile = false;
    setupSaved = step;
    Settings_Save();
    if (step == STEP_NONE) {
        notesHeat = 0.0f;
    }
}

static void Setup_Next(void) {
    Setup_Enter(setup.step >= STEP_PREFS ? STEP_NONE : setup.step + 1);
}

static void Setup_Back(void) {
    if (install.active || setup.step <= STEP_FILES || SDL_GetAtomicInt(&jobRun) == RUN_BUSY) {
        return;
    }
    Setup_Enter(setup.step - 1);
}

static float Job_Done(void) {
    int total = SDL_GetAtomicInt(&jobTotal);
    float done = (float)SDL_GetAtomicInt(&jobKb) / (float)(total > 0 ? total : 1);

    return done < 0.0f ? 0.0f : done > 1.0f ? 1.0f : done;
}

static bool Install_Finish(void) {
    char root[1100], path[1200];
    const char* args[36];
    SDL_Process* process;
    int i, n = 1;

    if (jobKind == JOB_UPDATE || jobKind == JOB_REPAIR) {
        SDL_strlcpy(root, basePath, sizeof(root));
    } else {
        SDL_snprintf(root, sizeof(root), "%s/", install.dir);
    }
    SDL_snprintf(path, sizeof(path), "%s" SETTINGS_FILE, root);
    if (!Path_IsFile(path)) {
        SDL_snprintf(path, sizeof(path), "%s" SETTINGS_OLD, root);
    }
    if (jobKind != JOB_INSTALL || !Path_IsFile(path)) {
        SDL_strlcpy(installedVersion, jobVersion, sizeof(installedVersion));
        SDL_strlcpy(installedShown, SDL_strcmp(jobVersion, latestVersion) ? "" : latestShown, sizeof(installedShown));
        Settings_Write(root);
    }
    SDL_snprintf(path, sizeof(path), "%s" SELF_NAME, root);
    install.done = true;
#ifdef LAUNCHER_SHOT
    SDL_Log("install: ok, version %s, launcher %d", installedVersion, (int)Path_IsFile(path));
    (void)args;
    (void)process;
    (void)i;
    (void)n;
    return false;
#else
    args[0] = Path_IsFile(path) ? path : selfPath;
    args[n++] = "--wait";
    if (startMinimized) {
        args[n++] = "--startup";
    }
    if (rendererHint >= 0) {
        args[n++] = "--renderer";
        args[n++] = rendererHint == 1 ? "vulkan" : "opengl";
    }
    for (i = 0; i < gameArgCount && i < 31; i++) {
        args[n++] = gameArgs[i];
    }
    args[n] = NULL;
    process = SDL_CreateProcess(args, false);
    if (!process) {
        install.fail = FAIL_FILE;
        return false;
    }
    SDL_DestroyProcess(process);
    return true;
#endif
}

static bool Job_Poll(void) {
    int run = SDL_GetAtomicInt(&jobRun);

    if (run != RUN_OK && run != RUN_FAIL) {
        return false;
    }
    SDL_SetAtomicInt(&jobRun, RUN_IDLE);
    if (jobKind == JOB_SCAN) {
        return false;
    }
    if (jobKind == JOB_INSTALL || jobKind == JOB_UPDATE || jobKind == JOB_REPAIR) {
        if (run == RUN_OK) {
            return Install_Finish();
        }
        install.fail = SDL_GetAtomicInt(&jobFail);
        if (install.fail == FAIL_NONE) {
            install.fail = FAIL_FILE;
        }
#ifdef LAUNCHER_SHOT
        SDL_Log("install: fail %d", install.fail);
#endif
        return false;
    }
    if (run == RUN_OK) {
        Setup_Next();
    } else {
        setup.failed = true;
    }
    return false;
}

static void Taskbar_Update(void) {
    static int shown = -1;
    static float last = -1.0f;
    int busy = SDL_GetAtomicInt(&jobRun) == RUN_BUSY && jobKind != JOB_SCAN;
    float done;

    if (busy != shown) {
        if (!busy && shown == 1 && !(SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS)) {
            SDL_FlashWindow(window, SDL_FLASH_UNTIL_FOCUSED);
        }
        SDL_SetWindowProgressState(window, busy ? SDL_PROGRESS_STATE_NORMAL : SDL_PROGRESS_STATE_NONE);
        shown = busy;
        last = -1.0f;
    }
    if (busy) {
        done = Job_Done();
        if (SDL_fabsf(done - last) >= 0.005f) {
            SDL_SetWindowProgressValue(window, done);
            last = done;
        }
    }
}

static void Install_Start(void) {
    if (SDL_GetAtomicInt(&jobRun) == RUN_BUSY || install.done) {
        return;
    }
    install.fail = FAIL_NONE;
    Job_Start(JOB_INSTALL, 0);
}

static bool Update_Busy(void) {
    return (jobKind == JOB_UPDATE || jobKind == JOB_REPAIR) && SDL_GetAtomicInt(&jobRun) == RUN_BUSY;
}

static SDL_Process* gameProcess;
static bool gameStarted;
static char joinPath[1100];
static Uint64 gameOpenAt;
static bool gameOpenSeen;
static Uint64 checkAt;
static char toldVersion[64];

#define CHECK_EVERY_MS 3600000

#ifndef _WIN32
static bool Game_LockHeld(const char* path) {
    struct stat st;
    int fd = open(path, O_RDWR | O_NOFOLLOW | O_CLOEXEC);
    bool held = false;

    if (fd < 0) {
        return false;
    }
    if (fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_uid == getuid()) {
        held = flock(fd, LOCK_EX | LOCK_NB) != 0;
        if (!held) {
            flock(fd, LOCK_UN);
        }
    }
    close(fd);
    return held;
}
#endif

static bool Game_Running(void) {
#ifdef _WIN32
    HANDLE lock = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\quakezero-game");
    HANDLE snap;
    PROCESSENTRY32W entry;
    DWORD mine = 0;
    bool found = false;

    if (!lock) {
        lock = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\ioquakelive-game");
    }
    if (lock) {
        CloseHandle(lock);
        return true;
    }
    snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        return false;
    }
    ProcessIdToSessionId(GetCurrentProcessId(), &mine);
    entry.dwSize = sizeof(entry);
    for (BOOL ok = Process32FirstW(snap, &entry); ok && !found; ok = Process32NextW(snap, &entry)) {
        DWORD theirs = 0;

        found = ((!_wcsnicmp(entry.szExeFile, L"ioquakelive", 11) && _wcsnicmp(entry.szExeFile, L"ioquakelive-launcher", 20) &&
                  _wcsnicmp(entry.szExeFile, L"ioquakelive-setup", 17)) ||
                 (!_wcsnicmp(entry.szExeFile, L"quakezero", 9) && _wcsnicmp(entry.szExeFile, L"quakezero-launcher", 18) &&
                  _wcsnicmp(entry.szExeFile, L"quakezero-setup", 15) && _wcsnicmp(entry.szExeFile, L"quakezero-move", 14))) &&
                ProcessIdToSessionId(entry.th32ProcessID, &theirs) && theirs == mine;
    }
    CloseHandle(snap);
    return found;
#else
    const char* dir = SDL_getenv("XDG_RUNTIME_DIR");
    const char* tmp = SDL_getenv("TMPDIR");
    char path[1024];
    bool held;

    if (dir && dir[0]) {
        SDL_snprintf(path, sizeof(path), "%s/quakezero-game.lock", dir);
        held = Game_LockHeld(path);
        SDL_snprintf(path, sizeof(path), "%s/ioquakelive-game.lock", dir);
        held = held || Game_LockHeld(path);
    } else {
        SDL_snprintf(path, sizeof(path), "%s/quakezero-game-%u.lock", tmp && tmp[0] ? tmp : "/tmp", (unsigned)getuid());
        held = Game_LockHeld(path) || Game_LockHeld("/tmp/quakezero-game.lock");
        SDL_snprintf(path, sizeof(path), "%s/ioquakelive-game-%u.lock", tmp && tmp[0] ? tmp : "/tmp", (unsigned)getuid());
        held = held || Game_LockHeld(path) || Game_LockHeld("/tmp/ioquakelive-game.lock");
    }
#ifdef __linux__
    if (!held) {
        char** list = SDL_GlobDirectory("/proc", "[0-9]*", 0, NULL);

        for (int i = 0; list && list[i] && !held; i++) {
            char comm[64];
            SDL_IOStream* f;
            size_t got;
            struct stat st;

            SDL_snprintf(path, sizeof(path), "/proc/%s", list[i]);
            if (stat(path, &st) != 0 || st.st_uid != getuid()) {
                continue;
            }
            SDL_snprintf(path, sizeof(path), "/proc/%s/comm", list[i]);
            f = SDL_IOFromFile(path, "rb");
            if (!f) {
                continue;
            }
            got = SDL_ReadIO(f, comm, sizeof(comm) - 1);
            SDL_CloseIO(f);
            comm[got] = '\0';
            held = (!strncmp(comm, "ioquakelive", 11) && strncmp(comm, "ioquakelive-lau", 15) && strncmp(comm, "ioquakelive-set", 15)) ||
                   (!strncmp(comm, "quakezero", 9) && strncmp(comm, "quakezero-launc", 15) && strncmp(comm, "quakezero-setup", 15));
        }
        SDL_free(list);
    }
#endif
    return held;
#endif
}

static bool Folder_Want(char* to, size_t size) {
    static const char* const old[] = {"ioquakelive", "ioquakezero"};
    char root[1100];
    char* leaf;
    size_t n, i;
    SDL_PathInfo info;

    SDL_strlcpy(root, basePath, sizeof(root));
    n = SDL_strlen(root);
    while (n > 0 && (root[n - 1] == '/' || root[n - 1] == '\\')) {
        root[--n] = '\0';
    }
    for (leaf = root + n; leaf > root && leaf[-1] != '/' && leaf[-1] != '\\'; leaf--) {
    }
    for (i = 0; i < SDL_arraysize(old) && SDL_strcasecmp(leaf, old[i]); i++) {
    }
    if (i == SDL_arraysize(old) || leaf == root || !Game_Has(basePath, GAME_NAME)) {
        return false;
    }
    SDL_snprintf(to, size, "%.*s" FOLDER_NAME, (int)(leaf - root), root);
    return !SDL_GetPathInfo(to, &info);
}

#ifdef _WIN32
static int Folder_Helper(char** argv) {
    wchar_t from[1100], to[1100], exe[1200], line[1400];
    const wchar_t* use;
    HANDLE parent = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)SDL_strtoul(argv[2], NULL, 10));
    STARTUPINFOW start;
    PROCESS_INFORMATION info;
    DWORD attributes;
    bool moved = false;
    int i;

    if (parent) {
        WaitForSingleObject(parent, 30000);
        CloseHandle(parent);
    }
    if (!MultiByteToWideChar(CP_UTF8, 0, argv[3], -1, from, 1100) || !MultiByteToWideChar(CP_UTF8, 0, argv[4], -1, to, 1100)) {
        return 1;
    }
    for (i = 0; i < 50 && !moved; i++) {
        moved = MoveFileExW(from, to, 0) != 0;
        if (!moved) {
            Sleep(200);
        }
    }
    use = moved ? to : from;
    _snwprintf(exe, 1199, L"%ls\\" SELF_WIDE, use);
    exe[1199] = L'\0';
    attributes = GetFileAttributesW(exe);
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY)) {
        _snwprintf(exe, 1199, L"%ls\\" SELF_WIDE_LEGACY, use);
    }
    _snwprintf(line, 1399, L"\"%ls\" --moved%ls", exe, argv[5] && !SDL_strcmp(argv[5], "--startup") ? L" --startup" : L"");
    line[1399] = L'\0';
    SDL_zero(start);
    start.cb = sizeof(start);
    if (CreateProcessW(exe, line, NULL, NULL, FALSE, 0, NULL, use, &start, &info)) {
        CloseHandle(info.hThread);
        CloseHandle(info.hProcess);
    }
    return 0;
}
#endif

static bool Folder_Move(const char* to) {
    char from[1100];
    size_t n;

    SDL_strlcpy(from, basePath, sizeof(from));
    n = SDL_strlen(from);
    while (n > 0 && (from[n - 1] == '/' || from[n - 1] == '\\')) {
        from[--n] = '\0';
    }
#ifdef _WIN32
    {
        wchar_t temp[MAX_PATH], helper[MAX_PATH + 32], self[1024], wideFrom[1100], wideTo[1100], line[2600];
        STARTUPINFOW start;
        PROCESS_INFORMATION info;

        if (!GetTempPathW(MAX_PATH, temp) || !GetModuleFileNameW(NULL, self, 1024) ||
            !MultiByteToWideChar(CP_UTF8, 0, from, -1, wideFrom, 1100) || !MultiByteToWideChar(CP_UTF8, 0, to, -1, wideTo, 1100)) {
            return false;
        }
        _snwprintf(helper, MAX_PATH + 31, L"%lsquakezero-move.exe", temp);
        helper[MAX_PATH + 31] = L'\0';
        if (!CopyFileW(self, helper, FALSE)) {
            return false;
        }
        _snwprintf(line, 2599, L"\"%ls\" --move %lu \"%ls\" \"%ls\"%ls", helper, (unsigned long)GetCurrentProcessId(), wideFrom, wideTo,
                   startMinimized ? L" --startup" : L"");
        line[2599] = L'\0';
        SDL_zero(start);
        start.cb = sizeof(start);
        if (!CreateProcessW(helper, line, NULL, NULL, FALSE, 0, NULL, temp, &start, &info)) {
            return false;
        }
        CloseHandle(info.hThread);
        CloseHandle(info.hProcess);
        return true;
    }
#else
    {
        const char* args[4];
        char exe[1200];
        SDL_Process* process;
        int n2 = 0;

        if (!SDL_RenamePath(from, to)) {
            return false;
        }
        SDL_snprintf(exe, sizeof(exe), "%s/" SELF_NAME, to);
        if (!Path_IsFile(exe)) {
            SDL_snprintf(exe, sizeof(exe), "%s/" SELF_LEGACY, to);
        }
        args[n2++] = exe;
        args[n2++] = "--moved";
        if (startMinimized) {
            args[n2++] = "--startup";
        }
        args[n2] = NULL;
        process = SDL_CreateProcess(args, false);
        if (!process) {
            SDL_RenamePath(to, from);
            return false;
        }
        SDL_DestroyProcess(process);
        return true;
    }
#endif
}

static bool Self_Handoff(void) {
#ifdef __APPLE__
    return false;
#else
    const char* args[40];
    char exe[1200];
    const char* leaf = selfPath + SDL_strlen(selfPath);
    SDL_Process* process;
    int i, n = 0;

    while (leaf > selfPath && leaf[-1] != '/' && leaf[-1] != '\\') {
        leaf--;
    }
    SDL_snprintf(exe, sizeof(exe), "%s" SELF_NAME, basePath);
    if (SDL_strcasecmp(leaf, SELF_LEGACY) || !Path_IsFile(exe)) {
        return false;
    }
    args[n++] = exe;
    args[n++] = "--wait";
    args[n++] = "--moved";
    if (startMinimized) {
        args[n++] = "--startup";
    }
    if (rendererHint >= 0) {
        args[n++] = "--renderer";
        args[n++] = rendererHint == 1 ? "vulkan" : "opengl";
    }
    for (i = 0; i < gameArgCount && n < 39; i++) {
        args[n++] = gameArgs[i];
    }
    args[n] = NULL;
    process = SDL_CreateProcess(args, false);
    if (!process) {
        return false;
    }
    SDL_DestroyProcess(process);
    return true;
#endif
}

static bool Game_Open(void) {
    Uint64 now = SDL_GetTicks();

    if (gameProcess) {
        return true;
    }
    if (!gameOpenAt || now - gameOpenAt >= 1000) {
        gameOpenAt = now ? now : 1;
        gameOpenSeen = Game_Running();
    }
    return gameOpenSeen;
}

static bool Game_Open(void);

static bool Play_Ready(void) {
    return gameFound && !gameProcess && !Update_Busy() && SDL_GetAtomicInt(&checkState) != CHECK_RUNNING && !Game_Open();
}

static bool License_No(void) {
#ifdef LAUNCHER_SHOT
    const char* forced = SDL_getenv("LAUNCHER_LICENCIA");

    if (forced && forced[0]) {
        return forced[0] == 'n';
    }
#endif
    return gameFound && SteamF_Owns() == STEAMF_OWN_NO;
}

static bool Join_Ready(void) {
    return gameProcess ? joinPath[0] != '\0' : Game_Open() || Play_Ready();
}

static void Auto_Set(bool on) {
    autoUpdateOn = on;
    Settings_Save();
}

static void Update_Auto(void) {
    if (!autoUpdateOn || autoTried || SDL_GetAtomicInt(&checkState) != CHECK_DONE || !updateAvailable || !packLatest.url[0] || !gameFound || install.active ||
        setup.step != STEP_NONE || install.done || SDL_GetAtomicInt(&jobRun) == RUN_BUSY || Game_Open()) {
        return;
    }
    autoTried = true;
    install.fail = FAIL_NONE;
    Job_Start(JOB_UPDATE, packLatest.size);
}

static void Update_Start(void) {
    char url[128];

    if (SDL_GetAtomicInt(&jobRun) == RUN_BUSY || install.done || Game_Open()) {
        return;
    }
    install.fail = FAIL_NONE;
#ifdef LAUNCHER_SHOT
    if (SDL_getenv("LAUNCHER_ZIP") && SDL_getenv("LAUNCHER_ZIP")[0]) {
        Job_Start(JOB_UPDATE, 0);
        return;
    }
#endif
    if (packLatest.url[0]) {
        Job_Start(JOB_UPDATE, packLatest.size);
        return;
    }
    SDL_snprintf(url, sizeof(url), RELEASE_PAGE "%s", latestTag);
    SDL_OpenURL(url);
}

static bool Check_Again(void) {
    if (SDL_GetAtomicInt(&checkState) == CHECK_RUNNING || SDL_GetAtomicInt(&checkAlive) || SDL_GetAtomicInt(&jobRun) == RUN_BUSY ||
        install.active) {
        return false;
    }
    if (checkThread) {
        SDL_WaitThread(checkThread, NULL);
    }
    Notes_Publish();
    autoTried = false;
    updateAvailable = false;
    SDL_strlcpy(checkCode, betaCode, sizeof(checkCode));
    checkAt = SDL_GetTicks();
    SDL_SetAtomicInt(&checkState, CHECK_RUNNING);
    SDL_SetAtomicInt(&checkAlive, 1);
    checkThread = SDL_CreateThread(Check_Thread, "check", NULL);
    if (!checkThread) {
        SDL_SetAtomicInt(&checkState, CHECK_FAILED);
        SDL_SetAtomicInt(&checkAlive, 0);
    }
    return true;
}

static void Repair_Start(void) {
    if (SDL_GetAtomicInt(&jobRun) == RUN_BUSY || install.done || !gameFound || Game_Open()) {
        return;
    }
    install.fail = FAIL_NONE;
    Job_Start(JOB_REPAIR, 0);
}

static void Beta_Set(bool on) {
    if (on == betaChannel) {
        return;
    }
    betaChannel = on;
    Settings_Save();
    checkPending = !Check_Again();
}

static bool Beta_Join(void) {
    char* clip = betaCode[0] ? NULL : SDL_GetClipboardText();
    bool ok = betaCode[0] || (clip && Beta_Code(clip, betaCode, sizeof(betaCode)));

    if (!clip) {
        betaCode[0] = '\0';
    }
    SDL_free(clip);
    if (ok) {
        betaAsked = betaCode[0] != '\0';
        Settings_Save();
        checkPending = !Check_Again();
    }
    return ok;
}

static void Path_Reveal(const char* path) {
#ifdef __APPLE__
    static const char hex[] = "0123456789ABCDEF";
    char url[3700];
    size_t n = SDL_strlcpy(url, "file://", sizeof(url));

    for (; *path && n + 4 < sizeof(url); path++) {
        unsigned char c = (unsigned char)*path;

        if (SDL_isalnum(c) || c == '/' || c == '-' || c == '_' || c == '.' || c == '~') {
            url[n++] = (char)c;
        } else {
            url[n++] = '%';
            url[n++] = hex[c >> 4];
            url[n++] = hex[c & 15];
        }
    }
    url[n] = '\0';
    SDL_OpenURL(url);
#else
    SDL_OpenURL(path);
#endif
}

static void Folder_Game(void) {
    char path[1200];

    SDL_snprintf(path, sizeof(path), "%sbaseqz", basePath);
    Path_Reveal(path);
}

static void Setup_Rerun(void) {
    if (SDL_GetAtomicInt(&jobRun) == RUN_BUSY || Update_Busy()) {
        return;
    }
    setup.picked = false;
    setup.want[KIND_CONFIG] = setup.want[KIND_HUD] = true;
    stepHeat = 1.0f;
    Setup_Enter(STEP_FILES);
    Job_Start(JOB_SCAN, 0);
}
