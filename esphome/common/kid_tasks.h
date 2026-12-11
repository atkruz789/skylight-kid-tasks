// Shared task-list logic for every board. Parses the JSON that the Home
// Assistant template sensor publishes and draws one tappable row per task.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "esphome/components/json/json_util.h"
#include "lvgl.h"

namespace kid_tasks {

struct Task {
  std::string uid;
  std::string title;
  std::string time;
  bool done{false};
  int points{0};
};

struct State {
  std::vector<Task> tasks;
  lv_obj_t *list{nullptr};
  lv_obj_t *header{nullptr};
  const lv_font_t *font{nullptr};
  int row_height{64};
  std::function<void(const std::string &, bool)> on_toggle;
  std::function<void(bool)> on_all_done;
};

inline State &state() {
  static State s;
  return s;
}

// Widget ids resolve to lv_obj_t* for plain objects and to a wrapper for others.
inline lv_obj_t *raw(lv_obj_t *o) { return o; }
template<typename T> lv_obj_t *raw(T *o) { return o->obj; }

inline int done_count() {
  int n = 0;
  for (auto &t : state().tasks)
    n += t.done ? 1 : 0;
  return n;
}

inline int points_earned() {
  int n = 0;
  for (auto &t : state().tasks)
    n += t.done ? t.points : 0;
  return n;
}

void render();

inline void on_row_clicked(lv_event_t *e) {
  auto idx = (size_t) (uintptr_t) lv_event_get_user_data(e);
  auto &s = state();
  if (idx >= s.tasks.size())
    return;
  Task &t = s.tasks[idx];
  t.done = !t.done;  // optimistic: Home Assistant pushes the real state back
  if (s.on_toggle)
    s.on_toggle(t.uid, t.done);
  // Redraw after this event finishes: render() deletes the button being clicked.
  lv_async_call([](void *) { render(); }, nullptr);
}

inline void render() {
  auto &s = state();
  if (s.list == nullptr)
    return;
  lv_obj_clean(s.list);

  if (s.tasks.empty()) {
    lv_obj_t *lbl = lv_label_create(s.list);
    lv_label_set_text(lbl, "No tasks today!");
    if (s.font)
      lv_obj_set_style_text_font(lbl, s.font, 0);
  }

  for (size_t i = 0; i < s.tasks.size(); i++) {
    const Task &t = s.tasks[i];
    lv_obj_t *row = lv_button_create(s.list);
    lv_obj_set_width(row, lv_pct(100));
    lv_obj_set_height(row, s.row_height);
    lv_obj_set_style_radius(row, s.row_height / 4, 0);
    lv_obj_set_style_bg_color(row, t.done ? lv_color_hex(0x2E7D32) : lv_color_hex(0x37474F), 0);
    lv_obj_add_event_cb(row, on_row_clicked, LV_EVENT_CLICKED, (void *) (uintptr_t) i);

    lv_obj_t *lbl = lv_label_create(row);
    std::string text = std::string(t.done ? LV_SYMBOL_OK "  " : "      ") + t.title;
    if (t.points > 0)
      text += "  +" + std::to_string(t.points);
    lv_label_set_text(lbl, text.c_str());
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(lbl, lv_pct(100));
    lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 0, 0);
    if (s.font)
      lv_obj_set_style_text_font(lbl, s.font, 0);
    if (t.done)
      lv_obj_set_style_text_opa(lbl, LV_OPA_70, 0);
  }

  if (s.header) {
    std::string h = std::to_string(done_count()) + " of " + std::to_string(s.tasks.size()) + " done";
    if (points_earned() > 0)
      h += "   +" + std::to_string(points_earned());
    lv_label_set_text(s.header, h.c_str());
  }

  if (s.on_all_done)
    s.on_all_done(!s.tasks.empty() && done_count() == (int) s.tasks.size());
}

// The HA template prefixes the JSON with "T" so Home Assistant keeps it a string.
inline void set_json(const std::string &raw_value) {
  if (raw_value.empty() || raw_value[0] != 'T')
    return;  // "unknown", "unavailable" or "None": keep what we have
  std::vector<Task> parsed;
  bool ok = esphome::json::parse_json(raw_value.substr(1), [&parsed](JsonObject root) -> bool {
    for (JsonObject o : root["tasks"].as<JsonArray>()) {
      Task t;
      t.uid = o["u"] | "";
      t.title = o["t"] | "";
      t.time = o["h"] | "";
      t.done = o["d"] | false;
      t.points = o["p"] | 0;
      if (!t.uid.empty())
        parsed.push_back(t);
    }
    return true;
  });
  if (!ok)
    return;
  state().tasks = std::move(parsed);
  render();
}

}  // namespace kid_tasks
