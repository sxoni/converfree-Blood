// Included by bridge.c. Only the verified executable is moved into the app folder.
#include <bcrypt.h>
#define ARCHIVE_SHA "1a86f2c8b51b4990ae9a0b0f8bd4f345f5c79389d293ac3fda128a58ec507b16"
#define FFMPEG_SHA "3ab4a9c404504ebff6662d6a48661db952f88ee7fb7d5949a711cad7a763b2cf"
#define ARCHIVE_BYTES 75452955
#define FFMPEG_BYTES 231078400

static int verified(const wchar_t *path, const char *expected) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                           FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    unsigned char buffer[65536], digest[32];
    char hex[65];
    DWORD n;
    int ok = 0;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0) < 0 ||
        BCryptCreateHash(alg, &hash, NULL, 0, NULL, 0, 0) < 0) goto end;
    for (;;) {
        if (!ReadFile(f, buffer, sizeof(buffer), &n, NULL)) goto end;
        if (!n) break;
        if (BCryptHashData(hash, buffer, n, 0) < 0) goto end;
    }
    if (BCryptFinishHash(hash, digest, sizeof(digest), 0) < 0) goto end;
    for (int i = 0; i < 32; i++) sprintf_s(hex + 2*i, 65 - 2*i, "%02x", digest[i]);
    ok = strcmp(hex, expected) == 0;
end:
    if (hash) BCryptDestroyHash(hash);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    CloseHandle(f);
    return ok;
}

static int setup_tool(const wchar_t *dir, const wchar_t *tool, const wchar_t *args,
                      const wchar_t *archive) {
    wchar_t path[MAX_PATH], cmd[1024];
    UINT len = GetSystemDirectoryW(path, MAX_PATH);
    if (!len || len >= MAX_PATH || wcscat_s(path, MAX_PATH, tool) ||
        _snwprintf_s(cmd, 1024, _TRUNCATE, L"\"%s\" %s", path, args) < 0) return 0;
    STARTUPINFOW si = {0};
    PROCESS_INFORMATION pi = {0};
    si.cb = sizeof(si);
    HANDLE job = CreateJobObjectW(NULL, NULL);
    if (!job) return 0;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = {0};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits)) ||
        !CreateProcessW(path, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW | CREATE_SUSPENDED,
                        NULL, dir, &si, &pi)) {
        CloseHandle(job);
        return 0;
    }
    if (!AssignProcessToJobObject(job, pi.hProcess) || ResumeThread(pi.hThread) == (DWORD)-1)
        TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread);
    DWORD code = 1;
    ULONGLONG start = GetTickCount64();
    while (WaitForSingleObject(pi.hProcess, 400) == WAIT_TIMEOUT) {
        if (GetTickCount64() - start > (archive ? 1800000 : 180000)) {
            TerminateProcess(pi.hProcess, 1);
            WaitForSingleObject(pi.hProcess, 5000);
            break;
        }
        if (archive) {
            char label[160];
            double mb = size_of(archive) / 1000000.0;
            sprintf_s(label, sizeof(label), "Descargando FFmpeg 9.1  ·  %.1f de 75.5 MB", mb);
            message(label);
        }
    }
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(job);
    return code == 0;
}

static int setup_result(int ready, const char *label) {
    lock();
    state = ready ? 0 : 6;
    strcpy_s(msg, sizeof(msg), label);
    unlock();
    return ready ? 1 : -1;
}

static DWORD WINAPI install_ffmpeg(LPVOID context) {
    wchar_t *dest = context;
    wchar_t dir[N], archive[N], binary[N];
    unsigned long long token;
    const char *error = "Usa una carpeta con permisos de escritura y espacio libre.";
    if (BCryptGenRandom(NULL, (PUCHAR)&token, sizeof(token), BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0 ||
        _snwprintf_s(dir, N, _TRUNCATE, L"%s.%016llx.tmp", dest, token) < 0 ||
        _snwprintf_s(archive, N, _TRUNCATE, L"%s\\ffmpeg.7z", dir) < 0 ||
        _snwprintf_s(binary, N, _TRUNCATE, L"%s\\ffmpeg.exe", dir) < 0 ||
        !CreateDirectoryW(dir, NULL)) goto finish;

    error = "No se pudo descargar FFmpeg. Revisa la conexión y el espacio libre.";
    if (!setup_tool(dir, L"\\curl.exe",
        L"-q -fsSL --proto =https --proto-redir =https --connect-timeout 20 --retry 2 "
        L"--max-filesize 75452955 -o ffmpeg.7z "
        L"https://github.com/GyanD/codexffmpeg/releases/download/9.1/ffmpeg-9.1-full_build.7z",
        archive)) goto cleanup;
    message("Verificando la descarga de FFmpeg…");
    error = "La descarga de FFmpeg no superó la verificación SHA-256.";
    if (size_of(archive) != ARCHIVE_BYTES || !verified(archive, ARCHIVE_SHA)) goto cleanup;
    message("Extrayendo FFmpeg en la carpeta del conversor…");
    error = "No se pudo extraer FFmpeg. Comprueba tar.exe y el espacio disponible.";
    if (!setup_tool(dir, L"\\tar.exe",
        L"-xf ffmpeg.7z --strip-components 2 ffmpeg-9.1-full_build/bin/ffmpeg.exe", NULL))
        goto cleanup;
    message("Verificando ffmpeg.exe…");
    error = "El archivo extraído no superó la verificación SHA-256.";
    if (size_of(binary) != FFMPEG_BYTES || !verified(binary, FFMPEG_SHA)) goto cleanup;
    error = "No se pudo guardar ffmpeg.exe junto al conversor.";
    if (MoveFileW(binary, dest) || size_of(dest) > 0) error = NULL;
cleanup:
    DeleteFileW(binary);
    DeleteFileW(archive);
    RemoveDirectoryW(dir);
finish:
    free(dest);
    setup_result(!error, error ? error : "FFmpeg listo. Selecciona tus videos.");
    return 0;
}

int curso_prepare(void) {
    wchar_t path[N];
    DWORD n = GetModuleFileNameW(NULL, path, N);
    if (!n || n >= N || !wcsrchr(path, 92))
        return setup_result(0, "No se pudo localizar la carpeta del conversor.");
    wcsrchr(path, 92)[1] = 0;
    if (wcscat_s(path, N, L"ffmpeg.exe")) return setup_result(0, "Ruta demasiado larga.");
    lock();
    if (state == 5 || state == 1) { unlock(); return 0; }
    if (size_of(path) > 0) {
        state = 0;
        strcpy_s(msg, sizeof(msg), "FFmpeg listo. Selecciona tus videos.");
        unlock();
        return 1;
    }
    if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES) {
        unlock();
        return setup_result(0, "Revisa el archivo vacío o la carpeta que se llama ffmpeg.exe.");
    }
    state = 5;
    strcpy_s(msg, sizeof(msg), "Conectando para descargar FFmpeg 9.1…");
    wchar_t *dest = copy(path);
    HANDLE worker_handle = dest ? CreateThread(NULL, 2097152, install_ffmpeg, dest, 0, NULL) : NULL;
    unlock();
    if (!worker_handle) {
        free(dest);
        return setup_result(0, "No se pudo iniciar la descarga.");
    }
    CloseHandle(worker_handle);
    return 0;
}
