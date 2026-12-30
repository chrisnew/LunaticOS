/* What one unbatched, almost empty GL call costs a 32-bit program: glDepthMask with the value it already has.
 * i686-w64-mingw32-gcc -O2 -o glcross.exe glcross.c -lopengl32 -lgdi32 */
#include <windows.h>
#include <GL/gl.h>
#include <stdio.h>
int main( void )
{
    PIXELFORMATDESCRIPTOR pfd = { sizeof(pfd), 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32 };
    LARGE_INTEGER f, a, b;
    HWND hwnd = CreateWindowA( "static", "glcross", WS_POPUP, 0, 0, 64, 64, 0, 0, 0, 0 );
    HDC hdc = GetDC( hwnd );
    HGLRC rc;
    int i, run, n = 300000;
    SetPixelFormat( hdc, ChoosePixelFormat( hdc, &pfd ), &pfd );
    rc = wglCreateContext( hdc );
    if (!rc || !wglMakeCurrent( hdc, rc )) return 1;
    QueryPerformanceFrequency( &f );
    for (run = 0; run < 5; run++)
    {
        QueryPerformanceCounter( &a );
        for (i = 0; i < n; i++) glDepthMask( GL_TRUE );
        QueryPerformanceCounter( &b );
        printf( "%.2f us per call\n", (b.QuadPart - a.QuadPart) * 1e6 / f.QuadPart / n );
    }
    return 0;
}
