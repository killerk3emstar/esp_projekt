idf_component_register(SRCS "main.c" "motors.c" "lidar.c" "comms.c" "mqtt_telem.c"
                    INCLUDE_DIRS "." "../../common"
                    REQUIRES driver esp_wifi esp_netif esp_event nvs_flash mqtt)