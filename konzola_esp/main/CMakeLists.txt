idf_component_register(SRCS "konzola.c"
                       PRIV_REQUIRES esp_wifi esp_event nvs_flash esp_netif esp_driver_uart esp_timer
                       INCLUDE_DIRS "")
