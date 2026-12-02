#include "../src/extraction_guard.h"

int wmain(int argc, wchar_t **argv) {
    if(argc<2) return 9;
    const wchar_t *bad[]={L"..",L".",L"a:b",L"a/b",L"a\\b",L"CON.txt",L"LPT1",L"x.",L"x ",L"x*",L"a\x1f"};
    for(unsigned i=0;i<sizeof(bad)/sizeof(*bad);++i) if(vl_safe_component(bad[i])) return 10;
    if(!vl_safe_component(L"Poppins-Regular.ttf") || !vl_safe_component(L"\u00e1\u6f22")) return 11;
    ExtractionGuard guard;
    if(!guard.acquire(argv[1])) return 2;
    std::wstring name;
    HANDLE file=vl_create_temporary(argv[1],name);
    if(file==INVALID_HANDLE_VALUE) return 3;
    const char data[]="ok"; DWORD written=0;
    bool ok=WriteFile(file,data,2,&written,NULL) && written==2;
    CloseHandle(file);
    if(!DeleteFileW(name.c_str()) || !ok) return 4;
    if(argc>2) Sleep(3000);
    return 0;
}
