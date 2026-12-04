/* Entry point: option parsing, input selection and startup. */
#include "tb.h"

#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern char **environ;

static const char usage[] =
    "usage: tinderbox [--trace-json FILE] [-abCefhimnuvx] [-o option]\n"
    "                 [-c command [name [arg ...]] | -s [arg ...] | file [arg ...]]\n";

int main(int argc, char **argv) {
    g_rootpid = getpid();
    g_arg0 = argv[0];
    int i = 1, force_i = 0;
    const char *cmd = NULL;
    Opts set = {0}, unset = {0};
    (void)unset;
    int want_c = 0, want_s = 0;
    const char *trace_path = NULL;
    for (; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "--trace-json")) {
            if (i + 1 >= argc) { fd_write_all(2, usage, sizeof usage - 1); return 2; }
            trace_path = argv[++i];
            continue;
        }
        if (!strncmp(a, "--trace-json=", 13)) { trace_path = a + 13; continue; }
        if (!strcmp(a, "--version")) { fd_write_all(1, "tinderbox 1.0\n", 14); return 0; }
        if (!strcmp(a, "--help")) { fd_write_all(1, usage, sizeof usage - 1); return 0; }
        if (!strcmp(a, "--") || !strcmp(a, "-")) { i++; break; }
        if ((a[0] != '-' && a[0] != '+') || !a[1]) break;
        int on = a[0] == '-';
        for (const char *p = a + 1; *p; p++) {
            if (*p == 'c') want_c = on;
            else if (*p == 's') want_s = on;
            else if (*p == 'i') force_i = on;
            else if (*p == 'o') {
                if (i + 1 >= argc) { print_options(!on); return 0; }
                if (set_option_name(argv[++i], on) < 0) {
                    sh_warn("%s: bad option", argv[i]);
                    return 2;
                }
            } else if (set_option_letter(*p, on) < 0) {
                char b[2] = {*p, 0};
                sh_warn("-%s: bad option", b);
                fd_write_all(2, usage, sizeof usage - 1);
                return 2;
            }
        }
    }
    (void)set;
    var_init(environ);
    if (trace_path) trace_init(trace_path);
    Input *in = NULL;
    if (want_c) {
        if (i >= argc) { sh_warn("-c requires an argument"); return 2; }
        cmd = argv[i++];
        g_opt.c = 1;
        if (i < argc) g_arg0 = argv[i++];
        pos_set(argv + i, argc - i);
        in = input_from_string(cmd);
    } else if (!want_s && i < argc) {
        const char *file = argv[i++];
        int fd = open(file, O_RDONLY);
        if (fd < 0) { sh_warn("cannot open %s", file); return 127; }
        fd = fd_move_high(fd);
        fcntl(fd, F_SETFD, FD_CLOEXEC);
        g_arg0 = file;
        pos_set(argv + i, argc - i);
        in = input_from_fd(fd, 0);
    } else {
        g_opt.s = 1;
        pos_set(argv + i, argc - i);
        if (force_i || (isatty(0) && isatty(2))) force_i = 1;
        in = input_from_fd(0, force_i);
    }
    g_interactive = force_i;
    g_opt.i = force_i;
    sig_init();
    if (g_interactive) {
        if (!g_opt.m) g_opt.m = 1;
        jobs_init(isatty(0) ? 1 : 0);
        if (!g_monitor) g_opt.m = 0;
        const char *env = var_get("ENV");
        if (env && *env) {
            char *path = expand_prompt(env);
            if (path[0] == '/' && access(path, R_OK) == 0) {
                int fd = open(path, O_RDONLY);
                if (fd >= 0) {
                    fd = fd_move_high(fd);
                    Input *ein = input_from_fd(fd, 0);
                    run_input(ein, 0);
                    input_free(ein);
                    close(fd);
                }
            }
            free(path);
        }
    } else if (g_opt.m) {
        jobs_init(1);
    }
    int st = run_input(in, 1);
    if (g_interactive) fd_write_all(2, "", 0);
    shell_exit(st);
}
