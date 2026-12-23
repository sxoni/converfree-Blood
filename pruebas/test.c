#include "../motor/bridge.c"

// Run from the project root with the test executable next to ffmpeg.exe.
// Arguments: device (0..3), profile (0..2), input path, optional cancel delay in ms.
int wmain(int argc, wchar_t **argv) {
    wchar_t path[N];
    if (argc < 4 || argc > 5) return 64;
    DWORD n = GetFullPathNameW(argv[3], N, path, NULL);
    if (!n || n >= N || GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) return 65;
    files[0] = copy(path);
    if (!files[0]) return 66;
    count = 1;
    if (!curso_device(_wtoi(argv[1])) || !curso_start(_wtoi(argv[2]))) return 67;
    if (argc == 5) {
        Sleep(_wtoi(argv[4]));
        curso_cancel();
    }
    while (curso_status() == 1) Sleep(50);
    puts(msg);
    free(files[0]);
    return curso_status() == (argc == 5 ? 4 : 2) ? 0 : 1;
}
