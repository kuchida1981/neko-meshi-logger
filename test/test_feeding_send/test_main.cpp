#include <unity.h>

#include <cstdint>
#include <string>
#include <vector>

#include "feeding_logic.h"
#include "send_logic.h"

using feeding::SendEvent;
using feeding::SendQueue;

namespace {

// 2026-12-08 00:00:00 JST = 2026-12-07 15:00:00 UTC
constexpr int64_t k2026_12_08_00_00_JST = 1796655600LL;

int64_t jst_epoch(int day_offset, int hour, int min, int sec = 0) {
    return k2026_12_08_00_00_JST + static_cast<int64_t>(day_offset) * 86400LL +
           static_cast<int64_t>(hour) * 3600LL + static_cast<int64_t>(min) * 60LL + sec;
}

SendQueue make_queue(size_t n) {
    SendQueue q;
    for (size_t i = 0; i < n; ++i) {
        q.push_back(SendEvent{jst_epoch(0, 7, 0) + static_cast<int64_t>(i) * 3600, 3900});
    }
    return q;
}

// A fake clock that advances by `step_ms` every time it is read after a send.
struct FakeClock {
    uint32_t now = 0;
    uint32_t step_ms = 0;
};

}  // namespace

void setUp() {}
void tearDown() {}

// --- 2.1 queue ---

void test_enqueue_appends_oldest_first() {
    SendQueue q;
    feeding::enqueue(q, SendEvent{100, 3900});
    feeding::enqueue(q, SendEvent{200, 3800});
    TEST_ASSERT_EQUAL_UINT(2, q.size());
    TEST_ASSERT_EQUAL_INT64(100, q[0].fed_epoch);
    TEST_ASSERT_EQUAL_INT64(200, q[1].fed_epoch);
}

void test_enqueue_65th_drops_oldest() {
    SendQueue q = make_queue(64);
    const int64_t second_oldest = q[1].fed_epoch;
    const size_t dropped = feeding::enqueue(q, SendEvent{jst_epoch(5, 0, 0), 3900});
    TEST_ASSERT_EQUAL_UINT(1, dropped);
    TEST_ASSERT_EQUAL_UINT(64, q.size());
    TEST_ASSERT_EQUAL_INT64(second_oldest, q.front().fed_epoch);
    TEST_ASSERT_EQUAL_INT64(jst_epoch(5, 0, 0), q.back().fed_epoch);
}

void test_serialize_roundtrip_survives_power_loss() {
    SendQueue q;
    q.push_back(SendEvent{jst_epoch(0, 7, 10), 3925});
    q.push_back(SendEvent{jst_epoch(0, 13, 43), 0});
    q.push_back(SendEvent{jst_epoch(1, 8, 0), -1});
    const auto bytes = feeding::serialize_queue(q);
    TEST_ASSERT_EQUAL_UINT(2 + 3 * 10, bytes.size());

    SendQueue restored;
    TEST_ASSERT_TRUE(feeding::deserialize_queue(bytes.data(), bytes.size(), restored));
    TEST_ASSERT_EQUAL_UINT(3, restored.size());
    for (size_t i = 0; i < 3; ++i) {
        TEST_ASSERT_EQUAL_INT64(q[i].fed_epoch, restored[i].fed_epoch);
        TEST_ASSERT_EQUAL_INT16(q[i].battery_mv, restored[i].battery_mv);
    }
}

void test_serialize_roundtrip_full_queue() {
    const SendQueue q = make_queue(64);
    const auto bytes = feeding::serialize_queue(q);
    TEST_ASSERT_EQUAL_UINT(2 + 64 * 10, bytes.size());
    SendQueue restored;
    TEST_ASSERT_TRUE(feeding::deserialize_queue(bytes.data(), bytes.size(), restored));
    TEST_ASSERT_EQUAL_UINT(64, restored.size());
    TEST_ASSERT_EQUAL_INT64(q.back().fed_epoch, restored.back().fed_epoch);
}

void test_max_serialized_queue_size_matches_serialization() {
    for (size_t n : {0u, 1u, 64u, 255u}) {
        TEST_ASSERT_EQUAL_UINT(feeding::serialize_queue(make_queue(n)).size(),
                               feeding::max_serialized_queue_size(n));
    }
}

void test_serialize_empty_queue() {
    const auto bytes = feeding::serialize_queue(SendQueue{});
    SendQueue restored = make_queue(2);
    TEST_ASSERT_TRUE(feeding::deserialize_queue(bytes.data(), bytes.size(), restored));
    TEST_ASSERT_TRUE(restored.empty());
}

void test_deserialize_rejects_malformed_data_as_empty() {
    const auto good = feeding::serialize_queue(make_queue(2));
    SendQueue out = make_queue(1);

    auto wrong_version = good;
    wrong_version[0] = 9;
    TEST_ASSERT_FALSE(feeding::deserialize_queue(wrong_version.data(), wrong_version.size(), out));
    TEST_ASSERT_TRUE(out.empty());

    auto count_too_big = good;
    count_too_big[1] = 65;
    TEST_ASSERT_FALSE(feeding::deserialize_queue(count_too_big.data(), count_too_big.size(), out));
    TEST_ASSERT_TRUE(out.empty());

    TEST_ASSERT_FALSE(feeding::deserialize_queue(good.data(), good.size() - 1, out));
    TEST_ASSERT_TRUE(out.empty());

    const uint8_t one_byte[1] = {1};
    TEST_ASSERT_FALSE(feeding::deserialize_queue(one_byte, 1, out));
    TEST_ASSERT_FALSE(feeding::deserialize_queue(nullptr, 0, out));
    TEST_ASSERT_TRUE(out.empty());
}

// --- 2.2 responses and flush ---

void test_classify_response() {
    using feeding::SendOutcome;
    TEST_ASSERT_EQUAL_INT(static_cast<int>(SendOutcome::kSent),
                          static_cast<int>(feeding::classify_response(200)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(SendOutcome::kDrop),
                          static_cast<int>(feeding::classify_response(400)));
    const int keep_and_stop[] = {403, 404, 500, 503, 201, 204, 302, 0, -1, -11};
    for (int status : keep_and_stop) {
        TEST_ASSERT_EQUAL_INT(static_cast<int>(SendOutcome::kKeepAndStop),
                              static_cast<int>(feeding::classify_response(status)));
    }
}

void test_flush_sends_oldest_first_and_empties_queue() {
    SendQueue q = make_queue(3);
    const SendQueue original = q;
    std::vector<int64_t> seen;
    FakeClock clock;
    const auto result = feeding::flush_queue(
        q, 8, 15000,
        [&](const SendEvent& e, uint32_t) {
            seen.push_back(e.fed_epoch);
            return 200;
        },
        [&]() { return clock.now; });
    TEST_ASSERT_EQUAL_UINT(3, result.sent);
    TEST_ASSERT_EQUAL_UINT(0, result.dropped);
    TEST_ASSERT_FALSE(result.stopped_early);
    TEST_ASSERT_TRUE(q.empty());
    TEST_ASSERT_EQUAL_UINT(3, seen.size());
    for (size_t i = 0; i < 3; ++i) TEST_ASSERT_EQUAL_INT64(original[i].fed_epoch, seen[i]);
}

void test_flush_400_is_dropped_and_continues() {
    SendQueue q = make_queue(3);
    int calls = 0;
    FakeClock clock;
    const auto result = feeding::flush_queue(
        q, 8, 15000,
        [&](const SendEvent&, uint32_t) { return ++calls == 1 ? 400 : 200; },
        [&]() { return clock.now; });
    TEST_ASSERT_EQUAL_UINT(2, result.sent);
    TEST_ASSERT_EQUAL_UINT(1, result.dropped);
    TEST_ASSERT_TRUE(q.empty());
}

void test_flush_403_keeps_everything_and_stops() {
    SendQueue q = make_queue(3);
    int calls = 0;
    FakeClock clock;
    const auto result = feeding::flush_queue(
        q, 8, 15000, [&](const SendEvent&, uint32_t) { ++calls; return 403; },
        [&]() { return clock.now; });
    TEST_ASSERT_EQUAL_INT(1, calls);
    TEST_ASSERT_EQUAL_UINT(0, result.sent);
    TEST_ASSERT_EQUAL_UINT(3, q.size());
    TEST_ASSERT_TRUE(result.stopped_early);
}

void test_flush_transport_failure_keeps_and_stops() {
    SendQueue q = make_queue(2);
    int calls = 0;
    FakeClock clock;
    const auto result = feeding::flush_queue(
        q, 8, 15000, [&](const SendEvent&, uint32_t) { ++calls; return -1; },
        [&]() { return clock.now; });
    TEST_ASSERT_EQUAL_INT(1, calls);
    TEST_ASSERT_EQUAL_UINT(2, q.size());
    TEST_ASSERT_TRUE(result.stopped_early);
}

void test_flush_success_then_failure_keeps_the_rest() {
    SendQueue q = make_queue(3);
    int calls = 0;
    FakeClock clock;
    const auto result = feeding::flush_queue(
        q, 8, 15000, [&](const SendEvent&, uint32_t) { return ++calls == 1 ? 200 : 503; },
        [&]() { return clock.now; });
    TEST_ASSERT_EQUAL_UINT(1, result.sent);
    TEST_ASSERT_EQUAL_UINT(2, q.size());
}

void test_flush_item_limit_leaves_the_ninth() {
    SendQueue q = make_queue(9);
    const int64_t ninth = q.back().fed_epoch;
    FakeClock clock;
    const auto result = feeding::flush_queue(
        q, 8, 15000, [&](const SendEvent&, uint32_t) { return 200; },
        [&]() { return clock.now; });
    TEST_ASSERT_EQUAL_UINT(8, result.sent);
    TEST_ASSERT_EQUAL_UINT(1, q.size());
    TEST_ASSERT_EQUAL_INT64(ninth, q.front().fed_epoch);
    TEST_ASSERT_TRUE(result.stopped_early);
}

void test_flush_exactly_eight_is_not_early() {
    SendQueue q = make_queue(8);
    FakeClock clock;
    const auto result = feeding::flush_queue(
        q, 8, 15000, [&](const SendEvent&, uint32_t) { return 200; },
        [&]() { return clock.now; });
    TEST_ASSERT_EQUAL_UINT(8, result.sent);
    TEST_ASSERT_TRUE(q.empty());
    TEST_ASSERT_FALSE(result.stopped_early);
}

void test_flush_time_limit_stops_and_passes_remaining_time() {
    SendQueue q = make_queue(5);
    FakeClock clock;
    std::vector<uint32_t> remaining;
    const auto result = feeding::flush_queue(
        q, 8, 15000,
        [&](const SendEvent&, uint32_t remaining_ms) {
            remaining.push_back(remaining_ms);
            clock.now += 6000;  // each request takes 6 s
            return 200;
        },
        [&]() { return clock.now; });
    // Sends start at 0 s, 6 s and 12 s; at 18 s the 15 s budget is spent.
    TEST_ASSERT_EQUAL_UINT(3, result.sent);
    TEST_ASSERT_EQUAL_UINT(2, q.size());
    TEST_ASSERT_TRUE(result.stopped_early);
    TEST_ASSERT_EQUAL_UINT(3, remaining.size());
    TEST_ASSERT_EQUAL_UINT32(15000, remaining[0]);
    TEST_ASSERT_EQUAL_UINT32(9000, remaining[1]);
    TEST_ASSERT_EQUAL_UINT32(3000, remaining[2]);
}

void test_flush_empty_queue_does_nothing() {
    SendQueue q;
    int calls = 0;
    FakeClock clock;
    const auto result = feeding::flush_queue(
        q, 8, 15000, [&](const SendEvent&, uint32_t) { ++calls; return 200; },
        [&]() { return clock.now; });
    TEST_ASSERT_EQUAL_INT(0, calls);
    TEST_ASSERT_EQUAL_UINT(0, result.sent);
    TEST_ASSERT_FALSE(result.stopped_early);
}

void test_flush_survives_millis_wraparound() {
    SendQueue q = make_queue(3);
    FakeClock clock;
    clock.now = UINT32_MAX - 1000;
    const auto result = feeding::flush_queue(
        q, 8, 15000,
        [&](const SendEvent&, uint32_t) {
            clock.now += 500;
            return 200;
        },
        [&]() { return clock.now; });
    TEST_ASSERT_EQUAL_UINT(3, result.sent);
    TEST_ASSERT_TRUE(q.empty());
}

// --- 2.3 JSON body ---

void test_json_with_all_fields() {
    std::string json;
    const SendEvent e{jst_epoch(0, 13, 43, 12), 3925};
    TEST_ASSERT_TRUE(feeding::build_event_json(e, "logger 1", json));
    TEST_ASSERT_EQUAL_STRING(
        "{\"fed_at\":\"2026-12-08T13:43:12+09:00\",\"device\":\"logger 1\",\"battery_v\":3.93}",
        json.c_str());
}

void test_json_fed_at_across_the_jst_midnight() {
    std::string json;
    TEST_ASSERT_TRUE(feeding::build_event_json(SendEvent{1796655600LL, 3900}, "d", json));
    TEST_ASSERT_NOT_EQUAL(std::string::npos, json.find("\"fed_at\":\"2026-12-08T00:00:00+09:00\""));
    TEST_ASSERT_TRUE(feeding::build_event_json(SendEvent{1796655599LL, 3900}, "d", json));
    TEST_ASSERT_NOT_EQUAL(std::string::npos, json.find("\"fed_at\":\"2026-12-07T23:59:59+09:00\""));
}

void test_json_battery_bounds() {
    std::string json;
    const int16_t omitted[] = {0, -1, 2499, 4501, 9999};
    for (int16_t mv : omitted) {
        TEST_ASSERT_TRUE(feeding::build_event_json(SendEvent{k2026_12_08_00_00_JST, mv}, "d", json));
        TEST_ASSERT_EQUAL_size_t(std::string::npos, json.find("battery_v"));
    }
    TEST_ASSERT_TRUE(feeding::build_event_json(SendEvent{k2026_12_08_00_00_JST, 2500}, "d", json));
    TEST_ASSERT_NOT_EQUAL(std::string::npos, json.find("\"battery_v\":2.50"));
    TEST_ASSERT_TRUE(feeding::build_event_json(SendEvent{k2026_12_08_00_00_JST, 4500}, "d", json));
    TEST_ASSERT_NOT_EQUAL(std::string::npos, json.find("\"battery_v\":4.50"));
    TEST_ASSERT_TRUE(feeding::build_event_json(SendEvent{k2026_12_08_00_00_JST, 3920}, "d", json));
    TEST_ASSERT_NOT_EQUAL(std::string::npos, json.find("\"battery_v\":3.92"));
}

void test_json_only_schema_fields() {
    std::string json;
    TEST_ASSERT_TRUE(feeding::build_event_json(SendEvent{k2026_12_08_00_00_JST, 3900}, "logger 1", json));
    TEST_ASSERT_EQUAL_size_t(std::string::npos, json.find("received_at"));
    TEST_ASSERT_EQUAL_CHAR('{', json.front());
    TEST_ASSERT_EQUAL_CHAR('}', json.back());
}

void test_json_rejects_invalid_device_names() {
    std::string json = "stale";
    const SendEvent e{k2026_12_08_00_00_JST, 3900};
    TEST_ASSERT_FALSE(feeding::build_event_json(e, "", json));
    TEST_ASSERT_TRUE(json.empty());
    TEST_ASSERT_FALSE(feeding::build_event_json(e, nullptr, json));
    TEST_ASSERT_FALSE(feeding::build_event_json(e, "a\"b", json));
    TEST_ASSERT_FALSE(feeding::build_event_json(e, "a\\b", json));
    TEST_ASSERT_FALSE(feeding::build_event_json(e, "a\nb", json));
    TEST_ASSERT_FALSE(feeding::build_event_json(e, std::string(33, 'x').c_str(), json));
    TEST_ASSERT_TRUE(feeding::build_event_json(e, std::string(32, 'x').c_str(), json));
}

void test_json_fw_version() {
    std::string json;
    const SendEvent e{jst_epoch(0, 13, 43, 12), 3925};
    TEST_ASSERT_TRUE(feeding::build_event_json(e, "logger 1", json, "0.3.0"));
    TEST_ASSERT_EQUAL_STRING(
        "{\"fed_at\":\"2026-12-08T13:43:12+09:00\",\"device\":\"logger 1\",\"battery_v\":3.93,"
        "\"fw_version\":\"0.3.0\"}",
        json.c_str());
    // unknown and dirty versions are sent as they are.
    TEST_ASSERT_TRUE(feeding::build_event_json(e, "d", json, "unknown"));
    TEST_ASSERT_NOT_EQUAL(std::string::npos, json.find("\"fw_version\":\"unknown\""));
    TEST_ASSERT_TRUE(feeding::build_event_json(e, "d", json, "0.2.1-3-g1a2b3c4-dirty"));
    TEST_ASSERT_NOT_EQUAL(std::string::npos, json.find("\"fw_version\":\"0.2.1-3-g1a2b3c4-dirty\""));
    // fw_version is also sent when the battery value is left out.
    TEST_ASSERT_TRUE(feeding::build_event_json(SendEvent{e.fed_epoch, 0}, "d", json, "0.3.0"));
    TEST_ASSERT_EQUAL_size_t(std::string::npos, json.find("battery_v"));
    TEST_ASSERT_NOT_EQUAL(std::string::npos, json.find("\"fw_version\":\"0.3.0\""));
}

void test_json_leaves_out_an_unusable_fw_version() {
    std::string json;
    const SendEvent e{jst_epoch(0, 13, 43, 12), 3925};
    const char* bad[] = {nullptr, "", "a b", "a\"b", "a\\b", "a\nb", "\x7f", "caf\xc3\xa9"};
    for (const char* v : bad) {
        TEST_ASSERT_TRUE(feeding::build_event_json(e, "d", json, v));
        TEST_ASSERT_EQUAL_size_t(std::string::npos, json.find("fw_version"));
        TEST_ASSERT_EQUAL_CHAR('}', json.back());
    }
}


// --- diagnostics (diag) ---

void test_format_diag_all_parts() {
    feeding::DiagInfo info;
    info.queue_depth = 2;
    info.wifi_ms = 3400;
    info.last_failure = feeding::SendFailure{true, false, -11, 5003};
    TEST_ASSERT_EQUAL_STRING("q=2;wifi=3400;err=-11/5003", feeding::format_diag(info).c_str());
}

void test_format_diag_leaves_out_unknown_parts() {
    feeding::DiagInfo info;
    TEST_ASSERT_EQUAL_STRING("", feeding::format_diag(info).c_str());
    info.queue_depth = 0;
    TEST_ASSERT_EQUAL_STRING("q=0", feeding::format_diag(info).c_str());
    info.queue_depth = -1;
    info.wifi_ms = 120;
    TEST_ASSERT_EQUAL_STRING("wifi=120", feeding::format_diag(info).c_str());
    info.wifi_ms = -1;
    info.last_failure = feeding::SendFailure{true, true, 0, 10000};
    TEST_ASSERT_EQUAL_STRING("err=W/10000", feeding::format_diag(info).c_str());
}

void test_format_diag_stays_within_the_schema_limit() {
    feeding::DiagInfo info;
    info.queue_depth = 64;
    info.wifi_ms = 4294967295LL;
    info.last_failure = feeding::SendFailure{true, false, -100000, 4294967295u};
    const std::string diag = feeding::format_diag(info);
    TEST_ASSERT_TRUE(diag.size() > 0);
    TEST_ASSERT_TRUE(diag.size() <= feeding::kDiagMaxLength);
}

void test_failure_text_roundtrip() {
    const feeding::SendFailure cases[] = {
        {true, false, -11, 5003}, {true, false, 503, 120}, {true, false, 403, 0}, {true, true, 0, 10000}};
    for (const auto& f : cases) {
        feeding::SendFailure back;
        TEST_ASSERT_TRUE(feeding::parse_failure(feeding::format_failure(f).c_str(), back));
        TEST_ASSERT_TRUE(back.present);
        TEST_ASSERT_EQUAL(f.wifi, back.wifi);
        if (!f.wifi) TEST_ASSERT_EQUAL_INT(f.code, back.code);
        TEST_ASSERT_EQUAL_UINT32(f.ms, back.ms);
    }
    TEST_ASSERT_EQUAL_STRING("", feeding::format_failure(feeding::SendFailure{}).c_str());
}

void test_parse_failure_rejects_malformed_text() {
    const char* bad[] = {nullptr, "", "x", "W", "W/", "-11", "-11/", "/5", "-11/5x", "1/-5", "W/99999999999", "12/ 5"};
    for (const char* t : bad) {
        feeding::SendFailure out;
        out.present = true;
        TEST_ASSERT_FALSE(feeding::parse_failure(t, out));
        TEST_ASSERT_FALSE(out.present);
    }
}

void test_json_diag() {
    std::string json;
    const SendEvent e{jst_epoch(0, 13, 43, 12), 3925};
    TEST_ASSERT_TRUE(feeding::build_event_json(e, "logger 1", json, "0.4.0", "q=2;wifi=3400;err=-11/5003"));
    TEST_ASSERT_EQUAL_STRING(
        "{\"fed_at\":\"2026-12-08T13:43:12+09:00\",\"device\":\"logger 1\",\"battery_v\":3.93,"
        "\"fw_version\":\"0.4.0\",\"diag\":\"q=2;wifi=3400;err=-11/5003\"}",
        json.c_str());
    // diag is left out, and the record is still sent, when it cannot be used.
    const std::string too_long(feeding::kDiagMaxLength + 1, 'a');
    const char* bad[] = {nullptr, "", "a b", "a\"b", "a\\b", "a\nb", too_long.c_str()};
    for (const char* d : bad) {
        TEST_ASSERT_TRUE(feeding::build_event_json(e, "d", json, "0.4.0", d));
        TEST_ASSERT_EQUAL_size_t(std::string::npos, json.find("diag"));
        TEST_ASSERT_EQUAL_CHAR('}', json.back());
    }
    const std::string at_limit(feeding::kDiagMaxLength, 'a');
    TEST_ASSERT_TRUE(feeding::build_event_json(e, "d", json, "0.4.0", at_limit.c_str()));
    TEST_ASSERT_NOT_EQUAL(std::string::npos, json.find("\"diag\":\"" + at_limit + "\""));
}

void test_diag_goes_with_the_first_record_only() {
    SendQueue q = make_queue(3);
    FakeClock clock;
    std::vector<std::string> seen;
    const auto session = feeding::flush_queue_with_diag(
        q, 8, 15000, "q=3;wifi=900",
        [&](const SendEvent&, const char* diag, uint32_t) {
            seen.push_back(diag == nullptr ? "(none)" : diag);
            return 200;
        },
        [&]() { return clock.now; });
    TEST_ASSERT_EQUAL_UINT(3, seen.size());
    TEST_ASSERT_EQUAL_STRING("q=3;wifi=900", seen[0].c_str());
    TEST_ASSERT_EQUAL_STRING("(none)", seen[1].c_str());
    TEST_ASSERT_EQUAL_STRING("(none)", seen[2].c_str());
    TEST_ASSERT_TRUE(session.diag_delivered);
    TEST_ASSERT_FALSE(session.failure.present);
    TEST_ASSERT_TRUE(q.empty());
}

void test_no_diag_means_none_is_sent() {
    SendQueue q = make_queue(2);
    FakeClock clock;
    int with_diag = 0;
    const auto session = feeding::flush_queue_with_diag(
        q, 8, 15000, "",
        [&](const SendEvent&, const char* diag, uint32_t) {
            if (diag != nullptr) ++with_diag;
            return 200;
        },
        [&]() { return clock.now; });
    TEST_ASSERT_EQUAL_INT(0, with_diag);
    TEST_ASSERT_FALSE(session.diag_delivered);
}

void test_failure_is_recorded_with_code_and_duration() {
    SendQueue q = make_queue(2);
    FakeClock clock;
    const auto session = feeding::flush_queue_with_diag(
        q, 8, 15000, "q=2",
        [&](const SendEvent&, const char*, uint32_t) {
            clock.now += 5003;
            return -11;
        },
        [&]() { return clock.now; });
    TEST_ASSERT_TRUE(session.failure.present);
    TEST_ASSERT_FALSE(session.failure.wifi);
    TEST_ASSERT_EQUAL_INT(-11, session.failure.code);
    TEST_ASSERT_EQUAL_UINT32(5003, session.failure.ms);
    TEST_ASSERT_FALSE(session.diag_delivered);
    TEST_ASSERT_EQUAL_UINT(2, q.size());
}

void test_400_is_not_a_failure_and_does_not_deliver_diag() {
    SendQueue q = make_queue(1);
    FakeClock clock;
    const auto session = feeding::flush_queue_with_diag(
        q, 8, 15000, "q=1",
        [&](const SendEvent&, const char*, uint32_t) { return 400; },
        [&]() { return clock.now; });
    TEST_ASSERT_FALSE(session.failure.present);
    TEST_ASSERT_FALSE(session.diag_delivered);
    TEST_ASSERT_EQUAL_UINT(1, session.flush.dropped);
}

void test_a_later_failure_still_counts_the_diag_as_delivered() {
    // The first record (with diag) gets a 200, the second fails: the failure is
    // reported for the next send, and the diag still counts as delivered.
    SendQueue q = make_queue(2);
    FakeClock clock;
    int calls = 0;
    const auto session = feeding::flush_queue_with_diag(
        q, 8, 15000, "q=2",
        [&](const SendEvent&, const char*, uint32_t) { return ++calls == 1 ? 200 : 503; },
        [&]() { return clock.now; });
    TEST_ASSERT_TRUE(session.diag_delivered);
    TEST_ASSERT_TRUE(session.failure.present);
    TEST_ASSERT_EQUAL_INT(503, session.failure.code);
    TEST_ASSERT_EQUAL_UINT(1, q.size());
}

// --- 2.4 redraw, sound, marks ---

void test_should_send_only_for_a_recorded_feeding() {
    using feeding::BootAction;
    TEST_ASSERT_TRUE(feeding::should_send(BootAction::kRecord));
    TEST_ASSERT_FALSE(feeding::should_send(BootAction::kIgnore));
    TEST_ASSERT_FALSE(feeding::should_send(BootAction::kRedrawOnly));
    TEST_ASSERT_FALSE(feeding::should_send(BootAction::kClockUnset));
}

void test_redraw_only_when_the_mark_changes() {
    TEST_ASSERT_TRUE(feeding::should_redraw_after_send(false, true));   // send failed
    TEST_ASSERT_FALSE(feeding::should_redraw_after_send(false, false)); // send succeeded
    TEST_ASSERT_FALSE(feeding::should_redraw_after_send(true, true));   // still failing
    TEST_ASSERT_TRUE(feeding::should_redraw_after_send(true, false));   // backlog cleared
}

void test_sound_after_send() {
    using feeding::BuzzerSound;
    TEST_ASSERT_EQUAL_INT(static_cast<int>(BuzzerSound::kRecorded),
                          static_cast<int>(feeding::sound_after_send(false)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(BuzzerSound::kRecordedUnsent),
                          static_cast<int>(feeding::sound_after_send(true)));
}

void test_format_display_unsent_mark_combinations() {
    TEST_ASSERT_EQUAL_STRING("", feeding::format_display(0, 0, false, false, false).status_line.c_str());
    TEST_ASSERT_EQUAL_STRING("未送信", feeding::format_display(0, 0, false, false, true).status_line.c_str());
    TEST_ASSERT_EQUAL_STRING("時計未設定  未送信",
                             feeding::format_display(0, 0, true, false, true).status_line.c_str());
    TEST_ASSERT_EQUAL_STRING("未送信  充電して",
                             feeding::format_display(0, 0, false, true, true).status_line.c_str());
    TEST_ASSERT_EQUAL_STRING("時計未設定  未送信  充電して",
                             feeding::format_display(0, 0, true, true, true).status_line.c_str());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_enqueue_appends_oldest_first);
    RUN_TEST(test_enqueue_65th_drops_oldest);
    RUN_TEST(test_serialize_roundtrip_survives_power_loss);
    RUN_TEST(test_serialize_roundtrip_full_queue);
    RUN_TEST(test_max_serialized_queue_size_matches_serialization);
    RUN_TEST(test_serialize_empty_queue);
    RUN_TEST(test_deserialize_rejects_malformed_data_as_empty);
    RUN_TEST(test_classify_response);
    RUN_TEST(test_flush_sends_oldest_first_and_empties_queue);
    RUN_TEST(test_flush_400_is_dropped_and_continues);
    RUN_TEST(test_flush_403_keeps_everything_and_stops);
    RUN_TEST(test_flush_transport_failure_keeps_and_stops);
    RUN_TEST(test_flush_success_then_failure_keeps_the_rest);
    RUN_TEST(test_flush_item_limit_leaves_the_ninth);
    RUN_TEST(test_flush_exactly_eight_is_not_early);
    RUN_TEST(test_flush_time_limit_stops_and_passes_remaining_time);
    RUN_TEST(test_flush_empty_queue_does_nothing);
    RUN_TEST(test_flush_survives_millis_wraparound);
    RUN_TEST(test_json_with_all_fields);
    RUN_TEST(test_json_fed_at_across_the_jst_midnight);
    RUN_TEST(test_json_battery_bounds);
    RUN_TEST(test_json_only_schema_fields);
    RUN_TEST(test_json_rejects_invalid_device_names);
    RUN_TEST(test_json_fw_version);
    RUN_TEST(test_json_leaves_out_an_unusable_fw_version);
    RUN_TEST(test_format_diag_all_parts);
    RUN_TEST(test_format_diag_leaves_out_unknown_parts);
    RUN_TEST(test_format_diag_stays_within_the_schema_limit);
    RUN_TEST(test_failure_text_roundtrip);
    RUN_TEST(test_parse_failure_rejects_malformed_text);
    RUN_TEST(test_json_diag);
    RUN_TEST(test_diag_goes_with_the_first_record_only);
    RUN_TEST(test_no_diag_means_none_is_sent);
    RUN_TEST(test_failure_is_recorded_with_code_and_duration);
    RUN_TEST(test_400_is_not_a_failure_and_does_not_deliver_diag);
    RUN_TEST(test_a_later_failure_still_counts_the_diag_as_delivered);
    RUN_TEST(test_should_send_only_for_a_recorded_feeding);
    RUN_TEST(test_redraw_only_when_the_mark_changes);
    RUN_TEST(test_sound_after_send);
    RUN_TEST(test_format_display_unsent_mark_combinations);
    return UNITY_END();
}
