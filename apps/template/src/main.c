#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <sys/app.h>
#include <unistd.h>

static int template_on_init(void)
{
    printf("[template] on_init hook\n");
    return 0;
}

static void template_on_stop(void)
{
    printf("[template] on_stop hook\n");
}

static int template_on_event(uint32_t event, void *data)
{
    printf("[template] service event=%u data=%s\n",
           (unsigned)event, data ? (const char *)data : "(null)");
    return 0;
}

static void template_on_sleep(void)
{
    printf("[template] on_sleep hook\n");
}

static void template_on_wake(void)
{
    printf("[template] on_wake hook\n");
}

static int template_cmd(int argc, char **argv)
{
    printf("[template-cmd] invoked argc=%d arg0=%s\n",
           argc, (argc > 0 && argv[0]) ? argv[0] : "(none)");
    return 0;
}

static int template_worker(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    printf("[template-worker] daemon tick\n");
    usleep(5000u);
    printf("[template-worker] done\n");
    return 0;
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    const char banner[] = "[template] main() via write(STDOUT_FILENO)\n";
    write(STDOUT_FILENO, banner, sizeof(banner) - 1u);

    int fd = open("/dev/tty0", O_RDWR);
    if (fd >= 0) {
        close(fd);
    }

    const app_entry_t *entries[8];
    size_t count = app_list(entries, 8u);
    printf("[template] discovered %u app entry point(s)\n", (unsigned)count);

    pthread_t cmd_tid = 0;
    char *cmd_argv[] = { "template-cmd", "status", NULL };
    if (app_spawn("template-cmd", 2, cmd_argv, &cmd_tid) == 0) {
        pthread_join(cmd_tid, NULL);
    }

    app_broadcast_event(1u, "hello-service");
    return 0;
}

APP_DEFINE(
    .app        = "template",
    .name       = "template",
    .roles      = APP_ROLE_ONESHOT | APP_ROLE_SERVICE,
    .priority   = 8,
    .stack_size = DEFAULT_STACK_SIZE,
    .on_init    = template_on_init,
    .on_stop    = template_on_stop,
    .on_event   = template_on_event,
    .on_sleep   = template_on_sleep,
    .on_wake    = template_on_wake
);

ENTRY_DEFINE(
    .app        = "template",
    .name       = "template-worker",
    .roles      = APP_ROLE_DAEMON,
    .priority   = 10,
    .stack_size = DEFAULT_STACK_SIZE,
    .entry      = template_worker
);

ENTRY_DEFINE(
    .app        = "template",
    .name       = "template-cmd",
    .roles      = APP_ROLE_COMMAND,
    .priority   = 12,
    .stack_size = DEFAULT_STACK_SIZE,
    .entry      = template_cmd
);
