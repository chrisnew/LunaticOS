/* xmllite reads UTF-16 documents that are longer than its buffers (Wine 0099).
 *
 *   xmllite-utf16-test.exe [memory|file|odd|utf8]      without a word: all of them
 *
 * Makes documents of numbered elements, reads them with IXmlReader and checks every attribute and text. "odd" is a stream
 * that gives 4096 bytes and then at most 4095 at a time, so that characters are cut in two; "utf8" is the control. Prints PASS, and the
 * exit code is 0, when all are right; a crash says so too. Each document comes with and without the encoding's name.
 */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <initguid.h>
#include <windows.h>
#include <objbase.h>
#include <xmllite.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

DEFINE_GUID(iid_seqstream, 0x0c733a30, 0x2a1c, 0x11ce, 0xad, 0xe5, 0x00, 0xaa, 0x00, 0x44, 0x77, 0x3d);
DEFINE_GUID(iid_xmlreader, 0x7279fc81, 0x709d, 0x4095, 0xb6, 0x3d, 0x69, 0xfe, 0x4b, 0x0d, 0x90, 0x30);

static const char *current = "";

static LONG WINAPI crashed(EXCEPTION_POINTERS *info)
{
    printf("FAIL %s: exception %08lx\n", current, info->ExceptionRecord->ExceptionCode);
    fflush(stdout);
    ExitProcess(3);
}

struct odd_stream { ISequentialStream iface; const BYTE *data; ULONG size, at; };

static HRESULT WINAPI odd_query(ISequentialStream *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &iid_seqstream)) { *out = iface; return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI odd_ref(ISequentialStream *iface) { (void)iface; return 1; }
static HRESULT WINAPI odd_read(ISequentialStream *iface, void *to, ULONG count, ULONG *done)
{
    struct odd_stream *stream = (struct odd_stream *)iface;
    ULONG n = min(min(count, stream->at ? 4095 : 4096), stream->size - stream->at);

    memcpy(to, stream->data + stream->at, n);
    stream->at += n;
    if (done) *done = n;
    return n ? S_OK : S_FALSE;
}
static HRESULT WINAPI odd_write(ISequentialStream *iface, const void *from, ULONG count, ULONG *done)
{
    (void)iface; (void)from; (void)count; (void)done;
    return E_NOTIMPL;
}
static ISequentialStreamVtbl odd_vtbl = { odd_query, odd_ref, odd_ref, odd_read, odd_write };

/* A document with COUNT elements, in UTF-16 with a byte order mark or in UTF-8. */
static BYTE *make_document(int count, BOOL utf16, ULONG *size)
{
    WCHAR *text = malloc((count * 96 + 128) * sizeof(WCHAR));
    int len = 0, i;
    BYTE *bytes;

    if (utf16) text[len++] = 0xfeff;
    len += swprintf(text + len, 128, L"<?xml version=\"1.0\" encoding=\"%ls\"?>\r\n<list>", utf16 ? L"UTF-16" : L"UTF-8");
    for (i = 0; i < count; i++)
        len += swprintf(text + len, 96, L"<item id=\"number %d\">text \x00e4\x20ac %d</item>\r\n", i, i * 7);
    len += swprintf(text + len, 16, L"</list>");
    if (utf16) { *size = len * sizeof(WCHAR); return (BYTE *)text; }
    bytes = malloc(len * 3);
    *size = WideCharToMultiByte(CP_UTF8, 0, text, len, (char *)bytes, len * 3, NULL, NULL);
    free(text);
    return bytes;
}

/* 0 when the reader gives all COUNT elements as they were written. */
static int check(IUnknown *stream, const WCHAR *encoding, int count)
{
    IXmlReaderInput *input = NULL;
    IXmlReader *reader;
    XmlNodeType type;
    const WCHAR *value;
    WCHAR expect[64];
    int items = 0, texts = 0;
    UINT line, column;
    HRESULT hr;

    if (FAILED(hr = CreateXmlReader(&iid_xmlreader, (void **)&reader, NULL))) { printf("no reader %08lx\n", hr); return 1; }
    if (encoding) hr = CreateXmlReaderInputWithEncodingName(stream, NULL, encoding, FALSE, NULL, &input);
    if (SUCCEEDED(hr)) hr = IXmlReader_SetInput(reader, input ? (IUnknown *)input : stream);
    while (SUCCEEDED(hr) && (hr = IXmlReader_Read(reader, &type)) == S_OK)
    {
        if (type == XmlNodeType_Element && IXmlReader_MoveToFirstAttribute(reader) == S_OK)
        {
            IXmlReader_GetValue(reader, &value, NULL);
            swprintf(expect, 64, L"number %d", items);
            if (wcscmp(value, expect)) { printf("element %d has the id \"%ls\"; ", items, value); hr = E_FAIL; }
            items++;
            IXmlReader_MoveToElement(reader);
        }
        else if (type == XmlNodeType_Text)
        {
            IXmlReader_GetValue(reader, &value, NULL);
            swprintf(expect, 64, L"text \x00e4\x20ac %d", texts * 7);
            if (wcscmp(value, expect)) { printf("text %d is wrong; ", texts); hr = E_FAIL; }
            texts++;
        }
    }
    if (hr != S_FALSE || items != count || texts != count)
    {
        IXmlReader_GetLineNumber(reader, &line);
        IXmlReader_GetLinePosition(reader, &column);
        printf("%08lx at %u:%u after %d of %d elements and %d texts", hr, line, column, items, count, texts);
    }
    if (input) IUnknown_Release(input);
    IXmlReader_Release(reader);
    return hr != S_FALSE || items != count || texts != count;
}

static int run(const char *kind, int count, BOOL named)
{
    static char name[80];
    BOOL utf16 = strcmp(kind, "utf8");
    ULONG size;
    BYTE *data = make_document(count, utf16, &size);
    const WCHAR *encoding = !named ? NULL : utf16 ? L"UTF-16" : L"UTF-8";
    int bad;

    sprintf(name, "%s, %lu bytes%s", kind, size, named ? ", encoding named" : "");
    current = name;
    if (!strcmp(kind, "odd"))
    {
        struct odd_stream odd = { { &odd_vtbl }, data, size, 0 };
        bad = check((IUnknown *)&odd.iface, encoding, count);
    }
    else
    {
        HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE, size);
        LARGE_INTEGER start = { .QuadPart = 0 };
        ULARGE_INTEGER end = { .QuadPart = size };
        WCHAR path[MAX_PATH], file[MAX_PATH];
        IStream *stream = NULL;
        ULONG done;

        if (!strcmp(kind, "file"))
        {
            HRESULT (WINAPI *open)(const WCHAR *, DWORD, IStream **) =
                (void *)GetProcAddress(LoadLibraryA("shlwapi.dll"), "SHCreateStreamOnFileW");
            HANDLE out;

            GetTempPathW(MAX_PATH, path);
            GetTempFileNameW(path, L"xml", 0, file);
            out = CreateFileW(file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
            WriteFile(out, data, size, &done, NULL);
            CloseHandle(out);
            open(file, STGM_READ, &stream);
        }
        else
        {
            CreateStreamOnHGlobal(block, TRUE, &stream);
            IStream_SetSize(stream, end);
            IStream_Write(stream, data, size, &done);
            IStream_Seek(stream, start, STREAM_SEEK_SET, NULL);
        }
        bad = check((IUnknown *)stream, encoding, count);
        IStream_Release(stream);
        if (!strcmp(kind, "file")) DeleteFileW(file);
    }
    printf("%s%s %s\n", bad ? " " : "", bad ? "FAIL" : "ok  ", name);
    fflush(stdout);
    free(data);
    return bad;
}

int main(int argc, char **argv)
{
    static const char *kinds[] = { "utf8", "memory", "file", "odd" };
    static const int counts[] = { 20, 150, 400, 5000 };  /* about 2, 12, 34 and 440 KB of UTF-16 */
    int bad = 0;
    unsigned int k, c;

    SetUnhandledExceptionFilter(crashed);
    CoInitialize(NULL);
    for (k = 0; k < ARRAYSIZE(kinds); k++)
        for (c = 0; (argc < 2 || !strcmp(argv[1], kinds[k])) && c < ARRAYSIZE(counts); c++)
            bad += run(kinds[k], counts[c], FALSE) + run(kinds[k], counts[c], TRUE);
    printf("%s\n", bad ? "FAIL" : "PASS");
    return !!bad;
}
