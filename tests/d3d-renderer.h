/* Shared by tests/d3d-renderer.c and tests/d3d-renderer-9.c: the headers of Direct3D 7, 8 and
 * 9 cannot be in one source file. */
#define COBJMACROS
#include <windows.h>

#define WIDTH 640
#define HEIGHT 480
#define BLUE 0x2040c0
#define GREEN 0x20c040

extern HWND window;
void say(const char *name, const char *format, ...);
BOOL result(const char *what, HRESULT hr);
void make_window(DWORD style);
void begin(void);
BOOL more(void);
void report(void);
void loaded(void);
void shown(DWORD middle, DWORD corner);
void d3d8_case(void);
void d3d9_case(void);
void d3d11_case(void);
