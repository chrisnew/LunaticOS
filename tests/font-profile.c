/* Public API regression for our own registry profile, isolated prefixes only. */
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <uxtheme.h>
#include <vssym32.h>
#include <stdio.h>
#include <stddef.h>
#include <wchar.h>

static const WCHAR key_name[]=L"Software\\Win4Wine\\ThemeProfiles\\JapaneseXPLuna";
static const WCHAR *names[]={L"CaptionFont",L"SmallCaptionFont",L"MenuFont",L"StatusFont",L"MessageFont",L"IconFont",L"StartFont",L"ClockFont",L"TaskFont"};
static const int ids[]={TMT_CAPTIONFONT,TMT_SMALLCAPTIONFONT,TMT_MENUFONT,TMT_STATUSFONT,TMT_MSGBOXFONT,TMT_ICONTITLEFONT};
static int failures;
static HTHEME clock_theme,task_theme;
static void check(BOOL ok,const char *label)
{
    if(!ok){fprintf(stderr,"FAIL: %s\n",label);failures++;}
}
static void dword(HKEY key,LPCWSTR name,DWORD value)
{
    check(!RegSetValueExW(key,name,0,REG_DWORD,(BYTE*)&value,sizeof(value)),"write own profile DWORD");
}
static HRESULT query(HTHEME window,HTHEME start,int role,LOGFONTW *font)
{
    ZeroMemory(font,sizeof(*font));
    if(role==8)return GetThemeFont(task_theme,NULL,0,TS_NORMAL,TMT_FONT,font);
    if(role==7)return GetThemeFont(clock_theme,NULL,CLP_TIME,CLS_NORMAL,TMT_FONT,font);
    return role==6?GetThemeFont(start,NULL,BP_PUSHBUTTON,PBS_NORMAL,TMT_FONT,font):GetThemeSysFont(window,ids[role],font);
}
static BOOL equal(const LOGFONTW *a,const LOGFONTW *b)
{
    return !memcmp(a,b,offsetof(LOGFONTW,lfFaceName)) && !lstrcmpW(a->lfFaceName,b->lfFaceName);
}
static void compare(HTHEME window,HTHEME start,int role,const LOGFONTW *expected)
{
    LOGFONTW actual={0};
    HRESULT hr=query(window,start,role,&actual);
    if(FAILED(hr)||!equal(&actual,expected))
    {
        fprintf(stderr,"role %d: hr=%08lx face=%ls height=%ld weight=%ld italic=%u; expected face=%ls height=%ld weight=%ld italic=%u\n",
                role,(unsigned long)hr,actual.lfFaceName,actual.lfHeight,actual.lfWeight,actual.lfItalic,
                expected->lfFaceName,expected->lfHeight,expected->lfWeight,expected->lfItalic);
        failures++;
    }
}
int wmain(int argc,WCHAR **argv)
{
    HKEY key;
    LOGFONTW saved[9],baseline[9],expected[9],custom,actual;
    DWORD type,size,enabled,version;
    HTHEME window,start,ordinary,ordinary_toolbar;
    NONCLIENTMETRICSW n={0},changed;
    HDC dc;
    int dpi;
    WCHAR theme_path[MAX_PATH];DWORD path_size=sizeof(theme_path),path_type;
    HRESULT ordinary_hr;
    LOGFONTW ordinary_font={0},clock_zero_font={0};
    HRESULT clock_zero_hr,task_outside_hr;
    LOGFONTW task_outside_font={0},ordinary_toolbar_font={0};
    HRESULT ordinary_toolbar_hr;
    if(argc!=2||wcscmp(argv[1],L"--isolated-prefix"))return 2;
    if(!SetProcessDPIAware()||!GetEnvironmentVariableW(L"WIN4WINE_EXTERNAL_SHELL",NULL,0))return 2;
    if(RegOpenKeyExW(HKEY_CURRENT_USER,key_name,0,KEY_READ|KEY_WRITE,&key))return 2;
    size=sizeof(enabled);
    if(RegQueryValueExW(key,L"Enabled",NULL,&type,(BYTE*)&enabled,&size)||type!=REG_DWORD||enabled!=1)return 2;
    size=sizeof(version);
    if(RegQueryValueExW(key,L"Version",NULL,&type,(BYTE*)&version,&size)||type!=REG_DWORD||version!=1)return 2;
    if(RegQueryValueExW(key,L"ThemePath",NULL,&path_type,(BYTE*)theme_path,&path_size)||path_type!=REG_SZ)return 2;
    for(int i=0;i<9;i++)
    {
        size=sizeof(saved[i]);
        if(RegQueryValueExW(key,names[i],NULL,&type,(BYTE*)&saved[i],&size)||type!=REG_BINARY||size!=sizeof(saved[i]))return 2;
    }
    dc=GetDC(NULL);dpi=GetDeviceCaps(dc,LOGPIXELSY);ReleaseDC(NULL,dc);
    window=OpenThemeData(NULL,L"Window");start=OpenThemeData(NULL,L"Start::Button");ordinary=OpenThemeData(NULL,L"Button");
    clock_theme=OpenThemeData(NULL,L"TrayNotify::Clock");
    task_theme=OpenThemeData(NULL,L"TaskBand::Toolbar");
    ordinary_toolbar=OpenThemeData(NULL,L"Toolbar");
    if(!task_theme||!clock_theme||!window||!start||!ordinary||!IsThemeActive())return 2;
    ordinary_hr=GetThemeFont(ordinary,NULL,BP_PUSHBUTTON,PBS_NORMAL,TMT_FONT,&ordinary_font);
    ordinary_toolbar_hr=GetThemeFont(ordinary_toolbar,NULL,TP_BUTTON,TS_NORMAL,TMT_FONT,&ordinary_toolbar_font);
    dword(key,L"Enabled",0);
    task_outside_hr=GetThemeFont(task_theme,NULL,0,TS_OTHERSIDEHOT+1,TMT_FONT,&task_outside_font);
    for(int i=0;i<9;i++)check(SUCCEEDED(query(window,start,i,&baseline[i])),"disabled baseline API");
    clock_zero_hr=GetThemeFont(clock_theme,NULL,CLP_TIME,0,TMT_FONT,&clock_zero_font);
    dword(key,L"Enabled",1);
    check(GetThemeFont(clock_theme,NULL,CLP_TIME,0,TMT_FONT,&actual)==clock_zero_hr,"non-normal Clock state result unchanged");
    if(SUCCEEDED(clock_zero_hr))check(equal(&actual,&clock_zero_font),"non-normal Clock state font unchanged");
    check(SUCCEEDED(GetThemeSysFont((HTHEME)(ULONG_PTR)1,TMT_CAPTIONFONT,&actual))
          &&equal(&actual,&baseline[0]),"non-profile handle keeps Wine's original metric behavior");
    check(GetThemeFont(NULL,NULL,BP_PUSHBUTTON,PBS_NORMAL,TMT_FONT,&actual)==E_HANDLE,
          "NULL font handle keeps original error");
    for(int i=0;i<9;i++)
    {
        expected[i]=saved[i];expected[i].lfHeight=MulDiv(saved[i].lfHeight,dpi,96);
        compare(window,start,i,&expected[i]);
    }
    check(GetThemeFont(task_theme,NULL,0,TS_OTHERSIDEHOT+1,TMT_FONT,&actual)==task_outside_hr,"outside task state result unchanged");
    if(SUCCEEDED(task_outside_hr))check(equal(&actual,&task_outside_font),"outside task state font unchanged");
    check(GetThemeFont(ordinary_toolbar,NULL,TP_BUTTON,TS_NORMAL,TMT_FONT,&actual)==ordinary_toolbar_hr,"ordinary Toolbar result unchanged");
    if(SUCCEEDED(ordinary_toolbar_hr))check(equal(&actual,&ordinary_toolbar_font),"ordinary Toolbar font unchanged");
    check(GetThemeFont(ordinary,NULL,BP_PUSHBUTTON,PBS_NORMAL,TMT_FONT,&actual)==ordinary_hr,"ordinary Button query unchanged");
    if(SUCCEEDED(ordinary_hr))check(equal(&actual,&ordinary_font),"ordinary Button font unchanged");
    /* A user-selected profile font wins over the defaults; no SPI write on GET. */
    custom=saved[0];lstrcpyW(custom.lfFaceName,L"Tahoma");custom.lfHeight=-15;custom.lfWeight=400;
    check(!RegSetValueExW(key,names[0],0,REG_BINARY,(BYTE*)&custom,sizeof(custom)),"write custom profile caption");
    custom.lfHeight=MulDiv(-15,dpi,96);compare(window,start,0,&custom);
    check(!RegSetValueExW(key,names[0],0,REG_BINARY,(BYTE*)&saved[0],sizeof(saved[0])),"restore caption");
    custom=saved[7];lstrcpyW(custom.lfFaceName,L"Tahoma");custom.lfHeight=-18;custom.lfWeight=700;
    check(!RegSetValueExW(key,names[7],0,REG_BINARY,(BYTE*)&custom,sizeof(custom)),"write custom clock profile");
    custom.lfHeight=MulDiv(-18,dpi,96);compare(window,start,7,&custom);
    check(!RegSetValueExW(key,names[7],0,REG_BINARY,(BYTE*)&saved[7],sizeof(saved[7])),"restore clock font");
    custom=saved[8];lstrcpyW(custom.lfFaceName,L"Tahoma");custom.lfHeight=-17;custom.lfWeight=700;
    check(!RegSetValueExW(key,names[8],0,REG_BINARY,(BYTE*)&custom,sizeof(custom)),"write custom task profile");
    custom.lfHeight=MulDiv(-17,dpi,96);compare(window,start,8,&custom);
    check(!RegSetValueExW(key,names[8],0,REG_BINARY,(BYTE*)&saved[8],sizeof(saved[8])),"restore task font");
    for(int state=TS_NORMAL;state<=TS_OTHERSIDEHOT;state++)
        check(SUCCEEDED(GetThemeFont(task_theme,NULL,TP_BUTTON,state,TMT_FONT,&actual))
              &&equal(&actual,&expected[8]),"all task button states use profile");
    for(int state=0;state<=TS_OTHERSIDEHOT;state++)
        check(SUCCEEDED(GetThemeFont(task_theme,NULL,0,state,TMT_FONT,&actual))
              &&equal(&actual,&expected[8]),"task default-part states use profile");
    for(int role=6;role<9;role++)
    {
        /* Invalid or missing data falls back to the unprofiled property. */
        check(!RegSetValueExW(key,names[role],0,REG_BINARY,(BYTE*)&saved[role],1),"write invalid font length");
        compare(window,start,role,&baseline[role]);
        check(!RegDeleteValueW(key,names[role]),"remove own profile part font");compare(window,start,role,&baseline[role]);
        check(!RegSetValueExW(key,names[role],0,REG_BINARY,(BYTE*)&saved[role],sizeof(saved[role])),"restore part font");
        for(int bad=0;bad<3;bad++)
        {
            custom=saved[role];
            if(bad==0)custom.lfHeight=16;
            if(bad==1)for(unsigned i=0;i<LF_FACESIZE;i++)custom.lfFaceName[i]='X';
            if(bad==2)memset(&custom,0xff,sizeof(custom));
            check(!RegSetValueExW(key,names[role],0,REG_BINARY,(BYTE*)&custom,sizeof(custom)),"write malformed LOGFONT");
            compare(window,start,role,&baseline[role]);
        }
        check(!RegSetValueExW(key,names[role],0,REG_SZ,(BYTE*)&saved[role],sizeof(saved[role])),"write wrong registry type");
        compare(window,start,role,&baseline[role]);
        check(!RegSetValueExW(key,names[role],0,REG_BINARY,(BYTE*)&saved[role],sizeof(saved[role])),"restore valid LOGFONT");
    }
    dword(key,L"Version",99);for(int i=0;i<9;i++)compare(window,start,i,&baseline[i]);dword(key,L"Version",version);
    check(!RegSetValueExW(key,L"ThemePath",0,REG_SZ,(BYTE*)L"C:\\not-the-active-theme.msstyles",sizeof(L"C:\\not-the-active-theme.msstyles")),"write mismatching path");
    for(int i=0;i<9;i++)compare(window,start,i,&baseline[i]);
    check(!RegSetValueExW(key,L"ThemePath",0,path_type,(BYTE*)theme_path,path_size),"restore profile path");
    for(int setting=0;setting<2;setting++)
    {
        LPCWSTR value=setting?L"SizeName":L"ColorName";
        WCHAR saved_name[128];DWORD bytes=sizeof(saved_name),kind;
        check(!RegQueryValueExW(key,value,NULL,&kind,(BYTE*)saved_name,&bytes),"read theme selection");
        check(!RegSetValueExW(key,value,0,REG_SZ,(BYTE*)L"NoMatch",sizeof(L"NoMatch")),"write mismatching selection");
        for(int i=0;i<9;i++)compare(window,start,i,&baseline[i]);
        check(!RegSetValueExW(key,value,0,kind,(BYTE*)saved_name,bytes),"restore theme selection");
    }
    n.cbSize=sizeof(n);
    if(SystemParametersInfoW(SPI_GETNONCLIENTMETRICS,sizeof(n),&n,0))
    {
        changed=n;changed.lfCaptionFont=saved[0];changed.lfCaptionFont.lfHeight=MulDiv(-17,dpi,96);
        lstrcpyW(changed.lfCaptionFont.lfFaceName,L"Tahoma");
        check(SystemParametersInfoW(SPI_SETNONCLIENTMETRICS,sizeof(changed),&changed,0),"temporary user SPI caption");
        check(SUCCEEDED(GetThemeSysFont(NULL,TMT_CAPTIONFONT,&actual))&&equal(&actual,&changed.lfCaptionFont),"NULL theme keeps user SPI override");
        compare(window,start,0,&expected[0]);
        check(SystemParametersInfoW(SPI_SETNONCLIENTMETRICS,sizeof(n),&n,0),"restore user SPI metrics");
    }
    else check(FALSE,"read user SPI metrics");
    dword(key,L"Enabled",0);for(int i=0;i<9;i++)compare(window,start,i,&baseline[i]);dword(key,L"Enabled",enabled);
    CloseThemeData(ordinary_toolbar);CloseThemeData(task_theme);CloseThemeData(clock_theme);CloseThemeData(ordinary);CloseThemeData(start);CloseThemeData(window);RegCloseKey(key);
    if(!failures)printf("PASS: profile fonts, DPI %d, user overrides, missing/invalid data, path/version/disabled fallback, SPI semantics\n",dpi);
    return failures?1:0;
}
