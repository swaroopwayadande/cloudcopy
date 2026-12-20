#include "cloudcopy.h"

#include <string.h>

#define OAUTH_CALLBACK_PORT 53682

enum {
    RESP_BACK = 1,
    RESP_NEXT = 2
};

typedef enum {
    WIZ_PAGE_WHY = 0,
    WIZ_PAGE_STEPS,
    WIZ_PAGE_CREDENTIALS,
    WIZ_PAGE_NAMEPORT,
    WIZ_PAGE_SIGNIN,
    WIZ_PAGE_VERIFY
} WizardPage;

typedef enum {
    SIGNIN_WAITING = 0,
    SIGNIN_ERROR
} SigninState;

typedef enum {
    VERIFY_WAITING = 0,
    VERIFY_SUCCESS,
    VERIFY_ERROR
} VerifyState;

typedef enum {
    WIZ_RUN_NONE = 0,
    WIZ_RUN_CREATE,
    WIZ_RUN_CLEANUP,
    WIZ_RUN_VERIFY
} WizardRunStage;

typedef enum {
    CLEANUP_CLOSE = 0,
    CLEANUP_SHOW_SIGNIN_ERROR,
    CLEANUP_SHOW_VERIFY_ERROR
} CleanupAfter;

/* ---- shared small helpers ---------------------------------------------- */

static char *valid_utf8_dup(const char *text)
{
    if (!text)
        return g_strdup("");
    if (g_utf8_validate(text, -1, NULL))
        return g_strdup(text);
    return g_utf8_make_valid(text, -1);
}

static void set_label_text(GtkWidget *label, const char *text)
{
    if (!label)
        return;
    char *clean = valid_utf8_dup(text ? text : "");
    gtk_label_set_text(GTK_LABEL(label), clean);
    g_free(clean);
}

static void set_details_text(GtkWidget *view, const char *text)
{
    if (!view)
        return;
    char *clean = valid_utf8_dup(text && *text ? text : "(no error output)");
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(view)), clean, -1);
    g_free(clean);
}

static GtkWidget *details_expander_new(GtkWidget **view_out)
{
    GtkWidget *expander = gtk_expander_new("Show details");
    gtk_expander_set_expanded(GTK_EXPANDER(expander), FALSE);

    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_style_context_add_class(gtk_widget_get_style_context(scroll), "details-scroll");
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_size_request(scroll, 540, 150);

    GtkWidget *view = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(view), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(view), FALSE);
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(view), TRUE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(view), GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(view), 10);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(view), 10);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(view), 8);
    gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(view), 8);
    gtk_container_add(GTK_CONTAINER(scroll), view);
    gtk_container_add(GTK_CONTAINER(expander), scroll);
    if (view_out)
        *view_out = view;
    return expander;
}

static GtkWidget *wrapped_label_new(const char *text, const char *style_class, int max_chars)
{
    GtkWidget *label = gtk_label_new(NULL);
    set_label_text(label, text);
    gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(label), TRUE);
    gtk_label_set_line_wrap_mode(GTK_LABEL(label), PANGO_WRAP_WORD_CHAR);
    if (max_chars > 0)
        gtk_label_set_max_width_chars(GTK_LABEL(label), max_chars);
    if (style_class)
        gtk_style_context_add_class(gtk_widget_get_style_context(label), style_class);
    return label;
}

static char *first_line_dup(const char *text)
{
    if (!text)
        return NULL;
    char *copy = valid_utf8_dup(text);
    char *line = copy;
    while (*line == '\n' || *line == '\r' || *line == ' ' || *line == '\t')
        line++;
    char *end = strpbrk(line, "\r\n");
    if (end)
        *end = '\0';
    g_strstrip(line);
    char *result = g_strdup(line);
    g_free(copy);
    return result;
}

static gboolean contains_any_ci(const char *text, const char *const *needles)
{
    if (!text || !*text)
        return FALSE;
    char *lower = g_ascii_strdown(text, -1);
    gboolean found = FALSE;
    for (gsize i = 0; needles[i]; i++) {
        if (strstr(lower, needles[i])) {
            found = TRUE;
            break;
        }
    }
    g_free(lower);
    return found;
}

static char *settings_display_path(void)
{
    char *dir = g_build_filename(g_get_user_config_dir(), "cloudcopy", NULL);
    char *path = g_build_filename(dir, "settings.ini", NULL);
    g_free(dir);
    return path;
}

/* ---- error mapping and port pre-flight --------------------------------- */

static char *friendly_oauth_error(const char *stderr_text, int exit_code, const char *secret)
{
    static const char *const access_denied[] = { "access_denied", "access denied", NULL };
    static const char *const invalid_client[] = { "invalid_client", NULL };
    static const char *const redirect[] = { "redirect_uri_mismatch", NULL };
    static const char *const rate_limit[] = {
        "rate_limit_exceeded", "rate limit exceeded", "rate limited", "too many requests", "429 too many", NULL
    };
    static const char *const port_busy[] = {
        "address already in use", "only one usage of each socket address", "eaddrinuse",
        "port 53682 is already in use", "bind: address already in use", NULL
    };
    static const char *const invalid_grant[] = { "invalid_grant", NULL };
    static const char *const token_expired[] = {
        "token has been expired", "token has expired", "token expired", "expired token",
        "no refresh token", "failed to refresh token", "couldn't fetch token", "cannot fetch token", NULL
    };

    char *api_msg = cc_google_api_disabled_message(stderr_text, NULL);
    if (api_msg)
        return api_msg;

    if (contains_any_ci(stderr_text, access_denied))
        return g_strdup("Google sign-in was cancelled or access was denied (access_denied). "
                        "If Google says the app is blocked, add your Google account as a test user in "
                        "Google Auth Platform, then click Retry.");
    if (contains_any_ci(stderr_text, invalid_client))
        return g_strdup("Google rejected the OAuth client (invalid_client). Make sure you created a "
                        "Desktop app client and pasted its full client ID and client secret.");
    if (contains_any_ci(stderr_text, redirect))
        return g_strdup("Google rejected the redirect URI (redirect_uri_mismatch). Make sure the OAuth "
                        "client type is Desktop app, not Web application.");
    if (contains_any_ci(stderr_text, rate_limit))
        return g_strdup("Google rate-limited the sign-in request (rate_limit_exceeded). Wait a few minutes "
                        "and try again — using your own OAuth client avoids rclone's shared-key rate limit.");
    if (contains_any_ci(stderr_text, port_busy))
        return g_strdup("Another rclone sign-in is still running (port 53682 is already in use). "
                        "Close the other sign-in window or wait for it to finish, then click Retry.");
    if (contains_any_ci(stderr_text, invalid_grant))
        return g_strdup("Google sign-in failed or expired (invalid_grant). Click Retry and sign in with "
                        "your Google account again.");
    if (contains_any_ci(stderr_text, token_expired))
        return g_strdup("The saved Google sign-in could not be refreshed. Click Retry to sign in again.");

    char *safe = cc_redact_text(stderr_text, secret);
    char *line = first_line_dup(safe);
    char *result;
    if (line && *line)
        result = g_strdup_printf("rclone could not complete Google sign-in: %s", line);
    else
        result = g_strdup_printf("rclone exited with status %d while signing in to Google. Click Retry.", exit_code);
    g_free(line);
    g_free(safe);
    return result;
}

static gboolean port_error_is_busy(const GError *error)
{
    if (!error)
        return FALSE;
    if (error->code == G_IO_ERROR_ADDRESS_IN_USE)
        return TRUE;
    static const char *const busy[] = {
        "address already in use", "only one usage of each socket address", "eaddrinuse", "in use", NULL
    };
    return contains_any_ci(error->message, busy);
}

static gboolean oauth_port_available(GError **error)
{
    GError *local = NULL;
    GSocket *sock = g_socket_new(G_SOCKET_FAMILY_IPV4, G_SOCKET_TYPE_STREAM,
                                 G_SOCKET_PROTOCOL_DEFAULT, &local);
    if (!sock) {
        if (error)
            *error = local;
        else
            g_clear_error(&local);
        return FALSE;
    }

    GInetAddress *addr = g_inet_address_new_from_string("127.0.0.1");
    GSocketAddress *sa = g_inet_socket_address_new(addr, OAUTH_CALLBACK_PORT);
    gboolean ok = g_socket_bind(sock, sa, TRUE, &local);
    if (ok)
        g_socket_close(sock, NULL);
    g_object_unref(sa);
    g_object_unref(addr);
    g_object_unref(sock);

    if (!ok) {
        if (error)
            *error = local;
        else
            g_clear_error(&local);
        return FALSE;
    }
    return TRUE;
}

static char *oauth_port_problem(const GError *error)
{
    if (port_error_is_busy(error))
        return g_strdup("Another rclone sign-in is still running (port 53682 is already in use). "
                        "Close the other sign-in window or wait for it to finish, then click Retry.");
    char *msg = valid_utf8_dup(error && error->message ? error->message : "unknown error");
    char *result = g_strdup_printf("Could not use local port 53682 for Google sign-in: %s. Click Retry to check again.", msg);
    g_free(msg);
    return result;
}

/* ---- shared JSON import chooser ---------------------------------------- */

typedef struct {
    GtkWidget *chooser;
    GtkWidget *id_entry;
    GtkWidget *secret_entry;
    GtkWidget *status_label;
    GtkWidget *error_label;
} JsonImportCtx;

static void on_json_import_response(GtkDialog *dialog, gint response, gpointer data)
{
    JsonImportCtx *ctx = data;
    if (response == GTK_RESPONSE_OK) {
        char *filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(ctx->chooser));
        if (!filename || !*filename) {
            set_label_text(ctx->error_label, "Choose the client_secret_….json file you downloaded.");
        } else {
            char *contents = NULL;
            gsize len = 0;
            GError *error = NULL;
            if (!g_file_get_contents(filename, &contents, &len, &error)) {
                char *msg = g_strdup_printf("Could not read that file: %s",
                                            error ? error->message : "unknown error");
                set_label_text(ctx->error_label, msg);
                g_free(msg);
                g_clear_error(&error);
            } else if (len > 2 * 1024 * 1024) {
                set_label_text(ctx->error_label, "That JSON file is unexpectedly large. Choose the OAuth client JSON downloaded from Google Cloud Console.");
            } else {
                char *id = NULL;
                char *secret = NULL;
                if (cc_parse_google_client_json(contents, &id, &secret, &error)) {
                    gtk_entry_set_text(GTK_ENTRY(ctx->id_entry), id);
                    gtk_entry_set_text(GTK_ENTRY(ctx->secret_entry), secret);
                    set_label_text(ctx->status_label, "Imported the client ID and secret from the JSON file.");
                    set_label_text(ctx->error_label, "");
                } else {
                    char *msg = g_strdup_printf("Could not import that file: %s",
                                                error ? error->message : "invalid JSON");
                    set_label_text(ctx->error_label, msg);
                    g_free(msg);
                    g_clear_error(&error);
                }
                g_free(id);
                g_free(secret);
            }
            g_free(contents);
            g_free(filename);
        }
    }
    gtk_widget_destroy(GTK_WIDGET(dialog));
}

static void json_import_show(GtkWindow *parent, GtkWidget *id_entry, GtkWidget *secret_entry,
                             GtkWidget *status_label, GtkWidget *error_label)
{
    JsonImportCtx *ctx = g_new0(JsonImportCtx, 1);
    ctx->id_entry = id_entry;
    ctx->secret_entry = secret_entry;
    ctx->status_label = status_label;
    ctx->error_label = error_label;

    GtkWidget *chooser = gtk_file_chooser_dialog_new("Import Google OAuth client JSON", parent,
                                                     GTK_FILE_CHOOSER_ACTION_OPEN,
                                                     "Cancel", GTK_RESPONSE_CANCEL,
                                                     "Import", GTK_RESPONSE_OK, NULL);
    ctx->chooser = chooser;
    g_object_set_data_full(G_OBJECT(chooser), "ctx", ctx, g_free);
    gtk_window_set_modal(GTK_WINDOW(chooser), TRUE);
    gtk_window_set_destroy_with_parent(GTK_WINDOW(chooser), TRUE);
    gtk_dialog_set_default_response(GTK_DIALOG(chooser), GTK_RESPONSE_OK);

    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "Google OAuth client JSON (client_secret_*.json)");
    gtk_file_filter_add_pattern(filter, "client_secret_*.json");
    gtk_file_filter_add_pattern(filter, "*.json");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(chooser), filter);
    gtk_file_chooser_set_filter(GTK_FILE_CHOOSER(chooser), filter);

    g_signal_connect(chooser, "response", G_CALLBACK(on_json_import_response), ctx);
    gtk_widget_show_all(chooser);
}

/* ---- remote name helpers ----------------------------------------------- */

gboolean cc_gdrive_type_supported(const char *type)
{
    return g_strcmp0(type, "drive") == 0 || g_strcmp0(type, "googlephotos") == 0;
}

static gboolean remote_name_exists(App *app, const char *name)
{
    if (!app || !app->remotes || !name)
        return FALSE;
    for (guint i = 0; i < app->remotes->len; i++) {
        Remote *r = g_ptr_array_index(app->remotes, i);
        if (g_strcmp0(r->name, name) == 0)
            return TRUE;
    }
    return FALSE;
}

static const char *validate_remote_name(App *app, const char *name)
{
    if (!name || !*name)
        return "Enter a name for the remote.";
    if (strchr(name, ':') || strchr(name, '/') || strchr(name, '\\'))
        return "The name cannot contain ':', '/' or '\\'.";
    if (name[0] == '-')
        return "The name cannot start with '-'.";
    for (const char *p = name; *p; p++) {
        if (g_ascii_isspace(*p))
            return "The name cannot contain spaces.";
    }
    if (remote_name_exists(app, name))
        return "A remote with this name already exists.";
    return NULL;
}

static char *suggested_remote_name(App *app, const char *type, const char *suggested)
{
    if (suggested && *suggested)
        return g_strdup(suggested);
    const char *base = g_strcmp0(type, "googlephotos") == 0 ? "gphotos" : "gdrive";
    if (!remote_name_exists(app, base))
        return g_strdup(base);
    for (guint i = 2;; i++) {
        char *candidate = g_strdup_printf("%s-%u", base, i);
        if (!remote_name_exists(app, candidate))
            return candidate;
        g_free(candidate);
    }
}

/* ---- guided add-remote wizard ------------------------------------------ */

typedef struct {
    App *app;
    char *remote_type;
    GtkWidget *dialog;
    GtkWidget *stack;
    GtkWidget *back_button;
    GtkWidget *cancel_button;
    GtkWidget *next_button;
    WizardPage page;

    GtkWidget *steps_status_label;

    GtkWidget *id_entry;
    GtkWidget *secret_entry;
    GtkWidget *remember_check;
    GtkWidget *forget_button;
    GtkWidget *cred_saved_label;
    GtkWidget *cred_import_status;
    GtkWidget *cred_error;
    gboolean has_saved_creds;
    char *client_id;
    char *client_secret;

    GtkWidget *name_entry;
    GtkWidget *name_error_label;
    GtkWidget *port_status_label;
    GtkWidget *port_retry_button;
    gboolean port_ok;

    GtkWidget *signin_stack;
    GtkWidget *signin_spinner;
    GtkWidget *signin_status_label;
    GtkWidget *signin_error_label;
    GtkWidget *signin_details_view;
    SigninState signin_state;

    GtkWidget *verify_stack;
    GtkWidget *verify_spinner;
    GtkWidget *verify_status_label;
    GtkWidget *verify_success_label;
    GtkWidget *verify_error_label;
    GtkWidget *verify_details_view;
    GtkWidget *verify_note_label;
    GtkWidget *verify_open_api_button;
    char *verify_api_url;
    gboolean verify_keep_remote;
    VerifyState verify_state;

    char *remote_name;
    RcRun *run;
    WizardRunStage run_stage;
    CleanupAfter cleanup_after;
    gboolean closing;
    gboolean cancel_requested;
    char *pending_error_message;
    char *pending_error_details;
} GdriveWizard;

static void set_widget_visible(GtkWidget *widget, gboolean visible)
{
    if (!widget)
        return;
    gtk_widget_set_no_show_all(widget, !visible);
    gtk_widget_set_visible(widget, visible);
}

static void wizard_free(GdriveWizard *ctx)
{
    if (!ctx)
        return;
    g_free(ctx->remote_type);
    g_free(ctx->client_id);
    g_free(ctx->client_secret);
    g_free(ctx->remote_name);
    g_free(ctx->pending_error_message);
    g_free(ctx->pending_error_details);
    g_free(ctx->verify_api_url);
    g_free(ctx);
}

static void refresh_port_status(GdriveWizard *ctx);

static void on_port_retry_clicked(GtkButton *button, gpointer data)
{
    (void)button;
    refresh_port_status(data);
}

static void on_open_verify_api_clicked(GtkButton *button, GdriveWizard *ctx)
{
    (void)button;
    if (!ctx || !ctx->verify_api_url || !*ctx->verify_api_url)
        return;
    GError *error = NULL;
    if (!gtk_show_uri_on_window(GTK_WINDOW(ctx->dialog), ctx->verify_api_url, GDK_CURRENT_TIME, &error)) {
        char *msg = g_strdup_printf("Could not open the browser: %s",
                                    error ? error->message : "unknown error");
        set_label_text(ctx->verify_error_label, msg);
        g_free(msg);
        g_clear_error(&error);
    }
}

static void on_open_page_clicked(GtkButton *button, GdriveWizard *ctx)
{
    const char *url = g_object_get_data(G_OBJECT(button), "url");
    if (!url)
        return;
    GError *error = NULL;
    if (!gtk_show_uri_on_window(GTK_WINDOW(ctx->dialog), url, GDK_CURRENT_TIME, &error)) {
        char *msg = g_strdup_printf("Could not open the browser: %s",
                                    error ? error->message : "unknown error");
        set_label_text(ctx->steps_status_label, msg);
        g_free(msg);
        g_clear_error(&error);
    } else {
        set_label_text(ctx->steps_status_label,
                       "Opened in your browser. Return here when you have downloaded the JSON file or copied the client ID and secret.");
    }
}

static GtkWidget *step_row_new(GdriveWizard *ctx, const char *number, const char *text, const char *url)
{
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *num = gtk_label_new(NULL);
    char *markup = g_markup_printf_escaped("<span foreground='#2563eb' weight='bold'>%s</span>", number);
    gtk_label_set_markup(GTK_LABEL(num), markup);
    g_free(markup);
    gtk_widget_set_valign(num, GTK_ALIGN_START);
    gtk_widget_set_size_request(num, 20, -1);
    gtk_label_set_xalign(GTK_LABEL(num), 0.0f);

    GtkWidget *label = wrapped_label_new(text, "dialog-message", 50);
    gtk_widget_set_hexpand(label, TRUE);

    GtkWidget *button = gtk_button_new_with_label("Open page");
    g_object_set_data(G_OBJECT(button), "url", (gpointer)url);
    gtk_widget_set_valign(button, GTK_ALIGN_START);
    g_signal_connect(button, "clicked", G_CALLBACK(on_open_page_clicked), ctx);

    gtk_box_pack_start(GTK_BOX(row), num, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), label, TRUE, TRUE, 0);
    gtk_box_pack_end(GTK_BOX(row), button, FALSE, FALSE, 0);
    return row;
}

static GtkWidget *build_why_page(void)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_box_pack_start(GTK_BOX(box), wrapped_label_new("Use your own Google OAuth key", "dialog-title", 58),
                       FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(box), wrapped_label_new(
        "rclone normally signs in with a shared Google OAuth client (oauth@rclone.com). "
        "That shared key is heavily rate-limited and Google is retiring it, so Google Drive "
        "sign-ins often fail with rate_limit_exceeded or access_denied.", "dialog-message", 60),
        FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(box), wrapped_label_new(
        "CloudCopy can help you create your own free Google OAuth client in Google Cloud Console. "
        "It takes about five minutes and only needs a web browser and a Google account. "
        "Your own client has its own quota, so it is far less likely to be rate-limited.",
        "dialog-message", 60), FALSE, FALSE, 0);

    GtkWidget *banner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 9);
    gtk_style_context_add_class(gtk_widget_get_style_context(banner), "info-banner");
    GtkWidget *icon = gtk_image_new_from_icon_name("dialog-information-symbolic", GTK_ICON_SIZE_BUTTON);
    gtk_widget_set_valign(icon, GTK_ALIGN_START);
    GtkWidget *note = wrapped_label_new(
        "You will download a JSON file containing a client ID and a client secret. "
        "Never paste your Google account password into CloudCopy — only those two OAuth client values. "
        "CloudCopy never logs your client secret.", "dialog-message", 54);
    gtk_box_pack_start(GTK_BOX(banner), icon, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(banner), note, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), banner, FALSE, FALSE, 4);

    gtk_box_pack_start(GTK_BOX(box), wrapped_label_new(
        "Click Next for the exact steps and links to open in your browser.", "dialog-note", 60),
        FALSE, FALSE, 0);
    return box;
}

static GtkWidget *build_steps_page(GdriveWizard *ctx)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_box_pack_start(GTK_BOX(box), wrapped_label_new("Create a Desktop app OAuth client", "dialog-title", 58),
                       FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), wrapped_label_new(
        "Follow these steps in your browser. Each button opens the right Google Cloud Console page "
        "in a new browser tab or window.", "dialog-subtitle", 60), FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(box),
                       step_row_new(ctx, "1", "Create or select a Google Cloud project.", "https://console.cloud.google.com/projectcreate"),
                       FALSE, FALSE, 2);
    if (g_strcmp0(ctx->remote_type, "googlephotos") == 0) {
        gtk_box_pack_start(GTK_BOX(box),
                           step_row_new(ctx, "2", "Enable the Google Photos Library API for that project.",
                                        "https://console.cloud.google.com/apis/library/photoslibrary.googleapis.com"),
                           FALSE, FALSE, 2);
    } else {
        gtk_box_pack_start(GTK_BOX(box),
                           step_row_new(ctx, "2", "Enable the Google Drive API for that project.",
                                        "https://console.cloud.google.com/apis/library/drive.googleapis.com"),
                           FALSE, FALSE, 2);
    }
    gtk_box_pack_start(GTK_BOX(box),
                       step_row_new(ctx, "3", "Open Google Auth Platform → Audience. Choose External, then add your Google account as a test user.",
                                    "https://console.cloud.google.com/auth/audience"),
                       FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(box),
                       step_row_new(ctx, "4", "Open Clients → Create client. Choose Desktop app as the application type, then download the JSON file.",
                                    "https://console.cloud.google.com/auth/clients"),
                       FALSE, FALSE, 2);

    ctx->steps_status_label = wrapped_label_new("", "dialog-note", 60);
    gtk_box_pack_start(GTK_BOX(box), ctx->steps_status_label, FALSE, FALSE, 2);

    GtkWidget *tip = wrapped_label_new(
        "If Google Auth Platform says it is not configured yet, click Get started, choose External, "
        "and complete the short consent-screen form. On the Audience page, add the Google account "
        "you will sign in with as a test user.", "dialog-note", 60);
    gtk_box_pack_start(GTK_BOX(box), tip, FALSE, FALSE, 0);
    return box;
}

static void on_import_json_clicked(GtkButton *button, GdriveWizard *ctx)
{
    (void)button;
    json_import_show(GTK_WINDOW(ctx->dialog), ctx->id_entry, ctx->secret_entry,
                     ctx->cred_import_status, ctx->cred_error);
}

static void on_forget_saved_clicked(GtkButton *button, GdriveWizard *ctx)
{
    (void)button;
    cc_settings_forget_gdrive_credentials();
    ctx->has_saved_creds = FALSE;
    gtk_widget_set_sensitive(ctx->forget_button, FALSE);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(ctx->remember_check), FALSE);
    gtk_entry_set_text(GTK_ENTRY(ctx->id_entry), "");
    gtk_entry_set_text(GTK_ENTRY(ctx->secret_entry), "");
    set_label_text(ctx->cred_saved_label, "Saved credentials forgotten.");
    set_label_text(ctx->cred_import_status, "");
    set_label_text(ctx->cred_error, "");
}

static GtkWidget *build_credentials_page(GdriveWizard *ctx)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_box_pack_start(GTK_BOX(box), wrapped_label_new("Import or paste your OAuth client", "dialog-title", 58),
                       FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), wrapped_label_new(
        "Import the JSON file downloaded from Google Cloud Console, or paste the client ID and "
        "client secret manually below.", "dialog-subtitle", 60), FALSE, FALSE, 2);

    GtkWidget *import_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *import_button = gtk_button_new_with_label("Import JSON…");
    g_signal_connect(import_button, "clicked", G_CALLBACK(on_import_json_clicked), ctx);
    ctx->cred_import_status = wrapped_label_new("No JSON file imported yet.", "dialog-note", 46);
    gtk_widget_set_hexpand(ctx->cred_import_status, TRUE);
    gtk_box_pack_start(GTK_BOX(import_row), import_button, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(import_row), ctx->cred_import_status, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), import_row, FALSE, FALSE, 4);

    GtkWidget *id_label = gtk_label_new("Client ID");
    gtk_style_context_add_class(gtk_widget_get_style_context(id_label), "field-label");
    gtk_label_set_xalign(GTK_LABEL(id_label), 0.0f);
    ctx->id_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(ctx->id_entry), "123456-abc.apps.googleusercontent.com");

    GtkWidget *secret_label = gtk_label_new("Client secret");
    gtk_style_context_add_class(gtk_widget_get_style_context(secret_label), "field-label");
    gtk_label_set_xalign(GTK_LABEL(secret_label), 0.0f);
    gtk_widget_set_margin_top(secret_label, 4);
    ctx->secret_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(ctx->secret_entry), "GOCSPX-…");
    gtk_entry_set_visibility(GTK_ENTRY(ctx->secret_entry), FALSE);
    gtk_entry_set_input_purpose(GTK_ENTRY(ctx->secret_entry), GTK_INPUT_PURPOSE_PASSWORD);

    gtk_box_pack_start(GTK_BOX(box), id_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), ctx->id_entry, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), secret_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), ctx->secret_entry, FALSE, FALSE, 0);

    ctx->remember_check = gtk_check_button_new_with_label(
        "Remember these credentials in CloudCopy settings (owner-only permissions)");
    char *path = settings_display_path();
    char *tip = g_strdup_printf("Stored in %s. On Linux/macOS the file is restricted to your user (0600).", path);
    gtk_widget_set_tooltip_text(ctx->remember_check, tip);
    g_free(tip);
    g_free(path);
    gtk_widget_set_margin_top(ctx->remember_check, 4);
    gtk_box_pack_start(GTK_BOX(box), ctx->remember_check, FALSE, FALSE, 0);

    GtkWidget *saved_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    ctx->forget_button = gtk_button_new_with_label("Forget saved credentials");
    g_signal_connect(ctx->forget_button, "clicked", G_CALLBACK(on_forget_saved_clicked), ctx);
    ctx->cred_saved_label = wrapped_label_new("No saved credentials.", "dialog-note", 38);
    gtk_widget_set_hexpand(ctx->cred_saved_label, TRUE);
    gtk_box_pack_start(GTK_BOX(saved_row), ctx->forget_button, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(saved_row), ctx->cred_saved_label, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), saved_row, FALSE, FALSE, 0);

    ctx->cred_error = wrapped_label_new("", "field-error", 60);
    gtk_box_pack_start(GTK_BOX(box), ctx->cred_error, FALSE, FALSE, 2);

    GtkWidget *note = wrapped_label_new(
        "Only the client ID and client secret belong here — never your Google password. "
        "CloudCopy passes them directly to rclone and never logs the client secret.",
        "dialog-note", 60);
    gtk_box_pack_start(GTK_BOX(box), note, FALSE, FALSE, 0);
    return box;
}

static GtkWidget *build_nameport_page(GdriveWizard *ctx)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_box_pack_start(GTK_BOX(box), wrapped_label_new("Name this remote", "dialog-title", 58),
                       FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), wrapped_label_new(
        "Choose a name for the new remote. CloudCopy checks the local sign-in callback port "
        "before starting rclone.", "dialog-subtitle", 60), FALSE, FALSE, 2);

    GtkWidget *name_label = gtk_label_new("Remote name");
    gtk_style_context_add_class(gtk_widget_get_style_context(name_label), "field-label");
    gtk_label_set_xalign(GTK_LABEL(name_label), 0.0f);
    ctx->name_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(ctx->name_entry), "e.g. my-drive");
    gtk_entry_set_activates_default(GTK_ENTRY(ctx->name_entry), TRUE);

    gtk_box_pack_start(GTK_BOX(box), name_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), ctx->name_entry, FALSE, FALSE, 0);
    ctx->name_error_label = wrapped_label_new("", "field-error", 60);
    gtk_box_pack_start(GTK_BOX(box), ctx->name_error_label, FALSE, FALSE, 0);

    GtkWidget *port_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_style_context_add_class(gtk_widget_get_style_context(port_box), "port-box");
    GtkWidget *port_title = gtk_label_new("Sign-in callback port");
    gtk_style_context_add_class(gtk_widget_get_style_context(port_title), "field-label");
    gtk_label_set_xalign(GTK_LABEL(port_title), 0.0f);
    ctx->port_status_label = wrapped_label_new("Checking port 53682…", "dialog-message", 58);
    ctx->port_retry_button = gtk_button_new_with_label("Retry");
    gtk_widget_set_halign(ctx->port_retry_button, GTK_ALIGN_START);
    g_signal_connect(ctx->port_retry_button, "clicked", G_CALLBACK(on_port_retry_clicked), ctx);
    gtk_box_pack_start(GTK_BOX(port_box), port_title, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(port_box), ctx->port_status_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(port_box), ctx->port_retry_button, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), port_box, FALSE, FALSE, 2);

    gtk_box_pack_start(GTK_BOX(box), wrapped_label_new(
        "rclone briefly listens on 127.0.0.1:53682 while Google returns the sign-in result "
        "to your browser. If another sign-in is using that port, close it and click Retry.",
        "dialog-note", 60), FALSE, FALSE, 0);
    return box;
}

static GtkWidget *build_signin_page(GdriveWizard *ctx)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_box_pack_start(GTK_BOX(box), wrapped_label_new("Sign in with Google", "dialog-title", 58),
                       FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), wrapped_label_new(
        "Finish the Google sign-in in your browser window. Keep this dialog open while rclone "
        "waits for the callback.", "dialog-subtitle", 60), FALSE, FALSE, 0);

    ctx->signin_stack = gtk_stack_new();
    gtk_widget_set_vexpand(ctx->signin_stack, TRUE);

    GtkWidget *waiting = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_margin_top(waiting, 8);
    GtkWidget *wait_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    ctx->signin_spinner = gtk_spinner_new();
    gtk_widget_set_size_request(ctx->signin_spinner, 24, 24);
    ctx->signin_status_label = gtk_label_new("Waiting for browser sign-in…");
    gtk_style_context_add_class(gtk_widget_get_style_context(ctx->signin_status_label), "gdrive-status-title");
    gtk_label_set_xalign(GTK_LABEL(ctx->signin_status_label), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(ctx->signin_status_label), TRUE);
    gtk_box_pack_start(GTK_BOX(wait_row), ctx->signin_spinner, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(wait_row), ctx->signin_status_label, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(waiting), wait_row, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(waiting), wrapped_label_new(
        "Approve access for your Google account in the browser. CloudCopy continues automatically "
        "when rclone receives the sign-in callback.", "dialog-message", 60), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(waiting), wrapped_label_new(
        "If no browser opened, wait a moment — rclone normally opens it automatically. "
        "Cancel stops the rclone process.", "dialog-note", 60), FALSE, FALSE, 0);

    GtkWidget *error_page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_top(error_page, 4);
    GtkWidget *head = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *err_icon = gtk_image_new_from_icon_name("dialog-error-symbolic", GTK_ICON_SIZE_LARGE_TOOLBAR);
    gtk_widget_set_valign(err_icon, GTK_ALIGN_START);
    GtkWidget *err_title = gtk_label_new("Sign-in failed");
    gtk_style_context_add_class(gtk_widget_get_style_context(err_title), "gdrive-status-title");
    gtk_label_set_xalign(GTK_LABEL(err_title), 0.0f);
    gtk_box_pack_start(GTK_BOX(head), err_icon, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(head), err_title, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(error_page), head, FALSE, FALSE, 0);
    ctx->signin_error_label = wrapped_label_new("", "dialog-message", 60);
    gtk_box_pack_start(GTK_BOX(error_page), ctx->signin_error_label, FALSE, FALSE, 0);
    GtkWidget *signin_details = details_expander_new(&ctx->signin_details_view);
    gtk_box_pack_start(GTK_BOX(error_page), signin_details, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(error_page), wrapped_label_new(
        "The partial rclone remote was removed. Fix the issue above, then click Retry.",
        "dialog-note", 60), FALSE, FALSE, 0);

    gtk_stack_add_named(GTK_STACK(ctx->signin_stack), waiting, "waiting");
    gtk_stack_add_named(GTK_STACK(ctx->signin_stack), error_page, "error");
    gtk_box_pack_start(GTK_BOX(box), ctx->signin_stack, TRUE, TRUE, 0);
    return box;
}

static GtkWidget *build_verify_page(GdriveWizard *ctx)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_box_pack_start(GTK_BOX(box), wrapped_label_new("Verify the connection", "dialog-title", 58),
                       FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), wrapped_label_new(
        "CloudCopy checks the new remote with rclone before handing it back to the sidebar.",
        "dialog-subtitle", 60), FALSE, FALSE, 0);

    ctx->verify_stack = gtk_stack_new();
    gtk_widget_set_vexpand(ctx->verify_stack, TRUE);

    GtkWidget *waiting = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_margin_top(waiting, 8);
    GtkWidget *wait_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    ctx->verify_spinner = gtk_spinner_new();
    gtk_widget_set_size_request(ctx->verify_spinner, 24, 24);
    ctx->verify_status_label = gtk_label_new("Verifying access…");
    gtk_style_context_add_class(gtk_widget_get_style_context(ctx->verify_status_label), "gdrive-status-title");
    gtk_label_set_xalign(GTK_LABEL(ctx->verify_status_label), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(ctx->verify_status_label), TRUE);
    gtk_box_pack_start(GTK_BOX(wait_row), ctx->verify_spinner, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(wait_row), ctx->verify_status_label, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(waiting), wait_row, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(waiting), wrapped_label_new(
        "rclone is listing the new remote to confirm your Google Drive access works.",
        "dialog-message", 60), FALSE, FALSE, 0);

    GtkWidget *success = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_top(success, 4);
    GtkWidget *ok_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *ok_icon = gtk_image_new_from_icon_name("emblem-ok-symbolic", GTK_ICON_SIZE_LARGE_TOOLBAR);
    gtk_style_context_add_class(gtk_widget_get_style_context(ok_icon), "gdrive-success-icon");
    gtk_widget_set_valign(ok_icon, GTK_ALIGN_START);
    GtkWidget *ok_title = gtk_label_new("Remote added successfully");
    gtk_style_context_add_class(gtk_widget_get_style_context(ok_title), "gdrive-status-title");
    gtk_label_set_xalign(GTK_LABEL(ok_title), 0.0f);
    gtk_box_pack_start(GTK_BOX(ok_row), ok_icon, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(ok_row), ok_title, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(success), ok_row, FALSE, FALSE, 0);
    ctx->verify_success_label = wrapped_label_new("", "dialog-message", 60);
    gtk_box_pack_start(GTK_BOX(success), ctx->verify_success_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(success), wrapped_label_new(
        "The sidebar has been refreshed. Click Done to start browsing your remote.",
        "dialog-note", 60), FALSE, FALSE, 0);

    GtkWidget *error_page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_top(error_page, 4);
    GtkWidget *err_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *err_icon = gtk_image_new_from_icon_name("dialog-error-symbolic", GTK_ICON_SIZE_LARGE_TOOLBAR);
    gtk_widget_set_valign(err_icon, GTK_ALIGN_START);
    GtkWidget *err_title = gtk_label_new("Verification failed");
    gtk_style_context_add_class(gtk_widget_get_style_context(err_title), "gdrive-status-title");
    gtk_label_set_xalign(GTK_LABEL(err_title), 0.0f);
    gtk_box_pack_start(GTK_BOX(err_row), err_icon, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(err_row), err_title, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(error_page), err_row, FALSE, FALSE, 0);
    ctx->verify_error_label = wrapped_label_new("", "dialog-message", 60);
    gtk_box_pack_start(GTK_BOX(error_page), ctx->verify_error_label, FALSE, FALSE, 0);
    ctx->verify_open_api_button = gtk_button_new_with_label("Open API page");
    gtk_widget_set_halign(ctx->verify_open_api_button, GTK_ALIGN_START);
    g_signal_connect(ctx->verify_open_api_button, "clicked", G_CALLBACK(on_open_verify_api_clicked), ctx);
    gtk_box_pack_start(GTK_BOX(error_page), ctx->verify_open_api_button, FALSE, FALSE, 0);
    GtkWidget *verify_details = details_expander_new(&ctx->verify_details_view);
    gtk_box_pack_start(GTK_BOX(error_page), verify_details, FALSE, FALSE, 0);
    ctx->verify_note_label = wrapped_label_new(
        "The new remote was removed to keep rclone's config clean. Fix the issue above, then click Retry.",
        "dialog-note", 60);
    gtk_box_pack_start(GTK_BOX(error_page), ctx->verify_note_label, FALSE, FALSE, 0);

    gtk_stack_add_named(GTK_STACK(ctx->verify_stack), waiting, "waiting");
    gtk_stack_add_named(GTK_STACK(ctx->verify_stack), success, "success");
    gtk_stack_add_named(GTK_STACK(ctx->verify_stack), error_page, "error");
    gtk_box_pack_start(GTK_BOX(box), ctx->verify_stack, TRUE, TRUE, 0);
    return box;
}

static void update_wizard_controls(GdriveWizard *ctx)
{
    gboolean back = FALSE;
    gboolean cancel = TRUE;
    gboolean next = TRUE;
    gboolean next_sensitive = TRUE;
    const char *next_label = "Next";
    const char *cancel_label = "Cancel";

    switch (ctx->page) {
    case WIZ_PAGE_WHY:
        break;
    case WIZ_PAGE_STEPS:
    case WIZ_PAGE_CREDENTIALS:
        back = TRUE;
        break;
    case WIZ_PAGE_NAMEPORT:
        back = TRUE;
        next_label = "Sign in and save";
        next_sensitive = ctx->port_ok;
        break;
    case WIZ_PAGE_SIGNIN:
        back = FALSE;
        if (ctx->run_stage == WIZ_RUN_CLEANUP) {
            cancel = FALSE;
            next = FALSE;
        } else if (ctx->signin_state == SIGNIN_WAITING) {
            cancel = TRUE;
            next = FALSE;
            next_sensitive = FALSE;
        } else {
            next_label = "Retry";
        }
        break;
    case WIZ_PAGE_VERIFY:
        back = FALSE;
        if (ctx->run_stage == WIZ_RUN_VERIFY || ctx->run_stage == WIZ_RUN_CLEANUP) {
            cancel = FALSE;
            next = FALSE;
        } else if (ctx->verify_state == VERIFY_SUCCESS) {
            cancel = FALSE;
            next_label = "Done";
        } else if (ctx->verify_state == VERIFY_ERROR) {
            cancel_label = "Close";
            next_label = "Retry";
        } else {
            cancel = FALSE;
            next = FALSE;
        }
        break;
    }

    set_widget_visible(ctx->back_button, back);
    set_widget_visible(ctx->cancel_button, cancel);
    set_widget_visible(ctx->next_button, next);
    gtk_button_set_label(GTK_BUTTON(ctx->cancel_button), cancel_label);
    gtk_button_set_label(GTK_BUTTON(ctx->next_button), next_label);
    gtk_widget_set_sensitive(ctx->next_button, next_sensitive);
    gtk_widget_set_sensitive(ctx->cancel_button, TRUE);
    gtk_widget_set_sensitive(ctx->back_button, TRUE);
    /* Only Enter-activate an explicit forward/retry/done action. Never make
     * Cancel the default while rclone is signing in or cleaning up. */
    if (next && next_sensitive)
        gtk_dialog_set_default_response(GTK_DIALOG(ctx->dialog), RESP_NEXT);
    else
        gtk_dialog_set_default_response(GTK_DIALOG(ctx->dialog), GTK_RESPONSE_NONE);
}

static void wizard_go_to_page(GdriveWizard *ctx, WizardPage page)
{
    static const char *const names[] = { "why", "steps", "credentials", "nameport", "signin", "verify" };
    ctx->page = page;
    gtk_stack_set_visible_child_name(GTK_STACK(ctx->stack), names[page]);
    if (page == WIZ_PAGE_NAMEPORT) {
        set_label_text(ctx->name_error_label, "");
        refresh_port_status(ctx);
    } else if (page == WIZ_PAGE_SIGNIN) {
        gtk_stack_set_visible_child_name(GTK_STACK(ctx->signin_stack),
                                         ctx->signin_state == SIGNIN_ERROR ? "error" : "waiting");
    } else if (page == WIZ_PAGE_VERIFY) {
        const char *v = ctx->verify_state == VERIFY_SUCCESS ? "success"
                        : ctx->verify_state == VERIFY_ERROR ? "error" : "waiting";
        gtk_stack_set_visible_child_name(GTK_STACK(ctx->verify_stack), v);
    }
    update_wizard_controls(ctx);
}

static void refresh_port_status(GdriveWizard *ctx)
{
    if (!ctx || ctx->run)
        return;
    GError *error = NULL;
    if (oauth_port_available(&error)) {
        ctx->port_ok = TRUE;
        set_label_text(ctx->port_status_label,
                       "Port 53682 is available. You can sign in now.");
        set_widget_visible(ctx->port_retry_button, FALSE);
    } else {
        ctx->port_ok = FALSE;
        char *msg = oauth_port_problem(error);
        set_label_text(ctx->port_status_label, msg);
        g_free(msg);
        set_widget_visible(ctx->port_retry_button, TRUE);
        g_clear_error(&error);
    }
    if (ctx->page == WIZ_PAGE_NAMEPORT)
        update_wizard_controls(ctx);
}

static void on_wizard_line(RcRun *run, gboolean is_stderr, const char *line, gpointer user_data)
{
    (void)run;
    (void)is_stderr;
    (void)line;
    (void)user_data;
}

static void on_wizard_exit(RcRun *run, gboolean cancelled, int exit_code, const char *stderr_text, gpointer user_data);

static void start_config_create(GdriveWizard *ctx)
{
    if (!ctx || ctx->run || !ctx->remote_name || !ctx->client_id || !ctx->client_secret)
        return;
    /* rclone 1.60 honours RCLONE_DRIVE_CLIENT_ID/CLIENT_SECRET at runtime, but
     * `config create` does not persist those env overrides, so the persistent
     * remote needs client_id/client_secret as config arguments. rclone's
     * stdout/stderr and all details shown by this dialog pass through
     * cc_redact_text() so the secret is never logged. */
    ctx->run_stage = WIZ_RUN_CREATE;
    ctx->cancel_requested = FALSE;
    ctx->verify_keep_remote = FALSE;
    g_clear_pointer(&ctx->verify_api_url, g_free);
    set_widget_visible(ctx->verify_open_api_button, FALSE);
    ctx->signin_state = SIGNIN_WAITING;
    set_label_text(ctx->signin_status_label, "Waiting for browser sign-in…");
    set_widget_visible(ctx->signin_spinner, TRUE);
    gtk_spinner_start(GTK_SPINNER(ctx->signin_spinner));
    wizard_go_to_page(ctx, WIZ_PAGE_SIGNIN);

    char *id_arg = g_strdup_printf("client_id=%s", ctx->client_id);
    char *secret_arg = g_strdup_printf("client_secret=%s", ctx->client_secret);
    const char *args[9];
    guint n = 0;
    args[n++] = "config";
    args[n++] = "create";
    args[n++] = ctx->remote_name;
    args[n++] = ctx->remote_type;
    args[n++] = id_arg;
    args[n++] = secret_arg;
    if (g_strcmp0(ctx->remote_type, "drive") == 0)
        args[n++] = "scope=drive";
    args[n] = NULL;

    ctx->run = cc_rclone_run(ctx->app, args, on_wizard_line, on_wizard_exit, ctx);
    g_free(id_arg);
    g_free(secret_arg);
}

static void start_verify(GdriveWizard *ctx)
{
    if (!ctx || ctx->run)
        return;
    ctx->run_stage = WIZ_RUN_VERIFY;
    ctx->verify_state = VERIFY_WAITING;
    set_widget_visible(ctx->verify_open_api_button, FALSE);
    char *status = g_strdup_printf("Verifying %s: …", ctx->remote_name);
    set_label_text(ctx->verify_status_label, status);
    g_free(status);
    set_widget_visible(ctx->verify_spinner, TRUE);
    gtk_spinner_start(GTK_SPINNER(ctx->verify_spinner));
    wizard_go_to_page(ctx, WIZ_PAGE_VERIFY);

    char *target = g_strdup_printf("%s:", ctx->remote_name);
    const char *args[] = { "lsd", target, NULL };
    ctx->run = cc_rclone_run(ctx->app, args, on_wizard_line, on_wizard_exit, ctx);
    g_free(target);
}

static void start_cleanup(GdriveWizard *ctx, CleanupAfter after, char *message, char *details)
{
    if (!ctx || ctx->run)
        return;
    ctx->cleanup_after = after;
    g_free(ctx->pending_error_message);
    g_free(ctx->pending_error_details);
    ctx->pending_error_message = message;
    ctx->pending_error_details = details;
    ctx->run_stage = WIZ_RUN_CLEANUP;

    if (ctx->page == WIZ_PAGE_VERIFY) {
        set_label_text(ctx->verify_status_label, "Cleaning up the failed remote…");
        set_widget_visible(ctx->verify_open_api_button, FALSE);
        gtk_stack_set_visible_child_name(GTK_STACK(ctx->verify_stack), "waiting");
        set_widget_visible(ctx->verify_spinner, TRUE);
        gtk_spinner_start(GTK_SPINNER(ctx->verify_spinner));
    } else {
        ctx->signin_state = SIGNIN_WAITING;
        set_label_text(ctx->signin_status_label, after == CLEANUP_CLOSE
                       ? "Cancelling sign-in and cleaning up…"
                       : "Cleaning up the partial remote…");
        gtk_stack_set_visible_child_name(GTK_STACK(ctx->signin_stack), "waiting");
        set_widget_visible(ctx->signin_spinner, TRUE);
        gtk_spinner_start(GTK_SPINNER(ctx->signin_spinner));
        wizard_go_to_page(ctx, WIZ_PAGE_SIGNIN);
    }
    update_wizard_controls(ctx);

    const char *args[] = { "config", "delete", ctx->remote_name ? ctx->remote_name : "", NULL };
    ctx->run = cc_rclone_run(ctx->app, args, on_wizard_line, on_wizard_exit, ctx);
}

static void on_wizard_exit(RcRun *run, gboolean cancelled, int exit_code, const char *stderr_text, gpointer user_data)
{
    GdriveWizard *ctx = user_data;
    if (ctx->run == run)
        ctx->run = NULL;
    if (ctx->closing || !ctx->dialog) {
        wizard_free(ctx);
        return;
    }

    if (ctx->run_stage == WIZ_RUN_CREATE) {
        if (cancelled) {
            start_cleanup(ctx, CLEANUP_CLOSE, NULL, NULL);
            return;
        }
        if (exit_code == 0) {
            start_verify(ctx);
            return;
        }
        char *details = cc_redact_text(stderr_text, ctx->client_secret);
        char *msg = friendly_oauth_error(stderr_text, exit_code, ctx->client_secret);
        start_cleanup(ctx, CLEANUP_SHOW_SIGNIN_ERROR, msg, details);
        return;
    }

    if (ctx->run_stage == WIZ_RUN_CLEANUP) {
        CleanupAfter after = ctx->cleanup_after;
        ctx->run_stage = WIZ_RUN_NONE;
        if (after == CLEANUP_CLOSE) {
            cc_set_status(ctx->app, "Google sign-in cancelled");
            GtkWidget *dialog = ctx->dialog;
            gtk_widget_destroy(dialog);
            return;
        }
        char *msg = ctx->pending_error_message;
        char *details = ctx->pending_error_details;
        ctx->pending_error_message = NULL;
        ctx->pending_error_details = NULL;
        if (!msg)
            msg = g_strdup("Google sign-in failed.");
        if (!details)
            details = g_strdup("");

        if (after == CLEANUP_SHOW_SIGNIN_ERROR) {
            ctx->signin_state = SIGNIN_ERROR;
            set_label_text(ctx->signin_error_label, msg);
            set_details_text(ctx->signin_details_view, details);
            gtk_spinner_stop(GTK_SPINNER(ctx->signin_spinner));
            set_widget_visible(ctx->signin_spinner, FALSE);
            wizard_go_to_page(ctx, WIZ_PAGE_SIGNIN);
        } else {
            ctx->verify_state = VERIFY_ERROR;
            ctx->verify_keep_remote = FALSE;
            set_widget_visible(ctx->verify_open_api_button, FALSE);
            set_label_text(ctx->verify_error_label, msg);
            set_details_text(ctx->verify_details_view, details);
            set_label_text(ctx->verify_note_label,
                           "The new remote was removed to keep rclone's config clean. Fix the issue above, then click Retry.");
            gtk_spinner_stop(GTK_SPINNER(ctx->verify_spinner));
            set_widget_visible(ctx->verify_spinner, FALSE);
            wizard_go_to_page(ctx, WIZ_PAGE_VERIFY);
        }
        g_free(msg);
        g_free(details);
        return;
    }

    if (ctx->run_stage == WIZ_RUN_VERIFY) {
        if (cancelled) {
            ctx->run_stage = WIZ_RUN_NONE;
            gtk_spinner_stop(GTK_SPINNER(ctx->verify_spinner));
            GtkWidget *dialog = ctx->dialog;
            gtk_widget_destroy(dialog);
            return;
        }
        if (exit_code == 0) {
            ctx->run_stage = WIZ_RUN_NONE;
            ctx->verify_state = VERIFY_SUCCESS;
            gtk_spinner_stop(GTK_SPINNER(ctx->verify_spinner));
            set_widget_visible(ctx->verify_spinner, FALSE);
            char *msg = g_strdup_printf("Remote %s: was added and verified. rclone listed the remote successfully.",
                                        ctx->remote_name);
            set_label_text(ctx->verify_success_label, msg);
            g_free(msg);
            cc_set_status(ctx->app, "Added remote %s", ctx->remote_name);
            cc_refresh_remotes(ctx->app, ctx->remote_name);
            wizard_go_to_page(ctx, WIZ_PAGE_VERIFY);
            return;
        }
        char *details = cc_redact_text(stderr_text, ctx->client_secret);
        char *api_url = NULL;
        char *api_msg = cc_google_api_disabled_message(stderr_text, &api_url);
        if (!api_msg)
            api_msg = cc_google_api_disabled_message(details, &api_url);
        if (api_msg) {
            ctx->run_stage = WIZ_RUN_NONE;
            ctx->verify_state = VERIFY_ERROR;
            ctx->verify_keep_remote = TRUE;
            g_free(ctx->verify_api_url);
            ctx->verify_api_url = api_url;
            api_url = NULL;
            set_label_text(ctx->verify_error_label, api_msg);
            set_details_text(ctx->verify_details_view, details);
            set_widget_visible(ctx->verify_open_api_button, TRUE);
            set_label_text(ctx->verify_note_label,
                           "The remote was saved with your sign-in. Enable the API, wait about a minute, then click Retry to verify again.");
            gtk_spinner_stop(GTK_SPINNER(ctx->verify_spinner));
            set_widget_visible(ctx->verify_spinner, FALSE);
            wizard_go_to_page(ctx, WIZ_PAGE_VERIFY);
            cc_refresh_remotes(ctx->app, ctx->remote_name);
            g_free(api_msg);
            g_free(api_url);
            g_free(details);
            return;
        }
        g_free(api_url);
        g_free(api_msg);
        char *msg = friendly_oauth_error(stderr_text, exit_code, ctx->client_secret);
        start_cleanup(ctx, CLEANUP_SHOW_VERIFY_ERROR, msg, details);
        return;
    }
}

static gboolean wizard_store_credentials(GdriveWizard *ctx)
{
    char *id = g_strdup(gtk_entry_get_text(GTK_ENTRY(ctx->id_entry)));
    char *secret = g_strdup(gtk_entry_get_text(GTK_ENTRY(ctx->secret_entry)));
    g_strstrip(id);
    g_strstrip(secret);

    GError *error = NULL;
    if (!cc_validate_google_credentials(id, secret, &error)) {
        set_label_text(ctx->cred_error, error ? error->message : "Check the client ID and client secret.");
        g_clear_error(&error);
        g_free(id);
        g_free(secret);
        return FALSE;
    }

    gboolean remember = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ctx->remember_check));
    if (remember) {
        if (!cc_settings_save_gdrive_credentials(id, secret)) {
            set_label_text(ctx->cred_error,
                           "Could not save credentials to CloudCopy's settings file. "
                           "Uncheck Remember to continue without saving.");
            g_free(id);
            g_free(secret);
            return FALSE;
        }
        ctx->has_saved_creds = TRUE;
        gtk_widget_set_sensitive(ctx->forget_button, TRUE);
        set_label_text(ctx->cred_saved_label, "Credentials saved with owner-only permissions.");
    } else if (ctx->has_saved_creds) {
        cc_settings_forget_gdrive_credentials();
        ctx->has_saved_creds = FALSE;
        gtk_widget_set_sensitive(ctx->forget_button, FALSE);
        set_label_text(ctx->cred_saved_label, "Saved credentials forgotten.");
    }

    set_label_text(ctx->cred_error, "");
    g_free(ctx->client_id);
    g_free(ctx->client_secret);
    ctx->client_id = id;
    ctx->client_secret = secret;
    return TRUE;
}

static gboolean wizard_validate_name(GdriveWizard *ctx)
{
    char *name = g_strdup(gtk_entry_get_text(GTK_ENTRY(ctx->name_entry)));
    g_strstrip(name);
    const char *problem = validate_remote_name(ctx->app, name);
    if (problem) {
        set_label_text(ctx->name_error_label, problem);
        g_free(name);
        return FALSE;
    }

    GError *error = NULL;
    if (!oauth_port_available(&error)) {
        ctx->port_ok = FALSE;
        char *msg = oauth_port_problem(error);
        set_label_text(ctx->port_status_label, msg);
        g_free(msg);
        set_widget_visible(ctx->port_retry_button, TRUE);
        g_clear_error(&error);
        update_wizard_controls(ctx);
        g_free(name);
        return FALSE;
    }
    ctx->port_ok = TRUE;
    set_label_text(ctx->name_error_label, "");
    g_free(ctx->remote_name);
    ctx->remote_name = name;
    return TRUE;
}

static void retry_wizard_signin(GdriveWizard *ctx)
{
    if (ctx->run)
        return;
    GError *error = NULL;
    if (!oauth_port_available(&error)) {
        char *msg = oauth_port_problem(error);
        ctx->signin_state = SIGNIN_ERROR;
        set_label_text(ctx->signin_error_label, msg);
        set_details_text(ctx->signin_details_view, "");
        g_free(msg);
        g_clear_error(&error);
        wizard_go_to_page(ctx, WIZ_PAGE_SIGNIN);
        return;
    }
    ctx->port_ok = TRUE;
    start_config_create(ctx);
}

static void request_wizard_cancel(GdriveWizard *ctx)
{
    if (!ctx || !ctx->dialog)
        return;
    if (ctx->run_stage == WIZ_RUN_CREATE && ctx->run) {
        if (ctx->cancel_requested)
            return;
        ctx->cancel_requested = TRUE;
        set_label_text(ctx->signin_status_label, "Cancelling sign-in…");
        gtk_spinner_stop(GTK_SPINNER(ctx->signin_spinner));
        set_widget_visible(ctx->back_button, FALSE);
        set_widget_visible(ctx->next_button, FALSE);
        gtk_widget_set_sensitive(ctx->cancel_button, FALSE);
        cc_rclone_cancel(ctx->run);
        return;
    }
    if (ctx->run_stage == WIZ_RUN_CLEANUP)
        return;
    gtk_widget_destroy(ctx->dialog);
}

static void on_wizard_next(GdriveWizard *ctx)
{
    switch (ctx->page) {
    case WIZ_PAGE_WHY:
        wizard_go_to_page(ctx, WIZ_PAGE_STEPS);
        break;
    case WIZ_PAGE_STEPS:
        wizard_go_to_page(ctx, WIZ_PAGE_CREDENTIALS);
        break;
    case WIZ_PAGE_CREDENTIALS:
        if (wizard_store_credentials(ctx))
            wizard_go_to_page(ctx, WIZ_PAGE_NAMEPORT);
        break;
    case WIZ_PAGE_NAMEPORT:
        if (wizard_validate_name(ctx))
            start_config_create(ctx);
        break;
    case WIZ_PAGE_SIGNIN:
        if (ctx->run_stage == WIZ_RUN_NONE && ctx->signin_state == SIGNIN_ERROR)
            retry_wizard_signin(ctx);
        break;
    case WIZ_PAGE_VERIFY:
        if (ctx->run_stage == WIZ_RUN_NONE && ctx->verify_state == VERIFY_SUCCESS) {
            GtkWidget *dialog = ctx->dialog;
            gtk_widget_destroy(dialog);
        } else if (ctx->run_stage == WIZ_RUN_NONE && ctx->verify_state == VERIFY_ERROR) {
            if (ctx->verify_keep_remote)
                start_verify(ctx);
            else
                retry_wizard_signin(ctx);
        }
        break;
    }
}

static void on_wizard_back(GdriveWizard *ctx)
{
    switch (ctx->page) {
    case WIZ_PAGE_STEPS:
        wizard_go_to_page(ctx, WIZ_PAGE_WHY);
        break;
    case WIZ_PAGE_CREDENTIALS:
        wizard_go_to_page(ctx, WIZ_PAGE_STEPS);
        break;
    case WIZ_PAGE_NAMEPORT:
        set_label_text(ctx->name_error_label, "");
        wizard_go_to_page(ctx, WIZ_PAGE_CREDENTIALS);
        break;
    default:
        break;
    }
}

static void on_wizard_response(GtkDialog *dialog, gint response, gpointer data)
{
    (void)dialog;
    GdriveWizard *ctx = data;
    if (response == RESP_BACK) {
        on_wizard_back(ctx);
    } else if (response == RESP_NEXT) {
        on_wizard_next(ctx);
    } else if (response == GTK_RESPONSE_CANCEL || response == GTK_RESPONSE_DELETE_EVENT ||
               response == GTK_RESPONSE_CLOSE) {
        request_wizard_cancel(ctx);
    }
}

static gboolean on_wizard_delete_event(GtkWidget *widget, GdkEvent *event, gpointer data)
{
    (void)widget;
    (void)event;
    GdriveWizard *ctx = data;
    if (ctx->run_stage == WIZ_RUN_CREATE && ctx->run) {
        request_wizard_cancel(ctx);
        return TRUE;
    }
    if (ctx->run_stage == WIZ_RUN_CLEANUP)
        return TRUE;
    return FALSE;
}

static void on_wizard_destroy(GtkWidget *widget, gpointer data)
{
    (void)widget;
    GdriveWizard *ctx = data;
    ctx->dialog = NULL;
    ctx->closing = TRUE;
    if (ctx->run) {
        cc_rclone_cancel(ctx->run);
    } else {
        wizard_free(ctx);
    }
}

void cc_gdrive_wizard_show(App *app, const char *type, const char *suggested_name)
{
    if (!app || !app->window || app->closing)
        return;
    if (!cc_gdrive_type_supported(type))
        type = "drive";
    if (!cc_require_rclone(app))
        return;

    GdriveWizard *ctx = g_new0(GdriveWizard, 1);
    ctx->app = app;
    ctx->remote_type = g_strdup(type);
    ctx->page = WIZ_PAGE_WHY;

    GtkWidget *dialog = gtk_dialog_new();
    ctx->dialog = dialog;
    gtk_window_set_title(GTK_WINDOW(dialog), g_strcmp0(type, "googlephotos") == 0
                         ? "Add Google Photos" : "Add Google Drive");
    gtk_window_set_transient_for(GTK_WINDOW(dialog), GTK_WINDOW(app->window));
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
    gtk_window_set_destroy_with_parent(GTK_WINDOW(dialog), TRUE);
    gtk_window_set_resizable(GTK_WINDOW(dialog), TRUE);
    gtk_window_set_default_size(GTK_WINDOW(dialog), 700, 540);
    gtk_style_context_add_class(gtk_widget_get_style_context(dialog), "form-dialog");
    gtk_style_context_add_class(gtk_widget_get_style_context(dialog), "gdrive-dialog");

    ctx->back_button = gtk_dialog_add_button(GTK_DIALOG(dialog), "Back", RESP_BACK);
    ctx->cancel_button = gtk_dialog_add_button(GTK_DIALOG(dialog), "Cancel", GTK_RESPONSE_CANCEL);
    ctx->next_button = gtk_dialog_add_button(GTK_DIALOG(dialog), "Next", RESP_NEXT);
    gtk_style_context_add_class(gtk_widget_get_style_context(ctx->next_button), "primary-button");

    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_size_request(outer, 640, -1);
    gtk_widget_set_margin_start(outer, 24);
    gtk_widget_set_margin_end(outer, 24);
    gtk_widget_set_margin_top(outer, 22);
    gtk_widget_set_margin_bottom(outer, 12);

    ctx->stack = gtk_stack_new();
    gtk_widget_set_vexpand(ctx->stack, TRUE);
    gtk_stack_add_named(GTK_STACK(ctx->stack), build_why_page(), "why");
    gtk_stack_add_named(GTK_STACK(ctx->stack), build_steps_page(ctx), "steps");
    gtk_stack_add_named(GTK_STACK(ctx->stack), build_credentials_page(ctx), "credentials");
    gtk_stack_add_named(GTK_STACK(ctx->stack), build_nameport_page(ctx), "nameport");
    gtk_stack_add_named(GTK_STACK(ctx->stack), build_signin_page(ctx), "signin");
    gtk_stack_add_named(GTK_STACK(ctx->stack), build_verify_page(ctx), "verify");
    gtk_box_pack_start(GTK_BOX(outer), ctx->stack, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(content), outer, TRUE, TRUE, 0);

    char *name = suggested_remote_name(app, type, suggested_name);
    gtk_entry_set_text(GTK_ENTRY(ctx->name_entry), name);
    g_free(name);

    char *saved_id = NULL;
    char *saved_secret = NULL;
    if (cc_settings_load_gdrive_credentials(&saved_id, &saved_secret)) {
        ctx->has_saved_creds = TRUE;
        gtk_entry_set_text(GTK_ENTRY(ctx->id_entry), saved_id);
        gtk_entry_set_text(GTK_ENTRY(ctx->secret_entry), saved_secret);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(ctx->remember_check), TRUE);
        char *path = settings_display_path();
        char *msg = g_strdup_printf("Saved credentials loaded from %s.", path);
        set_label_text(ctx->cred_saved_label, msg);
        g_free(msg);
        g_free(path);
        gtk_widget_set_sensitive(ctx->forget_button, TRUE);
    } else {
        ctx->has_saved_creds = FALSE;
        gtk_widget_set_sensitive(ctx->forget_button, FALSE);
        set_label_text(ctx->cred_saved_label, "No saved credentials.");
    }
    g_free(saved_id);
    g_free(saved_secret);

    g_signal_connect(dialog, "response", G_CALLBACK(on_wizard_response), ctx);
    g_signal_connect(dialog, "delete-event", G_CALLBACK(on_wizard_delete_event), ctx);
    g_signal_connect(dialog, "destroy", G_CALLBACK(on_wizard_destroy), ctx);

    gtk_widget_show_all(dialog);
    gtk_stack_set_visible_child_name(GTK_STACK(ctx->signin_stack), "waiting");
    gtk_stack_set_visible_child_name(GTK_STACK(ctx->verify_stack), "waiting");
    set_widget_visible(ctx->signin_spinner, FALSE);
    set_widget_visible(ctx->verify_spinner, FALSE);
    set_widget_visible(ctx->verify_open_api_button, FALSE);
    set_widget_visible(ctx->port_retry_button, FALSE);
    wizard_go_to_page(ctx, WIZ_PAGE_WHY);
}

/* ---- use-my-own-key dialog for existing remotes ------------------------ */

typedef enum {
    USEKEY_STAGE_NONE = 0,
    USEKEY_STAGE_UPDATE,
    USEKEY_STAGE_RECONNECT
} UseKeyStage;

typedef struct {
    App *app;
    GtkWidget *dialog;
    char *remote_name;
    GtkWidget *id_entry;
    GtkWidget *secret_entry;
    GtkWidget *remember_check;
    GtkWidget *forget_button;
    GtkWidget *saved_label;
    GtkWidget *import_status;
    GtkWidget *error_label;
    GtkWidget *details_view;
    GtkWidget *spinner;
    GtkWidget *status_label;
    GtkWidget *save_button;
    RcRun *run;
    UseKeyStage stage;
    gboolean closing;
    gboolean has_saved;
    char *client_id;
    char *client_secret;
} UseKeyCtx;

static void usekey_free(UseKeyCtx *ctx)
{
    if (!ctx)
        return;
    g_free(ctx->remote_name);
    g_free(ctx->client_id);
    g_free(ctx->client_secret);
    g_free(ctx);
}

static void usekey_line(RcRun *run, gboolean is_stderr, const char *line, gpointer data)
{
    (void)run;
    (void)is_stderr;
    (void)line;
    (void)data;
}

static void usekey_exit(RcRun *run, gboolean cancelled, int exit_code, const char *stderr_text, gpointer data);

static void usekey_set_busy(UseKeyCtx *ctx, gboolean busy, const char *status)
{
    gtk_widget_set_sensitive(ctx->id_entry, !busy);
    gtk_widget_set_sensitive(ctx->secret_entry, !busy);
    gtk_widget_set_sensitive(ctx->remember_check, !busy);
    gtk_widget_set_sensitive(ctx->forget_button, !busy && ctx->has_saved);
    gtk_widget_set_sensitive(ctx->save_button, !busy);
    set_label_text(ctx->status_label, status ? status : "");
    if (busy) {
        set_widget_visible(ctx->spinner, TRUE);
        gtk_spinner_start(GTK_SPINNER(ctx->spinner));
        gtk_button_set_label(GTK_BUTTON(ctx->save_button), "Working…");
    } else {
        gtk_spinner_stop(GTK_SPINNER(ctx->spinner));
        set_widget_visible(ctx->spinner, FALSE);
    }
}

static gboolean usekey_store_credentials(UseKeyCtx *ctx)
{
    char *id = g_strdup(gtk_entry_get_text(GTK_ENTRY(ctx->id_entry)));
    char *secret = g_strdup(gtk_entry_get_text(GTK_ENTRY(ctx->secret_entry)));
    g_strstrip(id);
    g_strstrip(secret);

    GError *error = NULL;
    if (!cc_validate_google_credentials(id, secret, &error)) {
        set_label_text(ctx->error_label, error ? error->message : "Check the client ID and client secret.");
        g_clear_error(&error);
        g_free(id);
        g_free(secret);
        return FALSE;
    }

    gboolean remember = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ctx->remember_check));
    if (remember) {
        if (!cc_settings_save_gdrive_credentials(id, secret)) {
            set_label_text(ctx->error_label,
                           "Could not save credentials to CloudCopy's settings file. "
                           "Uncheck Remember to continue without saving.");
            g_free(id);
            g_free(secret);
            return FALSE;
        }
        ctx->has_saved = TRUE;
        gtk_widget_set_sensitive(ctx->forget_button, TRUE);
        set_label_text(ctx->saved_label, "Credentials saved with owner-only permissions.");
    } else if (ctx->has_saved) {
        cc_settings_forget_gdrive_credentials();
        ctx->has_saved = FALSE;
        gtk_widget_set_sensitive(ctx->forget_button, FALSE);
        set_label_text(ctx->saved_label, "Saved credentials forgotten.");
    }

    set_label_text(ctx->error_label, "");
    g_free(ctx->client_id);
    g_free(ctx->client_secret);
    ctx->client_id = id;
    ctx->client_secret = secret;
    return TRUE;
}

static void start_usekey_update(UseKeyCtx *ctx)
{
    if (!ctx || ctx->run)
        return;
    ctx->stage = USEKEY_STAGE_UPDATE;
    usekey_set_busy(ctx, TRUE, "Updating the remote with your OAuth client…");
    char *id_arg = g_strdup_printf("client_id=%s", ctx->client_id);
    char *secret_arg = g_strdup_printf("client_secret=%s", ctx->client_secret);
    const char *args[] = {
        "config", "update", ctx->remote_name, id_arg, secret_arg, "config_refresh_token=false", NULL
    };
    ctx->run = cc_rclone_run(ctx->app, args, usekey_line, usekey_exit, ctx);
    g_free(id_arg);
    g_free(secret_arg);
}

static void start_usekey_reconnect(UseKeyCtx *ctx)
{
    if (!ctx || ctx->run)
        return;
    ctx->stage = USEKEY_STAGE_RECONNECT;
    usekey_set_busy(ctx, TRUE, "Waiting for browser sign-in…");
    char *target = g_strdup_printf("%s:", ctx->remote_name);
    const char *args[] = { "config", "reconnect", target, NULL };
    ctx->run = cc_rclone_run(ctx->app, args, usekey_line, usekey_exit, ctx);
    g_free(target);
}

static void usekey_show_failure(UseKeyCtx *ctx, const char *message, const char *details)
{
    ctx->stage = USEKEY_STAGE_NONE;
    usekey_set_busy(ctx, FALSE, "");
    gtk_button_set_label(GTK_BUTTON(ctx->save_button), "Retry");
    set_label_text(ctx->error_label, message);
    set_details_text(ctx->details_view, details);
    gtk_widget_set_sensitive(ctx->save_button, TRUE);
}

static void usekey_exit(RcRun *run, gboolean cancelled, int exit_code, const char *stderr_text, gpointer data)
{
    UseKeyCtx *ctx = data;
    if (ctx->run == run)
        ctx->run = NULL;
    if (ctx->closing || !ctx->dialog) {
        usekey_free(ctx);
        return;
    }
    if (cancelled) {
        usekey_show_failure(ctx, "Sign-in was cancelled.", "");
        return;
    }

    if (ctx->stage == USEKEY_STAGE_UPDATE) {
        if (exit_code != 0) {
            char *details = cc_redact_text(stderr_text, ctx->client_secret);
            char *msg = friendly_oauth_error(stderr_text, exit_code, ctx->client_secret);
            usekey_show_failure(ctx, msg, details);
            g_free(msg);
            g_free(details);
            return;
        }
        start_usekey_reconnect(ctx);
        return;
    }

    if (ctx->stage == USEKEY_STAGE_RECONNECT) {
        if (exit_code == 0) {
            cc_set_status(ctx->app, "Reconnected %s with your own Google key", ctx->remote_name);
            cc_refresh_remotes(ctx->app, ctx->remote_name);
            GtkWidget *dialog = ctx->dialog;
            gtk_widget_destroy(dialog);
            return;
        }
        char *details = cc_redact_text(stderr_text, ctx->client_secret);
        char *msg = friendly_oauth_error(stderr_text, exit_code, ctx->client_secret);
        usekey_show_failure(ctx, msg, details);
        g_free(msg);
        g_free(details);
        return;
    }
}

static void on_usekey_import_clicked(GtkButton *button, UseKeyCtx *ctx)
{
    (void)button;
    json_import_show(GTK_WINDOW(ctx->dialog), ctx->id_entry, ctx->secret_entry,
                     ctx->import_status, ctx->error_label);
}

static void on_usekey_forget_clicked(GtkButton *button, UseKeyCtx *ctx)
{
    (void)button;
    cc_settings_forget_gdrive_credentials();
    ctx->has_saved = FALSE;
    gtk_widget_set_sensitive(ctx->forget_button, FALSE);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(ctx->remember_check), FALSE);
    gtk_entry_set_text(GTK_ENTRY(ctx->id_entry), "");
    gtk_entry_set_text(GTK_ENTRY(ctx->secret_entry), "");
    set_label_text(ctx->saved_label, "Saved credentials forgotten.");
    set_label_text(ctx->import_status, "");
    set_label_text(ctx->error_label, "");
}

static void on_usekey_response(GtkDialog *dialog, gint response, gpointer data)
{
    (void)dialog;
    UseKeyCtx *ctx = data;
    if (response == GTK_RESPONSE_CANCEL || response == GTK_RESPONSE_DELETE_EVENT ||
        response == GTK_RESPONSE_CLOSE) {
        gtk_widget_destroy(ctx->dialog);
        return;
    }
    if (response != GTK_RESPONSE_OK || ctx->run)
        return;
    if (!usekey_store_credentials(ctx))
        return;

    GError *error = NULL;
    if (!oauth_port_available(&error)) {
        char *msg = oauth_port_problem(error);
        set_label_text(ctx->error_label, msg);
        set_details_text(ctx->details_view, "");
        gtk_button_set_label(GTK_BUTTON(ctx->save_button), "Retry");
        g_free(msg);
        g_clear_error(&error);
        return;
    }
    set_label_text(ctx->error_label, "");
    set_details_text(ctx->details_view, "");
    start_usekey_update(ctx);
}

static void on_usekey_destroy(GtkWidget *widget, gpointer data)
{
    (void)widget;
    UseKeyCtx *ctx = data;
    ctx->dialog = NULL;
    ctx->closing = TRUE;
    if (ctx->run) {
        cc_rclone_cancel(ctx->run);
    } else {
        usekey_free(ctx);
    }
}

void cc_gdrive_use_key_dialog_show(App *app, const char *remote_name)
{
    if (!app || !app->window || app->closing || !remote_name || !*remote_name)
        return;
    if (!cc_require_rclone(app))
        return;

    UseKeyCtx *ctx = g_new0(UseKeyCtx, 1);
    ctx->app = app;
    ctx->remote_name = g_strdup(remote_name);

    GtkWidget *dialog = gtk_dialog_new();
    ctx->dialog = dialog;
    gtk_window_set_title(GTK_WINDOW(dialog), "Use my own Google key");
    gtk_window_set_transient_for(GTK_WINDOW(dialog), GTK_WINDOW(app->window));
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
    gtk_window_set_destroy_with_parent(GTK_WINDOW(dialog), TRUE);
    gtk_window_set_resizable(GTK_WINDOW(dialog), TRUE);
    gtk_window_set_default_size(GTK_WINDOW(dialog), 640, 560);
    gtk_style_context_add_class(gtk_widget_get_style_context(dialog), "form-dialog");
    gtk_style_context_add_class(gtk_widget_get_style_context(dialog), "gdrive-dialog");

    gtk_dialog_add_button(GTK_DIALOG(dialog), "Cancel", GTK_RESPONSE_CANCEL);
    ctx->save_button = gtk_dialog_add_button(GTK_DIALOG(dialog), "Save and reconnect", GTK_RESPONSE_OK);
    gtk_style_context_add_class(gtk_widget_get_style_context(ctx->save_button), "primary-button");
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_OK);

    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_size_request(box, 580, -1);
    gtk_widget_set_margin_start(box, 24);
    gtk_widget_set_margin_end(box, 24);
    gtk_widget_set_margin_top(box, 22);
    gtk_widget_set_margin_bottom(box, 12);

    char *title_text = g_strdup_printf("Use your own Google key for %s", remote_name);
    gtk_box_pack_start(GTK_BOX(box), wrapped_label_new(title_text, "dialog-title", 58), FALSE, FALSE, 0);
    g_free(title_text);
    char *sub = g_strdup_printf(
        "CloudCopy will store your OAuth client in rclone's config for \"%s\" and then restart "
        "the sign-in using your key. Your files and existing folders are not changed.", remote_name);
    gtk_box_pack_start(GTK_BOX(box), wrapped_label_new(sub, "dialog-subtitle", 60), FALSE, FALSE, 2);
    g_free(sub);

    GtkWidget *import_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *import_button = gtk_button_new_with_label("Import JSON…");
    g_signal_connect(import_button, "clicked", G_CALLBACK(on_usekey_import_clicked), ctx);
    ctx->import_status = wrapped_label_new("No JSON file imported yet.", "dialog-note", 46);
    gtk_widget_set_hexpand(ctx->import_status, TRUE);
    gtk_box_pack_start(GTK_BOX(import_row), import_button, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(import_row), ctx->import_status, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), import_row, FALSE, FALSE, 4);

    GtkWidget *id_label = gtk_label_new("Client ID");
    gtk_style_context_add_class(gtk_widget_get_style_context(id_label), "field-label");
    gtk_label_set_xalign(GTK_LABEL(id_label), 0.0f);
    ctx->id_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(ctx->id_entry), "123456-abc.apps.googleusercontent.com");
    GtkWidget *secret_label = gtk_label_new("Client secret");
    gtk_style_context_add_class(gtk_widget_get_style_context(secret_label), "field-label");
    gtk_label_set_xalign(GTK_LABEL(secret_label), 0.0f);
    gtk_widget_set_margin_top(secret_label, 4);
    ctx->secret_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(ctx->secret_entry), "GOCSPX-…");
    gtk_entry_set_visibility(GTK_ENTRY(ctx->secret_entry), FALSE);
    gtk_entry_set_input_purpose(GTK_ENTRY(ctx->secret_entry), GTK_INPUT_PURPOSE_PASSWORD);
    gtk_box_pack_start(GTK_BOX(box), id_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), ctx->id_entry, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), secret_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), ctx->secret_entry, FALSE, FALSE, 0);

    ctx->remember_check = gtk_check_button_new_with_label(
        "Remember these credentials in CloudCopy settings (owner-only permissions)");
    char *path = settings_display_path();
    char *tip = g_strdup_printf("Stored in %s. On Linux/macOS the file is restricted to your user (0600).", path);
    gtk_widget_set_tooltip_text(ctx->remember_check, tip);
    g_free(tip);
    g_free(path);
    gtk_box_pack_start(GTK_BOX(box), ctx->remember_check, FALSE, FALSE, 0);

    GtkWidget *saved_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    ctx->forget_button = gtk_button_new_with_label("Forget saved credentials");
    g_signal_connect(ctx->forget_button, "clicked", G_CALLBACK(on_usekey_forget_clicked), ctx);
    ctx->saved_label = wrapped_label_new("No saved credentials.", "dialog-note", 38);
    gtk_widget_set_hexpand(ctx->saved_label, TRUE);
    gtk_box_pack_start(GTK_BOX(saved_row), ctx->forget_button, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(saved_row), ctx->saved_label, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), saved_row, FALSE, FALSE, 0);

    ctx->error_label = wrapped_label_new("", "field-error", 60);
    gtk_box_pack_start(GTK_BOX(box), ctx->error_label, FALSE, FALSE, 2);

    GtkWidget *details = details_expander_new(&ctx->details_view);
    gtk_box_pack_start(GTK_BOX(box), details, FALSE, FALSE, 2);

    GtkWidget *status_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    ctx->spinner = gtk_spinner_new();
    ctx->status_label = wrapped_label_new("", "dialog-subtitle", 54);
    gtk_box_pack_start(GTK_BOX(status_row), ctx->spinner, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(status_row), ctx->status_label, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), status_row, FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(content), box, TRUE, TRUE, 0);

    char *saved_id = NULL;
    char *saved_secret = NULL;
    if (cc_settings_load_gdrive_credentials(&saved_id, &saved_secret)) {
        ctx->has_saved = TRUE;
        gtk_entry_set_text(GTK_ENTRY(ctx->id_entry), saved_id);
        gtk_entry_set_text(GTK_ENTRY(ctx->secret_entry), saved_secret);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(ctx->remember_check), TRUE);
        char *p = settings_display_path();
        char *msg = g_strdup_printf("Saved credentials loaded from %s.", p);
        set_label_text(ctx->saved_label, msg);
        g_free(msg);
        g_free(p);
        gtk_widget_set_sensitive(ctx->forget_button, TRUE);
    } else {
        ctx->has_saved = FALSE;
        gtk_widget_set_sensitive(ctx->forget_button, FALSE);
    }
    g_free(saved_id);
    g_free(saved_secret);
    set_details_text(ctx->details_view, "");

    g_signal_connect(dialog, "response", G_CALLBACK(on_usekey_response), ctx);
    g_signal_connect(dialog, "destroy", G_CALLBACK(on_usekey_destroy), ctx);
    gtk_widget_show_all(dialog);
    set_widget_visible(ctx->spinner, FALSE);
    gtk_widget_grab_focus(ctx->id_entry);
}

/* ---- reconnect dialog for expired/broken listings ---------------------- */

static char *redact_with_saved_secret(const char *text)
{
    char *saved_id = NULL;
    char *saved_secret = NULL;
    if (cc_settings_load_gdrive_credentials(&saved_id, &saved_secret)) {
        char *result = cc_redact_text(text ? text : "", saved_secret);
        g_free(saved_id);
        g_free(saved_secret);
        return result;
    }
    g_free(saved_id);
    g_free(saved_secret);
    return cc_redact_text(text ? text : "", NULL);
}

typedef struct {
    App *app;
    GtkWidget *dialog;
    char *remote_name;
    GtkWidget *error_label;
    GtkWidget *spinner;
    GtkWidget *status_label;
    GtkWidget *details_view;
    GtkWidget *reconnect_button;
    RcRun *run;
    gboolean closing;
} ReconnectCtx;

static void reconnect_free(ReconnectCtx *ctx)
{
    if (!ctx)
        return;
    g_free(ctx->remote_name);
    g_free(ctx);
}

static void reconnect_line(RcRun *run, gboolean is_stderr, const char *line, gpointer data)
{
    (void)run;
    (void)is_stderr;
    (void)line;
    (void)data;
}

static void reconnect_exit(RcRun *run, gboolean cancelled, int exit_code, const char *stderr_text, gpointer data)
{
    ReconnectCtx *ctx = data;
    if (ctx->run == run)
        ctx->run = NULL;
    if (ctx->closing || !ctx->dialog) {
        reconnect_free(ctx);
        return;
    }
    gtk_spinner_stop(GTK_SPINNER(ctx->spinner));
    set_widget_visible(ctx->spinner, FALSE);
    gtk_widget_set_sensitive(ctx->reconnect_button, TRUE);

    if (cancelled) {
        gtk_button_set_label(GTK_BUTTON(ctx->reconnect_button), "Reconnect");
        set_label_text(ctx->error_label, "Sign-in was cancelled.");
        set_label_text(ctx->status_label, "");
        return;
    }
    if (exit_code == 0) {
        cc_set_status(ctx->app, "Reconnected %s", ctx->remote_name);
        cc_refresh_remotes(ctx->app, ctx->remote_name);
        GtkWidget *dialog = ctx->dialog;
        gtk_widget_destroy(dialog);
        return;
    }

    char *saved_id = NULL;
    char *saved_secret = NULL;
    cc_settings_load_gdrive_credentials(&saved_id, &saved_secret);
    char *details = cc_redact_text(stderr_text, saved_secret);
    char *msg = friendly_oauth_error(stderr_text, exit_code, saved_secret);
    g_free(saved_id);
    g_free(saved_secret);
    set_label_text(ctx->error_label, msg);
    set_details_text(ctx->details_view, details);
    set_label_text(ctx->status_label, "");
    gtk_button_set_label(GTK_BUTTON(ctx->reconnect_button), "Retry");
    g_free(msg);
    g_free(details);
}

static void on_reconnect_response(GtkDialog *dialog, gint response, gpointer data)
{
    (void)dialog;
    ReconnectCtx *ctx = data;
    if (response != GTK_RESPONSE_OK) {
        gtk_widget_destroy(ctx->dialog);
        return;
    }
    if (ctx->run)
        return;

    GError *error = NULL;
    if (!oauth_port_available(&error)) {
        char *msg = oauth_port_problem(error);
        set_label_text(ctx->error_label, msg);
        set_label_text(ctx->status_label, "");
        gtk_button_set_label(GTK_BUTTON(ctx->reconnect_button), "Retry");
        g_free(msg);
        g_clear_error(&error);
        return;
    }
    set_label_text(ctx->error_label, "");
    set_label_text(ctx->status_label, "Waiting for browser sign-in…");
    set_widget_visible(ctx->spinner, TRUE);
    gtk_spinner_start(GTK_SPINNER(ctx->spinner));
    gtk_widget_set_sensitive(ctx->reconnect_button, FALSE);
    gtk_button_set_label(GTK_BUTTON(ctx->reconnect_button), "Waiting…");

    char *target = g_strdup_printf("%s:", ctx->remote_name);
    const char *args[] = { "config", "reconnect", target, NULL };
    ctx->run = cc_rclone_run(ctx->app, args, reconnect_line, reconnect_exit, ctx);
    g_free(target);
}

static void on_reconnect_destroy(GtkWidget *widget, gpointer data)
{
    (void)widget;
    ReconnectCtx *ctx = data;
    ctx->dialog = NULL;
    ctx->closing = TRUE;
    if (ctx->run) {
        cc_rclone_cancel(ctx->run);
    } else {
        reconnect_free(ctx);
    }
}

void cc_reconnect_dialog_show(App *app, const char *remote_name, const char *message, const char *details)
{
    if (!app || !app->window || app->closing || !remote_name || !*remote_name)
        return;
    if (!cc_require_rclone(app))
        return;

    ReconnectCtx *ctx = g_new0(ReconnectCtx, 1);
    ctx->app = app;
    ctx->remote_name = g_strdup(remote_name);

    GtkWidget *dialog = gtk_dialog_new();
    ctx->dialog = dialog;
    gtk_window_set_title(GTK_WINDOW(dialog), "Reconnect remote");
    gtk_window_set_transient_for(GTK_WINDOW(dialog), GTK_WINDOW(app->window));
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
    gtk_window_set_destroy_with_parent(GTK_WINDOW(dialog), TRUE);
    gtk_window_set_resizable(GTK_WINDOW(dialog), TRUE);
    gtk_window_set_default_size(GTK_WINDOW(dialog), 640, 500);
    gtk_style_context_add_class(gtk_widget_get_style_context(dialog), "form-dialog");
    gtk_style_context_add_class(gtk_widget_get_style_context(dialog), "gdrive-dialog");

    gtk_dialog_add_button(GTK_DIALOG(dialog), "Close", GTK_RESPONSE_CLOSE);
    ctx->reconnect_button = gtk_dialog_add_button(GTK_DIALOG(dialog), "Reconnect", GTK_RESPONSE_OK);
    gtk_style_context_add_class(gtk_widget_get_style_context(ctx->reconnect_button), "primary-button");
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_OK);

    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_size_request(box, 560, -1);
    gtk_widget_set_margin_start(box, 24);
    gtk_widget_set_margin_end(box, 24);
    gtk_widget_set_margin_top(box, 22);
    gtk_widget_set_margin_bottom(box, 12);

    char *title_text = g_strdup_printf("Reconnect %s:", remote_name);
    gtk_box_pack_start(GTK_BOX(box), wrapped_label_new(title_text, "dialog-title", 56), FALSE, FALSE, 0);
    g_free(title_text);

    char *safe_message = redact_with_saved_secret(message ? message : "");
    gtk_box_pack_start(GTK_BOX(box), wrapped_label_new(
        safe_message && *safe_message ? safe_message
        : "This remote needs to sign in again before CloudCopy can list its files.",
        "dialog-message", 58), FALSE, FALSE, 0);
    g_free(safe_message);

    char *safe_details = redact_with_saved_secret(details ? details : "");
    GtkWidget *expander = details_expander_new(&ctx->details_view);
    set_details_text(ctx->details_view, safe_details);
    g_free(safe_details);
    gtk_box_pack_start(GTK_BOX(box), expander, FALSE, FALSE, 0);

    ctx->error_label = wrapped_label_new("", "field-error", 58);
    gtk_box_pack_start(GTK_BOX(box), ctx->error_label, FALSE, FALSE, 0);

    GtkWidget *status_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    ctx->spinner = gtk_spinner_new();
    ctx->status_label = wrapped_label_new("", "dialog-subtitle", 52);
    gtk_box_pack_start(GTK_BOX(status_row), ctx->spinner, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(status_row), ctx->status_label, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), status_row, FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(content), box, TRUE, TRUE, 0);

    g_signal_connect(dialog, "response", G_CALLBACK(on_reconnect_response), ctx);
    g_signal_connect(dialog, "destroy", G_CALLBACK(on_reconnect_destroy), ctx);
    gtk_widget_show_all(dialog);
    set_widget_visible(ctx->spinner, FALSE);
    gtk_widget_grab_focus(ctx->reconnect_button);
}
