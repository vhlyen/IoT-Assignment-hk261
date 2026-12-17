/* Kiểm tra logic không cần kit. assert sai sẽ dừng chương trình, không ghi nhận PASS giả. */
#include "fan_policy.h"
#include "fan_output.h"
#include "protocol_utils.h"
#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>

using fan_policy::Mode;
using fan_policy::Error;
using fan_policy::Reason;
board_link::SensorPacket sample(uint32_t seq, int32_t temp, uint32_t boot = 10,
                               bool valid = true) {
    board_link::SensorPacket p{};
    p.magic = board_link::Magic;
    p.version = board_link::Version;
    p.flags = valid ? board_link::TemperatureValid : 0;
    p.bootId = boot;
    p.sequence = seq;
    p.temperatureCentiC = valid ? temp : board_link::MissingValue;
    p.humidityCentiPercent = board_link::MissingValue;
    return p;
}
int main() {
    // Kiểm tra ánh xạ quạt hai chân: không trường hợp nào trả HIGH/HIGH.
    for (bool on : {false, true}) {
        for (bool reverse : {false, true}) {
            auto pins = fan_output::dualInput(on, reverse);
            assert(!(pins.s1 && pins.s2));
            assert(on ? (pins.s1 != pins.s2) : (!pins.s1 && !pins.s2));
            if (on) assert(reverse ? pins.s2 : pins.s1);
        }
    }
    fan_policy::Policy policy(15000, 3200, 3000, true);
    assert(!policy.state().fanOn && policy.state().mode == Mode::Manual);
    assert(policy.setMode(Mode::Auto, 0) == Error::None);
    assert(!policy.state().fanOn && policy.state().reason == Reason::MissingSample);
    const int32_t temperatures[] = {2900, 3300, 3100, 2900};
    const bool outputs[] = {false, true, true, false};
    for (uint32_t i = 0; i < 4; ++i) {
        assert(policy.accept(sample(i + 1, temperatures[i]), i * 5000, i * 5000));
        assert(policy.state().fanOn == outputs[i]);
    }
    assert(policy.accept(sample(5, 3300), 20000, 20000));
    assert(policy.setFan(false, 20001) == Error::AutoMode);
    assert(policy.state().fanOn);
    assert(!policy.accept(sample(5, 3300), 34000, 34000));  // Duplicate cannot renew timeout.
    assert(policy.state().receivedAtMs == 20000);
    policy.tick(34999);
    assert(policy.state().fanOn);
    policy.tick(35000);
    assert(!policy.state().fanOn && policy.state().reason == Reason::StaleSample);
    assert(policy.accept(sample(6, 3300), 36000, 36000));
    assert(policy.state().fanOn);
    assert(policy.accept(sample(7, 0, 10, false), 36001, 36001));
    assert(!policy.state().fanOn && policy.state().reason == Reason::InvalidSample);
    assert(!policy.accept(sample(6, 3300), 36002, 36002));  // Out of order.
    assert(policy.accept(sample(1, 3300, 11), 37000, 37000));  // A reboot.
    assert(!policy.accept(sample(8, 3300, 10), 37001, 37001));  // Old boot delayed packet.
    assert(!policy.accept(sample(2, 3300, 11), 1000, 38000));  // Queued stale packet.
    assert(policy.setMode(Mode::Manual, 38001) == Error::None);
    assert(!policy.state().fanOn);
    assert(policy.setFan(true, 38002) == Error::None);
    assert(policy.setMode(Mode::Manual, 38003) == Error::None);
    assert(policy.state().fanOn);  // Repeating current mode is idempotent.
    assert(policy.accept(sample(2, 2900, 11), 38004, 38004));
    assert(policy.state().fanOn);  // Samples never override Manual.
    policy.beginUpdate();
    assert(!policy.state().fanOn && policy.state().updating);
    assert(policy.setFan(true, 38005) == Error::Updating);
    assert(policy.setMode(Mode::Auto, 38005) == Error::Updating);
    policy.endFailedUpdate();
    assert(policy.state().mode == Mode::Manual && !policy.state().fanOn);
    assert(policy.setFan(true, 38006) == Error::None);

    fan_policy::Policy unconfigured(15000, 3200, 3000, false);
    assert(unconfigured.setFan(true, 0) == Error::OutputNotConfigured);
    assert(unconfigured.setFan(false, 0) == Error::None);
    unconfigured.setMode(Mode::Auto, 0);
    unconfigured.accept(sample(1, 3300), 0, 0);
    assert(!unconfigured.state().fanOn);
    assert(unconfigured.state().reason == Reason::OutputNotConfigured);

    fan_policy::Policy wrap(15000, 3200, 3000, true);
    wrap.setMode(Mode::Auto, UINT32_MAX - 1000);
    wrap.accept(sample(1, 3300), UINT32_MAX - 1000, UINT32_MAX - 1000);
    wrap.tick(1000);
    assert(wrap.state().fanOn);
    wrap.tick(14000);
    assert(!wrap.state().fanOn);

    uint32_t request = 0, chunk = 0;
    assert(protocol_utils::chunkTopic("v2/fw/response/4294967295/chunk/123", request, chunk));
    assert(request == UINT32_MAX && chunk == 123);
    assert(!protocol_utils::chunkTopic("v2/fw/response/4294967296/chunk/0", request, chunk));
    assert(!protocol_utils::chunkTopic("v2/fw/response/1/chunk/2/junk", request, chunk));
    assert(!protocol_utils::chunkTopic("v2/fw/response/-1/chunk/0", request, chunk));
    assert(!protocol_utils::chunkTopic(nullptr, request, chunk));
    assert(protocol_utils::rpcRequest("v1/devices/me/rpc/request/42", request) && request == 42);
    assert(!protocol_utils::rpcRequest("v1/devices/me/rpc/request/42x", request));
    assert(!protocol_utils::rpcRequest("v1/devices/me/rpc/request/", request));

    uint8_t digest[32]{};
    const char* zeros = "0000000000000000000000000000000000000000000000000000000000000000";
    assert(protocol_utils::checksumMatches(digest, zeros));
    digest[31] = 0xAF;
    assert(protocol_utils::checksumMatches(digest,
           "00000000000000000000000000000000000000000000000000000000000000AF"));
    assert(!protocol_utils::checksumMatches(digest, zeros));
    assert(!protocol_utils::sha256Hex("not_a_checksum"));
    assert(!protocol_utils::sha256Hex(nullptr));
    assert(!protocol_utils::sha256Hex(
           "g000000000000000000000000000000000000000000000000000000000000000"));
    board_link::SensorPacket decoded{};
    auto packet = sample(1, -550);
    assert(board_link::decode(reinterpret_cast<uint8_t*>(&packet), sizeof(packet), decoded));
    assert(decoded.temperatureCentiC == -550);
    packet.version++;
    assert(!board_link::decode(reinterpret_cast<uint8_t*>(&packet), sizeof(packet), decoded));
    std::cout << "PASS: dual-input fan, Manual/Auto, hysteresis, timeout, dedup/reboot, OTA lock, topic/checksum checks.\n";
}
