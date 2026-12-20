#include "cloudcopy.h"

#include <string.h>

typedef struct {
    RcRun *run;
    GDataInputStream *stream;
    gboolean is_stderr;
    gboolean done;
} RcPipe;

struct RcRun {
    GSubprocess *proc;
    RcPipe out_pipe;
    RcPipe err_pipe;
    GString *err_buf;
    RcLineFunc on_line;
    RcExitFunc on_exit;
    gpointer user_data;
    gboolean cancelled;
    gboolean wait_done;
    gboolean finished;
    gboolean spawn_failed;
    int exit_code;
};

static void maybe_finish(RcRun *run)
{
    if (run->finished || !run->wait_done || !run->out_pipe.done || !run->err_pipe.done)
        return;
    run->finished = TRUE;

    gboolean cancelled = run->cancelled;
    int exit_code = cancelled ? -1 : run->exit_code;
    if (run->on_exit)
        run->on_exit(run, cancelled, exit_code, run->err_buf->str, run->user_data);

    if (run->out_pipe.stream)
        g_object_unref(run->out_pipe.stream);
    if (run->err_pipe.stream)
        g_object_unref(run->err_pipe.stream);
    if (run->proc)
        g_object_unref(run->proc);
    g_string_free(run->err_buf, TRUE);
    g_free(run);
}

static void start_read(RcPipe *pipe);

static void on_line_read(GObject *source, GAsyncResult *result, gpointer user_data)
{
    RcPipe *pipe = user_data;
    RcRun *run = pipe->run;
    GError *error = NULL;
    gsize length = 0;
    char *line = g_data_input_stream_read_line_finish_utf8(G_DATA_INPUT_STREAM(source),
                                                            result, &length, &error);
    if (!line) {
        g_clear_error(&error);
        pipe->done = TRUE;
        maybe_finish(run);
        return;
    }

    if (!run->cancelled) {
        if (pipe->is_stderr) {
            g_string_append_len(run->err_buf, line, (gssize)length);
            g_string_append_c(run->err_buf, '\n');
        }
        if (run->on_line)
            run->on_line(run, pipe->is_stderr, line, run->user_data);
    }
    g_free(line);
    start_read(pipe);
}

static void start_read(RcPipe *pipe)
{
    g_data_input_stream_read_line_async(pipe->stream, G_PRIORITY_DEFAULT, NULL, on_line_read, pipe);
}

static void on_wait(GObject *source, GAsyncResult *result, gpointer user_data)
{
    RcRun *run = user_data;
    GError *error = NULL;
    if (g_subprocess_wait_finish(G_SUBPROCESS(source), result, &error)) {
        if (g_subprocess_get_if_exited(run->proc))
            run->exit_code = g_subprocess_get_exit_status(run->proc);
        else
            run->exit_code = -1;
    } else {
        g_clear_error(&error);
        run->exit_code = -1;
    }
    run->wait_done = TRUE;
    maybe_finish(run);
}

static gboolean on_spawn_failed(gpointer data)
{
    RcRun *run = data;
    maybe_finish(run);
    return G_SOURCE_REMOVE;
}

RcRun *cc_rclone_run_env(App *app, const char *const *args, const char *const *env,
                         RcLineFunc on_line, RcExitFunc on_exit, gpointer user_data)
{
    RcRun *run = g_new0(RcRun, 1);
    run->err_buf = g_string_new(NULL);
    run->on_line = on_line;
    run->on_exit = on_exit;
    run->user_data = user_data;
    run->out_pipe.run = run;
    run->err_pipe.run = run;

    GPtrArray *argv = g_ptr_array_new();
    g_ptr_array_add(argv, (gpointer)(app->rclone_path ? app->rclone_path : "rclone"));
    if (args) {
        for (guint i = 0; args[i]; i++)
            g_ptr_array_add(argv, (gpointer)args[i]);
    }
    g_ptr_array_add(argv, NULL);

    GSubprocessLauncher *launcher = g_subprocess_launcher_new(
        G_SUBPROCESS_FLAGS_STDIN_PIPE | G_SUBPROCESS_FLAGS_STDOUT_PIPE |
        G_SUBPROCESS_FLAGS_STDERR_PIPE);
    if (env) {
        for (guint i = 0; env[i]; i++) {
            const char *eq = strchr(env[i], '=');
            if (!eq || eq == env[i])
                continue;
            char *key = g_strndup(env[i], (gsize)(eq - env[i]));
            g_subprocess_launcher_setenv(launcher, key, eq + 1, TRUE);
            g_free(key);
        }
    }

    GError *error = NULL;
    run->proc = g_subprocess_launcher_spawnv(launcher, (const char *const *)argv->pdata, &error);
    g_object_unref(launcher);
    g_ptr_array_free(argv, TRUE);

    if (!run->proc) {
        g_string_append_printf(run->err_buf, "Could not run rclone: %s\n",
                               error ? error->message : "unknown error");
        g_clear_error(&error);
        run->spawn_failed = TRUE;
        run->out_pipe.done = TRUE;
        run->err_pipe.done = TRUE;
        run->wait_done = TRUE;
        run->exit_code = -1;
        g_idle_add(on_spawn_failed, run);
        return run;
    }

    /* No child ever needs interactive terminal input: auth is handled by rclone's browser flow. */
    GOutputStream *child_in = g_subprocess_get_stdin_pipe(run->proc);
    if (child_in)
        g_output_stream_close(child_in, NULL, NULL);

    run->out_pipe.is_stderr = FALSE;
    run->out_pipe.stream = g_data_input_stream_new(g_subprocess_get_stdout_pipe(run->proc));
    g_data_input_stream_set_newline_type(run->out_pipe.stream, G_DATA_STREAM_NEWLINE_TYPE_ANY);
    run->err_pipe.is_stderr = TRUE;
    run->err_pipe.stream = g_data_input_stream_new(g_subprocess_get_stderr_pipe(run->proc));
    g_data_input_stream_set_newline_type(run->err_pipe.stream, G_DATA_STREAM_NEWLINE_TYPE_ANY);

    start_read(&run->out_pipe);
    start_read(&run->err_pipe);
    g_subprocess_wait_async(run->proc, NULL, on_wait, run);
    return run;
}

RcRun *cc_rclone_run(App *app, const char *const *args, RcLineFunc on_line,
                     RcExitFunc on_exit, gpointer user_data)
{
    return cc_rclone_run_env(app, args, NULL, on_line, on_exit, user_data);
}

void cc_rclone_cancel(RcRun *run)
{
    if (!run || run->cancelled || run->finished)
        return;
    run->cancelled = TRUE;
    if (run->proc && !run->spawn_failed)
        g_subprocess_force_exit(run->proc);
}
