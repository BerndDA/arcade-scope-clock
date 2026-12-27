# The Wi-Fi driver with one change, in a copy (the SDK stays as it is): no management frame protection (802.11w) with
# WPA2, which it offers to the router otherwise: with it the first join after a start failed in 12 of 21,
# without it in 3 of 10 (../../controller/README.md).
# For the clock and the boot loader: include it after pico_sdk_init()
set(LL ${PICO_CYW43_DRIVER_PATH}/src/cyw43_ll.c)
set(LL_OURS ${CMAKE_BINARY_DIR}/cyw43_ll_no_mfp.c)
set(MFP "(wpa_auth == CYW43_WPA2_AUTH_PSK || wpa_auth == CYW43_WPA3_AUTH_SAE_PSK) ? MFP_CAPABLE : MFP_NONE")
file(READ ${LL} LL_TEXT)
string(FIND "${LL_TEXT}" "${MFP}" LL_AT)
if(LL_AT EQUAL -1)
    message(FATAL_ERROR "cyw43_ll.c is another one than expected: look at how it sets \"mfp\" in cyw43_ll_wifi_join")
endif()
string(REPLACE "${MFP}" "wpa_auth == CYW43_WPA3_AUTH_SAE_PSK ? MFP_CAPABLE : MFP_NONE" LL_TEXT "${LL_TEXT}")
file(CONFIGURE OUTPUT ${LL_OURS} CONTENT "${LL_TEXT}" @ONLY)
get_target_property(LL_SOURCES cyw43_driver INTERFACE_SOURCES)
list(TRANSFORM LL_SOURCES REPLACE "^.*/cyw43_ll\\.c$" "${LL_OURS}")
set_target_properties(cyw43_driver PROPERTIES INTERFACE_SOURCES "${LL_SOURCES}")
