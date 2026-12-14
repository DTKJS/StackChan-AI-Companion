#pragma once
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <nvs_flash.h>
#include <esp_random.h>
#include <atomic>
#include "ble_frame.h"

namespace blelink {
constexpr char serviceId[] = "65bb87ea-4b95-4d28-a282-b7205fd10ca0";
constexpr char rxId[] = "65bb87ea-4b95-4d28-a282-b7205fd10ca1";

// Callbacks run on NimBLE's task. The screen and state machine live on loop().
class Link final : public NimBLEServerCallbacks, public NimBLECharacteristicCallbacks {
    QueueHandle_t latest_ = nullptr;
    std::atomic<uint32_t> pin_{0}, requestedAt_{0};

    uint32_t onPassKeyDisplay() override {
        const uint32_t code = 100000 + esp_random() % 900000;
        requestedAt_ = millis();
        pin_ = code;
        return code;
    }
    void onAuthenticationComplete(NimBLEConnInfo& info) override {
        pin_ = 0;
        if (!info.isEncrypted() || !info.isAuthenticated())
            NimBLEDevice::getServer()->disconnect(info.getConnHandle());
    }
    void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int) override {
        pin_ = 0;
        xQueueReset(latest_);
    }
    void onWrite(NimBLECharacteristic* rx, NimBLEConnInfo& info) override {
        if (!info.isEncrypted() || !info.isAuthenticated() || !info.isBonded()) return;
        const auto data = rx->getValue();
        status::Frame frame;
        if (decode(data.data(), data.size(), frame)) xQueueOverwrite(latest_, &frame);
    }
public:
    std::string address;
    bool begin() {
        latest_ = xQueueCreate(1, sizeof(status::Frame));
        if (!latest_ || nvs_flash_init() != ESP_OK || !NimBLEDevice::init("StackChan Status")) return false;
        address = NimBLEDevice::getAddress().toString();
        NimBLEDevice::setSecurityAuth(true, true, true);
        NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
        auto* server = NimBLEDevice::createServer();
        if (!server) return false;
        server->setCallbacks(this, false);
        server->advertiseOnDisconnect(true);
        auto* service = server->createService(serviceId);
        if (!service) return false;
        auto* rx = service->createCharacteristic(rxId, NIMBLE_PROPERTY::WRITE |
            NIMBLE_PROPERTY::WRITE_ENC | NIMBLE_PROPERTY::WRITE_AUTHEN, 27);
        if (!rx) return false;
        rx->setCallbacks(this);
        if (!server->start()) return false;
        auto* adv = NimBLEDevice::getAdvertising();
        adv->enableScanResponse(true);
        return adv->addServiceUUID(serviceId) && adv->setName("StackChan Status") && adv->start();
    }
    uint32_t passkey(uint32_t now) const {
        const uint32_t pin = pin_.load();
        return now - requestedAt_.load() < 30000 ? pin : 0;
    }
    bool take(status::Frame& frame) { return xQueueReceive(latest_, &frame, 0) == pdTRUE; }
};
} // namespace blelink
