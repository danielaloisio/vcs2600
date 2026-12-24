#include "demo_rom.hpp"
#include "palette.hpp"
#include "vcs.hpp"
#include <SDL2/SDL.h>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

namespace {

std::vector<std::uint8_t> readFile(const std::string &path) {
  std::ifstream f(path, std::ios::binary | std::ios::ate);
  if (!f)
    throw std::runtime_error("could not open " + path);
  const auto size = f.tellg();
  if (size < 0 || size > 70000)
    throw std::runtime_error("file too large for a 2600 ROM");
  std::vector<std::uint8_t> data(static_cast<std::size_t>(size));
  f.seekg(0);
  if (!f.read(reinterpret_cast<char *>(data.data()), size))
    throw std::runtime_error("error reading " + path);
  return data;
}

class App {
public:
  App() {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0)
      fail("SDL_Init");
    window_ = SDL_CreateWindow("vcs2600", SDL_WINDOWPOS_CENTERED,
                               SDL_WINDOWPOS_CENTERED, 960, 720,
                               SDL_WINDOW_RESIZABLE);
    if (!window_)
      fail("SDL_CreateWindow");
    renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_PRESENTVSYNC);
    if (!renderer_)
      renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer_)
      fail("SDL_CreateRenderer");
    SDL_RenderSetLogicalSize(renderer_, 960, 720); // always 4:3

    // Sound and controllers are optional: the emulator runs fine without them
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) == 0) {
      SDL_AudioSpec want{};
      want.freq = Vcs::kAudioRate;
      want.format = AUDIO_F32SYS;
      want.channels = 1;
      want.samples = 512;
      audio_ = SDL_OpenAudioDevice(nullptr, 0, &want, nullptr, 0);
      if (audio_)
        SDL_PauseAudioDevice(audio_, 0);
    }
    if (!audio_)
      std::fprintf(stderr, "Warning: no audio (%s)\n", SDL_GetError());
    SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER);
  }
  ~App() { cleanup(); }
  App(const App &) = delete;
  App &operator=(const App &) = delete;

  void loadRom(std::vector<std::uint8_t> rom, const std::string &name) {
    auto next = std::make_unique<Vcs>(
        std::move(rom)); // throws if invalid; the current game keeps running
    if (vcs_)
      next->input = vcs_->input;
    for (int i = 0; i < 12; i++)
      next->runFrame(); // detect NTSC or PAL
    pal_ = next->lines > 290;
    next->power();
    vcs_ = std::move(next);
    saved_.reset();
    name_ = name;
    hasPrev_ = false;
    if (audio_)
      SDL_ClearQueuedAudio(audio_);
    if (texture_)
      SDL_DestroyTexture(texture_);
    texture_ =
        SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ARGB8888,
                          SDL_TEXTUREACCESS_STREAMING, Vcs::kWidth, height());
    if (!texture_)
      fail("SDL_CreateTexture");
    title();
  }

  void loadPath(const std::string &path) {
    const auto slash = path.find_last_of("/\\");
    loadRom(readFile(path),
            slash == std::string::npos ? path : path.substr(slash + 1));
  }

  void run(int maxFrames, const char *screenshot) {
    const double freq = double(SDL_GetPerformanceFrequency());
    double last = SDL_GetPerformanceCounter() / freq, acc = 0;
    int shown = 0;
    while (!quit_) {
      SDL_Event e;
      while (SDL_PollEvent(&e))
        event(e);
      pollInput();
      const double now = SDL_GetPerformanceCounter() / freq,
                   step = pal_ ? 1 / 50.0 : 1 / 60.0;
      acc += std::min(now - last, 0.1);
      last = now;
      if (paused_)
        acc = 0;
      int ran = 0;
      while (acc >= step - 0.001 && ran < 3) {
        acc -= step;
        vcs_->runFrame();
        compose();
        ran++;
        shown++;
      }
      if (ran == 3)
        acc = 0;
      sound();
      SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
      SDL_RenderClear(renderer_);
      SDL_RenderCopy(renderer_, texture_, nullptr, nullptr);
      if (maxFrames && shown >= maxFrames) {
        if (screenshot)
          capture(screenshot);
        quit_ = true;
      }
      SDL_RenderPresent(renderer_);
      if (!ran)
        SDL_Delay(1);
    }
  }

private:
  SDL_Window *window_ = nullptr;
  SDL_Renderer *renderer_ = nullptr;
  SDL_Texture *texture_ = nullptr;
  SDL_AudioDeviceID audio_ = 0;
  SDL_GameController *pad_ = nullptr;
  std::unique_ptr<Vcs> vcs_;
  std::optional<Vcs::Snapshot> saved_;
  std::string name_;
  bool quit_ = false, paused_ = false, muted_ = false, pal_ = false,
       blend_ = true, hasPrev_ = false;
  double paddle_ = 0.5;
  float dc_ = 0, low_ = 0;
  std::array<std::uint32_t, 128> colors_[2] = {makePalette(false),
                                               makePalette(true)};
  Vcs::Frame prev_{};

  int top() const { return pal_ ? 36 : 28; }
  int height() const { return pal_ ? 240 : 216; }

  void cleanup() {
    if (pad_)
      SDL_GameControllerClose(pad_);
    if (audio_)
      SDL_CloseAudioDevice(audio_);
    if (texture_)
      SDL_DestroyTexture(texture_);
    if (renderer_)
      SDL_DestroyRenderer(renderer_);
    if (window_)
      SDL_DestroyWindow(window_);
    SDL_Quit();
  }
  [[noreturn]] void fail(const char *what) {
    throw std::runtime_error(std::string(what) + ": " + SDL_GetError());
  }

  void title() {
    std::string t =
        name_ + " [" + vcs_->cart.name() + (pal_ ? ", PAL]" : ", NTSC]");
    if (paused_)
      t += " (paused)";
    if (vcs_->input.paddleMode)
      t += " (paddle)";
    SDL_SetWindowTitle(window_, t.c_str());
  }

  // Converts the frame to colors; blending with the previous one reduces
  // flicker
  void compose() {
    void *pixels;
    int pitch;
    if (SDL_LockTexture(texture_, nullptr, &pixels, &pitch) != 0)
      return;
    const auto &pal = colors_[pal_];
    const int mask = vcs_->input.switches & Vcs::Color ? 0xFF : 0x0F;
    for (int y = 0; y < height(); y++) {
      auto *row = reinterpret_cast<std::uint32_t *>(
          static_cast<std::uint8_t *>(pixels) + y * pitch);
      for (int x = 0; x < Vcs::kWidth; x++) {
        const int at = (top() + y) * Vcs::kWidth + x;
        std::uint32_t c = pal[(vcs_->frame[at] & mask) >> 1];
        if (blend_ && hasPrev_) {
          const std::uint32_t p = pal[(prev_[at] & mask) >> 1];
          c = 0xFF000000u | ((c & p & 0xFFFFFF) + (((c ^ p) & 0xFEFEFE) >> 1));
        }
        row[x] = c;
      }
    }
    SDL_UnlockTexture(texture_);
    prev_ = vcs_->frame;
    hasPrev_ = true;
  }

  void sound() {
    auto &q = vcs_->audioOut;
    for (float &v : q) { // remove DC offset and smooth
      dc_ += (v - dc_) * 0.002f;
      low_ += (v - dc_ - low_) * 0.6f;
      v = low_ * 0.6f;
    }
    // cap latency at about 100 ms
    if (audio_ && !muted_ && !q.empty() &&
        SDL_GetQueuedAudioSize(audio_) < 3200 * sizeof(float))
      SDL_QueueAudio(audio_, q.data(), Uint32(q.size() * sizeof(float)));
    q.clear();
  }

  void event(const SDL_Event &e) {
    switch (e.type) {
    case SDL_QUIT:
      quit_ = true;
      break;
    case SDL_DROPFILE: {
      const std::string path = e.drop.file;
      SDL_free(e.drop.file);
      try {
        loadPath(path);
      } catch (const std::exception &ex) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "ROM not loaded",
                                 ex.what(), window_);
      }
      break;
    }
    case SDL_CONTROLLERDEVICEADDED:
      if (!pad_)
        pad_ = SDL_GameControllerOpen(e.cdevice.which);
      break;
    case SDL_CONTROLLERDEVICEREMOVED:
      if (pad_ && e.cdevice.which == SDL_JoystickInstanceID(
                                         SDL_GameControllerGetJoystick(pad_))) {
        SDL_GameControllerClose(pad_);
        pad_ = nullptr;
      }
      break;
    case SDL_MOUSEMOTION:
      paddle_ = std::clamp(1.0 - e.motion.x / 960.0, 0.0, 1.0);
      break;
    case SDL_KEYDOWN:
      if (!e.key.repeat)
        key(e.key.keysym.sym);
      break;
    default:
      break;
    }
  }

  void key(SDL_Keycode k) {
    switch (k) {
    case SDLK_ESCAPE:
      quit_ = true;
      break;
    case SDLK_p:
      paused_ = !paused_;
      title();
      break;
    case SDLK_m:
      muted_ = !muted_;
      if (audio_)
        SDL_ClearQueuedAudio(audio_);
      break;
    case SDLK_F3:
      vcs_->input.paddleMode = !vcs_->input.paddleMode;
      title();
      break;
    case SDLK_F4:
      vcs_->input.switches ^= Vcs::Color;
      break;
    case SDLK_F5:
      saved_ = vcs_->save();
      break;
    case SDLK_F6:
      vcs_->input.switches ^= Vcs::DiffA;
      break;
    case SDLK_F7:
      vcs_->input.switches ^= Vcs::DiffB;
      break;
    case SDLK_F8:
      blend_ = !blend_;
      break;
    case SDLK_F9:
      if (saved_) {
        vcs_->load(*saved_);
        hasPrev_ = false;
      }
      break;
    case SDLK_F10:
      vcs_->power();
      break;
    case SDLK_F11: {
      const bool full =
          SDL_GetWindowFlags(window_) & SDL_WINDOW_FULLSCREEN_DESKTOP;
      SDL_SetWindowFullscreen(window_,
                              full ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
      break;
    }
    default:
      break;
    }
  }

  void pollInput() {
    const Uint8 *k = SDL_GetKeyboardState(nullptr);
    auto btn = [&](SDL_GameControllerButton b) {
      return pad_ && SDL_GameControllerGetButton(pad_, b);
    };
    auto axis = [&](SDL_GameControllerAxis a) {
      return pad_ ? SDL_GameControllerGetAxis(pad_, a) : Sint16(0);
    };
    const int ax = axis(SDL_CONTROLLER_AXIS_LEFTX),
              ay = axis(SDL_CONTROLLER_AXIS_LEFTY);
    auto &in = vcs_->input;

    int j = 0xFF;
    if (k[SDL_SCANCODE_RIGHT] || ax > 13000 ||
        btn(SDL_CONTROLLER_BUTTON_DPAD_RIGHT))
      j &= ~0x80;
    if (k[SDL_SCANCODE_LEFT] || ax < -13000 ||
        btn(SDL_CONTROLLER_BUTTON_DPAD_LEFT))
      j &= ~0x40;
    if (k[SDL_SCANCODE_DOWN] || ay > 13000 ||
        btn(SDL_CONTROLLER_BUTTON_DPAD_DOWN))
      j &= ~0x20;
    if (k[SDL_SCANCODE_UP] || ay < -13000 || btn(SDL_CONTROLLER_BUTTON_DPAD_UP))
      j &= ~0x10;
    if (k[SDL_SCANCODE_D])
      j &= ~0x08; // player 2
    if (k[SDL_SCANCODE_A])
      j &= ~0x04;
    if (k[SDL_SCANCODE_S])
      j &= ~0x02;
    if (k[SDL_SCANCODE_W])
      j &= ~0x01;
    in.joystick = std::uint8_t(j);
    in.fire[0] = k[SDL_SCANCODE_SPACE] || btn(SDL_CONTROLLER_BUTTON_A) ||
                 btn(SDL_CONTROLLER_BUTTON_B) ||
                 (in.paddleMode &&
                  (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK));
    in.fire[1] = k[SDL_SCANCODE_LCTRL];
    in.paddle = paddle_;
    in.setSwitch(Vcs::Select,
                 k[SDL_SCANCODE_F1] || btn(SDL_CONTROLLER_BUTTON_BACK));
    in.setSwitch(Vcs::Reset,
                 k[SDL_SCANCODE_F2] || btn(SDL_CONTROLLER_BUTTON_START));
  }

  void capture(const char *path) {
    int w, h;
    SDL_GetRendererOutputSize(renderer_, &w, &h);
    SDL_Surface *s =
        SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!s)
      return;
    if (SDL_RenderReadPixels(renderer_, nullptr, s->format->format, s->pixels,
                             s->pitch) == 0)
      SDL_SaveBMP(s, path);
    SDL_FreeSurface(s);
  }
};

} // namespace

int main(int argc, char **argv) {
  std::string rom;
  const char *shot = nullptr;
  int frames = 0;
  for (int i = 1; i < argc; i++) {
    const std::string a = argv[i];
    if (a == "--help" || a == "-h") {
      std::puts("usage: vcs2600 [rom.bin|rom.a26] [--frames N] [--screenshot "
                "file.bmp]\n"
                "Without a ROM, starts Chuva de Meteoros. You can also drag a "
                "ROM onto the window.");
      return 0;
    }
    if (a == "--frames" && i + 1 < argc)
      frames = std::atoi(argv[++i]);
    else if (a == "--screenshot" && i + 1 < argc)
      shot = argv[++i];
    else
      rom = a;
  }
  if (shot && !frames)
    frames = 60;
  try {
    auto app = std::make_unique<App>();
    if (rom.empty())
      app->loadRom({std::begin(kDemoRom), std::end(kDemoRom)},
                   "Chuva de Meteoros");
    else
      app->loadPath(rom);
    app->run(frames, shot);
  } catch (const std::exception &e) {
    std::fprintf(stderr, "Error: %s\n", e.what());
    return 1;
  }
  return 0;
}
