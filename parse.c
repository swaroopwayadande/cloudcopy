#include "cloudcopy.h"

#include <json-glib/json-glib.h>
#include <string.h>

static gboolean node_int64(JsonNode *node, gint64 *out)
{
    if (!node || !JSON_NODE_HOLDS_VALUE(node))
        return FALSE;
    GType type = json_node_get_value_type(node);
    if (type == G_TYPE_INT64) {
        *out = json_node_get_int(node);
        return TRUE;
    }
    if (type == G_TYPE_DOUBLE) {
        *out = (gint64)json_node_get_double(node);
        return TRUE;
    }
    return FALSE;
}

static gboolean object_int64(JsonObject *obj, const char *key, gint64 *out)
{
    if (!json_object_has_member(obj, key))
        return FALSE;
    return node_int64(json_object_get_member(obj, key), out);
}

static gboolean object_double(JsonObject *obj, const char *key, double *out)
{
    if (!json_object_has_member(obj, key))
        return FALSE;
    JsonNode *node = json_object_get_member(obj, key);
    if (!node || !JSON_NODE_HOLDS_VALUE(node))
        return FALSE;
    GType type = json_node_get_value_type(node);
    if (type == G_TYPE_DOUBLE) {
        *out = json_node_get_double(node);
        return TRUE;
    }
    if (type == G_TYPE_INT64) {
        *out = (double)json_node_get_int(node);
        return TRUE;
    }
    return FALSE;
}

static char *object_string_dup(JsonObject *obj, const char *key)
{
    if (!json_object_has_member(obj, key))
        return NULL;
    JsonNode *node = json_object_get_member(obj, key);
    if (!node || !JSON_NODE_HOLDS_VALUE(node) ||
        json_node_get_value_type(node) != G_TYPE_STRING)
        return NULL;
    const char *s = json_node_get_string(node);
    return s ? g_strdup(s) : NULL;
}

static gboolean object_bool(JsonObject *obj, const char *key)
{
    if (!json_object_has_member(obj, key))
        return FALSE;
    JsonNode *node = json_object_get_member(obj, key);
    if (!node || !JSON_NODE_HOLDS_VALUE(node) ||
        json_node_get_value_type(node) != G_TYPE_BOOLEAN)
        return FALSE;
    return json_node_get_boolean(node);
}

static void file_entry_free(gpointer data)
{
    FileEntry *e = data;
    if (!e)
        return;
    g_free(e->name);
    g_free(e);
}

GPtrArray *cc_parse_lsjson(const char *json, GError **error)
{
    JsonParser *parser = json_parser_new();
    if (!json_parser_load_from_data(parser, json ? json : "", -1, error)) {
        g_object_unref(parser);
        return NULL;
    }

    JsonNode *root = json_parser_get_root(parser);
    if (!root || !JSON_NODE_HOLDS_ARRAY(root)) {
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA, "rclone returned unexpected JSON");
        g_object_unref(parser);
        return NULL;
    }

    GPtrArray *out = g_ptr_array_new_with_free_func(file_entry_free);
    JsonArray *arr = json_node_get_array(root);
    guint n = json_array_get_length(arr);
    for (guint i = 0; i < n; i++) {
        JsonNode *node = json_array_get_element(arr, i);
        if (!node || !JSON_NODE_HOLDS_OBJECT(node))
            continue;
        JsonObject *obj = json_node_get_object(node);

        char *name = object_string_dup(obj, "Name");
        if (!name || !*name) {
            g_free(name);
            char *rel = object_string_dup(obj, "Path");
            if (!rel || !*rel) {
                g_free(rel);
                continue;
            }
            const char *slash = strrchr(rel, '/');
            name = g_strdup(slash ? slash + 1 : rel);
            g_free(rel);
        }

        FileEntry *e = g_new0(FileEntry, 1);
        e->name = name;
        e->is_dir = object_bool(obj, "IsDir");
        gint64 size = 0;
        if (object_int64(obj, "Size", &size) && size > 0 && !e->is_dir)
            e->size = size;

        char *mod = object_string_dup(obj, "ModTime");
        if (mod && *mod) {
            GDateTime *dt = g_date_time_new_from_iso8601(mod, NULL);
            if (dt) {
                e->mtime = g_date_time_to_unix(dt);
                g_date_time_unref(dt);
            }
        }
        g_free(mod);
        g_ptr_array_add(out, e);
    }

    g_object_unref(parser);
    return out;
}

void cc_remote_free(gpointer data)
{
    Remote *r = data;
    if (!r)
        return;
    g_free(r->name);
    g_free(r->type);
    g_free(r);
}

GPtrArray *cc_parse_remotes(const char *text)
{
    GPtrArray *out = g_ptr_array_new_with_free_func(cc_remote_free);
    if (!text)
        return out;

    char **lines = g_strsplit(text, "\n", -1);
    for (guint i = 0; lines[i]; i++) {
        char *line = lines[i];
        g_strstrip(line);
        if (!*line)
            continue;
        char *colon = strchr(line, ':');
        if (!colon || colon == line)
            continue;
        *colon = '\0';
        char *name = g_strstrip(line);
        char *type = g_strstrip(colon + 1);
        if (!*name)
            continue;
        Remote *r = g_new0(Remote, 1);
        r->name = g_strdup(name);
        r->type = g_strdup(type);
        r->has_client_id = TRUE;
        g_ptr_array_add(out, r);
    }
    g_strfreev(lines);
    return out;
}

static gint compare_remote_names(gconstpointer a, gconstpointer b)
{
    const Remote *x = *(Remote * const *)a;
    const Remote *y = *(Remote * const *)b;
    return g_utf8_collate(x->name ? x->name : "", y->name ? y->name : "");
}

GPtrArray *cc_parse_config_dump(const char *json, GError **error)
{
    GPtrArray *out = g_ptr_array_new_with_free_func(cc_remote_free);
    JsonParser *parser = json_parser_new();
    if (!json_parser_load_from_data(parser, json ? json : "", -1, error)) {
        g_object_unref(parser);
        g_ptr_array_unref(out);
        return NULL;
    }

    JsonNode *root = json_parser_get_root(parser);
    if (!root || !JSON_NODE_HOLDS_OBJECT(root)) {
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA, "rclone config dump was not a JSON object");
        g_object_unref(parser);
        g_ptr_array_unref(out);
        return NULL;
    }

    JsonObject *root_obj = json_node_get_object(root);
    GList *members = json_object_get_members(root_obj);
    for (GList *l = members; l; l = l->next) {
        const char *name = l->data;
        if (!name || !*name)
            continue;
        JsonNode *node = json_object_get_member(root_obj, name);
        if (!node || !JSON_NODE_HOLDS_OBJECT(node))
            continue;
        JsonObject *remote_obj = json_node_get_object(node);
        char *type = object_string_dup(remote_obj, "type");
        if (!type || !*type) {
            g_free(type);
            type = g_strdup("");
        }
        char *client_id = object_string_dup(remote_obj, "client_id");
        Remote *r = g_new0(Remote, 1);
        r->name = g_strdup(name);
        r->type = type;
        r->has_client_id = client_id && *client_id;
        g_free(client_id);
        g_ptr_array_add(out, r);
    }
    g_list_free(members);
    g_object_unref(parser);
    g_ptr_array_sort(out, compare_remote_names);
    return out;
}

gboolean cc_remote_needs_google_key(const Remote *remote)
{
    return remote && g_strcmp0(remote->type, "drive") == 0 && !remote->has_client_id;
}

gboolean cc_validate_google_credentials(const char *client_id, const char *client_secret, GError **error)
{
    static const char suffix[] = ".apps.googleusercontent.com";
    if (!client_id || !*client_id) {
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
                    "Enter your Google OAuth client ID, or import the client JSON file.");
        return FALSE;
    }
    gsize id_len = strlen(client_id);
    gsize suffix_len = sizeof(suffix) - 1;
    if (id_len <= suffix_len || !g_str_has_suffix(client_id, suffix)) {
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
                    "The client ID must be a Desktop app OAuth client ID ending in %s.", suffix);
        return FALSE;
    }
    for (const char *p = client_id; *p; p++) {
        if (!g_ascii_isgraph(*p)) {
            g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
                        "The client ID contains spaces or invalid characters.");
            return FALSE;
        }
    }
    if (!client_secret || !*client_secret) {
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
                    "Enter the OAuth client secret, or import the client JSON file.");
        return FALSE;
    }
    gsize secret_len = strlen(client_secret);
    if (secret_len < 8 || secret_len > 512) {
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
                    "The client secret looks invalid. Paste the full secret from the Desktop app client JSON.");
        return FALSE;
    }
    for (const char *p = client_secret; *p; p++) {
        if (!g_ascii_isgraph(*p)) {
            g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
                        "The client secret contains spaces or invalid characters.");
            return FALSE;
        }
    }
    return TRUE;
}

gboolean cc_parse_google_client_json(const char *text, char **client_id, char **client_secret, GError **error)
{
    if (client_id)
        *client_id = NULL;
    if (client_secret)
        *client_secret = NULL;

    JsonParser *parser = json_parser_new();
    if (!json_parser_load_from_data(parser, text ? text : "", -1, error)) {
        g_object_unref(parser);
        return FALSE;
    }
    JsonNode *root = json_parser_get_root(parser);
    if (!root || !JSON_NODE_HOLDS_OBJECT(root)) {
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
                    "This file is not a Google OAuth client JSON file.");
        g_object_unref(parser);
        return FALSE;
    }
    JsonObject *root_obj = json_node_get_object(root);
    JsonObject *installed = NULL;
    if (json_object_has_member(root_obj, "installed")) {
        JsonNode *node = json_object_get_member(root_obj, "installed");
        if (node && JSON_NODE_HOLDS_OBJECT(node))
            installed = json_node_get_object(node);
    }
    if (!installed) {
        if (json_object_has_member(root_obj, "web"))
            g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
                        "This JSON is for a Web application OAuth client. Create a Desktop app client instead.");
        else
            g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
                        "This JSON does not contain an \"installed\" Desktop app client section.");
        g_object_unref(parser);
        return FALSE;
    }

    char *id = object_string_dup(installed, "client_id");
    char *secret = object_string_dup(installed, "client_secret");
    g_object_unref(parser);
    if (id)
        g_strstrip(id);
    if (secret)
        g_strstrip(secret);
    if (!cc_validate_google_credentials(id, secret, error)) {
        g_free(id);
        g_free(secret);
        return FALSE;
    }
    if (client_id)
        *client_id = id;
    else
        g_free(id);
    if (client_secret)
        *client_secret = secret;
    else
        g_free(secret);
    return TRUE;
}

static gboolean contains_any_ci(const char *lower_text, const char *const *needles)
{
    for (gsize i = 0; needles[i]; i++) {
        if (strstr(lower_text, needles[i]))
            return TRUE;
    }
    return FALSE;
}

gboolean cc_is_auth_error(const char *text)
{
    if (!text || !*text)
        return FALSE;
    char *lower = g_ascii_strdown(text, -1);
    static const char *const needles[] = {
        "invalid_grant",
        "invalid_token",
        "invalid_client",
        "unauthorized",
        "token has been expired",
        "token has expired",
        "token expired",
        "expired token",
        "no refresh token",
        "couldn't fetch token",
        "cannot fetch token",
        "failed to refresh token",
        "401 unauthorized",
        "status 401",
        "error 401",
        "invalid credentials",
        "autherror",
        "reauthenticate",
        "re-authenticate",
        NULL
    };
    gboolean match = contains_any_ci(lower, needles);
    g_free(lower);
    return match;
}

static char *replace_all_literal(const char *text, const char *needle, const char *replacement)
{
    if (!text || !needle || !*needle)
        return g_strdup(text ? text : "");
    GString *out = g_string_new(NULL);
    const char *scan = text;
    gsize needle_len = strlen(needle);
    while (TRUE) {
        const char *hit = strstr(scan, needle);
        if (!hit) {
            g_string_append(out, scan);
            break;
        }
        g_string_append_len(out, scan, (gssize)(hit - scan));
        g_string_append(out, replacement);
        scan = hit + needle_len;
    }
    return g_string_free(out, FALSE);
}

static char *regex_redact(const char *text, const char *pattern, const char *replacement)
{
    GError *error = NULL;
    GRegex *regex = g_regex_new(pattern, 0, 0, &error);
    if (!regex) {
        g_clear_error(&error);
        return g_strdup(text);
    }
    char *result = g_regex_replace(regex, text, -1, 0, replacement, 0, &error);
    g_regex_unref(regex);
    if (!result) {
        g_clear_error(&error);
        return g_strdup(text);
    }
    return result;
}

char *cc_redact_text(const char *text, const char *secret)
{
    char *out = replace_all_literal(text ? text : "", secret && *secret ? secret : "", "[REDACTED]");
    const char *patterns[] = {
        "(?i)((?:\\\\?[\"'])?(?:access_token|refresh_token|id_token|client_secret|token)"
        "(?:\\\\?[\"'])?\\s*[:=]\\s*(?:\\\\?[\"'])?)([^\"'\\s,}&]+)",
        "(?i)(Bearer\\s+)[A-Za-z0-9._~+/=-]+",
        NULL
    };
    for (gsize i = 0; patterns[i]; i++) {
        char *next = regex_redact(out, patterns[i], "\\1[REDACTED]");
        g_free(out);
        out = next;
    }
    return out;
}

char *cc_google_api_disabled_message(const char *text, char **url_out)
{
    if (url_out)
        *url_out = NULL;
    if (!text || !*text)
        return NULL;
    char *lower = g_ascii_strdown(text, -1);
    gboolean mentions_api = strstr(lower, "has not been used in project") != NULL
        || (strstr(lower, "disabled") != NULL &&
            (strstr(lower, "google drive api") != NULL ||
             strstr(lower, "photos library api") != NULL ||
             strstr(lower, "photoslibrary.googleapis.com") != NULL ||
             strstr(lower, "drive.googleapis.com") != NULL));
    if (!mentions_api) {
        g_free(lower);
        return NULL;
    }

    gboolean photos = strstr(lower, "photos library") != NULL
        || strstr(lower, "photoslibrary.googleapis.com") != NULL
        || strstr(lower, "google photos api") != NULL;
    char *project = NULL;
    GRegex *proj_re = g_regex_new("project[ =:]+([A-Za-z0-9_-]+)", G_REGEX_CASELESS, 0, NULL);
    if (proj_re) {
        GMatchInfo *mi = NULL;
        if (g_regex_match(proj_re, text, 0, &mi)) {
            project = g_match_info_fetch(mi, 1);
        }
        if (mi)
            g_match_info_free(mi);
        g_regex_unref(proj_re);
    }

    char *url = NULL;
    const char *url_start = strstr(text, "https://console.");
    if (url_start) {
        const char *end = url_start;
        while (*end && !g_ascii_isspace(*end) && *end != ')' && *end != ']' &&
               *end != '"' && *end != '\'' && *end != '<' && *end != '>')
            end++;
        if (end > url_start) {
            while (end > url_start && (end[-1] == '.' || end[-1] == ',' || end[-1] == ';'))
                end--;
            url = g_strndup(url_start, (gsize)(end - url_start));
        }
    }
    if (!url && project) {
        const char *api = photos ? "photoslibrary.googleapis.com" : "drive.googleapis.com";
        url = g_strdup_printf("https://console.cloud.google.com/apis/api/%s?project=%s", api, project);
    }

    const char *api_label = photos ? "Google Photos Library API" : "Google Drive API";
    char *msg;
    if (project && *project) {
        msg = g_strdup_printf(
            "%s is not enabled for Google Cloud project %s. Enable it, wait about a minute for Google to propagate the change, then try again.",
            api_label, project);
    } else {
        msg = g_strdup_printf(
            "%s is not enabled for this Google Cloud project. Enable it, wait about a minute for Google to propagate the change, then try again.",
            api_label);
    }
    g_free(project);
    g_free(lower);
    if (url_out)
        *url_out = url;
    else
        g_free(url);
    return msg;
}

const char *cc_backend_label(const char *type)
{
    if (!type || !*type)
        return "Remote";
    static const struct {
        const char *id;
        const char *label;
    } map[] = {
        { "drive", "Google Drive" },
        { "s3", "Amazon S3" },
        { "onedrive", "Microsoft OneDrive" },
        { "dropbox", "Dropbox" },
        { "local", "Local folder" },
        { "gcs", "Google Cloud Storage" },
        { "b2", "Backblaze B2" },
        { "azureblob", "Azure Blob Storage" },
        { "webdav", "WebDAV" },
        { "sftp", "SFTP" },
        { "ftp", "FTP" },
        { "swift", "OpenStack Swift" },
        { "box", "Box" },
        { "pcloud", "pCloud" },
        { "mega", "MEGA" },
        { "crypt", "Encrypted (crypt)" },
        { "googlephotos", "Google Photos" },
        { "sharepoint", "SharePoint" },
    };
    for (gsize i = 0; i < G_N_ELEMENTS(map); i++) {
        if (g_ascii_strcasecmp(type, map[i].id) == 0)
            return map[i].label;
    }
    return type;
}

void cc_log_line_clear(RcLogLine *line)
{
    if (!line)
        return;
    g_free(line->level);
    g_free(line->msg);
    g_free(line->object);
    g_free(line->skipped);
    memset(line, 0, sizeof *line);
}

gboolean cc_parse_log_line(const char *line, RcLogLine *out)
{
    memset(out, 0, sizeof *out);
    if (!line || !*line)
        return FALSE;

    JsonParser *parser = json_parser_new();
    if (!json_parser_load_from_data(parser, line, -1, NULL)) {
        g_object_unref(parser);
        return FALSE;
    }
    JsonNode *root = json_parser_get_root(parser);
    if (!root || !JSON_NODE_HOLDS_OBJECT(root)) {
        g_object_unref(parser);
        return FALSE;
    }

    JsonObject *obj = json_node_get_object(root);
    out->level = object_string_dup(obj, "level");
    out->msg = object_string_dup(obj, "msg");
    out->object = object_string_dup(obj, "object");
    out->skipped = object_string_dup(obj, "skipped");
    object_int64(obj, "size", &out->size);

    if (json_object_has_member(obj, "stats")) {
        JsonNode *stats_node = json_object_get_member(obj, "stats");
        if (stats_node && JSON_NODE_HOLDS_OBJECT(stats_node)) {
            JsonObject *so = json_node_get_object(stats_node);
            RcStats *st = &out->stats;
            st->present = TRUE;
            object_int64(so, "bytes", &st->bytes);
            object_int64(so, "totalBytes", &st->total_bytes);
            object_int64(so, "transfers", &st->transfers);
            object_int64(so, "totalTransfers", &st->total_transfers);
            object_double(so, "speed", &st->speed);
            gint64 eta = 0;
            if (object_int64(so, "eta", &eta)) {
                st->eta = eta;
                st->has_eta = TRUE;
            }
            object_int64(so, "errors", &st->errors);
            st->fatal_error = object_bool(so, "fatalError");
        }
    }

    g_object_unref(parser);
    return TRUE;
}

static GHashTable *dest_path_set(const char *json)
{
    GHashTable *set = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    if (!json || !*json)
        return set;

    JsonParser *parser = json_parser_new();
    if (json_parser_load_from_data(parser, json, -1, NULL)) {
        JsonNode *root = json_parser_get_root(parser);
        if (root && JSON_NODE_HOLDS_ARRAY(root)) {
            JsonArray *arr = json_node_get_array(root);
            guint n = json_array_get_length(arr);
            for (guint i = 0; i < n; i++) {
                JsonNode *node = json_array_get_element(arr, i);
                if (!node || !JSON_NODE_HOLDS_OBJECT(node))
                    continue;
                JsonObject *obj = json_node_get_object(node);
                char *p = object_string_dup(obj, "Path");
                if (!p || !*p) {
                    g_free(p);
                    p = object_string_dup(obj, "Name");
                }
                if (p && *p)
                    g_hash_table_add(set, p);
                else
                    g_free(p);
            }
        }
    }
    g_object_unref(parser);
    return set;
}

static gint compare_preview_items(gconstpointer a, gconstpointer b)
{
    const PreviewItem *x = *(PreviewItem * const *)a;
    const PreviewItem *y = *(PreviewItem * const *)b;
    if (x->kind != y->kind)
        return (gint)x->kind - (gint)y->kind;
    return g_utf8_collate(x->path, y->path);
}

PreviewResult *cc_parse_preview(const char *dry_run_log, const char *dest_lsjson, GError **error)
{
    (void)error;
    PreviewResult *result = g_new0(PreviewResult, 1);
    result->items = g_ptr_array_new();
    GHashTable *dest = dest_path_set(dest_lsjson);

    char **lines = g_strsplit(dry_run_log ? dry_run_log : "", "\n", -1);
    for (guint i = 0; lines[i]; i++) {
        char *line = lines[i];
        g_strstrip(line);
        if (!*line)
            continue;

        RcLogLine log;
        if (!cc_parse_log_line(line, &log))
            continue;
        if (!log.skipped || !log.object || !*log.object) {
            cc_log_line_clear(&log);
            continue;
        }

        PreviewItem *item = NULL;
        if (g_strcmp0(log.skipped, "copy") == 0) {
            item = g_new0(PreviewItem, 1);
            item->kind = g_hash_table_contains(dest, log.object) ? CC_PREVIEW_UPDATE : CC_PREVIEW_UPLOAD;
            item->size = log.size;
        } else if (g_strcmp0(log.skipped, "delete") == 0) {
            item = g_new0(PreviewItem, 1);
            item->kind = CC_PREVIEW_DELETE;
            item->size = log.size;
        } else if (g_strcmp0(log.skipped, "remove directory") == 0) {
            item = g_new0(PreviewItem, 1);
            item->kind = CC_PREVIEW_DELETE;
            item->is_dir = TRUE;
        }

        if (item) {
            item->path = g_strdup(log.object);
            g_ptr_array_add(result->items, item);
            if (item->kind == CC_PREVIEW_UPLOAD)
                result->uploads++;
            else if (item->kind == CC_PREVIEW_UPDATE)
                result->updates++;
            else
                result->deletes++;
        }
        cc_log_line_clear(&log);
    }
    g_strfreev(lines);
    g_hash_table_destroy(dest);
    g_ptr_array_sort(result->items, compare_preview_items);
    return result;
}

void cc_preview_free(PreviewResult *preview)
{
    if (!preview)
        return;
    for (guint i = 0; i < preview->items->len; i++) {
        PreviewItem *item = g_ptr_array_index(preview->items, i);
        g_free(item->path);
        g_free(item);
    }
    g_ptr_array_free(preview->items, TRUE);
    g_free(preview);
}

const char *cc_preview_kind_label(PreviewKind kind)
{
    switch (kind) {
    case CC_PREVIEW_UPLOAD:
        return "Upload";
    case CC_PREVIEW_UPDATE:
        return "Update";
    case CC_PREVIEW_DELETE:
        return "Delete";
    }
    return "";
}
