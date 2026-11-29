#include "tessera_cinema.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace esphome::tessera_cinema {

using tessera::Font;
namespace ui = tessera::ui;

struct Film {
  std::string title;
  std::string stream_url;
};

class CatalogueTile : public tessera::Tile {
 public:
  explicit CatalogueTile(TesseraCinema *plugin) : plugin_(plugin) {}

  void create(const tessera::TileContext &c) override {
    width_ = c.width;
    height_ = c.height;
    player_ = c.options["player"] | "";

    title_ = ui::text(c.parent, Font::TITLE, theme::INK);
    status_ = ui::text(c.parent, Font::BODY, theme::MUTED);
    lv_obj_set_width(title_, width_);
    lv_obj_set_width(status_, width_);
    lv_obj_set_height(title_, std::max(ui::line_height(Font::TITLE) * 3, height_ / 3));
    lv_obj_set_height(status_, ui::line_height(Font::BODY) * 3);
    lv_obj_set_pos(title_, 0, std::max(0, height_ / 3));
    lv_obj_set_pos(status_, 0, std::min(height_ - ui::line_height(Font::BODY) * 3,
                                       height_ * 2 / 3));
    ui::set_text(title_, "Filmix");
    ui::set_text(status_, plugin_->text("engine_not_ready"));
  }

  void on_state(JsonObjectConst data) override {
    films_.clear();
    for (JsonObjectConst item : data["items"].as<JsonArrayConst>()) {
      Film film;
      film.title = item["title"] | "";
      film.stream_url = item["stream_url"] | "";
      if (!film.title.empty()) films_.push_back(std::move(film));
    }
    if (index_ >= films_.size()) index_ = 0;
    paint();
  }

  void on_theme() override {
    ui::set_color(title_, theme::INK);
    ui::set_color(status_, theme::MUTED);
  }

  void on_tap() override {
    if (films_.empty()) return;
    const auto point = tessera::tap_point();
    if (point.x < width_ / 3) {
      index_ = (index_ + films_.size() - 1) % films_.size();
      paint();
    } else if (point.x >= (width_ * 2) / 3) {
      index_ = (index_ + 1) % films_.size();
      paint();
    } else {
      play_selected();
    }
  }

 private:
  void paint() {
    if (films_.empty()) {
      ui::set_text(title_, "Filmix");
      ui::set_text(status_, plugin_->text("engine_not_ready"));
      return;
    }
    ui::set_text(title_, films_[index_].title);
    ui::set_text(status_, plugin_->text("tap_to_play"));
  }

  void play_selected() {
    if (player_.empty()) {
      ui::set_text(status_, plugin_->text("choose_player"));
      return;
    }
    const Film &film = films_[index_];
    if (film.stream_url.empty()) {
      ui::set_text(status_, plugin_->text("stream_not_resolved"));
      return;
    }

    JsonDocument fields;
    fields["media_content_id"] = film.stream_url;
    fields["media_content_type"] = "video";
    if (tessera::action("media_player.play_media", player_, fields.as<JsonObjectConst>())) {
      ui::set_text(status_, plugin_->text("playback_sent"));
    } else {
      ui::set_text(status_, plugin_->text("playback_failed"));
    }
  }

  TesseraCinema *plugin_;
  int width_{0}, height_{0};
  size_t index_{0};
  std::string player_;
  std::vector<Film> films_;
  lv_obj_t *title_{nullptr};
  lv_obj_t *status_{nullptr};
};

void TesseraCinema::setup() {
  add_tile("catalogue", [this]() { return new CatalogueTile(this); });
}

}  // namespace esphome::tessera_cinema
