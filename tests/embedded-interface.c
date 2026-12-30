/* Structures and lists that hold interface pointers, as RPC marshals them (Wine patch L0079).
 *
 * A program's proxy writes such a list and then further results behind it. The other side must find both. Wine
 * reserved the upper limit for each interface pointer and put what follows behind that, but the reader goes by
 * the sizes really written: Outlook XP read the number of its columns from the middle of nowhere and crashed.
 *
 * No server is needed: the probe marshals into a buffer and unmarshals from it, with public functions of
 * rpcrt4.dll and format strings as MIDL writes them. It also runs on Windows XP. Prints PASS or FAIL lines. */
#define COBJMACROS
#include <windows.h>
#include <ole2.h>
#include <rpcproxy.h>
#include <stdio.h>

#define SHORT_(x) (unsigned char)((x) & 0xff), (unsigned char)(((x) >> 8) & 0xff)
#define COUNT 3
#define BEHIND 0x12345678

static int failures;

#define check(condition, ...) \
    do { if (!(condition)) { failures++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* An object with, on request, the free-threaded marshaler: its upper limit is far above what it writes. */
struct object
{
    IUnknown iface;
    LONG ref;
    IUnknown *marshaler;
};

static HRESULT WINAPI object_QueryInterface(IUnknown *iface, REFIID iid, void **out)
{
    struct object *object = CONTAINING_RECORD(iface, struct object, iface);

    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown))
    {
        *out = iface;
        IUnknown_AddRef(iface);
        return S_OK;
    }
    if (object->marshaler && IsEqualGUID(iid, &IID_IMarshal))
        return IUnknown_QueryInterface(object->marshaler, iid, out);
    return E_NOINTERFACE;
}

static ULONG WINAPI object_AddRef(IUnknown *iface)
{
    return InterlockedIncrement(&CONTAINING_RECORD(iface, struct object, iface)->ref);
}

static ULONG WINAPI object_Release(IUnknown *iface)
{
    return InterlockedDecrement(&CONTAINING_RECORD(iface, struct object, iface)->ref);
}

static IUnknownVtbl object_vtbl = { object_QueryInterface, object_AddRef, object_Release };

static void * __RPC_USER allocate(size_t size) { return CoTaskMemAlloc(size); }
static void __RPC_USER release(void *memory) { CoTaskMemFree(memory); }

struct plain { IUnknown *object; ULONG id; };
struct mixed { IUnknown *object; ULONG *value; ULONG id; };

#define FC_IP_IUNKNOWN 0x2f, 0x5a, 0,0,0,0, 0,0, 0,0, 0xc0,0,0,0,0,0,0,0x46
#ifdef _WIN64
#define TAIL 0x40, 0x5b      /* FC_STRUCTPAD4, FC_END */
#define ALIGN_ 7
#else
#define TAIL 0x5c, 0x5b      /* FC_PAD, FC_END */
#define ALIGN_ 3
#endif

static const unsigned char plain_format[] =
{
/*  0 */ FC_IP_IUNKNOWN,
/* 18 */ 0x1a, ALIGN_, SHORT_(sizeof(struct plain)), SHORT_(0), SHORT_(0),     /* FC_BOGUS_STRUCT */
/* 26 */ 0x4c, 0, SHORT_(-28),                                                 /* FC_EMBEDDED_COMPLEX: the interface */
/* 30 */ 0x08, 0x5c, TAIL,                                                     /* FC_LONG */
/* 34 */ 0x21, ALIGN_, SHORT_(COUNT), 0xff,0xff,0xff,0xff, 0xff,0xff,0xff,0xff, /* FC_BOGUS_ARRAY */
/* 46 */ 0x4c, 0, SHORT_(-30),                                                 /* the structure at 18 */
/* 50 */ 0x5c, 0x5b,
};

static const unsigned char mixed_format[] =
{
/*  0 */ FC_IP_IUNKNOWN,
/* 18 */ 0x1a, ALIGN_, SHORT_(sizeof(struct mixed)), SHORT_(0), SHORT_(10),    /* the pointers are at 24 + 10 */
/* 26 */ 0x4c, 0, SHORT_(-28),
/* 30 */ 0x36, 0x08, TAIL,                                                     /* FC_POINTER, FC_LONG */
/* 34 */ 0x12, 0x08, 0x08, 0x5c,                                               /* FC_UP to FC_LONG */
/* 38 */ 0x21, ALIGN_, SHORT_(COUNT), 0xff,0xff,0xff,0xff, 0xff,0xff,0xff,0xff,
/* 50 */ 0x4c, 0, SHORT_(-34),
/* 54 */ 0x5c, 0x5b,
};

static void start(MIDL_STUB_MESSAGE *stub, RPC_MESSAGE *message, MIDL_STUB_DESC *desc, const unsigned char *format)
{
    memset(desc, 0, sizeof(*desc));
    desc->pfnAllocate = allocate;
    desc->pfnFree = release;
    desc->pFormatTypes = format;
    desc->fCheckBounds = 1;
    desc->Version = 0x20000;
    desc->MIDLVersion = 0x50100a4;
    desc->mFlags = 1;
    NdrClientInitializeNew(message, stub, desc, 0);
    stub->dwDestContext = MSHCTX_LOCAL;
    stub->BufferLength = 0;
}

static void number_behind(MIDL_STUB_MESSAGE *stub, BOOL write, const char *what)
{
    ULONG *number = (ULONG *)(((ULONG_PTR)stub->Buffer + 3) & ~(ULONG_PTR)3);

    if (write) *number = BEHIND;
    else check(*number == BEHIND, "%s: the number behind it is %#lx", what, *number);
    stub->Buffer = (unsigned char *)(number + 1);
}

static void run(struct object *object, const char *kind, BOOL with_value, BOOL list)
{
    const unsigned char *base = with_value ? mixed_format : plain_format;
    const unsigned char *format = base + (!list ? 18 : with_value ? 38 : 34);
    unsigned int i, count = list ? COUNT : 1;
    struct plain plain[COUNT] = {{0}}, plain_out[COUNT] = {{0}};
    struct mixed mixed[COUNT] = {{0}}, mixed_out[COUNT] = {{0}};
    unsigned char *in = with_value ? (unsigned char *)mixed : (unsigned char *)plain;
    unsigned char *out = with_value ? (unsigned char *)mixed_out : (unsigned char *)plain_out;
    ULONG values[COUNT], reserved, written, read;
    MIDL_STUB_MESSAGE stub;
    MIDL_STUB_DESC desc;
    RPC_MESSAGE message;
    char what[80];

    snprintf(what, sizeof(what), "%s, %s of interface%s", kind, list ? "list" : "structure",
             with_value ? " and pointer" : "");
    for (i = 0; i < count; i++)
    {
        /* One entry without an object, as in Outlook's list. */
        plain[i].object = mixed[i].object = i == 1 ? NULL : &object->iface;
        plain[i].id = mixed[i].id = 100 + i;
        values[i] = 200 + i;
        mixed[i].value = &values[i];
    }

    start(&stub, &message, &desc, base);
    if (list) NdrComplexArrayBufferSize(&stub, in, format);
    else NdrComplexStructBufferSize(&stub, in, format);
    reserved = stub.BufferLength += 8;
    message.Buffer = stub.BufferStart = stub.Buffer = CoTaskMemAlloc(reserved);
    memset(message.Buffer, 0xcc, reserved);
    message.BufferLength = reserved;
    stub.BufferEnd = stub.BufferStart + reserved;

    if (list) NdrComplexArrayMarshall(&stub, in, format);
    else NdrComplexStructMarshall(&stub, in, format);
    number_behind(&stub, TRUE, what);
    written = stub.Buffer - stub.BufferStart;
    check(written <= reserved, "%s: %lu bytes written, %lu reserved", what, written, reserved);

    stub.Buffer = stub.BufferStart;
    if (list) NdrComplexArrayUnmarshall(&stub, &out, format, 0);
    else NdrComplexStructUnmarshall(&stub, &out, format, 0);
    number_behind(&stub, FALSE, what);
    read = stub.Buffer - stub.BufferStart;
    check(read == written, "%s: %lu bytes written, %lu read", what, written, read);

    for (i = 0; i < count; i++)
    {
        IUnknown *unk = with_value ? mixed_out[i].object : plain_out[i].object;
        ULONG id = with_value ? mixed_out[i].id : plain_out[i].id;

        check(unk == plain[i].object, "%s: entry %u has object %p, not %p", what, i, unk, plain[i].object);
        check(id == 100 + i, "%s: entry %u has id %lu", what, i, id);
        if (with_value)
            check(mixed_out[i].value && *mixed_out[i].value == 200 + i, "%s: entry %u has value %lu", what, i,
                  mixed_out[i].value ? *mixed_out[i].value : 0);
        if (unk == &object->iface) IUnknown_Release(unk);
    }
    printf("%s: %lu bytes reserved, %lu written, %lu read\n", what, reserved, written, read);
    CoTaskMemFree(message.Buffer);
}

int main(void)
{
    struct object standard = {{&object_vtbl}, 1, NULL}, free_threaded = {{&object_vtbl}, 1, NULL};
    unsigned int i;

    setvbuf(stdout, NULL, _IONBF, 0);
    CoInitialize(NULL);
    if (FAILED(CoCreateFreeThreadedMarshaler(&free_threaded.iface, &free_threaded.marshaler)))
    {
        printf("FAIL: no free-threaded marshaler\n");
        return 1;
    }
    for (i = 0; i < 4; i++)
    {
        run(&standard, "standard", i & 1, i & 2);
        run(&free_threaded, "free-threaded", i & 1, i & 2);
    }
    check(free_threaded.ref == 1, "the free-threaded object has %ld references left", free_threaded.ref);
    IUnknown_Release(free_threaded.marshaler);
    CoUninitialize();
    check(standard.ref == 1, "the standard object has %ld references left", standard.ref);
    if (!failures) printf("PASS\n");
    return failures != 0;
}
