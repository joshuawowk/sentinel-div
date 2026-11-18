idf_component_register(SRCS "main.c" "janos.c" "janos_proto.c" "janos_uart.c" "janos_usb.c"
                            "reader.c" "logview.c" "ui_div.c" "waterfall.c" "cmds_div.c" "prompt.c"
                            "screens/scr_wifi.c" "screens/scr_bluetooth.c" "screens/scr_nrf24.c"
                            "screens/scr_subghz.c" "screens/scr_tools.c" "screens/scr_about.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES sapp_core sapp_gfx sapp_net tab5_board
                                     esp_timer esp_app_format esp_driver_uart heap
                                     usb iot_usbh_cdc)

# Display and log strings are cut to fit on purpose; snprintf truncation is not a bug here.
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-format-truncation)
