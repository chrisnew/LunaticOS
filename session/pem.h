/* Certificates in PEM files, compared as the bytes they hold (DER): for
 * session/certificates.c and session/certificates-root.c. Only the C library. */
#ifndef PEM_H
#define PEM_H

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* More than any certificate, and than any file of certificates. */
#define DER_BYTES 65536
#define PEM_BYTES (16 << 20)
#define CA_BUNDLE "/etc/ssl/certs/ca-certificates.crt"

/* The bytes that LENGTH characters of base64 at TEXT hold, to be freed; white space is skipped. NULL if it is none. */
static inline unsigned char *base64_decode(const char *text, size_t length, size_t *size)
{
    unsigned char *data = malloc(length / 4 * 3 + 3);
    unsigned bits = 0;
    int have = 0, padding = 0;
    size_t n = 0;
    for (size_t i = 0; data && i < length; i++) {
        char c = text[i];
        int value = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 :
                    c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1;
        if (c == '\n' || c == '\r' || c == ' ' || c == '\t')
            continue;
        if (c == '=' && ++padding <= 2)
            continue;
        if (value < 0 || padding) {
            free(data);
            return NULL;
        }
        bits = bits << 6 | (unsigned)value;
        if ((have += 6) >= 8)
            data[n++] = (unsigned char)(bits >> (have -= 8));
    }
    *size = n;
    return data;
}

/* The next certificate in *TEXT, which moves behind it: its DER, to be freed, or NULL at the end. */
static inline unsigned char *pem_next(const char **text, size_t *size)
{
    static const char begin[] = "-----BEGIN CERTIFICATE-----", end[] = "-----END CERTIFICATE-----";
    const char *start, *stop;
    while ((start = strstr(*text, begin)) && (stop = strstr(start, end))) {
        unsigned char *der = base64_decode(start + sizeof(begin) - 1, (size_t)(stop - start) - sizeof(begin) + 1, size);
        *text = stop + sizeof(end) - 1;
        if (der)
            return der;
    }
    return NULL;
}

/* The text of the file PATH, to be freed; NULL if it cannot be read or is too big. */
static inline char *read_text(const char *path, size_t limit)
{
    FILE *file = fopen(path, "re");
    char *text = NULL;
    size_t length = 0, room = 0;
    if (!file)
        return NULL;
    while (length < limit) {
        if (length + 1 >= room) {
            char *more = realloc(text, room = room ? room * 2 : 8192);
            if (!more)
                break;
            text = more;
        }
        size_t n = fread(text + length, 1, room - length - 1, file);
        if (!n)
            break;
        length += n;
    }
    if (ferror(file) || !feof(file)) {
        free(text);
        text = NULL;
    }
    fclose(file);
    if (text)
        text[length] = 0;
    return text;
}

/* How many certificates the file PATH holds; *THERE, whether DER is one of them. -1 if it cannot be read. */
static inline int pem_file(const char *path, const unsigned char *der, size_t size, bool *there)
{
    char *text = read_text(path, PEM_BYTES);
    const char *next = text;
    unsigned char *one;
    size_t length;
    int count = 0;
    *there = false;
    if (!text)
        return -1;
    while ((one = pem_next(&next, &length))) {
        count++;
        *there |= length == size && !memcmp(one, der, size);
        free(one);
    }
    free(text);
    return count;
}

#endif
