/*
 * JSExec.c - Native JS-to-Win32 executor (Duktape edition)
 *
 * Duktape compiles clean with MSVC x64, no GCC extensions needed.
 *
 * Setup:
 *   1. Download duktape amalgamation from https://duktape.org/download
 *   2. Extract duktape.c and duktape.h into a duktape\ subfolder
 *
 * Build (MSVC x64 Native Tools Command Prompt):
 *   cl.exe JSExec.c win32_ffi.c duktape\duktape.c
 *       /I duktape /O2 /MT
 *       /link kernel32.lib user32.lib advapi32.lib
 *       /out:JSExec.exe
 *
 * Usage:
 *   JSExec.exe .\inject.js
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "duktape/duktape.h"
#include "win32_ffi.h"

static char* read_file(const char* path, size_t* out_len)
{
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;

    fseek(f, 0, SEEK_END);
    size_t len = (size_t)ftell(f);
    fseek(f, 0, SEEK_SET);

    char* buf = (char*)malloc(len + 1);
    if (!buf) { fclose(f); return NULL; }

    fread(buf, 1, len, f);
    buf[len] = '\0';
    fclose(f);

    if (out_len) *out_len = len;
    return buf;
}

static void fatal_handler(void* udata, const char* msg)
{
    fprintf(stderr, "[!] Duktape fatal: %s\n", msg ? msg : "(null)");
    ExitProcess(1);
}

int main(int argc, char** argv)
{
    if (argc < 2) {
        fprintf(stderr, "Usage: JSExec.exe <script.js>\n");
        return 1;
    }

    size_t src_len = 0;
    char* src = read_file(argv[1], &src_len);
    if (!src) {
        fprintf(stderr, "[!] Could not read file: %s\n", argv[1]);
        return 1;
    }

    duk_context* ctx = duk_create_heap(NULL, NULL, NULL, NULL, fatal_handler);
    if (!ctx) {
        fprintf(stderr, "[!] Failed to create Duktape heap\n");
        free(src);
        return 1;
    }

    /* Register Win32 FFI globals */
    js_win32_ffi_init(ctx);

    /* Compile and run */
    duk_push_string(ctx, argv[1]);
    int rc = duk_pcompile_string_filename(ctx, 0, src);
    free(src);

    if (rc != 0) {
        fprintf(stderr, "[!] Compile error: %s\n", duk_safe_to_string(ctx, -1));
        duk_destroy_heap(ctx);
        return 1;
    }

    rc = duk_pcall(ctx, 0);
    if (rc != DUK_EXEC_SUCCESS) {
        if (duk_is_error(ctx, -1)) {
            duk_get_prop_string(ctx, -1, "stack");
            fprintf(stderr, "[!] %s\n", duk_safe_to_string(ctx, -1));
            duk_pop(ctx);
        }
        else {
            fprintf(stderr, "[!] Error: %s\n", duk_safe_to_string(ctx, -1));
        }
        duk_destroy_heap(ctx);
        return 1;
    }

    duk_destroy_heap(ctx);
    return 0;
}