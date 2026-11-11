/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Compare public Windows file-security operations on the same PE binary. */
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <aclapi.h>
#include <stdio.h>
#include <wchar.h>

static unsigned failures;
static void check(const char *operation, int okay)
{
    printf("CHECK %s %s error=%lu\n", operation, okay ? "PASS" : "FAIL",
           okay ? 0 : GetLastError());
    if (!okay) ++failures;
}

static DWORD world_rights(const WCHAR *path, const char *label)
{
    PSECURITY_DESCRIPTOR sd = NULL;
    PACL acl = NULL;
    BYTE sid[SECURITY_MAX_SID_SIZE]; DWORD size = sizeof(sid), rights = 0;
    DWORD result = GetNamedSecurityInfoW((WCHAR *)path, SE_FILE_OBJECT,
        DACL_SECURITY_INFORMATION, NULL, NULL, &acl, NULL, &sd);
    if (result == ERROR_SUCCESS && CreateWellKnownSid(WinWorldSid, NULL, sid, &size)) {
        /* Inspect this fixture's explicit Everyone grant. Wine's
         * GetEffectiveRightsFromAcl is unimplemented even on the Mac. */
        DWORD denied = 0;
        for (unsigned i = 0; acl && i < acl->AceCount; ++i) {
            ACCESS_ALLOWED_ACE *ace;
            if (!GetAce(acl, i, (void **)&ace)) { result = GetLastError(); break; }
            if (ace->Header.AceFlags & INHERIT_ONLY_ACE) continue;
            if ((ace->Header.AceType == ACCESS_ALLOWED_ACE_TYPE ||
                 ace->Header.AceType == ACCESS_DENIED_ACE_TYPE) && EqualSid(&ace->SidStart, sid)) {
                if (ace->Header.AceType == ACCESS_ALLOWED_ACE_TYPE) rights |= ace->Mask;
                else denied |= ace->Mask;
            }
        }
        rights &= ~denied;
    }
    printf("RIGHTS %s result=%lu everyone=%08lx aces=%u\n", label, result, rights,
           acl ? acl->AceCount : 0);
    LocalFree(sd);
    return result == ERROR_SUCCESS ? rights : 0;
}

int main(void)
{
    WCHAR directory[MAX_PATH], file[MAX_PATH], renamed[MAX_PATH];
    BYTE sid[SECURITY_MAX_SID_SIZE]; DWORD size = sizeof(sid), wrote = 0;
    unsigned char pattern[] = {0x12, 0x34, 0x56, 0x78}, readback[4] = {0};
    PACL acl = NULL; EXPLICIT_ACCESS_W access = {0};
    CreateDirectoryW(L"C:\\cef-probe", NULL);
    swprintf(directory, MAX_PATH, L"C:\\cef-probe\\acl-%lu-%llu", GetCurrentProcessId(),
             (unsigned long long)GetTickCount64());
    swprintf(file, MAX_PATH, L"%ls\\original.bin", directory);
    swprintf(renamed, MAX_PATH, L"%ls\\renamed.bin", directory);
    check("create_directory", CreateDirectoryW(directory, NULL));
    if (failures) return 1;
    check("world_sid", CreateWellKnownSid(WinWorldSid, NULL, sid, &size));
    access.grfAccessPermissions = FILE_ALL_ACCESS;
    access.grfAccessMode = SET_ACCESS;
    access.grfInheritance = SUB_CONTAINERS_AND_OBJECTS_INHERIT;
    BuildTrusteeWithSidW(&access.Trustee, sid);
    DWORD result = SetEntriesInAclW(1, &access, NULL, &acl);
    check("build_acl", result == ERROR_SUCCESS);
    if (acl) {
        result = SetNamedSecurityInfoW(directory, SE_FILE_OBJECT,
            DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION,
            NULL, NULL, acl, NULL);
        check("set_directory_acl", result == ERROR_SUCCESS);
        DWORD rights = world_rights(directory, "directory-after-set");
        DWORD needed = FILE_GENERIC_READ | FILE_GENERIC_WRITE | FILE_GENERIC_EXECUTE | DELETE;
        check("read_directory_acl", (rights & needed) == needed);
    }
    HANDLE handle = CreateFileW(file, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ,
        NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    check("create_file", handle != INVALID_HANDLE_VALUE);
    if (handle != INVALID_HANDLE_VALUE) {
        check("write", WriteFile(handle, pattern, sizeof(pattern), &wrote, NULL) && wrote == sizeof(pattern));
        check("flush", FlushFileBuffers(handle));
        check("close", CloseHandle(handle));
        /* Record inheritance: the Mac reference also applies its Unix umask. */
        world_rights(file, "file-inherited");
        check("set_readonly", SetFileAttributesW(file, FILE_ATTRIBUTE_READONLY));
        check("read_readonly", !!(GetFileAttributesW(file) & FILE_ATTRIBUTE_READONLY));
        check("clear_readonly", SetFileAttributesW(file, FILE_ATTRIBUTE_NORMAL));
        check("read_writable", !(GetFileAttributesW(file) & FILE_ATTRIBUTE_READONLY));
        result = SetNamedSecurityInfoW(file, SE_FILE_OBJECT,
            DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION,
            NULL, NULL, acl, NULL);
        check("set_file_acl", result == ERROR_SUCCESS);
        DWORD rights = world_rights(file, "file-after-set");
        check("explicit_write", (rights & FILE_GENERIC_WRITE) == FILE_GENERIC_WRITE);
        check("rename", MoveFileExW(file, renamed, MOVEFILE_WRITE_THROUGH));
        handle = CreateFileW(renamed, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ,
            NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        check("reopen", handle != INVALID_HANDLE_VALUE);
        if (handle != INVALID_HANDLE_VALUE) {
            check("read_bytes", ReadFile(handle, readback, sizeof(readback), &wrote, NULL)
                && wrote == sizeof(pattern) && !memcmp(pattern, readback, sizeof(pattern)));
            CloseHandle(handle);
        }
        rights = world_rights(renamed, "file-renamed");
        check("renamed_write", (rights & FILE_GENERIC_WRITE) == FILE_GENERIC_WRITE);
        check("delete", DeleteFileW(renamed));
    }
    LocalFree(acl);
    check("remove_directory", RemoveDirectoryW(directory));
    /* Observations only: never change an application's ACL or files. */
    world_rights(L"C:\\ProgramData\\Battle.net\\Agent", "agent-root");
    world_rights(L"C:\\ProgramData\\Battle.net\\Agent\\data", "agent-data");
    printf("RESULT %s failures=%u\n", failures ? "FAIL" : "PASS", failures);
    return failures ? 1 : 0;
}
