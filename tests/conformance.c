#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef MELODICA_HEADER
#define MELODICA_HEADER "dist/melodica.h"
#endif
#ifndef MELODICA_EXTERNAL_IMPLEMENTATION
#define MELODICA_IMPLEMENTATION
#endif
#include MELODICA_HEADER

#define CHECK(x) do { \
  if (!(x)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); \
    return 1; \
  } \
} while (0)

static int bytes_eq(const char *p, size_t n, const char *want) {
  return n == strlen(want) && memcmp(p, want, n) == 0;
}

static int slice_eq(const char *json, melodica_slice s, const char *want) {
  return bytes_eq(json + s.offset, s.length, want);
}

int main(void) {
  size_t off = 0, len = 0, written = 0;
  int b = -1;
  uint64_t u = 0;
  char out[512];

  CHECK(melodica_version() == MELODICA_VERSION);
  CHECK(strcmp(MELODICA_ENDPOINT_TIRED, "/api/v1/listener/addTiredSong") == 0);
  CHECK(strcmp(MELODICA_ENDPOINT_NARRATIVE, "/api/v1/playlist/narrative") == 0);
  CHECK(strcmp(MELODICA_ENDPOINT_TRACK_STARTED, "/api/v1/listener/trackStarted") == 0);
  CHECK(strcmp(MELODICA_ENDPOINT_PLAYBACK_PAUSED, "/api/v1/playback/playbackPaused") == 0);
  CHECK(strcmp(MELODICA_ENDPOINT_STATION_DETAILS, "/api/v1/station/getStationDetails") == 0);
  CHECK(strcmp(MELODICA_ENDPOINT_STATION_FEEDBACK, "/api/v1/station/getStationFeedback") == 0);

  {
    /* The candidate window ends at the last possible colon. Neither input
     * is NUL-terminated, and the key's only capital is its final byte. */
    const char key[] = {'k', 'X'};
    const char raw[] = {'"', 'k', 'X', '"', ':', '"', 'v', '"'};
    CHECK(melodica_find_string(raw, sizeof raw, key, sizeof key, &off, &len) == MELODICA_OK);
    CHECK(off == 6 && len == 1);
    CHECK(melodica_find_string(raw, 5, key, sizeof key, &off, &len) == MELODICA_INVALID_JSON);
    CHECK(melodica_find_string(raw, 4, key, sizeof key, &off, &len) == MELODICA_NOT_FOUND);
    CHECK(melodica_find_string(raw, 0, key, sizeof key, &off, &len) == MELODICA_NOT_FOUND);
    CHECK(melodica_find_string("\"\":\"\"", 5, "", 0, &off, &len) == MELODICA_OK);
    CHECK(off == 4 && len == 0);
    const char utf8[] = "{\"雪\":\"déjà vu\"}";
    CHECK(melodica_find_string(utf8, sizeof utf8 - 1, "雪", sizeof "雪" - 1, &off, &len) == MELODICA_OK);
    CHECK(bytes_eq(utf8 + off, len, "déjà vu"));
  }

  {
    const char json[] =
      "{\"e\":\"text: \\\"songTitle\\\":\\\"fake\\\"\","
      "\"prefixartistName\":\"no\",\"stationIdSuffix\":\"no\","
      "\"x\":\"albumTitle:\",\"audioURL\" \t\r\n: \"https://example.invalid/:a\","
      "\"nested\":{\"albumTitle\":\"a:b\",\"allowSkip\" :false}}";
    melodica_track_view track;
    memset(&track, 0xff, sizeof track);
    CHECK(melodica_parse_track(json, sizeof json - 1, &track) == MELODICA_OK);
    CHECK(track.present == (MELODICA_TRACK_ALBUM_TITLE | MELODICA_TRACK_AUDIO_URL | MELODICA_TRACK_ALLOW_SKIP));
    CHECK(slice_eq(json, track.audio_url, "https://example.invalid/:a"));
    CHECK(slice_eq(json, track.album_title, "a:b"));
    CHECK(!track.allow_skip && track.artist_name.length == 0 && track.song_title.offset == 0);
    CHECK(melodica_find_string(json, sizeof json - 1, "artistName", 10, &off, &len) == MELODICA_NOT_FOUND);
  }

  {
    const char json[] =
      "{\"note\":\"ignore \\\"authToken\\\":\\\"trap\\\" here\","
      "\"authToken\":\"token-123\",\"allowSkip\":false,"
      "\"trackLength\":188,\"escaped\":\"a\\\\b\\\"c\"}";
    CHECK(melodica_find_string(json, sizeof json - 1, "authToken", 9, &off, &len) == MELODICA_OK);
    CHECK(bytes_eq(json + off, len, "token-123"));
    CHECK(melodica_find_bool(json, sizeof json - 1, "allowSkip", 9, &b) == MELODICA_OK);
    CHECK(b == 0);
    CHECK(melodica_find_u64(json, sizeof json - 1, "trackLength", 11, &u) == MELODICA_OK);
    CHECK(u == 188);
    CHECK(melodica_find_string(json, sizeof json - 1, "missing", 7, &off, &len) == MELODICA_NOT_FOUND);
  }

  {
    const char login_json[] =
      "{\"authToken\":\"auth-123\",\"username\":\"listener@example.com\","
      "\"webName\":\"listener\",\"userId\":\"u-42\"}";
    melodica_login_view login;
    CHECK(melodica_parse_login(login_json, sizeof login_json - 1, &login) == MELODICA_OK);
    CHECK(login.present == MELODICA_LOGIN_ALL);
    CHECK(slice_eq(login_json, login.auth_token, "auth-123"));
    CHECK(slice_eq(login_json, login.username, "listener@example.com"));
    CHECK(slice_eq(login_json, login.web_name, "listener"));
    CHECK(slice_eq(login_json, login.user_id, "u-42"));
  }

  {
    const char login_json[] = "{\"authToken\":\"auth-only\"}";
    melodica_login_view login;
    CHECK(melodica_parse_login(login_json, sizeof login_json - 1, &login) == MELODICA_OK);
    CHECK(login.present == MELODICA_LOGIN_AUTH_TOKEN);
    CHECK(slice_eq(login_json, login.auth_token, "auth-only"));
    CHECK(login.username.length == 0);
  }

  {
    const char bad_login[] = "{\"authToken\":12}";
    melodica_login_view login;
    CHECK(melodica_parse_login(bad_login, sizeof bad_login - 1, &login) == MELODICA_INVALID_JSON);
  }

  {
    const char track_json[] =
      "{\"albumTitle\":\"An Album\",\"artistName\":\"An Artist\","
      "\"songTitle\":\"A Song\",\"trackToken\":\"PT-token\","
      "\"stationId\":\"3793312577613735337\",\"trackLength\":188,"
      "\"allowSkip\":true,\"audioEncoding\":\"aacplus\","
      "\"audioURL\":\"https://audio.example.invalid/a\"}";
    melodica_track_view track;
    CHECK(melodica_parse_track(track_json, sizeof track_json - 1, &track) == MELODICA_OK);
    CHECK(track.present == MELODICA_TRACK_ALL);
    CHECK(slice_eq(track_json, track.song_title, "A Song"));
    CHECK(slice_eq(track_json, track.artist_name, "An Artist"));
    CHECK(slice_eq(track_json, track.album_title, "An Album"));
    CHECK(slice_eq(track_json, track.track_token, "PT-token"));
    CHECK(slice_eq(track_json, track.station_id, "3793312577613735337"));
    CHECK(slice_eq(track_json, track.audio_url, "https://audio.example.invalid/a"));
    CHECK(slice_eq(track_json, track.audio_encoding, "aacplus"));
    CHECK(track.track_length == 188);
    CHECK(track.allow_skip == 1);
  }

  {
    const char partial[] = "{\"songTitle\":\"Only a title\"}";
    melodica_track_view track;
    CHECK(melodica_parse_track(partial, sizeof partial - 1, &track) == MELODICA_OK);
    CHECK(track.present == MELODICA_TRACK_SONG_TITLE);
    CHECK(slice_eq(partial, track.song_title, "Only a title"));
    CHECK(track.artist_name.length == 0);
    CHECK(track.track_length == 0);
    CHECK(track.allow_skip == 0);
  }

  {
    const char duplicate[] =
      "{\"songTitle\":\"first\",\"songTitle\":\"second\"}";
    melodica_track_view track;
    CHECK(melodica_parse_track(duplicate, sizeof duplicate - 1, &track) == MELODICA_OK);
    CHECK(track.present == MELODICA_TRACK_SONG_TITLE);
  }

  {
    const char station_json[] =
      "{\"stationId\":\"s1\",\"pandoraId\":\"p1\",\"artId\":\"a1\","
      "\"name\":\"First Station\",\"creatorWebname\":\"creator\"}";
    melodica_station_view station;
    CHECK(melodica_parse_station(station_json, sizeof station_json - 1, &station) == MELODICA_OK);
    CHECK(station.present == MELODICA_STATION_ALL);
    CHECK(slice_eq(station_json, station.station_id, "s1"));
    CHECK(slice_eq(station_json, station.pandora_id, "p1"));
    CHECK(slice_eq(station_json, station.art_id, "a1"));
    CHECK(slice_eq(station_json, station.name, "First Station"));
    CHECK(slice_eq(station_json, station.creator_webname, "creator"));
  }

  {
    const char stations_json[] =
      "{\"totalStations\":2,\"stations\":["
      "{\"stationId\":\"s1\",\"pandoraId\":\"p1\",\"artId\":\"a1\","
      "\"name\":\"First\",\"creatorWebname\":\"creator\","
      "\"art\":[{\"url\":\"https://example.invalid/art\"}]},"
      "{\"stationId\":\"s2\",\"name\":\"Second\"}]}";
    melodica_station_view station;
    size_t cursor = 0;
    CHECK(melodica_station_next(stations_json, sizeof stations_json - 1, &cursor, &station) == MELODICA_OK);
    CHECK(station.present == MELODICA_STATION_ALL);
    CHECK(slice_eq(stations_json, station.station_id, "s1"));
    CHECK(slice_eq(stations_json, station.name, "First"));
    CHECK(melodica_station_next(stations_json, sizeof stations_json - 1, &cursor, &station) == MELODICA_OK);
    CHECK(station.present == (MELODICA_STATION_ID | MELODICA_STATION_NAME));
    CHECK(slice_eq(stations_json, station.station_id, "s2"));
    CHECK(slice_eq(stations_json, station.name, "Second"));
    CHECK(melodica_station_next(stations_json, sizeof stations_json - 1, &cursor, &station) == MELODICA_NOT_FOUND);
  }

  {
    const char tracks_json[] =
      "{\"tracks\":["
      "{\"songTitle\":\"One\",\"trackToken\":\"t1\",\"trackLength\":1,"
      "\"allowSkip\":true,\"trackKey\":{\"trackId\":\"nested\"}},"
      "{\"songTitle\":\"Two\",\"audioURL\":\"https://example.invalid/two\","
      "\"rights\":[\"allowReplay\"]}]}";
    melodica_track_view track;
    size_t cursor = 0;
    CHECK(melodica_track_next(tracks_json, sizeof tracks_json - 1, &cursor, &track) == MELODICA_OK);
    CHECK(slice_eq(tracks_json, track.song_title, "One"));
    CHECK(slice_eq(tracks_json, track.track_token, "t1"));
    CHECK(track.track_length == 1);
    CHECK(track.allow_skip == 1);
    CHECK(melodica_track_next(tracks_json, sizeof tracks_json - 1, &cursor, &track) == MELODICA_OK);
    CHECK(slice_eq(tracks_json, track.song_title, "Two"));
    CHECK(slice_eq(tracks_json, track.audio_url, "https://example.invalid/two"));
    CHECK(melodica_track_next(tracks_json, sizeof tracks_json - 1, &cursor, &track) == MELODICA_NOT_FOUND);
  }

  {
    const char json[] =
      "{\"tracks\" : [ {\"meta\":{\"braces\":\"}\\\"{\"},"
      "\"songTitle\":\"\",\"trackLength\":0,\"allowSkip\":false},"
      " {\"songTitle\":\"next\"} ]}";
    size_t cursor = 0;
    melodica_track_view track;
    CHECK(melodica_track_next(json, sizeof json - 1, &cursor, &track) == MELODICA_OK);
    CHECK(track.present == (MELODICA_TRACK_SONG_TITLE | MELODICA_TRACK_LENGTH | MELODICA_TRACK_ALLOW_SKIP));
    CHECK(track.song_title.length == 0 && track.track_length == 0 && track.allow_skip == 0);
    CHECK(track.song_title.offset == (size_t)(strstr(json, "\"\",") - json) + 1);
    CHECK(melodica_track_next(json, sizeof json - 1, &cursor, &track) == MELODICA_OK);
    CHECK(track.present == MELODICA_TRACK_SONG_TITLE);
    CHECK(slice_eq(json, track.song_title, "next"));
    CHECK(melodica_track_next(json, sizeof json - 1, &cursor, &track) == MELODICA_NOT_FOUND);
    cursor = SIZE_MAX;
    CHECK(melodica_track_next(json, sizeof json - 1, &cursor, &track) == MELODICA_INVALID_JSON);
  }

  {
    const char empty_tracks[] = "{\"tracks\":[]}";
    const char no_tracks[] = "{\"stations\":[]}";
    melodica_track_view track;
    size_t cursor = 0;
    CHECK(melodica_track_next(empty_tracks, sizeof empty_tracks - 1, &cursor, &track) == MELODICA_NOT_FOUND);
    cursor = 0;
    CHECK(melodica_track_next(no_tracks, sizeof no_tracks - 1, &cursor, &track) == MELODICA_NOT_FOUND);
  }

  {
    const char bad_collection[] = "{\"tracks\":[{\"songTitle\":\"x\"},]}";
    melodica_track_view track;
    size_t cursor = 0;
    CHECK(melodica_track_next(bad_collection, sizeof bad_collection - 1, &cursor, &track) == MELODICA_OK);
    CHECK(melodica_track_next(bad_collection, sizeof bad_collection - 1, &cursor, &track) == MELODICA_INVALID_JSON);
  }

  {
    const char bad_track[] = "{\"songTitle\":\"fine\",\"trackLength\":123oops}";
    melodica_track_view track;
    CHECK(melodica_parse_track(bad_track, sizeof bad_track - 1, &track) == MELODICA_INVALID_JSON);
  }

  {
    const char json[] = "{\"n\":18446744073709551615}";
    CHECK(melodica_find_u64(json, sizeof json - 1, "n", 1, &u) == MELODICA_OK);
    CHECK(u == UINT64_MAX);
  }

  {
    const char json[] = "{\"n\":18446744073709551616}";
    CHECK(melodica_find_u64(json, sizeof json - 1, "n", 1, &u) == MELODICA_OVERFLOW);
  }

  {
    const char bad_bool[] = "{\"x\":trueish}";
    const char bad_num[] = "{\"x\":123oops}";
    const char leading_zero[] = "{\"x\":01}";
    CHECK(melodica_find_bool(bad_bool, sizeof bad_bool - 1, "x", 1, &b) == MELODICA_INVALID_JSON);
    CHECK(melodica_find_u64(bad_num, sizeof bad_num - 1, "x", 1, &u) == MELODICA_INVALID_JSON);
    CHECK(melodica_find_u64(leading_zero, sizeof leading_zero - 1, "x", 1, &u) == MELODICA_INVALID_JSON);
  }

  {
    const char unterminated[] = "{\"x\":\"unterminated}";
    const char bad_escape[] = "{\"x\":\"bad\\q\"}";
    const char bad_unicode[] = "{\"x\":\"bad\\u12xz\"}";
    const char good_unicode[] = "{\"x\":\"ok\\u263a\"}";
    CHECK(melodica_find_string(unterminated, sizeof unterminated - 1, "x", 1, &off, &len) == MELODICA_INVALID_JSON);
    CHECK(melodica_find_string(bad_escape, sizeof bad_escape - 1, "x", 1, &off, &len) == MELODICA_INVALID_JSON);
    CHECK(melodica_find_string(bad_unicode, sizeof bad_unicode - 1, "x", 1, &off, &len) == MELODICA_INVALID_JSON);
    CHECK(melodica_find_string(good_unicode, sizeof good_unicode - 1, "x", 1, &off, &len) == MELODICA_OK);
    CHECK(bytes_eq(good_unicode + off, len, "ok\\u263a"));
  }

  CHECK(melodica_json_escape("a\n\"b\\c", 6, out, sizeof out, &written) == MELODICA_OK);
  CHECK(bytes_eq(out, written, "a\\n\\\"b\\\\c"));

  CHECK(melodica_login_body("u\"ser", 5, "p\\ass", 5,
                            out, sizeof out, &written) == MELODICA_OK);
  CHECK(bytes_eq(out, written, "{\"username\":\"u\\\"ser\",\"password\":\"p\\\\ass\"}"));

  CHECK(melodica_stations_body(250, 10, out, sizeof out, &written) == MELODICA_OK);
  CHECK(bytes_eq(out, written, "{\"pageSize\":250,\"startIndex\":10}"));

  CHECK(melodica_playlist_body("12345", 5, 1, "aacplus", 7,
                               out, sizeof out, &written) == MELODICA_OK);
  CHECK(bytes_eq(out, written,
    "{\"stationId\":\"12345\",\"isStationStart\":true,"
    "\"fragmentRequestReason\":\"Normal\",\"audioFormat\":\"aacplus\"}"));

  CHECK(melodica_feedback_body("tok", 3, 0, out, sizeof out, &written) == MELODICA_OK);
  CHECK(bytes_eq(out, written, "{\"trackToken\":\"tok\",\"isPositive\":false}"));

  CHECK(melodica_tired_body("t\"k", 3, out, sizeof out, &written) == MELODICA_OK);
  CHECK(bytes_eq(out, written, "{\"trackToken\":\"t\\\"k\"}"));

  CHECK(melodica_narrative_body("s1", 2, "m\"2", 3,
                                out, sizeof out, &written) == MELODICA_OK);
  CHECK(bytes_eq(out, written, "{\"musicId\":\"m\\\"2\",\"stationId\":\"s1\"}"));

  CHECK(melodica_track_started_body("t\"k", 3,
                                    out, sizeof out, &written) == MELODICA_OK);
  CHECK(bytes_eq(out, written, "{\"trackToken\":\"t\\\"k\"}"));

  CHECK(melodica_playback_paused_body(1, out, sizeof out, &written) == MELODICA_OK);
  CHECK(bytes_eq(out, written, "{\"sync\":true}"));
  CHECK(melodica_playback_paused_body(0, out, sizeof out, &written) == MELODICA_OK);
  CHECK(bytes_eq(out, written, "{\"sync\":false}"));

  CHECK(melodica_station_details_body("s\"1", 3, 1,
                                      out, sizeof out, &written) == MELODICA_OK);
  CHECK(bytes_eq(out, written, "{\"stationId\":\"s\\\"1\",\"isCurrentStation\":true}"));

  CHECK(melodica_station_feedback_body("s1", 2, 100, 25, 0,
                                       out, sizeof out, &written) == MELODICA_OK);
  CHECK(bytes_eq(out, written,
    "{\"pageSize\":100,\"startIndex\":25,\"stationId\":\"s1\",\"positive\":false}"));

  {
    char tiny[4];
    written = 0;
    CHECK(melodica_login_body("u", 1, "p", 1, tiny, sizeof tiny, &written) == MELODICA_NO_SPACE);
    CHECK(written <= sizeof tiny);
  }

  {
    const char raw[] = {0, '\b', '\f', '\n', '\r', '\t', 31, '"', '\\', (char)0xff};
    const char escaped[] = "\\u0000\\b\\f\\n\\r\\t\\u001f\\\"\\\\\xff";
    const size_t needed = sizeof escaped - 1;
    for (size_t cap = 0; cap <= needed; ++cap) {
      memset(out, '!', sizeof out);
      written = SIZE_MAX;
      CHECK(melodica_json_escape(raw, sizeof raw, out, cap, &written) ==
            (cap == needed ? MELODICA_OK : MELODICA_NO_SPACE));
      CHECK(written <= cap && memcmp(out, escaped, written) == 0);
      CHECK(out[written] == '!' && out[cap] == '!');
    }
    CHECK(written == needed);
    CHECK(melodica_stations_body(UINT32_MAX, 0, out, sizeof out, &written) == MELODICA_OK);
    CHECK(bytes_eq(out, written, "{\"pageSize\":4294967295,\"startIndex\":0}"));
  }

  CHECK(melodica_find_string("{}", 2, NULL, 0, &off, &len) == MELODICA_BAD_ARGUMENT);
  CHECK(melodica_find_bool("{}", 2, "x", 1, NULL) == MELODICA_BAD_ARGUMENT);
  CHECK(melodica_find_u64("{}", 2, "x", 1, NULL) == MELODICA_BAD_ARGUMENT);
  CHECK(melodica_login_body("", 0, "", 0, NULL, 0, &written) == MELODICA_BAD_ARGUMENT);
  CHECK(melodica_stations_body(1, 0, out, sizeof out, NULL) == MELODICA_BAD_ARGUMENT);
  CHECK(melodica_parse_track(NULL, 0, (melodica_track_view *)out) == MELODICA_BAD_ARGUMENT);
  CHECK(melodica_parse_station(NULL, 0, (melodica_station_view *)out) == MELODICA_BAD_ARGUMENT);
  CHECK(melodica_parse_login(NULL, 0, (melodica_login_view *)out) == MELODICA_BAD_ARGUMENT);
  CHECK(melodica_find_string(NULL, 0, "x", 1, &off, &len) == MELODICA_BAD_ARGUMENT);
  CHECK(melodica_tired_body(NULL, 0, out, sizeof out, &written) == MELODICA_BAD_ARGUMENT);
  CHECK(melodica_narrative_body(NULL, 0, "m", 1, out, sizeof out, &written) == MELODICA_BAD_ARGUMENT);
  CHECK(melodica_track_started_body(NULL, 0, out, sizeof out, &written) == MELODICA_BAD_ARGUMENT);
  CHECK(melodica_station_details_body(NULL, 0, 0, out, sizeof out, &written) == MELODICA_BAD_ARGUMENT);
  CHECK(melodica_station_feedback_body(NULL, 0, 1, 0, 0, out, sizeof out, &written) == MELODICA_BAD_ARGUMENT);
  CHECK(melodica_json_escape(NULL, 0, out, sizeof out, &written) == MELODICA_BAD_ARGUMENT);

  puts("ok");
  return 0;
}
