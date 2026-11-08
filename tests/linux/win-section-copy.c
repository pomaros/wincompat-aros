/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <windows.h>
#include <stdio.h>
static unsigned checks, failed;
#define CHECK(x) do { ++checks; if (!(x)) { ++failed; printf("FAIL line=%d error=%lu %s\n", __LINE__, GetLastError(), #x); } } while (0)
int main(void)
{
    HANDLE section = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 8192, NULL);
    if (!section) return 2;
    volatile unsigned char *shared = MapViewOfFile(section, FILE_MAP_READ|FILE_MAP_WRITE, 0, 0, 8192);
    volatile unsigned char *copy = MapViewOfFile(section, FILE_MAP_COPY, 0, 0, 8192);
    if (!shared || !copy) return 3;
    CHECK(shared[0] == 0 && copy[0] == 0);
    shared[0] = 0x41; CHECK(copy[0] == 0x41);
    copy[0] = 0x62; CHECK(shared[0] == 0x41 && copy[0] == 0x62);
    shared[1] = 0x42; CHECK(copy[1] == 0);
    shared[4096] = 0x43; CHECK(copy[4096] == 0x43);
    DWORD old;
    CHECK(VirtualProtect((void *)copy, 4096, PAGE_READONLY, &old));
    CHECK(VirtualProtect((void *)copy, 4096, PAGE_WRITECOPY, &old));
    copy[2] = 0x64; CHECK(shared[2] == 0);
    HANDLE reader, writer; DWORD count; unsigned char value = 0x65;
    if (!CreatePipe(&reader, &writer, NULL, 0)) return 4;
    CHECK(WriteFile(writer, &value, 1, &count, NULL) && count == 1);
    CHECK(ReadFile(reader, (void *)(copy + 4096), 1, &count, NULL) && count == 1);
    CHECK(copy[4096] == 0x65 && shared[4096] == 0x43);
    CHECK(CloseHandle(reader)); CHECK(CloseHandle(writer));
    CHECK(UnmapViewOfFile((const void *)copy));
    CHECK(UnmapViewOfFile((const void *)shared)); CHECK(CloseHandle(section));
    printf("SECTION_COPY checks=%u failed=%u %s\n", checks, failed, failed ? "FAIL" : "PASS");
    return !!failed;
}
