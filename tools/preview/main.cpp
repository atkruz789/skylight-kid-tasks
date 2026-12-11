#define KID_TASKS_NO_ESPHOME
#include <ArduinoJson.h>
#include <fstream>
#include <iterator>
#include "../../esphome/common/kid_tasks.h"

namespace kid_tasks {
inline bool parse_into(const std::string &raw_value, std::vector<Task> &out) {
  if (raw_value.empty() || raw_value[0] != 'T') return false;
  JsonDocument d;
  if (deserializeJson(d, raw_value.substr(1))) return false;
  for (JsonObject o : d["tasks"].as<JsonArray>()) {
    Task t; t.uid = o["u"] | ""; t.title = o["t"] | ""; t.emoji = o["e"] | ""; t.time = o["h"] | ""; { const char *sc = o["s"] | "c"; t.section = sc[0] ? sc[0] : 'c'; }
    t.done = o["d"] | false; t.points = o["p"] | 0; out.push_back(t);
  }
  return true;
}
}

static std::vector<uint8_t> fb; static int W, H;
static void flush_cb(lv_display_t *d, const lv_area_t *a, uint8_t *px) {
  int w = lv_area_get_width(a);
  for (int y = a->y1; y <= a->y2; y++)
    memcpy(&fb[(y * W + a->x1) * 4], px + (y - a->y1) * w * 4, w * 4);
  lv_display_flush_ready(d);
}
static std::string slurp(const char *p) { std::ifstream f(p, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }
static std::string F700, F800, FEMO, FSERIF;
static const lv_font_t *ttf(const std::string &data, int px) { return lv_tiny_ttf_create_data(data.data(), data.size(), px); }

static void save(const char *path) {
  lv_refr_now(nullptr);
  std::ofstream o(path, std::ios::binary);
  o << "P6\n" << W << " " << H << "\n255\n";
  for (int i = 0; i < W * H; i++) { o.put(fb[i*4+2]); o.put(fb[i*4+1]); o.put(fb[i*4+0]); }
}

int main(int argc, char **argv) {
  std::string mode = argv[1]; std::string json = slurp(argv[2]); const char *out = argv[3];
  uint32_t color = strtoul(argv[4], nullptr, 16); std::string name = argv[5];
  int extra = argc > 6 ? atoi(argv[6]) : 0;
  bool round = mode == "round";
  W = round ? 240 : (mode == "small" ? 480 : 800); H = round ? 240 : (mode == "small" ? 320 : 480);
  F700 = slurp("fonts/nunito700.ttf"); F800 = slurp("fonts/nunito800.ttf"); FEMO = slurp("fonts/notoemoji.ttf"); FSERIF = slurp("fonts/fraunces600.ttf");
  lv_init();
  fb.assign(W * H * 4, 0);
  lv_display_t *d = lv_display_create(W, H);
  lv_display_set_color_format(d, LV_COLOR_FORMAT_XRGB8888);
  static std::vector<uint8_t> buf(W * H * 4);
  lv_display_set_buffers(d, buf.data(), nullptr, buf.size(), LV_DISPLAY_RENDER_MODE_FULL);
  lv_display_set_flush_cb(d, flush_cb);
  auto &s = kid_tasks::state();
  s.kid_name = name; s.color = lv_color_hex(color);
  auto &f = s.fonts;
  if (round) {
    f.name = ttf(F800, 26); f.heading = ttf(FSERIF, 18); f.body = ttf(F700, 20); f.small = ttf(F700, 16);
    f.tiny = ttf(F700, 14); f.emoji = ttf(FEMO, 30); f.emoji_small = ttf(FEMO, 20); f.emoji_tiny = ttf(FEMO, 14);
  } else if (mode == "small") {
    f.name = ttf(F800, 28); f.heading = ttf(FSERIF, 20); f.body = ttf(F700, 17); f.small = ttf(F700, 14);
    f.tiny = ttf(F700, 12); f.emoji = ttf(FEMO, 26); f.emoji_small = ttf(FEMO, 18); f.emoji_tiny = ttf(FEMO, 12);
  } else {
    f.name = ttf(F800, 40); f.heading = ttf(FSERIF, 26); f.body = ttf(F700, 20); f.small = ttf(F700, 16);
    f.tiny = ttf(F700, 13); f.emoji = ttf(FEMO, 32); f.emoji_small = ttf(FEMO, 22); f.emoji_tiny = ttf(FEMO, 14);
  }
  kid_tasks::set_json(json);
  kid_tasks::state().current = extra > 0 ? extra : 0;
  kid_tasks::build(lv_screen_active(), round ? kid_tasks::LAYOUT_ROUND : kid_tasks::LAYOUT_LIST);
  if (argc > 7 && std::string(argv[7]) == "celebrate") kid_tasks::show_celebration();
  save(out);
}
