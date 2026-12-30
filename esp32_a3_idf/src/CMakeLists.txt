idf_component_register(
    SRCS "main.cpp" "Net.cpp" "RobotApi.cpp" "RobotPose.cpp" "Lift.cpp" "Trip.cpp" "TripRobot.cpp" "TripLift.cpp" "TripRun.cpp" "TripScript.cpp" "Console.cpp" "Log.cpp" "Web.cpp" "Scripts.cpp" "Floors.cpp" "Mode.cpp"
    INCLUDE_DIRS "."
    REQUIRES esp_eth esp_netif esp_event esp_wifi esp_hw_support esp_http_client esp_driver_spi esp_driver_gpio
             esp_driver_uart nvs_flash esp_timer esp_http_server
)
