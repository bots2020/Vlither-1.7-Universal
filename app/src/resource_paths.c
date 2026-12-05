#include "resource_paths.h"
#include <stdio.h>
#ifdef _WIN32
#include <windows.h>
#include <wchar.h>
#include <stdlib.h>

FILE *vlither_settings_open(int write_mode) {
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", NULL, 0);
    if (!n) {
        fprintf(stderr, "LOCALAPPDATA indisponivel para settings.dat.\n");
        return write_mode ? NULL : fopen("settings.dat", "rb");
    }
    wchar_t *path = (wchar_t *)malloc((n + 32) * sizeof(*path));
    if (!path) return NULL;
    if (!GetEnvironmentVariableW(L"LOCALAPPDATA", path, n)) { free(path); return NULL; }
    wcscat(path, L"\\Vlither");
    if (write_mode && !CreateDirectoryW(path, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) {
        fprintf(stderr, "Falha ao criar diretorio de configuracoes (erro Windows %lu).\n", (unsigned long)GetLastError());
        free(path); return NULL;
    }
    wcscat(path, L"\\settings.dat");
    FILE *f = _wfopen(path, write_mode ? L"wb" : L"rb");
    free(path);
    /* Existing portable settings are imported on first run, then saved per-user. */
    if (!f && !write_mode) f = fopen("settings.dat", "rb");
    return f;
}

void vlither_log_init(void) {
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", NULL, 0);
    if (!n) return;
    wchar_t *path = (wchar_t *)malloc((n + 32) * sizeof(*path));
    if (!path) return;
    if (!GetEnvironmentVariableW(L"LOCALAPPDATA", path, n)) { free(path); return; }
    wcscat(path, L"\\Vlither");
    if (!CreateDirectoryW(path, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) { free(path); return; }
    wcscat(path, L"\\vlither.log");
    /* Reopen streams only after verifying that the log path is writable. */
    FILE *probe = _wfopen(path, L"a");
    if (!probe) { free(path); return; }
    fclose(probe);
    _wfreopen(path, L"a", stdout);
    _wfreopen(path, L"a", stderr);
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
#ifdef VLITHER_D3D11
    fprintf(stderr, "\n--- Vlither 1.7 Direct3D 11 startup ---\n");
#else
    fprintf(stderr, "\n--- Vlither 1.7 Vulkan startup ---\n");
#endif
    fprintf(stderr, "Architecture: %s; compatibility: standard hardware backend\n", sizeof(void*) == 8 ? "x64" : "x86");
    free(path);
}

void vlither_resource_error(const char *message) {
    fprintf(stderr, "%s\n", message);
    if (!getenv("VLITHER_TEST_HEADLESS"))
        MessageBoxA(NULL, message, "Vlither - erro de inicializacao", MB_OK | MB_ICONERROR);
}

int vlither_paths_init(void) {
    DWORD capacity = 512;
    wchar_t *path = NULL;
    for (;;) {
        wchar_t *next = (wchar_t *)realloc(path, (size_t)capacity * sizeof(*path));
        if (!next) { free(path); break; }
        path = next;
        SetLastError(ERROR_SUCCESS);
        DWORD n = GetModuleFileNameW(NULL, path, capacity);
        if (!n) { free(path); break; }
        if (n < capacity) {
            wchar_t *slash = wcsrchr(path, L'\\');
            if (!slash) { free(path); break; }
            /* Retain the separator on drive roots, e.g. C:\\vlither.exe. */
            if (slash == path + 2 && path[1] == L':') slash[1] = L'\0';
            else *slash = L'\0';
            int ok = SetCurrentDirectoryW(path) != 0;
            free(path);
            if (ok) return 1;
            break;
        }
        if (capacity >= 32768) { free(path); break; }
        capacity *= 2;
    }
    MessageBoxW(NULL, L"Nao foi possivel localizar a pasta do executavel do Vlither. Verifique se o diretorio esta acessivel.", L"Vlither - erro de inicializacao", MB_OK | MB_ICONERROR);
    return 0;
}
#else
int vlither_paths_init(void) { return 1; }
void vlither_log_init(void) { }
void vlither_resource_error(const char *message) { fprintf(stderr, "%s\n", message); }
FILE *vlither_settings_open(int write_mode) { return fopen("settings.dat", write_mode ? "wb" : "rb"); }
#endif
