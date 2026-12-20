#include "cloudcopy.h"

#include <glib/gstdio.h>
#ifndef G_OS_WIN32
#include <fcntl.h>
#include <unistd.h>
#endif

#define SETTINGS_GROUP "cloudcopy"
#define KEY_RCLONE "rclone_path"
#define KEY_GDRIVE_CLIENT_ID "gdrive_client_id"
#define KEY_GDRIVE_CLIENT_SECRET "gdrive_client_secret"

static char *settings_path(void)
{
    char *dir = g_build_filename(g_get_user_config_dir(), "cloudcopy", NULL);
    char *path = g_build_filename(dir, "settings.ini", NULL);
    g_free(dir);
    return path;
}

static void prepare_settings_file(const char *file)
{
    char *dir = g_path_get_dirname(file);
    g_mkdir_with_parents(dir, 0700);
#ifndef G_OS_WIN32
    g_chmod(dir, 0700);
    /* Create/tighten the file before GKeyFile writes secret values so there is
     * no window where a new settings file is group- or world-readable. */
    int fd = g_open(file, O_WRONLY | O_CREAT, 0600);
    if (fd >= 0) {
        fchmod(fd, 0600);
        close(fd);
    }
    g_chmod(file, 0600);
#endif
    g_free(dir);
}

static gboolean save_settings_keyfile(GKeyFile *kf, const char *file)
{
    prepare_settings_file(file);
    GError *error = NULL;
    gboolean ok = g_key_file_save_to_file(kf, file, &error);
    if (!ok) {
        g_warning("Could not save settings: %s", error ? error->message : "unknown error");
        g_clear_error(&error);
        return FALSE;
    }
#ifndef G_OS_WIN32
    if (g_chmod(file, 0600) != 0)
        g_warning("Could not set owner-only permissions on settings file");
#endif
    return TRUE;
}

static gboolean load_settings_file(GKeyFile *kf, char **file_out)
{
    char *file = settings_path();
    if (!g_key_file_load_from_file(kf, file, G_KEY_FILE_KEEP_COMMENTS, NULL)) {
        g_free(file);
        return FALSE;
    }
    if (file_out)
        *file_out = file;
    else
        g_free(file);
    return TRUE;
}

static gboolean usable_rclone(const char *path)
{
    return path && *path && g_file_test(path, G_FILE_TEST_IS_EXECUTABLE)
           && !g_file_test(path, G_FILE_TEST_IS_DIR);
}

char *cc_settings_load_rclone(void)
{
    char *path = settings_path();
    GKeyFile *kf = g_key_file_new();
    char *result = NULL;

    if (g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL)) {
        char *value = g_key_file_get_string(kf, SETTINGS_GROUP, KEY_RCLONE, NULL);
        if (usable_rclone(value))
            result = value;
        else
            g_free(value);
    }
    g_key_file_free(kf);
    g_free(path);
    return result;
}

gboolean cc_settings_save_rclone(const char *path)
{
    if (!path || !*path)
        return FALSE;

    char *file = settings_path();
    char *dir = g_path_get_dirname(file);
    g_mkdir_with_parents(dir, 0700);

    GKeyFile *kf = g_key_file_new();
    g_key_file_load_from_file(kf, file, G_KEY_FILE_KEEP_COMMENTS, NULL);
    g_key_file_set_string(kf, SETTINGS_GROUP, KEY_RCLONE, path);

    gboolean ok = save_settings_keyfile(kf, file);
    g_key_file_free(kf);
    g_free(dir);
    g_free(file);
    return ok;
}

gboolean cc_settings_load_gdrive_credentials(char **client_id, char **client_secret)
{
    if (client_id)
        *client_id = NULL;
    if (client_secret)
        *client_secret = NULL;

    GKeyFile *kf = g_key_file_new();
    if (!load_settings_file(kf, NULL)) {
        g_key_file_free(kf);
        return FALSE;
    }
    char *id = g_key_file_get_string(kf, SETTINGS_GROUP, KEY_GDRIVE_CLIENT_ID, NULL);
    char *secret = g_key_file_get_string(kf, SETTINGS_GROUP, KEY_GDRIVE_CLIENT_SECRET, NULL);
    g_key_file_free(kf);

    if (!id || !*id || !secret || !*secret) {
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

gboolean cc_settings_save_gdrive_credentials(const char *client_id, const char *client_secret)
{
    if (!client_id || !*client_id || !client_secret || !*client_secret)
        return FALSE;

    char *file = settings_path();
    char *dir = g_path_get_dirname(file);
    g_mkdir_with_parents(dir, 0700);

    GKeyFile *kf = g_key_file_new();
    g_key_file_load_from_file(kf, file, G_KEY_FILE_KEEP_COMMENTS, NULL);
    g_key_file_set_string(kf, SETTINGS_GROUP, KEY_GDRIVE_CLIENT_ID, client_id);
    g_key_file_set_string(kf, SETTINGS_GROUP, KEY_GDRIVE_CLIENT_SECRET, client_secret);
    gboolean ok = save_settings_keyfile(kf, file);

    g_key_file_free(kf);
    g_free(dir);
    g_free(file);
    return ok;
}

void cc_settings_forget_gdrive_credentials(void)
{
    char *file = settings_path();
    GKeyFile *kf = g_key_file_new();
    if (!g_key_file_load_from_file(kf, file, G_KEY_FILE_KEEP_COMMENTS, NULL)) {
        g_key_file_free(kf);
        g_free(file);
        return;
    }
    g_key_file_remove_key(kf, SETTINGS_GROUP, KEY_GDRIVE_CLIENT_ID, NULL);
    g_key_file_remove_key(kf, SETTINGS_GROUP, KEY_GDRIVE_CLIENT_SECRET, NULL);
    save_settings_keyfile(kf, file);
    g_key_file_free(kf);
    g_free(file);
}
