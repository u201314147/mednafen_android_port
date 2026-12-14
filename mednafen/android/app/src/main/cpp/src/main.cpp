#include <mednafen/mednafen.h>
#include <mednafen/netplay-driver.h>
#include <mednafen/state-driver.h>
#include <mednafen/video/surface.h>

#include <SDL.h>
#include <text.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <deque>
#include <exception>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

const Mednafen::MDFNSetting androidNetplaySettings[] = {
        {"netplay.host", Mednafen::MDFNSF_NOFLAGS, "Server hostname.", nullptr,
         Mednafen::MDFNST_STRING, "netplay.fobby.net"},
        {"netplay.port", Mednafen::MDFNSF_NOFLAGS, "Server port.", nullptr,
         Mednafen::MDFNST_UINT, "4046", "1", "65535"},
        {"android.psx.controller_bindings", Mednafen::MDFNSF_NOFLAGS,
         "Android controller bindings.", nullptr, Mednafen::MDFNST_STRING, ""},
        {nullptr}
};

std::atomic<bool> running(false);
std::atomic<bool> netplayActive(false);
std::mutex pendingNetplayMessagesMutex;
std::deque<std::string> pendingNetplayMessages;

enum class ControllerInputType : uint8_t {
    Button,
    Axis,
    JoystickButton,
    JoystickAxis,
    Hat,
    Key
};

struct ControllerBinding {
    ControllerInputType type;
    int index;
    int direction;
};

constexpr size_t controllerControlCount = 14;
constexpr int mappingAxisActivationThreshold = 16000;
constexpr int mappingTriggerActivationThreshold = 20000;
constexpr int mappingAxisReleaseThreshold = 8000;

constexpr const char* controllerControlNames[controllerControlCount] = {
        "up", "down", "left", "right", "select", "start", "cross",
        "circle", "square", "triangle", "l1", "r1", "l2", "r2"
};
constexpr const char* controllerControlLabels[controllerControlCount] = {
        "arriba", "abajo", "izquierda", "derecha", "select", "start",
        "cruz", "circulo", "cuadrado", "triangulo", "L1", "R1", "L2", "R2"
};

std::array<ControllerBinding, controllerControlCount> defaultControllerBindings()
{
    return {{
            {ControllerInputType::Button, SDL_CONTROLLER_BUTTON_DPAD_UP, 0},
            {ControllerInputType::Button, SDL_CONTROLLER_BUTTON_DPAD_DOWN, 0},
            {ControllerInputType::Button, SDL_CONTROLLER_BUTTON_DPAD_LEFT, 0},
            {ControllerInputType::Button, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 0},
            {ControllerInputType::Button, SDL_CONTROLLER_BUTTON_BACK, 0},
            {ControllerInputType::Button, SDL_CONTROLLER_BUTTON_START, 0},
            {ControllerInputType::Button, SDL_CONTROLLER_BUTTON_A, 0},
            {ControllerInputType::Button, SDL_CONTROLLER_BUTTON_B, 0},
            {ControllerInputType::Button, SDL_CONTROLLER_BUTTON_X, 0},
            {ControllerInputType::Button, SDL_CONTROLLER_BUTTON_Y, 0},
            {ControllerInputType::Button, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, 0},
            {ControllerInputType::Button, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, 0},
            {ControllerInputType::Axis, SDL_CONTROLLER_AXIS_TRIGGERLEFT, 1},
            {ControllerInputType::Axis, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 1}
    }};
}

bool validControllerBinding(int type, int index, int direction)
{
    return (type == static_cast<int>(ControllerInputType::Button) &&
            index >= 0 && index < SDL_CONTROLLER_BUTTON_MAX) ||
           (type == static_cast<int>(ControllerInputType::Axis) &&
            index >= 0 && index < SDL_CONTROLLER_AXIS_MAX &&
            (direction == -1 || direction == 1)) ||
           (type == static_cast<int>(ControllerInputType::JoystickButton) &&
            index >= 0 && index < 256) ||
           (type == static_cast<int>(ControllerInputType::JoystickAxis) &&
            index >= 0 && index < 256 && (direction == -1 || direction == 1)) ||
           (type == static_cast<int>(ControllerInputType::Hat) &&
            index >= 0 && index < 16 &&
            (direction == SDL_HAT_UP || direction == SDL_HAT_DOWN ||
             direction == SDL_HAT_LEFT || direction == SDL_HAT_RIGHT)) ||
           (type == static_cast<int>(ControllerInputType::Key) &&
            index > SDL_SCANCODE_UNKNOWN && index < SDL_NUM_SCANCODES);
}

bool parseControllerBindings(std::istream& input,
                             std::array<ControllerBinding, controllerControlCount>& bindings)
{
    auto parsedBindings = defaultControllerBindings();
    for (auto& binding : parsedBindings) {
        int type = 0;
        int index = 0;
        int direction = 0;
        if (!(input >> type >> index >> direction) ||
                !validControllerBinding(type, index, direction)) {
            return false;
        }
        binding = {static_cast<ControllerInputType>(type), index, direction};
    }

    std::string trailingData;
    if (input >> trailingData) {
        return false;
    }
    bindings = parsedBindings;
    return true;
}

void loadControllerBindings(const std::string& path,
                            std::array<ControllerBinding, controllerControlCount>& bindings)
{
    std::ifstream file(path);
    if (!file)
        return;

    if (!parseControllerBindings(file, bindings)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                    "Ignoring invalid PSX controller mapping file.");
        bindings = defaultControllerBindings();
    }
}

bool saveControllerBindings(const std::string& path,
                            const std::array<ControllerBinding, controllerControlCount>& bindings)
{
    std::ostringstream serializedBindings;
    for (const auto& binding : bindings) {
        serializedBindings << static_cast<int>(binding.type) << ' '
                           << binding.index << ' ' << binding.direction << ' ';
    }
    if (!Mednafen::MDFNI_SetSetting("android.psx.controller_bindings",
                                    serializedBindings.str())) {
        return false;
    }
    return Mednafen::MDFNI_SaveSettings(path.c_str());
}

void showError(const char* message)
{
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", message);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Mednafen PSX", message, nullptr);
}

void setControllerButton(uint8_t* input,
                         const Mednafen::InputDeviceInfoStruct& device,
                         const char* name,
                         bool pressed)
{
    if (!pressed)
        return;

    for (const auto& control : device.IDII) {
        if (control.SettingName && std::strcmp(control.SettingName, name) == 0 &&
                (control.Type == Mednafen::IDIT_BUTTON ||
                 control.Type == Mednafen::IDIT_BUTTON_CAN_RAPID)) {
            input[control.BitOffset / 8] |= static_cast<uint8_t>(1U << (control.BitOffset % 8));
            return;
        }
    }
}

void updateController(SDL_GameController* controller, uint8_t* input,
                      SDL_Joystick* joystick,
                      const Mednafen::InputDeviceInfoStruct& device,
                      const Uint8* keyboardState,
                      const std::array<ControllerBinding, controllerControlCount>& bindings)
{
    std::memset(input, 0, device.IDII.InputByteSize);
    const SDL_Scancode keyboardBindings[controllerControlCount] = {
            SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT,
            SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_RETURN, SDL_SCANCODE_Z, SDL_SCANCODE_X,
            SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_Q, SDL_SCANCODE_W,
            SDL_SCANCODE_E, SDL_SCANCODE_R
    };

    for (size_t i = 0; i < controllerControlCount; ++i) {
        bool pressed = keyboardState && keyboardState[keyboardBindings[i]];
        const ControllerBinding& binding = bindings[i];
        if (binding.type == ControllerInputType::Key && keyboardState) {
            pressed = pressed || keyboardState[binding.index];
        } else if (binding.type == ControllerInputType::Button && controller) {
            pressed = pressed || SDL_GameControllerGetButton(
                    controller, static_cast<SDL_GameControllerButton>(binding.index));
        } else if (binding.type == ControllerInputType::Axis && controller) {
            const int value = SDL_GameControllerGetAxis(
                    controller, static_cast<SDL_GameControllerAxis>(binding.index));
            pressed = pressed || (binding.direction > 0 ? value > 16000 : value < -16000);
        } else if (joystick && binding.type == ControllerInputType::JoystickButton) {
            pressed = pressed || SDL_JoystickGetButton(joystick, binding.index);
        } else if (joystick && binding.type == ControllerInputType::JoystickAxis) {
            const int value = SDL_JoystickGetAxis(joystick, binding.index);
            pressed = pressed || (binding.direction > 0 ? value > 16000 : value < -16000);
        } else if (joystick && binding.type == ControllerInputType::Hat) {
            pressed = pressed || (SDL_JoystickGetHat(joystick, binding.index) & binding.direction);
        }
        setControllerButton(input, device, controllerControlNames[i], pressed);
    }
}

void drawInputMessage(Mednafen::MDFN_Surface& surface, int x, int y, int width,
                      const std::string& message)
{
    const int height = static_cast<int>(Mednafen::GetFontHeight(Mednafen::MDFN_FONT_6x13_12x13)) + 8;
    const uint32_t black = surface.MakeColor(0, 0, 0);
    for (int row = y; row < y + height; ++row)
        std::fill_n(surface.pixels + row * surface.pitchinpix + x, width, black);

    Mednafen::DrawText(&surface, x + 4, y + 4, message.c_str(),
                       surface.MakeColor(255, 255, 255),
                       Mednafen::MDFN_FONT_6x13_12x13, width - 8);
}

bool toggleVirtualTray(bool& trayOpen)
{
    Mednafen::MDFNGI* game = Mednafen::MDFNGameInfo;
    if (!game || !game->RMD || game->RMD->Drives.empty() ||
            game->RMD->DrivesDefaults.empty()) {
        return false;
    }

    const Mednafen::RMD_Layout& layout = *game->RMD;
    const Mednafen::RMD_Drive& drive = layout.Drives[0];
    const Mednafen::RMD_DriveDefaults& defaults = layout.DrivesDefaults[0];
    if (defaults.State >= drive.PossibleStates.size() ||
            defaults.Media >= layout.Media.size() ||
            !drive.PossibleStates[defaults.State].MediaPresent) {
        return false;
    }

    size_t openState = drive.PossibleStates.size();
    for (size_t i = 0; i < drive.PossibleStates.size(); ++i) {
        const Mednafen::RMD_State& state = drive.PossibleStates[i];
        if (state.MediaCanChange && !state.MediaPresent) {
            openState = i;
            break;
        }
    }
    if (openState == drive.PossibleStates.size()) {
        return false;
    }

    if (trayOpen) {
        if (!Mednafen::MDFNI_SetMedia(0, defaults.State, defaults.Media,
                                      defaults.Orientation)) {
            return false;
        }
    } else if (!Mednafen::MDFNI_SetMedia(0, static_cast<uint32>(openState),
                                         defaults.Media, defaults.Orientation)) {
        return false;
    }

    trayOpen = !trayOpen;
    return true;
}

void enqueueNetplayMessage(const char* message)
{
    std::lock_guard<std::mutex> lock(pendingNetplayMessagesMutex);
    pendingNetplayMessages.emplace_back(message);
}

void appendConsoleLine(std::deque<std::string>& lines, const std::string& line)
{
    lines.push_back(line);
    while (lines.size() > 32)
        lines.pop_front();
}

void eraseLastCodepoint(std::string& text)
{
    if (text.empty())
        return;

    size_t index = text.size() - 1;
    while (index > 0 && (static_cast<unsigned char>(text[index]) & 0xC0) == 0x80)
        --index;
    text.erase(index);
}

bool isGameControllerAxisMappedToJoystick(SDL_GameController* controller,
                                          int joystickAxis)
{
    for (int axis = 0; axis < SDL_CONTROLLER_AXIS_MAX; ++axis) {
        const SDL_GameControllerButtonBind binding =
                SDL_GameControllerGetBindForAxis(
                        controller, static_cast<SDL_GameControllerAxis>(axis));
        if (binding.bindType == SDL_CONTROLLER_BINDTYPE_AXIS &&
                binding.value.axis == joystickAxis) {
            return true;
        }
    }
    return false;
}

void drawNetplayConsole(Mednafen::MDFN_Surface& surface, int x, int y, int width,
                        int height, const std::deque<std::string>& lines,
                        const std::string& command, bool inputActive,
                        size_t scrollOffset)
{
    constexpr size_t visibleLineCount = 4;
    const unsigned font = Mednafen::MDFN_FONT_6x13_12x13;
    const int lineHeight = static_cast<int>(Mednafen::GetFontHeight(font)) + 2;
    const int boxHeight = lineHeight * (visibleLineCount + 1) + 8;
    if (width <= 16 || height <= boxHeight)
        return;

    const int top = y;
    const uint32_t black = surface.MakeColor(0, 0, 0);
    for (int row = top; row < top + boxHeight; ++row)
        std::fill_n(surface.pixels + row * surface.pitchinpix + x, width, black);

    const size_t endLine = lines.size() > scrollOffset
            ? lines.size() - scrollOffset : 0;
    const size_t firstLine = endLine > visibleLineCount
            ? endLine - visibleLineCount : 0;
    int row = 0;
    for (size_t index = firstLine; index < endLine; ++index, ++row) {
        Mednafen::DrawText(&surface, x + 4, top + 4 + row * lineHeight,
                           lines[index].c_str(), surface.MakeColor(255, 255, 255),
                           font, width - 8);
    }

    const std::string prompt = inputActive
            ? "> " + command
            : "T: escribir comando | ESC: cerrar";
    Mednafen::DrawText(&surface, x + 4,
                       top + 4 + visibleLineCount * lineHeight, prompt.c_str(),
                       surface.MakeColor(255, 255, 255), font, width - 8);
}

void closeController(SDL_GameController*& controller, SDL_Joystick*& joystick)
{
    if (controller)
        SDL_GameControllerClose(controller);
    else if (joystick)
        SDL_JoystickClose(joystick);
    controller = nullptr;
    joystick = nullptr;
}

void openFirstController(SDL_GameController*& controller, SDL_Joystick*& joystick)
{
    for (int index = 0; index < SDL_NumJoysticks(); ++index) {
        if (SDL_IsGameController(index)) {
            controller = SDL_GameControllerOpen(index);
            if (controller) {
                joystick = SDL_GameControllerGetJoystick(controller);
                return;
            }
        }
    }

    for (int index = 0; index < SDL_NumJoysticks(); ++index) {
        joystick = SDL_JoystickOpen(index);
        if (joystick)
            return;
    }
}

} // namespace

namespace Mednafen {

void MDFN_RunCheapTests(void);

void MDFND_OutputNotice(MDFN_NoticeType type, const char* message) noexcept
{
    if (type == MDFN_NOTICE_ERROR)
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", message);
    else if (type == MDFN_NOTICE_WARNING)
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s", message);
    else
        SDL_Log("%s", message);
}

void MDFND_OutputInfo(const char* message) noexcept
{
    SDL_Log("%s", message);
}

bool MDFND_CheckNeedExit(void)
{
    return !running.load();
}

void MDFND_MidSync(EmulateSpecStruct*, const unsigned)
{
}

void MDFND_SetStateStatus(StateStatusStruct* status) noexcept
{
    if (status) {
        delete[] status->gfx;
        delete status;
    }
}

void MDFND_SetMovieStatus(StateStatusStruct* status) noexcept
{
    if (status) {
        delete[] status->gfx;
        delete status;
    }
}

void MDFND_NetplayText(const char* message, bool)
{
    SDL_Log("%s", message);
    enqueueNetplayMessage(message);
}

void MDFND_NetplaySetHints(bool active, bool, uint32)
{
    netplayActive.store(active);
}

void MDFND_MediaSetNotification(uint32, uint32, uint32, uint32)
{
}

} // namespace Mednafen

int main(int argc, char** argv)
{
    if (argc < 2 || !argv[1] || !argv[1][0]) {
        showError("No se recibió la ruta del archivo CUE.");
        return 1;
    }
    if (argc > 2 && std::strcmp(argv[2], "0") != 0 && std::strcmp(argv[2], "1") != 0) {
        showError("La opción multitap recibida no es válida.");
        return 1;
    }
    if (argc > 11 || (argc > 7 && argv[7][0] != '\0' &&
                      std::strcmp(argv[7], "connect") != 0) ||
            (argc > 9 && argv[9][0] != '\0' &&
             std::strcmp(argv[9], "no-audio") != 0)) {
        showError("Las opciones de inicio recibidas no son válidas.");
        return 1;
    }
    int audioDelayMs = 0;
    if (argc > 10) {
        char* end = nullptr;
        const long parsedDelay = std::strtol(argv[10], &end, 10);
        if (!argv[10][0] || end == argv[10] || *end != '\0' ||
                parsedDelay < 0 || parsedDelay > 10000) {
            showError("El retraso del audio recibido no es válido.");
            return 1;
        }
        audioDelayMs = static_cast<int>(parsedDelay);
    }
    const bool enableMultitap = argc > 2 && std::strcmp(argv[2], "1") == 0;
    const std::string netplayHost = argc > 3 && argv[3] ? argv[3] : "";
    const std::string netplayGameKey = argc > 4 && argv[4] ? argv[4] : "";
    const std::string netplayNick = argc > 5 && argv[5] ? argv[5] : "";
    const std::string netplayPassword = argc > 6 && argv[6] ? argv[6] : "";
    const bool connectOnline = argc > 7 && std::strcmp(argv[7], "connect") == 0;
    const std::string externalConfigPath = argc > 8 && argv[8] ? argv[8] : "";
    const bool useExternalConfig = !externalConfigPath.empty();
    const bool disableAudio = argc > 9 && std::strcmp(argv[9], "no-audio") == 0;
    if (disableAudio)
        audioDelayMs = 0;

    Uint32 sdlInitFlags = SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER;
    if (!disableAudio)
        sdlInitFlags |= SDL_INIT_AUDIO;
    if (SDL_Init(sdlInitFlags) < 0) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_Init failed: %s", SDL_GetError());
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow(
            "Mednafen PSX",
            SDL_WINDOWPOS_UNDEFINED,
            SDL_WINDOWPOS_UNDEFINED,
            640,
            480,
            SDL_WINDOW_FULLSCREEN);
    if (!window) {
        showError(SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    if (!renderer) {
        const std::string acceleratedRendererError = SDL_GetError();
        SDL_LogWarn(SDL_LOG_CATEGORY_RENDER,
                    "Accelerated renderer unavailable (%s); trying software renderer.",
                    acceleratedRendererError.c_str());
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!renderer) {
        showError(SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_RendererInfo rendererInfo = {};
    if (SDL_GetRendererInfo(renderer, &rendererInfo) == 0) {
        SDL_Log("Using %s renderer (%s).", rendererInfo.name,
                (rendererInfo.flags & SDL_RENDERER_ACCELERATED)
                        ? "hardware accelerated" : "software");
    }

    bool coreInitialized = false;
    bool gameLoaded = false;
    SDL_Texture* texture = nullptr;
    SDL_AudioDeviceID audioDevice = 0;
    SDL_GameController* controller = nullptr;
    SDL_Joystick* joystick = nullptr;
    char* preferencePath = SDL_GetPrefPath("Mednafen", "Mednafen");
    std::string settingsPath;
    std::array<ControllerBinding, controllerControlCount> controllerBindings =
            defaultControllerBindings();
    bool settingsReady = false;

    if (!preferencePath) {
        showError(SDL_GetError());
        goto cleanup;
    }

    try {
        const std::string baseDirectory(preferencePath);
        const std::string inputConfigPath = baseDirectory + "psx-input.cfg";
        if (!useExternalConfig)
            loadControllerBindings(inputConfigPath, controllerBindings);
        SDL_free(preferencePath);
        preferencePath = nullptr;

        if (!Mednafen::MDFNI_Init()) {
            showError("No se pudo inicializar el núcleo de Mednafen.");
            goto cleanup;
        }
        coreInitialized = true;

        Mednafen::MDFNI_MergeSettings(androidNetplaySettings);

        if (!Mednafen::MDFNI_InitFinalize(baseDirectory.c_str())) {
            showError("No se pudo configurar el directorio de datos de Mednafen.");
            goto cleanup;
        }
        Mednafen::NVFS.create_missing_dirs(baseDirectory + "firmware/");

        settingsPath = useExternalConfig ? externalConfigPath : baseDirectory + "mednafen.cfg";
        std::ifstream settingsFile(settingsPath);
        if (settingsFile.good()) {
            settingsFile.close();
            if (Mednafen::MDFNI_LoadSettings(settingsPath.c_str()) != 1) {
                showError(useExternalConfig
                        ? "No se pudo cargar el CFG externo."
                        : "No se pudo cargar mednafen.cfg.");
                goto cleanup;
            }
        } else if (useExternalConfig) {
            showError("No se pudo abrir el CFG externo seleccionado.");
            goto cleanup;
        }
        const std::string savedControllerBindings =
                Mednafen::MDFN_GetSettingS("android.psx.controller_bindings");
        if (!savedControllerBindings.empty()) {
            std::istringstream serializedBindings(savedControllerBindings);
            if (!parseControllerBindings(serializedBindings, controllerBindings)) {
                SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                            "Ignoring invalid controller bindings in the active config.");
            }
        }
        if (!useExternalConfig) {
            if (!Mednafen::MDFNI_SetSettingB("psx.input.pport1.multitap", enableMultitap)) {
                showError("No se pudo configurar el multitap de PSX.");
                goto cleanup;
            }
            if ((!netplayHost.empty() &&
                 !Mednafen::MDFNI_SetSetting("netplay.host", netplayHost)) ||
                    !Mednafen::MDFNI_SetSetting("netplay.gamekey", netplayGameKey) ||
                    !Mednafen::MDFNI_SetSetting("netplay.nick", netplayNick) ||
                    !Mednafen::MDFNI_SetSetting("netplay.password", netplayPassword)) {
                showError("No se pudieron aplicar los parámetros de netplay.");
                goto cleanup;
            }
        }
        if (connectOnline && !useExternalConfig && netplayHost.empty()) {
            showError("Escribe el servidor para iniciar online.");
            goto cleanup;
        }
        if (!Mednafen::MDFNI_SaveSettings(settingsPath.c_str())) {
            showError("No se pudo guardar el archivo de configuración activo.");
            goto cleanup;
        }
        settingsReady = true;

        if (!Mednafen::MDFNI_LoadGame("psx", &Mednafen::NVFS, argv[1], true)) {
            showError("No se pudo cargar el CUE. Comprueba que sus pistas y la BIOS estén disponibles.");
            goto cleanup;
        }
        gameLoaded = true;
        SDL_Log("PSX game loaded; preparing video output.");
        if (connectOnline)
            Mednafen::MDFNI_NetplayConnect();

        if (!Mednafen::MDFNGameInfo || Mednafen::MDFNGameInfo->fb_width <= 0 ||
                Mednafen::MDFNGameInfo->fb_height <= 0) {
            showError("El núcleo PSX devolvió dimensiones de vídeo no válidas.");
            goto cleanup;
        }

        Mednafen::MDFN_Surface surface(
                nullptr,
                Mednafen::MDFNGameInfo->fb_width,
                Mednafen::MDFNGameInfo->fb_height,
                Mednafen::MDFNGameInfo->fb_width,
                Mednafen::MDFN_PixelFormat(Mednafen::MDFN_PixelFormat::ABGR32_8888));
        SDL_Log("Video surface ready: %dx%d.", surface.w, surface.h);
        std::vector<int32_t> lineWidths(Mednafen::MDFNGameInfo->fb_height,
                                        Mednafen::MDFNGameInfo->fb_width);

        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888,
                SDL_TEXTUREACCESS_STREAMING, surface.w, surface.h);
        if (!texture) {
            showError(SDL_GetError());
            goto cleanup;
        }
        SDL_Log("SDL texture created.");
        std::vector<uint32_t> videoFrame;
        const uint32_t blackPixel = surface.MakeColor(0, 0, 0);

        SDL_AudioSpec obtained = {};
        constexpr int32_t soundBufferFrames = 8192;
        const int soundChannels = Mednafen::MDFNGameInfo->soundchan;
        size_t audioDelayFrames = 0;
        std::vector<int16_t> soundBuffer;
        std::deque<int16_t> delayedSound;
        std::vector<int16_t> delayedSoundBuffer;
        if (!disableAudio) {
            SDL_AudioSpec requested = {};
            requested.freq = 44100;
            requested.format = AUDIO_S16SYS;
            requested.channels = static_cast<Uint8>(soundChannels);
            requested.samples = 1024;
            SDL_Log("Opening audio device at %d Hz with %u channel(s).",
                    requested.freq, requested.channels);
            audioDevice = SDL_OpenAudioDevice(nullptr, 0, &requested, &obtained, 0);
            if (!audioDevice) {
                showError(SDL_GetError());
                goto cleanup;
            }
            if (obtained.channels != requested.channels) {
                showError("SDL audio channel count does not match the PSX core.");
                goto cleanup;
            }
            audioDelayFrames = static_cast<size_t>(obtained.freq) *
                    static_cast<size_t>(audioDelayMs) / 1000;
            SDL_Log("Audio device opened: %d Hz, %u channel(s).",
                    obtained.freq, obtained.channels);
            SDL_PauseAudioDevice(audioDevice, 0);
            SDL_Log("Audio device unpaused.");
            soundBuffer.resize(soundBufferFrames * soundChannels);
            if (audioDelayFrames > 0)
                delayedSoundBuffer.resize(soundBufferFrames * soundChannels);
        } else {
            SDL_Log("Audio output disabled; skipping SDL audio device and buffer.");
        }

        openFirstController(controller, joystick);
        running.store(true);
        SDL_Log("Entering PSX emulation loop.");
        bool mappingActive = false;
        bool mappingAwaitingRelease = false;
        bool mappingReleaseUsesController = false;
        ControllerInputType mappingReleaseType = ControllerInputType::Button;
        int mappingReleaseIndex = 0;
        size_t mappingIndex = 0;
        auto pendingControllerBindings = controllerBindings;
        bool netplayConsoleVisible = false;
        bool netplayConsoleInputActive = false;
        bool netplayConsoleAutoOpened = false;
        Uint64 netplayConsoleAutoCloseAt = 0;
        bool virtualTrayOpen = false;
        size_t netplayConsoleScrollOffset = 0;
        std::string netplayCommand;
        std::deque<std::string> netplayConsoleLines;
        std::string inputMessage;
        unsigned inputMessageFrames = 0;
        unsigned frameNumber = 0;
        while (running.load()) {
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                if (mappingActive && mappingAwaitingRelease) {
                    if (mappingReleaseUsesController && controller) {
                        const SDL_JoystickID instanceId = SDL_JoystickInstanceID(
                                SDL_GameControllerGetJoystick(controller));
                        if (mappingReleaseType == ControllerInputType::Button &&
                                event.type == SDL_CONTROLLERBUTTONUP &&
                                event.cbutton.which == instanceId &&
                                event.cbutton.button == mappingReleaseIndex) {
                            mappingAwaitingRelease = false;
                        } else if (mappingReleaseType == ControllerInputType::Axis &&
                                   event.type == SDL_CONTROLLERAXISMOTION &&
                                   event.caxis.which == instanceId &&
                                   event.caxis.axis == mappingReleaseIndex &&
                                   event.caxis.value < mappingAxisReleaseThreshold &&
                                   event.caxis.value > -mappingAxisReleaseThreshold) {
                            mappingAwaitingRelease = false;
                        }
                    } else if (!mappingReleaseUsesController && joystick) {
                        const SDL_JoystickID instanceId = SDL_JoystickInstanceID(joystick);
                        if (mappingReleaseType == ControllerInputType::Key &&
                                event.type == SDL_KEYUP &&
                                event.key.keysym.scancode == mappingReleaseIndex) {
                            mappingAwaitingRelease = false;
                        } else if (mappingReleaseType == ControllerInputType::JoystickButton &&
                                event.type == SDL_JOYBUTTONUP &&
                                event.jbutton.which == instanceId &&
                                event.jbutton.button == mappingReleaseIndex) {
                            mappingAwaitingRelease = false;
                        } else if (mappingReleaseType == ControllerInputType::JoystickAxis &&
                                   event.type == SDL_JOYAXISMOTION &&
                                   event.jaxis.which == instanceId &&
                                   event.jaxis.axis == mappingReleaseIndex &&
                                   event.jaxis.value < mappingAxisReleaseThreshold &&
                                   event.jaxis.value > -mappingAxisReleaseThreshold) {
                            mappingAwaitingRelease = false;
                        } else if (mappingReleaseType == ControllerInputType::Hat &&
                                   event.type == SDL_JOYHATMOTION &&
                                   event.jhat.which == instanceId &&
                                   event.jhat.hat == mappingReleaseIndex &&
                                   event.jhat.value == SDL_HAT_CENTERED) {
                            mappingAwaitingRelease = false;
                        }
                    }
                }

                if (event.type == SDL_QUIT || event.type == SDL_APP_TERMINATING) {
                    running.store(false);
                } else if (!mappingActive && !netplayConsoleInputActive &&
                           event.type == SDL_KEYDOWN &&
                           !event.key.repeat &&
                           event.key.keysym.scancode == SDL_SCANCODE_T) {
                    netplayConsoleVisible = true;
                    netplayConsoleInputActive = true;
                    netplayConsoleAutoOpened = false;
                    netplayConsoleAutoCloseAt = 0;
                    netplayConsoleScrollOffset = 0;
                    SDL_StartTextInput();
                } else if (!mappingActive && !netplayConsoleVisible &&
                           event.type == SDL_KEYDOWN &&
                           !event.key.repeat &&
                           event.key.keysym.scancode == SDL_SCANCODE_F5) {
                    const bool saved = Mednafen::MDFNI_SaveState(
                            nullptr, nullptr, nullptr, nullptr, nullptr);
                    inputMessage = saved ? "Estado guardado."
                                         : "No se pudo guardar el estado.";
                    inputMessageFrames = 180;
                } else if (!mappingActive && !netplayConsoleVisible &&
                           event.type == SDL_KEYDOWN &&
                           !event.key.repeat &&
                           event.key.keysym.scancode == SDL_SCANCODE_F7) {
                    const bool loaded = Mednafen::MDFNI_LoadState(nullptr, nullptr);
                    inputMessage = loaded ? "Estado cargado."
                                          : "No se pudo cargar el estado.";
                    inputMessageFrames = 180;
                } else if (!mappingActive && !netplayConsoleVisible &&
                           event.type == SDL_KEYDOWN &&
                           !event.key.repeat &&
                           event.key.keysym.scancode == SDL_SCANCODE_F8) {
                    const bool toggled = toggleVirtualTray(virtualTrayOpen);
                    inputMessage = toggled
                            ? (virtualTrayOpen ? "Bandeja virtual abierta."
                                               : "Bandeja virtual cerrada.")
                            : "No se pudo cambiar la bandeja virtual.";
                    inputMessageFrames = 180;
                } else if (netplayConsoleVisible && event.type == SDL_KEYDOWN &&
                           event.key.keysym.sym == SDLK_ESCAPE) {
                    netplayConsoleVisible = false;
                    netplayConsoleInputActive = false;
                    netplayConsoleAutoOpened = false;
                    netplayConsoleAutoCloseAt = 0;
                    netplayCommand.clear();
                    netplayConsoleScrollOffset = 0;
                    SDL_StopTextInput();
                } else if (netplayConsoleInputActive && event.type == SDL_TEXTINPUT) {
                    const std::string text(event.text.text);
                    if (netplayCommand.size() + text.size() <= 512)
                        netplayCommand += text;
                } else if (netplayConsoleInputActive && event.type == SDL_KEYDOWN &&
                           event.key.keysym.sym == SDLK_BACKSPACE) {
                    eraseLastCodepoint(netplayCommand);
                } else if (netplayConsoleVisible && event.type == SDL_KEYDOWN &&
                           (event.key.keysym.sym == SDLK_UP ||
                            event.key.keysym.sym == SDLK_PAGEUP)) {
                    netplayConsoleScrollOffset = std::min(
                            netplayConsoleLines.size(), netplayConsoleScrollOffset + 3);
                } else if (netplayConsoleVisible && event.type == SDL_KEYDOWN &&
                           (event.key.keysym.sym == SDLK_DOWN ||
                            event.key.keysym.sym == SDLK_PAGEDOWN)) {
                    netplayConsoleScrollOffset = netplayConsoleScrollOffset > 3
                            ? netplayConsoleScrollOffset - 3 : 0;
                } else if (netplayConsoleInputActive && event.type == SDL_KEYDOWN &&
                           !event.key.repeat &&
                           (event.key.keysym.sym == SDLK_RETURN ||
                            event.key.keysym.sym == SDLK_KP_ENTER)) {
                    if (!netplayCommand.empty()) {
                        appendConsoleLine(netplayConsoleLines, "> " + netplayCommand);
                        bool inputActive = false;
                        bool viewable = false;
                        Mednafen::MDFNI_NetplayLine(netplayCommand.c_str(),
                                                    inputActive, viewable);
                        netplayConsoleInputActive = inputActive;
                        netplayConsoleVisible = inputActive || viewable;
                    } else {
                        netplayConsoleInputActive = false;
                        netplayConsoleVisible = false;
                    }
                    netplayCommand.clear();
                    netplayConsoleScrollOffset = 0;
                    if (netplayConsoleInputActive)
                        SDL_StartTextInput();
                    else
                        SDL_StopTextInput();
                } else if (!netplayConsoleVisible && event.type == SDL_KEYDOWN &&
                           !event.key.repeat &&
                           (event.key.keysym.sym == SDLK_1 ||
                            event.key.keysym.sym == SDLK_EXCLAIM) &&
                           (event.key.keysym.mod & KMOD_ALT) &&
                           (event.key.keysym.mod & KMOD_SHIFT)) {
                    if (!joystick) {
                        inputMessage = "Conecta un mando para configurarlo.";
                        inputMessageFrames = 180;
                    } else {
                        mappingActive = true;
                        mappingAwaitingRelease = false;
                        mappingIndex = 0;
                        pendingControllerBindings = controllerBindings;
                        inputMessageFrames = 0;
                        SDL_Log("Controller mapping started by Alt+Shift+1.");
                    }
                } else if (mappingActive && event.type == SDL_KEYDOWN &&
                           !event.key.repeat && event.key.keysym.sym == SDLK_F10) {
                    mappingActive = false;
                    inputMessage = "Configuracion cancelada.";
                    inputMessageFrames = 180;
                } else if ((event.type == SDL_CONTROLLERDEVICEADDED ||
                            event.type == SDL_JOYDEVICEADDED) && !joystick) {
                    openFirstController(controller, joystick);
                } else if ((event.type == SDL_CONTROLLERDEVICEREMOVED ||
                            event.type == SDL_JOYDEVICEREMOVED) && joystick &&
                           SDL_JoystickInstanceID(joystick) ==
                                   (event.type == SDL_CONTROLLERDEVICEREMOVED
                                            ? event.cdevice.which : event.jdevice.which)) {
                    closeController(controller, joystick);
                    openFirstController(controller, joystick);
                    if (mappingActive) {
                        mappingActive = false;
                        inputMessage = "Mando desconectado; configuracion cancelada.";
                        inputMessageFrames = 180;
                    }
                } else if (mappingActive && !mappingAwaitingRelease && joystick &&
                           event.type == SDL_JOYBUTTONDOWN &&
                           SDL_JoystickInstanceID(joystick) == event.jbutton.which) {
                    pendingControllerBindings[mappingIndex] = {
                            ControllerInputType::JoystickButton, event.jbutton.button, 0
                    };
                    mappingAwaitingRelease = true;
                    mappingReleaseUsesController = false;
                    mappingReleaseType = ControllerInputType::JoystickButton;
                    mappingReleaseIndex = event.jbutton.button;
                    ++mappingIndex;
                } else if (mappingActive && !mappingAwaitingRelease && joystick &&
                           event.type == SDL_JOYAXISMOTION &&
                           SDL_JoystickInstanceID(joystick) == event.jaxis.which &&
                           (!controller ||
                            !isGameControllerAxisMappedToJoystick(
                                    controller, event.jaxis.axis)) &&
                           (event.jaxis.value > mappingAxisActivationThreshold ||
                            event.jaxis.value < -mappingAxisActivationThreshold)) {
                    pendingControllerBindings[mappingIndex] = {
                            ControllerInputType::JoystickAxis, event.jaxis.axis,
                            event.jaxis.value > 0 ? 1 : -1
                    };
                    mappingAwaitingRelease = true;
                    mappingReleaseUsesController = false;
                    mappingReleaseType = ControllerInputType::JoystickAxis;
                    mappingReleaseIndex = event.jaxis.axis;
                    ++mappingIndex;
                } else if (mappingActive && !mappingAwaitingRelease && joystick &&
                           event.type == SDL_JOYHATMOTION &&
                           SDL_JoystickInstanceID(joystick) == event.jhat.which) {
                    const Uint8 directions[] = {
                            SDL_HAT_UP, SDL_HAT_DOWN, SDL_HAT_LEFT, SDL_HAT_RIGHT
                    };
                    for (const Uint8 direction : directions) {
                        if (event.jhat.value & direction) {
                            pendingControllerBindings[mappingIndex] = {
                                    ControllerInputType::Hat, event.jhat.hat, direction
                            };
                            mappingAwaitingRelease = true;
                            mappingReleaseUsesController = false;
                            mappingReleaseType = ControllerInputType::Hat;
                            mappingReleaseIndex = event.jhat.hat;
                            ++mappingIndex;
                            break;
                        }
                    }
                } else if (mappingActive && !mappingAwaitingRelease && controller &&
                           event.type == SDL_CONTROLLERBUTTONDOWN &&
                           SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller)) ==
                                   event.cbutton.which) {
                    pendingControllerBindings[mappingIndex] = {
                            ControllerInputType::Button, event.cbutton.button, 0
                    };
                    mappingAwaitingRelease = true;
                    mappingReleaseUsesController = true;
                    mappingReleaseType = ControllerInputType::Button;
                    mappingReleaseIndex = event.cbutton.button;
                    ++mappingIndex;
                } else if (mappingActive && !mappingAwaitingRelease && controller &&
                           event.type == SDL_CONTROLLERAXISMOTION &&
                           SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller)) ==
                                   event.caxis.which) {
                    const bool triggerAxis =
                            event.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT ||
                            event.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT;
                    const int threshold = triggerAxis
                            ? mappingTriggerActivationThreshold
                            : mappingAxisActivationThreshold;
                    if (event.caxis.value > threshold || event.caxis.value < -threshold) {
                        pendingControllerBindings[mappingIndex] = {
                                ControllerInputType::Axis, event.caxis.axis,
                                event.caxis.value > 0 ? 1 : -1
                        };
                        mappingAwaitingRelease = true;
                        mappingReleaseUsesController = true;
                        mappingReleaseType = ControllerInputType::Axis;
                        mappingReleaseIndex = event.caxis.axis;
                        ++mappingIndex;
                    }
                } else if (mappingActive && !mappingAwaitingRelease &&
                           event.type == SDL_KEYDOWN && !event.key.repeat &&
                           event.key.keysym.scancode != SDL_SCANCODE_UNKNOWN) {
                    pendingControllerBindings[mappingIndex] = {
                            ControllerInputType::Key, event.key.keysym.scancode, 0
                    };
                    mappingAwaitingRelease = true;
                    mappingReleaseUsesController = false;
                    mappingReleaseType = ControllerInputType::Key;
                    mappingReleaseIndex = event.key.keysym.scancode;
                    ++mappingIndex;
                }

                if (mappingActive && mappingIndex >= controllerControlCount) {
                    mappingActive = false;
                    if (saveControllerBindings(settingsPath, pendingControllerBindings)) {
                        controllerBindings = pendingControllerBindings;
                        inputMessage = "Configuracion del mando guardada.";
                        inputMessageFrames = 180;
                        SDL_Log("Controller mapping saved.");
                    } else {
                        inputMessage = "No se pudo guardar la configuracion.";
                        inputMessageFrames = 180;
                        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                                     "Failed to save controller mapping to %s.",
                                     inputConfigPath.c_str());
                    }
                }
            }

            {
                std::lock_guard<std::mutex> lock(pendingNetplayMessagesMutex);
                while (!pendingNetplayMessages.empty()) {
                    appendConsoleLine(netplayConsoleLines,
                                      std::move(pendingNetplayMessages.front()));
                    pendingNetplayMessages.pop_front();
                    if (!netplayConsoleInputActive) {
                        if (!netplayConsoleVisible)
                            netplayConsoleAutoOpened = true;
                        netplayConsoleVisible = true;
                        if (netplayConsoleAutoOpened)
                            netplayConsoleAutoCloseAt = SDL_GetTicks64() + 5000;
                    }
                }
            }

            if (netplayConsoleAutoOpened && !netplayConsoleInputActive &&
                    SDL_GetTicks64() >= netplayConsoleAutoCloseAt) {
                netplayConsoleVisible = false;
                netplayConsoleAutoOpened = false;
                netplayConsoleAutoCloseAt = 0;
                netplayConsoleScrollOffset = 0;
            }

            if (!running.load())
                break;

            for (uint32_t portIndex = 1;
                 portIndex < Mednafen::MDFNGameInfo->PortInfo.size(); ++portIndex) {
                const auto& port = Mednafen::MDFNGameInfo->PortInfo[portIndex];
                bool defaultDeviceFound = false;
                for (uint32_t deviceIndex = 0; deviceIndex < port.DeviceInfo.size(); ++deviceIndex) {
                    if (port.DefaultDevice &&
                        std::strcmp(port.DeviceInfo[deviceIndex].ShortName, port.DefaultDevice) == 0) {
                        Mednafen::MDFNI_SetInput(portIndex, deviceIndex);
                        defaultDeviceFound = true;
                        break;
                    }
                }
                if (!defaultDeviceFound) {
                    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                                 "Default input device '%s' was not found for port %s.",
                                 port.DefaultDevice ? port.DefaultDevice : "(null)",
                                 port.ShortName);
                    running = false;
                    break;
                }
            }
            if (!running.load())
                break;

            std::fill(lineWidths.begin(), lineWidths.end(), surface.w);
            Mednafen::EmulateSpecStruct spec;
            spec.surface = &surface;
            spec.LineWidths = lineWidths.data();
            spec.SoundRate = disableAudio ? 0 : obtained.freq;
            spec.SoundBuf = disableAudio ? nullptr : soundBuffer.data();
            spec.SoundBufMaxSize = disableAudio ? 0 : soundBufferFrames;
            spec.SoundVolume = 1.0;

            uint8_t* inputData = nullptr;
            const Mednafen::InputDeviceInfoStruct* gamepad = nullptr;
            uint32_t gamepadIndex = 0;
            for (const auto& port : Mednafen::MDFNGameInfo->PortInfo) {
                for (uint32_t index = 0; index < port.DeviceInfo.size(); ++index) {
                    if (std::strcmp(port.DeviceInfo[index].ShortName, "gamepad") == 0) {
                        gamepad = &port.DeviceInfo[index];
                        gamepadIndex = index;
                        break;
                    }
                }
                if (gamepad)
                    break;
            }
            if (gamepad) {
                inputData = Mednafen::MDFNI_SetInput(0, gamepadIndex);
                if (mappingActive)
                    std::memset(inputData, 0, gamepad->IDII.InputByteSize);
                else
                    updateController(controller, inputData, joystick, *gamepad,
                                     SDL_GetKeyboardState(nullptr), controllerBindings);
            }

            if (frameNumber < 3)
                SDL_Log("PSX frame %u: starting emulation.", frameNumber);
            Mednafen::MDFNI_Emulate(&spec);
            if (frameNumber < 3) {
                SDL_Log("PSX frame %u: display rect %d,%d %dx%d; sound frames %d.",
                        frameNumber, spec.DisplayRect.x, spec.DisplayRect.y,
                        spec.DisplayRect.w, spec.DisplayRect.h, spec.SoundBufSize);
            }
            if (!disableAudio && spec.SoundBufSize > 0) {
                if (spec.SoundBufSize > soundBufferFrames) {
                    showError("PSX core produced more audio than the output buffer can hold.");
                    break;
                }
                const uint32_t maxQueuedBytes = static_cast<uint32_t>(
                        obtained.freq * soundChannels * sizeof(int16_t) / 10);
                if (!netplayActive.load()) {
                    while (running.load() &&
                            SDL_GetQueuedAudioSize(audioDevice) > maxQueuedBytes)
                        SDL_Delay(1);
                }
                const size_t audioSamples = static_cast<size_t>(spec.SoundBufSize) *
                        static_cast<size_t>(soundChannels);
                const int16_t* outputBuffer = soundBuffer.data();
                if (audioDelayFrames > 0) {
                    delayedSound.insert(delayedSound.end(), soundBuffer.begin(),
                                        soundBuffer.begin() + audioSamples);
                    std::fill_n(delayedSoundBuffer.begin(), audioSamples, 0);
                    const size_t retainedSamples = audioDelayFrames *
                            static_cast<size_t>(soundChannels);
                    const size_t availableSamples = delayedSound.size() > retainedSamples
                            ? delayedSound.size() - retainedSamples : 0;
                    const size_t samplesToOutput = std::min(audioSamples, availableSamples);
                    for (size_t sample = 0; sample < samplesToOutput; ++sample) {
                        delayedSoundBuffer[sample] = delayedSound.front();
                        delayedSound.pop_front();
                    }
                    outputBuffer = delayedSoundBuffer.data();
                }
                const uint32_t audioBytes = static_cast<uint32_t>(
                        audioSamples * sizeof(int16_t));
                if (SDL_QueueAudio(audioDevice, outputBuffer, audioBytes) < 0) {
                    showError(SDL_GetError());
                    break;
                }
            }

            if (spec.DisplayRect.h > 0) {
                const bool variableLineWidths = lineWidths[0] != ~0;
                int frameWidth = spec.DisplayRect.w;
                bool invalidLineWidth = false;
                if (variableLineWidths) {
                    frameWidth = 0;
                    for (int y = 0; y < spec.DisplayRect.h; ++y) {
                        const int lineWidth = lineWidths[spec.DisplayRect.y + y];
                        if (lineWidth <= 0 || lineWidth > surface.w - spec.DisplayRect.x) {
                            invalidLineWidth = true;
                            break;
                        }
                        frameWidth = std::max(frameWidth, lineWidth);
                    }
                }

                if (invalidLineWidth || frameWidth <= 0 ||
                        spec.DisplayRect.x < 0 || spec.DisplayRect.y < 0 ||
                        spec.DisplayRect.x + frameWidth > surface.w ||
                        spec.DisplayRect.y + spec.DisplayRect.h > surface.h) {
                    showError("El núcleo PSX devolvió dimensiones de imagen no válidas.");
                    break;
                }

                std::string message;
                if (mappingActive) {
                    message = mappingAwaitingRelease
                            ? "Suelta el mando y pulsa: "
                            : "Pulsa en el mando: ";
                    message += controllerControlLabels[mappingIndex];
                    message += " (F10 cancela)";
                } else if (inputMessageFrames) {
                    message = inputMessage;
                    --inputMessageFrames;
                }
                if (!message.empty() && frameWidth > 40 && spec.DisplayRect.h >= 24)
                    drawInputMessage(surface, spec.DisplayRect.x, spec.DisplayRect.y,
                                     frameWidth, message);
                if (netplayConsoleVisible)
                    drawNetplayConsole(surface, spec.DisplayRect.x, spec.DisplayRect.y,
                                       frameWidth, spec.DisplayRect.h, netplayConsoleLines,
                                       netplayCommand, netplayConsoleInputActive,
                                       netplayConsoleScrollOffset);

                videoFrame.assign(static_cast<size_t>(frameWidth) * spec.DisplayRect.h,
                                  blackPixel);
                for (int y = 0; y < spec.DisplayRect.h; ++y) {
                    const int lineWidth = variableLineWidths
                            ? lineWidths[spec.DisplayRect.y + y]
                            : frameWidth;
                    const uint32_t* sourcePixels = surface.pixels +
                            (spec.DisplayRect.y + y) * surface.pitchinpix + spec.DisplayRect.x;
                    std::copy_n(sourcePixels, lineWidth,
                                videoFrame.data() + static_cast<size_t>(y) * frameWidth);
                }

                SDL_Rect source = {0, 0, frameWidth, spec.DisplayRect.h};
                if (SDL_UpdateTexture(texture, &source, videoFrame.data(),
                                      frameWidth * static_cast<int>(sizeof(uint32_t))) < 0) {
                    showError(SDL_GetError());
                    break;
                }
                if (frameNumber < 3)
                    SDL_Log("PSX frame %u: texture upload complete.", frameNumber);
                SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
                SDL_RenderClear(renderer);
                SDL_RenderCopy(renderer, texture, &source, nullptr);
                SDL_RenderPresent(renderer);
                if (frameNumber < 3)
                    SDL_Log("PSX frame %u: render present complete.", frameNumber);
            }

            ++frameNumber;
        }
    } catch (const std::exception& exception) {
        showError(exception.what());
    }

cleanup:
    running.store(false);
    if (settingsReady && !saveControllerBindings(settingsPath, controllerBindings)) {
        showError("No se pudo guardar la configuración del mando en el archivo CFG activo.");
    }
    SDL_StopTextInput();
    closeController(controller, joystick);
    if (audioDevice)
        SDL_CloseAudioDevice(audioDevice);
    if (texture)
        SDL_DestroyTexture(texture);
    if (gameLoaded)
        Mednafen::MDFNI_CloseGame();
    if (coreInitialized)
        Mednafen::MDFNI_Kill();
    if (preferencePath)
        SDL_free(preferencePath);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
