set(src_dirs
            WIFI
            TCP
            YDLIDAR)

set(include_dirs
            .
            WIFI
            TCP
            YDLIDAR)

set(requires
            driver
            esp_wifi
            nvs_flash
            esp_http_client
            esp_timer)

idf_component_register(SRC_DIRS ${src_dirs} INCLUDE_DIRS ${include_dirs} REQUIRES ${requires})

component_compile_options(-ffast-math -O3 -Wno-error=format=-Wno-format)