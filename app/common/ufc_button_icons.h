#pragma once
// Button icons shown by the game (1.13). The launcher draws the keys chosen by the player, or the PlayStation buttons,
// and saves them as textures; the Native renderer shows them in place of the game's Xbox icons. Both editions.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif
#ifndef STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#endif
#include <imstb_truetype.h>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
#endif
#include "ufc_library.h"

namespace ufc::button_icons {
enum Kind { Automatic, Keyboard, PlayStation, Xbox, Nintendo };  // Settings::button_icons

// What a part of a texture shows: an index of BindNames, or one of the sticks.
enum : int { A = 0, B = 1, X = 2, Y = 3, LT = 4, RT = 5, LB = 6, RB = 7, L3 = 12, R3 = 13, Back = 22, Start = 23, LeftStick = 100, RightStick, DPad };
struct Icon {
  const char* texture;  // the renderer's name for the game's texture
  int width, height;
  int first, second = -1;  // the second one is on the right half
};
// Found in both editions' files with bancada/texturas-hd/extrair.py (MENOR=16).
constexpr Icon Icons[] = {
    {"026bea83958f1e12_32x32_bc3", 32, 32, RightStick},
    {"1163de9907562c76_64x32_bc3", 64, 32, R3},
    {"18175469add45bfe_64x32_bc3", 64, 32, L3},
    {"22a8406f18dd71b7_32x32_bc3", 32, 32, Y},
    {"2e2ae4f12d46f080_32x32_bc3", 32, 32, X},
    {"2e932fddf055d9e4_32x32_bc3", 32, 32, LeftStick},
    {"31f267c3edf38523_64x32_bc3", 64, 32, LB},
    {"3442fd03538b26f9_32x32_bc3", 32, 32, Y},
    {"36cb200aeae2aa4c_32x32_bc3", 32, 32, LT},
    {"38aaf6347f771076_32x32_bc3", 32, 32, LT},
    {"3d5395af820ef0ac_32x32_bc3", 32, 32, LT},
    {"405767a1cb0e7481_64x32_bc3", 64, 32, Start},
    {"40e0d77c877de6b0_64x32_bc3", 64, 32, RB},
    {"436a663abff23c2d_32x32_bc3", 32, 32, Y},
    {"45f9b8590467b5f4_64x32_bc3", 64, 32, LB},
    {"4c690e027a735bab_32x32_bc3", 32, 32, X},
    {"5099dad9ac61023c_32x32_bc3", 32, 32, RT},
    {"525ef0713d7fd689_64x32_bc3", 64, 32, A, B},
    {"60f39d8416a5bb89_64x32_bc3", 64, 32, RB},
    {"69808b6ab6a8f029_32x32_bc3", 32, 32, X},
    {"6a3dc362a0d628e7_64x32_bc3", 64, 32, LB},
    {"6cd6389c4f6325b5_32x32_bc3", 32, 32, LT},
    {"6ffa3100a26ff0b5_32x32_bc3", 32, 32, Y},
    {"74e3ef75e6390d67_64x32_bc3", 64, 32, R3},
    {"83c3a5f82159a583_64x32_bc3", 64, 32, Start},
    {"840f4be164db59d1_64x32_bc3", 64, 32, A, B},
    {"8591cf42c68ef284_64x32_bc3", 64, 32, RB},
    {"88813568b43becc0_32x32_bc3", 32, 32, RT},
    {"9584c8e0dde1b5c7_64x32_bc3", 64, 32, RB},
    {"97eb6be7990289d1_64x32_bc3", 64, 32, LB},
    {"981e68032a280a2f_32x32_bc3", 32, 32, Y},
    {"9c5d5bc79fc66333_32x32_bc3", 32, 32, RT},
    {"9ff3ecffa77e6d7d_64x32_bc3", 64, 32, RB},
    {"a56a06cc55ab10cd_64x32_bc3", 64, 32, LeftStick},
    {"a9d8bbde771b5c38_64x32_bc3", 64, 32, RB},
    {"b11b6f1ec690ee7f_32x32_bc3", 32, 32, LeftStick},
    {"bb8ac2ee991f2870_32x32_bc3", 32, 32, RightStick},
    {"c082cfc27df7effa_64x32_bc3", 64, 32, RB},
    {"c248020bcaf2fcd1_64x32_bc3", 64, 32, B, A},
    {"d200b585cf02dda1_32x32_bc3", 32, 32, RT},
    {"dd1fee3500035a3f_32x32_bc3", 32, 32, Y},
    {"e27e040e07f16b14_32x32_bc3", 32, 32, RightStick},
    {"e3fc5098cfe972db_64x32_bc3", 64, 32, LB},
    {"e5064f6e35b1cc5d_64x32_bc3", 64, 32, RightStick},
    {"e62eb10e4dff45d0_64x32_bc3", 64, 32, LB},
    {"ef8958ae3aab8c73_32x32_bc3", 32, 32, X},
    {"f2e9fe73a0057a52_32x32_bc3", 32, 32, RightStick},
};

// The icons inside the two fonts the help bars use: a cell of the 256x256 texture (ufc_button_fonts.h).
struct FontIcon { int x, y, width, height, what; };
constexpr FontIcon MenuFont[] = {{1, 3, 28, 31, A}, {31, 3, 28, 31, B}, {61, 3, 28, 31, X}, {91, 3, 28, 31, Y},
    {151, 3, 28, 31, DPad}, {180, 3, 28, 31, LT}, {208, 3, 28, 31, RT}, {1, 39, 44, 32, Start}, {50, 39, 38, 32, Back},
    {92, 39, 41, 32, LB}, {135, 39, 41, 32, RB}, {177, 38, 33, 33, LeftStick}, {211, 38, 33, 33, RightStick},
    {1, 73, 41, 33, L3}, {44, 73, 41, 33, R3}};
constexpr FontIcon OldFont[] = {{1, 3, 28, 31, A}, {31, 3, 28, 31, B}, {61, 3, 28, 31, X}, {91, 3, 28, 31, Y},
    {120, 1, 29, 33, LT}, {149, 1, 29, 33, RT}, {211, 3, 28, 31, DPad}, {2, 39, 46, 32, Back}, {50, 39, 50, 32, Start},
    {101, 39, 49, 32, LB}, {151, 39, 49, 32, RB}, {0, 75, 30, 32, LeftStick}, {30, 75, 30, 32, RightStick},
    {60, 75, 30, 32, L3}, {90, 75, 30, 32, R3}};

// "Press START" on the title screen, a picture and its glow, by Settings::game_language: Reborn's and the Original's.
struct TitlePrompt { const char* text; bool icon_first; const char* pictures[2]; const char* glows[2]; };
constexpr TitlePrompt TitlePrompts[] = {
    {"Press", false, {"f1dcb6e54bdfbb93_232x56_bc3", "05c31079204bc149_230x54_bc3"}, {"026c58fc4df02f95_232x56_bc3", "6e1ba691837a899b_230x54_bc3"}},
    {"Pressione", false, {"5377a183b7021134_232x56_bc3", "52a42dd18862b0e3_230x54_bc3"}, {"47a178a51c482f5a_232x56_bc3", "b39ce84beabd1a9c_230x54_bc3"}},
    {"Pulsa", false, {"3594306b34e4a3db_232x56_bc3", "5a956c79fd4a55ed_230x54_bc3"}, {"dde8109ab85cc254_232x56_bc3", "22ef5fd0e893060f_230x54_bc3"}},
    {"Appuyez sur", false, {"4afce5aeb633baed_232x56_bc3", "6a1ece4987a9fb10_230x54_bc3"}, {"463639dd2a7e4c26_232x56_bc3", "2db9aa892a367a75_230x54_bc3"}},
    {"Premi", false, {"f465f5e6c6bc2bab_232x56_bc3", "d5df6729359732a3_230x54_bc3"}, {"9842aae6d152c52f_232x56_bc3", "2f37d8e27eec46d5_230x54_bc3"}},
    {"dr\xC3\xBC" "cken", true, {"073b9d48c29f2b8d_232x56_bc3", "7ec59a71fb805929_230x54_bc3"}, {"2bcbffe31cb654f1_232x56_bc3", "55aae381e0f86730_230x54_bc3"}},
};

// The drawings of the "Pro control" question: the right stick up and down, and its turns. Reborn's and the Original's.
constexpr const char* StickPictures[2][2] = {{"33f3a37a07b47b39_228x172_bc3", "e52c27858b349ea5_227x171_bc3"}, {"63c5236fe0be2021_228x172_bc3", "81fac237a462d63a_227x171_bc3"}};

struct Color { float r, g, b; };
constexpr Color kInk{.06f, .065f, .08f}, kEdge{.66f, .68f, .72f}, kFace{.95f, .955f, .97f}, kWhite{1, 1, 1};

class Canvas {
 public:
  // scale: host pixels for each of the game's.
  Canvas(int width, int height, int scale = 8)
      : scale_(scale), width_(width * scale), height_(height * scale), pixels_(size_t(width_) * height_ * 4) {}

  static float RoundBox(float x, float y, float x0, float y0, float x1, float y1, float r) {
    const float qx = std::abs(x - (x0 + x1) / 2) - (x1 - x0) / 2 + r, qy = std::abs(y - (y0 + y1) / 2) - (y1 - y0) / 2 + r;
    return std::hypot(std::max(qx, 0.f), std::max(qy, 0.f)) + std::min(std::max(qx, qy), 0.f) - r;
  }
  static float Segment(float x, float y, float ax, float ay, float bx, float by) {
    const float dx = bx - ax, dy = by - ay;
    const float t = std::clamp(((x - ax) * dx + (y - ay) * dy) / std::max(dx * dx + dy * dy, 1e-6f), 0.f, 1.f);
    return std::hypot(x - ax - t * dx, y - ay - t * dy);
  }
  // distance: signed distance to the shape, in the game's pixels (negative inside).
  template <class Distance>
  void Fill(Color color, Distance distance) {
    for (int y = 0; y < height_; ++y) {
      for (int x = 0; x < width_; ++x) {
        Blend(x, y, color, std::clamp(.5f - distance((x + .5f) / scale_, (y + .5f) / scale_) * scale_, 0.f, 1.f));
      }
    }
  }
  void Box(Color color, float x0, float y0, float x1, float y1, float radius) {
    Fill(color, [=](float x, float y) { return RoundBox(x, y, x0, y0, x1, y1, radius); });
  }
  void Disc(Color color, float cx, float cy, float radius) {
    Fill(color, [=](float x, float y) { return std::hypot(x - cx, y - cy) - radius; });
  }
  void Ring(Color color, float cx, float cy, float radius, float stroke) {
    Fill(color, [=](float x, float y) { return std::abs(std::hypot(x - cx, y - cy) - radius) - stroke / 2; });
  }
  void Line(Color color, float ax, float ay, float bx, float by, float stroke) {
    Fill(color, [=](float x, float y) { return Segment(x, y, ax, ay, bx, by) - stroke / 2; });
  }
  // A filled arrow head whose tip points to (dx, dy).
  void Arrow(Color color, float cx, float cy, float size, float dx, float dy) {
    Fill(color, [=](float x, float y) {
      const float along = (x - cx) * dx + (y - cy) * dy, across = std::abs((x - cx) * dy - (y - cy) * dx);
      return std::max(-along - size * .5f, (along - size * .5f) * .7071f + across * .7071f);
    });
  }
  // Centred in the box and made smaller when it does not fit.
  void Text(const stbtt_fontinfo* font, std::string_view text, Color color, float cx, float cy, float width, float height) {
    if (!font) return;
    std::vector<int> letters = Letters(text);
    int x0, y0, x1, y1, total = 0, cap_low = 0, cap_high = 0;
    stbtt_GetCodepointBox(font, 'H', &x0, &cap_low, &x1, &cap_high);
    for (int c : letters) {
      int advance, left;
      stbtt_GetCodepointHMetrics(font, c, &advance, &left);
      total += advance;
    }
    if (total <= 0 || cap_high <= 0) return;
    const float scale = std::min(width / total, height / cap_high) * scale_;
    float pen = cx * scale_ - total * scale / 2;
    const float base = cy * scale_ + cap_high * scale / 2;
    std::vector<uint8_t> glyph;
    for (int c : letters) {
      stbtt_GetCodepointBitmapBox(font, c, scale, scale, &x0, &y0, &x1, &y1);
      const int w = x1 - x0, h = y1 - y0;
      if (w > 0 && h > 0) {
        glyph.assign(size_t(w) * h, 0);
        stbtt_MakeCodepointBitmap(font, glyph.data(), w, h, w, scale, scale, c);
        for (int y = 0; y < h; ++y) {
          for (int x = 0; x < w; ++x) Blend(int(pen) + x0 + x, int(base) + y0 + y, color, glyph[size_t(y) * w + x] / 255.f);
        }
      }
      int advance, left;
      stbtt_GetCodepointHMetrics(font, c, &advance, &left);
      pen += advance * scale;
    }
  }

  static float TextWidth(const stbtt_fontinfo* font, std::string_view text, float height) {
    int x0, low, x1, high, total = 0;
    stbtt_GetCodepointBox(font, 'H', &x0, &low, &x1, &high);
    for (int c : Letters(text)) {
      int advance, left;
      stbtt_GetCodepointHMetrics(font, c, &advance, &left);
      total += advance;
    }
    return float(total) * height / std::max(high, 1);
  }
  void Paste(const Canvas& other, float left, float top) {
    const int x0 = int(left * scale_), y0 = int(top * scale_);
    for (int y = 0; y < other.height_; ++y) {
      for (int x = 0; x < other.width_; ++x) {
        const float* p = &other.pixels_[(size_t(y) * other.width_ + x) * 4];
        Blend(x0 + x, y0 + y, {p[0], p[1], p[2]}, p[3]);
      }
    }
  }
  // A soft white light around what the other canvas (same size) shows.
  void Glow(const Canvas& other) {
    const int width = width_ / scale_, height = height_ / scale_;
    const std::string cell = other.Cell(width, height);
    std::vector<float> light(size_t(width) * height), next(light.size());
    for (size_t i = 0; i < light.size(); ++i) light[i] = uint8_t(cell[i * 4]) / 255.f;
    for (int pass = 0; pass < 6; ++pass) {
      for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
          float sum = 0;
          for (int v = std::max(y - 1, 0); v <= std::min(y + 1, height - 1); ++v) {
            for (int u = std::max(x - 1, 0); u <= std::min(x + 1, width - 1); ++u) sum += light[size_t(v) * width + u];
          }
          next[size_t(y) * width + x] = sum / 9;
        }
      }
      light.swap(next);
    }
    const auto at = [&](int x, int y) { return light[size_t(std::clamp(y, 0, height - 1)) * width + std::clamp(x, 0, width - 1)]; };
    Fill(kWhite, [&](float x, float y) {
      x -= .5f, y -= .5f;
      const int u = int(std::floor(x)), v = int(std::floor(y));
      const float a = x - u, b = y - v;
      const float value = (at(u, v) * (1 - a) + at(u + 1, v) * a) * (1 - b) + (at(u, v + 1) * (1 - a) + at(u + 1, v + 1) * a) * b;
      return (.5f - std::min(value * 1.8f, 1.f)) / scale_;
    });
  }

  // The picture at the size of a font's cell, in the font's byte order (alpha first).
  std::string Cell(int width, int height) const {
    std::string out;
    for (int y = 0; y < height; ++y) {
      for (int x = 0; x < width; ++x) {
        float sum[4]{};
        int count = 0;
        for (int v = y * height_ / height; v < (y + 1) * height_ / height; ++v) {
          for (int u = x * width_ / width; u < (x + 1) * width_ / width; ++u, ++count) {
            const float* p = &pixels_[(size_t(v) * width_ + u) * 4];
            sum[3] += p[3];
            for (int c = 0; c < 3; ++c) sum[c] += p[c] * p[3];
          }
        }
        const auto byte = [](float value) { return char(uint8_t(std::lround(std::clamp(value, 0.f, 1.f) * 255))); };
        out += byte(sum[3] / count);
        for (int c = 0; c < 3; ++c) out += byte(sum[3] > 0 ? sum[c] / sum[3] : 0);
      }
    }
    return out;
  }

  // An uncompressed DDS with every mip level.
  void Save(const std::filesystem::path& file) const {
    std::vector<uint8_t> level(pixels_.size()), data;
    for (size_t i = 0; i < level.size(); ++i) level[i] = uint8_t(std::lround(std::clamp(pixels_[i], 0.f, 1.f) * 255));
    int w = width_, h = height_;
    uint32_t levels = 0;
    for (;;) {
      data.insert(data.end(), level.begin(), level.end());
      ++levels;
      if (w == 1 || h == 1) break;
      std::vector<uint8_t> next(size_t(w / 2) * (h / 2) * 4);
      for (int y = 0; y < h / 2; ++y) {
        for (int x = 0; x < w / 2; ++x) {
          // Colour weighted by opacity, so the transparent pixels around do not darken the edge.
          const size_t at[4] = {(size_t(y * 2) * w + x * 2) * 4, (size_t(y * 2) * w + x * 2 + 1) * 4,
                                (size_t(y * 2 + 1) * w + x * 2) * 4, (size_t(y * 2 + 1) * w + x * 2 + 1) * 4};
          int alpha = 0, sum[3]{}, plain[3]{};
          for (size_t p : at) {
            alpha += level[p + 3];
            for (int c = 0; c < 3; ++c) sum[c] += level[p + c] * level[p + 3], plain[c] += level[p + c];
          }
          auto* out = &next[(size_t(y) * (w / 2) + x) * 4];
          for (int c = 0; c < 3; ++c) out[c] = uint8_t(alpha ? sum[c] / alpha : plain[c] / 4);
          out[3] = uint8_t(alpha / 4);
        }
      }
      level.swap(next);
      w /= 2, h /= 2;
    }
    std::array<uint32_t, 32> header{};
    header[0] = 0x20534444;  // "DDS "
    header[1] = 124;
    header[2] = 0x2100F;  // caps, height, width, pitch, pixel format, mip levels
    header[3] = uint32_t(height_);
    header[4] = uint32_t(width_);
    header[5] = uint32_t(width_) * 4;
    header[7] = levels;
    header[19] = 32;
    header[20] = 0x41;  // RGB with alpha
    header[22] = 32;
    header[23] = 0xFF;
    header[24] = 0xFF00;
    header[25] = 0xFF0000;
    header[26] = 0xFF000000;
    header[27] = 0x401008;
    std::ofstream out(file, std::ios::binary);
    out.write(reinterpret_cast<const char*>(header.data()), sizeof(header));
    out.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
    if (!out) throw std::runtime_error("Não foi possível salvar os ícones dos botões.");
  }

 private:
  static std::vector<int> Letters(std::string_view text) {  // UTF-8, up to U+07FF
    std::vector<int> letters;
    for (size_t i = 0; i < text.size(); ++i) {
      const uint8_t c = uint8_t(text[i]);
      if (c >= 0xC0 && i + 1 < text.size()) letters.push_back((c & 31) << 6 | (uint8_t(text[++i]) & 63));
      else letters.push_back(c);
    }
    return letters;
  }
  void Blend(int x, int y, Color color, float alpha) {
    if (alpha <= 0 || x < 0 || y < 0 || x >= width_ || y >= height_) return;
    float* p = &pixels_[(size_t(y) * width_ + x) * 4];
    const float total = alpha + p[3] * (1 - alpha);
    const float from = alpha / total;
    p[0] += (color.r - p[0]) * from;
    p[1] += (color.g - p[1]) * from;
    p[2] += (color.b - p[2]) * from;
    p[3] = total;
  }
  int scale_, width_, height_;
  std::vector<float> pixels_;
};

// The key printed on the player's keyboard, for a name of the launcher's key list.
inline std::string KeyLabel(std::string_view key) {
  struct Name { const char* key; const char* label; int code; };
  static constexpr Name names[] = {{"Escape", "Esc", 0}, {"Backspace", "Bksp", 0}, {"Return", "Enter", 0}, {"CapsLock", "Caps", 0},
      {"PageUp", "PgUp", 0}, {"PageDown", "PgDn", 0}, {"Insert", "Ins", 0}, {"Delete", "Del", 0}, {"Control", "Ctrl", 0},
      {"Semicolon", ";", 0xBA}, {"Plus", "+", 0xBB}, {"Comma", ",", 0xBC}, {"Minus", "-", 0xBD}, {"Period", ".", 0xBE},
      {"Slash", "/", 0xBF}, {"Backtick", "`", 0xC0}, {"LBracket", "[", 0xDB}, {"Backslash", "\\", 0xDC}, {"RBracket", "]", 0xDD},
      {"Quote", "'", 0xDE}};
  if (key == "Space") return T("Espaço", "Space");
  for (const auto& name : names) {
    if (key != name.key) continue;
#ifdef _WIN32
    if (name.code) {  // Ç on a Brazilian keyboard, for example
      const auto typed = MapVirtualKeyW(UINT(name.code), MAPVK_VK_TO_CHAR) & 0x7FFFFFFF;
      const auto letter = uint32_t(reinterpret_cast<uintptr_t>(CharUpperW(reinterpret_cast<LPWSTR>(uintptr_t(typed & 0xFFFF)))));
      if (letter > 32 && letter < 127) return std::string(1, char(letter));
      if (letter >= 0xA1 && letter < 0x800) return {char(0xC0 | letter >> 6), char(0x80 | (letter & 63))};
    }
#endif
    return name.label;
  }
  return std::string(key);
}
// The first of the keys of an action, without the modifier ("Shift+Up, W": "Up").
inline std::string MainKey(const std::string& bind) {
  std::string key = bind.substr(0, bind.find(','));
  if (const auto plus = key.find_last_of('+'); plus != std::string::npos && plus + 1 < key.size()) key.erase(0, plus + 1);
  key.erase(std::remove(key.begin(), key.end(), ' '), key.end());
  return key;
}

class Painter {
 public:
  Painter(const Settings& settings, Kind kind, const stbtt_fontinfo* font) : settings_(settings), kind_(kind), font_(font) {}

  // left and width: the part of the texture, always 32 pixels high.
  void Draw(Canvas& canvas, int what, float left, float width) const {
    const float cx = left + width / 2;
    if (kind_ != Keyboard) Controller(canvas, what, cx, width);
    else Keys(canvas, what, cx, width);
  }

  // A drawing of StickPictures (228x172): the controller, the mouse or the keys, with the movements of the right stick.
  void Stick(Canvas& canvas, bool turns) const {
    constexpr Color blue{.23f, .29f, .90f}, red{.85f, .05f, .07f};
    float x = 146, y = 90;
    if (kind_ != Keyboard) Pad(canvas);
    else if (settings_.mouse) BigMouse(canvas, x = 114, y);
    else {
      x = 150;
      for (size_t i = 0; i < 4; ++i) {  // up, down, left, right
        constexpr float places[4][2] = {{0, -15}, {0, 15}, {-30, 15}, {30, 15}};
        const float kx = 50 + places[i][0], ky = 90 + places[i][1];
        Cap(canvas, kx - 14, ky - 14, kx + 14, ky + 14);
        Label(canvas, MainKey(settings_.binds[14 + i]), kx, ky - 1, 18, 12);
      }
    }
    for (const float side : {-1.f, 1.f}) {
      const auto at = [&](float dx, float dy) { return std::pair{x + dx, y + dy * side}; };
      if (!turns) {
        Path(canvas, side < 0 ? blue : red, {at(0, 14), at(0, 56)}, 0, side);
        continue;
      }
      std::vector<std::pair<float, float>> outer{at(0, 12)}, inner{at(-9, 10)};
      for (int i = 0; i <= 10; ++i) {
        const float turn = i * .157f;
        outer.push_back(at(43 * std::sin(turn), 18 + 47 * std::cos(turn)));
      }
      for (int i = 0; i <= 12; ++i) {
        const float turn = -.95f + i * .21f;
        inner.push_back(at(-9 + 28 * std::sin(turn), 19 + 30 * std::cos(turn)));
      }
      Path(canvas, blue, outer, 0, -side);
      Path(canvas, red, inner, 0, -side);
    }
  }

 private:
  // A thick line with a white edge and an arrow head past its last point.
  static void Path(Canvas& canvas, Color color, const std::vector<std::pair<float, float>>& points, float dx, float dy) {
    const auto [tx, ty] = points.back();
    for (const float edge : {2.f, 0.f}) {
      canvas.Fill(edge ? kWhite : color, [&](float x, float y) {
        float distance = 1e9f;
        for (size_t i = 1; i < points.size(); ++i) {
          distance = std::min(distance, Canvas::Segment(x, y, points[i - 1].first, points[i - 1].second, points[i].first, points[i].second));
        }
        const float along = (x - tx) * dx + (y - ty) * dy, across = std::abs((x - tx) * dy - (y - ty) * dx);
        const float head = std::max(-along - 1, along * .53f + across * .85f - 8.5f);
        return std::min(distance - 3.2f, head) - edge;
      });
    }
  }
  static void BigMouse(Canvas& canvas, float cx, float cy) {
    canvas.Box(kInk, cx - 37, cy - 62, cx + 37, cy + 62, 37);
    canvas.Box(kFace, cx - 34, cy - 59, cx + 34, cy + 59, 34);
    canvas.Line(kEdge, cx, cy - 58, cx, cy - 18, 2);
    canvas.Line(kEdge, cx - 33, cy - 18, cx + 33, cy - 18, 2);
  }
  void Pad(Canvas& canvas) const {
    constexpr Color rim{.03f, .03f, .04f}, body{.20f, .205f, .23f}, dark{.10f, .105f, .12f}, light{.34f, .345f, .38f};
    const bool sony = kind_ == PlayStation;
    const auto shape = [](float x, float y) {
      x = std::abs(x - 113);
      const float middle = Canvas::RoundBox(x, y, -90, 28, 90, 100, 34);
      const float grip = Canvas::Segment(x, y, 72, 72, 84, 128) - 22;
      const float shoulder = Canvas::RoundBox(x, y, 46, 16, 82, 48, 9);
      return std::min({middle, grip, shoulder});
    };
    canvas.Fill(rim, [&](float x, float y) { return shape(x, y) - 2; });
    canvas.Fill(body, shape);
    const float stick_x = sony ? 80.f : 51.f, stick_y = sony ? 90.f : 60.f, pad_x = sony ? 49.f : 81.f, pad_y = sony ? 60.f : 91.f;
    for (const auto& [x, y] : {std::pair{stick_x, stick_y}, std::pair{146.f, 90.f}}) {
      canvas.Disc(rim, x, y, 18);
      canvas.Disc(dark, x, y, 16);
      canvas.Ring(light, x, y, 12, 1.4f);
    }
    canvas.Box(dark, pad_x - 15, pad_y - 5, pad_x + 15, pad_y + 5, 2);
    canvas.Box(dark, pad_x - 5, pad_y - 15, pad_x + 5, pad_y + 15, 2);
    // Up, right, down, left.
    constexpr float places[4][2] = {{0, -15}, {15, 0}, {0, 15}, {-15, 0}};
    constexpr Color colours[4] = {{.96f, .76f, .16f}, {.90f, .24f, .22f}, {.36f, .74f, .27f}, {.22f, .50f, .90f}};
    for (int i = 0; i < 4; ++i) {
      const float x = 177 + places[i][0], y = 60 + places[i][1];
      canvas.Disc(dark, x, y, 8);
      if (sony) {
        constexpr int what[4] = {Y, B, A, X};
        Symbol(canvas, what[i], x, y, .42f);
      } else {
        const char* const letters = kind_ == Nintendo ? "XABY" : "YBAX";
        canvas.Text(font_, std::string_view(letters + i, 1), kind_ == Nintendo ? kWhite : colours[i], x, y, 11, 8);
      }
    }
  }
  static void Symbol(Canvas& canvas, int what, float cx, float cy, float size) {  // PlayStation's
    const float s = size, stroke = std::max(2.6f * size, 1.4f);
    const auto line = [&](Color color, float ax, float ay, float bx, float by) {
      canvas.Line(color, cx + ax * s, cy + ay * s, cx + bx * s, cy + by * s, stroke);
    };
    switch (what) {
      case A:
        line({.49f, .67f, .95f}, -6, -6, 6, 6);
        line({.49f, .67f, .95f}, 6, -6, -6, 6);
        break;
      case B: canvas.Ring({1.f, .42f, .42f}, cx, cy, 7 * s, stroke); break;
      case X:
        line({.95f, .56f, .80f}, -6, -6, 6, -6);
        line({.95f, .56f, .80f}, -6, 6, 6, 6);
        line({.95f, .56f, .80f}, -6, -6, -6, 6);
        line({.95f, .56f, .80f}, 6, -6, 6, 6);
        break;
      default:
        line({.30f, .85f, .68f}, 0, -8, -7, 4.5f);
        line({.30f, .85f, .68f}, 0, -8, 7, 4.5f);
        line({.30f, .85f, .68f}, -7, 4.5f, 7, 4.5f);
    }
  }
  static void Cap(Canvas& canvas, float x0, float y0, float x1, float y1, float depth = 3) {
    canvas.Box(kInk, x0, y0, x1, y1, 5);
    canvas.Box(kEdge, x0 + 1.3f, y0 + 1.3f, x1 - 1.3f, y1 - 1.3f, 4);
    canvas.Box(kFace, x0 + 2.6f, y0 + 1.8f, x1 - 2.6f, y1 - 1.3f - depth, 3.2f);
  }
  static bool Direction(const std::string& key, float& dx, float& dy) {
    dx = key == "Left" ? -1.f : key == "Right" ? 1.f : 0.f;
    dy = key == "Up" ? -1.f : key == "Down" ? 1.f : 0.f;
    return dx || dy;
  }
  static void Mouse(Canvas& canvas, float cx, int pressed) {  // 0 left, 1 wheel, 2 right, 3 moving
    canvas.Box(kInk, cx - 8, 4, cx + 8, 28, 8);
    canvas.Box(kFace, cx - 6.6f, 5.4f, cx + 6.6f, 26.6f, 6.6f);
    canvas.Line(kInk, cx, 6, cx, 14, 1);
    canvas.Line(kInk, cx - 6.4f, 14, cx + 6.4f, 14, 1);
    constexpr Color red{.84f, .11f, .16f};
    if (pressed == 0) canvas.Box(red, cx - 5.6f, 6.6f, cx - 1, 13, 2.2f);
    if (pressed == 2) canvas.Box(red, cx + 1, 6.6f, cx + 5.6f, 13, 2.2f);
    canvas.Box(pressed == 1 ? red : kInk, cx - 1.3f, 7.6f, cx + 1.3f, 12.4f, 1.3f);
    if (pressed == 3) {
      canvas.Arrow(kWhite, cx - 12, 16, 5, -1, 0);
      canvas.Arrow(kWhite, cx + 12, 16, 5, 1, 0);
    }
  }
  void Keys(Canvas& canvas, int what, float cx, float width) const {
    if (what == RightStick && settings_.mouse) return Mouse(canvas, cx, 3);
    if (what >= LeftStick) {  // up, left, down, right, as on a keyboard
      const size_t first = what == LeftStick ? 8 : what == RightStick ? 14 : 18;
      constexpr float places[4][2] = {{0, -6.5f}, {0, 6.5f}, {-1, 6.5f}, {1, 6.5f}};
      const float step = std::min(10.f, width / 3 - .4f);
      for (size_t i = 0; i < 4; ++i) {
        const float x = cx + places[i][0] * step, y = 16 + places[i][1], half = step / 2 - .3f;
        canvas.Box(kInk, x - half, y - 6, x + half, y + 6, 2.4f);
        canvas.Box(kFace, x - half + 1, y - 5, x + half - 1, y + 4, 1.6f);
        Label(canvas, MainKey(settings_.binds[first + i]), x, y - .5f, 2 * half - 3, 5.5f);
      }
      return;
    }
    const std::string key = MainKey(settings_.binds[size_t(what)]);
    if (key == "LMB" || key == "MMB" || key == "RMB") return Mouse(canvas, cx, key == "LMB" ? 0 : key == "MMB" ? 1 : 2);
    const std::string label = KeyLabel(key);
    const bool narrow = key == "Up" || key == "Down" || key == "Left" || key == "Right" || label.size() <= 2;
    const float half = narrow ? 13.5f : std::min(width / 2 - .5f, 22.f);
    Cap(canvas, cx - half, 2.5f, cx + half, 29.5f);
    Label(canvas, key, cx, 14.5f, 2 * half - 8, 13);
  }
  void Label(Canvas& canvas, const std::string& key, float x, float y, float width, float height) const {
    float dx, dy;
    if (Direction(key, dx, dy)) canvas.Arrow(kInk, x, y, std::min(width, height), dx, dy);
    else canvas.Text(font_, KeyLabel(key), kInk, x, y, width, height);
  }
  void Controller(Canvas& canvas, int what, float cx, float width) const {
    const bool nintendo = kind_ == Nintendo;
    constexpr Color dark{.13f, .135f, .16f}, rim{.02f, .02f, .03f};
    if (what == DPad) {
      for (const auto& [color, grow] : {std::pair{kWhite, 1.4f}, std::pair{dark, 0.f}}) {
        canvas.Box(color, cx - 12 - grow, 11.5f - grow, cx + 12 + grow, 20.5f + grow, 2 + grow);
        canvas.Box(color, cx - 4.5f - grow, 4 - grow, cx + 4.5f + grow, 28 + grow, 2 + grow);
      }
      return canvas.Box(dark, cx - 12, 11.5f, cx + 12, 20.5f, 2);
    }
    if (what == LeftStick || what == RightStick || what == L3 || what == R3) {
      canvas.Disc(kWhite, cx, 16, 14.5f);
      canvas.Disc(dark, cx, 16, 12.8f);
      canvas.Text(font_, what == LeftStick ? "L" : what == L3 ? "L3" : what == R3 ? "R3" : "R", kWhite, cx, 16, 15, 12);
      return;
    }
    if (what >= LT) {
      const char* label = what == LT ? nintendo ? "ZL" : "L2" : what == RT ? nintendo ? "ZR" : "R2"
                        : what == LB ? nintendo ? "L" : "L1" : what == RB ? nintendo ? "R" : "R1" : what == Back ? nintendo ? "-" : "SHARE"
                        : nintendo ? "+" : "OPTIONS";
      const float half = what >= Back && !nintendo ? std::min(25.f, width / 2 - .5f) : 14.f, high = what == LT || what == RT ? 12.f : 9.f;
      canvas.Box(kWhite, cx - half, 16 - high, cx + half, 16 + high, 5);
      canvas.Box(dark, cx - half + 1.5f, 17.5f - high, cx + half - 1.5f, 14.5f + high, 4);
      canvas.Text(font_, label, kWhite, cx, 16, 2 * half - 8, 11);
      return;
    }
    canvas.Disc(rim, cx, 16, 14.5f);
    canvas.Disc(dark, cx, 16, 13);
    if (nintendo) {  // ufc_switch_pad.h: every button does what its letter says
      canvas.Ring(kWhite, cx, 16, 13.4f, 1.4f);
      canvas.Text(font_, what == A ? "A" : what == B ? "B" : what == X ? "X" : "Y", kWhite, cx, 16, 18, 14);
      return;
    }
    Symbol(canvas, what, cx, 16, 1);
  }
  const Settings& settings_;
  Kind kind_;
  const stbtt_fontinfo* font_;
};

// The device in use, for the Automatic choice: a PlayStation or Switch controller, any other one, or the keyboard.
inline Kind Connected(bool keyboard) {
  bool sony = false, nintendo = false, other = false;
#ifdef _WIN32
  UINT count = 0;
  GetRawInputDeviceList(nullptr, &count, sizeof(RAWINPUTDEVICELIST));
  std::vector<RAWINPUTDEVICELIST> devices(count + 8);
  count = UINT(devices.size());
  const UINT found = GetRawInputDeviceList(devices.data(), &count, sizeof(RAWINPUTDEVICELIST));
  for (UINT i = 0; found != UINT(-1) && i < found; ++i) {
    RID_DEVICE_INFO info{};
    info.cbSize = sizeof(info);
    UINT size = sizeof(info);
    if (devices[i].dwType != RIM_TYPEHID || GetRawInputDeviceInfoW(devices[i].hDevice, RIDI_DEVICEINFO, &info, &size) == UINT(-1)) continue;
    if (info.hid.usUsagePage != 1 || (info.hid.usUsage != 4 && info.hid.usUsage != 5)) continue;
    (info.hid.dwVendorId == 0x054C ? sony : info.hid.dwVendorId == 0x057E ? nintendo : other) = true;
  }
#else
  std::error_code error;
  for (std::filesystem::directory_iterator it("/sys/class/input", error), end; !error && it != end; it.increment(error)) {
    if (!it->path().filename().string().starts_with("js")) continue;
    std::ifstream file(it->path() / "device/id/vendor");
    std::string vendor;
    file >> vendor;
    (vendor == "054c" ? sony : vendor == "057e" ? nintendo : other) = true;
  }
#endif
  return other ? Xbox : nintendo ? Nintendo : sony ? PlayStation : keyboard ? Keyboard : Xbox;
}

inline Kind Selected(const Settings& settings) {
  const Kind kind = Kind(std::clamp(settings.button_icons, 0, 4));
  return kind == Automatic ? Connected(settings.keyboard) : kind;
}

// Draws the icons and returns their folder, one for the Xbox controller and one for the others (empty without the font).
inline std::filesystem::path Prepare(const Settings& settings, const std::filesystem::path& bundle, std::filesystem::path folder) {
  const Kind kind = Selected(settings);
  std::ifstream file(bundle / "ui/Barlow-SemiBold.ttf", std::ios::binary);
  const std::vector<char> data((std::istreambuf_iterator<char>(file)), {});
  stbtt_fontinfo font{};
  const auto* bytes = reinterpret_cast<const unsigned char*>(data.data());
  if (data.empty() || !stbtt_InitFont(&font, bytes, stbtt_GetFontOffsetForIndex(bytes, 0))) return {};
  folder /= kind == Xbox ? "xbox" : "other";
  // Drawn again only when something they show changed.
  std::string key = "1 " + std::to_string(kind) + ' ' + std::to_string(settings.game_language) + ' ' + std::to_string(settings.mouse);
  for (const auto& bind : settings.binds) key += ' ' + KeyLabel(MainKey(bind));
  {
    std::ifstream drawn(folder / "drawn.txt", std::ios::binary);
    if (std::string((std::istreambuf_iterator<char>(drawn)), {}) == key) return folder;
  }
  std::filesystem::create_directories(folder);
  const Painter painter(settings, kind, &font);
  for (int turns = 0; turns < 2; ++turns) {
    Canvas canvas(228, 172, 4);
    painter.Stick(canvas, turns);
    for (const char* texture : StickPictures[turns]) canvas.Save(folder / (std::string(texture) + ".dds"));
  }
  if (kind == Xbox) {  // the game's own icons are the right ones
    AtomicText(folder / "drawn.txt", key);
    return folder;
  }
  for (const auto& icon : Icons) {
    Canvas canvas(icon.width, icon.height);
    const float part = icon.second < 0 ? float(icon.width) : icon.width / 2.f;
    painter.Draw(canvas, icon.first, 0, part);
    if (icon.second >= 0) painter.Draw(canvas, icon.second, part, part);
    canvas.Save(folder / (std::string(icon.texture) + ".dds"));
  }
  {
    const TitlePrompt& prompt = TitlePrompts[std::clamp(settings.game_language, 0, int(std::size(TitlePrompts)) - 1)];
    constexpr float kHeight = 15, kGap = 8;
    Canvas picture(232, 56), icon(54, 32), glow(232, 56);
    painter.Draw(icon, Start, 0, 54);
    const float text = Canvas::TextWidth(&font, prompt.text, kHeight);
    const float icon_width = kind == PlayStation ? 52.f : 30.f, left = 116 - (text + kGap + icon_width) / 2;
    const float text_x = left + text / 2 + (prompt.icon_first ? icon_width + kGap : 0);
    picture.Text(&font, prompt.text, kInk, text_x + .8f, 29, text + 1, kHeight);
    picture.Text(&font, prompt.text, kWhite, text_x, 28, text + 1, kHeight);
    picture.Paste(icon, left + icon_width / 2 - 27 + (prompt.icon_first ? 0 : text + kGap), 12);
    glow.Glow(picture);
    for (int edition = 0; edition < 2; ++edition) {
      picture.Save(folder / (std::string(prompt.pictures[edition]) + ".dds"));
      glow.Save(folder / (std::string(prompt.glows[edition]) + ".dds"));
    }
  }
  const auto font_icons = [&](const char* name, const auto& icons) {
    std::string cells;
    for (const FontIcon& icon : icons) {
      const int width = (icon.width * 32 + icon.height / 2) / icon.height;
      Canvas canvas(width, 32);
      painter.Draw(canvas, icon.what, 0, float(width));
      for (int value : {icon.x, icon.y, icon.width, icon.height}) cells += char(uint8_t(value));
      cells += canvas.Cell(icon.width, icon.height);
    }
    AtomicText(folder / name, cells);
  };
  font_icons("TxtFnt04.cells", MenuFont);
  font_icons("TxtFnt3.cells", OldFont);
  AtomicText(folder / "drawn.txt", key);
  return folder;
}
}  // namespace ufc::button_icons
