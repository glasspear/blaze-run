/**
 ******************************************************************************
 * @file    main.cpp
 * @brief   Blaze Run LVGL PC simulator (supports --scale and --capture-dir).
 ******************************************************************************
 */

#include <SDL.h>

#include <charconv>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "SDK/Kernel/KernelProviderGUI.hpp"
#include "SDK/Kernel/KernelProviderService.hpp"
#include "SDK/Port/LVGL/LvglPort.hpp"
#include "SDK/Simulator/App/AppMessageCore.hpp"
#include "SDK/Simulator/App/KernelMessageDispatcher.hpp"
#include "SDK/Simulator/Kernel/Kernel.hpp"
#include "SDK/Simulator/Kernel/Mock/Backlight.hpp"
#include "SDK/Simulator/Kernel/Mock/Buzzer.hpp"
#include "SDK/Simulator/Kernel/Mock/System.hpp"
#include "SDK/Simulator/Kernel/Mock/Vibro.hpp"
#include "SDK/Simulator/LVGL/LvglHost.hpp"

#include "Service.hpp"

#define LOG_MODULE_PRX      "main"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

extern "C" void una_lvgl_app_init(void);

namespace
{

bool saveFrameBmp(const uint8_t* abgr2222, int width, int height, const std::string& path)
{
    if (!abgr2222 || width <= 0 || height <= 0) {
        return false;
    }

    const uint32_t rowBytes    = static_cast<uint32_t>(width) * 3u;
    const uint32_t padBytes    = (4u - (rowBytes % 4u)) % 4u;
    const uint32_t strideBytes = rowBytes + padBytes;
    const uint32_t pixelBytes  = strideBytes * static_cast<uint32_t>(height);
    const uint32_t fileSize    = 54u + pixelBytes;

    std::vector<uint8_t> bmp(fileSize, 0);

    bmp[0]  = 'B';
    bmp[1]  = 'M';
    bmp[2]  = static_cast<uint8_t>(fileSize & 0xFFu);
    bmp[3]  = static_cast<uint8_t>((fileSize >> 8) & 0xFFu);
    bmp[4]  = static_cast<uint8_t>((fileSize >> 16) & 0xFFu);
    bmp[5]  = static_cast<uint8_t>((fileSize >> 24) & 0xFFu);
    bmp[10] = 54;

    bmp[14] = 40;
    const uint32_t w = static_cast<uint32_t>(width);
    const uint32_t h = static_cast<uint32_t>(height);
    bmp[18] = static_cast<uint8_t>(w & 0xFFu);
    bmp[19] = static_cast<uint8_t>((w >> 8) & 0xFFu);
    bmp[20] = static_cast<uint8_t>((w >> 16) & 0xFFu);
    bmp[21] = static_cast<uint8_t>((w >> 24) & 0xFFu);
    bmp[22] = static_cast<uint8_t>(h & 0xFFu);
    bmp[23] = static_cast<uint8_t>((h >> 8) & 0xFFu);
    bmp[24] = static_cast<uint8_t>((h >> 16) & 0xFFu);
    bmp[25] = static_cast<uint8_t>((h >> 24) & 0xFFu);
    bmp[26] = 1;
    bmp[28] = 24;

    uint8_t* dst = bmp.data() + 54;
    for (int y = height - 1; y >= 0; --y) {
        const uint8_t* srcRow = abgr2222 + static_cast<size_t>(y) * static_cast<size_t>(width);
        uint8_t*       dstRow = dst + static_cast<size_t>(height - 1 - y) * strideBytes;
        for (int x = 0; x < width; ++x) {
            const uint8_t px  = srcRow[x];
            const uint8_t r   = static_cast<uint8_t>((px & 0x03u) * 85u);
            const uint8_t g   = static_cast<uint8_t>(((px >> 2) & 0x03u) * 85u);
            const uint8_t b   = static_cast<uint8_t>(((px >> 4) & 0x03u) * 85u);
            dstRow[x * 3 + 0] = b;
            dstRow[x * 3 + 1] = g;
            dstRow[x * 3 + 2] = r;
        }
    }

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }
    out.write(reinterpret_cast<const char*>(bmp.data()), static_cast<std::streamsize>(bmp.size()));
    return out.good();
}

void pushKeyEvent(Uint32 type, SDL_Keycode sym)
{
    SDL_Event ev{};
    ev.type           = type;
    ev.key.type       = type;
    ev.key.state      = (type == SDL_KEYDOWN) ? SDL_PRESSED : SDL_RELEASED;
    ev.key.keysym.sym = sym;
    SDL_PushEvent(&ev);
}

void clickKey(SDL_Keycode sym)
{
    pushKeyEvent(SDL_KEYDOWN, sym);
    std::this_thread::sleep_for(std::chrono::milliseconds(60));
    pushKeyEvent(SDL_KEYUP, sym);
    std::this_thread::sleep_for(std::chrono::milliseconds(550));
}

void pushQuit()
{
    SDL_Event ev{};
    ev.type = SDL_QUIT;
    SDL_PushEvent(&ev);
}

void runScreenshotDriver(const std::string& captureDir)
{
    const auto capture = [&](const char* filename) {
        const std::string fullPath = captureDir + "/" + filename;
        const bool ok = saveFrameBmp(SDK::LVGL::Port::GetInstance().frame(),
                                     SDK::LVGL::kDisplayWidth,
                                     SDK::LVGL::kDisplayHeight,
                                     fullPath);
        if (ok) {
            std::printf("Captured screenshot: %s\n", fullPath.c_str());
        } else {
            std::fprintf(stderr, "Failed to save screenshot: %s\n", fullPath.c_str());
        }
    };

    // 1. Main menu (wait for simulated GPS fix)
    std::this_thread::sleep_for(std::chrono::milliseconds(4600));
    capture("01_main_menu.bmp");

    // 2. Settings (L1 wraps up to Settings -> R1 enters -> R2 returns -> L2 back to Start)
    clickKey(SDLK_1);
    clickKey(SDLK_3);
    std::this_thread::sleep_for(std::chrono::milliseconds(400));
    capture("06_settings.bmp");
    clickKey(SDLK_4);
    clickKey(SDLK_2);

    // 3. Start run (R1 on Start) -> live Track screen
    clickKey(SDLK_3);
    std::this_thread::sleep_for(std::chrono::milliseconds(4000));
    capture("02_track_live.bmp");

    // 4. Second data face (L2)
    clickKey(SDLK_2);
    std::this_thread::sleep_for(std::chrono::milliseconds(600));
    capture("03_data_screen_2.bmp");

    // 5. Third data face (L2)
    clickKey(SDLK_2);
    std::this_thread::sleep_for(std::chrono::milliseconds(600));
    capture("04_data_screen_3.bmp");

    // 6. Pause / Action menu (R1)
    clickKey(SDLK_3);
    std::this_thread::sleep_for(std::chrono::milliseconds(600));
    capture("05_action_menu.bmp");

    pushQuit();
}

} // namespace

int main(int argc, char** argv)
{
    int         scale = 2;
    std::string captureDir;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help") {
            std::puts("Blaze Run LVGL Simulator\n"
                      "Options: --scale N (1..6, default 2)  --capture-dir DIR\n"
                      "Keys: 1=L1  2=L2  3=R1  4=R2  Esc=Quit");
            return 0;
        }
        if (arg == "--scale" && i + 1 < argc) {
            const std::string val    = argv[++i];
            int               parsed = 0;
            const auto        res    = std::from_chars(val.data(), val.data() + val.size(), parsed);
            if (res.ec != std::errc{} || res.ptr != val.data() + val.size() || parsed < 1 || parsed > 6) {
                std::fprintf(stderr, "Invalid --scale value (expected 1..6)\n");
                return 2;
            }
            scale = parsed;
        } else if (arg == "--capture-dir" && i + 1 < argc) {
            captureDir = argv[++i];
        } else {
            std::fprintf(stderr, "Unknown option: %s (use --help)\n", arg.c_str());
            return 2;
        }
    }

    SDK::Simulator::Mock::SystemService serviceSystem;
    SDK::Simulator::Kernel              serviceKernel("service");
    SDK::Simulator::Mock::SystemGUI     guiSystem;
    SDK::Simulator::Kernel              guiKernel("gui");

    SDK::App::MessageCore  appMessageCore;
    SDK::App::DualAppComm& appComm = appMessageCore.getAppComm();

    serviceKernel.setIAppComm(appComm.getServiceComm());
    serviceKernel.setISystem(&serviceSystem);
    guiKernel.setIAppComm(appComm.getGuiComm());
    guiKernel.setISystem(&guiSystem);
    SDK::Simulator::KernelHolder::Create(guiKernel);

    Logger_init(serviceKernel.getKernel().log);
    SDK::KernelProviderService::CreateInstance(&serviceKernel.getKernel());
    SDK::KernelProviderGUI::CreateInstance(&guiKernel.getKernel());

    Service service(SDK::KernelProviderService::GetInstance().getKernel());

    SDK::Simulator::Mock::Backlight   backlight;
    SDK::Simulator::Mock::Buzzer      buzzer;
    SDK::Simulator::Mock::Vibro       vibro;
    SDK::App::KernelMessageDispatcher dispatcher(appComm, appComm.getMsgManager(), vibro, backlight, buzzer);

    SDK::Simulator::LvglHost::Options options;
    options.title = "Blaze Run";
    options.scale = scale;
    SDK::Simulator::LvglHost host(appComm, serviceKernel.getKernel(), options);
    if (!host.init()) {
        return 1;
    }

    std::thread serviceThread(&Service::run, &service);
    std::thread dispatcherThread(&SDK::App::KernelMessageDispatcher::run, &dispatcher);

    SDK::LVGL::Port& port = SDK::LVGL::Port::GetInstance();
    port.init();
    una_lvgl_app_init();

    host.start();
    std::thread captureThread;
    if (!captureDir.empty()) {
        captureThread = std::thread(&runScreenshotDriver, captureDir);
    }
    host.run();
    if (captureThread.joinable()) {
        captureThread.join();
    }
    host.shutdown();

    serviceThread.join();
    dispatcherThread.join();

    LOG_INFO("Simulator finished\n");
    return 0;
}
