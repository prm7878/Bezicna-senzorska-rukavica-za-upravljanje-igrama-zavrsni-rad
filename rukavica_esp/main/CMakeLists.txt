idf_component_register(SRCS "rukavica.c" "flex.c" "mpu.c"
                       PRIV_REQUIRES esp_wifi esp_event nvs_flash esp_netif esp_adc esp_driver_i2c esp_timer
                       INCLUDE_DIRS "")
