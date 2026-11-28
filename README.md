# PackCheck cart firmware (ESP-IDF v6.1)

Build, flash and watch the log (in the ESP-IDF Terminal):

    idf.py -p COM7 flash monitor

Close the monitor with Ctrl+]. After editing sdkconfig.defaults or
partitions.csv run `idf.py fullclean` first.

Layout:
  main/board     pin map
  main/core      startup, app task (10 ms loop), diagnostics
  main/drivers   hardware: buttons, buzzer, I2C, MPU6050, VL53L0X,
                 fuel gauge, ILI9341 TFT
  main/services  motion, battery, TOF filtering, calibration, occupancy
  main/ui        screen pages, drawing, display power (own UI task)
  main/app       task state machine (bellboy jobs)
  tools/         gen_fonts.py (regenerates main/ui/fonts, rarely needed)
connectivity/ (Wi-Fi, MQTT, OTA, BLE floor) is added in later steps.
