// Copyright (c) 2023 @dheijl (danny.heijl@telenet.be)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#include "mpdcli.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

#include "utils.h"

static constexpr int32_t CONNECT_TIMEOUT_MS = 1500;
static constexpr uint32_t RESPONSE_TIMEOUT_MS = 2000;

static bool starts_with(const std::string &s, const char *prefix) {
  return s.rfind(prefix, 0) == 0;
}

// ---------------------------------------------------------------------------
// connection
// ---------------------------------------------------------------------------

MpdState::Conn MpdConnection::connect(const char *host, uint16_t port) {
  ack.clear();
  if (host == nullptr || !client.connect(host, port, CONNECT_TIMEOUT_MS)) {
    DPRINT("MPD connect failed");
    return MpdState::Conn::Unreachable;
  }
  std::string banner;
  if (read_response(banner) != Result::Ok) {
    DPRINT("MPD: no banner");
    disconnect();
    return MpdState::Conn::NoResponse;
  }
  return MpdState::Conn::Ok;
}

// read until the closing "OK" / "ACK ..." line (a response can arrive in
// several TCP segments)
MpdConnection::Result MpdConnection::read_response(std::string &response) {
  response.clear();
  size_t line_start = 0;
  uint32_t start = millis();
  char buf[512];
  while (millis() - start < RESPONSE_TIMEOUT_MS) {
    int avail = client.available();
    if (avail <= 0) {
      if (!client.connected()) {
        break;
      }
      vTaskDelay(pdMS_TO_TICKS(2));
      continue;
    }
    int n = client.read((uint8_t *)buf, std::min<int>(avail, sizeof(buf)));
    if (n <= 0) {
      continue;
    }
    response.append(buf, n);
    size_t nl;
    while ((nl = response.find('\n', line_start)) != std::string::npos) {
      std::string line = response.substr(line_start, nl - line_start);
      line_start = nl + 1;
      if (line == "OK" || starts_with(line, "OK MPD ")) {
        return Result::Ok;
      }
      if (starts_with(line, "ACK ")) {
        ack = line;
        DPRINT(ack.c_str());
        return Result::Ack;
      }
    }
  }
  DPRINT("MPD: response timeout");
  return Result::Timeout;
}

MpdConnection::Result MpdConnection::command(const std::string &cmd,
                                             KeyValues *kv) {
  ack.clear();
  client.print(cmd.c_str());
  std::string response;
  Result result = read_response(response);
  if (result == Result::Ok && kv != nullptr) {
    size_t pos = 0, nl;
    while ((nl = response.find('\n', pos)) != std::string::npos) {
      size_t sep = response.find(": ", pos);
      if (sep != std::string::npos && sep < nl) {
        std::string key = response.substr(pos, sep - pos);
        std::transform(key.begin(), key.end(), key.begin(),
                       [](unsigned char c) { return std::tolower(c); });
        kv->emplace(std::move(key), response.substr(sep + 2, nl - sep - 2));
      }
      pos = nl + 1;
    }
  }
  return result;
}

// ---------------------------------------------------------------------------
// player state
// ---------------------------------------------------------------------------

static std::string get(const MpdConnection::KeyValues &kv, const char *key) {
  auto it = kv.find(key);
  return it == kv.end() ? std::string() : it->second;
}

static float get_float(const MpdConnection::KeyValues &kv, const char *key) {
  return strtof(get(kv, key).c_str(), nullptr);
}

static int get_int(const MpdConnection::KeyValues &kv, const char *key,
                   int dflt) {
  std::string v = get(kv, key);
  return v.empty() ? dflt : atoi(v.c_str());
}

static void fill_state(MpdConnection &con, MpdState &st) {
  MpdConnection::KeyValues status;
  if (con.command("status\n", &status) != MpdConnection::Result::Ok) {
    st.conn = MpdState::Conn::NoResponse;
    st.error = con.last_ack();
    return;
  }
  st.conn = MpdState::Conn::Ok;
  std::string state = get(status, "state");
  st.play = state == "play"    ? MpdState::Play::Play
            : state == "pause" ? MpdState::Play::Pause
                               : MpdState::Play::Stop;
  st.audio = get(status, "audio");
  st.error = get(status, "error");
  st.bitrate_kbps = get_int(status, "bitrate", 0);
  st.volume = get_int(status, "volume", -1);
  st.queue_length = get_int(status, "playlistlength", 0);
  st.elapsed = get_float(status, "elapsed");
  st.duration = get_float(status, "duration");
  if (st.duration <= 0) {
    // older MPD: "time: elapsed:total" (whole seconds)
    std::string time = get(status, "time");
    size_t colon = time.find(':');
    if (colon != std::string::npos) {
      if (st.elapsed <= 0) {
        st.elapsed = strtof(time.c_str(), nullptr);
      }
      st.duration = strtof(time.c_str() + colon + 1, nullptr);
    }
  }

  MpdConnection::KeyValues song;
  if (con.command("currentsong\n", &song) == MpdConnection::Result::Ok) {
    st.file = get(song, "file");
    st.name = get(song, "name");
    st.title = get(song, "title");
    st.artist = get(song, "artist");
    if (st.artist.empty()) {
      st.artist = get(song, "albumartist");
    }
    st.album = get(song, "album");
  }
  // radio streams usually put "Artist - Title" in the title tag
  if (st.artist.empty()) {
    size_t p = st.title.find(" - ");
    if (p != std::string::npos) {
      st.artist = st.title.substr(0, p);
      st.title = st.title.substr(p + 3);
    }
  }
}

MpdState mpd_fetch_state(const MPD_PLAYER &player) {
  MpdState st;
  MpdConnection con;
  st.conn = con.connect(player.player_ip, player.player_port);
  if (!st.ok()) {
    return st;
  }
  fill_state(con, st);
  // attempt to recover from "ALSA underrun sending silence"; it looks like mpd
  // only logs this message, so it probably never gets here
  if (st.is_playing() && st.error.find("silence") != std::string::npos) {
    con.command("stop\n");
    con.command("play\n");
    st.error = "ALSA XRUN -> restarted play";
  }
  return st;
}

MpdState mpd_toggle_play(const MPD_PLAYER &player) {
  MpdState st;
  MpdConnection con;
  st.conn = con.connect(player.player_ip, player.player_port);
  if (!st.ok()) {
    return st;
  }
  fill_state(con, st);
  if (!st.ok()) {
    return st;
  }
  const char *cmd = "play\n";
  switch (st.play) {
  case MpdState::Play::Play:
    cmd = st.toggle_stops() ? "stop\n" : "pause 1\n";
    break;
  case MpdState::Play::Pause:
    cmd = "pause 0\n";
    break;
  case MpdState::Play::Stop:
    cmd = "play\n";
    break;
  }
  bool acked = con.command(cmd) == MpdConnection::Result::Ack;
  std::string ack = con.last_ack();
  MpdState after;
  fill_state(con, after);
  if (acked && after.error.empty()) {
    after.error = ack; // e.g. "play" on an empty queue
  }
  return after;
}

// MPD argument in double quotes, with " and \ escaped
static std::string quoted(const char *arg) {
  std::string out = "\"";
  for (const char *p = arg; *p; p++) {
    if (*p == '"' || *p == '\\') {
      out += '\\';
    }
    out += *p;
  }
  return out + "\"";
}

MpdState mpd_play_favourite(const MPD_PLAYER &player, const FAVOURITE &fav) {
  MpdState st;
  MpdConnection con;
  st.conn = con.connect(player.player_ip, player.player_port);
  if (!st.ok()) {
    return st;
  }
  std::string ack;
  for (const std::string cmd :
       {std::string("clear\n"), "add " + quoted(fav.fav_url) + "\n",
        std::string("play\n")}) {
    auto res = con.command(cmd);
    if (res == MpdConnection::Result::Timeout) {
      st.conn = MpdState::Conn::NoResponse;
      return st;
    }
    if (res == MpdConnection::Result::Ack) {
      ack = con.last_ack();
      break;
    }
  }
  // give MPD a moment to open the stream, so the state shows what's playing
  vTaskDelay(pdMS_TO_TICKS(1000));
  fill_state(con, st);
  if (!ack.empty() && st.error.empty()) {
    st.error = ack; // e.g. a bad URL
  }
  return st;
}

// ---------------------------------------------------------------------------
// audio format
// ---------------------------------------------------------------------------

static std::string channels_text(const std::string &ch) {
  if (ch == "1") {
    return "mono";
  }
  if (ch == "2") {
    return "stereo";
  }
  return ch + " ch";
}

std::string MpdState::format_description() const {
  std::string out;
  auto add = [&out](const std::string &s) {
    if (s.empty()) {
      return;
    }
    if (!out.empty()) {
      out += " | ";
    }
    out += s;
  };
  auto parts = split(audio, ':');
  if (parts.size() == 2 && starts_with(parts[0], "dsd")) {
    // native DSD: "dsd64:2"
    std::string dsd = parts[0];
    std::transform(dsd.begin(), dsd.end(), dsd.begin(),
                   [](unsigned char c) { return std::toupper(c); });
    add(dsd);
    add(channels_text(parts[1]));
  } else if (parts.size() == 3) {
    // PCM: "rate:bits:channels", bits may be "f" (float) or "dsd"
    long rate = strtol(parts[0].c_str(), nullptr, 10);
    char buf[24];
    if (rate % 1000 == 0) {
      snprintf(buf, sizeof(buf), "%ld kHz", rate / 1000);
    } else {
      snprintf(buf, sizeof(buf), "%.1f kHz", rate / 1000.0);
    }
    add(buf);
    if (parts[1] == "f") {
      add("float");
    } else if (parts[1] == "dsd") {
      add("DSD");
    } else {
      add(parts[1] + " bit");
    }
    add(channels_text(parts[2]));
  } else {
    add(audio);
  }
  if (bitrate_kbps > 0) {
    add(std::to_string(bitrate_kbps) + " kbps");
  }
  if (volume >= 0) {
    add("vol " + std::to_string(volume) + "%");
  }
  return out;
}
