#include "blockyard/input.hpp"
#include "blockyard/map.hpp"
#include "blockyard/network/protocol.hpp"
#include "blockyard/network/transport.hpp"
#include "blockyard/play_snapshot.hpp"
#include "blockyard/session.hpp"

#include <jni.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

using blockyard::network::ConnectionState;
using blockyard::network::NetworkEvent;
using blockyard::network::NetworkEventType;

class AndroidTransport final : public blockyard::network::Transport {
public:
    AndroidTransport(JNIEnv* environment, jobject adapter) {
        environment->GetJavaVM(&vm_);
        adapter_ = environment->NewGlobalRef(adapter);
        const jclass type = environment->GetObjectClass(adapter);
        sendText_ = environment->GetMethodID(type, "sendText", "([B)Z");
        drainEvents_ = environment->GetMethodID(type, "drainEvents", "(I)[[B");
        connectionState_ = environment->GetMethodID(type, "connectionState", "()I");
        connect_ = environment->GetMethodID(type, "connect", "(Ljava/lang/String;)Z");
        disconnect_ = environment->GetMethodID(type, "disconnect", "()V");
        environment->DeleteLocalRef(type);
        if (adapter_ == nullptr || sendText_ == nullptr || drainEvents_ == nullptr ||
            connectionState_ == nullptr || connect_ == nullptr || disconnect_ == nullptr) {
            throw std::runtime_error("Android WebSocket adapter JNI methods are unavailable.");
        }
    }

    ~AndroidTransport() override {
        disconnect();
        if (adapter_ != nullptr) {
            if (JNIEnv* environment = getEnvironment()) {
                environment->DeleteGlobalRef(adapter_);
            }
        }
    }

    AndroidTransport(const AndroidTransport&) = delete;
    AndroidTransport& operator=(const AndroidTransport&) = delete;

    bool connect(const std::string& endpoint) {
        JNIEnv* environment = getEnvironment();
        if (environment == nullptr || connect_ == nullptr) return false;
        jstring value = environment->NewStringUTF(endpoint.c_str());
        const jboolean result = environment->CallBooleanMethod(adapter_, connect_, value);
        environment->DeleteLocalRef(value);
        if (environment->ExceptionCheck()) {
            environment->ExceptionClear();
            return false;
        }
        return result == JNI_TRUE;
    }

    void disconnect() {
        JNIEnv* environment = getEnvironment();
        if (environment != nullptr && adapter_ != nullptr && disconnect_ != nullptr) {
            environment->CallVoidMethod(adapter_, disconnect_);
            if (environment->ExceptionCheck()) environment->ExceptionClear();
        }
    }

    [[nodiscard]] bool sendJoin(const std::string& name) override {
        try {
            return sendText(blockyard::network::makeJoinMessage(name));
        } catch (const blockyard::network::ProtocolError&) {
            return false;
        }
    }

    [[nodiscard]] bool sendState(
        double x, double y, double z, double rotationY, double animation, bool flying
    ) override {
        try {
            return sendText(blockyard::network::makeStateMessage(
                x, y, z, rotationY, animation, flying
            ));
        } catch (const blockyard::network::ProtocolError&) {
            return false;
        }
    }

    [[nodiscard]] bool sendChat(const std::string& text) override {
        try {
            return sendText(blockyard::network::makeChatMessage(text));
        } catch (const blockyard::network::ProtocolError&) {
            return false;
        }
    }

    [[nodiscard]] std::vector<NetworkEvent> pollEvents(std::size_t maximum = 64) override {
        std::vector<NetworkEvent> result;
        JNIEnv* environment = getEnvironment();
        if (environment == nullptr || drainEvents_ == nullptr) return result;

        auto records = static_cast<jobjectArray>(
            environment->CallObjectMethod(adapter_, drainEvents_, static_cast<jint>(maximum))
        );
        if (environment->ExceptionCheck()) {
            environment->ExceptionClear();
            return result;
        }
        if (records == nullptr) return result;

        const jsize count = environment->GetArrayLength(records);
        result.reserve(static_cast<std::size_t>(count));
        for (jsize index = 0; index < count; ++index) {
            auto bytes = static_cast<jbyteArray>(environment->GetObjectArrayElement(records, index));
            if (bytes == nullptr) continue;
            const jsize length = environment->GetArrayLength(bytes);
            if (length > static_cast<jsize>(blockyard::network::kMaximumServerMessageBytes)) {
                result.push_back({NetworkEventType::Error, std::nullopt, "Server event exceeds the 2 MiB limit."});
                environment->DeleteLocalRef(bytes);
                continue;
            }
            std::string raw(static_cast<std::size_t>(length), '\0');
            if (length > 0) {
                environment->GetByteArrayRegion(
                    bytes, 0, length, reinterpret_cast<jbyte*>(raw.data())
                );
            }
            environment->DeleteLocalRef(bytes);
            if (environment->ExceptionCheck()) {
                environment->ExceptionClear();
                continue;
            }
            try {
                const auto record = nlohmann::json::parse(raw);
                if (record.is_object() && record.contains("event") &&
                    record.at("event").is_string()) {
                    const std::string event = record.at("event").get<std::string>();
                    const std::string detail = record.value("detail", std::string{});
                    if (event == "connected") {
                        result.push_back({NetworkEventType::Connected, std::nullopt, detail});
                    } else if (event == "reconnecting") {
                        NetworkEvent item{NetworkEventType::Reconnecting, std::nullopt, detail};
                        item.retryCount = record.value("retryCount", 0U);
                        item.retryWaitMilliseconds = record.value("retryWaitMilliseconds", 0U);
                        result.push_back(std::move(item));
                    } else if (event == "disconnected") {
                        result.push_back({NetworkEventType::Disconnected, std::nullopt, detail});
                    } else {
                        result.push_back({NetworkEventType::Error, std::nullopt, detail});
                    }
                } else {
                    result.push_back({
                        NetworkEventType::Message,
                        blockyard::network::parseServerMessage(raw),
                        {}
                    });
                }
            } catch (const std::exception& error) {
                result.push_back({NetworkEventType::Error, std::nullopt, error.what()});
            }
        }
        environment->DeleteLocalRef(records);
        return result;
    }

    [[nodiscard]] ConnectionState state() const noexcept override {
        JNIEnv* environment = getEnvironment();
        if (environment == nullptr || connectionState_ == nullptr) {
            return ConnectionState::Disconnected;
        }
        const jint value = environment->CallIntMethod(adapter_, connectionState_);
        if (environment->ExceptionCheck()) {
            environment->ExceptionClear();
            return ConnectionState::Disconnected;
        }
        switch (value) {
        case 1: return ConnectionState::Connecting;
        case 2: return ConnectionState::Connected;
        case 3: return ConnectionState::Reconnecting;
        case 4: return ConnectionState::Closing;
        default: return ConnectionState::Disconnected;
        }
    }

private:
    [[nodiscard]] JNIEnv* getEnvironment() const noexcept {
        if (vm_ == nullptr) return nullptr;
        JNIEnv* environment = nullptr;
        const jint status = vm_->GetEnv(reinterpret_cast<void**>(&environment), JNI_VERSION_1_6);
        if (status == JNI_OK) return environment;
        if (status == JNI_EDETACHED &&
            vm_->AttachCurrentThread(&environment, nullptr) == JNI_OK) {
            return environment;
        }
        return nullptr;
    }

    [[nodiscard]] bool sendText(const std::string& text) {
        JNIEnv* environment = getEnvironment();
        if (environment == nullptr || sendText_ == nullptr ||
            text.size() > blockyard::network::kMaximumServerMessageBytes) {
            return false;
        }
        auto bytes = environment->NewByteArray(static_cast<jsize>(text.size()));
        if (bytes == nullptr) return false;
        environment->SetByteArrayRegion(
            bytes, 0, static_cast<jsize>(text.size()),
            reinterpret_cast<const jbyte*>(text.data())
        );
        const jboolean sent = environment->CallBooleanMethod(adapter_, sendText_, bytes);
        environment->DeleteLocalRef(bytes);
        if (environment->ExceptionCheck()) {
            environment->ExceptionClear();
            return false;
        }
        return sent == JNI_TRUE;
    }

    JavaVM* vm_{nullptr};
    jobject adapter_{nullptr};
    jmethodID sendText_{nullptr};
    jmethodID drainEvents_{nullptr};
    jmethodID connectionState_{nullptr};
    jmethodID connect_{nullptr};
    jmethodID disconnect_{nullptr};
};

struct NativeSession final {
    NativeSession(JNIEnv* environment, jobject adapter, std::string playerName)
        : transport(environment, adapter),
          session(blockyard::makeStarterMap(), transport, std::move(playerName)) {}

    AndroidTransport transport;
    blockyard::GameSession session;
};

[[nodiscard]] NativeSession* fromHandle(jlong handle) {
    return reinterpret_cast<NativeSession*>(static_cast<std::uintptr_t>(handle));
}

[[nodiscard]] std::array<float, 3> colorFromHex(const std::string& value) {
    if (value.size() != 7 || value.front() != '#') return {0.35F, 0.56F, 0.31F};
    const auto channel = [&](std::size_t offset) {
        try {
            return static_cast<float>(std::stoul(value.substr(offset, 2), nullptr, 16)) / 255.0F;
        } catch (...) {
            return 0.35F;
        }
    };
    return {channel(1), channel(3), channel(5)};
}

[[nodiscard]] jbyteArray toByteArray(JNIEnv* environment, const std::string& value) {
    auto result = environment->NewByteArray(static_cast<jsize>(value.size()));
    if (result != nullptr && !value.empty()) {
        environment->SetByteArrayRegion(
            result, 0, static_cast<jsize>(value.size()),
            reinterpret_cast<const jbyte*>(value.data())
        );
    }
    return result;
}

} // namespace

extern "C" JNIEXPORT jlong JNICALL
Java_com_blockyard_android_MainActivity_nativeCreate(
    JNIEnv* environment, jobject, jobject adapter, jstring playerName
) {
    const char* name = environment->GetStringUTFChars(playerName, nullptr);
    const std::string value = name == nullptr ? "Android" : name;
    if (name != nullptr) environment->ReleaseStringUTFChars(playerName, name);
    try {
        return static_cast<jlong>(reinterpret_cast<std::uintptr_t>(
            new NativeSession(environment, adapter, value)
        ));
    } catch (...) {
        return 0;
    }
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_blockyard_android_MainActivity_nativeConnect(
    JNIEnv* environment, jobject, jlong handle, jstring endpoint
) {
    auto* native = fromHandle(handle);
    if (native == nullptr) return JNI_FALSE;
    const char* value = environment->GetStringUTFChars(endpoint, nullptr);
    if (value == nullptr) return JNI_FALSE;
    const bool connected = native->transport.connect(value);
    environment->ReleaseStringUTFChars(endpoint, value);
    return connected ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_com_blockyard_android_MainActivity_nativeTick(
    JNIEnv*, jobject, jlong handle, jdouble deltaSeconds,
    jdouble directionX, jdouble directionZ, jboolean jumpPressed,
    jboolean gameplayEnabled
) {
    if (auto* native = fromHandle(handle)) {
        const blockyard::InputState input{
            .directionX = directionX,
            .directionZ = directionZ,
            .jumpPressed = jumpPressed == JNI_TRUE,
            .gameplayEnabled = gameplayEnabled == JNI_TRUE
        };
        native->session.update(deltaSeconds, input);
    }
}

extern "C" JNIEXPORT jbyteArray JNICALL
Java_com_blockyard_android_MainActivity_nativeStatus(
    JNIEnv* environment, jobject, jlong handle
) {
    auto* native = fromHandle(handle);
    if (native == nullptr) return toByteArray(environment, "Native session unavailable.");
    const auto remotes = native->session.remotePlayers();
    const std::string status = native->session.networkStatus() +
        "\nRoom: " + (native->session.joinedRoom() ? "joined" : "not joined") +
        "\nRemote players: " + std::to_string(remotes.size());
    return toByteArray(environment, status);
}

extern "C" JNIEXPORT jfloatArray JNICALL
Java_com_blockyard_android_MainActivity_nativeScene(
    JNIEnv* environment, jobject, jlong handle
) {
    auto* native = fromHandle(handle);
    if (native == nullptr) return environment->NewFloatArray(0);

    constexpr std::size_t maximumRenderedParts = 2048;
    constexpr std::size_t headerSize = 5;
    constexpr std::size_t valuesPerPart = 11;
    constexpr std::size_t playerTrailerSize = 5;
    const auto& map = native->session.map();
    const auto& player = native->session.player();
    const auto remotes = native->session.remotePlayers();
    const std::size_t count = std::min(map.parts.size(), maximumRenderedParts);
    const std::size_t remoteCount = std::min<std::size_t>(remotes.size(), 64);
    constexpr std::size_t valuesPerRemote = 9;
    const std::size_t playerOffset = headerSize + count * valuesPerPart;
    const std::size_t remoteOffset = playerOffset + playerTrailerSize;
    std::vector<jfloat> snapshot(remoteOffset + remoteCount * valuesPerRemote, 0.0F);

    snapshot[0] = map.baseplate ? 1.0F : 0.0F;
    const auto ground = colorFromHex(map.baseColor);
    snapshot[1] = ground[0];
    snapshot[2] = ground[1];
    snapshot[3] = ground[2];
    snapshot[4] = static_cast<jfloat>(count);

    for (std::size_t index = 0; index < count; ++index) {
        const auto& part = map.parts[index];
        const std::size_t offset = headerSize + index * valuesPerPart;
        const auto color = colorFromHex(part.color);
        snapshot[offset] = part.x;
        snapshot[offset + 1] = part.y;
        snapshot[offset + 2] = part.z;
        snapshot[offset + 3] = part.width;
        snapshot[offset + 4] = part.height;
        snapshot[offset + 5] = part.depth;
        snapshot[offset + 6] = part.rotationDegrees;
        snapshot[offset + 7] = color[0];
        snapshot[offset + 8] = color[1];
        snapshot[offset + 9] = color[2];
        snapshot[offset + 10] = part.shape == "wedge" ? 1.0F :
                                 part.shape == "cyl" ? 2.0F : 0.0F;
    }

    // Append the authoritative shared-runtime local player state after map parts.
    snapshot[playerOffset] = static_cast<jfloat>(player.x);
    snapshot[playerOffset + 1] = static_cast<jfloat>(player.y);
    snapshot[playerOffset + 2] = static_cast<jfloat>(player.z);
    snapshot[playerOffset + 3] = static_cast<jfloat>(player.yaw);
    snapshot[playerOffset + 4] = static_cast<jfloat>(remoteCount);

    for (std::size_t index = 0; index < remoteCount; ++index) {
        const auto& remote = remotes[index];
        const std::size_t offset = remoteOffset + index * valuesPerRemote;
        const auto remoteColor = colorFromHex(remote.color);
        snapshot[offset] = static_cast<jfloat>(remote.id);
        snapshot[offset + 1] = static_cast<jfloat>(remote.x);
        snapshot[offset + 2] = static_cast<jfloat>(remote.y);
        snapshot[offset + 3] = static_cast<jfloat>(remote.z);
        snapshot[offset + 4] = static_cast<jfloat>(remote.rotationY);
        snapshot[offset + 5] = remote.moving ? 1.0F : 0.0F;
        snapshot[offset + 6] = remoteColor[0];
        snapshot[offset + 7] = remoteColor[1];
        snapshot[offset + 8] = remoteColor[2];
    }

    jfloatArray result = environment->NewFloatArray(static_cast<jsize>(snapshot.size()));
    if (result != nullptr && !snapshot.empty()) {
        environment->SetFloatArrayRegion(
            result, 0, static_cast<jsize>(snapshot.size()), snapshot.data()
        );
    }
    return result;
}

extern "C" JNIEXPORT jbyteArray JNICALL
Java_com_blockyard_android_MainActivity_nativeHud(
    JNIEnv* environment, jobject, jlong handle
) {
    auto* native = fromHandle(handle);
    if (native == nullptr) {
        return toByteArray(environment, blockyard::encodePlayHud(
            blockyard::game::Player{}, false, "Offline"
        ));
    }
    return toByteArray(environment, blockyard::encodePlayHud(
        native->session.player(),
        native->session.joinedRoom(),
        native->session.networkStatus()
    ));
}

extern "C" JNIEXPORT jbyteArray JNICALL
Java_com_blockyard_android_MainActivity_nativeChat(
    JNIEnv* environment, jobject, jlong handle
) {
    auto* native = fromHandle(handle);
    if (native == nullptr) return toByteArray(environment, "");
    return toByteArray(environment, blockyard::encodeChatLog(native->session.chatMessages()));
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_blockyard_android_MainActivity_nativeSendChat(
    JNIEnv* environment, jobject, jlong handle, jstring text
) {
    auto* native = fromHandle(handle);
    if (native == nullptr || text == nullptr) return JNI_FALSE;
    const char* value = environment->GetStringUTFChars(text, nullptr);
    if (value == nullptr) return JNI_FALSE;
    const bool sent = native->session.sendChat(value);
    environment->ReleaseStringUTFChars(text, value);
    return sent ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_com_blockyard_android_MainActivity_nativeDisconnect(
    JNIEnv*, jobject, jlong handle
) {
    if (auto* native = fromHandle(handle)) native->transport.disconnect();
}

extern "C" JNIEXPORT void JNICALL
Java_com_blockyard_android_MainActivity_nativeDestroy(
    JNIEnv*, jobject, jlong handle
) {
    delete fromHandle(handle);
}
