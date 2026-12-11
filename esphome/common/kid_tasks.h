// Shared task screen for every board. Parses the feed that the Home Assistant
// template sensor publishes and draws a Skylight-style chore view with LVGL.
//
// Two layouts:
//   LAYOUT_LIST:  header (avatar + progress ring, name, stars) and a scrolling
//                 list of white chore cards with a round check on the right.
//                 For rectangular screens (7", 4.3", 3.5").
//   LAYOUT_ROUND: one chore at a time with a progress ring around the edge.
//                 Swipe left/right to move, tap the check. For round screens.
//
// Kept light on purpose: plain rectangles, no shadows, gradients or
// animations, and widgets are only rebuilt when the task data changes.
#pragma once

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#ifndef KID_TASKS_NO_ESPHOME
#include "esphome/components/json/json_util.h"
#endif
#include "lvgl.h"

namespace kid_tasks {

enum Layout { LAYOUT_LIST, LAYOUT_ROUND };

struct Task {
  std::string uid;
  std::string title;
  std::string emoji;
  std::string time;  // "HH:MM" or ""
  bool done{false};
  int points{0};
};

struct Fonts {
  const lv_font_t *name{nullptr};    // kid's name, initial in the avatar
  const lv_font_t *body{nullptr};    // chore titles
  const lv_font_t *small{nullptr};   // "3 of 5 done", times, star count
  const lv_font_t *emoji{nullptr};   // chore emoji (monochrome)
  const lv_font_t *emoji_small{nullptr};  // star in the header pill
};

struct State {
  Layout layout{LAYOUT_LIST};
  std::string kid_name{"Kid"};
  lv_color_t color{lv_color_hex(0x7C9CF5)};
  Fonts fonts;
  std::vector<Task> tasks;
  int current{0};  // round layout: which task is shown
  bool built{false};

  lv_obj_t *screen{nullptr};
  // list layout
  lv_obj_t *ring{nullptr};
  lv_obj_t *subtitle{nullptr};
  lv_obj_t *stars{nullptr};
  lv_obj_t *list{nullptr};
  // round layout
  lv_obj_t *center{nullptr};
  // both
  lv_obj_t *celebration{nullptr};

  std::function<void(const std::string &, bool)> on_toggle;
};

inline State &state() {
  static State s;
  return s;
}

// Widget ids resolve to lv_obj_t* for plain objects and to a wrapper for others.
inline lv_obj_t *raw(lv_obj_t *o) { return o; }
template<typename T> lv_obj_t *raw(T *o) { return o->obj; }

// ---- palette -------------------------------------------------------------
inline lv_color_t ink() { return lv_color_hex(0x1F2937); }
inline lv_color_t muted() { return lv_color_hex(0x6B7280); }
inline lv_color_t line_gray() { return lv_color_hex(0xD1D5DB); }
inline lv_color_t white() { return lv_color_hex(0xFFFFFF); }
inline lv_color_t tint() { return lv_color_mix(state().color, white(), 70); }
inline lv_color_t deep() { return lv_color_darken(state().color, 70); }

// ---- small helpers -------------------------------------------------------
inline int done_count() {
  int n = 0;
  for (auto &t : state().tasks)
    n += t.done ? 1 : 0;
  return n;
}

inline int stars_earned() {
  int n = 0;
  for (auto &t : state().tasks)
    n += t.done ? t.points : 0;
  return n;
}

inline bool all_done() { return !state().tasks.empty() && done_count() == (int) state().tasks.size(); }

inline std::string pretty_time(const std::string &hhmm) {
  int h = 0, m = 0;
  if (hhmm.size() < 4 || sscanf(hhmm.c_str(), "%d:%d", &h, &m) != 2)
    return "";
  char buf[12];
  snprintf(buf, sizeof(buf), "%d:%02d %s", h % 12 == 0 ? 12 : h % 12, m, h < 12 ? "AM" : "PM");
  return buf;
}

inline std::string progress_text() {
  auto &s = state();
  if (s.tasks.empty())
    return "Nothing to do today";
  if (all_done())
    return "All done!";
  return std::to_string(done_count()) + " of " + std::to_string(s.tasks.size()) + " done";
}

inline uint32_t utf8_first(const std::string &str) {
  auto *p = (const unsigned char *) str.c_str();
  if (p[0] < 0x80)
    return p[0];
  if ((p[0] & 0xE0) == 0xC0 && str.size() >= 2)
    return ((p[0] & 0x1F) << 6) | (p[1] & 0x3F);
  if ((p[0] & 0xF0) == 0xE0 && str.size() >= 3)
    return ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
  if ((p[0] & 0xF8) == 0xF0 && str.size() >= 4)
    return ((p[0] & 0x07) << 18) | ((p[1] & 0x3F) << 12) | ((p[2] & 0x3F) << 6) | (p[3] & 0x3F);
  return 0;
}

// True when the font can draw the first character of `text`.
inline bool font_has(const lv_font_t *font, const std::string &text) {
  if (font == nullptr || text.empty())
    return false;
  uint32_t letter = utf8_first(text);
  lv_font_glyph_dsc_t dsc;
  return lv_font_get_glyph_dsc(font, &dsc, letter, 0) && dsc.box_w > 0;
}

inline lv_obj_t *plain(lv_obj_t *parent) {
  lv_obj_t *o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  return o;
}

inline lv_obj_t *text(lv_obj_t *parent, const std::string &str, const lv_font_t *font, lv_color_t color) {
  lv_obj_t *l = lv_label_create(parent);
  lv_label_set_text(l, str.c_str());
  if (font)
    lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, color, 0);
  return l;
}

// Round check: empty circle with a gray ring, or filled with a white tick.
inline lv_obj_t *check_circle(lv_obj_t *parent, int size, bool done) {
  lv_obj_t *c = plain(parent);
  lv_obj_set_size(c, size, size);
  lv_obj_set_style_radius(c, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
  lv_obj_remove_flag(c, LV_OBJ_FLAG_CLICKABLE);
  if (!done) {
    lv_obj_set_style_bg_color(c, white(), 0);
    lv_obj_set_style_border_width(c, size / 14 + 1, 0);
    lv_obj_set_style_border_color(c, line_gray(), 0);
    return c;
  }
  lv_obj_set_style_bg_color(c, deep(), 0);
  // Tick drawn as a polyline so it needs no icon font. Points scale with size.
  // Each circle owns its points because lv_line keeps the pointer.
  auto *copy = new lv_point_precise_t[3]{
      {(lv_value_precise_t) (size * 0.27), (lv_value_precise_t) (size * 0.52)},
      {(lv_value_precise_t) (size * 0.43), (lv_value_precise_t) (size * 0.68)},
      {(lv_value_precise_t) (size * 0.74), (lv_value_precise_t) (size * 0.34)}};
  lv_obj_t *tick = lv_line_create(c);
  lv_line_set_points(tick, copy, 3);
  lv_obj_set_style_line_width(tick, size / 9 + 1, 0);
  lv_obj_set_style_line_color(tick, white(), 0);
  lv_obj_set_style_line_rounded(tick, true, 0);
  lv_obj_add_event_cb(
      tick, [](lv_event_t *e) { delete[] (lv_point_precise_t *) lv_event_get_user_data(e); }, LV_EVENT_DELETE, copy);
  return c;
}

// Rounded square holding the chore's emoji, or its first letter if the
// emoji isn't in the device font.
inline lv_obj_t *emoji_tile(lv_obj_t *parent, const Task &t, int size, const lv_font_t *emoji_font) {
  auto &s = state();
  lv_obj_t *tile = plain(parent);
  lv_obj_set_size(tile, size, size);
  lv_obj_set_style_radius(tile, size / 4, 0);
  lv_obj_set_style_bg_opa(tile, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(tile, tint(), 0);
  lv_obj_remove_flag(tile, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t *l;
  if (font_has(emoji_font, t.emoji)) {
    l = text(tile, t.emoji, emoji_font, deep());
  } else {
    std::string first = t.title.empty() ? "?" : t.title.substr(0, 1);
    l = text(tile, first, s.fonts.name, deep());
  }
  lv_obj_center(l);
  return tile;
}

void render();
void toggle(size_t idx);

inline void show_celebration() {
  auto &s = state();
  if (s.celebration == nullptr)
    return;
  lv_obj_remove_flag(s.celebration, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(s.celebration);
  lv_timer_t *t = lv_timer_create(
      [](lv_timer_t *) {
        if (state().celebration)
          lv_obj_add_flag(state().celebration, LV_OBJ_FLAG_HIDDEN);
      },
      4000, nullptr);
  lv_timer_set_repeat_count(t, 1);
}

inline void build_celebration(lv_obj_t *scr, int width) {
  auto &s = state();
  lv_obj_t *c = plain(scr);
  lv_obj_set_size(c, lv_pct(100), lv_pct(100));
  lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(c, s.color, 0);
  lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(
      c, [](lv_event_t *e) { lv_obj_add_flag((lv_obj_t *) lv_event_get_current_target(e), LV_OBJ_FLAG_HIDDEN); },
      LV_EVENT_CLICKED, nullptr);
  lv_obj_t *col = plain(c);
  lv_obj_set_size(col, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_center(col);
  lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(col, width / 40, 0);
  if (font_has(s.fonts.emoji, "\xE2\xAD\x90"))
    text(col, "\xE2\xAD\x90", s.fonts.emoji, white());
  lv_obj_t *l = text(col, "All done!", s.fonts.name, white());
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_t *l2 = text(col, "Great job, " + s.kid_name, s.fonts.body, white());
  lv_obj_set_style_text_align(l2, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_add_flag(c, LV_OBJ_FLAG_HIDDEN);
  s.celebration = c;
}

// ---- list layout (rectangular screens) -----------------------------------
inline void build_list(lv_obj_t *scr) {
  auto &s = state();
  int w = lv_obj_get_width(scr);
  int h = lv_obj_get_height(scr);
  bool small = w < 600;
  int header_h = small ? 84 : 112;
  int avatar = small ? 56 : 76;
  int ring_w = small ? 5 : 7;
  int pad = small ? 12 : 20;

  lv_obj_set_style_bg_color(scr, tint(), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  // Avatar: colored circle with the kid's initial, inside a progress ring.
  lv_obj_t *ring = lv_arc_create(scr);
  int ring_size = avatar + 2 * ring_w + 8;
  lv_obj_set_size(ring, ring_size, ring_size);
  lv_obj_set_pos(ring, pad, (header_h - ring_size) / 2);
  lv_arc_set_rotation(ring, 270);
  lv_arc_set_bg_angles(ring, 0, 360);
  lv_arc_set_range(ring, 0, 100);
  lv_arc_set_value(ring, 0);
  lv_obj_remove_flag(ring, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_opa(ring, LV_OPA_TRANSP, LV_PART_KNOB);
  lv_obj_set_style_pad_all(ring, 0, LV_PART_KNOB);
  lv_obj_set_style_arc_width(ring, ring_w, LV_PART_MAIN);
  lv_obj_set_style_arc_width(ring, ring_w, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(ring, white(), LV_PART_MAIN);
  lv_obj_set_style_arc_color(ring, deep(), LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(ring, true, LV_PART_INDICATOR);
  s.ring = ring;

  lv_obj_t *av = plain(ring);
  lv_obj_set_size(av, avatar, avatar);
  lv_obj_center(av);
  lv_obj_set_style_radius(av, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(av, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(av, s.color, 0);
  lv_obj_t *initial = text(av, s.kid_name.substr(0, 1), s.fonts.name, white());
  lv_obj_center(initial);

  int text_x = pad + ring_size + (small ? 10 : 16);
  lv_obj_t *name = text(scr, s.kid_name, s.fonts.name, ink());
  lv_obj_set_pos(name, text_x, header_h / 2 - lv_font_get_line_height(s.fonts.name) + 4);
  s.subtitle = text(scr, "", s.fonts.small, muted());
  lv_obj_set_pos(s.subtitle, text_x, header_h / 2 + 4);

  // Star pill on the right.
  lv_obj_t *pill = plain(scr);
  lv_obj_set_size(pill, LV_SIZE_CONTENT, small ? 40 : 54);
  lv_obj_set_style_bg_opa(pill, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(pill, white(), 0);
  lv_obj_set_style_radius(pill, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_pad_hor(pill, small ? 12 : 18, 0);
  lv_obj_set_style_pad_column(pill, 8, 0);
  lv_obj_set_flex_flow(pill, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(pill, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_align(pill, LV_ALIGN_TOP_RIGHT, -pad, (header_h - (small ? 40 : 54)) / 2);
  if (font_has(s.fonts.emoji_small, "\xE2\xAD\x90"))
    text(pill, "\xE2\xAD\x90", s.fonts.emoji_small, lv_color_hex(0xF59E0B));
  s.stars = text(pill, "0", s.fonts.body, ink());

  // Scrolling column of chore cards.
  lv_obj_t *list = plain(scr);
  lv_obj_add_flag(list, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(list, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);
  lv_obj_set_pos(list, 0, header_h);
  lv_obj_set_size(list, w, h - header_h);
  lv_obj_set_style_pad_hor(list, pad, 0);
  lv_obj_set_style_pad_bottom(list, pad, 0);
  lv_obj_set_style_pad_row(list, small ? 8 : 12, 0);
  lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
  s.list = list;

  build_celebration(scr, w);
}

inline void on_card_clicked(lv_event_t *e) { toggle((size_t) (uintptr_t) lv_event_get_user_data(e)); }

inline void render_list() {
  auto &s = state();
  bool small = lv_obj_get_width(s.screen) < 600;
  int card_h = small ? 64 : 84;
  int tile = small ? 44 : 58;
  int check = small ? 40 : 52;

  lv_arc_set_value(s.ring, s.tasks.empty() ? 0 : done_count() * 100 / (int) s.tasks.size());
  lv_label_set_text(s.subtitle, progress_text().c_str());
  lv_label_set_text(s.stars, std::to_string(stars_earned()).c_str());

  lv_obj_clean(s.list);
  for (size_t i = 0; i < s.tasks.size(); i++) {
    const Task &t = s.tasks[i];
    lv_obj_t *card = plain(s.list);
    lv_obj_set_size(card, lv_pct(100), card_h);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(card, white(), 0);
    lv_obj_set_style_bg_color(card, lv_color_hex(0xF3F4F6), LV_STATE_PRESSED);
    lv_obj_set_style_radius(card, small ? 14 : 18, 0);
    lv_obj_set_style_pad_hor(card, small ? 10 : 14, 0);
    lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(card, on_card_clicked, LV_EVENT_CLICKED, (void *) (uintptr_t) i);

    lv_obj_t *em = emoji_tile(card, t, tile, s.fonts.emoji);
    lv_obj_align(em, LV_ALIGN_LEFT_MID, 0, 0);

    lv_obj_t *col = plain(card);
    lv_obj_set_size(col, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_pad_left(col, tile + (small ? 10 : 16), 0);
    lv_obj_set_style_pad_right(col, check + 12, 0);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_align(col, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_remove_flag(col, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *title = text(col, t.title, s.fonts.body, t.done ? muted() : ink());
    lv_label_set_long_mode(title, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(title, lv_pct(100));
    if (t.done)
      lv_obj_set_style_text_decor(title, LV_TEXT_DECOR_STRIKETHROUGH, 0);

    std::string meta = pretty_time(t.time);
    if (t.points > 0)
      meta += std::string(meta.empty() ? "" : "   ") + std::to_string(t.points) + (t.points == 1 ? " star" : " stars");
    if (!meta.empty())
      text(col, meta, s.fonts.small, muted());

    lv_obj_t *ck = check_circle(card, check, t.done);
    lv_obj_align(ck, LV_ALIGN_RIGHT_MID, 0, 0);

    if (t.done)
      lv_obj_set_style_opa(em, LV_OPA_60, 0);
  }

  if (s.tasks.empty()) {
    lv_obj_t *l = text(s.list, "No chores today!", s.fonts.body, muted());
    lv_obj_set_style_pad_top(l, 40, 0);
    lv_obj_set_width(l, lv_pct(100));
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  }
}

// ---- round layout (1.28" and similar) ------------------------------------
inline void on_round_gesture(lv_event_t *e) {
  auto &s = state();
  if (s.tasks.empty())
    return;
  lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_active());
  int n = (int) s.tasks.size();
  if (dir == LV_DIR_LEFT)
    s.current = (s.current + 1) % n;
  else if (dir == LV_DIR_RIGHT)
    s.current = (s.current + n - 1) % n;
  else
    return;
  lv_indev_wait_release(lv_indev_active());
  render();
}

inline void build_round(lv_obj_t *scr) {
  auto &s = state();
  int w = lv_obj_get_width(scr);
  lv_obj_set_style_bg_color(scr, tint(), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(scr, on_round_gesture, LV_EVENT_GESTURE, nullptr);

  lv_obj_t *ring = lv_arc_create(scr);
  lv_obj_set_size(ring, w - 4, w - 4);
  lv_obj_center(ring);
  lv_arc_set_rotation(ring, 270);
  lv_arc_set_bg_angles(ring, 0, 360);
  lv_arc_set_range(ring, 0, 100);
  lv_obj_remove_flag(ring, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_opa(ring, LV_OPA_TRANSP, LV_PART_KNOB);
  lv_obj_set_style_arc_width(ring, 10, LV_PART_MAIN);
  lv_obj_set_style_arc_width(ring, 10, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(ring, white(), LV_PART_MAIN);
  lv_obj_set_style_arc_color(ring, deep(), LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(ring, true, LV_PART_INDICATOR);
  s.ring = ring;

  lv_obj_t *name = text(scr, s.kid_name, s.fonts.small, ink());
  lv_obj_align(name, LV_ALIGN_TOP_MID, 0, 22);
  s.subtitle = text(scr, "", s.fonts.small, muted());
  lv_obj_align(s.subtitle, LV_ALIGN_BOTTOM_MID, 0, -18);

  s.center = plain(scr);
  lv_obj_set_size(s.center, w - 50, w - 100);
  lv_obj_align(s.center, LV_ALIGN_CENTER, 0, 2);
  lv_obj_add_flag(s.center, LV_OBJ_FLAG_GESTURE_BUBBLE);

  build_celebration(scr, w);
}

inline void render_round() {
  auto &s = state();
  int n = (int) s.tasks.size();
  lv_arc_set_value(s.ring, n == 0 ? 0 : done_count() * 100 / n);
  if (n == 0)
    lv_label_set_text(s.subtitle, "");
  else
    lv_label_set_text(s.subtitle, (std::to_string(s.current + 1) + " / " + std::to_string(n)).c_str());

  lv_obj_clean(s.center);
  if (n == 0 || all_done()) {
    lv_obj_t *col = plain(s.center);
    lv_obj_set_size(col, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_center(col);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    if (n > 0 && font_has(s.fonts.emoji, "\xE2\xAD\x90"))
      text(col, "\xE2\xAD\x90", s.fonts.emoji, lv_color_hex(0xF59E0B));
    lv_obj_t *l = text(col, n == 0 ? "No chores today!" : "All done!", s.fonts.body, ink());
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    if (n > 0)
      text(col, std::to_string(stars_earned()) + " stars today", s.fonts.small, muted());
    if (n == 0)
      return;
  }
  if (n == 0 || all_done())
    return;

  if (s.current >= n)
    s.current = 0;
  const Task &t = s.tasks[s.current];

  lv_obj_t *em = emoji_tile(s.center, t, 52, s.fonts.emoji);
  lv_obj_align(em, LV_ALIGN_TOP_MID, 0, 0);
  lv_obj_add_flag(em, LV_OBJ_FLAG_GESTURE_BUBBLE);

  lv_obj_t *title = text(s.center, t.title, s.fonts.body, t.done ? muted() : ink());
  lv_label_set_long_mode(title, LV_LABEL_LONG_MODE_DOTS);
  lv_obj_set_size(title, lv_pct(100), lv_font_get_line_height(s.fonts.body) * 2);
  lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 58);
  if (t.done)
    lv_obj_set_style_text_decor(title, LV_TEXT_DECOR_STRIKETHROUGH, 0);

  // Big tap target around the check circle.
  lv_obj_t *btn = plain(s.center);
  lv_obj_set_size(btn, 80, 56);
  lv_obj_align(btn, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_obj_add_flag(btn, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(btn, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_add_event_cb(btn, on_card_clicked, LV_EVENT_CLICKED, (void *) (uintptr_t) s.current);
  lv_obj_t *ck = check_circle(btn, 46, t.done);
  lv_obj_center(ck);
}

// ---- shared --------------------------------------------------------------
inline void build(lv_obj_t *scr, Layout layout) {
  auto &s = state();
  s.screen = scr;
  s.layout = layout;
  lv_obj_clean(scr);
  s.celebration = nullptr;
  if (layout == LAYOUT_ROUND)
    build_round(scr);
  else
    build_list(scr);
  s.built = true;
  render();
}

inline void render() {
  auto &s = state();
  if (!s.built)
    return;
  if (s.layout == LAYOUT_ROUND)
    render_round();
  else
    render_list();
}

inline void toggle(size_t idx) {
  auto &s = state();
  if (idx >= s.tasks.size())
    return;
  bool was_all_done = all_done();
  Task &t = s.tasks[idx];
  t.done = !t.done;  // optimistic: Home Assistant pushes the real state back
  if (s.on_toggle)
    s.on_toggle(t.uid, t.done);
  bool now_all_done = all_done();
  if (s.layout == LAYOUT_ROUND && t.done && !now_all_done) {
    // Move on to the next chore that still needs doing.
    int n = (int) s.tasks.size();
    for (int k = 1; k < n; k++) {
      int j = (s.current + k) % n;
      if (!s.tasks[j].done) {
        s.current = j;
        break;
      }
    }
  }
  // Redraw after this event finishes: render() deletes the widget being tapped.
  lv_async_call([](void *) { render(); }, nullptr);
  if (now_all_done && !was_all_done)
    show_celebration();
}

// Feed format from Home Assistant: "T" + {"tasks":[{"u","t","e","d","p","h"}]}.
// The "T" keeps Home Assistant from turning the JSON back into a list.
inline bool parse_into(const std::string &raw_value, std::vector<Task> &out);

inline void set_json(const std::string &raw_value) {
  std::vector<Task> parsed;
  if (!parse_into(raw_value, parsed))
    return;  // "unknown", "unavailable" or "None": keep what we have
  auto &s = state();
  // Keep the same chore on screen when the list refreshes.
  std::string current_uid = (s.current < (int) s.tasks.size()) ? s.tasks[s.current].uid : "";
  s.tasks = std::move(parsed);
  s.current = 0;
  for (size_t i = 0; i < s.tasks.size(); i++)
    if (s.tasks[i].uid == current_uid)
      s.current = (int) i;
  render();
}

#ifndef KID_TASKS_NO_ESPHOME
inline bool parse_into(const std::string &raw_value, std::vector<Task> &out) {
  if (raw_value.empty() || raw_value[0] != 'T')
    return false;
  return esphome::json::parse_json(raw_value.substr(1), [&out](JsonObject root) -> bool {
    for (JsonObject o : root["tasks"].as<JsonArray>()) {
      Task t;
      t.uid = o["u"] | "";
      t.title = o["t"] | "";
      t.emoji = o["e"] | "";
      // Drop the emoji variation selector (U+FE0F): the font has no glyph for it.
      for (size_t k; (k = t.emoji.find("\xEF\xB8\x8F")) != std::string::npos;)
        t.emoji.erase(k, 3);
      t.time = o["h"] | "";
      t.done = o["d"] | false;
      t.points = o["p"] | 0;
      if (!t.uid.empty())
        out.push_back(t);
    }
    return true;
  });
}
#endif

}  // namespace kid_tasks
