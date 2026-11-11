/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Inspect capacity and a large empty-file offset without allocating game data. */
#include <windows.h>
#include <stdio.h>
int main(void)
{
    ULARGE_INTEGER available = {0}, total = {0}, free_bytes = {0};
    BOOL space = GetDiskFreeSpaceExW(L"C:\\", &available, &total, &free_bytes);
    DWORD space_error = space ? 0 : GetLastError();
    WCHAR filesystem[64] = {0};
    BOOL volume = GetVolumeInformationW(L"C:\\", NULL, 0, NULL, NULL, NULL,
                                        filesystem, 64);
    printf("STORAGE_SPACE ok=%d error=%lu available=%llu total=%llu free=%llu fs_ok=%d fs=%ls\n",
           space, space_error, (unsigned long long)available.QuadPart,
           (unsigned long long)total.QuadPart, (unsigned long long)free_bytes.QuadPart,
           volume, filesystem);fflush(stdout);
    WCHAR path[128];
    swprintf(path, 128, L"C:\\cef-probe\\storage-offset-%lu.tmp", GetCurrentProcessId());
    HANDLE file = CreateFileW(path, GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
        CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        printf("STORAGE_OFFSET create_error=%lu\n", GetLastError());return 2;
    }
    LARGE_INTEGER offset, actual = {0}, size = {0};
    offset.QuadPart = 3LL * 1024 * 1024 * 1024;
    BOOL seek = SetFilePointerEx(file, offset, &actual, FILE_BEGIN);
    DWORD seek_error = seek ? 0 : GetLastError();
    BYTE byte = 0; DWORD count = 99;
    BOOL read = seek && ReadFile(file, &byte, 1, &count, NULL);
    DWORD read_error = !seek ? 0 : read ? 0 : GetLastError();
    BOOL sized = GetFileSizeEx(file, &size);
    BOOL closed = CloseHandle(file);
    DWORD attributes = GetFileAttributesW(path), removed_error = GetLastError();
    BOOL removed = attributes == INVALID_FILE_ATTRIBUTES && removed_error == ERROR_FILE_NOT_FOUND;
    printf("STORAGE_OFFSET seek=%d seek_error=%lu position=%lld read=%d read_error=%lu bytes=%lu size_ok=%d size=%lld closed=%d removed=%d\n",
           seek, seek_error, actual.QuadPart, read, read_error, count,
           sized, size.QuadPart, closed, removed);fflush(stdout);
    /* No writes or SetEndOfFile: size must remain zero even on failure. */
    return space && seek && actual.QuadPart == offset.QuadPart && read && !count &&
           sized && !size.QuadPart && closed && removed ? 0 : 3;
}
