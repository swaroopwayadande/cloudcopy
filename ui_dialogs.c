#include "cloudcopy.h"

#include <string.h>

static char *valid_utf8(const char *text)
{
    if (!text)
        return NULL;
    if (g_utf8_validate(text, -1, NULL))
        return g_strdup(text);
    return g_utf8_make_valid(text, -1);
}

static char *first_line_dup(const char *text)
{
    if (!text)
        return NULL;
    char *copy = valid_utf8(text);
    char *line = copy;
    while (*line == '\n' || *line == '\r' || *line == ' ' || *line == '\t')
        line++;
    char *end = strchr(line, '\n');
    if (end)
        *end = '\0';
    g_strchomp(line);
    char *result = g_strdup(line);
    g_free(copy);
    return result;
}

/* ---- About ------------------------------------------------------------- */

static void on_about_response(GtkDialog *dialog, gint response, gpointer data)
{
    (void)response;
    (void)data;
    gtk_widget_destroy(GTK_WIDGET(dialog));
}

void cc_about_dialog_show(GtkWindow *parent)
{
    GtkWidget *dialog = gtk_dialog_new_with_buttons("About CloudCopy", parent,
                                                    GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                                    "Close", GTK_RESPONSE_CLOSE, NULL);
    gtk_window_set_resizable(GTK_WINDOW(dialog), FALSE);
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_CLOSE);
    gtk_style_context_add_class(gtk_widget_get_style_context(dialog), "about-dialog");

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_size_request(box, 360, -1);
    gtk_widget_set_halign(box, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_start(box, 28);
    gtk_widget_set_margin_end(box, 28);
    gtk_widget_set_margin_top(box, 24);
    gtk_widget_set_margin_bottom(box, 12);

    GtkWidget *logo = cc_logo_new(72);
    gtk_widget_set_margin_bottom(logo, 6);
    GtkWidget *title = gtk_label_new(CC_APP_NAME);
    gtk_style_context_add_class(gtk_widget_get_style_context(title), "about-title");
    GtkWidget *version = gtk_label_new("Version " CC_VERSION);
    gtk_style_context_add_class(gtk_widget_get_style_context(version), "about-version");
    GtkWidget *text = gtk_label_new("Graphical interface for rclone, MIT licensed, not affiliated with rclone.");
    gtk_style_context_add_class(gtk_widget_get_style_context(text), "about-text");
    gtk_label_set_line_wrap(GTK_LABEL(text), TRUE);
    gtk_label_set_justify(GTK_LABEL(text), GTK_JUSTIFY_CENTER);
    gtk_label_set_max_width_chars(GTK_LABEL(text), 38);
    gtk_widget_set_margin_top(text, 8);

    gtk_box_pack_start(GTK_BOX(box), logo, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), title, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), version, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), text, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), box, TRUE, TRUE, 0);
    g_signal_connect(dialog, "response", G_CALLBACK(on_about_response), NULL);
    gtk_widget_show_all(dialog);
}

/* ---- Error ------------------------------------------------------------- */

static void on_error_response(GtkDialog *dialog, gint response, gpointer data)
{
    (void)response;
    (void)data;
    gtk_widget_destroy(GTK_WIDGET(dialog));
}

static void on_open_api_page_clicked(GtkButton *button, gpointer data)
{
    (void)data;
    const char *url = g_object_get_data(G_OBJECT(button), "url");
    if (!url || !*url)
        return;
    GtkWidget *top = gtk_widget_get_toplevel(GTK_WIDGET(button));
    if (!top || !GTK_IS_WINDOW(top))
        return;
    GError *error = NULL;
    if (!gtk_show_uri_on_window(GTK_WINDOW(top), url, GDK_CURRENT_TIME, &error)) {
        g_warning("Could not open browser: %s", error ? error->message : "unknown error");
        g_clear_error(&error);
    }
}

void cc_error_dialog_show(GtkWindow *parent, const char *title, const char *message, const char *details)
{
    GtkWidget *dialog = gtk_dialog_new_with_buttons(title ? title : "Error", parent,
                                                    GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                                    "Close", GTK_RESPONSE_CLOSE, NULL);
    gtk_window_set_resizable(GTK_WINDOW(dialog), TRUE);
    gtk_window_set_default_size(GTK_WINDOW(dialog), 560, -1);
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_CLOSE);
    gtk_style_context_add_class(gtk_widget_get_style_context(dialog), "error-dialog");

    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_margin_start(box, 20);
    gtk_widget_set_margin_end(box, 20);
    gtk_widget_set_margin_top(box, 18);
    gtk_widget_set_margin_bottom(box, 10);

    GtkWidget *head = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *icon = gtk_image_new_from_icon_name("dialog-error-symbolic", GTK_ICON_SIZE_DIALOG);
    gtk_widget_set_valign(icon, GTK_ALIGN_START);
    GtkWidget *head_text = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget *title_label = gtk_label_new(title ? title : "Something went wrong");
    gtk_style_context_add_class(gtk_widget_get_style_context(title_label), "dialog-title");
    gtk_label_set_xalign(GTK_LABEL(title_label), 0.0f);
    char *api_url = NULL;
    char *api_msg = cc_google_api_disabled_message(message, &api_url);
    if (!api_msg && details && *details)
        api_msg = cc_google_api_disabled_message(details, &api_url);
    char *redacted_msg = cc_redact_text(api_msg ? api_msg : (message ? message : ""), NULL);
    g_free(api_msg);
    char *msg_text = valid_utf8(redacted_msg);
    g_free(redacted_msg);
    GtkWidget *message_label = gtk_label_new(msg_text);
    g_free(msg_text);
    gtk_style_context_add_class(gtk_widget_get_style_context(message_label), "dialog-message");
    gtk_label_set_xalign(GTK_LABEL(message_label), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(message_label), TRUE);
    gtk_label_set_line_wrap_mode(GTK_LABEL(message_label), PANGO_WRAP_WORD_CHAR);
    gtk_label_set_max_width_chars(GTK_LABEL(message_label), 58);
    gtk_box_pack_start(GTK_BOX(head_text), title_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(head_text), message_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(head), icon, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(head), head_text, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), head, FALSE, FALSE, 0);

    if (api_url && *api_url) {
        GtkWidget *open_btn = gtk_button_new_with_label("Open API page");
        gtk_widget_set_halign(open_btn, GTK_ALIGN_START);
        g_object_set_data_full(G_OBJECT(open_btn), "url", api_url, g_free);
        api_url = NULL;
        g_signal_connect(open_btn, "clicked", G_CALLBACK(on_open_api_page_clicked), NULL);
        gtk_box_pack_start(GTK_BOX(box), open_btn, FALSE, FALSE, 0);
    }
    g_free(api_url);

    if (details && *details) {
        char *redacted = cc_redact_text(details, NULL);
        char *clean = valid_utf8(redacted);
        g_free(redacted);
        g_strchomp(clean);
        GtkWidget *label = gtk_label_new("rclone output");
        gtk_style_context_add_class(gtk_widget_get_style_context(label), "field-label");
        gtk_label_set_xalign(GTK_LABEL(label), 0.0f);

        GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
        gtk_style_context_add_class(gtk_widget_get_style_context(scroll), "details-scroll");
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
        gtk_widget_set_size_request(scroll, 500, 170);
        GtkWidget *view = gtk_text_view_new();
        gtk_text_view_set_editable(GTK_TEXT_VIEW(view), FALSE);
        gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(view), FALSE);
        gtk_text_view_set_monospace(GTK_TEXT_VIEW(view), TRUE);
        gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(view), GTK_WRAP_WORD_CHAR);
        gtk_text_view_set_left_margin(GTK_TEXT_VIEW(view), 10);
        gtk_text_view_set_right_margin(GTK_TEXT_VIEW(view), 10);
        gtk_text_view_set_top_margin(GTK_TEXT_VIEW(view), 8);
        gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(view), 8);
        gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(view)), clean, -1);
        g_free(clean);
        gtk_container_add(GTK_CONTAINER(scroll), view);
        gtk_box_pack_start(GTK_BOX(box), label, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(box), scroll, TRUE, TRUE, 0);
    }

    gtk_box_pack_start(GTK_BOX(content), box, TRUE, TRUE, 0);
    g_signal_connect(dialog, "response", G_CALLBACK(on_error_response), NULL);
    gtk_widget_show_all(dialog);
}

/* ---- Add remote -------------------------------------------------------- */

typedef struct {
    App *app;
    GtkWidget *dialog;
    GtkWidget *name_entry;
    GtkWidget *type_combo;
    GtkWidget *error_label;
    GtkWidget *status_label;
    GtkWidget *spinner;
    GtkWidget *create_button;
    RcRun *run;
    char *remote_name;
    gboolean running;
    gboolean closing;
} AddRemoteCtx;

static void add_remote_ctx_free(AddRemoteCtx *ctx)
{
    g_free(ctx->remote_name);
    g_free(ctx);
}

static void add_remote_set_running(AddRemoteCtx *ctx, gboolean running, const char *status)
{
    ctx->running = running;
    gtk_widget_set_sensitive(ctx->name_entry, !running);
    gtk_widget_set_sensitive(ctx->type_combo, !running);
    gtk_widget_set_sensitive(ctx->create_button, !running);
    gtk_label_set_text(GTK_LABEL(ctx->status_label), status ? status : "");
    if (running) {
        gtk_widget_show(ctx->spinner);
        gtk_spinner_start(GTK_SPINNER(ctx->spinner));
    } else {
        gtk_spinner_stop(GTK_SPINNER(ctx->spinner));
        gtk_widget_hide(ctx->spinner);
    }
}

static void on_add_line(RcRun *run, gboolean is_stderr, const char *line, gpointer user_data)
{
    (void)run;
    (void)is_stderr;
    (void)line;
    (void)user_data;
}

static void on_add_exit(RcRun *run, gboolean cancelled, int exit_code, const char *stderr_text, gpointer user_data)
{
    (void)run;
    AddRemoteCtx *ctx = user_data;
    ctx->run = NULL;
    if (ctx->closing || !ctx->dialog) {
        add_remote_ctx_free(ctx);
        return;
    }

    if (cancelled) {
        gtk_widget_destroy(ctx->dialog);
        return;
    }

    if (exit_code == 0) {
        cc_set_status(ctx->app, "Added remote %s", ctx->remote_name);
        cc_refresh_remotes(ctx->app, ctx->remote_name);
        gtk_widget_destroy(ctx->dialog);
        return;
    }

    add_remote_set_running(ctx, FALSE, "Could not add the remote. Check the error and try again.");
    char *msg = first_line_dup(stderr_text);
    if (!msg || !*msg) {
        g_free(msg);
        msg = g_strdup_printf("rclone exited with status %d.", exit_code);
    }
    char *details = valid_utf8(stderr_text);
    cc_error_dialog_show(GTK_WINDOW(ctx->dialog), "Could not add remote", msg, details);
    g_free(details);
    g_free(msg);
}

static void on_add_type_changed(GtkComboBox *combo, AddRemoteCtx *ctx)
{
    const char *type = gtk_combo_box_get_active_id(combo);
    gtk_button_set_label(GTK_BUTTON(ctx->create_button),
                         cc_gdrive_type_supported(type) ? "Continue" : "Sign in and save");
}

static void on_add_response(GtkDialog *dialog, gint response, gpointer user_data)
{
    AddRemoteCtx *ctx = user_data;
    if (response != GTK_RESPONSE_OK) {
        gtk_widget_destroy(GTK_WIDGET(dialog));
        return;
    }
    if (ctx->running)
        return;

    char *name = g_strdup(gtk_entry_get_text(GTK_ENTRY(ctx->name_entry)));
    g_strstrip(name);
    const char *problem = NULL;
    if (!*name) {
        problem = "Enter a name for the remote.";
    } else if (strchr(name, ':') || strchr(name, '/') || strchr(name, '\\')) {
        problem = "The name cannot contain ':', '/' or '\\'.";
    } else if (name[0] == '-') {
        problem = "The name cannot start with '-'.";
    } else {
        for (const char *p = name; *p; p++) {
            if (g_ascii_isspace(*p)) {
                problem = "The name cannot contain spaces.";
                break;
            }
        }
    }
    if (!problem && ctx->app->remotes) {
        for (guint i = 0; i < ctx->app->remotes->len; i++) {
            Remote *r = g_ptr_array_index(ctx->app->remotes, i);
            if (g_strcmp0(r->name, name) == 0) {
                problem = "A remote with this name already exists.";
                break;
            }
        }
    }
    if (problem) {
        gtk_label_set_text(GTK_LABEL(ctx->error_label), problem);
        g_free(name);
        return;
    }

    const char *type = gtk_combo_box_get_active_id(GTK_COMBO_BOX(ctx->type_combo));
    if (!type) {
        gtk_label_set_text(GTK_LABEL(ctx->error_label), "Choose a remote type.");
        g_free(name);
        return;
    }
    if (!ctx->app->rclone_path) {
        gtk_label_set_text(GTK_LABEL(ctx->error_label), "rclone was not found. Choose the rclone executable first.");
        g_free(name);
        return;
    }

    gtk_label_set_text(GTK_LABEL(ctx->error_label), "");
    if (cc_gdrive_type_supported(type)) {
        App *app = ctx->app;
        char *wizard_type = g_strdup(type);
        gtk_widget_destroy(GTK_WIDGET(dialog));
        cc_gdrive_wizard_show(app, wizard_type, name);
        g_free(wizard_type);
        g_free(name);
        return;
    }
    g_free(ctx->remote_name);
    ctx->remote_name = name;
    add_remote_set_running(ctx, TRUE, "Waiting for sign-in… finish in your browser if one opened.");
    const char *args[] = { "config", "create", ctx->remote_name, type, NULL };
    ctx->run = cc_rclone_run(ctx->app, args, on_add_line, on_add_exit, ctx);
}

static void on_add_destroy(GtkWidget *widget, gpointer user_data)
{
    (void)widget;
    AddRemoteCtx *ctx = user_data;
    if (ctx->run) {
        ctx->dialog = NULL;
        ctx->closing = TRUE;
        cc_rclone_cancel(ctx->run);
    } else {
        add_remote_ctx_free(ctx);
    }
}

void cc_add_remote_dialog_show(App *app)
{
    if (!app->rclone_path) {
        cc_require_rclone(app);
        return;
    }

    AddRemoteCtx *ctx = g_new0(AddRemoteCtx, 1);
    ctx->app = app;

    GtkWidget *dialog = gtk_dialog_new_with_buttons("Add remote", GTK_WINDOW(app->window),
                                                    GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                                    "Cancel", GTK_RESPONSE_CANCEL,
                                                    "Sign in and save", GTK_RESPONSE_OK, NULL);
    ctx->dialog = dialog;
    gtk_window_set_resizable(GTK_WINDOW(dialog), FALSE);
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_OK);
    gtk_style_context_add_class(gtk_widget_get_style_context(dialog), "form-dialog");
    ctx->create_button = gtk_dialog_get_widget_for_response(GTK_DIALOG(dialog), GTK_RESPONSE_OK);

    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_size_request(box, 430, -1);
    gtk_widget_set_margin_start(box, 22);
    gtk_widget_set_margin_end(box, 22);
    gtk_widget_set_margin_top(box, 20);
    gtk_widget_set_margin_bottom(box, 10);

    GtkWidget *title = gtk_label_new("Add a remote");
    gtk_style_context_add_class(gtk_widget_get_style_context(title), "dialog-title");
    gtk_label_set_xalign(GTK_LABEL(title), 0.0f);
    GtkWidget *subtitle = gtk_label_new("CloudCopy asks rclone to create the remote. If the provider needs an account, "
                                        "rclone opens your browser so you can sign in.");
    gtk_style_context_add_class(gtk_widget_get_style_context(subtitle), "dialog-subtitle");
    gtk_label_set_xalign(GTK_LABEL(subtitle), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(subtitle), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(subtitle), 52);
    gtk_box_pack_start(GTK_BOX(box), title, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), subtitle, FALSE, FALSE, 4);

    GtkWidget *name_label = gtk_label_new("Remote name");
    gtk_style_context_add_class(gtk_widget_get_style_context(name_label), "field-label");
    gtk_label_set_xalign(GTK_LABEL(name_label), 0.0f);
    ctx->name_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(ctx->name_entry), "e.g. my-drive");
    gtk_entry_set_activates_default(GTK_ENTRY(ctx->name_entry), TRUE);
    gtk_widget_set_margin_top(name_label, 8);
    gtk_box_pack_start(GTK_BOX(box), name_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), ctx->name_entry, FALSE, FALSE, 0);

    GtkWidget *type_label = gtk_label_new("Type");
    gtk_style_context_add_class(gtk_widget_get_style_context(type_label), "field-label");
    gtk_label_set_xalign(GTK_LABEL(type_label), 0.0f);
    gtk_widget_set_margin_top(type_label, 6);
    ctx->type_combo = gtk_combo_box_text_new();
    static const char *const types[][2] = {
        { "drive", "Google Drive" },
        { "googlephotos", "Google Photos" },
        { "s3", "Amazon S3" },
        { "onedrive", "Microsoft OneDrive" },
        { "dropbox", "Dropbox" },
        { "local", "Local folder" },
        { "webdav", "WebDAV" },
        { "sftp", "SFTP" },
        { "gcs", "Google Cloud Storage" },
        { "b2", "Backblaze B2" },
        { "azureblob", "Azure Blob Storage" },
        { "box", "Box" },
        { "pcloud", "pCloud" },
        { "mega", "MEGA" },
    };
    for (gsize i = 0; i < G_N_ELEMENTS(types); i++)
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(ctx->type_combo), types[i][0], types[i][1]);
    gtk_combo_box_set_active(GTK_COMBO_BOX(ctx->type_combo), 0);
    g_signal_connect(ctx->type_combo, "changed", G_CALLBACK(on_add_type_changed), ctx);
    on_add_type_changed(GTK_COMBO_BOX(ctx->type_combo), ctx);
    gtk_box_pack_start(GTK_BOX(box), type_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), ctx->type_combo, FALSE, FALSE, 0);

    ctx->error_label = gtk_label_new("");
    gtk_style_context_add_class(gtk_widget_get_style_context(ctx->error_label), "field-error");
    gtk_label_set_xalign(GTK_LABEL(ctx->error_label), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(ctx->error_label), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(ctx->error_label), 52);
    gtk_box_pack_start(GTK_BOX(box), ctx->error_label, FALSE, FALSE, 0);

    GtkWidget *status_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_top(status_row, 4);
    ctx->spinner = gtk_spinner_new();
    ctx->status_label = gtk_label_new("");
    gtk_style_context_add_class(gtk_widget_get_style_context(ctx->status_label), "dialog-subtitle");
    gtk_label_set_xalign(GTK_LABEL(ctx->status_label), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(ctx->status_label), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(ctx->status_label), 48);
    gtk_box_pack_start(GTK_BOX(status_row), ctx->spinner, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(status_row), ctx->status_label, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), status_row, FALSE, FALSE, 0);

    GtkWidget *note = gtk_label_new("Credentials are saved by rclone in its own config file.");
    gtk_style_context_add_class(gtk_widget_get_style_context(note), "dialog-note");
    gtk_label_set_xalign(GTK_LABEL(note), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(note), TRUE);
    gtk_box_pack_start(GTK_BOX(box), note, FALSE, FALSE, 4);

    gtk_box_pack_start(GTK_BOX(content), box, TRUE, TRUE, 0);
    g_signal_connect(dialog, "response", G_CALLBACK(on_add_response), ctx);
    g_signal_connect(dialog, "destroy", G_CALLBACK(on_add_destroy), ctx);
    gtk_widget_show_all(dialog);
    gtk_widget_hide(ctx->spinner);
    gtk_widget_grab_focus(ctx->name_entry);
}

/* ---- Sync preview ------------------------------------------------------ */

typedef struct {
    App *app;
    PreviewResult *preview;
    char *src_display;
    char *dst_display;
    char *src_arg;
    char *dst_arg;
} PreviewDialogCtx;

static void preview_dialog_ctx_free(gpointer data)
{
    PreviewDialogCtx *ctx = data;
    cc_preview_free(ctx->preview);
    g_free(ctx->src_display);
    g_free(ctx->dst_display);
    g_free(ctx->src_arg);
    g_free(ctx->dst_arg);
    g_free(ctx);
}

static void format_preview_size(gint64 size, char *buf, gsize len)
{
    if (size < 1024) {
        g_snprintf(buf, len, "%" G_GINT64_FORMAT " B", size);
        return;
    }
    static const char *const units[] = { "KB", "MB", "GB", "TB" };
    double value = (double)size;
    guint unit = 0;
    do {
        value /= 1024.0;
        unit++;
    } while (value >= 1024.0 && unit < G_N_ELEMENTS(units));
    g_snprintf(buf, len, value >= 100.0 ? "%.0f %s" : "%.1f %s", value, units[unit - 1]);
}

static void on_preview_response(GtkDialog *dialog, gint response, gpointer user_data)
{
    PreviewDialogCtx *ctx = user_data;
    if (response == GTK_RESPONSE_OK && ctx->preview && ctx->preview->items->len > 0)
        cc_start_sync(ctx->app, ctx->src_arg, ctx->dst_arg, ctx->dst_display);
    gtk_widget_destroy(GTK_WIDGET(dialog));
}

void cc_sync_preview_dialog_show(App *app, PreviewResult *preview, const char *src_display,
                                 const char *dst_display, const char *src_arg, const char *dst_arg)
{
    PreviewDialogCtx *ctx = g_new0(PreviewDialogCtx, 1);
    ctx->app = app;
    ctx->preview = preview;
    ctx->src_display = valid_utf8(src_display);
    ctx->dst_display = valid_utf8(dst_display);
    ctx->src_arg = g_strdup(src_arg);
    ctx->dst_arg = g_strdup(dst_arg);

    GtkWidget *dialog = gtk_dialog_new_with_buttons("Sync preview", GTK_WINDOW(app->window),
                                                    GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                                    "Cancel", GTK_RESPONSE_CANCEL,
                                                    "Sync now", GTK_RESPONSE_OK, NULL);
    g_object_set_data_full(G_OBJECT(dialog), "ctx", ctx, preview_dialog_ctx_free);
    gtk_window_set_default_size(GTK_WINDOW(dialog), 700, 520);
    gtk_window_set_resizable(GTK_WINDOW(dialog), TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(dialog), "preview-dialog");
    GtkWidget *ok_button = gtk_dialog_get_widget_for_response(GTK_DIALOG(dialog), GTK_RESPONSE_OK);

    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_start(box, 22);
    gtk_widget_set_margin_end(box, 22);
    gtk_widget_set_margin_top(box, 20);
    gtk_widget_set_margin_bottom(box, 10);

    GtkWidget *title = gtk_label_new("Sync preview");
    gtk_style_context_add_class(gtk_widget_get_style_context(title), "dialog-title");
    gtk_label_set_xalign(GTK_LABEL(title), 0.0f);
    char *route = g_strdup_printf("%s  →  %s", ctx->src_display ? ctx->src_display : "",
                                  ctx->dst_display ? ctx->dst_display : "");
    GtkWidget *route_label = gtk_label_new(route);
    g_free(route);
    gtk_style_context_add_class(gtk_widget_get_style_context(route_label), "dialog-subtitle");
    gtk_label_set_xalign(GTK_LABEL(route_label), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(route_label), PANGO_ELLIPSIZE_MIDDLE);
    gtk_widget_set_tooltip_text(route_label, gtk_label_get_text(GTK_LABEL(route_label)));
    gtk_box_pack_start(GTK_BOX(box), title, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), route_label, FALSE, FALSE, 0);

    GtkWidget *counts = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 26);
    gtk_widget_set_margin_top(counts, 4);
    gtk_widget_set_margin_bottom(counts, 4);
    struct {
        const char *label;
        guint value;
        const char *color;
    } stat_rows[] = {
        { "Uploads", preview->uploads, "#15803d" },
        { "Updates", preview->updates, "#1d4ed8" },
        { "Deletes", preview->deletes, preview->deletes ? "#b91c1c" : "#64748b" },
    };
    for (gsize i = 0; i < G_N_ELEMENTS(stat_rows); i++) {
        char *markup = g_strdup_printf("<span size='x-large' weight='bold' foreground='%s'>%u</span>"
                                       "  <span foreground='#475569'>%s</span>",
                                       stat_rows[i].color, stat_rows[i].value, stat_rows[i].label);
        GtkWidget *label = gtk_label_new(NULL);
        gtk_label_set_markup(GTK_LABEL(label), markup);
        g_free(markup);
        gtk_box_pack_start(GTK_BOX(counts), label, FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(box), counts, FALSE, FALSE, 0);

    if (preview->deletes > 0) {
        GtkWidget *banner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 9);
        gtk_style_context_add_class(gtk_widget_get_style_context(banner), "warning-banner");
        GtkWidget *icon = gtk_image_new_from_icon_name("dialog-warning-symbolic", GTK_ICON_SIZE_BUTTON);
        gtk_widget_set_valign(icon, GTK_ALIGN_START);
        char *escaped_dst = g_markup_escape_text(ctx->dst_display ? ctx->dst_display : "", -1);
        char *text = g_strdup_printf("<b>%u item%s will be permanently deleted</b> from %s.",
                                     preview->deletes, preview->deletes == 1 ? "" : "s", escaped_dst);
        GtkWidget *label = gtk_label_new(NULL);
        gtk_label_set_markup(GTK_LABEL(label), text);
        gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
        gtk_label_set_line_wrap(GTK_LABEL(label), TRUE);
        gtk_label_set_max_width_chars(GTK_LABEL(label), 66);
        g_free(text);
        g_free(escaped_dst);
        gtk_box_pack_start(GTK_BOX(banner), icon, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(banner), label, TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(box), banner, FALSE, FALSE, 0);
    } else if (preview->items->len == 0) {
        GtkWidget *banner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 9);
        gtk_style_context_add_class(gtk_widget_get_style_context(banner), "info-banner");
        GtkWidget *icon = gtk_image_new_from_icon_name("emblem-ok-symbolic", GTK_ICON_SIZE_BUTTON);
        GtkWidget *label = gtk_label_new("No differences found — the destination is already in sync.");
        gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
        gtk_label_set_line_wrap(GTK_LABEL(label), TRUE);
        gtk_box_pack_start(GTK_BOX(banner), icon, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(banner), label, TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(box), banner, FALSE, FALSE, 0);
    }

    if (preview->items->len > 0) {
        GtkListStore *store = gtk_list_store_new(4, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING);
        for (guint i = 0; i < preview->items->len; i++) {
            PreviewItem *item = g_ptr_array_index(preview->items, i);
            const char *kind = cc_preview_kind_label(item->kind);
            const char *color = item->kind == CC_PREVIEW_UPLOAD ? "#15803d"
                              : item->kind == CC_PREVIEW_UPDATE ? "#1d4ed8" : "#b91c1c";
            char *path = item->is_dir ? g_strdup_printf("%s/", item->path) : g_strdup(item->path);
            char size_buf[32] = "—";
            if (!item->is_dir)
                format_preview_size(item->size, size_buf, sizeof size_buf);
            gtk_list_store_insert_with_values(store, NULL, -1,
                                              0, kind, 1, color, 2, path, 3, size_buf, -1);
            g_free(path);
        }
        GtkWidget *tree = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
        g_object_unref(store);
        gtk_style_context_add_class(gtk_widget_get_style_context(tree), "preview-tree");
        gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(tree), TRUE);
        GtkTreeViewColumn *kind_col = gtk_tree_view_column_new();
        gtk_tree_view_column_set_title(kind_col, "Action");
        GtkCellRenderer *kind_r = gtk_cell_renderer_text_new();
        g_object_set(kind_r, "weight", PANGO_WEIGHT_BOLD, "ypad", 5, NULL);
        gtk_tree_view_column_pack_start(kind_col, kind_r, TRUE);
        gtk_tree_view_column_add_attribute(kind_col, kind_r, "text", 0);
        gtk_tree_view_column_add_attribute(kind_col, kind_r, "foreground", 1);
        gtk_tree_view_column_set_sizing(kind_col, GTK_TREE_VIEW_COLUMN_FIXED);
        gtk_tree_view_column_set_fixed_width(kind_col, 86);
        gtk_tree_view_append_column(GTK_TREE_VIEW(tree), kind_col);

        GtkTreeViewColumn *path_col = gtk_tree_view_column_new();
        gtk_tree_view_column_set_title(path_col, "Path");
        GtkCellRenderer *path_r = gtk_cell_renderer_text_new();
        g_object_set(path_r, "ellipsize", PANGO_ELLIPSIZE_MIDDLE, "ypad", 5, NULL);
        gtk_tree_view_column_pack_start(path_col, path_r, TRUE);
        gtk_tree_view_column_add_attribute(path_col, path_r, "text", 2);
        gtk_tree_view_column_set_expand(path_col, TRUE);
        gtk_tree_view_column_set_resizable(path_col, TRUE);
        gtk_tree_view_append_column(GTK_TREE_VIEW(tree), path_col);

        GtkTreeViewColumn *size_col = gtk_tree_view_column_new();
        gtk_tree_view_column_set_title(size_col, "Size");
        GtkCellRenderer *size_r = gtk_cell_renderer_text_new();
        g_object_set(size_r, "xalign", 1.0, "ypad", 5, "foreground", "#64748b", NULL);
        gtk_tree_view_column_pack_start(size_col, size_r, TRUE);
        gtk_tree_view_column_add_attribute(size_col, size_r, "text", 3);
        gtk_tree_view_column_set_alignment(size_col, 1.0f);
        gtk_tree_view_column_set_sizing(size_col, GTK_TREE_VIEW_COLUMN_FIXED);
        gtk_tree_view_column_set_fixed_width(size_col, 92);
        gtk_tree_view_append_column(GTK_TREE_VIEW(tree), size_col);

        GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
        gtk_style_context_add_class(gtk_widget_get_style_context(scroll), "preview-scroll");
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
        gtk_widget_set_vexpand(scroll, TRUE);
        gtk_widget_set_size_request(scroll, 640, 240);
        gtk_container_add(GTK_CONTAINER(scroll), tree);
        gtk_box_pack_start(GTK_BOX(box), scroll, TRUE, TRUE, 0);
    }

    gtk_box_pack_start(GTK_BOX(content), box, TRUE, TRUE, 0);

    if (preview->items->len == 0) {
        gtk_widget_set_sensitive(ok_button, FALSE);
        gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_CANCEL);
    } else {
        gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_OK);
        if (preview->deletes > 0)
            gtk_style_context_add_class(gtk_widget_get_style_context(ok_button), "destructive-button");
    }

    g_signal_connect(dialog, "response", G_CALLBACK(on_preview_response), ctx);
    gtk_widget_show_all(dialog);
}

/* ---- New folder -------------------------------------------------------- */

typedef struct {
    CcNameCallback on_ok;
    gpointer user_data;
    GDestroyNotify destroy;
    GtkWidget *entry;
    GtkWidget *error_label;
} NewFolderCtx;

static void on_new_folder_response(GtkDialog *dialog, gint response, gpointer user_data)
{
    NewFolderCtx *ctx = user_data;
    if (response != GTK_RESPONSE_OK) {
        gtk_widget_destroy(GTK_WIDGET(dialog));
        return;
    }
    char *name = g_strdup(gtk_entry_get_text(GTK_ENTRY(ctx->entry)));
    g_strstrip(name);
    if (!*name) {
        gtk_label_set_text(GTK_LABEL(ctx->error_label), "Enter a folder name.");
        g_free(name);
        return;
    }
    if (strchr(name, '/') || strchr(name, '\\')) {
        gtk_label_set_text(GTK_LABEL(ctx->error_label), "Folder names cannot contain '/' or '\\'.");
        g_free(name);
        return;
    }
    if (g_strcmp0(name, ".") == 0 || g_strcmp0(name, "..") == 0) {
        gtk_label_set_text(GTK_LABEL(ctx->error_label), "That name is reserved. Choose another name.");
        g_free(name);
        return;
    }
    if (ctx->on_ok)
        ctx->on_ok(name, ctx->user_data);
    g_free(name);
    gtk_widget_destroy(GTK_WIDGET(dialog));
}

void cc_new_folder_dialog_show(GtkWindow *parent, const char *location, CcNameCallback on_ok,
                               gpointer user_data, GDestroyNotify destroy)
{
    NewFolderCtx *ctx = g_new0(NewFolderCtx, 1);
    ctx->on_ok = on_ok;
    ctx->user_data = user_data;
    ctx->destroy = destroy;

    GtkWidget *dialog = gtk_dialog_new_with_buttons("New folder", parent,
                                                    GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                                    "Cancel", GTK_RESPONSE_CANCEL,
                                                    "Create folder", GTK_RESPONSE_OK, NULL);
    g_object_set_data_full(G_OBJECT(dialog), "ctx", ctx, g_free);
    if (destroy)
        g_object_set_data_full(G_OBJECT(dialog), "user-data", user_data, destroy);
    gtk_window_set_resizable(GTK_WINDOW(dialog), FALSE);
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_OK);
    gtk_style_context_add_class(gtk_widget_get_style_context(dialog), "form-dialog");

    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_size_request(box, 400, -1);
    gtk_widget_set_margin_start(box, 22);
    gtk_widget_set_margin_end(box, 22);
    gtk_widget_set_margin_top(box, 20);
    gtk_widget_set_margin_bottom(box, 10);

    GtkWidget *title = gtk_label_new("New folder");
    gtk_style_context_add_class(gtk_widget_get_style_context(title), "dialog-title");
    gtk_label_set_xalign(GTK_LABEL(title), 0.0f);
    char *loc = valid_utf8(location ? location : "");
    char *sub = g_strdup_printf("Create a folder in %s", loc);
    g_free(loc);
    GtkWidget *subtitle = gtk_label_new(sub);
    g_free(sub);
    gtk_style_context_add_class(gtk_widget_get_style_context(subtitle), "dialog-subtitle");
    gtk_label_set_xalign(GTK_LABEL(subtitle), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(subtitle), PANGO_ELLIPSIZE_MIDDLE);
    gtk_widget_set_tooltip_text(subtitle, gtk_label_get_text(GTK_LABEL(subtitle)));

    GtkWidget *label = gtk_label_new("Folder name");
    gtk_style_context_add_class(gtk_widget_get_style_context(label), "field-label");
    gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
    gtk_widget_set_margin_top(label, 6);
    ctx->entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(ctx->entry), "e.g. Reports");
    gtk_entry_set_activates_default(GTK_ENTRY(ctx->entry), TRUE);
    ctx->error_label = gtk_label_new("");
    gtk_style_context_add_class(gtk_widget_get_style_context(ctx->error_label), "field-error");
    gtk_label_set_xalign(GTK_LABEL(ctx->error_label), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(ctx->error_label), TRUE);

    gtk_box_pack_start(GTK_BOX(box), title, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), subtitle, FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(box), label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), ctx->entry, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), ctx->error_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(content), box, TRUE, TRUE, 0);

    g_signal_connect(dialog, "response", G_CALLBACK(on_new_folder_response), ctx);
    gtk_widget_show_all(dialog);
    gtk_widget_grab_focus(ctx->entry);
}

/* ---- Delete confirmation ----------------------------------------------- */

typedef struct {
    CcConfirmCallback on_confirm;
    gpointer user_data;
    GDestroyNotify destroy;
} DeleteConfirmCtx;

static void on_delete_response(GtkDialog *dialog, gint response, gpointer user_data)
{
    DeleteConfirmCtx *ctx = user_data;
    if (response == GTK_RESPONSE_OK && ctx->on_confirm)
        ctx->on_confirm(ctx->user_data);
    gtk_widget_destroy(GTK_WIDGET(dialog));
}

void cc_delete_confirm_show(GtkWindow *parent, const char *location, const char *const *names, guint n_names,
                            guint dirs, guint files, CcConfirmCallback on_confirm, gpointer user_data,
                            GDestroyNotify destroy)
{
    DeleteConfirmCtx *ctx = g_new0(DeleteConfirmCtx, 1);
    ctx->on_confirm = on_confirm;
    ctx->user_data = user_data;
    ctx->destroy = destroy;

    GtkWidget *dialog = gtk_dialog_new_with_buttons("Confirm delete", parent,
                                                    GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                                    "Cancel", GTK_RESPONSE_CANCEL,
                                                    "Delete", GTK_RESPONSE_OK, NULL);
    g_object_set_data_full(G_OBJECT(dialog), "ctx", ctx, g_free);
    if (destroy)
        g_object_set_data_full(G_OBJECT(dialog), "user-data", user_data, destroy);
    gtk_window_set_resizable(GTK_WINDOW(dialog), FALSE);
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_CANCEL);
    gtk_style_context_add_class(gtk_widget_get_style_context(dialog), "form-dialog");
    GtkWidget *delete_button = gtk_dialog_get_widget_for_response(GTK_DIALOG(dialog), GTK_RESPONSE_OK);
    gtk_style_context_add_class(gtk_widget_get_style_context(delete_button), "destructive-button");

    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_size_request(box, 430, -1);
    gtk_widget_set_margin_start(box, 22);
    gtk_widget_set_margin_end(box, 22);
    gtk_widget_set_margin_top(box, 20);
    gtk_widget_set_margin_bottom(box, 10);

    char *headline;
    if (n_names == 1 && dirs == 1)
        headline = g_strdup("Delete this folder?");
    else if (n_names == 1)
        headline = g_strdup("Delete this file?");
    else
        headline = g_strdup_printf("Delete %u items?", n_names);
    GtkWidget *title = gtk_label_new(headline);
    g_free(headline);
    gtk_style_context_add_class(gtk_widget_get_style_context(title), "dialog-title");
    gtk_label_set_xalign(GTK_LABEL(title), 0.0f);

    char *loc = valid_utf8(location ? location : "");
    char *sub_text = g_strdup_printf("Permanently delete %u folder%s and %u file%s from %s. This cannot be undone.",
                                     dirs, dirs == 1 ? "" : "s", files, files == 1 ? "" : "s", loc);
    g_free(loc);
    GtkWidget *subtitle = gtk_label_new(sub_text);
    g_free(sub_text);
    gtk_style_context_add_class(gtk_widget_get_style_context(subtitle), "dialog-subtitle");
    gtk_label_set_xalign(GTK_LABEL(subtitle), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(subtitle), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(subtitle), 52);

    GtkWidget *banner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 9);
    gtk_style_context_add_class(gtk_widget_get_style_context(banner), "warning-banner");
    GtkWidget *icon = gtk_image_new_from_icon_name("dialog-warning-symbolic", GTK_ICON_SIZE_BUTTON);
    gtk_widget_set_valign(icon, GTK_ALIGN_START);
    GtkWidget *warn = gtk_label_new("This action cannot be undone.");
    gtk_label_set_xalign(GTK_LABEL(warn), 0.0f);
    gtk_box_pack_start(GTK_BOX(banner), icon, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(banner), warn, TRUE, TRUE, 0);

    gtk_box_pack_start(GTK_BOX(box), title, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), subtitle, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), banner, FALSE, FALSE, 6);

    if (n_names > 0) {
        GString *list = g_string_new(NULL);
        guint limit = MIN(n_names, 12u);
        for (guint i = 0; i < limit; i++) {
            char *valid = valid_utf8(names[i] ? names[i] : "");
            g_string_append(list, valid);
            g_free(valid);
            if (i + 1 < limit || n_names > limit)
                g_string_append_c(list, '\n');
        }
        if (n_names > limit)
            g_string_append_printf(list, "… and %u more", n_names - limit);
        GtkWidget *list_label = gtk_label_new(list->str);
        g_string_free(list, TRUE);
        gtk_style_context_add_class(gtk_widget_get_style_context(list_label), "delete-list");
        gtk_label_set_xalign(GTK_LABEL(list_label), 0.0f);
        gtk_label_set_ellipsize(GTK_LABEL(list_label), PANGO_ELLIPSIZE_MIDDLE);
        gtk_label_set_line_wrap(GTK_LABEL(list_label), TRUE);
        gtk_label_set_line_wrap_mode(GTK_LABEL(list_label), PANGO_WRAP_WORD_CHAR);
        gtk_label_set_max_width_chars(GTK_LABEL(list_label), 56);
        gtk_box_pack_start(GTK_BOX(box), list_label, FALSE, FALSE, 0);
    }

    gtk_box_pack_start(GTK_BOX(content), box, TRUE, TRUE, 0);
    g_signal_connect(dialog, "response", G_CALLBACK(on_delete_response), ctx);
    gtk_widget_show_all(dialog);
}

/* ---- rclone picker ----------------------------------------------------- */

typedef struct {
    CcPathCallback on_done;
    gpointer user_data;
    GtkWidget *chooser;
    GtkWidget *error_label;
    gboolean done;
} PickerCtx;

static void picker_ctx_free(gpointer data)
{
    PickerCtx *ctx = data;
    if (!ctx->done && ctx->on_done) {
        ctx->done = TRUE;
        ctx->on_done(NULL, ctx->user_data);
    }
    g_free(ctx);
}

static void on_picker_response(GtkDialog *dialog, gint response, gpointer user_data)
{
    PickerCtx *ctx = user_data;
    if (response != GTK_RESPONSE_OK) {
        gtk_widget_destroy(GTK_WIDGET(dialog));
        return;
    }
    char *filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(ctx->chooser));
    if (!filename || !*filename) {
        gtk_label_set_text(GTK_LABEL(ctx->error_label), "Choose the rclone executable.");
        g_free(filename);
        return;
    }
    if (g_file_test(filename, G_FILE_TEST_IS_DIR) || !g_file_test(filename, G_FILE_TEST_IS_EXECUTABLE)) {
        gtk_label_set_text(GTK_LABEL(ctx->error_label), "That file is not executable. Choose the rclone binary.");
        g_free(filename);
        return;
    }
    if (!ctx->done) {
        ctx->done = TRUE;
        if (ctx->on_done)
            ctx->on_done(filename, ctx->user_data);
    }
    g_free(filename);
    gtk_widget_destroy(GTK_WIDGET(dialog));
}

void cc_rclone_picker_show(GtkWindow *parent, CcPathCallback on_done, gpointer user_data)
{
    PickerCtx *ctx = g_new0(PickerCtx, 1);
    ctx->on_done = on_done;
    ctx->user_data = user_data;

    GtkWidget *dialog = gtk_dialog_new_with_buttons("Locate rclone", parent,
                                                    GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                                    "Cancel", GTK_RESPONSE_CANCEL,
                                                    "Use this file", GTK_RESPONSE_OK, NULL);
    g_object_set_data_full(G_OBJECT(dialog), "ctx", ctx, picker_ctx_free);
    gtk_window_set_default_size(GTK_WINDOW(dialog), 680, 520);
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_OK);
    gtk_style_context_add_class(gtk_widget_get_style_context(dialog), "form-dialog");

    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_start(box, 18);
    gtk_widget_set_margin_end(box, 18);
    gtk_widget_set_margin_top(box, 16);
    gtk_widget_set_margin_bottom(box, 8);

    GtkWidget *title = gtk_label_new("Locate the rclone executable");
    gtk_style_context_add_class(gtk_widget_get_style_context(title), "dialog-title");
    gtk_label_set_xalign(GTK_LABEL(title), 0.0f);
    GtkWidget *subtitle = gtk_label_new("CloudCopy could not find rclone on your PATH. Install rclone and make sure it is on "
                                        "PATH, or choose the rclone binary below. The choice is remembered.");
    gtk_style_context_add_class(gtk_widget_get_style_context(subtitle), "dialog-subtitle");
    gtk_label_set_xalign(GTK_LABEL(subtitle), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(subtitle), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(subtitle), 76);

    ctx->chooser = gtk_file_chooser_widget_new(GTK_FILE_CHOOSER_ACTION_OPEN);
    gtk_widget_set_vexpand(ctx->chooser, TRUE);
    ctx->error_label = gtk_label_new("");
    gtk_style_context_add_class(gtk_widget_get_style_context(ctx->error_label), "field-error");
    gtk_label_set_xalign(GTK_LABEL(ctx->error_label), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(ctx->error_label), TRUE);

    gtk_box_pack_start(GTK_BOX(box), title, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), subtitle, FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(box), ctx->chooser, TRUE, TRUE, 4);
    gtk_box_pack_start(GTK_BOX(box), ctx->error_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(content), box, TRUE, TRUE, 0);

    g_signal_connect(dialog, "response", G_CALLBACK(on_picker_response), ctx);
    gtk_widget_show_all(dialog);
}
