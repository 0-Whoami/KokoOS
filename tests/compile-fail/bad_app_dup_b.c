#include <os/app.h>

static int dup_main_b(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return 0;
}

APP_DEFINE("dup-b", dup_main_b, APP_ROLE_ONESHOT | APP_ROLE_APP, 8, DEFAULT_STACK_SIZE);
