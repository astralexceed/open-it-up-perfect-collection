// Perfect Collection's selection: a row of mode bars, then the chosen mode's row of song
// bars, two of them marked at a time.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

#include "core/machine.h"

namespace piu {
namespace {

constexpr int kStateSongLoad = 1;

constexpr int kSelectTrack = 2;  // The selection's music, AUDIO\002.AUD.

// Sound calls of the selection: effect, channel.
constexpr int kSoundConfirm = 4, kChannelConfirm = 3;
constexpr int kSoundStart = 3, kChannelStart = 2;
constexpr int kSoundMove = 0x10, kChannelMove = 4;

// The players' state, one layer of the screen's BGA (099.dat or 098.dat, the same layers
// in both) at its frame + frame % 30. P1, then P2: in, in once a choice is marked,
// DOUBLE or REMIXDB (the other side), with credits, without.
struct PlayerLayer {
  int layer, t;
};
constexpr PlayerLayer kPlayers[2][5] = {{{13, 360}, {14, 420}, {19, 510}, {12, 300}, {11, 240}},
                                        {{17, 360}, {18, 420}, {20, 510}, {16, 300}, {15, 240}}};
// Port: the loading of phase 4 is instant here, so the screen is held instead. At the first
// stage the original reads 098.DAT, 90.DAT and the mode's 09x.DAT (about 2 MB) from the CD
// with the last picture of 097.dat on screen: about 2 s, estimated as The Collection's 3.5 MB
// were 3 to 4 s. LOAD1-4 from the 2nd stage on: 4 s, the author's choice in The Collection.
constexpr int kHoldListLoad = 120;
constexpr int kHoldStagePicture = 240;

// Pieces of arrow541.sp2.
constexpr int kPieceMirror = 0x18, kPieceRandom = 0x1e;

// The panels of the selection, in order: up-left, up-right, down-left, down-right.
constexpr std::uint32_t kChoicePanels[4] = {input::kUpLeft, input::kUpRight, input::kDownLeft, input::kDownRight};

// The flags of each mode, in the engine's bits (see kModeCrazy). Mode 1 EASY, 2 HARD,
// 3 REMIX, 4 DOUBLE, 5 BATTLE, 6 CRAZY; REMIXDB is 0x820 and REMIXCZ 0x410 | kModeCrazy.
// (The binary: 0x10, 0x20, 0x100, 0x80, 0x40, 0x400; REMIXDB 0x200, REMIXCZ 0x800.)
constexpr std::uint32_t kModeBits[7] = {0, 0x110, 0x210, 0x410, 0x20, 0x40, kModeCrazy | 0x10};
// The mode of each place of the MENU list, fixed in the program whatever the list holds:
// DOUBLE (BATTLE with two players), EASY, HARD, REMIX, CRAZY.
constexpr int kMenuModes[5] = {4, 1, 2, 3, 6};
// 099.dat: the layer behind the mode screen, by the mode marked (none, EZ, HD, NR, DB, BT, CZ).
constexpr int kModeLayer[7] = {0, 3, 1, 2, 4, 6, 5};
// 097.dat: the first frame of each mode's picture when it is chosen.
constexpr int kModeOutFrame[7] = {0, 0, 120, 360, 240, 480, 600};
// The BGA that turns behind each mode's list.
constexpr const char* kListBga[7] = {"091", "091", "092", "094", "093", "095", "096"};

// The jackets' table: CD01 to CD26, four songs each, two by two in the texture, and five
// more entries for the songs that borrow another's jacket. The first entry that holds a
// song gives its jacket: 112 and 226 share CD26's second one.
constexpr int kJacketEntries = 30;
constexpr int kJacketSheet[kJacketEntries] = {1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14, 15,
                                              16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 26, 26, 6,  11};
constexpr int kJacketSongs[kJacketEntries][4] = {
    {101, 102, 103, 104}, {105, 106, 107, 108}, {109, 110, 111, 328}, {113, 114, 115, 116}, {117, 118, 119, 201},
    {202, 203, 204, 205}, {206, 207, 208, 210}, {211, 212, 213, 214}, {215, 216, 217, 218}, {219, 220, 221, 223},
    {224, 225, 301, 302}, {303, 304, 305, 306}, {307, 308, 309, 310}, {311, 312, 313, 314}, {315, 316, 317, 318},
    {319, 320, 321, 322}, {323, 324, 325, 326}, {327, 401, 402, 403}, {404, 405, 406, 407}, {408, 409, 410, 411},
    {412, 413, 414, 415}, {501, 502, 503, 504}, {505, 506, 507, 508}, {509, 510, 511, 512}, {513, 514, 515, 516},
    {517, 0, 0, 0},       {0, 226, 0, 0},       {0, 112, 0, 0},       {0, 0, 0, 329},       {0, 330, 0, 0}};
// The bars: BAR01 to BAR14, eight a texture, one above the other. BAR14 also holds the
// mode bars (1 BATTLE, 2 DOUBLE, 3 EASY, 4 HARD, 5 REMIX, 6 CRAZY, as the MENU list
// gives them). 224 is there twice; the first one counts.
constexpr int kBarSheets = 14;
constexpr int kBarSongs[kBarSheets][8] = {
    {101, 102, 103, 104, 105, 106, 107, 108}, {109, 110, 111, 112, 113, 114, 115, 201},
    {202, 203, 204, 205, 206, 207, 208, 210}, {211, 212, 213, 214, 215, 216, 217, 218},
    {226, 301, 302, 303, 304, 305, 306, 307}, {308, 309, 310, 311, 312, 313, 314, 315},
    {316, 317, 318, 319, 320, 321, 328, 329}, {401, 402, 403, 404, 405, 406, 407, 408},
    {409, 410, 411, 412, 413, 414, 116, 117}, {118, 119, 219, 220, 221, 223, 224, 224},
    {225, 322, 323, 324, 325, 326, 330, 327}, {415, 501, 502, 503, 504, 505, 506, 507},
    {508, 509, 510, 511, 512, 513, 514, 515}, {516, 517, 1, 2, 3, 4, 5, 6}};

std::string three_digits(int n) {
  char text[16];
  std::snprintf(text, sizeof text, "%03d", n);
  return text;
}

}  // namespace

StageCfg parse_stage_cfg(const std::string& text) {
  // strtok on " \n\r\t" for the first word of each line; a T line goes on with ":\n\r",
  // an S line with " \n\r\t". MODE keeps where each list starts (up to nine) and END closes them.
  StageCfg cfg;
  int modes = 0;
  int first[9] = {};
  std::size_t at = 0;
  const auto token = [](const std::string& line, std::size_t& i, const char* separators) {
    while (i < line.size() && std::strchr(separators, line[i]) != nullptr) ++i;
    std::size_t j = i;
    while (j < line.size() && std::strchr(separators, line[j]) == nullptr) ++j;
    std::string word = line.substr(i, j - i);
    i = j < line.size() ? j + 1 : j;
    return word;
  };
  while (at < text.size()) {
    std::size_t end = text.find('\n', at);
    if (end == std::string::npos) end = text.size();
    const std::string line = text.substr(at, end - at);
    at = end + 1;
    std::size_t i = 0;
    const std::string head = token(line, i, " \n\r\t");
    if (head == "S") {
      StageSong song;
      song.level = std::atoi(token(line, i, " \n\r\t").c_str()) & 0xff;
      if (song.level != 0) {
        if (song.level > 11) {
          song.flag = 1;
          song.level -= 10;
        }
        song.id = std::atoi(token(line, i, " \n\r\t").c_str()) & 0xffff;
      }
      cfg.songs.push_back(song);
    } else if (head == "T") {
      StageTitle title;
      title.id = std::atoi(token(line, i, ":\n\r").c_str());
      title.bpm = static_cast<float>(std::atof(token(line, i, ":\n\r").c_str()));
      title.name = token(line, i, ":\n\r");
      cfg.titles.push_back(title);
    } else if (head == "MODE") {
      if (modes <= 8) first[modes++] = static_cast<int>(cfg.songs.size());
    }
  }
  for (int k = 0; k < kLists; ++k) {
    if (k + 1 < modes) {
      cfg.first[k] = first[k];
      cfg.count[k] = first[k + 1] - first[k];
    }
  }
  return cfg;
}

int Machine::countdown() const { return 0x1e - static_cast<int>(since_reset_ / 0xf0); }

void Machine::select_play(Gl2D& gl) {
  if ((pressed_ & input::kTest) != 0) {
    state_ = 0x1c;
    return;
  }
  switch (select_phase_) {
    case 0: select_load(); break;
    case 1: select_mode_in(gl); break;
    case 2: select_mode(gl); break;
    case 3: select_mode_out(gl); break;
    case 4: select_list_load(gl); break;
    case 5:
      select_phase_ = 6;
      since_reset_ = 0;
      select_frame_ = 0;
      break;
    case 6: select_list(gl); break;
    case 7: select_list_start(); break;
    default: break;
  }
  // In the phases 2 and 6 a player can still join, and the pads type codes.
  if (select_phase_ == 2 || select_phase_ == 6) {
    select_join();
    select_codes();
  }
  ++select_frame_;
  ++select_background_;
}

void Machine::load_sheets(bool menu) {
  // The mode screen reads 91.dat, which holds BAR14 alone (the mode bars); the list reads
  // 90.dat: the jackets and BAR01 to BAR14. Each loading first frees the textures of the one
  // before.
  for (Texture& t : jackets_) t = Texture{};
  for (Texture& t : bars_) t = Texture{};
  if (menu) {
    bars_[13] = host_.texture("png/91/bar14");
    return;
  }
  for (int i = 0; i < kJacketEntries; ++i) {
    char name[24];
    std::snprintf(name, sizeof name, "png/90/cd%02d", kJacketSheet[i]);
    jackets_[i] = host_.texture(name);
  }
  for (int i = 0; i < kBarSheets; ++i) {
    char name[24];
    std::snprintf(name, sizeof name, "png/90/bar%02d", i + 1);
    bars_[i] = host_.texture(name);
  }
}

void Machine::select_load() {
  // 099.dat (its 02.tga for the countdown), 097.dat and 91.dat; the music.
  host_.stop_track();
  load_bga(screen_, "099");
  digits_ = host_.texture("png/099/02");
  load_bga(menu_, "097");
  load_sheets(true);
  bga_color(1, 1);
  select_frame_ = 0;
  select_mode_ = 0;
  select_choice_ = -1;
  select_last_ = -1;
  select_phase_ = 1;
  list_offset_ = 1;
  host_.play_track(kSelectTrack);
}

void Machine::draw_players(Gl2D& gl) {
  // One layer per player, at its frame + frame % 30.
  const int k = select_frame_ % 0x1e;
  const bool chosen = select_choice_ != -1;
  for (int p = 0; p < 2; ++p) {
    int row = 4;
    if ((players_ & (1u << p)) != 0) {
      row = chosen ? 1 : 0;
    } else if ((players_ & 0x20) != 0) {
      row = 2;
    } else if (credits() != 0) {
      row = 3;
    }
    draw_layer(gl, screen_, kPlayers[p][row].layer, kPlayers[p][row].t + k);
  }
}

void Machine::draw_modifiers(Gl2D& gl) {
  // The icons of the codes, the stage and the DEMO mark.
  gl.color(1, 1, 1, 1);
  if ((players_ & 0x40) == 0) {
    if ((players_ & 0x1000) != 0) ui_.piece(gl, 4, 0x118, kPieceMirror);
    if ((players_ & 0x2000) != 0) ui_.piece(gl, 4, 0x118, kPieceRandom);
  }
  // Each player's modifiers down his side (P1 x 4, P2 x 600); DOUBLE shows them once.
  for (int k = 0; k < 2; ++k) {
    if ((players_ & 0x20) != 0 && (players_ & (k == 0 ? 2u : 1u)) != 0) continue;
    const std::uint32_t m = mods_[k];
    const int x = k == 0 ? 4 : 600;
    if ((m & 0x0e) != 0) ui_.piece(gl, x, 0xf0, 0x1b);   // speed
    if ((m & 0x200) != 0) ui_.piece(gl, x, 0xf0, 0x32);  // random speed
    if ((m & 0x10) != 0) ui_.piece(gl, x, 200, 0x1a);    // VANISH
    if ((m & 0x100) != 0) ui_.piece(gl, x, 200, 0x23);   // APPEAR
    if ((m & 0x20) != 0) ui_.piece(gl, x, 0xa0, 0x19);   // MIRROR
    if ((m & 0x40) != 0) ui_.piece(gl, x, 0x78, 0x20);   // RANDOM
    if ((m & 0x80) != 0) ui_.piece(gl, x, 0x50, 0x1f);   // no arrows
  }
  if (state_ != 2 || game_phase_ != 0) return;
  // The stage, at (279, 440): 0x2c 1st, 0x2d 2nd, 0x2e the last (always in EVENT, and the
  // 2nd of REMIX), 0x2f the 4th.
  int piece = -1;
  switch (stage_) {
    case 0: piece = config_.game_mode == 1 ? 0x2e : 0x2c; break;
    case 1: piece = (players_ & 0xc00) != 0 ? 0x2e : 0x2d; break;
    case 2: piece = 0x2e; break;
    case 3: piece = 0x2f; break;
    default: break;
  }
  if (piece >= 0) ui_.piece(gl, 0x117, 0x1b8, piece);
  if ((players_ & 0x100000) != 0) {
    // DEMO, blinking, at (120, 20) and (520, 20): piece 38 of arrow542.
    if (steady_hud_) {
      // Anti screen burn: blends like the two frames together (0.5 * yellow + 0.5 * half black).
      gl.color(0.6667f, 0.6667f, 0.1333f, 0.75f);
    } else if (game_frame_ % 2 != 0) {
      gl.color(1, 1, 0.2f, 1);
    } else {
      gl.color(0, 0, 0, 0.5f);
    }
    gl.push();
    gl.translate(120, 20);
    if (38 < static_cast<int>(ui_.arrow542.pieces.size())) draw_piece(gl, ui_.arrow542.pieces[38]);
    gl.translate(400, 0);
    if (38 < static_cast<int>(ui_.arrow542.pieces.size())) draw_piece(gl, ui_.arrow542.pieces[38]);
    gl.pop();
  }
}

void Machine::draw_countdown(Gl2D& gl, int seconds) {
  // In yellow, two cells of 48x40 of the screen's 02.tga (five a row from
  // v = 0.6328), the units at (584, 429) and the tens 40 px to their left.
  if (!digits_.valid()) return;
  gl.color(1, 1, 0, 1);
  int value = seconds;
  int x = 0x248;
  for (int i = 0; i < 2; ++i) {
    const int d = value % 10;
    const float u0 = static_cast<float>(d % 5) * 0.1875f;
    const float v0 = static_cast<float>(d / 5) * 0.15625f + 0.6328125f;
    const float u1 = u0 + 0.1875f, v1 = v0 + 0.15625f;
    const auto fx = static_cast<float>(x);
    gl.tile(digits_.id, digits_.width, digits_.height, {fx, 0x1ad + 40, u0, v0}, {fx, 0x1ad, u0, v1}, {fx + 48, 0x1ad, u1, v1},
            {fx + 48, 0x1ad + 40, u1, v0});
    value /= 10;
    x -= 0x28;
  }
}

void Machine::draw_layer(Gl2D& gl, const LoadedBga& bga, int layer, int t) {
  if (!bga.player) return;
  bga.player->draw_layer(gl.list(), layer, static_cast<float>(t < 0 ? 0 : t), bga_brightness_, 0.0f, 0.0f, bga_alpha_,
                         list_matrix(gl));
}

int Machine::list_wrap(int i) const {
  // Brought into the list however far it is (the offset may come from a longer list).
  const int n = list_count_;
  if (n <= 0) return 0;
  while (i >= n) i -= n;
  while (i < 0) i += n;
  return i % n;
}

int Machine::list_index(int i) const { return list_song(i).id; }

const StageSong& Machine::list_song(int i) const {
  static const StageSong kNone{};
  const int k = list_wrap(i);
  return k >= 0 && k < static_cast<int>(sizeof(list_songs_) / sizeof(list_songs_[0])) ? list_songs_[k] : kNone;
}

void Machine::build_list() {
  // The entries of the list still playable this credit, in stage.cfg's order.
  const int first = stage_cfg_.first[list_ % kLists], count = stage_cfg_.count[list_ % kLists];
  int n = 0;
  for (int i = 0; i < count; ++i) {
    const auto k = static_cast<std::size_t>(first + i);
    if (k >= stage_cfg_.songs.size() || available_[k] == 0) continue;
    if (n < static_cast<int>(sizeof(list_songs_) / sizeof(list_songs_[0]))) list_songs_[n] = stage_cfg_.songs[k];
    ++n;
  }
  list_count_ = n;
}

void Machine::draw_bar(Gl2D& gl, int id, bool centred) {
  // A bar of 194x32 (u from 0.1132 to 0.875, v its eighth of the texture), turned 45 degrees:
  // from the origin (the rows) or around it (the marked mode). A sheet that did not load
  // would draw through texture 0, with no image: a blank bar (none is missing on the disc).
  for (int s = 0; s < kBarSheets; ++s) {
    for (int k = 0; k < 8; ++k) {
      if (kBarSongs[s][k] != id) continue;
      const Texture& bar = bars_[s].valid() ? bars_[s] : white_;
      const float u0 = 0.11320755f, u1 = 0.875f;
      const float v0 = static_cast<float>(k) * 0.125f, v1 = static_cast<float>(k + 1) * 0.125f;
      const float x0 = centred ? -97.0f : 30.0f, x1 = centred ? 97.0f : 224.0f;
      const float y0 = centred ? -16.0f : 0.0f, y1 = centred ? 16.0f : 32.0f;
      gl.push();
      gl.rotate(45);
      gl.tile(bar.id, bar.width, bar.height, {x0, y0, u0, v1}, {x1, y0, u1, v1}, {x1, y1, u1, v0}, {x0, y1, u0, v0});
      gl.pop();
      return;
    }
  }
}

void Machine::draw_bar_row(Gl2D& gl, bool menu) {
  // White, from (213, 218): the bar of the offset and the seven after it every 66 px to the
  // right, then the eight before it to the left. The mode screen leaves out the places
  // outside 0 to 4; the list goes round.
  gl.color(1, 1, 1, 1);
  gl.push();
  gl.translate(213, 218);
  gl.push();
  for (int i = 0; i < 8; ++i) {
    const int at = list_offset_ + i;
    if (!menu || (at >= 0 && at < 5)) draw_bar(gl, list_index(at), false);
    gl.translate(66, 0);
  }
  gl.pop();
  gl.push();
  for (int i = -1; i > -9; --i) {
    gl.translate(-66, 0);
    const int at = list_offset_ + i;
    if (!menu || (at >= 0 && at < 5)) draw_bar(gl, list_index(at), false);
  }
  gl.pop();
  gl.pop();
}

void Machine::draw_bar_glow(Gl2D& gl, int id, int frame) {
  // The marked mode's bar again around (292, 319) or (358, 319), over the row's own, and
  // three echoes growing and fading: f = frame / 2 % 50, scale 1 + f/150 with alpha 1 - f/30;
  // while f < 40, 1 + f/100 and 1 - f/20; while f < 20, 1 + f/50 and 1 - f/10.
  const int f = frame / 2 % 0x32;
  const float ff = static_cast<float>(f);
  gl.push();
  gl.translate(select_choice_ == 0 ? 292.0f : 358.0f, 319.0f);
  gl.color(1, 1, 1, 1);
  draw_bar(gl, id, true);
  struct Echo {
    int below;
    float grow, fade;
  };
  constexpr Echo kEchoes[3] = {{60, 150.0f, 30.0f}, {40, 100.0f, 20.0f}, {20, 50.0f, 10.0f}};
  for (const Echo& e : kEchoes) {
    if (f >= e.below) continue;
    gl.push();
    gl.scale(1.0f + ff / e.grow, 1.0f + ff / e.grow);
    gl.color(1, 1, 1, 1.0f - ff / e.fade);
    draw_bar(gl, id, true);
    gl.pop();
  }
  gl.pop();
}

void Machine::draw_jacket(Gl2D& gl, int song, float scale) {
  // 200x142 around the origin, from the first entry of the table that holds the song: its
  // quarter of the texture (two by two, 128x96 each of 256x256).
  for (int s = 0; s < kJacketEntries; ++s) {
    for (int k = 0; k < 4; ++k) {
      if (kJacketSongs[s][k] != song) continue;
      const Texture& jacket = jackets_[s].valid() ? jackets_[s] : white_;
      const float u0 = static_cast<float>(k % 2) * 0.5f, u1 = u0 + 0.5f;
      const float v0 = static_cast<float>(k / 2) * 0.375f, v1 = v0 + 0.375f;
      const float w = 100.0f * scale, h = 71.0f * scale;
      gl.tile(jacket.id, jacket.width, jacket.height, {-w, -h, u0, v1}, {w, -h, u1, v1}, {w, h, u1, v0}, {-w, h, u0, v0});
      return;
    }
  }
}

void Machine::draw_jacket_glow(Gl2D& gl, int choice, int frame) {
  // The jacket of one of the two marked places at (161, 320) or (482, 320) and, unless
  // f = frame / 2 % 50 is 0, the same three echoes as the mode bars.
  const int f = frame / 2 % 0x32;
  const float ff = static_cast<float>(f);
  const int song = list_index(list_offset_ + choice);
  gl.push();
  gl.translate(choice == 0 ? 161.0f : 482.0f, 320.0f);
  draw_jacket(gl, song, 1.0f);
  if (f != 0) {
    struct Echo {
      int below;
      float grow, fade;
    };
    constexpr Echo kEchoes[3] = {{60, 150.0f, 30.0f}, {40, 100.0f, 20.0f}, {20, 50.0f, 10.0f}};
    for (const Echo& e : kEchoes) {
      if (f >= e.below) continue;
      gl.push();
      gl.scale(1.0f + ff / e.grow, 1.0f + ff / e.grow);
      gl.color(1, 1, 1, 1.0f - ff / e.fade);
      draw_jacket(gl, song, 1.0f);
      gl.pop();
    }
  }
  gl.pop();
}

void Machine::select_input(int repeat_after) {
  // Each player in: a corner marks its choice and restarts the frame count; a held arrow
  // moves again once the count passes repeat_after, with effect 0x10.
  for (int player = 0; player < 2; ++player) {
    if ((players_ & (1u << player)) == 0) continue;
    for (int i = 0; i < 4; ++i) {
      if ((pressed_ & kChoicePanels[i] << (player * input::kPlayer2Shift)) != 0) {
        select_last_ = select_choice_;
        select_choice_ = i;
        select_frame_ = 0;
      }
    }
    if (select_frame_ > repeat_after) {
      const std::uint32_t held = held_ >> (player * input::kPlayer2Shift);
      if ((select_choice_ == 2 && (held & input::kDownLeft) != 0) || (select_choice_ == 3 && (held & input::kDownRight) != 0)) {
        select_frame_ = 0;
        host_.play_sound(kSoundMove, kChannelMove, false);
      }
    }
  }
}

void Machine::select_mode_in(Gl2D& gl) {
  // One frame: 099.dat at frame % 59 + 120, the wave, The Collection's four mode buttons
  // (frames 480, 600, 840 or 960, 720) at alpha (k - 22) / 22, still below zero, and 099.dat
  // at min(k, 30) (k = frame / 2). Then the MENU list; with two players its first bar
  // (DOUBLE) becomes BATTLE's.
  const int k = select_frame_ / 2;
  draw_bga(gl, screen_, select_background_ % 0x3b + 0x78);
  draw_wave(gl);
  bga_color(1, std::max(0.0f, static_cast<float>(k - 0x16) / 22.0f));
  draw_bga(gl, screen_, 480);
  draw_bga(gl, screen_, 600);
  draw_bga(gl, screen_, (players_ & 3) == 3 ? 960 : 840);
  draw_bga(gl, screen_, 720);
  bga_color(1, 1);
  draw_bga(gl, screen_, k < 0x1e ? k : 0x1e);
  select_frame_ = 0;
  since_reset_ = 0;
  select_phase_ = 2;
  list_ = kListMenu;
  build_list();
  if ((players_ & 3) == 3) list_songs_[0].id = 1;
}

void Machine::select_mode(Gl2D& gl) {
  // The modes are bars in a row: the upper corners mark one of the two at the offset, the
  // lower ones move the row by one (from 0 to the count - 2, no wrapping). Marking the same
  // bar again, or the end of the 30 seconds, chooses.
  const int seconds = countdown();
  draw_layer(gl, screen_, kModeLayer[select_mode_ % 7], select_background_ % 0x5a + 0x258);
  draw_bga(gl, screen_, 0x1e);
  draw_countdown(gl, seconds);
  gl.color(1, 1, 1, 1);
  draw_players(gl);
  draw_modifiers(gl);
  draw_hud(gl);
  for (int i = 2; i < 4; ++i) {
    const int t = (i == select_choice_ && select_frame_ < 0x3c ? select_frame_ : 0) + 0x5a;
    draw_layer(gl, screen_, i == 2 ? 0x1b : 0x1e, t);
    draw_layer(gl, screen_, i == 2 ? 0x1c : 0x1f, t);
  }
  // Moving the row slides it in, 3 px a frame for 22 frames.
  float dx = 0;
  if (select_choice_ == 2 && select_frame_ < 0x16) dx = static_cast<float>(select_frame_ * 3 - 0x42);
  if (select_choice_ == 3 && select_frame_ < 0x16) dx = static_cast<float>(0x42 - select_frame_ * 3);
  gl.push();
  gl.color(1, 1, 1, 1);
  gl.translate(dx, 0);
  draw_bar_row(gl, true);
  // The glow takes the bar by its place + 2, the ids of stage.cfg's MENU: on the first place
  // with two players it shows DOUBLE's bar over BATTLE's.
  if (select_choice_ == 0 || select_choice_ == 1) draw_bar_glow(gl, list_offset_ + select_choice_ + 2, select_frame_);
  gl.translate(static_cast<float>(-0x42 * (list_offset_ - 1)), 0);
  draw_bga(gl, screen_, 0x96);
  gl.pop();
  if (select_choice_ == 0 || select_choice_ == 1) {
    draw_layer(gl, screen_, select_choice_ == 0 ? 0x2e : 0x2f, select_background_ % 0x1e);
  }
  if (select_frame_ > 3) select_input(0xc);
  if (select_frame_ == 0) {
    if (select_choice_ == 2 && --list_offset_ < 0) {
      list_offset_ = 0;
      select_frame_ = 0x16;
    } else if (select_choice_ == 3 && ++list_offset_ >= list_count_ - 1) {
      list_offset_ = list_count_ - 2;
      select_frame_ = 0x16;
    }
  }
  const auto marked_mode = [this]() {
    const int at = list_offset_ + select_choice_;
    if (at < 0 || at > 4) return 0;
    if (at == 0) return (players_ & 3) == 3 ? 5 : 4;
    return kMenuModes[at];
  };
  if (select_choice_ == 0 || select_choice_ == 1) select_mode_ = marked_mode();
  const bool again = select_last_ == select_choice_ && (select_choice_ == 0 || select_choice_ == 1);
  if (!again && seconds >= 1) return;
  if (select_choice_ != 0 && select_choice_ != 1) select_choice_ = 0;
  select_mode_ = marked_mode();
  // Only the chosen mode's bits are added (the codes' 0x1000 and 0x2000 stay).
  players_ |= kModeBits[select_mode_ % 7];
  select_frame_ = 0;
  select_phase_ = 3;
  host_.play_sound(kSoundConfirm, kChannelConfirm, false);
}

void Machine::select_mode_out(Gl2D& gl) {
  // 097.dat alone, from the chosen mode's first frame, for 30 frames; then the list (phase
  // 4). BATTLE first marks 0x1000 (P2 plays P1's steps).
  last_menu_frame_ = select_frame_ + kModeOutFrame[select_mode_ % 7];
  draw_bga(gl, menu_, last_menu_frame_);
  if (select_frame_ < 0x1e) return;
  host_.stop_track();
  if ((players_ & 0x40) != 0) players_ = (players_ & ~0x3000u) | 0x1000u;
  select_phase_ = 4;
}

void Machine::select_list_load(Gl2D& gl) {
  // The first stage loads with 097.dat's last picture still on screen; the later ones show
  // LOAD%d (from the 28th of December 2000 on, LOAD4 takes LOAD1's place).
  if (load_hold_ < 0) {
    host_.stop_track();
    if (stage_ == 0) {
      load_hold_ = kHoldListLoad;
      title_ready_ = false;
    } else {
      load_hold_ = kHoldStagePicture;
      show_picture(stage_ == 1 && machine_date() > 20001227 ? std::string("load4") : "load" + std::to_string(stage_));
    }
  }
  if (load_hold_ > 0) {
    --load_hold_;
    if (title_ready_) {
      const Color keep = gl.color();
      gl.color(1, 1, 1, 1);
      gl.quad(title_texture_.id, {0, 480, 0, 0}, {640, 480, 1, 0}, {640, 0, 1, 1}, {0, 0, 0, 1});
      gl.color(keep);
    } else if (stage_ == 0) {
      draw_bga(gl, menu_, last_menu_frame_);
    }
    return;
  }
  load_hold_ = -1;
  load_bga(screen_, "098");
  digits_ = host_.texture("png/098/02");
  load_sheets(false);
  load_bga(menu_, kListBga[select_mode_ % 7]);
  bga_color(1, 1);
  since_reset_ = 0;
  select_frame_ = 0;
  select_choice_ = -1;
  select_last_ = -1;
  list_offset_ = 0;
  select_phase_ = 5;
  // The list: EASY, HARD, DOUBLE, REMIX, REMIXDB, REMIXCZ, CRAZY; BATTLE plays EASY's,
  // HARD's and REMIX's, one a stage (EASY's again from the 4th).
  if ((players_ & 0x40) != 0) {
    list_ = stage_ == 1 ? kListHard : stage_ == 2 ? kListRemix : kListEasy;
  } else if ((players_ & 0x800) != 0) {
    list_ = kListRemixDb;
  } else if ((players_ & 0x20) != 0) {
    list_ = kListDouble;
  } else if ((players_ & 0x400) != 0) {
    list_ = (players_ & kModeCrazy) != 0 ? kListRemixCz : kListRemix;
  } else if ((players_ & kModeCrazy) != 0) {
    list_ = kListCrazy;
  } else if ((players_ & 0x200) != 0) {
    list_ = kListHard;
  } else {
    list_ = kListEasy;
  }
  build_list();
}

void Machine::select_list(Gl2D& gl) {
  // The list: the mode's BGA turning around the centre (0.06 degrees a frame) at
  // (2 x frame) % 90, 098.dat at 0, the arrows, the row of song bars. With a song marked:
  // 098.dat's layers 0x23, 0x2b and 0x2c at 150, both jackets, the marked one glowing, its
  // bpm and its level. 30 seconds.
  const int seconds = countdown();
  gl.push();
  gl.translate(320, 240);
  gl.rotate(static_cast<float>(select_background_) * 0.06f);
  gl.translate(-320, -240);
  draw_bga(gl, menu_, select_background_ * 2 % 0x5a);
  gl.pop();
  draw_bga(gl, screen_, 0);
  for (int i = 2; i < 4; ++i) {
    const int t = (i == select_choice_ && select_frame_ < 0x5a ? select_frame_ : 0) + 0x5a;
    draw_layer(gl, screen_, i == 2 ? 0x1b : 0x1e, t);
    draw_layer(gl, screen_, i == 2 ? 0x1c : 0x1f, t);
  }
  // Moving the list slides the row in, 6 px a frame for 22 frames.
  float dx = 0;
  if (select_choice_ == 2 && select_frame_ < 0x16) dx = static_cast<float>(select_frame_ * 6 - 0x84);
  if (select_choice_ == 3 && select_frame_ < 0x16) dx = static_cast<float>(0x84 - select_frame_ * 6);
  gl.push();
  gl.translate(dx, 0);
  draw_bar_row(gl, false);
  gl.pop();
  if (select_choice_ == 0 || select_choice_ == 1) {
    draw_layer(gl, screen_, 0x23, 0x96);
    draw_layer(gl, screen_, 0x2b, 0x96);
    draw_layer(gl, screen_, 0x2c, 0x96);
    gl.color(1, 1, 1, 1);
    draw_jacket_glow(gl, 0, 0);
    draw_jacket_glow(gl, 1, 0);
    draw_jacket_glow(gl, select_choice_, select_frame_);
    gl.color(1, 1, 1, 1);
    // "%5.1f" with the song's bpm from its T line at (296, 99); "%2d" with its level at (304, 70).
    const StageSong& marked = list_song(list_offset_ + select_choice_);
    for (const StageTitle& title : stage_cfg_.titles) {
      if (title.id != marked.id) continue;
      char line[24];
      std::snprintf(line, sizeof line, "%5.1f", static_cast<double>(title.bpm));
      ui_.text(gl, 0x128, 0x63, line);
      break;
    }
    char level[16];
    std::snprintf(level, sizeof level, "%2d", marked.level);
    ui_.text(gl, 0x130, 0x46, level);
  }
  draw_countdown(gl, seconds);
  gl.color(1, 1, 1, 1);
  draw_players(gl);
  draw_modifiers(gl);
  draw_hud(gl);
  if (select_frame_ > 3) select_input(0xc);
  if (select_frame_ == 0) {
    // The list goes round by two.
    host_.stop_track();
    if (select_choice_ == 2) {
      list_offset_ -= 2;
      if (list_offset_ < 0) list_offset_ += list_count_;
    } else if (select_choice_ == 3) {
      list_offset_ += 2;
      if (list_offset_ >= list_count_) list_offset_ -= list_count_;
    }
  } else if (select_last_ != select_choice_ && select_frame_ == 0x1e) {
    // The preview: AUDIO\D<song>.AUD.
    host_.stop_track();
    if (select_choice_ == 0 || select_choice_ == 1) host_.play_preview(list_index(list_offset_ + select_choice_));
  }
  const bool again = select_last_ == select_choice_ && select_last_ != -1 && select_choice_ < 2;
  if (!again && seconds >= 1) return;
  if (select_choice_ < 0 || select_choice_ > 1) select_choice_ = 0;
  song_choice_ = select_choice_;
  since_reset_ = 0;
  select_frame_ = 0;
  select_phase_ = 7;
  host_.play_sound(kSoundConfirm, kChannelConfirm, false);
}

void Machine::select_list_start() {
  // The chart: BATTLE plays E1 on its first stage and H1 on the 2nd and 3rd; DOUBLE and
  // REMIXDB "_DB" (P2's modifiers go to P1 when P2 is in); the rest chart 1 alone (or with
  // a code of P2's steps) and 2 for two players: E for EASY, H for HARD and REMIX,
  // H3 and H4 for CRAZY and REMIXCZ. The song leaves this credit's list. Then T<song>.PNZ
  // and "run <chart> -S|-D <song>".
  host_.stop_track();
  const int song = list_index(list_offset_ + (song_choice_ & 1));
  std::string chart;
  if ((players_ & 0x40) != 0) {
    chart = stage_ >= 1 && stage_ <= 2 ? "_h1" : "_e1";
    chart_flag_ = "-S";
  } else if ((players_ & 0x20) != 0) {
    if ((players_ & 2) != 0) mods_[0] = mods_[1];
    chart = "_db";
    chart_flag_ = "-D";
  } else {
    const bool crazy = (players_ & kModeCrazy) != 0;
    const bool hard = (players_ & 0x600) != 0;  // HARD or REMIX.
    const bool second = (players_ & 3) == 3 && (players_ & 0x3000) == 0;
    if (crazy) {
      chart = second ? "_h4" : "_h3";
    } else if (hard) {
      chart = second ? "_h2" : "_h1";
    } else {
      chart = second ? "_e2" : "_e1";
    }
    chart_flag_ = "-S";
  }
  chart_ = three_digits(song) + chart;
  song_id_ = song;
  // The song leaves the list this credit plays (the same song stays in the other lists).
  const int first = stage_cfg_.first[list_ % kLists], count = stage_cfg_.count[list_ % kLists];
  for (int i = 0; i < count; ++i) {
    const auto k = static_cast<std::size_t>(first + i);
    if (k < stage_cfg_.songs.size() && stage_cfg_.songs[k].id == song) available_[k] = 0;
  }
  show_picture("t" + three_digits(song));
  state_ = kStateSongLoad;
}

void Machine::select_join() {
  // Start of a player who has not joined, while there are credits, DOUBLE is not the mode
  // marked or chosen and the mode is not DOUBLE or REMIXDB. On the mode screen the first bar
  // becomes BATTLE's.
  if (credits() == 0 || select_mode_ == 4 || (players_ & 0x20) != 0) return;
  for (int k = 0; k < 2; ++k) {
    if ((players_ & (1u << k)) == 0 && (pressed_ & input::kCenter << (k * input::kPlayer2Shift)) != 0) {
      host_.play_sound(kSoundStart, kChannelStart, false);
      spend_credit();
      players_ |= 1u << k;
      if (select_phase_ == 2) list_songs_[0].id = 1;
      if (config_.game_mode == 1) players_ |= 0x1000;
    }
  }
}

void Machine::show_picture(const std::string& name) {
  // SE: TITLE\<name>.PNZ, a 640x480 PNG, written straight to the Voodoo's frame buffer
  // in RGB565, so the low bits of each color are lost.
  title_ready_ = false;
  const std::optional<Pixels> image = host_.pixels("png/title/" + name);
  if (!image || image->channels < 3 || image->width < 640 || image->height < 480) return;
  Pixels screen{640, 480, 3, std::vector<std::uint8_t>(640 * 480 * 3, 0)};
  for (int y = 0; y < 480; ++y) {
    for (int x = 0; x < 640; ++x) {
      const std::uint8_t* in = &image->data[(static_cast<std::size_t>(y) * static_cast<std::size_t>(image->width) + static_cast<std::size_t>(x)) *
                                            static_cast<std::size_t>(image->channels)];
      std::uint8_t* out = &screen.data[(static_cast<std::size_t>(y) * 640 + static_cast<std::size_t>(x)) * 3];
      out[0] = static_cast<std::uint8_t>(in[0] & 0xf8);
      out[1] = static_cast<std::uint8_t>(in[1] & 0xfc);
      out[2] = static_cast<std::uint8_t>(in[2] & 0xf8);
    }
  }
  title_texture_ = host_.upload(title_texture_.id, screen);
  title_ready_ = true;
}

void Machine::select_codes() {
  // SE: each player's last 8 panels (1 DL, 2 DR, 4 C, 8 UL, 0x10 UR),
  // not in BATTLE. The 3rd's codes of both pads are gone.
  constexpr std::uint8_t kPanels[5] = {1, 2, 4, 8, 0x10};
  const bool couple = (players_ & 0x40) != 0;
  for (int k = 0; k < 2; ++k) {
    if ((players_ & (1u << k)) == 0 || couple) continue;
    for (int i = 0; i < 5; ++i) {
      if ((pressed_ & static_cast<std::uint32_t>(kPanels[i]) << (k * input::kPlayer2Shift)) == 0) continue;
      std::memmove(code_pad_[k], code_pad_[k] + 1, 7);
      code_pad_[k][7] = kPanels[i];
    }
  }
  for (int k = 0; k < 2; ++k) {
    if (((pressed_ >> (k * input::kPlayer2Shift)) & 0x1f) != 0) {
      check_codes(k);
      host_.play_sound(kSoundStart, kChannelStart, false);
    }
  }
}

void Machine::check_codes(int player) {
  // The SE's 15 codes (the 3rd's 13, then REMIXDB and CRAZY), and a 16th that matches
  // and does nothing: UR C DL UR UL C DR UL.
  static constexpr std::uint8_t kPadCodes[16][8] = {
      {4, 4, 4, 4, 4, 4, 4, 4},      {4, 4, 16, 8, 4, 2, 1, 4},   {4, 4, 1, 4, 16, 2, 4, 8},
      {4, 4, 1, 4, 2, 4, 4, 4},      {4, 4, 2, 4, 4, 8, 4, 4},    {4, 4, 8, 4, 4, 4, 16, 4},
      {4, 1, 4, 2, 4, 16, 4, 8},     {8, 16, 4, 8, 16, 4, 8, 16}, {4, 4, 8, 16, 8, 16, 4, 4},
      {4, 4, 16, 8, 16, 8, 4, 4},    {1, 2, 4, 8, 2, 1, 4, 16},   {8, 16, 4, 1, 2, 4, 8, 16},
      {8, 16, 2, 4, 1, 4, 2, 1},     {1, 8, 1, 4, 16, 2, 16, 4},  {4, 1, 4, 2, 4, 1, 4, 2},
      {16, 4, 1, 16, 8, 4, 2, 8}};
  if ((players_ & 0x40) != 0) return;
  const std::uint32_t before_players = players_;
  std::uint32_t& mods = mods_[player];
  const std::uint32_t before_mods = mods;
  for (int code = 0; code < 16; ++code) {
    if (std::memcmp(code_pad_[player], kPadCodes[code], 8) != 0) continue;
    switch (code) {
      case 0: players_ &= 0xfff, mods = 0; break;                    // all off
      case 1: mods = (mods ^ 0x10) & ~0x100u; break;                // vanish
      case 2: mods ^= 0x20; break;                                  // mirror
      case 3: mods = (mods & ~0x206u) ^ 8; break;                   // speed 8
      case 4: mods = (mods & ~0x20au) ^ 4; break;                   // speed 4
      case 5: mods = (mods & ~0x20cu) ^ 2; break;                   // speed 2
      case 6: mods = (mods ^ 0x40) & ~0x100u; break;                // random
      case 7: mods ^= 0x80; break;                                  // no arrows
      case 8: players_ = (players_ & ~0x2000u) ^ 0x1000; break;     // P2 the same steps
      case 9: players_ = (players_ & ~0x1000u) ^ 0x2000; break;     // P2 the mirrored steps
      case 10: players_ ^= 0x4000; break;                           // DOUBLE: both halves
      case 11: mods = (mods & ~0x50u) ^ 0x100; break;               // appear
      case 12: mods = (mods & ~0x0eu) ^ 0x200; break;               // random speed
      case 13:
        // REMIX of one player: the list of REMIXDB. The offset in the list stays.
        if ((players_ & 0x400) != 0 && (players_ & kModeCrazy) == 0 && (players_ & 3) != 3) {
          players_ = (players_ & ~0xff0u) | 0x820u;
          list_ = kListRemixDb;
          build_list();
        }
        break;
      case 14:
        // In REMIX's list, the list of REMIXCZ. The offset in the list stays. On the mode
        // screen it does nothing: CRAZY is a bar of its own (The Collection: the CRAZY
        // button).
        if (select_phase_ == 6 && (players_ & 0x400) != 0 && (players_ & (kModeCrazy | 0x800)) == 0) {
          players_ = (players_ & ~0xff0u) | 0x410u | kModeCrazy;
          list_ = kListRemixCz;
          build_list();
        }
        break;
      default: break;
    }
    std::memset(code_pad_[player], 0, 8);
    break;
  }
  if (before_players != players_ || before_mods != mods) host_.play_sound(2, 1, false);
}

void Machine::song_load_play(Gl2D& gl) {
  // Loads the chart and the BGA, then waits for 1,200 ticks since the
  // choice (5 s); the screen keeps the title.
  if (title_ready_) {
    const Color keep = gl.color();
    gl.color(1, 1, 1, 1);
    gl.quad(title_texture_.id, {0, 480, 0, 0}, {640, 480, 1, 0}, {640, 0, 1, 1}, {0, 0, 0, 1});
    gl.color(keep);
  }
  if (since_reset_ < 0x4b0) return;
  if (!game_start()) {
    // "%-12s - file not found": state 0.
    players_ = 0;
    stage_ = 0;
    state_ = 0;
  }
}

void Machine::demo_start(int turn) {
  // One of EASY's songs in its order, "run <song>_e2.stf -demo <song>".
  const int count = stage_cfg_.count[kListEasy];
  const int index = count > 0 ? stage_cfg_.first[kListEasy] + turn % count : -1;
  const int song = index >= 0 && index < static_cast<int>(stage_cfg_.songs.size()) ? stage_cfg_.songs[static_cast<std::size_t>(index)].id : 0;
  chart_ = three_digits(song) + "_e2";
  chart_flag_ = "-demo";
  song_id_ = song;
  players_ = 0x100013;
  title_ready_ = false;
  stage_ = 0;
  if (!game_start()) {
    players_ = 0;
    state_ = 0;
  }
}

}  // namespace piu
