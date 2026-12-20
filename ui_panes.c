#include "cloudcopy.h"

#include <string.h>

enum {
    COL_ICON,
    COL_NAME,
    COL_SIZE,
    COL_MTIME,
    COL_ENTRY,
    N_COLS
};

/* ---- formatting helpers ------------------------------------------------ */

static void format_size(gint64 size, char *buf, gsize len)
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
    if (value >= 100.0)
        g_snprintf(buf, len, "%.0f %s", value, units[unit - 1]);
    else
        g_snprintf(buf, len, "%.1f %s", value, units[unit - 1]);
}

static char *format_mtime(gint64 mtime)
{
    if (mtime <= 0)
        return g_strdup("—");
    GDateTime *dt = g_date_time_new_from_unix_local(mtime);
    if (!dt)
        return g_strdup("—");

    GDateTime *now = g_date_time_new_now_local();
    GDateTime *today = g_date_time_new_local(g_date_time_get_year(now),
                                             g_date_time_get_month(now),
                                             g_date_time_get_day_of_month(now),
                                             0, 0, 0);
    GDateTime *yday = g_date_time_add_days(today, -1);
    char *out;

    if (g_date_time_compare(dt, today) >= 0)
        out = g_date_time_format(dt, "Today, %H:%M");
    else if (g_date_time_compare(dt, yday) >= 0)
        out = g_date_time_format(dt, "Yesterday, %H:%M");
    else if (g_date_time_get_year(dt) == g_date_time_get_year(now))
        out = g_date_time_format(dt, "%b %d, %H:%M");
    else
        out = g_date_time_format(dt, "%b %d, %Y");

    g_date_time_unref(dt);
    g_date_time_unref(now);
    g_date_time_unref(today);
    g_date_time_unref(yday);
    return out ? out : g_strdup("—");
}

static const char *file_icon_name(const char *name)
{
    const char *dot = strrchr(name, '.');
    if (!dot)
        return "text-x-generic";
    dot++;

    static const char *const image[] = { "png", "jpg", "jpeg", "gif", "webp", "svg", "bmp", NULL };
    static const char *const docs[] = { "pdf", "doc", "docx", "odt", "rtf", NULL };
    static const char *const sheets[] = { "xls", "xlsx", "ods", "csv", NULL };
    static const char *const slides[] = { "ppt", "pptx", "odp", NULL };
    static const char *const packs[] = { "zip", "tar", "gz", "bz2", "xz", "zst", "7z", "rar", "deb", "exe", "msi", "iso", NULL };
    static const char *const media[] = { "mp4", "mkv", "mov", "webm", "mp3", "flac", "wav", "ogg", NULL };

    const char *const *lists[] = { image, docs, sheets, slides, packs, media };
    const char *const icons[] = {
        "image-x-generic", "x-office-document", "x-office-spreadsheet",
        "x-office-presentation", "package-x-generic", "video-x-generic"
    };

    for (gsize i = 0; i < G_N_ELEMENTS(lists); i++) {
        for (gsize j = 0; lists[i][j]; j++) {
            if (g_ascii_strcasecmp(dot, lists[i][j]) == 0)
                return icons[i];
        }
    }
    return "text-x-generic";
}

static GdkPixbuf *load_icon(const FileEntry *e)
{
    GtkIconTheme *theme = gtk_icon_theme_get_default();
    const char *name = e->is_dir ? "folder" : file_icon_name(e->name);
    GError *error = NULL;
    GdkPixbuf *pix = gtk_icon_theme_load_icon(theme, name, 16, GTK_ICON_LOOKUP_FORCE_SIZE, &error);
    if (!pix) {
        g_clear_error(&error);
        pix = gtk_icon_theme_load_icon(theme, e->is_dir ? "folder" : "text-x-generic",
                                       16, GTK_ICON_LOOKUP_FORCE_SIZE, NULL);
    }
    return pix;
}

static gint compare_entries(gconstpointer a, gconstpointer b)
{
    const FileEntry *x = *(FileEntry * const *)a;
    const FileEntry *y = *(FileEntry * const *)b;
    if (x->is_dir != y->is_dir)
        return x->is_dir ? -1 : 1;
    return g_utf8_collate(x->name, y->name);
}

/* ---- paths ------------------------------------------------------------- */

static char *clean_remote_path(const char *path)
{
    GString *out = g_string_new(NULL);
    if (path) {
        char *copy = g_strdup(path);
        for (char *p = copy; *p; p++) {
            if (*p == '\\')
                *p = '/';
        }
        const char *scan = copy;
        while (*scan == '/')
            scan++;
        gboolean absolute = scan != copy;
        char **parts = g_strsplit(scan, "/", -1);
        for (guint i = 0; parts[i]; i++) {
            if (!*parts[i] || g_strcmp0(parts[i], ".") == 0)
                continue;
            if (g_strcmp0(parts[i], "..") == 0) {
                char *slash = strrchr(out->str, '/');
                if (slash)
                    g_string_truncate(out, (gsize)(slash - out->str));
                else
                    g_string_truncate(out, 0);
                continue;
            }
            if (out->len)
                g_string_append_c(out, '/');
            g_string_append(out, parts[i]);
        }
        g_strfreev(parts);
        g_free(copy);
        if (absolute)
            g_string_prepend_c(out, '/');
    }
    return g_string_free(out, FALSE);
}

static gboolean pane_at_root(Pane *pane)
{
    if (!pane->is_local)
        return !pane->path || !*pane->path || g_strcmp0(pane->path, "/") == 0;
    if (!pane->path || !*pane->path)
        return TRUE;
    char *parent = g_path_get_dirname(pane->path);
    gboolean at_root = g_strcmp0(parent, pane->path) == 0;
    g_free(parent);
    return at_root;
}

char *cc_pane_display_path(Pane *pane)
{
    if (pane->is_local)
        return g_strdup(pane->path ? pane->path : "");
    if (!pane->remote)
        return g_strdup("");
    if (!pane->path || !*pane->path)
        return g_strdup_printf("%s:", pane->remote);
    return g_strdup_printf("%s:%s", pane->remote, pane->path);
}

char *cc_pane_join(Pane *pane, const char *name)
{
    if (pane->is_local) {
        const char *base = (pane->path && *pane->path) ? pane->path : g_get_home_dir();
        return g_build_filename(base, name, NULL);
    }
    if (!pane->path || !*pane->path)
        return g_strdup(name);
    if (g_strcmp0(pane->path, "/") == 0)
        return g_strdup_printf("/%s", name);
    return g_strdup_printf("%s/%s", pane->path, name);
}

/* ---- model ------------------------------------------------------------- */

static void pane_show_entries(Pane *pane, GPtrArray *entries)
{
    if (pane->entries)
        g_ptr_array_unref(pane->entries);
    pane->entries = entries;
    g_ptr_array_sort(pane->entries, compare_entries);
    gtk_list_store_clear(pane->store);

    guint dirs = 0;
    guint files = 0;
    gint64 total = 0;

    for (guint i = 0; i < entries->len; i++) {
        FileEntry *e = g_ptr_array_index(entries, i);
        char size_buf[32];
        format_size(e->size, size_buf, sizeof size_buf);
        char *mtime = format_mtime(e->mtime);
        GdkPixbuf *pix = load_icon(e);

        gtk_list_store_insert_with_values(pane->store, NULL, -1,
                                          COL_ICON, pix,
                                          COL_NAME, e->name,
                                          COL_SIZE, e->is_dir ? "—" : size_buf,
                                          COL_MTIME, mtime,
                                          COL_ENTRY, e,
                                          -1);
        if (pix)
            g_object_unref(pix);
        g_free(mtime);

        if (e->is_dir) {
            dirs++;
        } else {
            files++;
            total += e->size;
        }
    }

    GString *summary = g_string_new(NULL);
    if (dirs)
        g_string_append_printf(summary, "%u folder%s", dirs, dirs == 1 ? "" : "s");
    if (files) {
        if (dirs)
            g_string_append(summary, " · ");
        g_string_append_printf(summary, "%u file%s", files, files == 1 ? "" : "s");
    }
    if (total > 0) {
        char size_buf[32];
        format_size(total, size_buf, sizeof size_buf);
        if (dirs || files)
            g_string_append(summary, " · ");
        g_string_append(summary, size_buf);
    }
    if (!dirs && !files)
        g_string_append(summary, "Empty folder");
    gtk_label_set_text(GTK_LABEL(pane->summary_label), summary->str);
    g_string_free(summary, TRUE);
}

static void pane_reset_model(Pane *pane, const char *summary)
{
    if (pane->entries) {
        g_ptr_array_unref(pane->entries);
        pane->entries = NULL;
    }
    gtk_list_store_clear(pane->store);
    gtk_label_set_text(GTK_LABEL(pane->summary_label), summary);
}

/* ---- async loading ----------------------------------------------------- */

typedef struct {
    Pane *pane;
    GString *out;
    guint seq;
} LoadCtx;

static char *first_line_dup(const char *text)
{
    if (!text)
        return NULL;
    char *copy = g_strdup(text);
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

static void load_ctx_free(LoadCtx *ctx)
{
    g_string_free(ctx->out, TRUE);
    g_free(ctx);
}

static void on_load_line(RcRun *run, gboolean is_stderr, const char *line, gpointer user_data)
{
    (void)run;
    LoadCtx *ctx = user_data;
    if (!is_stderr) {
        g_string_append(ctx->out, line);
        g_string_append_c(ctx->out, '\n');
    }
}

static void on_load_exit(RcRun *run, gboolean cancelled, int exit_code, const char *stderr_text, gpointer user_data)
{
    LoadCtx *ctx = user_data;
    Pane *pane = ctx->pane;
    App *app = pane->app;

    if (pane->load_run == run)
        pane->load_run = NULL;
    if (ctx->seq != pane->load_seq || app->closing) {
        load_ctx_free(ctx);
        return;
    }
    if (cancelled) {
        load_ctx_free(ctx);
        return;
    }

    char *display = cc_pane_display_path(pane);
    if (exit_code != 0) {
        char *msg = first_line_dup(stderr_text);
        if (!msg || !*msg) {
            g_free(msg);
            msg = g_strdup_printf("Could not open %s (rclone exited with status %d).", display, exit_code);
        }
        cc_set_status(app, "Could not open %s", display);
        gtk_label_set_text(GTK_LABEL(pane->summary_label), "Could not load folder");
        if (!pane->is_local && pane->remote && cc_is_auth_error(stderr_text)) {
            char *auth_msg = g_strdup_printf(
                "rclone could not sign in to %s:. Your sign-in may have expired or been revoked. "
                "Click Reconnect to sign in again.", pane->remote);
            cc_reconnect_dialog_show(app, pane->remote, auth_msg, stderr_text);
            g_free(auth_msg);
        } else {
            cc_error_dialog_show(GTK_WINDOW(app->window), "Could not open location", msg, stderr_text);
        }
        g_free(msg);
        g_free(display);
        load_ctx_free(ctx);
        return;
    }

    GError *error = NULL;
    GPtrArray *entries = cc_parse_lsjson(ctx->out->str, &error);
    if (!entries) {
        const char *details = (stderr_text && *stderr_text) ? stderr_text : ctx->out->str;
        char *msg = g_strdup_printf("Could not read the listing for %s: %s", display,
                                    error ? error->message : "invalid response");
        cc_set_status(app, "Could not open %s", display);
        gtk_label_set_text(GTK_LABEL(pane->summary_label), "Could not load folder");
        cc_error_dialog_show(GTK_WINDOW(app->window), "Could not open location", msg, details);
        g_free(msg);
        g_clear_error(&error);
        g_free(display);
        load_ctx_free(ctx);
        return;
    }

    g_free(display);
    pane_show_entries(pane, entries);
    load_ctx_free(ctx);
}

/* ---- navigation -------------------------------------------------------- */

void cc_pane_navigate(Pane *pane, const char *path)
{
    App *app = pane->app;
    if (!app || app->closing)
        return;

    char *clean = pane->is_local ? g_strdup(path ? path : "") : clean_remote_path(path);
    g_free(pane->path);
    pane->path = clean;

    char *display = cc_pane_display_path(pane);
    gtk_entry_set_text(GTK_ENTRY(pane->path_entry), display);
    g_free(display);

    gtk_widget_set_sensitive(pane->path_entry, pane->is_local || pane->remote != NULL);
    gtk_widget_set_sensitive(pane->up_button, !pane_at_root(pane));

    pane->load_seq++;
    guint seq = pane->load_seq;
    if (pane->load_run) {
        RcRun *old = pane->load_run;
        pane->load_run = NULL;
        cc_rclone_cancel(old);
    }

    if (!app->rclone_path) {
        pane_reset_model(pane, "rclone not found");
        return;
    }
    if (!pane->is_local && !pane->remote) {
        pane_reset_model(pane, "No remote selected");
        return;
    }

    pane_reset_model(pane, "Loading…");

    LoadCtx *ctx = g_new0(LoadCtx, 1);
    ctx->pane = pane;
    ctx->out = g_string_new(NULL);
    ctx->seq = seq;

    char *target = cc_pane_display_path(pane);
    const char *args[] = { "lsjson", target, "--skip-links", NULL };
    pane->load_run = cc_rclone_run(app, args, on_load_line, on_load_exit, ctx);
    g_free(target);
}

void cc_pane_reload(Pane *pane)
{
    cc_pane_navigate(pane, pane->path ? pane->path : "");
}

void cc_pane_clear(Pane *pane)
{
    if (pane->load_run) {
        cc_rclone_cancel(pane->load_run);
        pane->load_run = NULL;
    }
    g_clear_pointer(&pane->remote, g_free);
    g_clear_pointer(&pane->path, g_free);
    g_clear_pointer(&pane->entries, g_ptr_array_unref);
}

static void pane_bind_remote(Pane *pane, const char *remote)
{
    g_free(pane->remote);
    pane->remote = g_strdup(remote);

    const char *type = "";
    if (pane->app && pane->app->remotes) {
        for (guint i = 0; i < pane->app->remotes->len; i++) {
            Remote *r = g_ptr_array_index(pane->app->remotes, i);
            if (g_strcmp0(r->name, remote) == 0) {
                type = r->type;
                break;
            }
        }
    }

    char *title = g_strdup_printf("%s:", remote);
    gtk_label_set_text(GTK_LABEL(pane->title_label), title);
    gtk_label_set_text(GTK_LABEL(pane->subtitle_label), cc_backend_label(type));
    g_free(title);
}

void cc_pane_set_remote(Pane *pane, const char *remote)
{
    if (!remote || !*remote) {
        cc_pane_clear_remote(pane);
        return;
    }
    pane_bind_remote(pane, remote);
    cc_pane_navigate(pane, "");
}

void cc_pane_clear_remote(Pane *pane)
{
    pane->load_seq++;
    if (pane->load_run) {
        RcRun *old = pane->load_run;
        pane->load_run = NULL;
        cc_rclone_cancel(old);
    }
    g_clear_pointer(&pane->remote, g_free);
    g_clear_pointer(&pane->path, g_free);
    pane_reset_model(pane, "No remote selected");
    if (!pane->title_label)
        return;
    gtk_label_set_text(GTK_LABEL(pane->title_label), "Remote");
    gtk_label_set_text(GTK_LABEL(pane->subtitle_label), "No remotes configured");
    gtk_entry_set_text(GTK_ENTRY(pane->path_entry), "");
    gtk_widget_set_sensitive(pane->path_entry, FALSE);
    gtk_widget_set_sensitive(pane->up_button, FALSE);
}

guint cc_pane_selected_count(Pane *pane)
{
    GtkTreeSelection *sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(pane->tree));
    return gtk_tree_selection_count_selected_rows(sel);
}

GPtrArray *cc_pane_selected_entries(Pane *pane)
{
    GPtrArray *out = g_ptr_array_new();
    GtkTreeSelection *sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(pane->tree));
    GtkTreeModel *model = GTK_TREE_MODEL(pane->store);
    GList *rows = gtk_tree_selection_get_selected_rows(sel, &model);

    for (GList *l = rows; l; l = l->next) {
        GtkTreeIter iter;
        if (gtk_tree_model_get_iter(model, &iter, l->data)) {
            FileEntry *e = NULL;
            gtk_tree_model_get(model, &iter, COL_ENTRY, &e, -1);
            if (e)
                g_ptr_array_add(out, e);
        }
    }
    g_list_free_full(rows, (GDestroyNotify) gtk_tree_path_free);
    return out;
}

/* ---- pane callbacks ---------------------------------------------------- */

static void on_selection_changed(GtkTreeSelection *sel, Pane *pane)
{
    (void)sel;
    App *app = pane->app;
    cc_set_active_pane(app, pane);
    if (app->transfer || app->preview_ctx)
        return;

    guint n = cc_pane_selected_count(pane);
    if (n > 0) {
        const char *where = pane->is_local ? "Local" : (pane->remote ? pane->remote : "Remote");
        cc_set_status(app, "%u item%s selected in %s", n, n == 1 ? "" : "s", where);
    } else {
        cc_set_status(app, "Ready");
    }
}

static void on_row_activated(GtkTreeView *tree, GtkTreePath *path,
                             GtkTreeViewColumn *column, Pane *pane)
{
    (void)column;
    GtkTreeModel *model = gtk_tree_view_get_model(tree);
    GtkTreeIter iter;
    if (!gtk_tree_model_get_iter(model, &iter, path))
        return;

    FileEntry *e = NULL;
    gtk_tree_model_get(model, &iter, COL_ENTRY, &e, -1);
    if (!e || !e->is_dir)
        return;

    char *child = cc_pane_join(pane, e->name);
    cc_set_active_pane(pane->app, pane);
    cc_pane_navigate(pane, child);
    char *display = cc_pane_display_path(pane);
    cc_set_status(pane->app, "Opened %s", display);
    g_free(display);
    g_free(child);
}

static gboolean remote_known(App *app, const char *name)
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

static void sidebar_highlight_remote(App *app, const char *name);

static void on_path_activate(GtkEntry *entry, Pane *pane)
{
    App *app = pane->app;
    char *text = g_strdup(gtk_entry_get_text(entry));
    g_strstrip(text);
    char *target = NULL;

    if (pane->is_local) {
        if (!*text) {
            target = g_strdup(g_get_home_dir());
        } else if (text[0] == '~' && (text[1] == '\0' || text[1] == '/' || text[1] == '\\')) {
            target = text[1] ? g_build_filename(g_get_home_dir(), text + 2, NULL)
                             : g_strdup(g_get_home_dir());
        } else if (g_path_is_absolute(text)) {
            target = g_strdup(text);
        } else {
            target = g_build_filename(g_get_home_dir(), text, NULL);
        }
    } else {
        char *colon = strchr(text, ':');
        if (colon && colon != text) {
            char *prefix = g_strndup(text, (gsize)(colon - text));
            if (remote_known(app, prefix)) {
                if (g_strcmp0(pane->remote, prefix) != 0) {
                    pane_bind_remote(pane, prefix);
                    g_free(app->selected_remote);
                    app->selected_remote = g_strdup(prefix);
                    sidebar_highlight_remote(app, prefix);
                }
                target = g_strdup(colon + 1);
            }
            g_free(prefix);
        }
        if (!target)
            target = g_strdup(text);
    }

    cc_set_active_pane(app, pane);
    cc_pane_navigate(pane, target);
    char *display = cc_pane_display_path(pane);
    cc_set_status(app, "Opened %s", display);
    g_free(display);
    g_free(target);
    g_free(text);
}

static void on_up_clicked(GtkButton *button, Pane *pane)
{
    (void)button;
    if (pane_at_root(pane))
        return;

    char *parent;
    if (pane->is_local) {
        parent = g_path_get_dirname(pane->path);
    } else {
        const char *slash = strrchr(pane->path, '/');
        parent = slash ? g_strndup(pane->path, (gsize)(slash - pane->path)) : g_strdup("");
    }

    cc_set_active_pane(pane->app, pane);
    cc_pane_navigate(pane, parent);
    char *display = cc_pane_display_path(pane);
    cc_set_status(pane->app, "Opened %s", display);
    g_free(display);
    g_free(parent);
}

static gboolean on_tree_focus_in(GtkWidget *widget, GdkEventFocus *event, Pane *pane)
{
    (void)widget;
    (void)event;
    cc_set_active_pane(pane->app, pane);
    return FALSE;
}

/* ---- pane construction ------------------------------------------------ */

static GtkWidget *build_pane(Pane *pane, App *app, gboolean is_local)
{
    pane->app = app;
    pane->is_local = is_local;

    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(card), "pane-card");
    pane->root = card;

    GtkWidget *header = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(header), "pane-header");

    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *icon = gtk_image_new_from_icon_name(is_local ? "drive-harddisk-symbolic" : "folder-remote-symbolic",
                                                   GTK_ICON_SIZE_BUTTON);
    gtk_style_context_add_class(gtk_widget_get_style_context(icon), "pane-icon");
    pane->title_label = gtk_label_new(is_local ? "Local" : "Remote");
    gtk_style_context_add_class(gtk_widget_get_style_context(pane->title_label), "pane-title");
    pane->subtitle_label = gtk_label_new(is_local ? "This computer" : "Select a remote");
    gtk_style_context_add_class(gtk_widget_get_style_context(pane->subtitle_label), "pane-subtitle");
    gtk_label_set_ellipsize(GTK_LABEL(pane->subtitle_label), PANGO_ELLIPSIZE_END);
    gtk_label_set_xalign(GTK_LABEL(pane->subtitle_label), 1.0f);

    gtk_box_pack_start(GTK_BOX(top), icon, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(top), pane->title_label, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(top), pane->subtitle_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(header), top, FALSE, FALSE, 0);

    GtkWidget *path_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    pane->up_button = gtk_button_new_from_icon_name("go-up-symbolic", GTK_ICON_SIZE_BUTTON);
    gtk_style_context_add_class(gtk_widget_get_style_context(pane->up_button), "icon-button");
    gtk_widget_set_tooltip_text(pane->up_button, "Up one level");
    g_signal_connect(pane->up_button, "clicked", G_CALLBACK(on_up_clicked), pane);

    pane->path_entry = gtk_entry_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(pane->path_entry), "path-entry");
    gtk_widget_set_hexpand(pane->path_entry, TRUE);
    gtk_entry_set_width_chars(GTK_ENTRY(pane->path_entry), 12);
    gtk_widget_set_tooltip_text(pane->path_entry, "Type a path and press Enter");
    g_signal_connect(pane->path_entry, "activate", G_CALLBACK(on_path_activate), pane);

    gtk_box_pack_start(GTK_BOX(path_row), pane->up_button, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(path_row), pane->path_entry, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(header), path_row, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(card), header, FALSE, FALSE, 0);

    pane->store = gtk_list_store_new(N_COLS, GDK_TYPE_PIXBUF, G_TYPE_STRING, G_TYPE_STRING,
                                     G_TYPE_STRING, G_TYPE_POINTER);
    pane->tree = gtk_tree_view_new_with_model(GTK_TREE_MODEL(pane->store));
    g_object_unref(pane->store);
    gtk_style_context_add_class(gtk_widget_get_style_context(pane->tree), "file-view");

    GtkTreeView *tv = GTK_TREE_VIEW(pane->tree);
    gtk_tree_view_set_headers_visible(tv, TRUE);
    gtk_tree_view_set_enable_search(tv, TRUE);
    gtk_tree_view_set_search_column(tv, COL_NAME);
    GtkTreeSelection *sel = gtk_tree_view_get_selection(tv);
    gtk_tree_selection_set_mode(sel, GTK_SELECTION_MULTIPLE);
    g_signal_connect(sel, "changed", G_CALLBACK(on_selection_changed), pane);
    g_signal_connect(pane->tree, "row-activated", G_CALLBACK(on_row_activated), pane);
    g_signal_connect(pane->tree, "focus-in-event", G_CALLBACK(on_tree_focus_in), pane);

    GtkTreeViewColumn *name_col = gtk_tree_view_column_new();
    gtk_tree_view_column_set_title(name_col, "Name");
    GtkCellRenderer *icon_r = gtk_cell_renderer_pixbuf_new();
    g_object_set(icon_r, "ypad", 6, NULL);
    gtk_tree_view_column_pack_start(name_col, icon_r, FALSE);
    gtk_tree_view_column_add_attribute(name_col, icon_r, "pixbuf", COL_ICON);
    GtkCellRenderer *name_r = gtk_cell_renderer_text_new();
    g_object_set(name_r, "ellipsize", PANGO_ELLIPSIZE_END, "ypad", 6, NULL);
    gtk_tree_view_column_pack_start(name_col, name_r, TRUE);
    gtk_tree_view_column_add_attribute(name_col, name_r, "text", COL_NAME);
    gtk_tree_view_column_set_spacing(name_col, 8);
    gtk_tree_view_column_set_expand(name_col, TRUE);
    gtk_tree_view_column_set_resizable(name_col, TRUE);
    gtk_tree_view_column_set_min_width(name_col, 120);
    gtk_tree_view_append_column(tv, name_col);

    GtkCellRenderer *size_r = gtk_cell_renderer_text_new();
    g_object_set(size_r, "xalign", 1.0, "ypad", 6, "foreground", "#64748b", NULL);
    GtkTreeViewColumn *size_col = gtk_tree_view_column_new_with_attributes("Size", size_r, "text", COL_SIZE, NULL);
    gtk_tree_view_column_set_alignment(size_col, 1.0f);
    gtk_tree_view_column_set_sizing(size_col, GTK_TREE_VIEW_COLUMN_FIXED);
    gtk_tree_view_column_set_fixed_width(size_col, 84);
    gtk_tree_view_column_set_resizable(size_col, TRUE);
    gtk_tree_view_append_column(tv, size_col);

    GtkCellRenderer *mod_r = gtk_cell_renderer_text_new();
    g_object_set(mod_r, "ypad", 6, "foreground", "#64748b", NULL);
    GtkTreeViewColumn *mod_col = gtk_tree_view_column_new_with_attributes("Modified", mod_r, "text", COL_MTIME, NULL);
    gtk_tree_view_column_set_sizing(mod_col, GTK_TREE_VIEW_COLUMN_FIXED);
    gtk_tree_view_column_set_fixed_width(mod_col, 138);
    gtk_tree_view_column_set_resizable(mod_col, TRUE);
    gtk_tree_view_append_column(tv, mod_col);

    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_style_context_add_class(gtk_widget_get_style_context(scroll), "pane-scroll");
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_vexpand(scroll, TRUE);
    gtk_container_add(GTK_CONTAINER(scroll), pane->tree);
    gtk_box_pack_start(GTK_BOX(card), scroll, TRUE, TRUE, 0);

    GtkWidget *footer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(footer), "pane-footer");
    pane->summary_label = gtk_label_new("Empty folder");
    gtk_style_context_add_class(gtk_widget_get_style_context(pane->summary_label), "pane-summary");
    gtk_label_set_xalign(GTK_LABEL(pane->summary_label), 0.0f);
    GtkWidget *hint = gtk_label_new("Double-click to open");
    gtk_style_context_add_class(gtk_widget_get_style_context(hint), "pane-hint");
    gtk_box_pack_start(GTK_BOX(footer), pane->summary_label, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(footer), hint, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(card), footer, FALSE, FALSE, 0);

    return card;
}

GtkWidget *cc_panes_new(App *app)
{
    GtkWidget *paned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_style_context_add_class(gtk_widget_get_style_context(paned), "pane-area");
    gtk_widget_set_margin_start(paned, 12);
    gtk_widget_set_margin_end(paned, 12);
    gtk_widget_set_margin_top(paned, 12);
    gtk_widget_set_margin_bottom(paned, 12);

    GtkWidget *left = build_pane(&app->local, app, TRUE);
    GtkWidget *right = build_pane(&app->remote, app, FALSE);
    gtk_paned_pack1(GTK_PANED(paned), left, TRUE, TRUE);
    gtk_paned_pack2(GTK_PANED(paned), right, TRUE, TRUE);
    gtk_paned_set_position(GTK_PANED(paned), 440);

    return paned;
}

/* ---- sidebar ---------------------------------------------------------- */

static void sidebar_highlight_remote(App *app, const char *name)
{
    if (!app->remote_list || !name)
        return;
    GtkListBoxRow *row = NULL;
    for (int i = 0;; i++) {
        GtkListBoxRow *candidate = gtk_list_box_get_row_at_index(GTK_LIST_BOX(app->remote_list), i);
        if (!candidate)
            break;
        const char *remote = g_object_get_data(G_OBJECT(candidate), "remote");
        if (g_strcmp0(remote, name) == 0) {
            row = candidate;
            break;
        }
    }
    if (!row)
        return;
    app->updating_sidebar = TRUE;
    gtk_list_box_select_row(GTK_LIST_BOX(app->remote_list), row);
    app->updating_sidebar = FALSE;
}

static void apply_remote_selection(App *app, const char *name, gboolean user_initiated)
{
    if (!name || !*name) {
        g_clear_pointer(&app->selected_remote, g_free);
        cc_pane_clear_remote(&app->remote);
        return;
    }

    gboolean same = g_strcmp0(app->selected_remote, name) == 0 &&
                    g_strcmp0(app->remote.remote, name) == 0;
    g_free(app->selected_remote);
    app->selected_remote = g_strdup(name);

    if (same)
        cc_pane_reload(&app->remote);
    else
        cc_pane_set_remote(&app->remote, name);

    if (user_initiated) {
        cc_set_active_pane(app, &app->remote);
        cc_set_status(app, "Showing %s:", name);
    }
}

static void on_add_remote(GtkButton *button, App *app)
{
    (void)button;
    cc_add_remote_dialog_show(app);
}

static void on_remote_row_selected(GtkListBox *box, GtkListBoxRow *row, App *app)
{
    (void)box;
    if (app->updating_sidebar || !row)
        return;
    const char *name = g_object_get_data(G_OBJECT(row), "remote");
    if (!name)
        return;
    apply_remote_selection(app, name, TRUE);
}

static GtkWidget *placeholder_row_new(const char *text)
{
    GtkWidget *label = gtk_label_new(text);
    gtk_style_context_add_class(gtk_widget_get_style_context(label), "remote-placeholder");
    gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(label), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(label), 24);
    gtk_widget_set_margin_start(label, 12);
    gtk_widget_set_margin_end(label, 10);
    gtk_widget_set_margin_top(label, 8);
    gtk_widget_set_margin_bottom(label, 8);
    GtkWidget *row = gtk_list_box_row_new();
    gtk_list_box_row_set_selectable(GTK_LIST_BOX_ROW(row), FALSE);
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row), FALSE);
    gtk_container_add(GTK_CONTAINER(row), label);
    return row;
}

static void populate_remote_rows(App *app)
{
    for (guint i = 0; i < app->remotes->len; i++) {
        Remote *r = g_ptr_array_index(app->remotes, i);
        GtkWidget *row_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
        gtk_style_context_add_class(gtk_widget_get_style_context(row_box), "remote-row");
        const char *icon_name = g_strcmp0(r->type, "local") == 0 ? "drive-harddisk-symbolic" : "folder-remote-symbolic";
        GtkWidget *icon = gtk_image_new_from_icon_name(icon_name, GTK_ICON_SIZE_LARGE_TOOLBAR);
        gtk_style_context_add_class(gtk_widget_get_style_context(icon), "remote-icon");
        GtkWidget *text = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
        GtkWidget *name = gtk_label_new(r->name);
        gtk_style_context_add_class(gtk_widget_get_style_context(name), "remote-name");
        gtk_label_set_xalign(GTK_LABEL(name), 0.0f);
        gtk_label_set_ellipsize(GTK_LABEL(name), PANGO_ELLIPSIZE_END);
        const char *friendly = cc_backend_label(r->type);
        GtkWidget *type = gtk_label_new(friendly);
        gtk_style_context_add_class(gtk_widget_get_style_context(type), "remote-type");
        gtk_label_set_xalign(GTK_LABEL(type), 0.0f);
        gtk_label_set_ellipsize(GTK_LABEL(type), PANGO_ELLIPSIZE_END);
        gtk_box_pack_start(GTK_BOX(text), name, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(text), type, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(row_box), icon, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(row_box), text, TRUE, TRUE, 0);

        if (cc_remote_needs_google_key(r)) {
            GtkWidget *badge = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 3);
            gtk_style_context_add_class(gtk_widget_get_style_context(badge), "remote-warning-badge");
            GtkWidget *warn = gtk_image_new_from_icon_name("dialog-warning-symbolic", GTK_ICON_SIZE_MENU);
            GtkWidget *badge_label = gtk_label_new("Shared key");
            gtk_widget_set_tooltip_text(badge,
                "Uses rclone's shared Google key, which is rate-limited and being retired. "
                "Right-click to use your own Google key.");
            gtk_widget_set_valign(badge, GTK_ALIGN_CENTER);
            gtk_box_pack_start(GTK_BOX(badge), warn, FALSE, FALSE, 0);
            gtk_box_pack_start(GTK_BOX(badge), badge_label, FALSE, FALSE, 0);
            gtk_box_pack_end(GTK_BOX(row_box), badge, FALSE, FALSE, 0);
        }

        GtkWidget *row = gtk_list_box_row_new();
        gtk_container_add(GTK_CONTAINER(row), row_box);
        g_object_set_data_full(G_OBJECT(row), "remote", g_strdup(r->name), g_free);
        char *tip;
        if (cc_remote_needs_google_key(r))
            tip = g_strdup_printf("%s (%s) — uses rclone's shared Google key. Right-click to use your own Google key.",
                                  friendly, r->type && *r->type ? r->type : "remote");
        else
            tip = g_strdup_printf("%s (%s)", friendly, r->type && *r->type ? r->type : "remote");
        gtk_widget_set_tooltip_text(row, tip);
        g_free(tip);
        gtk_list_box_insert(GTK_LIST_BOX(app->remote_list), row, -1);
    }
}

static void on_use_own_key_activate(GtkMenuItem *item, gpointer user_data)
{
    (void)user_data;
    App *app = g_object_get_data(G_OBJECT(item), "app");
    const char *remote = g_object_get_data(G_OBJECT(item), "remote");
    if (app && remote)
        cc_gdrive_use_key_dialog_show(app, remote);
}

static void on_sidebar_menu_deactivate(GtkMenuShell *menu, gpointer user_data)
{
    (void)user_data;
    gtk_widget_destroy(GTK_WIDGET(menu));
}

static gboolean on_remote_list_button_press(GtkWidget *widget, GdkEventButton *event, App *app)
{
    if (event->type != GDK_BUTTON_PRESS || event->button != 3)
        return FALSE;
    GtkListBoxRow *row = gtk_list_box_get_row_at_y(GTK_LIST_BOX(widget), (gint)event->y);
    if (!row)
        return FALSE;
    const char *name = g_object_get_data(G_OBJECT(row), "remote");
    if (!name || !app->remotes)
        return FALSE;
    gboolean needs_key = FALSE;
    for (guint i = 0; i < app->remotes->len; i++) {
        Remote *r = g_ptr_array_index(app->remotes, i);
        if (g_strcmp0(r->name, name) == 0 && cc_remote_needs_google_key(r)) {
            needs_key = TRUE;
            break;
        }
    }
    if (!needs_key)
        return FALSE;

    GtkWidget *menu = gtk_menu_new();
    GtkWidget *item = gtk_menu_item_new_with_label("Use my own Google key");
    g_object_set_data(G_OBJECT(item), "app", app);
    g_object_set_data_full(G_OBJECT(item), "remote", g_strdup(name), g_free);
    g_signal_connect(item, "activate", G_CALLBACK(on_use_own_key_activate), NULL);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
    gtk_widget_show_all(menu);
    gtk_menu_attach_to_widget(GTK_MENU(menu), widget, NULL);
    g_signal_connect(menu, "deactivate", G_CALLBACK(on_sidebar_menu_deactivate), NULL);
    gtk_menu_popup_at_pointer(GTK_MENU(menu), (GdkEvent *)event);
    return TRUE;
}

static gboolean remote_exists_in_list(GPtrArray *remotes, const char *name)
{
    if (!remotes || !name)
        return FALSE;
    for (guint i = 0; i < remotes->len; i++) {
        Remote *r = g_ptr_array_index(remotes, i);
        if (g_strcmp0(r->name, name) == 0)
            return TRUE;
    }
    return FALSE;
}

void cc_sidebar_set_remotes(App *app, GPtrArray *remotes, const char *select_name)
{
    if (!app->remote_list)
        return;

    if (app->remotes != remotes) {
        if (app->remotes)
            g_ptr_array_unref(app->remotes);
        app->remotes = remotes ? remotes : g_ptr_array_new_with_free_func(cc_remote_free);
    }

    if (app->remote_count_label) {
        char count[16];
        g_snprintf(count, sizeof count, "%u", app->remotes->len);
        gtk_label_set_text(GTK_LABEL(app->remote_count_label), count);
    }

    app->updating_sidebar = TRUE;
    for (;;) {
        GtkListBoxRow *row = gtk_list_box_get_row_at_index(GTK_LIST_BOX(app->remote_list), 0);
        if (!row)
            break;
        gtk_widget_destroy(GTK_WIDGET(row));
    }
    app->updating_sidebar = FALSE;

    if (app->remotes->len == 0) {
        GtkWidget *row = placeholder_row_new("No remotes yet. Click “+ Add remote” to connect one.");
        gtk_list_box_insert(GTK_LIST_BOX(app->remote_list), row, -1);
        gtk_widget_show_all(row);
        apply_remote_selection(app, NULL, FALSE);
        if (!app->transfer && !app->preview_ctx)
            cc_set_status(app, "No remotes configured — click + Add remote");
        return;
    }

    app->updating_sidebar = TRUE;
    populate_remote_rows(app);
    app->updating_sidebar = FALSE;
    gtk_widget_show_all(app->remote_list);

    const char *target = NULL;
    if (select_name && remote_exists_in_list(app->remotes, select_name))
        target = select_name;
    else if (app->selected_remote && remote_exists_in_list(app->remotes, app->selected_remote))
        target = app->selected_remote;
    else
        target = ((Remote *)g_ptr_array_index(app->remotes, 0))->name;

    char *chosen = g_strdup(target);
    GtkListBoxRow *select_row = NULL;
    for (int i = 0;; i++) {
        GtkListBoxRow *row = gtk_list_box_get_row_at_index(GTK_LIST_BOX(app->remote_list), i);
        if (!row)
            break;
        const char *name = g_object_get_data(G_OBJECT(row), "remote");
        if (g_strcmp0(name, chosen) == 0) {
            select_row = row;
            break;
        }
    }
    if (select_row) {
        app->updating_sidebar = TRUE;
        gtk_list_box_select_row(GTK_LIST_BOX(app->remote_list), select_row);
        app->updating_sidebar = FALSE;
    }
    apply_remote_selection(app, chosen, FALSE);
    g_free(chosen);
}

GtkWidget *cc_sidebar_new(App *app)
{
    app->remotes = g_ptr_array_new_with_free_func(cc_remote_free);

    GtkWidget *sidebar = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_size_request(sidebar, 228, -1);
    gtk_style_context_add_class(gtk_widget_get_style_context(sidebar), "sidebar");

    app->remote_list = gtk_list_box_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(app->remote_list), "remote-list");
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(app->remote_list), GTK_SELECTION_BROWSE);
    g_signal_connect(app->remote_list, "row-selected", G_CALLBACK(on_remote_row_selected), app);
    g_signal_connect(app->remote_list, "button-press-event", G_CALLBACK(on_remote_list_button_press), app);
    GtkWidget *loading = placeholder_row_new("Loading remotes…");
    gtk_list_box_insert(GTK_LIST_BOX(app->remote_list), loading, -1);

    GtkWidget *head = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_style_context_add_class(gtk_widget_get_style_context(head), "sidebar-head");
    GtkWidget *title = gtk_label_new("REMOTES");
    gtk_style_context_add_class(gtk_widget_get_style_context(title), "sidebar-title");
    app->remote_count_label = gtk_label_new("0");
    gtk_style_context_add_class(gtk_widget_get_style_context(app->remote_count_label), "count-badge");
    gtk_box_pack_start(GTK_BOX(head), title, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(head), app->remote_count_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(sidebar), head, FALSE, FALSE, 0);

    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_vexpand(scroll, TRUE);
    gtk_container_add(GTK_CONTAINER(scroll), app->remote_list);
    gtk_box_pack_start(GTK_BOX(sidebar), scroll, TRUE, TRUE, 0);

    GtkWidget *add = gtk_button_new_with_label("+ Add remote");
    gtk_style_context_add_class(gtk_widget_get_style_context(add), "add-remote-btn");
    g_signal_connect(add, "clicked", G_CALLBACK(on_add_remote), app);
    gtk_box_pack_end(GTK_BOX(sidebar), add, FALSE, FALSE, 0);

    return sidebar;
}
