#include <ImprovWiFiLibrary.h>
#include <algorithm>
#include <cassert>
#include <deque>
#include <iostream>

uint32_t fakeMillis = 0;
FakeWiFi WiFi;
static int connectionAttempts = 0;
static std::string connectedSsid, connectedPassword;

static bool connect(const char* ssid, const char* password) {
    ++connectionAttempts;
    connectedSsid = ssid;
    connectedPassword = password;
    return true;
}

struct Packet {
    uint8_t type;
    std::vector<uint8_t> payload;
};

class SerialStream : public Stream {
public:
    std::deque<uint8_t> input;
    std::vector<uint8_t> output;
    int available() override { return static_cast<int>(input.size()); }
    int read() override {
        assert(!input.empty());
        uint8_t byte = input.front();
        input.pop_front();
        return byte;
    }
    size_t write(uint8_t byte) override {
        output.push_back(byte);
        return 1;
    }
    size_t write(const uint8_t* bytes, size_t size) override {
        output.insert(output.end(), bytes, bytes + size);
        return size;
    }
    std::vector<Packet> takePackets() {
        std::vector<Packet> packets;
        size_t index = 0;
        while (index < output.size()) {
            // Preserve the installer patch: every response starts a fresh line.
            assert(output[index++] == '\n');
            size_t begin = index;
            assert(output.size() - index >= 10);
            assert(std::equal(output.begin() + index, output.begin() + index + 6, "IMPROV"));
            assert(output[index + 6] == 1);
            size_t length = output[index + 8];
            assert(length + 10 <= output.size() - index);
            uint8_t checksum = 0;
            for (size_t i = 0; i < length + 9; ++i) checksum += output[index + i];
            assert(checksum == output[index + length + 9]);
            packets.push_back({output[index + 7],
                               {output.begin() + begin + 9, output.begin() + begin + 9 + length}});
            index += length + 10;
        }
        output.clear();
        return packets;
    }
};

static std::vector<uint8_t> frame(const std::vector<uint8_t>& payload) {
    assert(payload.size() <= 255);
    std::vector<uint8_t> bytes = {'I', 'M', 'P', 'R', 'O', 'V', 1, ImprovTypes::TYPE_RPC,
                                  static_cast<uint8_t>(payload.size())};
    bytes.insert(bytes.end(), payload.begin(), payload.end());
    uint8_t checksum = 0;
    for (uint8_t byte : bytes) checksum += byte;
    bytes.push_back(checksum);
    return bytes;
}

static std::vector<uint8_t> wifiPayload(const std::string& ssid, const std::string& password) {
    std::vector<uint8_t> bytes = {ImprovTypes::WIFI_SETTINGS,
                                static_cast<uint8_t>(ssid.size() + password.size() + 2),
                                static_cast<uint8_t>(ssid.size())};
    bytes.insert(bytes.end(), ssid.begin(), ssid.end());
    bytes.push_back(static_cast<uint8_t>(password.size()));
    bytes.insert(bytes.end(), password.begin(), password.end());
    return bytes;
}

struct Harness {
    SerialStream serial;
    ImprovWiFi device;
    Harness() : device(&serial) {
        device.setDeviceInfo(ImprovTypes::CF_ESP32, "F1_CYD_Notifications", "0.10.0-dev", "Synthetic CYD");
        device.setCustomConnectWiFi(connect);
        // Error/connected callbacks intentionally left unset, including on stack instances.
    }
    void feed(const std::vector<uint8_t>& bytes) {
        serial.input.insert(serial.input.end(), bytes.begin(), bytes.end());
        while (serial.available()) device.handleSerial();
    }
    void checkNextRequest() {
        serial.takePackets();
        feed(frame({ImprovTypes::GET_DEVICE_INFO, 0}));
        auto packets = serial.takePackets();
        assert(packets.size() == 1);
        assert(packets[0].type == ImprovTypes::TYPE_RPC_RESPONSE);
        assert(packets[0].payload[0] == ImprovTypes::GET_DEVICE_INFO);
        const std::string reply(packets[0].payload.begin(), packets[0].payload.end());
        assert(reply.find("F1_CYD_Notifications") != std::string::npos);
    }
    void expectInvalid(const std::vector<uint8_t>& payload) {
        int before = connectionAttempts;
        feed(frame(payload));
        auto packets = serial.takePackets();
        assert(packets.size() == 1);
        assert(packets[0].type == ImprovTypes::TYPE_ERROR_STATE);
        assert(packets[0].payload[0] == ImprovTypes::ERROR_INVALID_RPC);
        assert(connectionAttempts == before);
        checkNextRequest();
    }
};

int main() {
    Harness h;
    h.feed(frame({ImprovTypes::GET_CURRENT_STATE, 0}));
    h.feed(frame({ImprovTypes::GET_DEVICE_INFO, 0}));
    h.feed(frame({ImprovTypes::GET_WIFI_NETWORKS, 0}));
    auto replies = h.serial.takePackets();
    assert(replies.size() == 3);  // Back-to-back installer requests all receive replies.
    assert(replies[0].type == ImprovTypes::TYPE_CURRENT_STATE);
    assert(replies[0].payload[0] == ImprovTypes::STATE_AUTHORIZED);
    assert(replies[1].payload[0] == ImprovTypes::GET_DEVICE_INFO);
    assert(replies[2].payload[0] == ImprovTypes::GET_WIFI_NETWORKS);

    // Empty/truncated RPC and inconsistent outer/inner lengths.
    for (unsigned length = 0; length <= 255; ++length) {
        std::vector<uint8_t> payload(length, 0);
        if (length) payload[0] = ImprovTypes::GET_DEVICE_INFO;
        h.feed(frame(payload));
        h.checkNextRequest();
    }
    std::vector<uint8_t> capacity(118, 0);
    capacity[0] = 0x7e;  // Valid framing at exactly 128 bytes, but unknown RPC.
    capacity[1] = 116;
    h.feed(frame(capacity));
    replies = h.serial.takePackets();
    assert(replies.size() == 1 && replies[0].payload[0] == ImprovTypes::ERROR_UNKNOWN_RPC);
    h.checkNextRequest();

    // Invalid nested lengths must never reach a credential callback.
    for (unsigned ssid = 0; ssid <= 255; ++ssid) {
        for (unsigned password = 0; password <= 255; ++password) {
            auto payload = wifiPayload("net", "pass");
            payload[2] = ssid;
            payload[6] = password;
            int before = connectionAttempts;
            h.feed(frame(payload));
            assert(connectionAttempts == before + (ssid == 3 && password == 4 ? 1 : 0));
            h.serial.takePackets();
        }
        h.checkNextRequest();
    }
    h.expectInvalid({ImprovTypes::WIFI_SETTINGS, 0});
    h.expectInvalid({ImprovTypes::WIFI_SETTINGS, 1, 32});
    h.expectInvalid({ImprovTypes::WIFI_SETTINGS, 2, 1, 'a'}); // Missing password length.
    h.expectInvalid(wifiPayload("", "pass"));
    h.expectInvalid(wifiPayload(std::string(33, 's'), "pass"));
    h.expectInvalid(wifiPayload("net", std::string(65, 'p')));
    h.expectInvalid(wifiPayload(std::string("n\0t", 3), "pass"));
    h.expectInvalid(wifiPayload("net", std::string("p\0ss", 4)));
    auto trailing = wifiPayload("net", "pass");
    trailing.push_back('x');
    ++trailing[1];
    h.expectInvalid(trailing);
    for (uint8_t cmd : {ImprovTypes::GET_CURRENT_STATE, ImprovTypes::GET_DEVICE_INFO, ImprovTypes::GET_WIFI_NETWORKS})
        h.expectInvalid({cmd, 1, 'x'});

    // Valid open-network and maximum supported credentials still work.
    for (const auto& pair : {std::make_pair(std::string("open"), std::string()),
                             std::make_pair(std::string(32, 's'), std::string(64, 'a'))}) {
        int before = connectionAttempts;
        h.feed(frame(wifiPayload(pair.first, pair.second)));
        assert(connectionAttempts == before + 1);
        assert(connectedSsid == pair.first && connectedPassword == pair.second);
        replies = h.serial.takePackets();
        assert(replies.size() == 4);
        assert(replies.back().type == ImprovTypes::TYPE_RPC_RESPONSE);
        h.checkNextRequest();
    }

    // Every truncated prefix expires, including across the 32-bit timer rollover.
    auto valid = frame(wifiPayload("net", "pass"));
    for (size_t cut = 1; cut < valid.size(); ++cut) {
        Harness partial;
        fakeMillis = UINT32_MAX - 100;
        int before = connectionAttempts;
        partial.feed({valid.begin(), valid.begin() + cut});
        fakeMillis += 999;
        partial.device.handleSerial();
        assert(partial.serial.output.empty());
        ++fakeMillis;
        partial.device.handleSerial();
        replies = partial.serial.takePackets();
        assert(replies.size() == 1 && replies[0].payload[0] == ImprovTypes::ERROR_INVALID_RPC);
        assert(connectionAttempts == before);
        partial.checkNextRequest();
    }

    auto corrupt = frame(wifiPayload("net", "pass"));
    corrupt.back() ^= 1;
    int before = connectionAttempts;
    h.feed(corrupt);
    assert(connectionAttempts == before);
    h.checkNextRequest();
    // A missing checksum can consume the next 'I'; resynchronization retains it.
    auto truncated = frame({ImprovTypes::GET_DEVICE_INFO, 0});
    truncated.pop_back();
    h.feed(truncated);
    h.feed(frame({ImprovTypes::GET_DEVICE_INFO, 0}));
    replies = h.serial.takePackets();
    assert(replies.size() == 2);
    assert(replies.back().type == ImprovTypes::TYPE_RPC_RESPONSE);
    h.feed({'n', 'o', 'i', 's', 'e', 'I'});
    h.checkNextRequest(); // Includes overlapping IIMPROV.

    // A valid checksum equal to 'I' must not leave a phantom partial header.
    for (unsigned command = 0; command <= 255; ++command) {
        auto bytes = frame({static_cast<uint8_t>(command), 0});
        if (bytes.back() != 'I') continue;
        h.feed(bytes);
        h.serial.takePackets();
        fakeMillis += 1000;
        h.device.handleSerial();
        assert(h.serial.output.empty());
    }
    h.checkNextRequest();
    std::cout << "PASS: Improv frame bounds, 65,536 nested-length combinations, credentials, "
                 "checksums, truncation, recovery, installer replies and millis rollover\n";
}
