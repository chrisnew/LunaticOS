/* What newer versions of GLib have and Debian 12's (2.74), which the 32-bit
 * edition runs on (plans/no-sse2.md), does not. Include it after <glib.h>. */
#ifndef WIN4WINE_GLIB_COMPAT_H
#define WIN4WINE_GLIB_COMPAT_H

#if !GLIB_CHECK_VERSION(2, 76, 0)

static inline gint compat_compare_values(gconstpointer a, gconstpointer b, gpointer compare)
{
    return ((GCompareFunc)compare)(*(const gconstpointer *)a, *(const gconstpointer *)b);
}

static inline void g_ptr_array_sort_values(GPtrArray *array, GCompareFunc compare)
{
    g_ptr_array_sort_with_data(array, compat_compare_values, (gpointer)compare);
}

static inline GPtrArray *g_hash_table_get_keys_as_ptr_array(GHashTable *table)
{
    GPtrArray *keys = g_ptr_array_new();
    GHashTableIter iter;
    gpointer key;
    g_hash_table_iter_init(&iter, table);
    while (g_hash_table_iter_next(&iter, &key, NULL))
        g_ptr_array_add(keys, key);
    return keys;
}

#endif
#endif
