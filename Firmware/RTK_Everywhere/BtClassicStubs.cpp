/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  BtClassicStubs.cpp  (DIY fork addition)

  The ESP32-S3 (and C3/C6) have Bluetooth LE only. The SparkFun BluetoothSerial copy in
  src/BluetoothSerial still references the Bluetooth Classic (BR/EDR) GAP, SPP and SDP APIs, which
  the S3 libbt.a does not contain, so the link fails. These stubs satisfy the linker and return
  ESP_ERR_NOT_SUPPORTED. At run time the firmware forces BLE mode on these chips
  (see diyForceBleIfNoClassic() in DIY.ino), so SPP is never started.
  On the classic ESP32 this file compiles to nothing.
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/

#include "sdkconfig.h"

#if defined(CONFIG_BT_ENABLED) && !defined(CONFIG_BT_CLASSIC_ENABLED)

#include "esp_err.h"
#include "esp_gap_bt_api.h"
#include "esp_sdp_api.h"
#include "esp_spp_api.h"

extern "C" {
esp_err_t esp_bt_gap_cancel_discovery(void) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t esp_bt_gap_get_bond_device_list(int *dev_num, esp_bd_addr_t *dev_list)
{
    if (dev_num)
        *dev_num = 0;
    return ESP_ERR_NOT_SUPPORTED;
}
int esp_bt_gap_get_bond_device_num(void) { return 0; }
esp_err_t esp_bt_gap_pin_reply(esp_bd_addr_t bd_addr, bool accept, uint8_t pin_code_len, esp_bt_pin_code_t pin_code)
{
    return ESP_ERR_NOT_SUPPORTED;
}
esp_err_t esp_bt_gap_register_callback(esp_bt_gap_cb_t callback) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t esp_bt_gap_remove_bond_device(esp_bd_addr_t bd_addr) { return ESP_ERR_NOT_SUPPORTED; }
uint8_t *esp_bt_gap_resolve_eir_data(uint8_t *eir, esp_bt_eir_type_t type, uint8_t *length)
{
    if (length)
        *length = 0;
    return nullptr;
}
esp_err_t esp_bt_gap_set_cod(esp_bt_cod_t cod, esp_bt_cod_mode_t mode) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t esp_bt_gap_set_scan_mode(esp_bt_connection_mode_t c_mode, esp_bt_discovery_mode_t d_mode)
{
    return ESP_ERR_NOT_SUPPORTED;
}
esp_err_t esp_bt_gap_ssp_confirm_reply(esp_bd_addr_t bd_addr, bool accept) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t esp_sdp_init(void) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t esp_sdp_register_callback(esp_sdp_cb_t callback) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t esp_spp_connect(esp_spp_sec_t sec_mask, esp_spp_role_t role, uint8_t remote_scn, esp_bd_addr_t peer_bd_addr)
{
    return ESP_ERR_NOT_SUPPORTED;
}
esp_err_t esp_spp_deinit(void) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t esp_spp_disconnect(uint32_t handle) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t esp_spp_enhanced_init(const esp_spp_cfg_t *cfg) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t esp_spp_register_callback(esp_spp_cb_t callback) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t esp_spp_start_discovery(esp_bd_addr_t bd_addr) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t esp_spp_start_srv(esp_spp_sec_t sec_mask, esp_spp_role_t role, uint8_t local_scn, const char *name)
{
    return ESP_ERR_NOT_SUPPORTED;
}
esp_err_t esp_spp_write(uint32_t handle, int len, uint8_t *p_data) { return ESP_ERR_NOT_SUPPORTED; }
}

#endif
