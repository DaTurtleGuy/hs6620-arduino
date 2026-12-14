/*
 * HS6620C (ROM Rev A4, 0x66200400) — Verified Boot ROM API & Register Header
 * Extracted directly from hs6620c_rom_256k.bin and LH716(G) app_003000.bin.
 *
 * NOTE: Every ROM function pointer has bit 0 set (Thumb mode).
 */
#ifndef HS6620_ROM_H
#define HS6620_ROM_H

#include <stdint.h>
#include <stdbool.h>

/* =========================================================================
 * 1. Hardware Register Bases
 * ========================================================================= */
#define HS_SYS_BASE     0x40000000u
#define HS_CHIP_ID      (*(volatile uint32_t *)0x40000004u) /* 0x00A16620 */
#define HS_BOOT_PIN_REG (*(volatile uint32_t *)0x4000001Cu) /* bit 4 = GPIO4/BOOT */
#define HS_CHG_STAT_REG (*(volatile uint32_t *)0x40000040u) /* bit 2=plugged, bit 0=done */
#define HS_PINMUX       ((volatile uint32_t  *)0x40000080u) /* 1 byte/pin; pin==9||pin>=15 => func^3 */
#define HS_PSO_BASE     0x40001000u
#define HS_UART0_BASE   0x40030000u
#define HS_UART1_BASE   0x40040000u
#define HS_SPI0_BASE    0x40050000u
#define HS_ADC_BASE     0x400A0000u
#define HS_TIM1_BASE    0x400C0100u
#define HS_TIM2_BASE    0x400C0200u
#define HS_PMU_BASE     0x400E0000u
#define HS_PMU_SW_STAT  (*(volatile uint32_t *)0x400E003Cu)
#define HS_PMU_RST_STAT (*(volatile uint32_t *)0x400E00ECu)
#define HS_PMU_BOOTFLAG (*(volatile uint32_t *)0x400E00F0u) /* ==2 on deep-sleep wakeup */
#define HS_PMU_BOOTADDR (*(volatile uint32_t *)0x400E00F4u) /* resume PC (0x08001edf) */
#define HS_PMU_OTA_FLAG (*(volatile uint32_t *)0x400E00F8u)
#define HS_WDT_BASE     0x400F0000u
#define HS_GPIO0_BASE   0x41200000u /* GPIO 0..15  */
#define HS_GPIO1_BASE   0x41240000u /* GPIO 16..31 */
#define HS_SF_BASE      0x50800000u /* Internal SPI Flash DMA controller */

#define HS_ROM_VER_ADDR 0x08000034u /* 0x66200400 (must match app vec[13]) */

/* =========================================================================
 * 2. Deep Sleep, PMU & Coroutine Power Manager (ROM 0x08001E9C..0x08010BA0)
 * ========================================================================= */
typedef enum {
    POWER_ACTIVE     = 0,
    POWER_IDLE       = 1,
    POWER_SLEEP      = 2, /* Deep sleep w/ SRAM retention (~5 uA) */
    POWER_DEEP_SLEEP = 3, /* Ultra-deep / hibernate */
} co_power_status_t;

typedef enum {
    POWER_SLEEP_ENTRY            = 0,
    POWER_SLEEP_LEAVE_TOP_HALF   = 1, /* Restore peripherals (e.g. SPI0) here */
    POWER_SLEEP_LEAVE_BOTTOM_HALF = 2,
} co_power_sleep_state_t;

typedef enum {
    PMU_PIN_WAKEUP_LOW_LEVEL  = 0, /* e.g. GPIO14 Touch Button */
    PMU_PIN_WAKEUP_HIGH_LEVEL = 1, /* e.g. GPIO10 Charger VBUS */
    PMU_PIN_WAKEUP_DISABLE    = 2,
} pmu_pin_wakeup_type_t;

typedef enum {
    PMU_PIN_MODE_PD    = 0,
    PMU_PIN_MODE_FLOAT = 1,
    PMU_PIN_MODE_PU    = 2,
    PMU_PIN_MODE_PU2   = 3,
    PMU_PIN_MODE_OD    = 4,
} pmu_pin_mode_t;

typedef co_power_status_t (*co_power_status_cb_t)(void);
typedef void (*co_power_sleep_event_cb_t)(co_power_sleep_state_t state, co_power_status_t status);
typedef void (*co_power_sleep_handler_t)(co_power_status_t status);
typedef void (*pmu_wakeup_cb_t)(uint32_t pin_mask);

/* MUST be called as the VERY FIRST instruction of Reset_Handler if using deep sleep! */
#define rom_co_cpu_resume_check           ((void (*)(void))0x08001E9Du)
#define rom_co_cpu_suspend                ((void (*)(void))0x08001EC3u)
#define rom_co_delay_ms                   ((void (*)(uint32_t ms))0x08001FA9u)
#define rom_co_delay_us                   ((void (*)(uint32_t us))0x08001FAFu)
#define rom_co_delay_10us                 ((void (*)(uint32_t n))0x08001FB3u)

#define rom_co_power_sleep_enable         ((void (*)(bool en))0x08002023u)
#define rom_co_power_sleep_is_enabled     ((bool (*)(void))0x08002029u)
#define rom_co_power_ultra_sleep_enable   ((void (*)(bool en))0x0800202Fu)
#define rom_co_power_hib_enable           ((void (*)(bool en))0x0800203Bu)
#define rom_co_power_register_user_status ((void (*)(co_power_status_cb_t cb))0x08002047u)
#define rom_co_power_register_sys_status  ((void (*)(co_power_status_cb_t cb))0x0800204Du)
#define rom_co_power_register_sleep_event ((void (*)(co_power_sleep_event_cb_t cb))0x08002053u)
#define rom_co_power_register_sleep_hdlr  ((void (*)(co_power_sleep_handler_t cb))0x08002059u)
#define rom_co_power_manage               ((void (*)(void))0x08002071u)

#define rom_pmu_pin_mode_set              ((void (*)(uint32_t mask, uint32_t mode))0x0801044Bu)
#define rom_pmu_wakeup_pin_set            ((void (*)(uint32_t mask, pmu_pin_wakeup_type_t type))0x08010553u)
#define rom_pmu_wakeup_pin_get            ((uint32_t (*)(void))0x0801060Bu)
#define rom_pmu_wakeup_pin_register_cb    ((void (*)(pmu_wakeup_cb_t sleep_cb, pmu_wakeup_cb_t deep_cb))0x08010611u)
#define rom_pmu_lowpower_prevent          ((void (*)(uint32_t bit))0x08010619u)
#define rom_pmu_lowpower_allow            ((void (*)(uint32_t bit))0x08010631u)
#define rom_pmu_lowpower_prevent_status   ((uint32_t (*)(void))0x08010649u)
#define rom_pmu_lowpower_state            ((co_power_status_t (*)(void))0x0801064Fu)
#define rom_pmu_lowpower_enter            ((void (*)(co_power_status_t st))0x080106A7u)
#define rom_pmu_lowpower_leave            ((void (*)(co_power_status_t st))0x0801077Fu)
#define rom_pmu_force_reboot              ((void (*)(void))0x08010A43u)
#define rom_pmu_force_into_ota_isp_mode   ((void (*)(void))0x08010AA7u)
#define rom_pmu_calib_init                ((void (*)(void))0x08010B25u)
#define rom_pmu_charger_status            ((uint32_t (*)(void))0x08010B7Bu) /* 0=none,1=chg,2=full */
#define rom_pmu_reboot_reason             ((uint32_t (*)(void))0x08010B9Bu)

/* =========================================================================
 * 3. Peripherals (GPIO, UART, SPI, SFLASH, WDT, I2C_SIM)
 * ========================================================================= */
#define rom_gpio_open                     ((void (*)(void))0x0800F70Du)
#define rom_gpio_set_interrupt            ((void (*)(uint32_t mask, uint32_t trig))0x0800F765u)
#define rom_gpio_register_callback        ((void (*)(void (*cb)(uint32_t mask)))0x0800F857u)
#define rom_gpio_set_direction            ((void (*)(uint32_t mask, uint32_t dir))0x0800F85Du)
#define rom_gpio_read                     ((uint32_t (*)(uint32_t mask))0x0800F88Du)
#define rom_gpio_write                    ((void (*)(uint32_t mask, uint32_t val))0x0800F8ADu)

#define rom_uart_open                     ((void (*)(void *u, uint32_t baud, uint32_t fc, void *cb))0x080110C1u)
#define rom_uart_send_block               ((void (*)(void *u, const uint8_t *buf, uint32_t len))0x0801120Du)

#define rom_cfg_init                      ((int  (*)(uint32_t base, uint32_t opt))0x08011395u)
#define rom_sf_open                       ((void (*)(void))0x08014953u)
#define rom_sf_detect                     ((void (*)(uint32_t a, uint32_t b, uint32_t c))0x08038853u)
#define rom_sf_enable                     ((void (*)(void))0x08014A25u)
#define rom_sf_read                       ((void (*)(uint32_t addr, void *buf, uint32_t len))0x08014571u)
#define rom_sf_write                      ((void (*)(uint32_t addr, const void *buf, uint32_t len))0x0801460Du)
#define rom_sf_erase                      ((void (*)(uint32_t addr, uint32_t len, uint32_t block_64k))0x080146A9u)
#define rom_sf_delay_cfg                  ((void (*)(uint32_t ms))0x08014A77u)

#define rom_spi_open                      ((void (*)(void *spi, uint32_t mode, uint32_t tmode, uint32_t freq))0x0801725Bu)
#define rom_spi_cs_low                    ((void (*)(void *spi))0x08017407u)
#define rom_spi_cs_high                   ((void (*)(void *spi))0x08017411u)
#define rom_spi_master_exchange           ((void (*)(void *spi, const uint8_t *tx, uint8_t *rx, uint32_t len))0x0801741Bu)
#define rom_wdt_keepalive                 ((void (*)(void))0x08017537u)
#define rom_wdt_enable                    ((void (*)(uint32_t timeout_s))0x0801756Du)

/* =========================================================================
 * 4. BLE 4.2 Stack (Nordic S130/S132 v2 Compatible SoftDevice API in ROM)
 * ========================================================================= */
/* Common Event IDs (p_ble_evt->header.evt_id at offset +0, conn_handle at +4) */
#define BLE_EVT_TX_COMPLETE               0x0001u
#define BLE_GAP_EVT_CONNECTED             0x0010u
#define BLE_GAP_EVT_DISCONNECTED          0x0011u
#define BLE_GAP_EVT_CONN_PARAM_UPDATE     0x0012u
#define BLE_GAP_EVT_SEC_PARAMS_REQUEST    0x0013u
#define BLE_GAP_EVT_AUTH_STATUS           0x0018u
#define BLE_GAP_EVT_TIMEOUT               0x001Bu
#define BLE_GATTS_EVT_WRITE               0x0050u /* handle@+6, len@+30, data[]@+32 */
#define BLE_GATTS_EVT_HVC                 0x0053u

#define BLE_GAP_ADDR_TYPE_PUBLIC          0x00u
#define BLE_GAP_ADDR_TYPE_RANDOM_STATIC   0x01u
#define BLE_GATTS_SRVC_TYPE_PRIMARY       0x01u
#define BLE_GATT_HVX_NOTIFICATION         0x01u
#define BLE_GATT_HVX_INDICATION           0x02u

typedef struct {
    uint8_t addr_type;
    uint8_t addr[6];
} ble_gap_addr_t;

typedef struct {
    uint8_t sm : 4; /* Security Mode 1 */
    uint8_t lv : 4; /* Level 1 = open */
} ble_gap_conn_sec_mode_t;

typedef struct {
    uint16_t min_conn_interval; /* units of 1.25 ms */
    uint16_t max_conn_interval;
    uint16_t slave_latency;
    uint16_t conn_sup_timeout;  /* units of 10 ms */
} ble_gap_conn_params_t;

typedef struct {
    uint8_t  type;        /* 0x00 = ADV_IND (connectable undirected) */
    const ble_gap_addr_t *p_peer_addr;
    uint8_t  fp;          /* 0x00 = any */
    void    *p_whitelist;
    uint16_t interval;    /* units of 0.625 ms (e.g. 0x0100 = 160 ms) */
    uint16_t timeout;     /* seconds (0 = no timeout) */
    uint8_t  channel_mask[5];
} ble_gap_adv_params_t;

typedef struct {
    uint16_t uuid;
    uint8_t  type;        /* 1 = BLE_UUID_TYPE_BLE (16-bit), >=2 = vendor specific */
} ble_uuid_t;

typedef struct {
    uint8_t uuid128[16];
} ble_uuid128_t;

typedef struct {
    uint16_t  handle;
    uint8_t   type;       /* BLE_GATT_HVX_NOTIFICATION (1) */
    uint16_t  offset;
    uint16_t *p_len;
    uint8_t  *p_data;
} ble_gatts_hvx_params_t;

typedef struct {
    ble_gap_conn_sec_mode_t read_perm;
    ble_gap_conn_sec_mode_t write_perm;
    uint8_t vlen    : 1;
    uint8_t vloc    : 2; /* 1 = BLE_GATTS_VLOC_STACK */
    uint8_t rd_auth : 1;
    uint8_t wr_auth : 1;
    uint8_t _pad;
} ble_gatts_attr_md_t;

typedef struct {
    uint8_t  char_props;     /* bit0=bcast, bit1=read, bit2=wr_wo_resp, bit3=wr, bit4=notify, bit5=indicate */
    uint8_t  char_ext_props;
    const uint8_t *p_char_user_desc;
    uint16_t char_user_desc_max_size;
    uint16_t char_user_desc_size;
    void    *p_char_pf;
    ble_gatts_attr_md_t *p_user_desc_md;
    ble_gatts_attr_md_t *p_cccd_md;
    ble_gatts_attr_md_t *p_sccd_md;
} ble_gatts_char_md_t;

typedef struct {
    const ble_uuid_t          *p_uuid;
    const ble_gatts_attr_md_t *p_attr_md;
    uint16_t init_len;
    uint16_t init_offs;
    uint16_t max_len;
    uint8_t *p_value;
} ble_gatts_attr_t;

typedef struct {
    uint16_t value_handle;
    uint16_t user_desc_handle;
    uint16_t cccd_handle;
    uint16_t sccd_handle;
} ble_gatts_char_handles_t;

/* SystemInit ROM helpers (verified from app 0x0484) */
#define rom_sys_init_1                    ((void (*)(void))0x08038849u)
#define rom_sys_init_2                    ((void (*)(uint32_t v))0x0801F3C9u)
#define rom_sys_init_3                    ((void (*)(uint32_t v))0x0800FCD5u)

/* BLE core & allocator bring-up entry points (verified from app 0x0280 / 0x0358) */
#define rom_co_allocator_init             ((void (*)(void *ops, void (*get_heap)(uint32_t *base, uint32_t *size)))0x08000B09u)
#define rom_co_mem_init                   ((void (*)(void))0x08000A65u)
#define rom_ble_init_1                    ((void (*)(uint32_t role))0x08001B49u)
#define rom_ble_init_2                    ((void (*)(void (*cb)(void)))0x080281C7u)
#define rom_ble_init_3                    ((void (*)(void))0x0800B4ABu)
#define rom_ble_init_4                    ((void (*)(void))0x0800C879u)
#define rom_ble_init_5                    ((void (*)(void))0x08002FD5u)
#define rom_ble_init_6                    ((void (*)(uint32_t svc_changed))0x0800A66Bu)
#define rom_ble_gap_init                  ((void (*)(void))0x08003B41u)
#define rom_ble_init_7                    ((void (*)(void))0x08003C87u)
#define rom_pmu_ana_enable                ((void (*)(uint32_t en, uint32_t mask))0x080108C3u)
#define rom_calib_rf_temp                 ((void (*)(int32_t temp))0x08014D15u)
#define rom_calib_rf_1                    ((void (*)(void))0x08014D6Fu)
#define rom_calib_rf_2                    ((void (*)(void))0x0801569Bu)
#define rom_calib_rf_3                    ((void (*)(void))0x08014E25u)
#define rom_calib_rf_4                    ((void (*)(void))0x08015701u)
#define rom_rf_init_extra                 ((void (*)(void))0x0803A73Fu)

typedef void (*ble_evt_handler_t)(void *p_ble_evt);

/* SoftDevice-compatible ROM entry points */
#define rom_co_sche_once                  ((void (*)(void))0x08000C93u)
#define rom_sd_app_evt_wait               ((uint32_t (*)(void))0x0800F4D3u)
#define rom_sd_ble_evt_handler_set        ((uint32_t (*)(ble_evt_handler_t cb))0x0800F4E1u)
#define rom_sd_ble_version_get            ((uint32_t (*)(void *p_ver))0x0800F50Bu)
#define rom_sd_ble_opt_set                ((uint32_t (*)(uint32_t opt_id, const void *p_opt))0x0800F525u)

#define rom_sd_ble_gap_address_set        ((uint32_t (*)(uint8_t mode, const ble_gap_addr_t *p_addr))0x08003D37u)
#define rom_sd_ble_gap_address_get        ((uint32_t (*)(ble_gap_addr_t *p_addr))0x08003E6Du)
#define rom_sd_ble_gap_adv_data_set       ((uint32_t (*)(const uint8_t *p_data, uint8_t dlen, const uint8_t *p_sr, uint8_t srlen))0x08003ECBu)
#define rom_sd_ble_gap_adv_start          ((uint32_t (*)(const ble_gap_adv_params_t *p_params))0x08003F15u)
#define rom_sd_ble_gap_adv_stop           ((uint32_t (*)(void))0x08004055u)
#define rom_sd_ble_gap_conn_param_update  ((uint32_t (*)(uint16_t conn_h, const ble_gap_conn_params_t *p_params))0x08004087u)
#define rom_sd_ble_gap_disconnect         ((uint32_t (*)(uint16_t conn_h, uint8_t reason))0x080041CFu)
#define rom_sd_ble_gap_appearance_get     ((uint32_t (*)(uint16_t *p_app))0x080042A1u)
#define rom_sd_ble_gap_ppcp_set           ((uint32_t (*)(const ble_gap_conn_params_t *p_params))0x080042B3u)
#define rom_sd_ble_gap_device_name_set    ((uint32_t (*)(const ble_gap_conn_sec_mode_t *p_perm, const uint8_t *p_name, uint16_t len))0x08004329u)
#define rom_sd_ble_gap_device_name_get    ((uint32_t (*)(uint8_t *p_name, uint16_t *p_len))0x0800437Fu)

#define rom_sd_ble_uuid_vs_add            ((uint32_t (*)(const ble_uuid128_t *p_vs, uint8_t *p_type))0x08006569u)
#define rom_sd_ble_gatts_service_add      ((uint32_t (*)(uint8_t type, const ble_uuid_t *p_uuid, uint16_t *p_handle))0x0800A42Fu)
#define rom_sd_ble_gatts_char_add         ((uint32_t (*)(uint16_t svc_h, const void *p_md, const void *p_val, void *p_handles))0x0800A793u)
#define rom_sd_ble_gatts_value_set        ((uint32_t (*)(uint16_t conn_h, uint16_t handle, void *p_val))0x0800AAC3u)
#define rom_sd_ble_gatts_hvx              ((uint32_t (*)(uint16_t conn_h, const ble_gatts_hvx_params_t *p_hvx))0x0800ADA5u)

/* App Timers (Nordic app_timer compatible, in ROM) */
#define rom_app_timer_init                ((uint32_t (*)(uint32_t prescaler, uint8_t max_timers, uint8_t op_q_size, void *sched))0x0802EFA7u)
#define rom_app_timer_create              ((uint32_t (*)(void *p_id, uint8_t mode, void (*cb)(void *)))0x0802EFD3u)
#define rom_app_timer_start               ((uint32_t (*)(void *id, uint32_t ticks, void *ctx))0x0802F00Du)
#define rom_app_timer_stop                ((uint32_t (*)(void *id))0x0802F04Du)

/* CRC-16/XMODEM helper in ROM (poly 0x1021, init 0x0000) */
#define rom_crc16_xmodem                  ((uint16_t (*)(uint16_t init, const void *buf, uint32_t len))0x08001FBFu)

#endif /* HS6620_ROM_H */
