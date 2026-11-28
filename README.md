# PackCheck cart firmware (ESP-IDF v6.1)

Build, flash and watch the log (in the ESP-IDF Terminal):

    idf.py -p COM7 flash monitor

Close the monitor with Ctrl+]. After editing sdkconfig.defaults or
partitions.csv run `idf.py fullclean` first.

Layout: main/board (pins), main/core (startup, diagnostics);
drivers/, services/, connectivity/, app/ are added step by step.
