#include "common.h"
#include "mmu.h"
#include "cpu.h"
#include "ppu.h"
#include "settings.h"
#include "logging.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>

static const int WINDOW_W = 160 * 3;
static const int WINDOW_H = 144 * 3;

static SDL_Window*   g_Window   = nullptr;
static SDL_GLContext g_GLContext = nullptr;
static GLuint         g_Texture   = 0;
static bool          g_Running   = true;

// Hardcoded ROM path - change as needed
static const char* ROM_PATH = "ROMS/Metroid II - Return of Samus (World).gb";

static int MapKey(SDL_Keycode sym) {
    switch (sym) {
        case SDLK_RIGHT: return 0;
        case SDLK_LEFT:  return 1;
        case SDLK_UP:    return 2;
        case SDLK_DOWN:  return 3;
        case SDLK_a:     return 4;
        case SDLK_s:     return 5;
        case SDLK_SPACE: return 6;
        case SDLK_RETURN:return 7;
        default:         return -1;
    }
}

static void RenderScreen(PPU& ppu) {
    glClear(GL_COLOR_BUFFER_BIT);

    glBindTexture(GL_TEXTURE_2D, g_Texture);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0,
        SCREEN_W, SCREEN_H, GL_RGB, GL_UNSIGNED_BYTE, ppu.ScreenData);

    glBegin(GL_QUADS);
    glTexCoord2f(0, 1); glVertex2f(-1, -1);
    glTexCoord2f(1, 1); glVertex2f( 1, -1);
    glTexCoord2f(1, 0); glVertex2f( 1,  1);
    glTexCoord2f(0, 0); glVertex2f(-1,  1);
    glEnd();

    SDL_GL_SwapWindow(g_Window);
}

static bool InitSDL() {
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        Logging::Instance().LogToConsole("SDL_Init failed: %s\n", SDL_GetError());
        return false;
    }

    g_Window = SDL_CreateWindow("gbemu",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        WINDOW_W, WINDOW_H,
        SDL_WINDOW_OPENGL);

    if (!g_Window) {
        Logging::Instance().LogToConsole("SDL_CreateWindow failed: %s\n", SDL_GetError());
        return false;
    }

    g_GLContext = SDL_GL_CreateContext(g_Window);
    if (!g_GLContext) {
        Logging::Instance().LogToConsole("SDL_GL_CreateContext failed: %s\n", SDL_GetError());
        return false;
    }

    glViewport(0, 0, WINDOW_W, WINDOW_H);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glClearColor(0, 0, 0, 1.0);
    glClear(GL_COLOR_BUFFER_BIT);

    glGenTextures(1, &g_Texture);
    glBindTexture(GL_TEXTURE_2D, g_Texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, SCREEN_W, SCREEN_H,
                 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
    glEnable(GL_TEXTURE_2D);
    glDisable(GL_DEPTH_TEST);

    return true;
}

static void ShutdownSDL() {
    if (g_GLContext) SDL_GL_DeleteContext(g_GLContext);
    if (g_Window) SDL_DestroyWindow(g_Window);
    SDL_Quit();
}

static void HandleInput(CPU& cpu, const SDL_Event& event) {
    if (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP) {
        int key = MapKey(event.key.keysym.sym);
        if (key == -1) return;

        if (event.type == SDL_KEYDOWN)
            cpu.KeyPressed(key);
        else
            cpu.KeyReleased(key);
    }
}

int main(int argc, char* argv[]) {
    Settings::Instance().Load();
    Logging::Instance().Log("gbemu starting\n");

    MMU mmu;
    CPU cpu(&mmu);
    PPU ppu(&mmu, &cpu);

    mmu.SetCPU(&cpu);

    mmu.LoadROM(ROM_PATH);
    mmu.Reset();
    cpu.Reset();
    ppu.Reset();

    if (!InitSDL()) {
        Logging::Instance().LogToConsole("Failed to initialize SDL\n");
        return 1;
    }

    const float FPS = 59.73f;
    const float INTERVAL = 1000.0f / FPS;
    const int TARGET_CYCLES = 70221;

    Uint32 lastTime = SDL_GetTicks();
    SDL_Event event;

    while (g_Running) {
        while (SDL_PollEvent(&event)) {
            HandleInput(cpu, event);
            if (event.type == SDL_QUIT)
                g_Running = false;
        }

        Uint32 now = SDL_GetTicks();
        if ((lastTime + (Uint32)INTERVAL) < now) {
            cpu.m_Cycles = 0;

            while (cpu.m_Cycles < TARGET_CYCLES) {
                int before = cpu.m_Cycles;
                cpu.ExecuteNextOpcode();
                int cycles = cpu.m_Cycles - before;

                cpu.UpdateTimers(cycles);
                ppu.Update(cycles);
                cpu.DoInterrupts();
            }

            RenderScreen(ppu);
            lastTime = now;
        }
    }

    ShutdownSDL();
    return 0;
}
