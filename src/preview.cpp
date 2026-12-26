#include "mathanim/scene.hpp"

#include <algorithm>
#include <cstdio>

#if MATHANIM_ENABLE_SDL2
#  include <SDL.h>
#endif

namespace mathanim {

bool Scene::preview_available() {
#if MATHANIM_ENABLE_SDL2
    return true;
#else
    return false;
#endif
}

bool Scene::render_preview() {
#if MATHANIM_ENABLE_SDL2
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        std::fprintf(stderr, "mathanim preview: SDL_Init failed: %s\n", SDL_GetError());
        return false;
    }
    SDL_Window* win = SDL_CreateWindow("mathanim", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       canvas_.width(), canvas_.height(),
                                       SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!win) {
        std::fprintf(stderr, "mathanim preview: SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return false;
    }
    SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) {
        std::fprintf(stderr, "mathanim preview: SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(win);
        SDL_Quit();
        return false;
    }
    SDL_Texture* tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING,
                                         canvas_.width(), canvas_.height());
    if (!tex) {
        std::fprintf(stderr, "mathanim preview: SDL_CreateTexture failed: %s\n", SDL_GetError());
        SDL_DestroyRenderer(ren);
        SDL_DestroyWindow(win);
        SDL_Quit();
        return false;
    }

    const double total = duration();
    const double frame_dt = 1.0 / static_cast<double>(std::max(1, fps_));
    double t = 0.0;
    bool paused = false;
    bool quit = false;
    bool dragging = false;
    Uint32 last = SDL_GetTicks();
    render_current_frame(t);

    while (!quit) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            switch (ev.type) {
                case SDL_QUIT:
                    quit = true;
                    break;
                case SDL_KEYDOWN:
                case SDL_KEYUP: {
                    const bool down = ev.type == SDL_KEYDOWN;
                    const SDL_Keycode key = ev.key.keysym.sym;
                    const char* name = SDL_GetKeyName(key);
                    if (key_callback_) key_callback_(name ? name : "", down);
                    if (!down) break;
                    if (key == SDLK_ESCAPE) quit = true;
                    else if (key == SDLK_SPACE) paused = !paused;
                    else if (key == SDLK_LEFT) {
                        paused = true;
                        t = std::max(0.0, t - frame_dt);
                    } else if (key == SDLK_RIGHT) {
                        paused = true;
                        t = std::min(total, t + frame_dt);
                    } else if (key == SDLK_HOME) {
                        paused = true;
                        t = 0.0;
                    } else if (key == SDLK_END) {
                        paused = true;
                        t = total;
                    }
                    break;
                }
                case SDL_MOUSEBUTTONDOWN:
                case SDL_MOUSEBUTTONUP: {
                    const bool down = ev.type == SDL_MOUSEBUTTONDOWN;
                    if (mouse_callback_) mouse_callback_(static_cast<float>(ev.button.x),
                                                         static_cast<float>(ev.button.y),
                                                         static_cast<int>(ev.button.button), down);
                    if (ev.button.button == SDL_BUTTON_LEFT) dragging = down;
                    break;
                }
                case SDL_MOUSEMOTION:
                    if (dragging && total > 0.0 && canvas_.width() > 1) {
                        t = std::clamp(static_cast<double>(ev.motion.x) /
                                           static_cast<double>(canvas_.width() - 1) * total,
                                       0.0, total);
                        paused = true;
                    }
                    break;
                default:
                    break;
            }
        }
        if (quit) break;
        const Uint32 now = SDL_GetTicks();
        if (!paused) {
            t += static_cast<double>(now - last) / 1000.0;
            if (t > total) t = total;
        }
        last = now;
        render_current_frame(t);
        SDL_UpdateTexture(tex, nullptr, canvas_.pixels().data(), canvas_.width() * 4);
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, tex, nullptr, nullptr);
        SDL_RenderPresent(ren);
        SDL_Delay(1);
    }
    SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return true;
#else
    (void)key_callback_;
    (void)mouse_callback_;
    std::fprintf(stderr,
                 "mathanim preview: 本构建未启用 SDL2 实时预览。"
                 "请配置 -DMATHANIM_ENABLE_SDL2=ON 并安装 SDL2（默认关闭以保持零依赖）。\n");
    return false;
#endif
}

InteractiveScene::InteractiveScene(int width, int height, int fps) : Scene(width, height, fps) {}

InteractiveScene& InteractiveScene::on_key(KeyCallback cb) {
    set_key_callback(std::move(cb));
    return *this;
}

InteractiveScene& InteractiveScene::on_mouse(MouseCallback cb) {
    set_mouse_callback(std::move(cb));
    return *this;
}

}  // namespace mathanim
