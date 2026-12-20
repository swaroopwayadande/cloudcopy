#ifndef CLOUDCOPY_H
#define CLOUDCOPY_H

#include <gtk/gtk.h>

#define CC_APP_ID "io.github.cloudcopy.CloudCopy"
#define CC_APP_NAME "CloudCopy"
#define CC_VERSION "0.2.1"

typedef struct {
    char *name;
    char *type;
    gboolean has_client_id;
} Remote;

typedef struct {
    char *name;
    gint64 size;
    gint64 mtime;
    gboolean is_dir;
} FileEntry;

typedef struct App App;
typedef struct RcRun RcRun;

typedef void (*RcLineFunc)(RcRun *run, gboolean is_stderr, const char *line, gpointer user_data);
typedef void (*RcExitFunc)(RcRun *run, gboolean cancelled, int exit_code, const char *stderr_text, gpointer user_data);

typedef struct {
    gboolean present;
    gint64 bytes;
    gint64 total_bytes;
    gint64 transfers;
    gint64 total_transfers;
    double speed;
    gint64 eta;
    gboolean has_eta;
    gboolean fatal_error;
    gint64 errors;
} RcStats;

typedef struct {
    char *level;
    char *msg;
    char *object;
    char *skipped;
    gint64 size;
    RcStats stats;
} RcLogLine;

typedef enum {
    CC_PREVIEW_UPLOAD,
    CC_PREVIEW_UPDATE,
    CC_PREVIEW_DELETE
} PreviewKind;

typedef struct {
    char *path;
    PreviewKind kind;
    gint64 size;
    gboolean is_dir;
} PreviewItem;

typedef struct {
    GPtrArray *items;
    guint uploads;
    guint updates;
    guint deletes;
} PreviewResult;

typedef struct {
    App *app;
    GtkWidget *root;
    GtkWidget *title_label;
    GtkWidget *subtitle_label;
    GtkWidget *up_button;
    GtkWidget *path_entry;
    GtkWidget *tree;
    GtkListStore *store;
    GtkWidget *summary_label;
    gboolean is_local;
    char *remote;
    char *path;
    GPtrArray *entries;
    RcRun *load_run;
    guint load_seq;
} Pane;

typedef struct {
    char *op;
    char *src;
    char *dst;
    char *name;
    gboolean is_dir;
} JobItem;

typedef struct Transfer Transfer;

struct App {
    GtkApplication *gapp;
    GtkWidget *window;
    Pane local;
    Pane remote;
    Pane *active_pane;
    GPtrArray *remotes;
    GtkWidget *remote_list;
    GtkWidget *remote_count_label;
    gboolean updating_sidebar;
    char *selected_remote;
    GtkWidget *transfer_bar;
    GtkWidget *transfer_title;
    GtkWidget *transfer_detail;
    GtkWidget *transfer_progress;
    GtkWidget *transfer_percent;
    GtkWidget *transfer_speed;
    GtkWidget *transfer_cancel;
    GtkWidget *status_label;
    GtkWidget *status_right;
    char *rclone_path;
    Transfer *transfer;
    gpointer preview_ctx;
    RcRun *remotes_run;
    guint remotes_seq;
    gboolean picker_open;
    gboolean startup_done;
    gboolean closing;
    gboolean close_when_idle;
};

/* main.c */
GtkWidget *cc_logo_new(int size);
void cc_set_status(App *app, const char *fmt, ...) G_GNUC_PRINTF(2, 3);
void cc_set_active_pane(App *app, Pane *pane);
void cc_startup_load(App *app);
void cc_refresh_remotes(App *app, const char *select_name);
void cc_start_sync(App *app, const char *src, const char *dst, const char *dst_display);
void cc_rclone_path_set(App *app, const char *path);
gboolean cc_require_rclone(App *app);

/* ui_panes.c */
GtkWidget *cc_sidebar_new(App *app);
GtkWidget *cc_panes_new(App *app);
void cc_sidebar_set_remotes(App *app, GPtrArray *remotes, const char *select_name);
void cc_pane_set_remote(Pane *pane, const char *remote);
void cc_pane_clear_remote(Pane *pane);
void cc_pane_navigate(Pane *pane, const char *path);
void cc_pane_reload(Pane *pane);
void cc_pane_clear(Pane *pane);
guint cc_pane_selected_count(Pane *pane);
GPtrArray *cc_pane_selected_entries(Pane *pane);
char *cc_pane_display_path(Pane *pane);
char *cc_pane_join(Pane *pane, const char *name);

/* ui_dialogs.c */
typedef void (*CcNameCallback)(const char *name, gpointer user_data);
typedef void (*CcPathCallback)(const char *path, gpointer user_data);
typedef void (*CcConfirmCallback)(gpointer user_data);

void cc_about_dialog_show(GtkWindow *parent);
void cc_error_dialog_show(GtkWindow *parent, const char *title, const char *message, const char *details);
void cc_sync_preview_dialog_show(App *app, PreviewResult *preview, const char *src_display,
                                 const char *dst_display, const char *src_arg, const char *dst_arg);
void cc_add_remote_dialog_show(App *app);
/* Guided Google Drive setup and per-remote credential/reconnect dialogs. */
gboolean cc_gdrive_type_supported(const char *type);
void cc_gdrive_wizard_show(App *app, const char *type, const char *suggested_name);
void cc_gdrive_use_key_dialog_show(App *app, const char *remote_name);
void cc_reconnect_dialog_show(App *app, const char *remote_name, const char *message, const char *details);
/* user_data is owned by the dialog and released with destroy when non-NULL. */
void cc_new_folder_dialog_show(GtkWindow *parent, const char *location, CcNameCallback on_ok,
                               gpointer user_data, GDestroyNotify destroy);
void cc_delete_confirm_show(GtkWindow *parent, const char *location, const char *const *names, guint n_names,
                            guint dirs, guint files, CcConfirmCallback on_confirm, gpointer user_data,
                            GDestroyNotify destroy);
/* Calls on_done with the chosen path, or NULL if the user cancelled. */
void cc_rclone_picker_show(GtkWindow *parent, CcPathCallback on_done, gpointer user_data);

/* rclone.c */
RcRun *cc_rclone_run(App *app, const char *const *args, RcLineFunc on_line, RcExitFunc on_exit, gpointer user_data);
/* env is a NULL-terminated array of "KEY=VALUE" strings, or NULL. */
RcRun *cc_rclone_run_env(App *app, const char *const *args, const char *const *env,
                         RcLineFunc on_line, RcExitFunc on_exit, gpointer user_data);
void cc_rclone_cancel(RcRun *run);

/* parse.c */
GPtrArray *cc_parse_lsjson(const char *json, GError **error);
GPtrArray *cc_parse_remotes(const char *text);
GPtrArray *cc_parse_config_dump(const char *json, GError **error);
gboolean cc_remote_needs_google_key(const Remote *remote);
gboolean cc_validate_google_credentials(const char *client_id, const char *client_secret, GError **error);
gboolean cc_parse_google_client_json(const char *text, char **client_id, char **client_secret, GError **error);
gboolean cc_is_auth_error(const char *text);
char *cc_redact_text(const char *text, const char *secret);
/* Returns a friendly message (free with g_free) when text reports a disabled
 * Google Drive/Photos API, optionally also the console enable URL. */
char *cc_google_api_disabled_message(const char *text, char **url_out);
void cc_remote_free(gpointer data);
gboolean cc_parse_log_line(const char *line, RcLogLine *out);
void cc_log_line_clear(RcLogLine *line);
PreviewResult *cc_parse_preview(const char *dry_run_log, const char *dest_lsjson, GError **error);
void cc_preview_free(PreviewResult *preview);
const char *cc_backend_label(const char *type);
const char *cc_preview_kind_label(PreviewKind kind);

/* settings.c */
char *cc_settings_load_rclone(void);
gboolean cc_settings_save_rclone(const char *path);
gboolean cc_settings_load_gdrive_credentials(char **client_id, char **client_secret);
gboolean cc_settings_save_gdrive_credentials(const char *client_id, const char *client_secret);
void cc_settings_forget_gdrive_credentials(void);

#endif
