idf_component_register(SRCS "main.c" "metrics.c" INCLUDE_DIRS "." REQUIRES tinyusb_dongle nvs_flash esp_wifi esp_event esp_timer esp_driver_tsens esp_pm)
