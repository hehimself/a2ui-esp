idf_component_register(SRCS "main.c" "surface.c" "view.c"
    INCLUDE_DIRS "."
    REQUIRES esp_driver_usb_serial_jtag)
