#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shellapi.h>
#include <wincrypt.h>
#include <zlib.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdio>
#include "graphics_probe.h"
#include "payload_generated.h"
#include "../../app/src/launcher_ipc.h"

static HWND window, info, combo, progress, portable, status_label;
static HWND button_play, button_folder, button_reset, button_advanced, explanation, logo, title, subtitle;
static HFONT font_ui, font_title, font_small;
static UINT ui_dpi=96;
static bool advanced_mode=false;
static std::wstring preference_file;
static vl_graphics_probe gpu;
static bool vulkan64, d3d64;
static bool os64;
static bool test_mode;
static int recommended = -1;
static bool auto_start = true;
static FILE *log_file;
static const wchar_t *folders[] = {L"Vulkan\\x64",L"Vulkan\\x86",L"DirectX11\\x64",L"DirectX11\\x86"};
static const wchar_t *labels[] = {L"Vulkan x64",L"Vulkan x86",L"DirectX 11 x64",L"DirectX 11 x86"};

static int scale(int n) { return MulDiv(n,(int)ui_dpi,96); }
static const wchar_t *feature_name(unsigned value) {
    switch(value) { case 0xb100: return L"11_1"; case 0xb000: return L"11_0"; case 0xa100: return L"10_1"; case 0xa000: return L"10_0"; case 0x9300: return L"9_3 (experimental)"; default: return L"indisponível"; }
}
static void set_font(HWND h, HFONT font) { if(h && font) SendMessageW(h,WM_SETFONT,(WPARAM)font,TRUE); }
static void locate_preferences() {
    wchar_t p[MAX_PATH];
    if(SUCCEEDED(SHGetFolderPathW(NULL,CSIDL_LOCAL_APPDATA|CSIDL_FLAG_CREATE,NULL,0,p))) {
        std::wstring dir=std::wstring(p)+L"\\Vlither";
        if(CreateDirectoryW(dir.c_str(),NULL) || GetLastError()==ERROR_ALREADY_EXISTS) preference_file=dir+L"\\launcher.ini";
    }
}
static void save_preferences() {
    if(preference_file.empty()) return;
    wchar_t value[16]; swprintf(value,16,L"%d",(int)SendMessageW(combo,CB_GETCURSEL,0,0));
    WritePrivateProfileStringW(L"launcher",L"version",value,preference_file.c_str());
    WritePrivateProfileStringW(L"launcher",L"portable",SendMessageW(portable,BM_GETCHECK,0,0)==BST_CHECKED?L"1":L"0",preference_file.c_str());
}
static void show_advanced(bool show) {
    advanced_mode=show;
    HWND items[]={combo,portable,button_play,button_folder,button_reset,explanation};
    for(size_t i=0;i<sizeof(items)/sizeof(items[0]);++i) ShowWindow(items[i],show?SW_SHOW:SW_HIDE);
    if(show) {
        KillTimer(window,1); auto_start=false;
        SetWindowTextW(status_label,L"Selecione uma versão ou restaure a seleção automática.");
        SetWindowTextW(button_advanced,L"Voltar");
    } else SetWindowTextW(button_advanced,L"Configurações avançadas");
    RECT r={0,0,scale(600),scale(show?515:315)};
    AdjustWindowRect(&r,(DWORD)GetWindowLongPtrW(window,GWL_STYLE),FALSE);
    SetWindowPos(window,NULL,0,0,r.right-r.left,r.bottom-r.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    InvalidateRect(window,NULL,TRUE);
}

static bool sha256(const void *data, DWORD len, unsigned char out[32]) {
    HCRYPTPROV prov=0; HCRYPTHASH hash=0; DWORD size=32;
    bool ok=CryptAcquireContextW(&prov,NULL,NULL,PROV_RSA_AES,CRYPT_VERIFYCONTEXT) &&
        CryptCreateHash(prov,CALG_SHA_256,0,0,&hash) && CryptHashData(hash,(const BYTE*)data,len,0) &&
        CryptGetHashParam(hash,HP_HASHVAL,out,&size,0) && size==32;
    if(hash) CryptDestroyHash(hash); if(prov) CryptReleaseContext(prov,0); return ok;
}
static bool safe_component(const std::wstring &s) {
    return !s.empty() && s!=L"." && s!=L".." && s.find_first_of(L":/\\") == std::wstring::npos && s.back()!=L'.' && s.back()!=L' ';
}
static bool safe_dir(const std::wstring &path) {
    DWORD attr=GetFileAttributesW(path.c_str());
    if(attr==INVALID_FILE_ATTRIBUTES) {
        if(!CreateDirectoryW(path.c_str(),NULL) && GetLastError()!=ERROR_ALREADY_EXISTS) return false;
        attr=GetFileAttributesW(path.c_str());
    }
    return attr!=INVALID_FILE_ATTRIBUTES && (attr&FILE_ATTRIBUTE_DIRECTORY) && !(attr&FILE_ATTRIBUTE_REPARSE_POINT);
}
static bool root_dir(std::wstring &root) {
    wchar_t path[MAX_PATH];
    if (test_mode && GetEnvironmentVariableW(L"VLITHER_LAUNCHER_TEST_ROOT",path,MAX_PATH)>0) {
        if (!safe_dir(path)) return false;
    } else if (SendMessageW(portable,BM_GETCHECK,0,0)==BST_CHECKED) {
        DWORD n=GetModuleFileNameW(NULL,path,MAX_PATH); if(!n || n>=MAX_PATH) return false;
        wchar_t *slash=wcsrchr(path,L'\\'); if(!slash) return false; *slash=0;
    } else {
        if (FAILED(SHGetFolderPathW(NULL,CSIDL_LOCAL_APPDATA|CSIDL_FLAG_CREATE,NULL,0,path))) return false;
        root=std::wstring(path)+L"\\Vlither"; if(!safe_dir(root)) return false;
        root+=L"\\Clientes"; return safe_dir(root);
    }
    root=std::wstring(path)+L"\\Vlither-1.7"; return safe_dir(root);
}
static bool read_existing(const std::wstring &file,const PayloadFile &entry) {
    DWORD attr=GetFileAttributesW(file.c_str());
    if(attr==INVALID_FILE_ATTRIBUTES || (attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))) return false;
    HANDLE h=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if(h==INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size; bool ok=GetFileSizeEx(h,&size) && size.QuadPart==entry.size;
    std::vector<unsigned char> buf(ok ? entry.size : 0); DWORD got=0;
    if(ok) ok=ReadFile(h,buf.data(),entry.size,&got,NULL) && got==entry.size;
    CloseHandle(h); unsigned char hash[32]; return ok && sha256(buf.data(),entry.size,hash) && !memcmp(hash,entry.sha,32);
}
static bool install(int index,std::wstring &game_dir) {
    std::wstring root; if(!root_dir(root)) return false;
    std::wstring backend=index<2?L"Vulkan":L"DirectX11"; root+=L"\\"+backend;
    if(!safe_dir(root)) return false; root+=index%2==0?L"\\x64":L"\\x86";
    if(!safe_dir(root)) return false; game_dir=root;
    HRSRC res=FindResourceW(NULL,MAKEINTRESOURCEW(payloads[index].resource),RT_RCDATA);
    HGLOBAL loaded=res?LoadResource(NULL,res):NULL; const unsigned char *bytes=loaded?(const unsigned char*)LockResource(loaded):NULL;
    DWORD total=res?SizeofResource(NULL,res):0; if(!bytes) return false;
    const Payload &p=payloads[index]; SendMessageW(progress,PBM_SETRANGE32,0,p.count);
    for(unsigned i=0;i<p.count;++i) {
        const PayloadFile &f=p.files[i];
        if(f.offset>total || f.compressed>total-f.offset || f.size>64u*1024u*1024u) return false;
        std::wstring rel=f.path, dir=root; size_t start=0, pos;
        while((pos=rel.find(L'/',start))!=std::wstring::npos) {
            std::wstring part=rel.substr(start,pos-start); if(!safe_component(part)) return false;
            dir+=L"\\"+part; if(!safe_dir(dir)) return false; start=pos+1;
        }
        std::wstring name=rel.substr(start); if(!safe_component(name)) return false;
        std::wstring target=dir+L"\\"+name;
        if(!read_existing(target,f)) {
            DWORD attr=GetFileAttributesW(target.c_str());
            if(attr!=INVALID_FILE_ATTRIBUTES && (attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))) return false;
            std::vector<unsigned char> data(f.size ? f.size : 1);
            z_stream s={}; s.next_in=(Bytef*)(bytes+f.offset); s.avail_in=f.compressed; s.next_out=data.data(); s.avail_out=f.size;
            if(inflateInit2(&s,-MAX_WBITS)!=Z_OK) return false;
            int zr=inflate(&s,Z_FINISH); inflateEnd(&s);
            unsigned char hash[32]; if(zr!=Z_STREAM_END || s.total_out!=f.size || !sha256(data.data(),f.size,hash) || memcmp(hash,f.sha,32)) return false;
            // CREATE_NEW avoids following an existing reparse point on a temporary file.
            wchar_t temp[MAX_PATH]; if(!GetTempFileNameW(dir.c_str(),L"vlt",0,temp)) return false;
            HANDLE h=CreateFileW(temp,GENERIC_WRITE,0,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
            if(h==INVALID_HANDLE_VALUE) { DeleteFileW(temp); return false; }
            DWORD written=0; bool ok=WriteFile(h,data.data(),f.size,&written,NULL) && written==f.size && FlushFileBuffers(h);
            CloseHandle(h); if(ok) ok=MoveFileExW(temp,target.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
            if(!ok) {DeleteFileW(temp); return false;}
        }
        SendMessageW(progress,PBM_SETPOS,i+1,0);
        MSG m; while(PeekMessageW(&m,NULL,0,0,PM_REMOVE)) { if(m.message!=WM_QUIT){TranslateMessage(&m);DispatchMessageW(&m);} }
    }
    return true;
}
static bool compatible(int i) { return i==0 ? vulkan64 : i==1 ? gpu.vulkan_ok : i==2 ? d3d64 : gpu.d3d11_ok; }
static void probe_64() {
    if(!os64) return;
    HRSRC res=FindResourceW(NULL,MAKEINTRESOURCEW(105),RT_RCDATA); HGLOBAL h=res?LoadResource(NULL,res):NULL;
    const void *data=h?LockResource(h):NULL; DWORD size=res?SizeofResource(NULL,res):0;
    wchar_t dir[MAX_PATH],file[MAX_PATH];
    if(!data || !GetTempPathW(MAX_PATH,dir) || !GetTempFileNameW(dir,L"vlp",0,file)) return;
    HANDLE f=CreateFileW(file,GENERIC_WRITE,0,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    DWORD written=0; bool ok=f!=INVALID_HANDLE_VALUE && WriteFile(f,data,size,&written,NULL) && written==size;
    if(f!=INVALID_HANDLE_VALUE) CloseHandle(f);
    if(ok) {
        std::wstring cmd=L"\""+std::wstring(file)+L"\""; STARTUPINFOW si={};si.cb=sizeof(si); PROCESS_INFORMATION pi={};
        if(CreateProcessW(file,&cmd[0],NULL,NULL,FALSE,CREATE_NO_WINDOW,NULL,dir,&si,&pi)) {
            if(WaitForSingleObject(pi.hProcess,15000)==WAIT_OBJECT_0) {DWORD code=0; if(GetExitCodeProcess(pi.hProcess,&code) && code<4){vulkan64=(code&1)!=0;d3d64=(code&2)!=0;}}
            CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
        }
    }
    DeleteFileW(file);
}
static int selected() { int v=(int)SendMessageW(combo,CB_GETCURSEL,0,0); return v==0?recommended:v-1; }
static void play() {
    KillTimer(window,1);
    int i=selected(); if(i<0 || i>3 || !compatible(i)) {MessageBoxW(window,L"Esta versão não foi identificada como compatível. Escolha a seleção automática ou outra versão disponível.",L"Vlither",MB_ICONWARNING);return;}
    save_preferences();
    EnableWindow(GetDlgItem(window,100),FALSE); EnableWindow(combo,FALSE); EnableWindow(portable,FALSE);
    SetWindowTextW(status_label,L"Verificando integridade e preparando arquivos..."); UpdateWindow(status_label);
    if(log_file){fwprintf(log_file,L"Iniciando verificacao: %ls\n",labels[i]);fflush(log_file);}
    std::wstring dir; bool installed=install(i,dir);
    EnableWindow(GetDlgItem(window,100),TRUE); EnableWindow(combo,TRUE); EnableWindow(portable,TRUE);
    if(!installed) {SetWindowTextW(status_label,L"Falha na verificação ou extração.");if(log_file){fwprintf(log_file,L"Falha ao verificar ou extrair arquivos\n");fflush(log_file);} MessageBoxW(window,L"Não foi possível verificar ou extrair os arquivos. Verifique espaço, permissões e integridade.",L"Vlither",MB_ICONERROR);return;}
    SetWindowTextW(status_label,L"Iniciando Vlither..."); UpdateWindow(status_label);
    for (;;) {
        wchar_t event_name[96];
        swprintf(event_name,96,L"Local\\VlitherReady-%lu-%lu",GetCurrentProcessId(),GetTickCount());
        HANDLE ready=CreateEventW(NULL,TRUE,FALSE,event_name);
        if(!ready) {MessageBoxW(window,L"Não foi possível preparar a inicialização.",L"Vlither",MB_ICONERROR);return;}
        std::wstring exe=dir+L"\\"+payloads[i].exe;
        std::wstring cmd=L"\""+exe+L"\" --vlither-ready-event="+event_name;
        STARTUPINFOW si={}; si.cb=sizeof(si); PROCESS_INFORMATION pi={};
        bool started=CreateProcessW(exe.c_str(),&cmd[0],NULL,NULL,FALSE,0,NULL,dir.c_str(),&si,&pi)!=0;
        bool graphics_failure=!started;
        if(started) {
            CloseHandle(pi.hThread);
            HANDLE handles[]={ready,pi.hProcess};
            DWORD result=WaitForMultipleObjects(2,handles,FALSE,60000);
            DWORD code=0;
            graphics_failure=result==WAIT_OBJECT_0+1 && GetExitCodeProcess(pi.hProcess,&code) && code==VLITHER_EXIT_GRAPHICS_INIT;
            CloseHandle(pi.hProcess);
        }
        CloseHandle(ready);
        int fallback=i+2;
        if(graphics_failure && i<2 && compatible(fallback)) {
            if(log_file){fwprintf(log_file,L"Falha grafica Vulkan; tentando %ls\n",labels[fallback]);fflush(log_file);}
            SetWindowTextW(status_label,L"Tentando DirectX 11..."); UpdateWindow(status_label);
            i=fallback;
            if(!install(i,dir)) {MessageBoxW(window,L"Não foi possível preparar DirectX 11.",L"Vlither",MB_ICONERROR);return;}
            continue;
        }
        if(!started) {MessageBoxW(window,L"Não foi possível iniciar o jogo.",L"Vlither",MB_ICONERROR);return;}
        DestroyWindow(window); return;
    }
}
static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if(msg==WM_TIMER && wp==1) {KillTimer(h,1);play();return 0;}
    if(msg==WM_COMMAND) {
        int id=LOWORD(wp);
        if(id==100) play();
        else if(id==101) {std::wstring root;if(root_dir(root)) ShellExecuteW(h,L"open",root.c_str(),NULL,NULL,SW_SHOWNORMAL);}
        else if(id==102) show_advanced(!advanced_mode);
        else if(id==103) {SendMessageW(combo,CB_SETCURSEL,0,0);SendMessageW(portable,BM_SETCHECK,BST_UNCHECKED,0);save_preferences();SetWindowTextW(explanation,L"Seleção automática restaurada. Os arquivos serão verificados ao jogar.");}
        else if((HWND)lp==combo && HIWORD(wp)==CBN_SELCHANGE) {
            int v=(int)SendMessageW(combo,CB_GETCURSEL,0,0);
            if(v>0 && !compatible(v-1)) { SendMessageW(combo,CB_SETCURSEL,0,0); SetWindowTextW(explanation,L"Versão indisponível: arquitetura ou suporte gráfico não detectado."); }
            else SetWindowTextW(explanation,L"Ao jogar, arquivos ausentes ou corrompidos serão reparados.");
        }
        return 0;
    }
    if(msg==WM_DRAWITEM) {
        DRAWITEMSTRUCT *d=(DRAWITEMSTRUCT*)lp;
        if(d->CtlType==ODT_COMBOBOX) {
            bool disabled=d->itemID!=0 && d->itemID!=UINT(-1) && !compatible((int)d->itemID-1);
            COLORREF bg=(d->itemState&ODS_SELECTED)?RGB(38,65,54):RGB(33,42,44);
            HBRUSH b=CreateSolidBrush(bg); FillRect(d->hDC,&d->rcItem,b); DeleteObject(b);
            SetBkMode(d->hDC,TRANSPARENT); SetTextColor(d->hDC,disabled?RGB(115,126,123):RGB(233,240,236));
            if(d->itemID!=UINT(-1)) {wchar_t value[160]={};SendMessageW(d->hwndItem,CB_GETLBTEXT,d->itemID,(LPARAM)value);RECT t=d->rcItem;t.left+=scale(10);DrawTextW(d->hDC,value,-1,&t,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);}
            return TRUE;
        }
        if(d->CtlType==ODT_BUTTON) {
            bool primary=d->CtlID==100; bool down=(d->itemState&ODS_SELECTED)!=0; bool disabled=(d->itemState&ODS_DISABLED)!=0;
            COLORREF bg=disabled?RGB(42,48,48):primary?(down?RGB(31,134,84):RGB(37,167,101)):(down?RGB(49,67,61):RGB(35,47,44));
            HBRUSH b=CreateSolidBrush(bg); HPEN pen=CreatePen(PS_SOLID,1,primary?bg:RGB(68,90,79));
            HGDIOBJ oldb=SelectObject(d->hDC,b),oldp=SelectObject(d->hDC,pen); RECT r=d->rcItem; RoundRect(d->hDC,r.left,r.top,r.right,r.bottom,scale(9),scale(9)); SelectObject(d->hDC,oldb); SelectObject(d->hDC,oldp); DeleteObject(b);DeleteObject(pen);
            wchar_t value[160]={}; GetWindowTextW(d->hwndItem,value,160); SetBkMode(d->hDC,TRANSPARENT); SetTextColor(d->hDC,disabled?RGB(125,138,131):RGB(239,247,242)); DrawTextW(d->hDC,value,-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX); if(d->itemState&ODS_FOCUS){InflateRect(&r,-scale(4),-scale(4));DrawFocusRect(d->hDC,&r);} return TRUE;
        }
    }
    if(msg==WM_CTLCOLORSTATIC || msg==WM_CTLCOLORBTN) {SetTextColor((HDC)wp,RGB(216,230,222));SetBkColor((HDC)wp,RGB(20,27,26));SetDCBrushColor((HDC)wp,RGB(20,27,26));return (LRESULT)GetStockObject(DC_BRUSH);}
    if(msg==WM_ERASEBKGND) {RECT r;GetClientRect(h,&r);HBRUSH b=CreateSolidBrush(RGB(20,27,26));FillRect((HDC)wp,&r,b);DeleteObject(b);return 1;}
    if(msg==WM_DESTROY){PostQuitMessage(0);return 0;} return DefWindowProcW(h,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR command,int show) {
    typedef BOOL (WINAPI *DpiAware)(); DpiAware set_dpi=(DpiAware)GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetProcessDPIAware"); if(set_dpi) set_dpi();
    HDC screen=GetDC(NULL); if(screen) {int dpi=GetDeviceCaps(screen,LOGPIXELSX); if(dpi>=96 && dpi<=384)ui_dpi=(UINT)dpi; ReleaseDC(NULL,screen);}
    INITCOMMONCONTROLSEX cc={sizeof(cc),ICC_PROGRESS_CLASS}; InitCommonControlsEx(&cc);
    WNDCLASSW wc={}; wc.hInstance=inst;wc.lpfnWndProc=proc;wc.lpszClassName=L"VlitherLauncher";wc.hCursor=LoadCursor(NULL,IDC_ARROW);wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(1));RegisterClassW(&wc);
    RECT desired={0,0,scale(600),scale(315)}; DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX; AdjustWindowRect(&desired,style,FALSE);
    window=CreateWindowW(wc.lpszClassName,L"Vlither 1.7",style,CW_USEDEFAULT,CW_USEDEFAULT,desired.right-desired.left,desired.bottom-desired.top,NULL,NULL,inst,NULL);
    if(!window) return 1;
    font_ui=CreateFontW(-scale(15),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    font_title=CreateFontW(-scale(27),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    font_small=CreateFontW(-scale(13),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    SYSTEM_INFO si; GetNativeSystemInfo(&si); os64=si.wProcessorArchitecture==PROCESSOR_ARCHITECTURE_AMD64 || si.wProcessorArchitecture==PROCESSOR_ARCHITECTURE_ARM64;
    vl_probe_graphics(window,&gpu); probe_64(); recommended=os64?(vulkan64?0:(d3d64?2:-1)):(gpu.vulkan_ok?1:(gpu.d3d11_ok?3:-1));
    wchar_t logpath[MAX_PATH]; if(SUCCEEDED(SHGetFolderPathW(NULL,CSIDL_LOCAL_APPDATA|CSIDL_FLAG_CREATE,NULL,0,logpath))) {
        std::wstring dir=std::wstring(logpath)+L"\\Vlither";
        if(safe_dir(dir)) {log_file=_wfopen((dir+L"\\launcher.log").c_str(),L"a");if(log_file){fwprintf(log_file,L"Launcher: SO %ls, Vulkan %d, DirectX %d, FL 0x%x\n",os64?L"64":L"32",gpu.vulkan_ok,gpu.d3d11_ok,gpu.d3d_feature_level);fflush(log_file);}}
    }
    logo=CreateWindowW(L"STATIC",NULL,WS_CHILD|WS_VISIBLE|SS_ICON,scale(28),scale(24),scale(48),scale(48),window,NULL,inst,NULL);
    HICON icon=(HICON)LoadImageW(inst,MAKEINTRESOURCEW(1),IMAGE_ICON,scale(48),scale(48),LR_DEFAULTCOLOR); if(icon) {SendMessageW(logo,STM_SETICON,(WPARAM)icon,0);SendMessageW(window,WM_SETICON,ICON_SMALL,(LPARAM)icon);}
    title=CreateWindowW(L"STATIC",L"VLITHER",WS_CHILD|WS_VISIBLE,scale(91),scale(22),scale(280),scale(37),window,NULL,inst,NULL);set_font(title,font_title);
    subtitle=CreateWindowW(L"STATIC",L"CLIENTE UNIVERSAL  •  VERSÃO 1.7",WS_CHILD|WS_VISIBLE,scale(92),scale(62),scale(420),scale(22),window,NULL,inst,NULL);set_font(subtitle,font_small);
    wchar_t text[700]; swprintf(text,700,L"Windows %ls  •  %ls\nRenderizador: %ls     Direct3D Feature Level %ls",os64?L"64 bits":L"32 bits",gpu.gpu_name[0]?gpu.gpu_name:L"GPU não identificada",recommended>=0?labels[recommended]:L"nenhum detectado",feature_name(gpu.d3d_feature_level));
    info=CreateWindowW(L"STATIC",text,WS_CHILD|WS_VISIBLE,scale(30),scale(112),scale(540),scale(60),window,NULL,inst,NULL);set_font(info,font_ui);
    status_label=CreateWindowW(L"STATIC",L"Selecionando a melhor versão...",WS_CHILD|WS_VISIBLE,scale(30),scale(181),scale(540),scale(25),window,NULL,inst,NULL);set_font(status_label,font_ui);
    progress=CreateWindowW(PROGRESS_CLASSW,NULL,WS_CHILD|WS_VISIBLE,scale(30),scale(218),scale(540),scale(10),window,NULL,inst,NULL);
    typedef HRESULT (WINAPI *SetTheme)(HWND,LPCWSTR,LPCWSTR); HMODULE ux=LoadLibraryW(L"uxtheme.dll"); if(ux){SetTheme settheme=(SetTheme)GetProcAddress(ux,"SetWindowTheme");if(settheme)settheme(progress,L"",L"");} SendMessageW(progress,PBM_SETBKCOLOR,0,RGB(43,57,51));SendMessageW(progress,PBM_SETBARCOLOR,0,RGB(43,188,117));
    button_advanced=CreateWindowW(L"BUTTON",L"Configurações avançadas",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,scale(365),scale(254),scale(205),scale(36),window,(HMENU)102,inst,NULL);set_font(button_advanced,font_small);
    combo=CreateWindowW(L"COMBOBOX",NULL,WS_CHILD|WS_TABSTOP|CBS_DROPDOWNLIST|CBS_OWNERDRAWFIXED|CBS_HASSTRINGS|WS_VSCROLL,scale(30),scale(312),scale(540),scale(185),window,(HMENU)110,inst,NULL);set_font(combo,font_ui);SendMessageW(combo,CB_SETITEMHEIGHT,(WPARAM)-1,scale(31));SendMessageW(combo,CB_SETITEMHEIGHT,0,scale(30));
    SendMessageW(combo,CB_ADDSTRING,0,(LPARAM)L"Seleção automática — recomendada");
    for(int i=0;i<4;i++){std::wstring l=labels[i]; if(!compatible(i)) l+=L" — não compatível ou não detectado"; SendMessageW(combo,CB_ADDSTRING,0,(LPARAM)l.c_str());}
    locate_preferences(); int choice=preference_file.empty()?0:(int)GetPrivateProfileIntW(L"launcher",L"version",0,preference_file.c_str()); if(choice<0 || choice>4 || (choice>0 && !compatible(choice-1)))choice=0; SendMessageW(combo,CB_SETCURSEL,choice,0);
    portable=CreateWindowW(L"BUTTON",L"Modo portátil (ao lado deste executável)",WS_CHILD|WS_TABSTOP|BS_AUTOCHECKBOX,scale(30),scale(354),scale(430),scale(25),window,NULL,inst,NULL);set_font(portable,font_ui); if(!preference_file.empty() && GetPrivateProfileIntW(L"launcher",L"portable",0,preference_file.c_str()))SendMessageW(portable,BM_SETCHECK,BST_CHECKED,0);
    explanation=CreateWindowW(L"STATIC",L"Ao jogar, arquivos ausentes ou corrompidos serão reparados.",WS_CHILD,scale(30),scale(387),scale(540),scale(22),window,NULL,inst,NULL);set_font(explanation,font_small);
    button_play=CreateWindowW(L"BUTTON",L"Reparar e jogar",WS_CHILD|WS_TABSTOP|BS_OWNERDRAW,scale(30),scale(420),scale(165),scale(40),window,(HMENU)100,inst,NULL);set_font(button_play,font_ui);
    button_folder=CreateWindowW(L"BUTTON",L"Abrir pasta do jogo",WS_CHILD|WS_TABSTOP|BS_OWNERDRAW,scale(205),scale(420),scale(175),scale(40),window,(HMENU)101,inst,NULL);set_font(button_folder,font_ui);
    button_reset=CreateWindowW(L"BUTTON",L"Restaurar automático",WS_CHILD|WS_TABSTOP|BS_OWNERDRAW,scale(390),scale(420),scale(180),scale(40),window,(HMENU)103,inst,NULL);set_font(button_reset,font_small);
    if(command && wcsncmp(command,L"--test-extract=",15)==0 && command[15]>=L'0' && command[15]<=L'3' && (!command[16] || (command[16]==L' ' && !command[17]))) {
        test_mode=true; std::wstring directory; bool ok=install(command[15]-L'0',directory); DestroyWindow(window); return ok?0:2;
    }
    if ((GetAsyncKeyState(VK_SHIFT)&0x8000) || (command && wcsstr(command,L"--advanced"))) auto_start=false;
    ShowWindow(window,show); UpdateWindow(window);
    if(auto_start && recommended>=0) SetTimer(window,1,2000,NULL);
    else if(!auto_start) show_advanced(true);
    else {SetWindowTextW(status_label,L"Nenhum renderizador compatível foi detectado.");show_advanced(true);}
    MSG m;while(GetMessageW(&m,NULL,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}if(log_file)fclose(log_file);return (int)m.wParam;
}
