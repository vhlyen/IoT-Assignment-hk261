#include "sample_codec.h"
#include "espnow_protocol.h"
#include <cassert>
#include <cmath>
#include <cstring>
#include <iostream>

int main() {
    using sample_codec::RegisterType;
    uint16_t words[2] = {287, 0};
    assert(std::fabs(sample_codec::decodeRegisters(words, RegisterType::Signed16, 0.1f, 0) - 28.7f) < .001f);
    words[0] = 0xFFC9;  // -55 * 0.1 C
    assert(std::fabs(sample_codec::decodeRegisters(words, RegisterType::Signed16, 0.1f, 0) + 5.5f) < .001f);
    words[0] = 60000;
    assert(sample_codec::decodeRegisters(words, RegisterType::Unsigned16, 0.01f, -600) == 0);
    words[0] = 0x41D4; words[1] = 0;  // IEEE754 26.5
    assert(sample_codec::decodeRegisters(words, RegisterType::Float32HighFirst, 1, 0) == 26.5f);
    words[0] = 0; words[1] = 0x41D4;
    assert(sample_codec::decodeRegisters(words, RegisterType::Float32LowFirst, 1, 0) == 26.5f);
    assert(!sample_codec::temperatureValid(NAN));
    assert(!sample_codec::temperatureValid(INFINITY));
    assert(sample_codec::temperatureValid(-5.5f));
    assert(!sample_codec::temperatureValid(151));

    board_link::SensorPacket packet{};
    packet.magic = board_link::Magic;
    packet.version = board_link::Version;
    packet.flags = board_link::TemperatureValid | board_link::Simulated;
    packet.bootId = 123;
    packet.sequence = 1;
    packet.temperatureCentiC = -550;
    packet.humidityCentiPercent = board_link::MissingValue;
    auto* bytes = reinterpret_cast<const uint8_t*>(&packet);
    board_link::SensorPacket received{};
    assert(board_link::decode(bytes, sizeof(packet), received));
    assert(received.temperatureCentiC == -550 && received.sequence == 1);
    assert(!board_link::decode(bytes, sizeof(packet) - 1, received));
    assert(!board_link::decode(nullptr, sizeof(packet), received));
    packet.version = 2;
    assert(!board_link::decode(bytes, sizeof(packet), received));
    packet.version = board_link::Version;
    packet.magic = 0;
    assert(!board_link::decode(bytes, sizeof(packet), received));
    packet.magic = board_link::Magic;
    packet.flags = 0x80;
    assert(!board_link::decode(bytes, sizeof(packet), received));
    packet.flags = board_link::TemperatureValid;
    packet.temperatureCentiC = board_link::MissingValue;
    assert(!board_link::decode(bytes, sizeof(packet), received));
    packet.flags = 0;  // Invalid sample is an explicit status packet.
    assert(board_link::decode(bytes, sizeof(packet), received));
    std::cout << "PASS: Modbus signed/unsigned/Float32 conversion and ESP-NOW packet validation\n";
}
