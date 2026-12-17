#include <os/app.h>

static int dup_main_a(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return 0;
}

APP_DEFINE("dup-a", dup_main_a, APP_ROLE_ONESHOT | APP_ROLE_APP, 8, DEFAULT_STACK_SIZE);

int main(void)
{
    return 0;
}
