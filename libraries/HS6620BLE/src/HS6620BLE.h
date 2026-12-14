/*
 * HS6620C BLE 4.2 Peripheral Wrapper (Boot ROM SoftDevice S130/S132 v2 API)
 */
#ifndef HS6620_BLE_H
#define HS6620_BLE_H

#include <Arduino.h>

typedef void (*ble_connect_cb_t)(uint16_t conn_handle);
typedef void (*ble_disconnect_cb_t)(uint16_t conn_handle);
typedef void (*ble_rx_cb_t)(const uint8_t *data, uint16_t len);

class HS6620BLEClass {
public:
    HS6620BLEClass();

    /* Initialize full ROM BLE stack, RF calibration, GAP/GATTS state, and local name */
    bool begin(const char *deviceName = "FitPro-HS6620");

    /* Register Nordic UART Service (NUS 6E400001-B5A3-F393-E0A9-E50E24DCCA9E) */
    bool addUartService();

    /* Start / stop connectable undirected advertising (ADV_IND) */
    bool startAdvertising(uint16_t intervalMs = 160);
    bool stopAdvertising();

    /* Connection state & event pump */
    bool isConnected() const { return _connHandle != 0xFFFFu; }
    uint16_t connHandle() const { return _connHandle; }
    void poll() { rom_co_sche_once(); }

    /* Send notification on a characteristic value handle or NUS TX */
    bool notify(uint16_t valueHandle, const uint8_t *data, uint16_t len);
    bool notify(uint16_t valueHandle, const char *text) {
        return notify(valueHandle, (const uint8_t *)text, (uint16_t)strlen(text));
    }
    bool sendText(const char *text) {
        return (_txHandle != 0) ? notify(_txHandle, text) : false;
    }

    uint16_t rxHandle() const { return _rxHandle; }
    uint16_t txHandle() const { return _txHandle; }

    /* Disconnect active peer */
    void disconnect();

    /* Event callbacks */
    void onConnect(ble_connect_cb_t cb)       { _onConnect = cb; }
    void onDisconnect(ble_disconnect_cb_t cb) { _onDisconnect = cb; }
    void onWrite(ble_rx_cb_t cb)              { _onWrite = cb; }

    /* Internal SoftDevice event dispatcher */
    void handleBleEvent(void *p_ble_evt);

private:
    uint16_t _connHandle;
    uint16_t _svcHandle;
    uint16_t _rxHandle;
    uint16_t _txHandle;
    uint8_t  _nusUuidType;
    char _name[24];
    ble_connect_cb_t    _onConnect;
    ble_disconnect_cb_t _onDisconnect;
    ble_rx_cb_t         _onWrite;
};

extern HS6620BLEClass BLE;

#endif /* HS6620_BLE_H */
