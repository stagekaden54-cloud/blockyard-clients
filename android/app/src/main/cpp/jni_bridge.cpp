#include "blockyard/input.hpp"
#include "blockyard/map.hpp"
#include "blockyard/network/transport.hpp"
#include "blockyard/session.hpp"

#include <jni.h>

#include <cstddef>
#include <string>
#include <vector>

#ifndef BLOCKYARD_VERSION
#define BLOCKYARD_VERSION "unknown"
#endif

namespace {

class OfflineTransport final : public blockyard::network::Transport {
public:
    [[nodiscard]] bool sendJoin(const std::string&) override { return false; }

    [[nodiscard]] bool sendState(
        double, double, double, double, double, bool
    ) override {
        return false;
    }

    [[nodiscard]] bool sendChat(const std::string&) override { return false; }

    [[nodiscard]] std::vector<blockyard::network::NetworkEvent> pollEvents(
        std::size_t
    ) override {
        return {};
    }

    [[nodiscard]] blockyard::network::ConnectionState state() const noexcept override {
        return blockyard::network::ConnectionState::Disconnected;
    }
};

[[nodiscard]] std::string runtimeDiagnostics() {
    OfflineTransport transport;
    blockyard::GameSession session(blockyard::makeStarterMap(), transport, "Android");
    session.update(1.0 / 60.0, blockyard::InputState{});

    return std::string("Native runtime loaded successfully\n") +
        "C++ runtime version: " BLOCKYARD_VERSION "\n" +
        "Starter map parts: " + std::to_string(session.map().parts.size()) + "\n" +
        "Session status: " + session.networkStatus();
}

} // namespace

extern "C" JNIEXPORT jstring JNICALL
Java_com_blockyard_android_MainActivity_nativeRuntimeInfo(JNIEnv* environment, jobject) {
    const std::string diagnostics = runtimeDiagnostics();
    return environment->NewStringUTF(diagnostics.c_str());
}
