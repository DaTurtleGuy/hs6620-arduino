/*
 * HS6620C BLE 4.2 Peripheral implementation (ROM SoftDevice S130/S132 v2)
 */
#include "HS6620BLE.h"
#include "hs6620_ota.h"

/* 16 KB BLE ROM heap (matches stock app 0x192f0..0x1d2f0) */
static uint8_t g_ble_rom_heap[16384] __attribute__((aligned(4)));

static void ble_get_heap_cb(uint32_t *base, uint32_t *size) {
    *base = (uint32_t)g_ble_rom_heap;
    *size = sizeof(g_ble_rom_heap);
}

static void ble_noop_cb(void) {}

static co_power_status_t ble_power_status_cb(void) {
    return POWER_IDLE;
}

static void ble_sleep_handler_cb(co_power_status_t status) {
    (void)status;
}

static void hs6620_ble_evt_trampoline(void *p_ble_evt) {
    BLE.handleBleEvent(p_ble_evt);
}

HS6620BLEClass::HS6620BLEClass()
    : _connHandle(0xFFFFu), _svcHandle(0), _rxHandle(0), _txHandle(0), _nusUuidType(0),
      _onConnect(nullptr), _onDisconnect(nullptr), _onWrite(nullptr) {
    strcpy(_name, "FitPro-HS6620");
}

bool HS6620BLEClass::begin(const char *deviceName) {
    /* GUARD: the built-in OTA module (ota=enabled, default) already runs the
     * full Boot ROM BLE bring-up with its own 16 KB heap and its own event
     * handler. Running this init a second time would re-register the ROM
     * allocator mid-flight and double-allocate 32 KB of the 128 KB SRAM —
     * undefined behaviour. With OTA enabled, BLE class APIs are provided BY
     * the OTA module's own stack; compile with ota=disabled to use this
     * standalone wrapper (see examples/03_BLEUart, examples/06).
     * Declared in cores/hs6620/hs6620_ota.h (C linkage). */
    if (hs6620_ota_initialized()) {
        return true; /* already up via the OTA module — nothing to do */
    }

    if (deviceName && deviceName[0]) {
        strncpy(_name, deviceName, sizeof(_name) - 1);
        _name[sizeof(_name) - 1] = '\0';
    }

    /* Full Boot ROM BLE + RF bring-up sequence (verified from app 0x0280) */
    *(volatile uint32_t *)0x2001FDE8u = 0x3Cu;
    rom_co_allocator_init(nullptr, ble_get_heap_cb);
    rom_co_mem_init();

    rom_sf_open();
    rom_sf_detect(0, 0, 0);
    rom_cfg_init(0, 0);
    rom_pmu_calib_init();

    rom_co_power_register_sleep_hdlr(ble_sleep_handler_cb);
    rom_co_power_register_user_status(ble_power_status_cb);
    rom_co_power_sleep_enable(false);

    *(volatile uint32_t *)0x400E00ECu |= 2u;

    rom_ble_init_1(0);
    rom_ble_init_2(ble_noop_cb);
    rom_ble_init_3();
    rom_ble_init_4();
    rom_ble_init_5();
    rom_ble_init_6(0);
    rom_ble_gap_init();
    rom_ble_init_7();

    rom_rf_init_extra();
    rom_sf_delay_cfg(1000);

    /* Apply PMU RF trim settings (app 0x02fa..0x0334) */
    *(volatile uint32_t *)0x400E004Cu = (*(volatile uint32_t *)0x400E004Cu & ~0x1FFu) | 6u;
    uint32_t v = *(volatile uint32_t *)0x400E0050u;
    v |= 0xC00u;
    v = (v & ~0xE0000u) | 0x40000u;
    v = (v & ~0x700000u) | 0x100000u;
    *(volatile uint32_t *)0x400E0050u = v;

    /* Register SoftDevice event handler */
    rom_sd_ble_evt_handler_set(hs6620_ble_evt_trampoline);

    /* Configure GAP device name (open security mode 1 level 1) */
    ble_gap_conn_sec_mode_t open_perm = { 1, 1 };
    uint32_t err = rom_sd_ble_gap_device_name_set(
        &open_perm,
        (const uint8_t *)_name,
        (uint16_t)strlen(_name)
    );

    /* Configure preferred peripheral connection parameters (20..40 ms) */
    ble_gap_conn_params_t ppcp;
    ppcp.min_conn_interval = 16;   /* 20 ms */
    ppcp.max_conn_interval = 32;   /* 40 ms */
    ppcp.slave_latency     = 0;
    ppcp.conn_sup_timeout  = 400;  /* 4000 ms */
    rom_sd_ble_gap_ppcp_set(&ppcp);

    return (err == 0);
}

bool HS6620BLEClass::addUartService() {
    /* Nordic UART Service UUID: 6E400001-B5A3-F393-E0A9-E50E24DCCA9E (LE) */
    static const ble_uuid128_t nus_base = {{
        0x9E, 0xCA, 0xDC, 0x24, 0x0E, 0xE5, 0xA9, 0xE0,
        0x93, 0xF3, 0xA3, 0xB5, 0x00, 0x00, 0x40, 0x6E
    }};
    if (rom_sd_ble_uuid_vs_add(&nus_base, &_nusUuidType) != 0) {
        return false;
    }

    ble_uuid_t svc_uuid = { 0x0001u, _nusUuidType };
    if (rom_sd_ble_gatts_service_add(BLE_GATTS_SRVC_TYPE_PRIMARY, &svc_uuid, &_svcHandle) != 0) {
        return false;
    }

    /* RX Characteristic (0x0002): Write + Write Without Response */
    ble_gatts_attr_md_t rx_attr_md;
    memset(&rx_attr_md, 0, sizeof(rx_attr_md));
    rx_attr_md.read_perm  = { 1, 1 };
    rx_attr_md.write_perm = { 1, 1 };
    rx_attr_md.vloc       = 1; /* BLE_GATTS_VLOC_STACK */
    rx_attr_md.vlen       = 1;

    ble_gatts_char_md_t rx_char_md;
    memset(&rx_char_md, 0, sizeof(rx_char_md));
    rx_char_md.char_props = 0x0Cu; /* write_wo_resp (0x04) | write (0x08) */

    ble_uuid_t rx_uuid = { 0x0002u, _nusUuidType };
    ble_gatts_attr_t rx_attr;
    memset(&rx_attr, 0, sizeof(rx_attr));
    rx_attr.p_uuid    = &rx_uuid;
    rx_attr.p_attr_md = &rx_attr_md;
    rx_attr.max_len   = 20;

    ble_gatts_char_handles_t rx_handles;
    memset(&rx_handles, 0, sizeof(rx_handles));
    if (rom_sd_ble_gatts_char_add(_svcHandle, &rx_char_md, &rx_attr, &rx_handles) != 0) {
        return false;
    }
    _rxHandle = rx_handles.value_handle;

    /* TX Characteristic (0x0003): Notify */
    ble_gatts_attr_md_t cccd_md;
    memset(&cccd_md, 0, sizeof(cccd_md));
    cccd_md.read_perm  = { 1, 1 };
    cccd_md.write_perm = { 1, 1 };
    cccd_md.vloc       = 1;

    ble_gatts_attr_md_t tx_attr_md;
    memset(&tx_attr_md, 0, sizeof(tx_attr_md));
    tx_attr_md.read_perm  = { 1, 1 };
    tx_attr_md.write_perm = { 0, 0 };
    tx_attr_md.vloc       = 1;
    tx_attr_md.vlen       = 1;

    ble_gatts_char_md_t tx_char_md;
    memset(&tx_char_md, 0, sizeof(tx_char_md));
    tx_char_md.char_props = 0x10u; /* notify */
    tx_char_md.p_cccd_md  = &cccd_md;

    ble_uuid_t tx_uuid = { 0x0003u, _nusUuidType };
    ble_gatts_attr_t tx_attr;
    memset(&tx_attr, 0, sizeof(tx_attr));
    tx_attr.p_uuid    = &tx_uuid;
    tx_attr.p_attr_md = &tx_attr_md;
    tx_attr.max_len   = 20;

    ble_gatts_char_handles_t tx_handles;
    memset(&tx_handles, 0, sizeof(tx_handles));
    if (rom_sd_ble_gatts_char_add(_svcHandle, &tx_char_md, &tx_attr, &tx_handles) != 0) {
        return false;
    }
    _txHandle = tx_handles.value_handle;

    return true;
}

bool HS6620BLEClass::startAdvertising(uint16_t intervalMs) {
    uint8_t adv[31];
    uint8_t idx = 0;

    /* AD Type 0x01: Flags */
    adv[idx++] = 2;
    adv[idx++] = 0x01;
    adv[idx++] = 0x06;

    /* AD Type 0x09: Complete Local Name */
    size_t nlen = strlen(_name);
    if (nlen > 26) nlen = 26;
    adv[idx++] = (uint8_t)(nlen + 1);
    adv[idx++] = 0x09;
    memcpy(&adv[idx], _name, nlen);
    idx += (uint8_t)nlen;

    if (rom_sd_ble_gap_adv_data_set(adv, idx, nullptr, 0) != 0) {
        return false;
    }

    ble_gap_adv_params_t params;
    memset(&params, 0, sizeof(params));
    params.type     = 0x00; /* ADV_IND */
    params.fp       = 0x00; /* Any */
    params.interval = (uint16_t)((intervalMs * 8u) / 5u);
    params.timeout  = 0;

    return (rom_sd_ble_gap_adv_start(&params) == 0);
}

bool HS6620BLEClass::stopAdvertising() {
    return (rom_sd_ble_gap_adv_stop() == 0);
}

bool HS6620BLEClass::notify(uint16_t valueHandle, const uint8_t *data, uint16_t len) {
    if (!isConnected() || !data || len == 0) return false;

    uint16_t txLen = len;
    ble_gatts_hvx_params_t hvx;
    hvx.handle = valueHandle;
    hvx.type   = BLE_GATT_HVX_NOTIFICATION;
    hvx.offset = 0;
    hvx.p_len  = &txLen;
    hvx.p_data = (uint8_t *)data;

    return (rom_sd_ble_gatts_hvx(_connHandle, &hvx) == 0);
}

void HS6620BLEClass::disconnect() {
    if (isConnected()) {
        rom_sd_ble_gap_disconnect(_connHandle, 0x13u);
    }
}

void HS6620BLEClass::handleBleEvent(void *p_ble_evt) {
    if (!p_ble_evt) return;
    const uint8_t *raw = (const uint8_t *)p_ble_evt;
    uint16_t evt_id = (uint16_t)(raw[0] | (raw[1] << 8));
    uint16_t conn_h = (uint16_t)(raw[4] | (raw[5] << 8));

    switch (evt_id) {
        case BLE_GAP_EVT_CONNECTED:
            _connHandle = conn_h;
            if (_onConnect) _onConnect(conn_h);
            break;

        case BLE_GAP_EVT_DISCONNECTED:
            _connHandle = 0xFFFFu;
            if (_onDisconnect) _onDisconnect(conn_h);
            break;

        case BLE_GATTS_EVT_WRITE: {
            /* Verified offsets: handle @ +6, len @ +30, data[] @ +32 */
            uint16_t handle = (uint16_t)(raw[6]  | (raw[7]  << 8));
            uint16_t len    = (uint16_t)(raw[30] | (raw[31] << 8));
            if (_onWrite && len > 0 && (_rxHandle == 0 || handle == _rxHandle)) {
                _onWrite(&raw[32], len);
            }
            break;
        }

        default:
            break;
    }
}

HS6620BLEClass BLE;
