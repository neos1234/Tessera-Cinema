#include "tessera_cinema.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace esphome::tessera_cinema {

using tessera::Font;
namespace ui = tessera::ui;

struct Film {
  uint32_t id{0};
  float rating{0};
  char title[72]{};
  char poster[64]{};
};

class CatalogueTile : public tessera::Tile {
 public:
  explicit CatalogueTile(TesseraCinema *plugin) : plugin_(plugin) {}

  void create(const tessera::TileContext &c) override {
    width_ = c.width;
    height_ = c.height;
    player_ = c.options["player"] | "";
    script_ = c.options["script"] | "";

    poster_ = ui::picture(c.parent);
    title_ = ui::label(c.parent, Font::TITLE, theme::INK);
    rating_ = ui::label(c.parent, Font::BODY, theme::MUTED);
    note_ = ui::label(c.parent, Font::BODY, theme::MUTED);

    lv_obj_set_width(title_, width_);
    lv_obj_set_width(rating_, width_);
    lv_obj_set_width(note_, width_);
    lv_obj_set_style_text_align(title_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_align(rating_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_align(note_, LV_TEXT_ALIGN_CENTER, 0);

    const int pad = ui::px(6);
    const int title_h = ui::line_height(Font::TITLE) * 2;
    const int body_h = ui::line_height(Font::BODY);
    const int text_h = title_h + 2 * body_h + 3 * pad;
    const int room_h = std::max(1, height_ - text_h);
    const int poster_w = std::max(1, std::min(width_ - 2 * pad, room_h * 2 / 3));
    const int poster_h = poster_w * 3 / 2;
    const int content_h = poster_h + text_h;
    const int top = std::max(0, (height_ - content_h) / 2);

    lv_obj_set_size(poster_, poster_w, poster_h);
    lv_obj_set_pos(poster_, (width_ - poster_w) / 2, top);
    lv_obj_set_pos(title_, 0, top + poster_h + pad);
    lv_obj_set_height(title_, title_h);
    lv_obj_set_pos(rating_, 0, top + poster_h + pad + title_h);
    lv_obj_set_height(rating_, body_h);
    lv_obj_set_pos(note_, 0, height_ - body_h);
    lv_obj_set_height(note_, body_h);
    ui::set_text(note_, plugin_->text("waiting"));
  }

  void on_state(JsonObjectConst data) override {
    wait_ = data["wait"] | "";
    stale_ = data["stale"] | false;
    films_.clear();
    for (JsonObjectConst item : data["items"].as<JsonArrayConst>()) {
      Film f;
      f.id = item["id"] | 0u;
      f.rating = item["rating"] | 0.0f;
      snprintf(f.title, sizeof(f.title), "%s", item["title"] | "");
      snprintf(f.poster, sizeof(f.poster), "%s", item["poster"] | "");
      if (f.id && f.title[0]) films_.push_back(f);
    }
    if (index_ >= films_.size()) index_ = 0;
    paint();
  }

  void on_theme() override {
    ui::set_color(title_, theme::INK);
    ui::set_color(rating_, theme::MUTED);
    ui::set_color(note_, theme::MUTED);
    paint();
  }

  void on_tap() override {
    if (films_.empty()) return;
    const tessera::Point p = tessera::tap_point();
    if (p.x >= 0 && p.x < width_ / 3) {
      index_ = (index_ + films_.size() - 1) % films_.size();
      paint();
    } else if (p.x >= (width_ * 2) / 3) {
      index_ = (index_ + 1) % films_.size();
      paint();
    } else {
      play_selected();
    }
  }

 private:
  void paint() {
    if (films_.empty()) {
      ui::set_picture(poster_, "", tessera::Fit::COVER);
      ui::set_text(title_, "");
      ui::set_text(rating_, "");
      ui::set_text(note_, plugin_->text(wait_.empty() ? "empty" : "waiting"));
      return;
    }

    const Film &f = films_[index_];
    const std::string address = f.poster[0]
        ? std::string("https://image.tmdb.org/t/p/w500") + f.poster : "";
    ui::set_picture(poster_, address, tessera::Fit::COVER);
    ui::set_text(title_, f.title);

    char score[24];
    snprintf(score, sizeof(score), "%.1f / 10", f.rating);
    ui::set_text(rating_, score);
    ui::set_text(note_, stale_ ? plugin_->text("stale") : plugin_->text("browse_hint"));
  }

  void play_selected() {
    if (script_.empty() || player_.empty()) {
      ui::set_text(note_, plugin_->text("choose_devices"));
      return;
    }

    const Film &f = films_[index_];
    JsonDocument fields;
    fields["variables"]["tmdb_id"] = f.id;
    fields["variables"]["film_title"] = f.title;
    fields["variables"]["player_entity"] = player_;

    if (tessera::action("script.turn_on", script_, fields.as<JsonObjectConst>())) {
      ui::set_text(note_, plugin_->text("sent"));
    } else {
      ui::set_text(note_, plugin_->text("send_failed"));
    }
  }

  TesseraCinema *plugin_;
  int width_{0}, height_{0};
  size_t index_{0};
  bool stale_{false};
  std::string player_, script_, wait_;
  std::vector<Film> films_;
  lv_obj_t *poster_{}, *title_{}, *rating_{}, *note_{};
};

void TesseraCinema::setup() {
  add_tile("catalogue", [this]() { return new CatalogueTile(this); });
  add_tile("search", [this]() { return new CatalogueTile(this); });
}

}  // namespace esphome::tessera_cinema
