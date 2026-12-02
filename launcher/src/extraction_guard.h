#ifndef VLITHER_EXTRACTION_GUARD_H
#define VLITHER_EXTRACTION_GUARD_H

// Best-effort defense: hold checked directory handles without FILE_SHARE_DELETE
// and reject reparse points. This alone DOES NOT establish a race-free sandbox:
// directory renames have been observed despite open handles on Windows, so a
// hostile concurrent process can still invalidate a pathname after validation.
#include <windows.h>
#include <wincrypt.h>
#include <string>
#include <vector>
#include <cwchar>

inline bool vl_safe_component(const std::wstring &value) {
    if (value.empty() || value==L"." || value==L".." || value.back()==L'.' || value.back()==L' ') return false;
    for(size_t i=0;i<value.size();++i) {
        wchar_t c=value[i];
        if (c<32 || c==L'/' || c==L'\\' || c==L':' || c==L'<' || c==L'>' || c==L'"' || c==L'|' || c==L'?' || c==L'*') return false;
    }
    // Windows devices remain reserved when a file extension is appended.
    std::wstring stem=value.substr(0,value.find(L'.'));
    if(_wcsicmp(stem.c_str(),L"CON")==0 || _wcsicmp(stem.c_str(),L"PRN")==0 ||
       _wcsicmp(stem.c_str(),L"AUX")==0 || _wcsicmp(stem.c_str(),L"NUL")==0) return false;
    if(stem.size()==4 && (stem[3]>=L'1' && stem[3]<=L'9') &&
       (_wcsnicmp(stem.c_str(),L"COM",3)==0 || _wcsnicmp(stem.c_str(),L"LPT",3)==0)) return false;
    return true;
}

class ExtractionGuard {
    std::vector<HANDLE> directories_;
    std::vector<std::wstring> names_;
    HANDLE mutex_;
    bool owns_mutex_;
    ExtractionGuard(const ExtractionGuard&);
    ExtractionGuard& operator=(const ExtractionGuard&);
    bool lock_one(const std::wstring &name) {
        for (size_t i=0; i<names_.size(); ++i)
            if (_wcsicmp(names_[i].c_str(),name.c_str())==0) return true;
        HANDLE h=CreateFileW(name.c_str(),FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,NULL);
        if (h==INVALID_HANDLE_VALUE) return false;
        BY_HANDLE_FILE_INFORMATION info={};
        if (!GetFileInformationByHandle(h,&info) ||
            !(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) ||
            (info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)) {
            CloseHandle(h); return false;
        }
        directories_.push_back(h); names_.push_back(name); return true;
    }
public:
    ExtractionGuard():mutex_(NULL),owns_mutex_(false) {}
    ~ExtractionGuard() {
        for (size_t i=directories_.size();i>0;--i) CloseHandle(directories_[i-1]);
        if (owns_mutex_) ReleaseMutex(mutex_);
        if (mutex_) CloseHandle(mutex_);
    }
    // Serialize cooperating launchers in this logon session. Non-cooperating
    // processes or launchers in another session are outside this mutex's scope.
    bool acquire(const std::wstring &destination) {
        unsigned long long hash=1469598103934665603ULL;
        for (size_t i=0;i<destination.size();++i) {
            wchar_t c=destination[i]; if(c>=L'A' && c<=L'Z') c+=L'a'-L'A';
            hash^=(unsigned short)c; hash*=1099511628211ULL;
        }
        wchar_t name[96]; swprintf(name,96,L"Local\\VlitherExtract-%016llx",hash);
        mutex_=CreateMutexW(NULL,FALSE,name); if (!mutex_) return false;
        DWORD wait=WaitForSingleObject(mutex_,30000);
        owns_mutex_=(wait==WAIT_OBJECT_0 || wait==WAIT_ABANDONED);
        return owns_mutex_ && lock_path(destination);
    }
    bool lock_path(const std::wstring &path) {
        // Do not accept device paths, drive-relative paths or dot segments.
        // UNC destinations are rejected deliberately until their normalization
        // and security semantics have been verified on remote filesystems.
        if(path.size()<3 || path[1]!=L':' || path[2]!=L'\\' ||
           !((path[0]>=L'A'&&path[0]<=L'Z')||(path[0]>=L'a'&&path[0]<=L'z'))) return false;
        std::wstring current=path.substr(0,3);
        if(!lock_one(current)) return false;
        size_t start=3;
        while(start<path.size()) {
            size_t end=path.find(L'\\',start); if(end==std::wstring::npos) end=path.size();
            std::wstring part=path.substr(start,end-start);
            if(!vl_safe_component(part)) return false;
            if(current.back()!=L'\\') current+=L'\\'; current+=part;
            if(!lock_one(current)) return false;
            start=end+1;
        }
        return true;
    }
};

// Open a fresh unpredictable name directly with CREATE_NEW; unlike
// GetTempFileNameW followed by OPEN_EXISTING, this has no reopen window in
// which an attacker can substitute a hard link to an unrelated file.
inline HANDLE vl_create_temporary(const std::wstring &directory,std::wstring &name) {
    HCRYPTPROV provider=0;
    if(!CryptAcquireContextW(&provider,NULL,NULL,PROV_RSA_AES,CRYPT_VERIFYCONTEXT)) return INVALID_HANDLE_VALUE;
    HANDLE file=INVALID_HANDLE_VALUE;
    for(unsigned attempt=0;attempt<16 && file==INVALID_HANDLE_VALUE;++attempt) {
        unsigned char random[16]; if(!CryptGenRandom(provider,sizeof(random),random)) break;
        static const wchar_t hex[]=L"0123456789abcdef";
        name=directory+L"\\.vlither-";
        for(unsigned i=0;i<sizeof(random);++i) {name+=hex[random[i]>>4];name+=hex[random[i]&15];}
        name+=L".tmp";
        file=CreateFileW(name.c_str(),GENERIC_WRITE,0,NULL,CREATE_NEW,
            FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_OPEN_REPARSE_POINT,NULL);
        if(file==INVALID_HANDLE_VALUE && GetLastError()!=ERROR_FILE_EXISTS && GetLastError()!=ERROR_ALREADY_EXISTS) break;
    }
    CryptReleaseContext(provider,0); return file;
}
#endif
