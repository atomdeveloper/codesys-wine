/* Focused regression for the local Wine 11.20 RemoveDataBlock patch.
 * Compile only here; run only in an isolated test prefix after review.
 * The legacy product-block and unsupported-signature checks describe this
 * Wine implementation, not a claim that they were observed on Windows.
 */
#define COBJMACROS
#include <windows.h>
#include <shlobj.h>
#include <shlguid.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static unsigned int failures, checks;

#define CHECK(condition, ...) do { \
    ++checks; \
    if (!(condition)) { ++failures; printf("FAIL line %u: ", __LINE__); \
        printf(__VA_ARGS__); putchar('\n'); } \
} while (0)
#define HR(actual, expected) do { HRESULT value = (actual); \
    CHECK(value == (expected), "%s returned %#lx, expected %#lx", \
          #actual, (unsigned long)value, (unsigned long)(expected)); \
} while (0)

struct link
{
    IShellLinkW *sl;
    IShellLinkDataList *dl;
    IPersistFile *pf;
};

static struct link new_link(void)
{
    struct link link = {0};
    HR(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER,
                        &IID_IShellLinkW, (void **)&link.sl), S_OK);
    if (!link.sl) exit(2);
    HR(IShellLinkW_QueryInterface(link.sl, &IID_IShellLinkDataList, (void **)&link.dl), S_OK);
    HR(IShellLinkW_QueryInterface(link.sl, &IID_IPersistFile, (void **)&link.pf), S_OK);
    if (!link.dl || !link.pf) exit(2);
    return link;
}

static void release_link(struct link *link)
{
    IPersistFile_Release(link->pf);
    IShellLinkDataList_Release(link->dl);
    IShellLinkW_Release(link->sl);
    memset(link, 0, sizeof(*link));
}

static DWORD get_dword(const BYTE *data)
{
    DWORD value;
    memcpy(&value, data, sizeof(value));
    return value;
}

/* Parse the actual saved .lnk, including its ExtraData terminal block. */
static void check_file(const WCHAR *path, BOOL product, BOOL component)
{
    HANDLE file;
    BYTE *data;
    DWORD size, read, flags, offset, block_size, sig, bit;
    unsigned int products = 0, components = 0;
    BOOL terminated = FALSE, valid = TRUE;
    WORD length;

    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    CHECK(file != INVALID_HANDLE_VALUE, "opening saved shortcut failed: %lu", GetLastError());
    if (file == INVALID_HANDLE_VALUE) return;
    size = GetFileSize(file, NULL);
    CHECK(size >= 0x50 && size < 1024 * 1024, "unexpected shortcut size %lu", size);
    if (size < 0x50 || size >= 1024 * 1024) { CloseHandle(file); return; }
    data = malloc(size);
    if (!data) exit(2);
    valid = ReadFile(file, data, size, &read, NULL) && read == size;
    CloseHandle(file);
    CHECK(valid, "reading saved shortcut failed");
    if (!valid) { free(data); return; }
    CHECK(get_dword(data) == 0x4c, "unexpected shortcut header size");
    CHECK(!memcmp(data + 4, &CLSID_ShellLink, sizeof(CLSID_ShellLink)), "wrong shortcut CLSID");
    flags = get_dword(data + 0x14);
    CHECK(!!(flags & SLDF_HAS_LOGO3ID) == product, "saved product flag %#lx", flags);
    CHECK(!!(flags & SLDF_HAS_DARWINID) == component, "saved component flag %#lx", flags);
    offset = 0x4c;
    if (flags & SLDF_HAS_ID_LIST)
    {
        if (offset + sizeof(length) > size) { valid = FALSE; goto done; }
        memcpy(&length, data + offset, sizeof(length));
        offset += sizeof(length) + length;
    }
    if (flags & SLDF_HAS_LINK_INFO)
    {
        if (offset > size - sizeof(DWORD)) { valid = FALSE; goto done; }
        block_size = get_dword(data + offset);
        if (block_size < sizeof(DWORD) || block_size > size - offset) { valid = FALSE; goto done; }
        offset += block_size;
    }
    for (bit = SLDF_HAS_NAME; bit <= SLDF_HAS_ICONLOCATION; bit <<= 1)
    {
        if (!(flags & bit)) continue;
        if (offset > size - sizeof(length)) { valid = FALSE; goto done; }
        memcpy(&length, data + offset, sizeof(length));
        offset += sizeof(length) + length * ((flags & SLDF_UNICODE) ? 2 : 1);
    }
    while (offset <= size - sizeof(DWORD))
    {
        block_size = get_dword(data + offset);
        if (!block_size) { terminated = TRUE; break; }
        if (block_size < 8 || block_size > size - offset) { valid = FALSE; break; }
        sig = get_dword(data + offset + 4);
        if (sig == EXP_SZ_ICON_SIG) ++products;
        if (sig == EXP_DARWIN_ID_SIG) ++components;
        offset += block_size;
    }
done:
    CHECK(valid && terminated, "malformed or unterminated shortcut extra-data stream");
    CHECK(products == (unsigned int)product, "saved block 7 count %u, expected %u", products, product);
    CHECK(components == (unsigned int)component, "saved block 6 count %u, expected %u", components, component);
    free(data);
}

static void check_icon(struct link *link, const WCHAR *expected, int expected_index)
{
    WCHAR path[MAX_PATH];
    int index = -1;
    HR(IShellLinkW_GetIconLocation(link->sl, path, MAX_PATH, &index), S_OK);
    CHECK(!wcscmp(path, expected), "ordinary icon path changed");
    CHECK(index == expected_index, "icon index %d, expected %d", index, expected_index);
}

static void check_flags(struct link *link, DWORD expected, DWORD mask)
{
    DWORD flags = 0xdeadbeef;
    HR(IShellLinkDataList_GetFlags(link->dl, &flags), S_OK);
    CHECK((flags & mask) == expected, "flags %#lx, expected %#lx under mask %#lx", flags, expected, mask);
}

static void test_installer_sequence(const WCHAR *file, const WCHAR *icon, const WCHAR *directory)
{
    struct link link = new_link();
    WCHAR buffer[MAX_PATH];
    void *block = (void *)1;

    puts("TEST ordinary icon -> absent block 7 removal -> real file save -> reload");
    HR(IPersistFile_IsDirty(link.pf), S_FALSE);
    HR(IShellLinkDataList_RemoveDataBlock(link.dl, EXP_SZ_ICON_SIG), S_FALSE);
    HR(IShellLinkDataList_RemoveDataBlock(link.dl, EXP_DARWIN_ID_SIG), S_FALSE);
    HR(IShellLinkDataList_RemoveDataBlock(link.dl, 0xdeadbeef), E_NOTIMPL);
    HR(IPersistFile_IsDirty(link.pf), S_FALSE);

    HR(IShellLinkW_SetPath(link.sl, icon), S_OK);
    HR(IShellLinkW_SetArguments(link.sl, L"--codesys-shelllink-probe"), S_OK);
    HR(IShellLinkW_SetWorkingDirectory(link.sl, directory), S_OK);
    HR(IShellLinkW_SetDescription(link.sl, L"Isolated Wine shortcut regression"), S_OK);
    /* This is the exact API ordering that failed inside PackageManagement. */
    HR(IShellLinkW_SetIconLocation(link.sl, icon, 7), S_OK);
    HR(IShellLinkDataList_RemoveDataBlock(link.dl, EXP_SZ_ICON_SIG), S_FALSE);
    check_icon(&link, icon, 7);
    HR(IPersistFile_IsDirty(link.pf), S_OK);
    HR(IPersistFile_Save(link.pf, file, TRUE), S_OK);
    HR(IPersistFile_IsDirty(link.pf), S_FALSE);
    check_file(file, FALSE, FALSE);
    release_link(&link);

    link = new_link();
    HR(IPersistFile_Load(link.pf, file, STGM_READ), S_OK);
    check_icon(&link, icon, 7);
    HR(IShellLinkW_GetPath(link.sl, buffer, MAX_PATH, NULL, SLGP_RAWPATH), S_OK);
    CHECK(!wcsicmp(buffer, icon), "ordinary target path changed");
    HR(IShellLinkW_GetArguments(link.sl, buffer, MAX_PATH), S_OK);
    CHECK(!wcscmp(buffer, L"--codesys-shelllink-probe"), "arguments changed");
    HR(IShellLinkW_GetWorkingDirectory(link.sl, buffer, MAX_PATH), S_OK);
    CHECK(!wcsicmp(buffer, directory), "working directory changed");
    HR(IShellLinkW_GetDescription(link.sl, buffer, MAX_PATH), S_OK);
    CHECK(!wcscmp(buffer, L"Isolated Wine shortcut regression"), "description changed");
    HR(IShellLinkDataList_CopyDataBlock(link.dl, EXP_SZ_ICON_SIG, &block), E_FAIL);
    CHECK(block == NULL, "absent block copy returned nonnull storage");
    HR(IShellLinkDataList_RemoveDataBlock(link.dl, EXP_SZ_ICON_SIG), S_FALSE);
    HR(IPersistFile_IsDirty(link.pf), S_FALSE);
    release_link(&link);
}

static void test_present_blocks(const WCHAR *file, const WCHAR *icon)
{
    static const WCHAR advertised[] =
        L"::{9db1186e-40df-11d1-aa8c-00c04fb67863}:26,!!gxsf(Ng]qF`H{LsACCESSFiles>plT]jI{jf(=1&L[-81-]"
        L"::{9db1186f-40df-11d1-aa8c-00c04fb67863}:CodesysRemoveBlockProbe::";
    const DWORD mask = SLDF_HAS_LOGO3ID | SLDF_HAS_DARWINID | SLDF_HAS_ICONLOCATION;
    struct link link = new_link();
    void *block = NULL;

    puts("TEST existing Wine legacy blocks 7 and 6: removal, dirty state and serialization");
    HR(IShellLinkW_SetPath(link.sl, advertised), S_OK);
    HR(IShellLinkW_SetIconLocation(link.sl, icon, 3), S_OK);
    check_flags(&link, mask, mask);
    HR(IShellLinkDataList_CopyDataBlock(link.dl, EXP_DARWIN_ID_SIG, &block), S_OK);
    CHECK(block != NULL, "existing component block missing");
    LocalFree(block);
    HR(IPersistFile_Save(link.pf, file, TRUE), S_OK);
    HR(IPersistFile_IsDirty(link.pf), S_FALSE);
    check_file(file, TRUE, TRUE);
    release_link(&link);

    link = new_link();
    HR(IPersistFile_Load(link.pf, file, STGM_READ), S_OK);
    HR(IPersistFile_IsDirty(link.pf), S_FALSE);
    HR(IShellLinkDataList_RemoveDataBlock(link.dl, EXP_SZ_ICON_SIG), S_OK);
    HR(IPersistFile_IsDirty(link.pf), S_OK);
    check_flags(&link, SLDF_HAS_DARWINID | SLDF_HAS_ICONLOCATION, mask);
    check_icon(&link, icon, 3);
    HR(IShellLinkDataList_RemoveDataBlock(link.dl, EXP_SZ_ICON_SIG), S_FALSE);
    HR(IPersistFile_IsDirty(link.pf), S_OK);
    HR(IPersistFile_Save(link.pf, file, TRUE), S_OK);
    check_file(file, FALSE, TRUE);
    release_link(&link);

    link = new_link();
    HR(IPersistFile_Load(link.pf, file, STGM_READ), S_OK);
    HR(IShellLinkDataList_RemoveDataBlock(link.dl, EXP_SZ_ICON_SIG), S_FALSE);
    HR(IShellLinkDataList_RemoveDataBlock(link.dl, 0xdeadbeef), E_NOTIMPL);
    HR(IPersistFile_IsDirty(link.pf), S_FALSE);
    HR(IShellLinkDataList_RemoveDataBlock(link.dl, EXP_DARWIN_ID_SIG), S_OK);
    HR(IPersistFile_IsDirty(link.pf), S_OK);
    check_flags(&link, SLDF_HAS_ICONLOCATION, mask);
    block = (void *)1;
    HR(IShellLinkDataList_CopyDataBlock(link.dl, EXP_DARWIN_ID_SIG, &block), E_FAIL);
    CHECK(block == NULL, "removed component block remains accessible");
    HR(IShellLinkDataList_RemoveDataBlock(link.dl, EXP_DARWIN_ID_SIG), S_FALSE);
    HR(IPersistFile_IsDirty(link.pf), S_OK);
    HR(IPersistFile_Save(link.pf, file, TRUE), S_OK);
    check_file(file, FALSE, FALSE);
    release_link(&link);

    link = new_link();
    HR(IPersistFile_Load(link.pf, file, STGM_READ), S_OK);
    HR(IShellLinkDataList_RemoveDataBlock(link.dl, EXP_DARWIN_ID_SIG), S_FALSE);
    HR(IShellLinkDataList_RemoveDataBlock(link.dl, EXP_SZ_ICON_SIG), S_FALSE);
    HR(IPersistFile_IsDirty(link.pf), S_FALSE);
    check_icon(&link, icon, 3);
    release_link(&link);
}

int main(int argc, char **argv)
{
    WCHAR temp[MAX_PATH], file[MAX_PATH], icon[MAX_PATH], directory[MAX_PATH];
    WCHAR module[MAX_PATH];
    char module_utf8[MAX_PATH * 3];
    DWORD length;
    DWORD hold_ms = 0;
    HMODULE shell_module;
    HRESULT result;

    if (argc == 3 && !strcmp(argv[1], "--hold-ms"))
    {
        unsigned long value = strtoul(argv[2], NULL, 10);
        if (value > 10000) return 2;
        hold_ms = value;
    }
    else if (argc != 1) return 2;
    result = CoInitialize(NULL);
    if (FAILED(result)) { printf("CoInitialize failed: %#lx\n", (unsigned long)result); return 2; }
    shell_module = LoadLibraryW(L"shell32.dll");
    CHECK(shell_module != NULL, "loading shell32 failed: %lu", GetLastError());
    if (!shell_module) return 2;
    length = GetModuleFileNameW(shell_module, module, MAX_PATH);
    if (length && length < MAX_PATH && WideCharToMultiByte(CP_UTF8, 0, module, -1,
            module_utf8, sizeof(module_utf8), NULL, NULL))
        printf("SHELL32_MODULE %s\n", module_utf8);
    length = GetTempPathW(MAX_PATH, temp);
    if (!length || length >= MAX_PATH - 16) return 2;
    if (!GetTempFileNameW(temp, L"slr", 0, file)) return 2;
    DeleteFileW(file);
    wcscat(file, L".lnk");
    length = GetSystemDirectoryW(directory, MAX_PATH);
    if (!length || length >= MAX_PATH - 16) return 2;
    wcscpy(icon, directory);
    wcscat(icon, L"\\kernel32.dll");

    test_installer_sequence(file, icon, directory);
    test_present_blocks(file, icon);
    CHECK(DeleteFileW(file), "deleting test shortcut failed: %lu", GetLastError());
    CoUninitialize();
    printf("RESULT checks=%u failures=%u\n", checks, failures);
    fflush(stdout);
    if (hold_ms) Sleep(hold_ms);
    FreeLibrary(shell_module);
    return failures ? 1 : 0;
}
