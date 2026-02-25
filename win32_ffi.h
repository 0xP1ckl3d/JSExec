/*
 * win32_ffi.h - Win32 FFI interface for Duktape
 */

#pragma once
#include "duktape/duktape.h"

 /*
  * Registers the following globals into the JS context:
  *
  * --- Generic FFI ---
  *   ffi.open(dllName)              -> handle (number)
  *   ffi.proc(handle, funcName)     -> funcPtr (number)
  *   ffi.call(funcPtr, ...args)     -> return value (number)
  *     args: numbers or Uint8Array (passed as pointer to buffer data)
  *
  * --- Process ---
  *   Win32.findProcess(name)        -> { pid, hProcess }
  *   Win32.spawnSuspended(path)     -> { pid, hProcess, hThread }
  *
  * --- Memory ---
  *   Win32.virtualAllocEx(hProcess, size, [type], [prot]) -> addr (number)
  *   Win32.writeMemory(hProcess, addr, Uint8Array)        -> bool
  *   Win32.virtualProtect(hProcess, addr, size, prot)     -> bool
  *
  * --- Thread ---
  *   Win32.createRemoteThread(hProcess, addr)    -> hThread (number)
  *   Win32.waitForSingleObject(handle, ms)       -> DWORD
  *   Win32.closeHandle(handle)                   -> bool
  *   Win32.resumeThread(hThread)                 -> DWORD
  *
  * --- Util ---
  *   Win32.sleep(ms)
  *   Win32.getLastError()                        -> DWORD
  *   print(str)                                  -> void
  *
  * --- Constants ---
  *   Win32.MEM_COMMIT | MEM_RESERVE | MEM_RELEASE
  *   Win32.PAGE_READWRITE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE
  *   Win32.PROCESS_ALL_ACCESS | INFINITE
  */

void js_win32_ffi_init(duk_context* ctx);