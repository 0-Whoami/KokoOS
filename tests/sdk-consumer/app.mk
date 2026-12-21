# Declarative manifest for the standalone Source SDK consumer smoke test.

APP_NAME     := sdk-consumer
APP_SRCS     := main.c main.cpp
APP_REQUIRES := console sync timers libc
APP_HW       := uart timer
APP_FEATURES :=
APP_MIN_KEYS :=
