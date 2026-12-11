// Shared task screen for every board. Parses the feed that the Home Assistant
// template sensor publishes and draws a Skylight-style chore view with LVGL.
//
// Two layouts:
//   LAYOUT_LIST:  a Skylight-style profile column: avatar, done count and
//                 stars, Morning/Afternoon/Evening/Chores filter circles, and
//                 chore rows that fill with the kid's color when checked.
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
  char section{'c'};  // 'm' morning, 'a' afternoon, 'e' evening routine, 'c' chore
  bool done{false};
  int points{0};
};

struct Fonts {
  const lv_font_t *name{nullptr};     // big text on the "All done" screen
  const lv_font_t *heading{nullptr};  // serif section headings: Morning, Chores...
  const lv_font_t *body{nullptr};     // chore titles, kid's name
  const lv_font_t *small{nullptr};    // counts in the pills
  const lv_font_t *tiny{nullptr};     // filter labels, times, stars on cards
  const lv_font_t *emoji{nullptr};    // chore emoji (monochrome)
  const lv_font_t *emoji_small{nullptr};  // filter circle icons
  const lv_font_t *emoji_tiny{nullptr};   // ✔ and ⭐ in the header pills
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
  lv_obj_t *filter_rings[4]{};
  lv_obj_t *filter_cols[4]{};
  bool hidden[4]{};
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
inline lv_color_t app_bg() { return lv_color_hex(0xDCE6F0); }
inline lv_color_t panel_bg() { return lv_color_hex(0xEEF3F8); }
inline lv_color_t row_bg() { return lv_color_mix(state().color, white(), 60); }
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
    lv_obj_set_style_border_width(c, 1, 0);
    lv_obj_set_style_border_color(c, lv_color_mix(state().color, white(), 70), 0);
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
// Sections in the order Skylight shows them.
inline const char *section_name(char sec) {
  switch (sec) {
    case 'm': return "Morning";
    case 'a': return "Afternoon";
    case 'e': return "Evening";
    default: return "Chores";
  }
}
inline const char *section_icon(char sec) {
  switch (sec) {
    case 'm': return "\xF0\x9F\x8C\x85";  // sunrise
    case 'a': return "\xE2\x98\x80";      // sun
    case 'e': return "\xF0\x9F\x8C\x99";  // crescent moon
    default: return "\xF0\x9F\xA7\xB9";   // broom
  }
}
static const char SECTIONS[4] = {'m', 'a', 'e', 'c'};

inline void on_filter_clicked(lv_event_t *e) {
  auto &s = state();
  int i = (int) (uintptr_t) lv_event_get_user_data(e);
  s.hidden[i] = !s.hidden[i];
  lv_async_call([](void *) { render(); }, nullptr);
}

inline lv_obj_t *pill(lv_obj_t *parent, const char *icon, lv_color_t icon_color, lv_obj_t **value_out) {
  auto &s = state();
  lv_obj_t *p = plain(parent);
  lv_obj_set_size(p, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(p, white(), 0);
  lv_obj_set_style_radius(p, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_pad_hor(p, 10, 0);
  lv_obj_set_style_pad_ver(p, 2, 0);
  lv_obj_set_style_pad_column(p, 5, 0);
  lv_obj_set_flex_flow(p, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(p, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  if (font_has(s.fonts.emoji_tiny, icon))
    text(p, icon, s.fonts.emoji_tiny, icon_color);
  *value_out = text(p, "0", s.fonts.small, ink());
  return p;
}

inline void build_list(lv_obj_t *scr) {
  auto &s = state();
  int w = lv_obj_get_width(scr);
  int h = lv_obj_get_height(scr);
  bool small = w < 600;
  int margin = small ? 6 : 12;
  int pad = small ? 10 : 16;
  int avatar = small ? 40 : 52;
  int filter = small ? 38 : 50;
  int header_h = small ? 74 : 96;

  lv_obj_set_style_bg_color(scr, app_bg(), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  // The pale rounded "column" that holds everything, like a Skylight profile column.
  lv_obj_t *panel = plain(scr);
  lv_obj_set_pos(panel, margin, margin);
  lv_obj_set_size(panel, w - 2 * margin, h - 2 * margin);
  lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(panel, panel_bg(), 0);
  lv_obj_set_style_radius(panel, small ? 18 : 26, 0);
  int pw = w - 2 * margin, ph = h - 2 * margin;

  // Avatar, name and the ✔ / ⭐ pills.
  lv_obj_t *av = plain(panel);
  lv_obj_set_size(av, avatar, avatar);
  lv_obj_set_pos(av, pad, pad);
  lv_obj_set_style_radius(av, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(av, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(av, s.color, 0);
  lv_obj_center(text(av, s.kid_name.substr(0, 1), s.fonts.body, white()));

  lv_obj_t *who = plain(panel);
  lv_obj_set_size(who, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_pos(who, pad + avatar + 10, pad - 2);
  lv_obj_set_flex_flow(who, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(who, 4, 0);
  text(who, s.kid_name, s.fonts.body, ink());
  lv_obj_t *pills = plain(who);
  lv_obj_set_size(pills, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(pills, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(pills, 6, 0);
  pill(pills, "\xE2\x9C\x94", deep(), &s.subtitle);
  pill(pills, "\xE2\xAD\x90", lv_color_hex(0xE0A100), &s.stars);

  // Morning / Afternoon / Evening / Chores filter circles with progress rings.
  lv_obj_t *filters = plain(panel);
  lv_obj_set_size(filters, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_align(filters, LV_ALIGN_TOP_RIGHT, -pad, pad - 4);
  lv_obj_set_flex_flow(filters, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(filters, small ? 0 : 10, 0);
  for (int i = 0; i < 4; i++) {
    lv_obj_t *col = plain(filters);
    lv_obj_set_size(col, filter + (small ? 22 : 14), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_flag(col, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(col, on_filter_clicked, LV_EVENT_CLICKED, (void *) (uintptr_t) i);
    lv_obj_t *ring = lv_arc_create(col);
    lv_obj_set_size(ring, filter, filter);
    lv_arc_set_rotation(ring, 270);
    lv_arc_set_bg_angles(ring, 0, 360);
    lv_arc_set_range(ring, 0, 100);
    lv_arc_set_value(ring, 0);
    lv_obj_remove_flag(ring, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(ring, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_pad_all(ring, 0, LV_PART_KNOB);
    lv_obj_set_style_arc_width(ring, 3, LV_PART_MAIN);
    lv_obj_set_style_arc_width(ring, 3, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(ring, line_gray(), LV_PART_MAIN);
    lv_obj_set_style_arc_color(ring, deep(), LV_PART_INDICATOR);
    lv_obj_t *dot = plain(ring);
    lv_obj_set_size(dot, filter - 10, filter - 10);
    lv_obj_center(dot);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(dot, white(), 0);
    if (font_has(s.fonts.emoji_small, section_icon(SECTIONS[i])))
      lv_obj_center(text(dot, section_icon(SECTIONS[i]), s.fonts.emoji_small, deep()));
    text(col, section_name(SECTIONS[i]), s.fonts.tiny, muted());
    s.filter_rings[i] = ring;
    s.filter_cols[i] = col;
  }

  // Scrolling content: section headings and chore rows in two columns.
  lv_obj_t *list = plain(panel);
  lv_obj_add_flag(list, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(list, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);
  lv_obj_set_pos(list, 0, header_h);
  lv_obj_set_size(list, pw, ph - header_h);
  lv_obj_set_style_pad_hor(list, pad, 0);
  lv_obj_set_style_pad_bottom(list, pad, 0);
  lv_obj_set_style_pad_row(list, small ? 6 : 8, 0);
  lv_obj_set_style_pad_column(list, small ? 6 : 10, 0);
  lv_obj_set_flex_flow(list, LV_FLEX_FLOW_ROW_WRAP);
  s.list = list;

  build_celebration(scr, w);
}

inline void on_card_clicked(lv_event_t *e) { toggle((size_t) (uintptr_t) lv_event_get_user_data(e)); }

// One chore: a rounded row that fills with the kid's color when done, with
// the chore's emoji on the left when it has one. All rows are the same
// height so the two columns line up.
inline void chore_row(lv_obj_t *parent, size_t idx, int width, bool small) {
  auto &s = state();
  const Task &t = s.tasks[idx];
  bool has_emoji = font_has(s.fonts.emoji_small, t.emoji);
  int check = small ? 26 : 32;
  int icon_w = has_emoji ? (small ? 30 : 38) : 0;

  lv_obj_t *row = plain(parent);
  lv_obj_set_size(row, width, small ? 44 : 56);
  lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(row, t.done ? s.color : row_bg(), 0);
  lv_obj_set_style_bg_color(row, t.done ? deep() : lv_color_mix(s.color, white(), 90), LV_STATE_PRESSED);
  lv_obj_set_style_radius(row, small ? 12 : 16, 0);
  lv_obj_set_style_pad_hor(row, small ? 10 : 14, 0);
  lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(row, on_card_clicked, LV_EVENT_CLICKED, (void *) (uintptr_t) idx);

  lv_color_t fg = t.done ? white() : ink();
  if (has_emoji) {
    lv_obj_t *em = text(row, t.emoji, s.fonts.emoji_small, t.done ? white() : deep());
    lv_obj_align(em, LV_ALIGN_LEFT_MID, 0, 0);
  }
  lv_obj_t *col = plain(row);
  lv_obj_set_size(col, lv_pct(100), LV_SIZE_CONTENT);
  lv_obj_set_style_pad_left(col, icon_w, 0);
  lv_obj_set_style_pad_right(col, check + 8, 0);
  lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
  lv_obj_align(col, LV_ALIGN_LEFT_MID, 0, 0);
  lv_obj_t *title = text(col, t.title, s.fonts.body, fg);
  lv_label_set_long_mode(title, LV_LABEL_LONG_MODE_DOTS);
  lv_obj_set_width(title, lv_pct(100));
  std::string meta = pretty_time(t.time);
  if (!meta.empty() && !small)
    text(col, meta, s.fonts.tiny, t.done ? white() : muted());

  lv_obj_t *ck = check_circle(row, check, t.done);
  lv_obj_align(ck, LV_ALIGN_RIGHT_MID, 0, 0);
}

inline void render_list() {
  auto &s = state();
  bool small = lv_obj_get_width(s.screen) < 600;
  int pad = small ? 10 : 16;
  int gap = small ? 6 : 10;
  lv_obj_update_layout(s.list);
  int inner = lv_obj_get_width(s.list) - 2 * pad;
  int half = (inner - gap) / 2;

  lv_label_set_text(s.subtitle, (std::to_string(done_count()) + "/" + std::to_string(s.tasks.size())).c_str());
  lv_label_set_text(s.stars, std::to_string(stars_earned()).c_str());

  lv_obj_clean(s.list);
  bool any = false;
  for (int i = 0; i < 4; i++) {
    char sec = SECTIONS[i];
    int total = 0, done = 0;
    for (auto &t : s.tasks)
      if (t.section == sec) {
        total++;
        done += t.done ? 1 : 0;
      }
    lv_arc_set_value(s.filter_rings[i], total ? done * 100 / total : 0);
    lv_obj_set_style_opa(s.filter_cols[i], s.hidden[i] || total == 0 ? LV_OPA_40 : LV_OPA_COVER, 0);
    if (total == 0 || s.hidden[i])
      continue;
    any = true;
    lv_obj_t *head = text(s.list, section_name(sec), s.fonts.heading, ink());
    lv_obj_set_width(head, lv_pct(100));
    lv_obj_set_style_pad_top(head, small ? 2 : 4, 0);
    for (size_t k = 0; k < s.tasks.size(); k++)
      if (s.tasks[k].section == sec)
        chore_row(s.list, k, small ? inner : half, small);
  }
  if (!any) {
    lv_obj_t *l = text(s.list, s.tasks.empty() ? "No chores today!" : "Tap a circle above to show chores",
                       s.fonts.body, muted());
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
  lv_obj_set_style_bg_color(scr, panel_bg(), 0);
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
  lv_obj_set_style_arc_color(ring, app_bg(), LV_PART_MAIN);
  lv_obj_set_style_arc_color(ring, s.color, LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(ring, true, LV_PART_INDICATOR);
  s.ring = ring;

  lv_obj_t *name = text(scr, s.kid_name, s.fonts.tiny, muted());
  lv_obj_align(name, LV_ALIGN_TOP_MID, 0, 16);
  s.subtitle = text(scr, "", s.fonts.tiny, muted());
  lv_obj_align(s.subtitle, LV_ALIGN_BOTTOM_MID, 0, -14);

  s.center = plain(scr);
  lv_obj_set_size(s.center, w - 64, w - 96);
  lv_obj_align(s.center, LV_ALIGN_CENTER, 0, 4);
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

  // Section name above, then the chore as a rounded card that fills with
  // the kid's color once it's done.
  lv_obj_t *sec = text(s.center, section_name(t.section), s.fonts.heading, ink());
  lv_obj_align(sec, LV_ALIGN_TOP_MID, 0, -6);
  lv_obj_add_flag(sec, LV_OBJ_FLAG_GESTURE_BUBBLE);

  lv_obj_t *card = plain(s.center);
  lv_obj_set_size(card, lv_pct(100), 92);
  lv_obj_align(card, LV_ALIGN_TOP_MID, 0, 24);
  lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(card, t.done ? s.color : row_bg(), 0);
  lv_obj_set_style_radius(card, 16, 0);
  lv_obj_set_style_pad_all(card, 6, 0);
  lv_obj_add_flag(card, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(card, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  if (font_has(s.fonts.emoji, t.emoji))
    text(card, t.emoji, s.fonts.emoji, t.done ? white() : deep());
  lv_obj_t *title = text(card, t.title, s.fonts.body, t.done ? white() : ink());
  lv_label_set_long_mode(title, LV_LABEL_LONG_MODE_DOTS);
  lv_obj_set_width(title, lv_pct(100));
  lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);

  // Big tap target around the check circle.
  lv_obj_t *btn = plain(s.center);
  lv_obj_set_size(btn, 80, 50);
  lv_obj_align(btn, LV_ALIGN_BOTTOM_MID, 0, 6);
  lv_obj_add_flag(btn, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(btn, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_add_event_cb(btn, on_card_clicked, LV_EVENT_CLICKED, (void *) (uintptr_t) s.current);
  lv_obj_t *ck = check_circle(btn, 42, t.done);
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
      const char *sec = o["s"] | "c";
      t.section = sec[0] ? sec[0] : 'c';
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
