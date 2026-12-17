#include <os/app.h>
#include <stddef.h>

APP_DEFINE("bad-null", NULL, APP_ROLE_ONESHOT | APP_ROLE_APP, 8, DEFAULT_STACK_SIZE);
