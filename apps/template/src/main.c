/*
 * KokoOS Template Application
 *
 * Demonstrates zero-overhead compile-time registration of:
 *   - Typed lock-free IPC channel (MSG_CHANNEL_DEFINE)
 *   - Opt-in lifecycle, event, and idle-sleep hooks (APP_ON_*)
 *   - Static multi-entry threads with exact per-entry stacks (APP_DEFINE / ENTRY_DEFINE)
 *   - POSIX-style device I/O (open / read / write / close) and app_spawn()
 *
 * Runs identically both linked into the KokoOS image (`make run WITH_TEMPLATE=1`)
 * and standalone on the host (`make -C apps/template run`).
 */

#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <sys/app.h>
#include <sys/ipc.h>
#include <unistd.h>

/* Statically allocated SPSC ring buffer (4 slots) + atomic event flags. */
MSG_CHANNEL_DEFINE(template_chan_t, uint32_t, 4);
static template_chan_t template_chan = MSG_CHANNEL_INIT;

/* --- Opt-in Lifecycle, Event & Sleep Hooks ---
 * Each APP_ON_* macro emits one entry into a dedicated linker section
 * (.app_init, .app_exit, .app_event, .app_sleep, .app_wake). When the
 * corresponding ENABLE_* flag is 0, the macro compiles away cleanly and
 * these static functions are stripped by the compiler with 0 bytes overhead.
 */

static int template_on_init(void)
{
    printf("[template] on_init hook\n");
    return 0;
}

static void template_on_exit(void)
{
    printf("[template] on_exit hook\n");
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

/* --- Application Entry Functions ---
 * Every entry (primary, daemon, and on-demand command) shares the same
 * `static int fn(int argc, char **argv)` signature so multi-app builds never
 * collide on global `main` symbols.
 */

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

    uint32_t flags = event_flags_try_take_any(&template_chan.events, MSG_EVENT_DATA);
    uint32_t msg = 0u;
    unsigned count = 0u;
    while (msg_try_recv(&template_chan, &msg) == 0)
    {
        count++;
        printf("[template-worker] recv[%u]=0x%08x flags=0x%x\n",
               count, (unsigned)msg, (unsigned)flags);
    }

    printf("[template-worker] done\n");
    return 0;
}

static int template_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    const char banner[] = "[template] main() via write(STDOUT_FILENO)\n";
    write(STDOUT_FILENO, banner, sizeof(banner) - 1u);

    /* Open and close the UART/console device registered via DEVICE_DEFINE. */
    int fd = open("/dev/tty0", O_RDWR);
    if (fd >= 0)
    {
        close(fd);
    }

    /* Inspect all entries discovered in the .apps ELF linker section. */
    const app_entry_t *entries[8];
    size_t count = app_list(entries, 8u);
    printf("[template] discovered %u app entry point(s)\n", (unsigned)count);

    /* Send two messages to the daemon worker over the zero-heap IPC channel. */
    (void)msg_try_send(&template_chan, 0x4B4F0001u);
    (void)msg_try_send(&template_chan, 0x4B4F0002u);

    /* Spawn the command entry on demand and wait for its completion. */
    pthread_t cmd_tid = 0;
    char *cmd_argv[] = {"template-cmd", "status", NULL};
    if (app_spawn("template-cmd", 2, cmd_argv, &cmd_tid) == 0)
    {
        pthread_join(cmd_tid, NULL);
    }

    /* Broadcast an event to all handlers registered via APP_ON_EVENT(). */
    app_broadcast_event(1u, "hello-service");
    return 0;
}

/* --- Declarative Entry & Hook Registration ---
 * APP_DEFINE / ENTRY_DEFINE allocate each entry's static TCB (.bss.app_tcbs),
 * exact stack (.bss.app_stacks), and Flash descriptor (.apps) at compile time.
 */

APP_DEFINE("template", template_main, APP_ROLE_ONESHOT | APP_ROLE_SERVICE, 8, DEFAULT_STACK_SIZE);
ENTRY_DEFINE(worker, "template-worker", template_worker, APP_ROLE_DAEMON, 10, DEFAULT_STACK_SIZE);
ENTRY_DEFINE(cmd, "template-cmd", template_cmd, APP_ROLE_COMMAND, 12, DEFAULT_STACK_SIZE);

/* Register only the hooks this app actually uses. */
APP_ON_INIT(template_on_init);
APP_ON_EXIT(template_on_exit);
APP_ON_EVENT(template_on_event);
APP_ON_SLEEP(template_on_sleep);
APP_ON_WAKE(template_on_wake);
