static void Servers_Poll(void) {
    int state = SDL_GetAtomicInt(&serversState), i;

    if (state == 2) {
        SDL_memcpy(servers, serversNext, sizeof(servers));
        serverCount = serversNextCount;
        serversLoaded = true;
        serversFailed = false;
        Fr_Enrich();
        for (i = 0; i < serverCount; i++) {
            if (boxOpen && !SDL_strcmp(servers[i].addr, boxServer.addr)) {
                boxServer = servers[i];
            }
        }
        SDL_SetAtomicInt(&serversState, 0);
    } else if (state == 3) {
        serversFailed = true;
        SDL_SetAtomicInt(&serversState, 0);
    }
    if (gameFound && !install.active && state != 1 && SDL_GetTicks() - serversWhen > (hubOpen && hubTab == HUB_SERVERS ? 20000u : 60000u)) {
        Servers_Fetch();
    }
    Profile_Poll();
    Hub_Poll();
    Find_Poll();
    Live_Poll();
    Shots_Poll();
    Back_Poll();
    Pics_Poll();
}

static void Install_Pick(void) {
    char path[1200];
    const char* leaf;
    size_t n;

    SDL_strlcpy(install.dir, pickPath, sizeof(install.dir) - 16);
    for (n = 0; install.dir[n]; n++) {
        if (install.dir[n] == '\\') {
            install.dir[n] = '/';
        }
    }
    while (n > 0 && install.dir[n - 1] == '/') {
        install.dir[--n] = '\0';
    }
    leaf = strrchr(install.dir, '/');
    leaf = leaf ? leaf + 1 : install.dir;
    SDL_snprintf(path, sizeof(path), "%s/", install.dir);
    if (SDL_strcasecmp(leaf, FOLDER_NAME) && !Game_Has(path, GAME_NAME) && !Game_Has(path, GAME_LEGACY)) {
        SDL_strlcat(install.dir, "/" FOLDER_NAME, sizeof(install.dir));
    }
    Install_Refresh();
}

static void Install_Legacy(void) {
    static const char* const old[] = {"ioquakezero/", "ioquakelive/"};
    char path[1200];
    SDL_PathInfo info;
    size_t n = SDL_strlen(install.dir) - SDL_strlen(FOLDER_NAME), i;

    if (Game_Has(basePath, GAME_LEGACY)) {
        SDL_strlcpy(install.dir, basePath, sizeof(install.dir));
    } else {
        if (SDL_GetPathInfo(install.dir, &info)) {
            return;
        }
        for (i = 0; i < SDL_arraysize(old); i++) {
            SDL_snprintf(path, sizeof(path), "%.*s%s", (int)n, install.dir, old[i]);
            if (Game_Has(path, GAME_LEGACY)) {
                SDL_strlcpy(install.dir, path, sizeof(install.dir));
                break;
            }
        }
    }
    for (n = 0; install.dir[n]; n++) {
        if (install.dir[n] == '\\') {
            install.dir[n] = '/';
        }
    }
    while (n > 0 && install.dir[n - 1] == '/') {
        install.dir[--n] = '\0';
    }
}

static void Install_Init(void) {
    const char* home = SDL_GetUserFolder(SDL_FOLDER_HOME);
#ifdef LAUNCHER_SHOT
    const char* option;
#endif
#ifdef _WIN32
    char drive = 'C';
#endif

    install.active = true;
    SDL_snprintf(install.zip, sizeof(install.zip), "%s" PACKAGE, basePath);
#ifdef _WIN32
    if (QL_Find() && setup.pak[1] == ':') {
        drive = setup.pak[0];
    } else if (home && home[1] == ':') {
        drive = home[0];
    }
    SDL_snprintf(install.dir, sizeof(install.dir), "%c:/Games/" FOLDER_NAME, drive);
#else
    SDL_snprintf(install.dir, sizeof(install.dir), "%sGames/" FOLDER_NAME, home ? home : "");
#endif
    Install_Legacy();
#ifdef LAUNCHER_SHOT
    option = SDL_getenv("LAUNCHER_ZIP");
    if (option && option[0]) {
        SDL_strlcpy(install.zip, option, sizeof(install.zip));
    }
    option = SDL_getenv("LAUNCHER_DIR");
    if (option && option[0]) {
        SDL_strlcpy(install.dir, option, sizeof(install.dir));
    }
#endif
    install.local = Path_IsFile(install.zip);
    Zip_Note(install.zip, install.have, sizeof(install.have));
    Install_Refresh();
}

static void SDLCALL Pick_Done(void* userdata, const char* const* files, int filter) {
    (void)userdata;
    (void)filter;
    if (files && files[0] && !SDL_GetAtomicInt(&pickState)) {
        SDL_strlcpy(pickPath, files[0], sizeof(pickPath));
        SDL_SetAtomicInt(&pickState, 1);
        Wake();
    }
}

static void Pick_Open(void) {
    static const SDL_DialogFileFilter filters[] = {{"Quake Live pak00.pk3", "pk3"}};

    SDL_ShowOpenFileDialog(Pick_Done, NULL, window, filters, 1, NULL, false);
}

static void Folder_Open(void) {
    SDL_ShowOpenFolderDialog(Pick_Done, NULL, window, NULL, false);
}

static void Pick_Poll(void) {
    char* cut;

    if (!SDL_GetAtomicInt(&pickState)) {
        return;
    }
    if (install.active) {
        if (SDL_GetAtomicInt(&jobRun) != RUN_BUSY && !install.done) {
            Install_Pick();
        }
    } else if (setup.step == STEP_FILES && SDL_GetAtomicInt(&jobRun) != RUN_BUSY) {
        setup.failed = false;
        setup.wrongFile = !Pak_Valid(pickPath);
        if (!setup.wrongFile) {
            setup.picked = true;
            setup.found = true;
            SDL_strlcpy(setup.pak, pickPath, sizeof(setup.pak));
            for (cut = setup.pak; *cut; cut++) {
                if (*cut == '\\') {
                    *cut = '/';
                }
            }
            SDL_strlcpy(setup.ql, setup.pak, sizeof(setup.ql));
            cut = strrchr(setup.ql, '/');
            if (cut) {
                *cut = '\0';
            }
            cut = strrchr(setup.ql, '/');
            if (cut && !SDL_strcasecmp(cut + 1, "baseq3")) {
                *cut = '\0';
            } else {
                setup.ql[0] = '\0';
            }
            Job_Start(JOB_SCAN, 0);
        }
    }
    SDL_SetAtomicInt(&pickState, 0);
}

static bool Setup_Wants(int kind) {
    return setup.want[kind] && setup.count[kind] > 0;
}

static void Setup_Primary(void) {
    if (SDL_GetAtomicInt(&jobRun) == RUN_BUSY) {
        return;
    }
    setup.failed = false;
    switch (setup.step) {
        case STEP_FILES:
            if (setup.found) {
                Job_Start(JOB_FILES, PAK_GAME_SIZE);
            } else {
                Pick_Open();
            }
            break;
        case STEP_SETTINGS:
            if (Setup_Wants(KIND_CONFIG) || Setup_Wants(KIND_HUD)) {
                Job_Start(JOB_SETTINGS, (Setup_Wants(KIND_CONFIG) ? setup.bytes[KIND_CONFIG] : 0) +
                                            (Setup_Wants(KIND_HUD) ? setup.bytes[KIND_HUD] : 0));
            } else {
                Setup_Next();
            }
            break;
        case STEP_DEMOS:
            if (setup.share) {
                Job_Start(JOB_DEMOS, 0);
            } else if (setup.count[KIND_DEMOS]) {
                Job_Start(JOB_DEMOS, setup.bytes[KIND_DEMOS]);
            } else {
                Setup_Next();
            }
            break;
        case STEP_PREFS:
            if (prefShortcut) {
                Shortcut_Make(selfPath, basePath, Desktop_Folder());
            }
            Autostart_Set(prefStartup);
            Demos_Set(prefDemos);
            Beta_Set(prefBeta);
            Setup_Next();
            break;
        default:
            break;
    }
}

static void Setup_Alt(void) {
    if (SDL_GetAtomicInt(&jobRun) == RUN_BUSY) {
        return;
    }
    setup.failed = false;
    setup.wrongFile = false;
    if (setup.step != STEP_FILES) {
        Setup_Next();
    } else if (setup.found) {
        Pick_Open();
    } else {
        setup.picked = false;
        Job_Start(JOB_SCAN, 0);
    }
}

static SDL_Tray* tray;
static SDL_TrayEntry* trayOpen;
static SDL_TrayEntry* trayQuit;
static int trayAction;

static void SDLCALL Tray_Clicked(void* userdata, SDL_TrayEntry* entry) {
    SDL_Event wake;

    (void)entry;
    trayAction = (int)(intptr_t)userdata;
    SDL_zero(wake);
    wake.type = SDL_EVENT_USER;
    SDL_PushEvent(&wake);
}

static void Tray_Create(void) {
    SDL_TrayMenu* menu;
    SDL_Surface* icon = NULL;

#ifdef _WIN32
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON_SMALL, "1");
#else
    SDL_IOStream* io = SDL_IOFromConstMem(launcherLogo, launcherLogoSize);

    icon = io ? SDL_LoadPNG_IO(io, true) : NULL;
#endif
    tray = SDL_CreateTray(icon, "Quake Zero");
    if (icon) {
        SDL_DestroySurface(icon);
    }
    if (!tray) {
        return;
    }
    menu = SDL_CreateTrayMenu(tray);
    if (!menu) {
        SDL_DestroyTray(tray);
        tray = NULL;
        return;
    }
    trayOpen = SDL_InsertTrayEntryAt(menu, -1, T(TXT_TRAY_OPEN), SDL_TRAYENTRY_BUTTON);
    trayQuit = SDL_InsertTrayEntryAt(menu, -1, T(TXT_TRAY_QUIT), SDL_TRAYENTRY_BUTTON);
    if (trayOpen) {
        SDL_SetTrayEntryCallback(trayOpen, Tray_Clicked, (void*)(intptr_t)1);
    }
    if (trayQuit) {
        SDL_SetTrayEntryCallback(trayQuit, Tray_Clicked, (void*)(intptr_t)2);
    }
}

static void Tray_Labels(void) {
    if (trayOpen) {
        SDL_SetTrayEntryLabel(trayOpen, T(TXT_TRAY_OPEN));
    }
    if (trayQuit) {
        SDL_SetTrayEntryLabel(trayQuit, T(TXT_TRAY_QUIT));
    }
}

static void Tray_Game(void) {
    if (trayQuit) {
        SDL_SetTrayEntryEnabled(trayQuit, !gameProcess);
    }
}

static void Window_ToTray(void) {
    if (tray && (!gameProcess || trayOnGame)) {
        SDL_HideWindow(window);
    } else {
        SDL_MinimizeWindow(window);
    }
}

static void Window_ForGame(void) {
    if (tray && trayOnGame) {
        SDL_HideWindow(window);
    } else {
        SDL_MinimizeWindow(window);
    }
}

static void Window_FromTray(void) {
    SDL_ShowWindow(window);
    SDL_RestoreWindow(window);
    SDL_RaiseWindow(window);
}

static bool Quit_Ok(void) {
    if (gameProcess) {
        Window_ToTray();
        return false;
    }
    return true;
}

static bool Vulkan_Swapchain(PFN_vkEnumerateDeviceExtensionProperties extensions, VkPhysicalDevice device) {
    VkExtensionProperties* list;
    uint32_t count = 0, i;
    bool found = false;

    if (extensions(device, NULL, &count, NULL) != VK_SUCCESS || !count) {
        return false;
    }
    list = SDL_malloc(count * sizeof(*list));
    if (list && extensions(device, NULL, &count, list) >= VK_SUCCESS) {
        for (i = 0; i < count && !found; i++) {
            found = !SDL_strcmp(list[i].extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME);
        }
    }
    SDL_free(list);
    return found;
}

static bool Vulkan_Device(PFN_vkGetInstanceProcAddr proc, VkInstance instance) {
    PFN_vkEnumeratePhysicalDevices devices = (PFN_vkEnumeratePhysicalDevices)proc(instance, "vkEnumeratePhysicalDevices");
    PFN_vkGetPhysicalDeviceProperties properties = (PFN_vkGetPhysicalDeviceProperties)proc(instance, "vkGetPhysicalDeviceProperties");
    PFN_vkGetPhysicalDeviceQueueFamilyProperties families =
        (PFN_vkGetPhysicalDeviceQueueFamilyProperties)proc(instance, "vkGetPhysicalDeviceQueueFamilyProperties");
    PFN_vkEnumerateDeviceExtensionProperties extensions =
        (PFN_vkEnumerateDeviceExtensionProperties)proc(instance, "vkEnumerateDeviceExtensionProperties");
    VkPhysicalDevice list[16];
    uint32_t count = SDL_arraysize(list), i, j;

    if (!devices || !properties || !families || !extensions || devices(instance, &count, list) < VK_SUCCESS) {
        return false;
    }
    for (i = 0; i < count; i++) {
        VkPhysicalDeviceProperties props;
        VkQueueFamilyProperties queues[32];
        uint32_t queueCount = SDL_arraysize(queues);

        properties(list[i], &props);
        if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU) {
            continue;
        }
        families(list[i], &queueCount, queues);
        for (j = 0; j < queueCount; j++) {
            if ((queues[j].queueFlags & VK_QUEUE_GRAPHICS_BIT) && Vulkan_Swapchain(extensions, list[i])) {
                return true;
            }
        }
    }
    return false;
}

static bool Vulkan_Usable(bool keep) {
    static const char* const names[] = {"vulkan-1.dll", "libvulkan.so.1", "libvulkan.so"};
    VkApplicationInfo app = {VK_STRUCTURE_TYPE_APPLICATION_INFO};
    VkInstanceCreateInfo info = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    SDL_SharedObject* lib = NULL;
    PFN_vkGetInstanceProcAddr proc = NULL;
    PFN_vkCreateInstance create = NULL;
    VkInstance instance;
    bool usable = false;
    int i;

    for (i = 0; i < (int)SDL_arraysize(names) && !lib; i++) {
        lib = SDL_LoadObject(names[i]);
    }
    if (lib) {
        proc = (PFN_vkGetInstanceProcAddr)SDL_LoadFunction(lib, "vkGetInstanceProcAddr");
    }
    if (proc) {
        create = (PFN_vkCreateInstance)proc(VK_NULL_HANDLE, "vkCreateInstance");
    }
    app.apiVersion = VK_API_VERSION_1_0;
    info.pApplicationInfo = &app;
    if (create && create(&info, NULL, &instance) == VK_SUCCESS) {
        PFN_vkDestroyInstance destroy = (PFN_vkDestroyInstance)proc(instance, "vkDestroyInstance");

        usable = Vulkan_Device(proc, instance);
        if (keep) {
            return usable;
        }
        if (destroy) {
            destroy(instance, NULL);
        }
    }
    if (lib && !keep) {
        SDL_UnloadObject(lib);
    }
    return usable;
}

static int Vulkan_Check(void) {
    int code = Vulkan_Usable(true) ? 0 : 1;

#ifdef _WIN32
    TerminateProcess(GetCurrentProcess(), (UINT)code);
#endif
    _exit(code);
}

static int SDLCALL Vulkan_Thread(void* unused) {
    const char* args[] = {selfPath, VULKAN_CHECK, NULL};
    SDL_Process* process = SDL_CreateProcess(args, false);
    Uint64 until = SDL_GetTicks() + 15000;
    bool done = false;
    int code = 1;

    (void)unused;
    if (!process) {
        SDL_SetAtomicInt(&vulkanState, Vulkan_Usable(false) ? VULKAN_USABLE : VULKAN_MISSING);
        return 0;
    }
    while (!(done = SDL_WaitProcess(process, false, &code)) && SDL_GetTicks() < until) {
        SDL_Delay(50);
    }
    if (!done) {
        SDL_KillProcess(process, true);
        SDL_WaitProcess(process, true, NULL);
    }
    SDL_DestroyProcess(process);
    SDL_SetAtomicInt(&vulkanState, done && code == 0 ? VULKAN_USABLE : VULKAN_MISSING);
    return 0;
}

static void Game_ForgetTarget(void) {
    int i, n = 0;

    for (i = 0; i < gameArgCount; i++) {
        if ((!SDL_strcasecmp(gameArgs[i], "+connect") || !SDL_strcasecmp(gameArgs[i], "+demo") ||
             !SDL_strcasecmp(gameArgs[i], "+password")) &&
            i + 1 < gameArgCount) {
            i++;
            continue;
        }
        if (!SDL_strncasecmp(gameArgs[i], "quakelive:", 10)) {
            continue;
        }
        gameArgs[n++] = gameArgs[i];
    }
    gameArgCount = n;
}

static bool Renderer_Vulkan(void) {
    if (rendererHint >= 0) {
        return rendererHint == 1;
    }
    if (SDL_GetAtomicInt(&vulkanState) == VULKAN_MISSING) {
        return false;
    }
    return rendererPref != 0;
}

static bool Renderer_Shown(void) {
    return gameFound && vulkanFound && !install.active && setup.step == STEP_NONE;
}

#ifdef _WIN32
#define QL_NAME "quakelive_steam.exe"

static void QL_NameAt(const char* game, char* out, size_t size) {
    const char* cut = SDL_strrchr(game, '/');
    const char* back = SDL_strrchr(game, '\\');
    size_t dir;

    if (!cut || (back && back > cut)) {
        cut = back;
    }
    dir = cut ? (size_t)(cut - game) + 1 : 0;
    SDL_snprintf(out, size, "%.*s" QL_NAME, (int)dir, game);
}

static void QL_NameRemove(void) {
    char game[1024], path[1024];

    Game_At(basePath, GAME_NAME, game, sizeof(game));
    QL_NameAt(game, path, sizeof(path));
    SDL_RemovePath(path);
}

static bool QL_NamePrepare(char* path, size_t size) {
    char copy[1024];

    QL_NameAt(path, copy, sizeof(copy));
    if (!SDL_CopyFile(path, copy)) {
        SDL_Log("quakelive_name: no se pudo copiar: %s", SDL_GetError());
        return false;
    }
    SDL_strlcpy(path, copy, size);
    return true;
}
#endif

static bool Game_Start(void) {
    char path[1024];
    const char* args[36];
    SDL_Process* process;
    bool vulkan = Renderer_Vulkan();
    int i;

    if (License_No()) {
        Toast(T(TXT_TOAST_LICENSE));
        return false;
    }
    Game_At(basePath, (vulkan && vulkanFound) ? VULKAN_NAME : GAME_NAME, path, sizeof(path));
    SDL_UnsetEnvironmentVariable(SDL_GetEnvironment(), "QUAKEZERO_VULKAN");
#ifdef _WIN32
    if (qlNameOn && QL_NamePrepare(path, sizeof(path)) && vulkan && vulkanFound) {
        SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "QUAKEZERO_VULKAN", "1", true);
    }
#endif
    File_Exec(path);
    args[0] = path;
    for (i = 0; i < gameArgCount && i < 32; i++) {
        args[i + 1] = gameArgs[i];
    }
    if (connectTo[0] && Fr_Addr(connectTo)) {
        args[++i] = "+connect";
        args[++i] = connectTo;
    } else if (demoTo[0]) {
        args[++i] = "+demo";
        args[++i] = demoTo;
    }
    args[i + 1] = NULL;
    SDL_snprintf(joinPath, sizeof(joinPath), "%squakezero-join.txt", basePath);
    SDL_RemovePath(joinPath);
    SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "QUAKEZERO_JOIN", joinPath, true);
    SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "QUAKEZERO_LAUNCHER", "stay", true);
    process = SDL_CreateProcess(args, false);
    if (!process) {
        return false;
    }
    gameProcess = process;
    gameStarted = true;
    Crash_Clear();
    Game_ForgetTarget();
    Tray_Game();
    Window_ForGame();
    return true;
}

#ifdef _WIN32
static BOOL CALLBACK Game_FrontEach(HWND w, LPARAM pid) {
    DWORD owner = 0;

    GetWindowThreadProcessId(w, &owner);
    if (owner != (DWORD)pid || !IsWindowVisible(w) || GetWindow(w, GW_OWNER)) {
        return TRUE;
    }
    if (IsIconic(w)) {
        ShowWindow(w, SW_RESTORE);
    }
    SetForegroundWindow(w);
    return FALSE;
}
#endif

static void Join_Send(const char* addr) {
    char tmp[1110], path[1100];

    if (!addr[0] || (gameProcess ? !joinPath[0] : !Game_Open())) {
        return;
    }
    SDL_snprintf(path, sizeof(path), "%squakezero-join.txt", basePath);
    SDL_snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    if (!SDL_SaveFile(tmp, addr, SDL_strlen(addr)) || !SDL_RenamePath(tmp, path)) {
        SDL_RemovePath(tmp);
        return;
    }
#ifdef _WIN32
    if (gameProcess) {
        EnumWindows(Game_FrontEach, (LPARAM)SDL_GetNumberProperty(SDL_GetProcessProperties(gameProcess), SDL_PROP_PROCESS_PID_NUMBER, 0));
    }
#endif
    Window_ForGame();
}

static bool Game_Stay(void) {
    bool stay = gameStarted;

    gameStarted = false;
    return stay;
}

static void Crash_Check(void) {
    char path[1200];
    SDL_PathInfo info;
    Sint64 at;

    crashAt = 0;
    if (!gameFound) {
        return;
    }
    SDL_snprintf(path, sizeof(path), "%s" BASE_DIR "/crash.txt", basePath);
    if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE) {
        return;
    }
    at = (Sint64)SDL_NS_TO_SECONDS(info.modify_time);
    if (at > crashSeen) {
        crashAt = at;
    }
}

static void Crash_Clear(void) {
    if (crashAt) {
        crashSeen = crashAt;
        crashAt = 0;
        Settings_Save();
    }
}

static size_t Crash_Hide(const char* text, size_t size, char* out) {
    size_t from = 0, to = 0;

    while (from < size) {
        size_t end = from, i;
        bool secret = false;

        while (end < size && text[end] != '\n') {
            end++;
        }
        for (i = from; i + 8 <= end && !secret; i++) {
            secret = !SDL_strncasecmp(text + i, "password", 8);
        }
        if (secret) {
            static const char hidden[] = "(line hidden)";

            SDL_memcpy(out + to, hidden, sizeof(hidden) - 1);
            to += sizeof(hidden) - 1;
        } else {
            SDL_memcpy(out + to, text + from, end - from);
            to += end - from;
        }
        if (end < size) {
            out[to++] = '\n';
        }
        from = end + 1;
    }
    return to;
}

static void Game_Poll(void) {
    int code;

    if (gameProcess && SDL_WaitProcess(gameProcess, false, &code)) {
        SDL_DestroyProcess(gameProcess);
        gameProcess = NULL;
        gameOpenAt = 0;
        Tray_Game();
        Crash_Check();
        if (SDL_GetTicks() - checkAt >= 600000) {
            checkPending = true;
        }
        if (joinPath[0]) {
            SDL_RemovePath(joinPath);
        }
        Window_FromTray();
    }
}

typedef struct {
    SDL_IOStream* out;
    Uint64 tick;
} demoSave_t;

static SDL_Thread* demoThread;
static SDL_AtomicInt demoState, demoGot;
static char demoUrl[400], demoFile[1024], demoName[128], demoFail[128], demoNow[128], openDemo[1024];
static int demoBytes;
static bool demoWatch;

static bool Demo_Sink(void* ctx, const void* data, size_t n) {
    demoSave_t* save = ctx;

    if (SDL_WriteIO(save->out, data, n) != n) {
        return false;
    }
    SDL_AddAtomicInt(&demoGot, (int)n);
    if (SDL_GetTicks() - save->tick > 80) {
        save->tick = SDL_GetTicks();
        Wake();
    }
    return true;
}

static int SDLCALL Demo_Thread(void* data) {
    char part[1040];
    demoSave_t save;
    bool ok;

    (void)data;
    SDL_snprintf(part, sizeof(part), "%s.part", demoFile);
    save.out = SDL_IOFromFile(part, "wb");
    save.tick = 0;
    ok = save.out && Http_Fetch(demoUrl, 30000, Demo_Sink, &save);
    if (save.out && !SDL_CloseIO(save.out)) {
        ok = false;
    }
    ok = ok && SDL_GetAtomicInt(&demoGot) > 0 && (float)SDL_GetAtomicInt(&demoGot) >= (float)demoBytes * 0.98f;
    if (ok) {
        SDL_RemovePath(demoFile);
        ok = SDL_RenamePath(part, demoFile);
    }
    if (!ok) {
        SDL_RemovePath(part);
    }
    SDL_SetAtomicInt(&demoState, ok ? 2 : 3);
    Wake();
    return 0;
}

static bool Demo_Busy(void) {
    return SDL_GetAtomicInt(&demoState) != 0;
}

static float Demo_Progress(void) {
    return demoBytes > 0 ? SDL_clamp((float)SDL_GetAtomicInt(&demoGot) / (float)demoBytes, 0.0f, 1.0f) : 0.0f;
}

static void Demo_Mark(hubDemos_t* ds, const char* name) {
    int i;

    for (i = 0; i < ds->count; i++) {
        if (!SDL_strcmp(ds->demos[i].local, name)) {
            ds->demos[i].have = true;
        }
    }
}

static void Demo_Begin(const hubDemo_t* d, bool watch) {
    char dir[1024], file[400];

    if (!d->local[0] || Demo_Busy() || (watch && !Play_Ready())) {
        return;
    }
    demoFail[0] = '\0';
    if (Demo_Have(d->local)) {
        Demo_Mark(&hubDemos, d->local);
        Demo_Mark(&hubProDemos, d->local);
        if (watch) {
            SDL_strlcpy(demoNow, d->local, sizeof(demoNow));
        }
        return;
    }
    SDL_snprintf(dir, sizeof(dir), "%sbaseqz/demos", basePath);
    SDL_CreateDirectory(dir);
    Url_Escape(d->archivo, file, sizeof(file));
    SDL_snprintf(demoUrl, sizeof(demoUrl), SITE "/api/demos/download/%s/%s", d->carpeta, file);
    Demo_Path(d->local, demoFile, sizeof(demoFile));
    SDL_strlcpy(demoName, d->local, sizeof(demoName));
    demoBytes = d->bytes;
    demoWatch = watch;
    SDL_SetAtomicInt(&demoGot, 0);
    SDL_SetAtomicInt(&demoState, 1);
    demoThread = SDL_CreateThread(Demo_Thread, "demo", NULL);
    if (!demoThread) {
        SDL_SetAtomicInt(&demoState, 0);
        SDL_strlcpy(demoFail, d->local, sizeof(demoFail));
    }
}

static bool Demo_SafeName(const char* name) {
    if (!name[0]) {
        return false;
    }
    for (; *name; name++) {
        char c = *name;

        if (!(c >= '0' && c <= '9') && !(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') && c != '.' && c != '-' &&
            c != '_' && c != '~' && c != '(' && c != ')') {
            return false;
        }
    }
    return true;
}

static bool Demo_IsFile(const char* path) {
    const char* ext = SDL_strrchr(path, '.');
    SDL_PathInfo info;

    return ext && !SDL_strncasecmp(ext, ".dm_", 4) && SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE &&
           info.size > 0;
}

static void Open_FromArgs(void) {
    int i, n = 0;

    for (i = 0; i < gameArgCount; i++) {
        if (Demo_IsFile(gameArgs[i])) {
            if (!openDemo[0]) {
                SDL_strlcpy(openDemo, gameArgs[i], sizeof(openDemo));
            }
            continue;
        }
        gameArgs[n++] = gameArgs[i];
    }
    gameArgCount = n;
}

static void Open_Forward(void) {
    char path[1100], tmp[1110];

    SDL_snprintf(path, sizeof(path), "%s" OPEN_FILE, basePath);
    SDL_snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    if (!SDL_SaveFile(tmp, openDemo, SDL_strlen(openDemo)) || !SDL_RenamePath(tmp, path)) {
        SDL_RemovePath(tmp);
    }
}

static bool Open_Copy(char* local, size_t size) {
    char name[400], stem[400], dir[1024], dest[1100];
    const char *base = openDemo, *p, *ext;
    SDL_PathInfo from, to;
    int k;

    for (p = openDemo; *p; p++) {
        if (*p == '/' || *p == '\\') {
            base = p + 1;
        }
    }
    Demo_Local(base, name, sizeof(name));
    if (!name[0] || !SDL_GetPathInfo(openDemo, &from)) {
        return false;
    }
    ext = SDL_strrchr(name, '.');
    if (!ext || SDL_strlen(ext) > 16) {
        return false;
    }
    SDL_strlcpy(stem, name, SDL_min((size_t)(ext - name) + 1, (size_t)(OPEN_NAME - 8 - SDL_strlen(ext))));
    SDL_snprintf(dir, sizeof(dir), "%sbaseqz/demos", basePath);
    SDL_CreateDirectory(dir);
    for (k = 1; k < 100; k++) {
        if (k == 1) {
            SDL_snprintf(local, size, "%s%s", stem, ext);
        } else {
            SDL_snprintf(local, size, "%s-%d%s", stem, k, ext);
        }
        Demo_Path(local, dest, sizeof(dest));
        if (!SDL_GetPathInfo(dest, &to)) {
            if (!SDL_CopyFile(openDemo, dest)) {
                return false;
            }
            File_Stamp(openDemo, dest);
            return true;
        }
        if (to.type == SDL_PATHTYPE_FILE && to.size == from.size) {
            return true;
        }
    }
    return false;
}

static void Open_Poll(void) {
    static Uint64 next;
    char path[1100], local[OPEN_NAME];
    size_t size = 0;
    char* text;
    Uint64 now = SDL_GetTicks();

    if (!openDemo[0] && now >= next) {
        next = now + 250;
        SDL_snprintf(path, sizeof(path), "%s" OPEN_FILE, basePath);
        text = SDL_LoadFile(path, &size);
        if (text) {
            SDL_RemovePath(path);
            SDL_strlcpy(openDemo, text, SDL_min(size + 1, sizeof(openDemo)));
            SDL_free(text);
            if (!Demo_IsFile(openDemo)) {
                openDemo[0] = '\0';
            }
        }
    }
    if (!openDemo[0] || install.active || setup.step != STEP_NONE || demoNow[0] || (gameProcess ? !joinPath[0] : !Game_Open() && !Play_Ready())) {
        return;
    }
    if (Open_Copy(local, sizeof(local))) {
        SDL_strlcpy(demoNow, local, sizeof(demoNow));
    }
    openDemo[0] = '\0';
}

static bool Launch_Poll(void) {
    int state = SDL_GetAtomicInt(&demoState);
    Uint64 now = SDL_GetTicks();
    bool ok;

    if (steamLaunch && (now - steamLaunch > 120000 || !Play_Ready())) {
        steamLaunch = steamReady = 0;
    } else if (steamLaunch && !steamMissing && Steam_Ready()) {
        if (!steamReady) {
            steamReady = now;
        } else if (now - steamReady > 2500) {
            steamLaunch = steamReady = 0;
            if (Game_Start()) {
                return true;
            }
            if (!License_No()) {
                Toast(T(TXT_TOAST_START));
            }
        }
    }
    if (joinNow[0] && (gameProcess || Game_Open())) {
        Join_Send(joinNow);
        joinNow[0] = '\0';
    }
    if (joinNow[0]) {
        SDL_strlcpy(connectTo, joinNow, sizeof(connectTo));
        joinNow[0] = '\0';
        ok = Play_Ready() && Game_Start();
        connectTo[0] = '\0';
        return ok;
    }
    if (state == 2 || state == 3) {
        SDL_WaitThread(demoThread, NULL);
        demoThread = NULL;
        SDL_SetAtomicInt(&demoState, 0);
        if (state == 3) {
            SDL_strlcpy(demoFail, demoName, sizeof(demoFail));
            Toast(T(TXT_TOAST_DEMO_FAIL));
        } else {
            Demo_Mark(&hubDemos, demoName);
            Demo_Mark(&hubProDemos, demoName);
            if (demoWatch) {
                SDL_strlcpy(demoNow, demoName, sizeof(demoNow));
            } else {
                Toast(T(TXT_TOAST_DEMO_OK));
            }
        }
    }
    if (!demoNow[0]) {
        return false;
    }
    if (!Demo_SafeName(demoNow)) {
        demoNow[0] = '\0';
        Toast(T(TXT_TOAST_DEMO_FAIL));
        return false;
    }
    if (gameProcess || Game_Open()) {
        char line[OPEN_NAME + 8];

        SDL_snprintf(line, sizeof(line), "demo:%s", demoNow);
        Join_Send(line);
        demoNow[0] = '\0';
        return false;
    }
    SDL_strlcpy(demoTo, demoNow, sizeof(demoTo));
    demoNow[0] = '\0';
    ok = Play_Ready() && Game_Start();
    demoTo[0] = '\0';
    return ok;
}

static void Button_Set(int index, float x, float y, float w, float h, bool visible) {
    buttons[index].x = x;
    buttons[index].y = y;
    buttons[index].w = w;
    buttons[index].h = h;
    buttons[index].visible = visible;
}

static const int navNames[NAV_ITEMS] = {TXT_NAV_HOME, TXT_HUB_SERVERS, TXT_HUB_RANKING, TXT_NAV_CLANS, TXT_DEMOS, TXT_NAV_MATCHES, TXT_NAV_COMMANDS};
static const int navTabs[NAV_ITEMS] = {-1, HUB_SERVERS, HUB_RANKING, HUB_CLANS, HUB_DEMOS, HUB_MATCHES, HUB_COMMANDS};

static bool Nav_Has(int i) {
    return (navTabs[i] != HUB_MATCHES && navTabs[i] != HUB_RANKING && navTabs[i] != HUB_CLANS) || Club_On();
}

static bool Nav_Folded(int i) {
    return Club_On() && (navTabs[i] == HUB_CLANS || navTabs[i] == HUB_MATCHES || navTabs[i] == HUB_COMMANDS);
}

static bool Button_Has(int i, float x, float y) {
    const button_t* b = &buttons[i];

    return b->visible && x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h;
}

static int Button_At(float x, float y) {
    int i;

    for (i = BTN_MENU_0; optsOpen && i <= BTN_MENU_LAST; i++) {
        if (Button_Has(i, x, y)) {
            return i;
        }
    }
    for (i = BTN_LANG_0; langOpen && i <= BTN_LANG_LAST; i++) {
        if (Button_Has(i, x, y)) {
            return i;
        }
    }
    for (i = BTN_NAV_0; moreOpen && i <= BTN_NAV_LAST; i++) {
        if (Nav_Folded(i - BTN_NAV_0) && Button_Has(i, x, y)) {
            return i;
        }
    }
    for (i = BTN_FIND_TAB_0; findOpen && i <= BTN_FIND_SHEET; i++) {
        if (Button_Has(i, x, y)) {
            return i;
        }
    }
    for (i = Friends_Card(x, y) ? BTN_FR_ACT_0 : Friends_Over(x, y) ? BTN_FR_STEAM : 0; i < BTN_COUNT; i++) {
        if (Button_Has(i, x, y)) {
            return i;
        }
    }
    return -1;
}

static void Buttons_Hide(int first, int last) {
    int i;

    for (i = first; i <= last; i++) {
        buttons[i].visible = false;
    }
}
