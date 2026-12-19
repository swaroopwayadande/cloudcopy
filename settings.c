#include "cloudcopy.h"

#define SETTINGS_GROUP "cloudcopy"
#define KEY_RCLONE "rclone_path"

static char *settings_path(void)
{
    char *dir = g_build_filename(g_get_user_config_dir(), "cloudcopy", NULL);
    char *path = g_build_filename(dir, "settings.ini", NULL);
    g_free(dir);
    return path;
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

    GError *error = NULL;
    gboolean ok = g_key_file_save_to_file(kf, file, &error);
    if (!ok) {
        g_warning("Could not save settings: %s", error->message);
        g_clear_error(&error);
    }
    g_key_file_free(kf);
    g_free(dir);
    g_free(file);
    return ok;
}
