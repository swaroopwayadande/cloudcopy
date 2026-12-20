#include "cloudcopy.h"

#include <stdarg.h>
#include <string.h>

static const char *app_css =
    "window { background-color: #f4f6fa; color: #0f172a; }\n"
    "headerbar { background-image: none; background-color: #ffffff; border-bottom: 1px solid #e2e8f0;"
    " box-shadow: none; min-height: 48px; padding: 0 10px; }\n"
    "headerbar .app-title { font-size: 15px; font-weight: bold; color: #0f172a; }\n"
    "headerbar .app-subtitle { font-size: 11px; color: #64748b; }\n"
    ".toolbar { background-color: #ffffff; border-bottom: 1px solid #e2e8f0; padding: 8px 14px; }\n"
    "button.toolbar-button { background-image: none; background-color: transparent; border: 1px solid transparent;"
    " border-radius: 8px; box-shadow: none; text-shadow: none; -gtk-icon-shadow: none; padding: 6px 11px;"
    " min-height: 22px; color: #334155; font-weight: bold; }\n"
    "button.toolbar-button:hover { background-color: #eef2ff; color: #1d4ed8; }\n"
    "button.toolbar-button:active { background-color: #e0e7ff; color: #1e40af; }\n"
    "button.toolbar-button.primary { background-color: #2563eb; color: #ffffff; }\n"
    "button.toolbar-button.primary:hover { background-color: #1d4ed8; color: #ffffff; }\n"
    "button.toolbar-button.primary:active { background-color: #1e40af; color: #ffffff; }\n"
    "button.toolbar-button.danger:hover { background-color: #fef2f2; color: #b91c1c; }\n"
    ".toolbar-sep { background-color: #e2e8f0; min-width: 1px; margin-top: 6px; margin-bottom: 6px; }\n"
    ".sidebar { background-color: #f8fafc; border-right: 1px solid #e2e8f0; }\n"
    ".sidebar-head { padding: 14px 16px 6px 16px; }\n"
    ".sidebar-title { font-size: 11px; font-weight: bold; color: #64748b; }\n"
    ".count-badge { background-color: #e2e8f0; color: #475569; border-radius: 8px; padding: 1px 7px;"
    " font-size: 10px; font-weight: bold; }\n"
    ".remote-list { background-color: transparent; }\n"
    ".remote-list row { background-color: transparent; border-radius: 8px; margin: 2px 8px; padding: 0; }\n"
    ".remote-list row:hover { background-color: #eef2f7; }\n"
    ".remote-list row:selected { background-color: #e0e7ff; }\n"
    ".remote-row { padding: 8px 10px; }\n"
    ".remote-icon { color: #6366f1; }\n"
    ".remote-name { font-weight: bold; color: #1e293b; font-size: 13px; }\n"
    ".remote-type { font-size: 11px; color: #64748b; }\n"
    ".remote-placeholder { font-size: 12px; color: #94a3b8; }\n"
    ".remote-list row:selected .remote-name { color: #1e3a8a; }\n"
    ".remote-list row:selected .remote-type { color: #4f46e5; }\n"
    ".remote-list row:selected .remote-icon { color: #4338ca; }\n"
    "button.add-remote-btn { background-image: none; background-color: transparent; border: 1px dashed #cbd5e1;"
    " border-radius: 8px; box-shadow: none; text-shadow: none; -gtk-icon-shadow: none; color: #475569;"
    " font-weight: bold; padding: 8px 10px; margin: 10px 12px 12px 12px; }\n"
    "button.add-remote-btn:hover { background-color: #eef2ff; border-color: #a5b4fc; color: #1d4ed8; }\n"
    ".pane-area { background-color: #f4f6fa; }\n"
    ".pane-area > separator { background-color: transparent; min-width: 10px; }\n"
    ".pane-card { background-color: #ffffff; border: 1px solid #e2e8f0; border-radius: 12px; }\n"
    ".pane-card.active-pane { border-color: #93c5fd; box-shadow: 0 0 0 2px rgba(59, 130, 246, 0.14); }\n"
    ".pane-header { padding: 13px 14px 10px 14px; }\n"
    ".pane-icon { color: #3b82f6; }\n"
    ".pane-title { font-size: 15px; font-weight: bold; color: #0f172a; }\n"
    ".pane-subtitle { font-size: 11px; color: #64748b; }\n"
    "button.icon-button { background-image: none; background-color: #f1f5f9; border: 1px solid #e2e8f0;"
    " border-radius: 8px; box-shadow: none; text-shadow: none; -gtk-icon-shadow: none; padding: 6px;"
    " min-width: 20px; min-height: 20px; color: #475569; }\n"
    "button.icon-button:hover { background-color: #e2e8f0; color: #0f172a; }\n"
    "button.icon-button:disabled { color: #cbd5e1; background-color: #f8fafc; }\n"
    "entry.path-entry { background-image: none; background-color: #f1f5f9; border: 1px solid #e2e8f0;"
    " border-radius: 8px; box-shadow: none; padding: 6px 10px; min-height: 20px; color: #0f172a; font-size: 12px; }\n"
    "entry.path-entry:focus { background-color: #ffffff; border-color: #60a5fa; }\n"
    ".pane-scroll { background-color: #ffffff; border: none; }\n"
    ".pane-scroll viewport { background-color: #ffffff; border: none; }\n"
    "treeview.file-view { background-color: #ffffff; color: #1e293b; }\n"
    "treeview.file-view:selected { background-color: #dbeafe; color: #1e3a8a; }\n"
    "treeview.file-view header button { background-image: none; background-color: #f8fafc; border: none;"
    " border-bottom: 1px solid #e2e8f0; border-radius: 0; box-shadow: none; text-shadow: none;"
    " padding: 7px 10px; color: #64748b; font-size: 11px; font-weight: bold; }\n"
    "treeview.file-view header button:hover { background-color: #f1f5f9; color: #334155; }\n"
    ".pane-footer { padding: 8px 14px; border-top: 1px solid #f1f5f9; }\n"
    ".pane-summary { font-size: 11px; color: #64748b; font-weight: bold; }\n"
    ".pane-hint { font-size: 11px; color: #94a3b8; }\n"
    ".transfer-bar { background-color: #f5f9ff; border-top: 1px solid #dbeafe; padding: 10px 14px; }\n"
    ".transfer-title { font-size: 13px; font-weight: bold; color: #0f172a; }\n"
    ".transfer-detail { font-size: 11px; color: #64748b; }\n"
    ".transfer-percent { font-size: 12px; font-weight: bold; color: #1d4ed8; }\n"
    ".transfer-speed { font-size: 12px; color: #475569; }\n"
    "progressbar { background-image: none; background-color: transparent; }\n"
    "progressbar trough { background-image: none; background-color: #dbeafe; border: none; border-radius: 6px; min-height: 8px; }\n"
    "progressbar progress { background-image: none; background-color: #2563eb; border: none; border-radius: 6px; min-height: 8px; }\n"
    "button.cancel-button { background-image: none; background-color: #ffffff; border: 1px solid #fecaca;"
    " border-radius: 8px; box-shadow: none; text-shadow: none; -gtk-icon-shadow: none; color: #b91c1c;"
    " font-weight: bold; padding: 5px 12px; }\n"
    "button.cancel-button:hover { background-color: #fef2f2; border-color: #fca5a5; }\n"
    ".statusbar { background-color: #f8fafc; border-top: 1px solid #e2e8f0; padding: 5px 14px; }\n"
    ".statusbar label { font-size: 11px; color: #64748b; }\n"
    ".statusbar .status-text { color: #475569; }\n"
    ".about-dialog { background-color: #ffffff; }\n"
    ".about-title { font-size: 22px; font-weight: bold; color: #0f172a; }\n"
    ".about-version { font-size: 12px; color: #64748b; }\n"
    ".about-text { font-size: 13px; color: #334155; }\n"
    ".dialog-title { font-size: 18px; font-weight: bold; color: #0f172a; }\n"
    ".dialog-subtitle { font-size: 12px; color: #64748b; }\n"
    ".dialog-note { font-size: 11px; color: #94a3b8; }\n"
    ".dialog-message { font-size: 13px; color: #334155; }\n"
    ".field-label { font-size: 11px; font-weight: bold; color: #475569; }\n"
    ".field-error { font-size: 12px; font-weight: bold; color: #b91c1c; }\n"
    ".warning-banner { background-color: #fef2f2; border: 1px solid #fecaca; border-radius: 8px; padding: 9px 11px; }\n"
    ".warning-banner label { color: #b91c1c; font-size: 12px; }\n"
    ".info-banner { background-color: #f0fdf4; border: 1px solid #bbf7d0; border-radius: 8px; padding: 9px 11px; }\n"
    ".info-banner label { color: #166534; font-size: 12px; }\n"
    ".details-scroll { border: 1px solid #e2e8f0; border-radius: 8px; background-color: #f8fafc; }\n"
    ".details-scroll textview { background-color: #f8fafc; color: #334155; }\n"
    "button.destructive-button { background-image: none; background-color: #dc2626; border: 1px solid #dc2626;"
    " color: #ffffff; font-weight: bold; box-shadow: none; text-shadow: none; -gtk-icon-shadow: none; }\n"
    "button.destructive-button:hover { background-color: #b91c1c; border-color: #b91c1c; color: #ffffff; }\n"
    "button.destructive-button:disabled { background-color: #fca5a5; border-color: #fca5a5; color: #ffffff; }\n"
    ".preview-scroll { border: 1px solid #e2e8f0; border-radius: 8px; background-color: #ffffff; }\n"
    "treeview.preview-tree { background-color: #ffffff; }\n"
    "treeview.preview-tree:selected { background-color: #dbeafe; }\n"
    "treeview.preview-tree header button { background-image: none; background-color: #f8fafc; border: none;"
    " border-bottom: 1px solid #e2e8f0; border-radius: 0; box-shadow: none; text-shadow: none; padding: 7px 10px;"
    " color: #64748b; font-size: 11px; font-weight: bold; }\n"
    ".delete-list { background-color: #f8fafc; border: 1px solid #e2e8f0; border-radius: 8px; padding: 9px 11px;"
    " font-size: 12px; color: #334155; }\n"
    "dialog, .form-dialog, .error-dialog, .preview-dialog { background-color: #ffffff; color: #0f172a; }\n"
    ".form-dialog .dialog-title, .error-dialog .dialog-title, .preview-dialog .dialog-title { color: #0f172a; }\n"
    ".form-dialog .dialog-subtitle, .error-dialog .dialog-subtitle, .preview-dialog .dialog-subtitle { color: #64748b; }\n"
    ".form-dialog .dialog-message, .error-dialog .dialog-message, .preview-dialog .dialog-message { color: #334155; }\n"
    ".form-dialog .dialog-note, .preview-dialog .dialog-note { color: #94a3b8; }\n"
    ".form-dialog .field-label, .error-dialog .field-label { color: #475569; }\n"
    ".form-dialog entry { background-color: #ffffff; color: #0f172a; border: 1px solid #cbd5e1; border-radius: 8px;"
    " box-shadow: none; padding: 7px 10px; min-height: 22px; }\n"
    ".form-dialog entry:focus { border-color: #60a5fa; }\n"
    ".form-dialog combobox button { background-image: none; background-color: #ffffff; color: #0f172a;"
    " border: 1px solid #cbd5e1; border-radius: 8px; box-shadow: none; text-shadow: none; padding: 6px 10px; }\n"
    ".form-dialog button { text-shadow: none; -gtk-icon-shadow: none; }\n"
    ".form-dialog button:not(.destructive-button) { background-image: none; background-color: #f8fafc;"
    " color: #334155; border: 1px solid #cbd5e1; box-shadow: none; }\n"
    ".form-dialog button:not(.destructive-button):hover { background-color: #eef2ff; color: #1d4ed8; }\n"
    ".form-dialog button:disabled { color: #94a3b8; }\n"
    ".preview-dialog button { text-shadow: none; -gtk-icon-shadow: none; }\n"
    ".preview-dialog button:not(.destructive-button) { background-image: none; background-color: #f8fafc;"
    " color: #334155; border: 1px solid #cbd5e1; box-shadow: none; }\n"
    ".preview-dialog button:not(.destructive-button):hover { background-color: #eef2ff; color: #1d4ed8; }\n"
    ".preview-dialog treeview.preview-tree { background-color: #ffffff; color: #1e293b; }\n"
    ".preview-dialog treeview.preview-tree:selected { background-color: #dbeafe; color: #1e3a8a; }\n"
    ".preview-dialog treeview.preview-tree header button { color: #64748b; }\n"
    ".error-dialog textview, .error-dialog textview text { background-color: #f8fafc; color: #334155; }\n"
    ".form-dialog checkbutton, .form-dialog radiobutton { color: #334155; }\n"
    ".form-dialog label:disabled { color: #94a3b8; }\n"
    ".gdrive-dialog button.primary-button { background-image: none; background-color: #2563eb;"
    " color: #ffffff; border: 1px solid #2563eb; font-weight: bold; }\n"
    ".gdrive-dialog button.primary-button:hover { background-color: #1d4ed8; border-color: #1d4ed8;"
    " color: #ffffff; }\n"
    ".gdrive-dialog button.primary-button:disabled { background-color: #bfdbfe; border-color: #bfdbfe;"
    " color: #ffffff; }\n"
    ".gdrive-dialog button.primary-button:backdrop { color: #ffffff; }\n"
    ".gdrive-status-title { font-size: 15px; font-weight: bold; color: #0f172a; }\n"
    ".gdrive-success-icon { color: #15803d; }\n"
    ".port-box { background-color: #f8fafc; border: 1px solid #e2e8f0; border-radius: 8px; padding: 10px 12px; }\n"
    ".remote-warning-badge { background-color: #fef3c7; border: 1px solid #fde68a; border-radius: 8px;"
    " padding: 2px 5px; color: #b45309; }\n"
    ".remote-warning-badge label { font-size: 10px; font-weight: bold; color: #92400e; }\n"
    ".error-dialog button { background-image: none; background-color: #f8fafc; color: #334155;"
    " border: 1px solid #cbd5e1; box-shadow: none; text-shadow: none; -gtk-icon-shadow: none; }\n"
    ".error-dialog button:hover { background-color: #eef2ff; color: #1d4ed8; }\n"
    "window:backdrop { background-color: #f4f6fa; color: #0f172a; }\n"
    "headerbar:backdrop { background-color: #ffffff; }\n"
    "headerbar:backdrop .app-title { color: #0f172a; }\n"
    "headerbar:backdrop .app-subtitle { color: #64748b; }\n"
    "button.toolbar-button:backdrop { color: #334155; }\n"
    "button.toolbar-button.primary:backdrop { color: #ffffff; }\n"
    "button.toolbar-button.danger:backdrop { color: #334155; }\n"
    ".sidebar-title:backdrop { color: #64748b; }\n"
    ".count-badge:backdrop { color: #475569; }\n"
    "button.add-remote-btn:backdrop { color: #475569; }\n"
    ".pane-title:backdrop { color: #0f172a; }\n"
    ".pane-subtitle:backdrop { color: #64748b; }\n"
    ".pane-summary:backdrop { color: #64748b; }\n"
    ".pane-hint:backdrop { color: #94a3b8; }\n"
    ".remote-name:backdrop { color: #1e293b; }\n"
    ".remote-type:backdrop { color: #64748b; }\n"
    ".remote-placeholder:backdrop { color: #94a3b8; }\n"
    ".statusbar label:backdrop { color: #64748b; }\n"
    ".statusbar .status-text:backdrop { color: #475569; }\n"
    "treeview.file-view:backdrop { background-color: #ffffff; color: #1e293b; }\n"
    "treeview.file-view header button:backdrop { color: #64748b; }\n"
    "entry.path-entry:backdrop { color: #0f172a; }\n"
    "button.icon-button:backdrop { color: #475569; }\n";

static void load_css(void)
{
    GtkCssProvider *provider = gtk_css_provider_new();
    GError *error = NULL;
    if (!gtk_css_provider_load_from_data(provider, app_css, -1, &error)) {
        g_warning("CSS error: %s", error->message);
        g_clear_error(&error);
    }
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),
                                              GTK_STYLE_PROVIDER(provider),
                                              GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(provider);
}

/* ---- logo ------------------------------------------------------------- */

static gboolean draw_logo(GtkWidget *widget, cairo_t *cr, gpointer data)
{
    (void)data;
    int width = gtk_widget_get_allocated_width(widget);
    int height = gtk_widget_get_allocated_height(widget);
    double s = MIN(width, height);
    double x = (width - s) / 2.0;
    double y = (height - s) / 2.0;
    double r = s * 0.24;

    cairo_new_sub_path(cr);
    cairo_arc(cr, x + s - r, y + r, r, -G_PI / 2.0, 0);
    cairo_arc(cr, x + s - r, y + s - r, r, 0, G_PI / 2.0);
    cairo_arc(cr, x + r, y + s - r, r, G_PI / 2.0, G_PI);
    cairo_arc(cr, x + r, y + r, r, G_PI, 3.0 * G_PI / 2.0);
    cairo_close_path(cr);

    cairo_pattern_t *gradient = cairo_pattern_create_linear(x, y, x + s, y + s);
    cairo_pattern_add_color_stop_rgb(gradient, 0.0, 0.23, 0.51, 0.96);
    cairo_pattern_add_color_stop_rgb(gradient, 1.0, 0.05, 0.30, 0.80);
    cairo_set_source(cr, gradient);
    cairo_fill(cr);
    cairo_pattern_destroy(gradient);

    double cx = x + s / 2.0;
    double cy = y + s * 0.55;
    cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
    cairo_arc(cr, cx - s * 0.17, cy + s * 0.04, s * 0.12, 0, 2.0 * G_PI);
    cairo_fill(cr);
    cairo_arc(cr, cx - s * 0.02, cy - s * 0.06, s * 0.17, 0, 2.0 * G_PI);
    cairo_fill(cr);
    cairo_arc(cr, cx + s * 0.16, cy + s * 0.03, s * 0.13, 0, 2.0 * G_PI);
    cairo_fill(cr);

    double bx = cx - s * 0.28;
    double by = cy + s * 0.02;
    double bw = s * 0.57;
    double bh = s * 0.17;
    double br = bh / 2.0;
    cairo_new_sub_path(cr);
    cairo_arc(cr, bx + bw - br, by + br, br, -G_PI / 2.0, 0);
    cairo_arc(cr, bx + bw - br, by + bh - br, br, 0, G_PI / 2.0);
    cairo_arc(cr, bx + br, by + bh - br, br, G_PI / 2.0, G_PI);
    cairo_arc(cr, bx + br, by + br, br, G_PI, 3.0 * G_PI / 2.0);
    cairo_close_path(cr);
    cairo_fill(cr);
    return FALSE;
}

GtkWidget *cc_logo_new(int size)
{
    GtkWidget *area = gtk_drawing_area_new();
    gtk_widget_set_size_request(area, size, size);
    gtk_widget_set_halign(area, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(area, GTK_ALIGN_CENTER);
    g_signal_connect(area, "draw", G_CALLBACK(draw_logo), NULL);
    return area;
}

/* ---- status / helpers ------------------------------------------------- */

void cc_set_status(App *app, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char *msg = g_strdup_vprintf(fmt, ap);
    va_end(ap);
    if (app->status_label)
        gtk_label_set_text(GTK_LABEL(app->status_label), msg);
    g_free(msg);
}

void cc_set_active_pane(App *app, Pane *pane)
{
    if (!pane || app->active_pane == pane)
        return;
    if (app->active_pane && app->active_pane->root)
        gtk_style_context_remove_class(gtk_widget_get_style_context(app->active_pane->root), "active-pane");
    app->active_pane = pane;
    if (pane->root)
        gtk_style_context_add_class(gtk_widget_get_style_context(pane->root), "active-pane");
}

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

static char *join_relative(const char *base, const char *name)
{
    if (!base || !*base)
        return g_strdup(name);
    gsize len = strlen(base);
    while (len > 0 && base[len - 1] == '/')
        len--;
    if (len == 0)
        return g_strdup(name);
    char *prefix = g_strndup(base, len);
    char *result = g_strdup_printf("%s/%s", prefix, name);
    g_free(prefix);
    return result;
}

static char *remote_arg(const char *remote, const char *path)
{
    if (!remote)
        return g_strdup("");
    if (!path || !*path)
        return g_strdup_printf("%s:", remote);
    return g_strdup_printf("%s:%s", remote, path);
}

static char *pane_item_arg(Pane *pane, const char *name)
{
    if (pane->is_local) {
        const char *base = (pane->path && *pane->path) ? pane->path : g_get_home_dir();
        return g_build_filename(base, name, NULL);
    }
    char *rel = join_relative(pane->path, name);
    char *arg = remote_arg(pane->remote, rel);
    g_free(rel);
    return arg;
}

static Pane *other_pane(App *app, Pane *pane)
{
    return pane == &app->local ? &app->remote : &app->local;
}

static JobItem *job_item_new(const char *op, const char *src, const char *dst, const char *name, gboolean is_dir)
{
    JobItem *item = g_new0(JobItem, 1);
    item->op = g_strdup(op);
    item->src = g_strdup(src);
    item->dst = g_strdup(dst);
    item->name = g_strdup(name);
    item->is_dir = is_dir;
    return item;
}

static void job_item_free(gpointer data)
{
    JobItem *item = data;
    if (!item)
        return;
    g_free(item->op);
    g_free(item->src);
    g_free(item->dst);
    g_free(item->name);
    g_free(item);
}

/* ---- rclone discovery -------------------------------------------------- */

static gboolean rclone_usable(const char *path)
{
    if (!path || !*path || g_file_test(path, G_FILE_TEST_IS_DIR))
        return FALSE;
#ifdef G_OS_WIN32
    return g_file_test(path, G_FILE_TEST_IS_REGULAR);
#else
    return g_file_test(path, G_FILE_TEST_IS_EXECUTABLE);
#endif
}

void cc_rclone_path_set(App *app, const char *path)
{
    g_free(app->rclone_path);
    app->rclone_path = (path && *path) ? g_strdup(path) : NULL;
    if (app->status_right) {
        if (app->rclone_path) {
            char *text = g_strdup_printf("rclone: %s", app->rclone_path);
            gtk_label_set_text(GTK_LABEL(app->status_right), text);
            g_free(text);
        } else {
            gtk_label_set_text(GTK_LABEL(app->status_right), "rclone not found");
        }
    }
}

static char *find_rclone_on_system(void)
{
    char *saved = cc_settings_load_rclone();
    if (saved && rclone_usable(saved))
        return saved;
    g_free(saved);
    char *found = g_find_program_in_path("rclone");
    if (found && rclone_usable(found))
        return found;
    g_free(found);
    return NULL;
}

static void on_rclone_picked(const char *path, gpointer user_data)
{
    App *app = user_data;
    app->picker_open = FALSE;
    if (app->closing)
        return;
    if (!path) {
        cc_set_status(app, "rclone not found — install rclone or click Refresh to locate it");
        return;
    }
    if (!rclone_usable(path)) {
        cc_set_status(app, "That file cannot be used as rclone");
        return;
    }
    cc_settings_save_rclone(path);
    cc_rclone_path_set(app, path);
    cc_set_status(app, "Using rclone at %s", path);
    cc_pane_navigate(&app->local, g_get_home_dir());
    cc_refresh_remotes(app, app->selected_remote);
}

gboolean cc_require_rclone(App *app)
{
    if (rclone_usable(app->rclone_path))
        return TRUE;
    if (!app->window || app->closing)
        return FALSE;
    if (!app->picker_open) {
        app->picker_open = TRUE;
        cc_set_status(app, "rclone not found — choose the rclone executable");
        cc_rclone_picker_show(GTK_WINDOW(app->window), on_rclone_picked, app);
    }
    return FALSE;
}

/* ---- remotes ----------------------------------------------------------- */

typedef struct {
    App *app;
    GString *out;
    guint seq;
    char *select;
} RemotesCtx;

static void remotes_ctx_free(RemotesCtx *ctx)
{
    g_string_free(ctx->out, TRUE);
    g_free(ctx->select);
    g_free(ctx);
}

static void on_remotes_line(RcRun *run, gboolean is_stderr, const char *line, gpointer user_data)
{
    (void)run;
    RemotesCtx *ctx = user_data;
    if (!is_stderr) {
        g_string_append(ctx->out, line);
        g_string_append_c(ctx->out, '\n');
    }
}

static void on_remotes_exit(RcRun *run, gboolean cancelled, int exit_code, const char *stderr_text, gpointer user_data)
{
    RemotesCtx *ctx = user_data;
    App *app = ctx->app;
    if (app->remotes_run == run)
        app->remotes_run = NULL;
    if (app->closing || ctx->seq != app->remotes_seq) {
        remotes_ctx_free(ctx);
        return;
    }
    if (cancelled) {
        remotes_ctx_free(ctx);
        return;
    }
    if (exit_code != 0) {
        /* Never show rclone's config dump stdout here: it can contain tokens
         * and client secrets. Only redacted stderr is safe to display. */
        char *safe_details = cc_redact_text(stderr_text, NULL);
        char *msg = first_line_dup(safe_details);
        if (!msg || !*msg) {
            g_free(msg);
            msg = g_strdup_printf("Could not list remotes (rclone exited with status %d).", exit_code);
        }
        cc_set_status(app, "Could not list remotes");
        cc_error_dialog_show(GTK_WINDOW(app->window), "Could not list remotes", msg, safe_details);
        g_free(msg);
        g_free(safe_details);
        remotes_ctx_free(ctx);
        return;
    }

    GError *parse_error = NULL;
    GPtrArray *remotes = cc_parse_config_dump(ctx->out->str, &parse_error);
    if (!remotes) {
        char *msg = g_strdup_printf("Could not read rclone's remote configuration: %s",
                                    parse_error ? parse_error->message : "invalid response");
        char *safe_details = cc_redact_text(stderr_text, NULL);
        cc_set_status(app, "Could not list remotes");
        cc_error_dialog_show(GTK_WINDOW(app->window), "Could not list remotes", msg, safe_details);
        g_free(msg);
        g_free(safe_details);
        g_clear_error(&parse_error);
        remotes_ctx_free(ctx);
        return;
    }
    char *select = g_strdup(ctx->select);
    remotes_ctx_free(ctx);
    cc_sidebar_set_remotes(app, remotes, select);
    g_free(select);
}

void cc_refresh_remotes(App *app, const char *select_name)
{
    if (app->closing || !app->window)
        return;
    if (!rclone_usable(app->rclone_path)) {
        cc_require_rclone(app);
        return;
    }

    app->remotes_seq++;
    guint seq = app->remotes_seq;
    if (app->remotes_run) {
        RcRun *old = app->remotes_run;
        app->remotes_run = NULL;
        cc_rclone_cancel(old);
    }

    RemotesCtx *ctx = g_new0(RemotesCtx, 1);
    ctx->app = app;
    ctx->out = g_string_new(NULL);
    ctx->seq = seq;
    ctx->select = g_strdup(select_name ? select_name : "");
    const char *args[] = { "config", "dump", NULL };
    app->remotes_run = cc_rclone_run(app, args, on_remotes_line, on_remotes_exit, ctx);
}

void cc_startup_load(App *app)
{
    if (app->closing || !app->window)
        return;
    if (!rclone_usable(app->rclone_path)) {
        char *found = find_rclone_on_system();
        if (found)
            cc_rclone_path_set(app, found);
        g_free(found);
    }
    if (!rclone_usable(app->rclone_path)) {
        cc_require_rclone(app);
        return;
    }
    app->startup_done = TRUE;
    cc_pane_navigate(&app->local, g_get_home_dir());
    cc_refresh_remotes(app, app->selected_remote);
}

/* ---- transfer engine --------------------------------------------------- */

struct Transfer {
    App *app;
    GPtrArray *items;
    guint index;
    char *mode;
    char *title;
    char *dest_display;
    RcRun *run;
    gboolean cancel_requested;
    char *first_error;
};

static void transfer_free(Transfer *t)
{
    if (!t)
        return;
    if (t->items)
        g_ptr_array_unref(t->items);
    g_free(t->mode);
    g_free(t->title);
    g_free(t->dest_display);
    g_free(t->first_error);
    g_free(t);
}

static const char *mode_failure_title(const char *mode)
{
    if (g_strcmp0(mode, "copy") == 0)
        return "Copy failed";
    if (g_strcmp0(mode, "move") == 0)
        return "Move failed";
    if (g_strcmp0(mode, "sync") == 0)
        return "Sync failed";
    if (g_strcmp0(mode, "delete") == 0)
        return "Delete failed";
    if (g_strcmp0(mode, "mkdir") == 0)
        return "Could not create folder";
    return "Operation failed";
}

static void format_speed(double speed, char *buf, gsize len)
{
    if (speed < 1.0) {
        g_snprintf(buf, len, "0 B/s");
        return;
    }
    static const char *const units[] = { "B/s", "KB/s", "MB/s", "GB/s", "TB/s" };
    double value = speed;
    guint unit = 0;
    while (value >= 1024.0 && unit < G_N_ELEMENTS(units) - 1) {
        value /= 1024.0;
        unit++;
    }
    if (value >= 100.0)
        g_snprintf(buf, len, "%.0f %s", value, units[unit]);
    else
        g_snprintf(buf, len, "%.1f %s", value, units[unit]);
}

static void format_eta(gint64 eta, gboolean has_eta, char *buf, gsize len)
{
    if (!has_eta || eta < 0) {
        g_snprintf(buf, len, "ETA --:--");
        return;
    }
    if (eta >= 3600) {
        g_snprintf(buf, len, "ETA %" G_GINT64_FORMAT ":%02d:%02d", eta / 3600,
                   (int)((eta % 3600) / 60), (int)(eta % 60));
    } else {
        g_snprintf(buf, len, "ETA %02d:%02d", (int)(eta / 60), (int)(eta % 60));
    }
}

static void transfer_set_progress(Transfer *t, double fraction, const char *speed_text)
{
    App *app = t->app;
    if (fraction < 0.0)
        fraction = 0.0;
    if (fraction > 1.0)
        fraction = 1.0;
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(app->transfer_progress), fraction);
    char buf[32];
    g_snprintf(buf, sizeof buf, "%d%%", (int)(fraction * 100.0 + 0.5));
    gtk_label_set_text(GTK_LABEL(app->transfer_percent), buf);
    if (speed_text)
        gtk_label_set_text(GTK_LABEL(app->transfer_speed), speed_text);
}

static void transfer_update_detail(Transfer *t)
{
    App *app = t->app;
    guint n = t->items->len;
    JobItem *it = t->index < n ? g_ptr_array_index(t->items, t->index) : NULL;
    if (!it || !app->transfer_detail)
        return;

    char *detail = NULL;
    if (g_strcmp0(t->mode, "copy") == 0 || g_strcmp0(t->mode, "move") == 0)
        detail = g_strdup_printf("Item %u of %u · %s → %s", t->index + 1, n, it->name, t->dest_display);
    else if (g_strcmp0(t->mode, "sync") == 0)
        detail = g_strdup_printf("→ %s", t->dest_display);
    else if (g_strcmp0(t->mode, "delete") == 0)
        detail = g_strdup_printf("Item %u of %u · %s", t->index + 1, n, it->name);
    else if (g_strcmp0(t->mode, "mkdir") == 0)
        detail = g_strdup_printf("\"%s\" in %s", it->name, t->dest_display);
    if (detail) {
        gtk_label_set_text(GTK_LABEL(app->transfer_detail), detail);
        g_free(detail);
    }
}

static void transfer_apply_stats(Transfer *t, const RcStats *st)
{
    double item_frac = 0.0;
    if (st->total_bytes > 0)
        item_frac = (double)st->bytes / (double)st->total_bytes;
    else if (st->total_transfers > 0)
        item_frac = (double)st->transfers / (double)st->total_transfers;
    if (item_frac < 0.0)
        item_frac = 0.0;
    if (item_frac > 1.0)
        item_frac = 1.0;

    double overall = ((double)t->index + item_frac) / (double)t->items->len;
    char speed[32], eta[32], text[80];
    format_speed(st->speed, speed, sizeof speed);
    format_eta(st->eta, st->has_eta, eta, sizeof eta);
    g_snprintf(text, sizeof text, "%s · %s", speed, eta);
    transfer_set_progress(t, overall, text);
}

static void on_transfer_cancel(GtkButton *button, App *app);

static void transfer_complete(Transfer *t, gboolean success, gboolean cancelled)
{
    App *app = t->app;
    char *mode = g_strdup(t->mode);
    char *dest = g_strdup(t->dest_display ? t->dest_display : "");
    guint count = t->items->len;
    char *first_name = NULL;
    if (count > 0) {
        JobItem *it = g_ptr_array_index(t->items, 0);
        first_name = g_strdup(it->name ? it->name : "");
    }

    app->transfer = NULL;
    transfer_free(t);
    gtk_widget_hide(app->transfer_bar);
    gtk_button_set_label(GTK_BUTTON(app->transfer_cancel), "Cancel");
    gtk_widget_set_sensitive(app->transfer_cancel, TRUE);

    if (app->close_when_idle && !app->closing) {
        app->closing = TRUE;
        if (app->remotes_run) {
            RcRun *r = app->remotes_run;
            app->remotes_run = NULL;
            cc_rclone_cancel(r);
        }
        app->remotes_seq++;
        if (app->local.load_run) {
            RcRun *r = app->local.load_run;
            app->local.load_run = NULL;
            app->local.load_seq++;
            cc_rclone_cancel(r);
        }
        if (app->remote.load_run) {
            RcRun *r = app->remote.load_run;
            app->remote.load_run = NULL;
            app->remote.load_seq++;
            cc_rclone_cancel(r);
        }
        gtk_widget_destroy(app->window);
        g_free(mode);
        g_free(dest);
        g_free(first_name);
        return;
    }

    if (!app->closing) {
        cc_pane_reload(&app->local);
        if (app->remote.remote)
            cc_pane_reload(&app->remote);
    }

    if (app->closing) {
        /* nothing to report */
    } else if (cancelled) {
        cc_set_status(app, "Transfer cancelled");
    } else if (success) {
        if (g_strcmp0(mode, "copy") == 0)
            cc_set_status(app, "Copied %u item%s to %s", count, count == 1 ? "" : "s", dest);
        else if (g_strcmp0(mode, "move") == 0)
            cc_set_status(app, "Moved %u item%s to %s", count, count == 1 ? "" : "s", dest);
        else if (g_strcmp0(mode, "sync") == 0)
            cc_set_status(app, "Synced to %s", dest);
        else if (g_strcmp0(mode, "delete") == 0)
            cc_set_status(app, "Deleted %u item%s", count, count == 1 ? "" : "s");
        else if (g_strcmp0(mode, "mkdir") == 0)
            cc_set_status(app, "Created folder %s", first_name ? first_name : "");
    } else {
        cc_set_status(app, "%s", mode_failure_title(mode));
    }

    g_free(mode);
    g_free(dest);
    g_free(first_name);
}

static void on_transfer_line(RcRun *run, gboolean is_stderr, const char *line, gpointer user_data)
{
    (void)run;
    (void)is_stderr;
    Transfer *t = user_data;
    RcLogLine log;
    if (!cc_parse_log_line(line, &log))
        return;
    if (log.level && g_strcmp0(log.level, "error") == 0 && !t->first_error)
        t->first_error = g_strdup(log.msg && *log.msg ? log.msg : "rclone reported an error");
    if (log.stats.present &&
        (g_strcmp0(t->mode, "copy") == 0 || g_strcmp0(t->mode, "move") == 0 ||
         g_strcmp0(t->mode, "sync") == 0)) {
        transfer_apply_stats(t, &log.stats);
    }
    cc_log_line_clear(&log);
}

static void transfer_start_next(Transfer *t);

static void on_transfer_exit(RcRun *run, gboolean cancelled, int exit_code, const char *stderr_text, gpointer user_data)
{
    Transfer *t = user_data;
    App *app = t->app;
    if (t->run == run)
        t->run = NULL;

    if (cancelled || t->cancel_requested) {
        transfer_complete(t, FALSE, TRUE);
        return;
    }

    if (exit_code != 0) {
        char *title = g_strdup(mode_failure_title(t->mode));
        char *msg = NULL;
        if (t->first_error && *t->first_error) {
            msg = g_strdup(t->first_error);
        } else {
            msg = first_line_dup(stderr_text);
            if (!msg || !*msg) {
                g_free(msg);
                msg = g_strdup_printf("rclone exited with status %d.", exit_code);
            }
        }
        char *details = g_strdup(stderr_text);
        transfer_complete(t, FALSE, FALSE);
        if (!app->closing)
            cc_error_dialog_show(GTK_WINDOW(app->window), title, msg, details);
        g_free(title);
        g_free(msg);
        g_free(details);
        return;
    }

    t->index++;
    if (t->index >= t->items->len) {
        transfer_complete(t, TRUE, FALSE);
        return;
    }
    transfer_start_next(t);
}

static void transfer_start_next(Transfer *t)
{
    if (t->cancel_requested) {
        transfer_complete(t, FALSE, TRUE);
        return;
    }
    if (t->index >= t->items->len) {
        transfer_complete(t, TRUE, FALSE);
        return;
    }

    JobItem *it = g_ptr_array_index(t->items, t->index);
    const char *args[12];
    guint argc = 0;

    if (g_strcmp0(it->op, "copy") == 0 || g_strcmp0(it->op, "move") == 0 || g_strcmp0(it->op, "sync") == 0) {
        args[argc++] = it->op;
        args[argc++] = it->src;
        args[argc++] = it->dst;
        args[argc++] = "--use-json-log";
        args[argc++] = "--stats";
        args[argc++] = "1s";
        args[argc++] = "--stats-log-level";
        args[argc++] = "NOTICE";
        args[argc++] = "--skip-links";
        args[argc++] = NULL;
    } else if (g_strcmp0(it->op, "delete") == 0) {
        args[argc++] = it->is_dir ? "purge" : "deletefile";
        args[argc++] = it->src;
        args[argc++] = "--use-json-log";
        args[argc++] = NULL;
    } else if (g_strcmp0(it->op, "mkdir") == 0) {
        args[argc++] = "mkdir";
        args[argc++] = it->src;
        args[argc++] = "--use-json-log";
        args[argc++] = NULL;
    } else {
        t->index++;
        transfer_start_next(t);
        return;
    }

    transfer_update_detail(t);
    double overall = (double)t->index / (double)t->items->len;
    char speed[64];
    if (g_strcmp0(it->op, "copy") == 0 || g_strcmp0(it->op, "move") == 0 || g_strcmp0(it->op, "sync") == 0) {
        g_snprintf(speed, sizeof speed, "Preparing… · Item %u/%u", t->index + 1, t->items->len);
        transfer_set_progress(t, overall, speed);
    } else {
        g_snprintf(speed, sizeof speed, "Working… · Item %u/%u", t->index + 1, t->items->len);
        transfer_set_progress(t, overall, speed);
    }

    g_clear_pointer(&t->first_error, g_free);
    t->run = cc_rclone_run(t->app, args, on_transfer_line, on_transfer_exit, t);
}

static void start_transfer(App *app, const char *mode, GPtrArray *items, const char *dest_display, const char *title)
{
    Transfer *t = g_new0(Transfer, 1);
    t->app = app;
    t->items = items;
    t->mode = g_strdup(mode);
    t->title = g_strdup(title);
    t->dest_display = g_strdup(dest_display ? dest_display : "");
    app->transfer = t;

    gtk_label_set_text(GTK_LABEL(app->transfer_title), title);
    gtk_label_set_text(GTK_LABEL(app->transfer_detail), "");
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(app->transfer_progress), 0.0);
    gtk_label_set_text(GTK_LABEL(app->transfer_percent), "0%");
    gtk_label_set_text(GTK_LABEL(app->transfer_speed), "Preparing…");
    gtk_button_set_label(GTK_BUTTON(app->transfer_cancel), "Cancel");
    gtk_widget_set_sensitive(app->transfer_cancel, TRUE);
    gtk_widget_show_all(app->transfer_bar);
    cc_set_status(app, "%s", title);
    transfer_start_next(t);
}

static void on_transfer_cancel(GtkButton *button, App *app)
{
    (void)button;
    Transfer *t = app->transfer;
    if (!t || t->cancel_requested)
        return;
    t->cancel_requested = TRUE;
    gtk_button_set_label(GTK_BUTTON(app->transfer_cancel), "Cancelling…");
    gtk_widget_set_sensitive(app->transfer_cancel, FALSE);
    cc_set_status(app, "Cancelling…");
    if (t->run)
        cc_rclone_cancel(t->run);
}

/* ---- preview / sync ---------------------------------------------------- */

typedef struct {
    App *app;
    GString *dry_log;
    GString *dest_out;
    char *src_arg;
    char *dst_arg;
    char *src_display;
    char *dst_display;
    RcRun *run;
    gint stage;
} PreviewCtx;

static void preview_ctx_free(PreviewCtx *ctx)
{
    if (!ctx)
        return;
    g_string_free(ctx->dry_log, TRUE);
    g_string_free(ctx->dest_out, TRUE);
    g_free(ctx->src_arg);
    g_free(ctx->dst_arg);
    g_free(ctx->src_display);
    g_free(ctx->dst_display);
    g_free(ctx);
}

static void on_preview_line(RcRun *run, gboolean is_stderr, const char *line, gpointer user_data)
{
    (void)run;
    PreviewCtx *ctx = user_data;
    if (ctx->stage == 1) {
        if (is_stderr) {
            g_string_append(ctx->dry_log, line);
            g_string_append_c(ctx->dry_log, '\n');
        }
    } else if (!is_stderr) {
        g_string_append(ctx->dest_out, line);
        g_string_append_c(ctx->dest_out, '\n');
    }
}

static void on_preview_exit(RcRun *run, gboolean cancelled, int exit_code, const char *stderr_text, gpointer user_data)
{
    PreviewCtx *ctx = user_data;
    App *app = ctx->app;
    if (ctx->run == run)
        ctx->run = NULL;

    if (app->closing || app->preview_ctx != ctx) {
        if (app->preview_ctx == ctx)
            app->preview_ctx = NULL;
        preview_ctx_free(ctx);
        return;
    }
    if (cancelled) {
        app->preview_ctx = NULL;
        preview_ctx_free(ctx);
        return;
    }

    if (ctx->stage == 1) {
        if (exit_code != 0) {
            char *msg = first_line_dup(stderr_text);
            if (!msg || !*msg) {
                g_free(msg);
                msg = g_strdup_printf("rclone could not prepare the preview (status %d).", exit_code);
            }
            char *details = g_strdup(stderr_text);
            app->preview_ctx = NULL;
            preview_ctx_free(ctx);
            cc_set_status(app, "Sync preview failed");
            cc_error_dialog_show(GTK_WINDOW(app->window), "Sync preview failed", msg, details);
            g_free(msg);
            g_free(details);
            return;
        }
        ctx->stage = 2;
        cc_set_status(app, "Checking destination for sync preview…");
        const char *args[] = { "lsjson", ctx->dst_arg, "-R", "--files-only", "--skip-links", NULL };
        ctx->run = cc_rclone_run(app, args, on_preview_line, on_preview_exit, ctx);
        return;
    }

    const char *dest_json = exit_code == 0 ? ctx->dest_out->str : "[]";
    GError *error = NULL;
    PreviewResult *preview = cc_parse_preview(ctx->dry_log->str, dest_json, &error);
    app->preview_ctx = NULL;
    if (!preview) {
        char *msg = g_strdup_printf("Could not read the sync preview: %s",
                                    error ? error->message : "invalid response");
        char *details = g_strdup(stderr_text);
        cc_set_status(app, "Sync preview failed");
        cc_error_dialog_show(GTK_WINDOW(app->window), "Sync preview failed", msg, details);
        g_free(msg);
        g_free(details);
        g_clear_error(&error);
        preview_ctx_free(ctx);
        return;
    }

    char *src_display = g_strdup(ctx->src_display);
    char *dst_display = g_strdup(ctx->dst_display);
    char *src_arg = g_strdup(ctx->src_arg);
    char *dst_arg = g_strdup(ctx->dst_arg);
    preview_ctx_free(ctx);
    if (app->closing) {
        cc_preview_free(preview);
        g_free(src_display);
        g_free(dst_display);
        g_free(src_arg);
        g_free(dst_arg);
        return;
    }
    cc_set_status(app, "Review the sync preview");
    cc_sync_preview_dialog_show(app, preview, src_display, dst_display, src_arg, dst_arg);
    g_free(src_display);
    g_free(dst_display);
    g_free(src_arg);
    g_free(dst_arg);
}

void cc_start_sync(App *app, const char *src, const char *dst, const char *dst_display)
{
    if (app->closing || app->transfer)
        return;
    if (!cc_require_rclone(app))
        return;

    GPtrArray *items = g_ptr_array_new_with_free_func(job_item_free);
    g_ptr_array_add(items, job_item_new("sync", src, dst, "Sync", TRUE));
    char *title = g_strdup_printf("Syncing to %s", dst_display ? dst_display : "");
    start_transfer(app, "sync", items, dst_display, title);
    g_free(title);
}

/* ---- toolbar actions --------------------------------------------------- */

static gboolean can_start_operation(App *app)
{
    if (app->transfer) {
        cc_set_status(app, "A transfer is already running");
        return FALSE;
    }
    if (app->preview_ctx) {
        cc_set_status(app, "A sync preview is already in progress");
        return FALSE;
    }
    return cc_require_rclone(app);
}

static Pane *pane_with_selection(App *app)
{
    Pane *active = app->active_pane ? app->active_pane : &app->local;
    if (cc_pane_selected_count(active) > 0)
        return active;
    Pane *other = other_pane(app, active);
    if (cc_pane_selected_count(other) > 0)
        return other;
    return NULL;
}

static void start_copy_or_move(App *app, gboolean move)
{
    if (!can_start_operation(app))
        return;
    Pane *src = pane_with_selection(app);
    if (!src) {
        cc_set_status(app, "Select one or more items to %s", move ? "move" : "copy");
        return;
    }
    Pane *dst = other_pane(app, src);
    if (!dst->is_local && !dst->remote) {
        cc_set_status(app, "Select a remote first");
        return;
    }

    GPtrArray *selected = cc_pane_selected_entries(src);
    if (selected->len == 0) {
        g_ptr_array_unref(selected);
        cc_set_status(app, "Select one or more items to %s", move ? "move" : "copy");
        return;
    }

    const char *mode = move ? "move" : "copy";
    GPtrArray *items = g_ptr_array_new_with_free_func(job_item_free);
    for (guint i = 0; i < selected->len; i++) {
        FileEntry *e = g_ptr_array_index(selected, i);
        char *src_arg = pane_item_arg(src, e->name);
        char *dst_arg = e->is_dir ? pane_item_arg(dst, e->name) : cc_pane_display_path(dst);
        g_ptr_array_add(items, job_item_new(mode, src_arg, dst_arg, e->name, e->is_dir));
        g_free(src_arg);
        g_free(dst_arg);
    }
    guint count = selected->len;
    g_ptr_array_unref(selected);

    char *dest_display = cc_pane_display_path(dst);
    char *title = g_strdup_printf("%s %u item%s", move ? "Moving" : "Copying", count, count == 1 ? "" : "s");
    start_transfer(app, mode, items, dest_display, title);
    g_free(title);
    g_free(dest_display);
}

static void on_copy_clicked(GtkButton *button, App *app)
{
    (void)button;
    start_copy_or_move(app, FALSE);
}

static void on_move_clicked(GtkButton *button, App *app)
{
    (void)button;
    start_copy_or_move(app, TRUE);
}

typedef struct {
    App *app;
    Pane *src;
    GPtrArray *items;
} DeleteCtx;

static void delete_ctx_free(gpointer data)
{
    DeleteCtx *dc = data;
    if (!dc)
        return;
    if (dc->items)
        g_ptr_array_unref(dc->items);
    g_free(dc);
}

static void on_delete_confirmed(gpointer user_data)
{
    DeleteCtx *dc = user_data;
    if (!can_start_operation(dc->app))
        return;
    GPtrArray *items = dc->items;
    dc->items = NULL;
    guint count = items->len;
    char *title = g_strdup_printf("Deleting %u item%s", count, count == 1 ? "" : "s");
    char *dest = cc_pane_display_path(dc->src);
    start_transfer(dc->app, "delete", items, dest, title);
    g_free(title);
    g_free(dest);
}

static void on_delete_clicked(GtkButton *button, App *app)
{
    (void)button;
    if (!can_start_operation(app))
        return;
    Pane *src = pane_with_selection(app);
    if (!src) {
        cc_set_status(app, "Select one or more items to delete");
        return;
    }
    GPtrArray *selected = cc_pane_selected_entries(src);
    if (selected->len == 0) {
        g_ptr_array_unref(selected);
        cc_set_status(app, "Select one or more items to delete");
        return;
    }

    guint n = selected->len;
    guint dirs = 0;
    guint files = 0;
    const char **names = g_new0(const char *, n + 1);
    GPtrArray *items = g_ptr_array_new_with_free_func(job_item_free);
    for (guint i = 0; i < n; i++) {
        FileEntry *e = g_ptr_array_index(selected, i);
        if (e->is_dir)
            dirs++;
        else
            files++;
        char *arg = pane_item_arg(src, e->name);
        g_ptr_array_add(items, job_item_new("delete", arg, NULL, e->name, e->is_dir));
        g_free(arg);
        names[i] = e->name;
    }
    g_ptr_array_unref(selected);

    DeleteCtx *dc = g_new0(DeleteCtx, 1);
    dc->app = app;
    dc->src = src;
    dc->items = items;
    char *location = cc_pane_display_path(src);
    cc_delete_confirm_show(GTK_WINDOW(app->window), location, names, n, dirs, files,
                           on_delete_confirmed, dc, delete_ctx_free);
    g_free(names);
    g_free(location);
}

typedef struct {
    App *app;
    Pane *pane;
    char *display;
} NewFolderCtx;

static void new_folder_ctx_free(gpointer data)
{
    NewFolderCtx *ctx = data;
    if (!ctx)
        return;
    g_free(ctx->display);
    g_free(ctx);
}

static void on_new_folder_ok(const char *name, gpointer user_data)
{
    NewFolderCtx *ctx = user_data;
    App *app = ctx->app;
    if (!can_start_operation(app))
        return;
    char *target = pane_item_arg(ctx->pane, name);
    GPtrArray *items = g_ptr_array_new_with_free_func(job_item_free);
    g_ptr_array_add(items, job_item_new("mkdir", target, NULL, name, TRUE));
    char *title = g_strdup("Creating folder");
    start_transfer(app, "mkdir", items, ctx->display, title);
    g_free(title);
    g_free(target);
}

static void on_new_folder_clicked(GtkButton *button, App *app)
{
    (void)button;
    if (!can_start_operation(app))
        return;
    Pane *pane = app->active_pane ? app->active_pane : &app->local;
    if (!pane->is_local && !pane->remote) {
        cc_set_status(app, "Select a remote first");
        return;
    }
    NewFolderCtx *ctx = g_new0(NewFolderCtx, 1);
    ctx->app = app;
    ctx->pane = pane;
    ctx->display = cc_pane_display_path(pane);
    cc_new_folder_dialog_show(GTK_WINDOW(app->window), ctx->display, on_new_folder_ok,
                              ctx, new_folder_ctx_free);
}

static void on_sync_clicked(GtkButton *button, App *app)
{
    (void)button;
    if (app->transfer) {
        cc_set_status(app, "A transfer is already running");
        return;
    }
    if (app->preview_ctx) {
        cc_set_status(app, "A sync preview is already in progress");
        return;
    }
    if (!cc_require_rclone(app))
        return;

    Pane *src = app->active_pane ? app->active_pane : &app->local;
    Pane *dst = other_pane(app, src);
    if (!src->is_local && !src->remote) {
        cc_set_status(app, "Select a remote first");
        return;
    }
    if (!dst->is_local && !dst->remote) {
        cc_set_status(app, "Select a remote first");
        return;
    }

    PreviewCtx *ctx = g_new0(PreviewCtx, 1);
    ctx->app = app;
    ctx->dry_log = g_string_new(NULL);
    ctx->dest_out = g_string_new(NULL);
    ctx->src_arg = cc_pane_display_path(src);
    ctx->dst_arg = cc_pane_display_path(dst);
    ctx->src_display = g_strdup(ctx->src_arg);
    ctx->dst_display = g_strdup(ctx->dst_arg);
    ctx->stage = 1;
    app->preview_ctx = ctx;
    cc_set_status(app, "Preparing sync preview…");
    const char *args[] = { "sync", ctx->src_arg, ctx->dst_arg, "--dry-run", "-v", "--use-json-log", "--skip-links", NULL };
    ctx->run = cc_rclone_run(app, args, on_preview_line, on_preview_exit, ctx);
}

static void on_refresh_clicked(GtkButton *button, App *app)
{
    (void)button;
    if (app->transfer) {
        cc_set_status(app, "Please wait for the current transfer to finish");
        return;
    }
    if (app->preview_ctx) {
        cc_set_status(app, "Please wait for the sync preview to finish");
        return;
    }
    if (!rclone_usable(app->rclone_path)) {
        char *found = find_rclone_on_system();
        if (!found) {
            cc_require_rclone(app);
            return;
        }
        cc_rclone_path_set(app, found);
        g_free(found);
    }
    if (!app->startup_done) {
        cc_startup_load(app);
        return;
    }
    cc_pane_reload(&app->local);
    cc_refresh_remotes(app, app->selected_remote);
    cc_set_status(app, "Refreshed");
}

static void on_about_clicked(GtkButton *button, App *app)
{
    (void)button;
    cc_about_dialog_show(GTK_WINDOW(app->window));
}

/* ---- toolbar / chrome -------------------------------------------------- */

static GtkWidget *tool_button_new(const char *icon_name, const char *label, const char *tooltip)
{
    GtkWidget *button = gtk_button_new_with_label(label);
    gtk_button_set_image(GTK_BUTTON(button), gtk_image_new_from_icon_name(icon_name, GTK_ICON_SIZE_BUTTON));
    gtk_button_set_always_show_image(GTK_BUTTON(button), TRUE);
    gtk_widget_set_tooltip_text(button, tooltip);
    gtk_widget_set_can_focus(button, FALSE);
    gtk_style_context_add_class(gtk_widget_get_style_context(button), "toolbar-button");
    return button;
}

static void toolbar_add_separator(GtkWidget *bar)
{
    GtkWidget *sep = gtk_separator_new(GTK_ORIENTATION_VERTICAL);
    gtk_style_context_add_class(gtk_widget_get_style_context(sep), "toolbar-sep");
    gtk_box_pack_start(GTK_BOX(bar), sep, FALSE, FALSE, 6);
}

static GtkWidget *build_toolbar(App *app)
{
    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    gtk_style_context_add_class(gtk_widget_get_style_context(bar), "toolbar");

    GtkWidget *copy = tool_button_new("edit-copy-symbolic", "Copy", "Copy selected items to the other pane");
    gtk_style_context_add_class(gtk_widget_get_style_context(copy), "primary");
    g_signal_connect(copy, "clicked", G_CALLBACK(on_copy_clicked), app);
    gtk_box_pack_start(GTK_BOX(bar), copy, FALSE, FALSE, 0);

    GtkWidget *sync = tool_button_new("emblem-synchronizing", "Sync…", "Preview and sync the active folder to the other pane");
    g_signal_connect(sync, "clicked", G_CALLBACK(on_sync_clicked), app);
    gtk_box_pack_start(GTK_BOX(bar), sync, FALSE, FALSE, 0);
    toolbar_add_separator(bar);

    GtkWidget *move = tool_button_new("go-jump-symbolic", "Move", "Move selected items to the other pane");
    g_signal_connect(move, "clicked", G_CALLBACK(on_move_clicked), app);
    gtk_box_pack_start(GTK_BOX(bar), move, FALSE, FALSE, 0);

    GtkWidget *del = tool_button_new("edit-delete-symbolic", "Delete", "Delete selected items");
    gtk_style_context_add_class(gtk_widget_get_style_context(del), "danger");
    g_signal_connect(del, "clicked", G_CALLBACK(on_delete_clicked), app);
    gtk_box_pack_start(GTK_BOX(bar), del, FALSE, FALSE, 0);
    toolbar_add_separator(bar);

    GtkWidget *new_folder = tool_button_new("folder-new-symbolic", "New folder", "Create a folder in the active pane");
    g_signal_connect(new_folder, "clicked", G_CALLBACK(on_new_folder_clicked), app);
    gtk_box_pack_start(GTK_BOX(bar), new_folder, FALSE, FALSE, 0);
    toolbar_add_separator(bar);

    GtkWidget *refresh = tool_button_new("view-refresh-symbolic", "Refresh", "Reload both panes and the remote list");
    g_signal_connect(refresh, "clicked", G_CALLBACK(on_refresh_clicked), app);
    gtk_box_pack_start(GTK_BOX(bar), refresh, FALSE, FALSE, 0);

    GtkWidget *about = tool_button_new("help-about-symbolic", "About", "About CloudCopy");
    g_signal_connect(about, "clicked", G_CALLBACK(on_about_clicked), app);
    gtk_box_pack_end(GTK_BOX(bar), about, FALSE, FALSE, 0);

    return bar;
}

static GtkWidget *build_headerbar(void)
{
    GtkWidget *bar = gtk_header_bar_new();
    gtk_header_bar_set_show_close_button(GTK_HEADER_BAR(bar), TRUE);

    GtkWidget *title = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 9);
    gtk_widget_set_valign(title, GTK_ALIGN_CENTER);
    GtkWidget *logo = cc_logo_new(26);
    gtk_widget_set_valign(logo, GTK_ALIGN_CENTER);
    GtkWidget *text = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_valign(text, GTK_ALIGN_CENTER);
    GtkWidget *name = gtk_label_new(CC_APP_NAME);
    gtk_style_context_add_class(gtk_widget_get_style_context(name), "app-title");
    gtk_label_set_xalign(GTK_LABEL(name), 0.0f);
    GtkWidget *subtitle = gtk_label_new("rclone file manager");
    gtk_style_context_add_class(gtk_widget_get_style_context(subtitle), "app-subtitle");
    gtk_label_set_xalign(GTK_LABEL(subtitle), 0.0f);
    gtk_box_pack_start(GTK_BOX(text), name, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(text), subtitle, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(title), logo, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(title), text, FALSE, FALSE, 0);
    gtk_header_bar_set_custom_title(GTK_HEADER_BAR(bar), title);
    return bar;
}

static GtkWidget *build_transfer_bar(App *app)
{
    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_style_context_add_class(gtk_widget_get_style_context(bar), "transfer-bar");
    app->transfer_bar = bar;

    GtkWidget *info = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
    gtk_widget_set_size_request(info, 250, -1);
    gtk_widget_set_valign(info, GTK_ALIGN_CENTER);
    app->transfer_title = gtk_label_new("");
    gtk_style_context_add_class(gtk_widget_get_style_context(app->transfer_title), "transfer-title");
    gtk_label_set_xalign(GTK_LABEL(app->transfer_title), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(app->transfer_title), PANGO_ELLIPSIZE_END);
    app->transfer_detail = gtk_label_new("");
    gtk_style_context_add_class(gtk_widget_get_style_context(app->transfer_detail), "transfer-detail");
    gtk_label_set_xalign(GTK_LABEL(app->transfer_detail), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(app->transfer_detail), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(info), app->transfer_title, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(info), app->transfer_detail, FALSE, FALSE, 0);

    app->transfer_progress = gtk_progress_bar_new();
    gtk_progress_bar_set_show_text(GTK_PROGRESS_BAR(app->transfer_progress), FALSE);
    gtk_widget_set_hexpand(app->transfer_progress, TRUE);
    gtk_widget_set_valign(app->transfer_progress, GTK_ALIGN_CENTER);
    gtk_widget_set_size_request(app->transfer_progress, 160, -1);

    app->transfer_percent = gtk_label_new("0%");
    gtk_style_context_add_class(gtk_widget_get_style_context(app->transfer_percent), "transfer-percent");
    gtk_widget_set_size_request(app->transfer_percent, 42, -1);
    gtk_widget_set_valign(app->transfer_percent, GTK_ALIGN_CENTER);
    gtk_label_set_xalign(GTK_LABEL(app->transfer_percent), 1.0f);

    app->transfer_speed = gtk_label_new("");
    gtk_style_context_add_class(gtk_widget_get_style_context(app->transfer_speed), "transfer-speed");
    gtk_widget_set_size_request(app->transfer_speed, 190, -1);
    gtk_widget_set_valign(app->transfer_speed, GTK_ALIGN_CENTER);
    gtk_label_set_xalign(GTK_LABEL(app->transfer_speed), 1.0f);

    app->transfer_cancel = gtk_button_new_with_label("Cancel");
    gtk_style_context_add_class(gtk_widget_get_style_context(app->transfer_cancel), "cancel-button");
    gtk_widget_set_valign(app->transfer_cancel, GTK_ALIGN_CENTER);
    gtk_widget_set_can_focus(app->transfer_cancel, FALSE);
    g_signal_connect(app->transfer_cancel, "clicked", G_CALLBACK(on_transfer_cancel), app);

    gtk_box_pack_start(GTK_BOX(bar), info, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), app->transfer_progress, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(bar), app->transfer_percent, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), app->transfer_speed, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), app->transfer_cancel, FALSE, FALSE, 0);
    return bar;
}

static GtkWidget *build_statusbar(App *app)
{
    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_style_context_add_class(gtk_widget_get_style_context(bar), "statusbar");

    app->status_label = gtk_label_new("Ready");
    gtk_style_context_add_class(gtk_widget_get_style_context(app->status_label), "status-text");
    gtk_label_set_xalign(GTK_LABEL(app->status_label), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(app->status_label), PANGO_ELLIPSIZE_END);
    gtk_widget_set_hexpand(app->status_label, TRUE);

    app->status_right = gtk_label_new(app->rclone_path ? "rclone" : "rclone not found");
    gtk_label_set_xalign(GTK_LABEL(app->status_right), 1.0f);
    gtk_label_set_ellipsize(GTK_LABEL(app->status_right), PANGO_ELLIPSIZE_MIDDLE);

    gtk_box_pack_start(GTK_BOX(bar), app->status_label, TRUE, TRUE, 0);
    gtk_box_pack_end(GTK_BOX(bar), app->status_right, FALSE, FALSE, 0);
    return bar;
}

static void cancel_async_work(App *app)
{
    app->remotes_seq++;
    if (app->remotes_run) {
        RcRun *r = app->remotes_run;
        app->remotes_run = NULL;
        cc_rclone_cancel(r);
    }
    app->local.load_seq++;
    if (app->local.load_run) {
        RcRun *r = app->local.load_run;
        app->local.load_run = NULL;
        cc_rclone_cancel(r);
    }
    app->remote.load_seq++;
    if (app->remote.load_run) {
        RcRun *r = app->remote.load_run;
        app->remote.load_run = NULL;
        cc_rclone_cancel(r);
    }
    if (app->preview_ctx) {
        PreviewCtx *ctx = app->preview_ctx;
        if (ctx->run) {
            RcRun *r = ctx->run;
            ctx->run = NULL;
            cc_rclone_cancel(r);
        }
    }
}

static gboolean on_window_delete(GtkWidget *widget, GdkEvent *event, App *app)
{
    (void)widget;
    (void)event;
    if (app->closing)
        return FALSE;
    if (app->transfer) {
        app->close_when_idle = TRUE;
        Transfer *t = app->transfer;
        if (!t->cancel_requested) {
            t->cancel_requested = TRUE;
            if (app->transfer_cancel) {
                gtk_button_set_label(GTK_BUTTON(app->transfer_cancel), "Cancelling…");
                gtk_widget_set_sensitive(app->transfer_cancel, FALSE);
            }
            cc_set_status(app, "Cancelling before closing…");
            if (t->run)
                cc_rclone_cancel(t->run);
        }
        return TRUE;
    }
    app->closing = TRUE;
    cancel_async_work(app);
    return FALSE;
}

static void on_activate(GtkApplication *gapp, gpointer user_data)
{
    App *app = user_data;
    app->gapp = gapp;
    if (app->window) {
        gtk_window_present(GTK_WINDOW(app->window));
        return;
    }

    load_css();
    GtkWidget *window = gtk_application_window_new(gapp);
    app->window = window;
    gtk_window_set_title(GTK_WINDOW(window), CC_APP_NAME);
    gtk_window_set_default_size(GTK_WINDOW(window), 1180, 760);
    gtk_widget_set_size_request(window, 960, 600);
    gtk_window_set_position(GTK_WINDOW(window), GTK_WIN_POS_CENTER);
    gtk_window_set_icon_name(GTK_WINDOW(window), "folder-remote");
    g_signal_connect(window, "delete-event", G_CALLBACK(on_window_delete), app);

    GtkWidget *header = build_headerbar();
    gtk_window_set_titlebar(GTK_WINDOW(window), header);
    gtk_widget_show_all(header);

    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(window), root);

    gtk_box_pack_start(GTK_BOX(root), build_toolbar(app), FALSE, FALSE, 0);

    GtkWidget *main_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_vexpand(main_box, TRUE);
    GtkWidget *panes = cc_panes_new(app);
    GtkWidget *sidebar = cc_sidebar_new(app);
    gtk_box_pack_start(GTK_BOX(main_box), sidebar, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(main_box), panes, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(root), main_box, TRUE, TRUE, 0);

    gtk_box_pack_start(GTK_BOX(root), build_transfer_bar(app), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), build_statusbar(app), FALSE, FALSE, 0);

    gtk_widget_show_all(window);
    gtk_widget_hide(app->transfer_bar);
    cc_set_active_pane(app, &app->local);
    cc_set_status(app, "Ready");
    cc_startup_load(app);
}

static void app_clear(App *app)
{
    if (app->transfer) {
        if (app->transfer->run) {
            RcRun *r = app->transfer->run;
            app->transfer->run = NULL;
            cc_rclone_cancel(r);
        }
        transfer_free(app->transfer);
        app->transfer = NULL;
    }
    if (app->remotes_run) {
        RcRun *r = app->remotes_run;
        app->remotes_run = NULL;
        cc_rclone_cancel(r);
    }
    if (app->preview_ctx) {
        PreviewCtx *ctx = app->preview_ctx;
        app->preview_ctx = NULL;
        if (ctx->run) {
            RcRun *r = ctx->run;
            ctx->run = NULL;
            cc_rclone_cancel(r);
        }
        preview_ctx_free(ctx);
    }
    cc_pane_clear(&app->local);
    cc_pane_clear(&app->remote);
    g_clear_pointer(&app->selected_remote, g_free);
    if (app->remotes) {
        g_ptr_array_unref(app->remotes);
        app->remotes = NULL;
    }
    g_clear_pointer(&app->rclone_path, g_free);
}

int main(int argc, char **argv)
{
    App app = { 0 };
    g_set_application_name(CC_APP_NAME);

    GtkApplication *gapp = gtk_application_new(CC_APP_ID, G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(gapp, "activate", G_CALLBACK(on_activate), &app);
    int status = g_application_run(G_APPLICATION(gapp), argc, argv);

    app_clear(&app);
    g_object_unref(gapp);
    return status;
}
