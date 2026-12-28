/* UDisks2 for the helpers that change a disk themselves (udisks.h). */
#include "udisks.h"

#include <string.h>

GDBusObjectManager *udisks;

bool udisks_connect(Refusal *why)
{
    GError *error = NULL;

    udisks = g_dbus_object_manager_client_new_for_bus_sync(G_BUS_TYPE_SYSTEM, G_DBUS_OBJECT_MANAGER_CLIENT_FLAGS_NONE,
                                                           UDISKS, UDISKS_ROOT, NULL, NULL, NULL, NULL, &error);
    if (udisks)
        return true;
    refuse(why, ERROR_GEN_FAILURE, "UDisks2 does not answer: %s", error->message);
    g_error_free(error);
    return false;
}

GDBusConnection *udisks_bus(void)
{
    return g_dbus_object_manager_client_get_connection(G_DBUS_OBJECT_MANAGER_CLIENT(udisks));
}

GVariant *udisks_property(const char *path, const char *interface, const char *name, const char *type)
{
    GDBusInterface *proxy = g_dbus_object_manager_get_interface(udisks, path, interface);
    GVariant *value = proxy ? g_dbus_proxy_get_cached_property(G_DBUS_PROXY(proxy), name) : NULL;

    if (proxy)
        g_object_unref(proxy);
    if (value && !g_variant_is_of_type(value, G_VARIANT_TYPE(type))) {
        g_variant_unref(value);
        value = NULL;
    }
    return value;
}

bool udisks_flag(const char *path, const char *interface, const char *name, bool unknown)
{
    GVariant *value = udisks_property(path, interface, name, "b");
    bool out = value ? g_variant_get_boolean(value) : unknown;

    if (value)
        g_variant_unref(value);
    return out;
}

char *udisks_text(const char *path, const char *interface, const char *name)
{
    GVariant *value = udisks_property(path, interface, name, "s");
    char *out = value ? g_variant_dup_string(value, NULL) : g_strdup("");

    if (value)
        g_variant_unref(value);
    return out;
}

char *udisks_block(const char *device, char **drive_path)
{
    const char *name = device && g_str_has_prefix(device, "/dev/") ? device + 5 : "";
    char *path;
    GVariant *value;
    bool good;

    *drive_path = NULL;
    if (!*name || strspn(name, "abcdefghijklmnopqrstuvwxyz0123456789") != strlen(name))
        return NULL;
    path = g_strdup_printf(UDISKS_ROOT "/block_devices/%s", name);
    value = udisks_property(path, BLOCK, "Device", "ay");
    good = value && !g_strcmp0(g_variant_get_bytestring(value), device);
    if (value)
        g_variant_unref(value);
    if (!good) {
        g_free(path);
        return NULL;
    }
    if ((value = udisks_property(path, BLOCK, "Drive", "o"))) {
        *drive_path = g_variant_dup_string(value, NULL);
        g_variant_unref(value);
    }
    return path;
}

char *udisks_mount_point(const char *path)
{
    GVariant *value;
    char *out = NULL;

    while (g_main_context_iteration(NULL, FALSE)) {
    }
    if ((value = udisks_property(path, FILESYSTEM, "MountPoints", "aay"))) {
        if (g_variant_n_children(value)) {
            GVariant *first = g_variant_get_child_value(value, 0);
            out = g_strdup(g_variant_get_bytestring(first));
            g_variant_unref(first);
        }
        g_variant_unref(value);
    }
    return out;
}

GVariantBuilder *udisks_options(void)
{
    GVariantBuilder *out = g_variant_builder_new(G_VARIANT_TYPE_VARDICT);

    g_variant_builder_add(out, "{sv}", "auth.no_user_interaction", g_variant_new_boolean(TRUE));
    return out;
}

GVariant *udisks_only(GVariantBuilder *options)
{
    GVariant *out = g_variant_new("(a{sv})", options);

    g_variant_builder_unref(options);
    return out;
}

bool udisks_call(const char *path, const char *interface, const char *method, GError **error)
{
    GVariant *result = g_dbus_connection_call_sync(udisks_bus(), UDISKS, path, interface, method,
                                                   udisks_only(udisks_options()), NULL, G_DBUS_CALL_FLAGS_NONE,
                                                   G_MAXINT, NULL, error);

    if (result)
        g_variant_unref(result);
    else if (error && *error)
        g_dbus_error_strip_remote_error(*error);
    return result != NULL;
}
