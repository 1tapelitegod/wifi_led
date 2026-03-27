idf_component_register(SRCS "station_example_main.c"
                    INCLUDE_DIRS "."
                    REQUIRES esp_wifi esp_event esp_netif esp_http_server esp_timer nvs_flash esp_driver_gpio
                    EMBED_FILES "website/index.html")