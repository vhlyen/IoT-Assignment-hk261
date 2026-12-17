// Kiểm tra tình huống N06 trên laptop; không thay thế thử nghiệm kit/flash thật.
#include "event_detector.h"
#include "event_journal.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <vector>

using event_log::Type;
int main() {
    std::vector<Type> events;
    event_log::Detector detector(15000, 3200, 3000);
    fan_policy::Policy policy(15000, 3200, 3000, true);
    auto observe = [&](uint32_t now) {
        policy.tick(now);
        detector.observe(policy.state(), now, [&](Type e) { events.push_back(e); });
    };
    auto count = [&](Type type) { return std::count(events.begin(), events.end(), type); };
    uint32_t sequence = 0;
    auto sample = [&](uint32_t now, int temp, bool valid = true, bool simulated = true) {
        board_link::SensorPacket p{};
        p.bootId = 123;
        p.sequence = ++sequence;
        p.temperatureCentiC = temp;
        p.flags = (valid ? board_link::TemperatureValid : 0) | (simulated ? board_link::Simulated : 0);
        assert(policy.accept(p, now, now));
        observe(now);
    };
    observe(100);
    assert(count(Type::Boot) == 1 && count(Type::DataLost) == 0);
    policy.setMode(fan_policy::Mode::Auto, 100);
    observe(100);
    sample(1000, 2900);
    assert(count(Type::DataReady) == 1);
    sample(6000, 3300);
    assert(detector.hot() && policy.state().fanOn);
    assert(count(Type::TemperatureHigh) == 1 && count(Type::FanOn) == 1);
    // Tải nhiều trang / gọi fanState nhiều lần không tạo thêm cảnh báo.
    for (int i = 0; i < 1000; ++i) observe(6000 + i);
    sample(11000, 3100);
    assert(detector.hot() && policy.state().fanOn);
    assert(count(Type::TemperatureHigh) == 1 && count(Type::TemperatureNormal) == 0);
    sample(16000, 2900);
    assert(!detector.hot() && !policy.state().fanOn);
    assert(count(Type::TemperatureNormal) == 1 && count(Type::FanOff) == 1);
    // Mất mẫu khi quạt đang ON -> tắt. Không dùng nhiệt độ cũ để kết thúc nóng.
    sample(21000, 3300);
    observe(35999);
    assert(count(Type::DataLost) == 0);
    observe(36000);
    assert(!policy.state().fanOn && detector.hot() && count(Type::DataLost) == 1);
    for (int i = 0; i < 100; ++i) observe(37000 + i);
    assert(count(Type::DataLost) == 1);
    sample(40000, 2900);
    assert(count(Type::DataRestored) == 1 && count(Type::TemperatureNormal) == 2);
    sample(45000, 0, false);
    sample(50000, 0, false);
    assert(count(Type::SensorInvalid) == 1);
    sample(55000, 3100, true, false);
    assert(count(Type::SensorRecovered) == 1 && count(Type::SourceChanged) == 1);
    // Manual vẫn phát hiện nhiệt độ cao nhưng không tự bật quạt.
    policy.setMode(fan_policy::Mode::Manual, 56000);
    observe(56000);
    sample(60000, 3200, true, false);
    assert(detector.hot() && !policy.state().fanOn);
    // Chưa từng nhận A: chỉ báo mất dữ liệu sau thời gian chờ 15 giây.
    event_log::Detector waiting(15000, 3200, 3000);
    fan_policy::State empty;
    int lost = 0, restored = 0;
    auto emit = [&](Type t) { lost += t == Type::DataLost; restored += t == Type::DataRestored; };
    waiting.observe(empty, 14999, emit);
    assert(lost == 0);
    waiting.observe(empty, 15000, emit);
    waiting.observe(empty, 20000, emit);
    assert(lost == 1);
    empty.hasSample = empty.sampleValid = true;
    empty.receivedAtMs = 21000;
    empty.temperatureCentiC = 2900;
    waiting.observe(empty, 21000, emit);
    assert(restored == 1);
    // millis quay vòng sau khoảng 49 ngày không gây timeout sớm.
    event_log::Detector wrap(15000, 3200, 3000);
    empty.receivedAtMs = 0xfffffff0u;
    lost = 0;
    wrap.observe(empty, 0xfffffff0u, emit);
    wrap.observe(empty, 100u, emit);
    assert(lost == 0);
    wrap.observe(empty, uint32_t(0xfffffff0u + 15000u), emit);
    assert(lost == 1);

    event_log::Image image{};
    for (int i = 0; i < 100; ++i) {
        event_log::Record r{};
        r.type = uint8_t(Type::TemperatureHigh);
        event_log::append(image, r);
    }
    assert(image.header.count == 64 && image.records[0].id == 37 && image.records[63].id == 100);
    ++image.header.generation;
    image.header.crc = event_log::checksum(image);
    assert(event_log::valid(image));
    // Mô phỏng ghi/đọc bytes của journal và mất nguồn khi ghi bank mới.
    std::vector<unsigned char> bytes(sizeof(image));
    std::memcpy(bytes.data(), &image, sizeof(image));
    event_log::Image recovered{};
    std::memcpy(&recovered, bytes.data(), sizeof(recovered));
    assert(event_log::valid(recovered) && recovered.records[63].id == 100);
    auto next = recovered;
    ++next.header.generation;
    event_log::append(next, event_log::Record{});
    next.header.crc = event_log::checksum(next);
    assert(event_log::valid(next) && event_log::newer(next.header.generation, recovered.header.generation));
    // Mọi byte của ảnh thay đổi một bit đều bị CRC/header phát hiện.
    for (size_t i = 0; i < sizeof(next); ++i) {
        auto bad = next;
        reinterpret_cast<unsigned char*>(&bad)[i] ^= 1;
        assert(!event_log::valid(bad));
    }
    assert(event_log::valid(recovered));  // Bank cũ vẫn dùng được.
    assert(event_log::newer(0u, 0xffffffffu));
    std::puts("PASS N06: hysteresis, dedup, timeout/recovery, invalid sensor, manual, wrap, 64-row journal and CRC/recovery.");
}
