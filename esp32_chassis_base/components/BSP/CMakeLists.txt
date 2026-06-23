set(src_dirs
            LED
            ULTRASONIC
            PID
            MCPMOTOR
            ENCODERS
            KINEMATICS
            WIFI
            TCP_UDP
            ANO_UDP
            MPU6050
            VBAT)

set(include_dirs
            .
            LED
            ULTRASONIC
            PID
            MCPMOTOR
            ENCODERS
            KINEMATICS
            WIFI
            TCP_UDP
            ANO_UDP
            MPU6050
            VBAT)

set(requires
            driver
            esp_wifi
            nvs_flash
            esp_adc
            esp_http_client
            esp-idf-lib__ultrasonic
            espressif__led_strip)

idf_component_register(SRC_DIRS ${src_dirs} INCLUDE_DIRS ${include_dirs} REQUIRES ${requires})

component_compile_options(-ffast-math -O3 -Wno-error=format=-Wno-format)