# JSExec

A lightweight native Windows executable that embeds the [Duktape](https://duktape.org) JavaScript engine and exposes Win32 APIs directly to JavaScript scripts — with zero .NET, zero PowerShell, and no managed runtime.

```
JSExec.exe .\myscript.js
```

---

## Table of Contents

- [Overview](#overview)
- [Building](#building)
- [Project Structure](#project-structure)
- [JavaScript Environment](#javascript-environment)
- [API Reference](#api-reference)
  - [print()](#print)
  - [Win32 Object](#win32-object)
  - [ffi Object](#ffi-object)
- [Constants Reference](#constants-reference)
- [Working with Handles](#working-with-handles)
- [Working with Buffers](#working-with-buffers)
- [Examples](#examples)
  - [Hello World](#hello-world)
  - [List Running Processes](#list-running-processes)
  - [File I/O via Win32](#file-io-via-win32)
  - [Spawning a Process](#spawning-a-process)
  - [Calling Any Win32 Function via ffi](#calling-any-win32-function-via-ffi)
  - [Allocating and Using Memory](#allocating-and-using-memory)
  - [Working with Threads](#working-with-threads)
- [Error Handling](#error-handling)
- [Limitations](#limitations)
- [Adding New Win32 Wrappers](#adding-new-win32-wrappers)

---

## Overview

JSExec lets you write JavaScript that calls Win32 APIs directly. It is aimed at developers and security researchers who want a scriptable, low-overhead way to interact with the Windows API without writing a full C/C++ program or dealing with a managed runtime.

The engine is [Duktape](https://duktape.org) — a small, embeddable ES5-compatible JavaScript interpreter. Scripts run synchronously in a single thread. There is no event loop, no `require()`, and no Node.js standard library. What you have is the Win32 API, fully accessible from JS.

---

## Building

### Prerequisites

- Visual Studio 2019 or 2022 (Desktop C++ workload)
- Duktape source (included in \duktape folder)


### Build in Visual Studio

Open `JSExec.sln`, select **Release | x64**, press **Build**.

> ⚠️ **x64 only.** Do not switch to x86 — the generic FFI trampoline in `win32_ffi.c` is designed for the x64 calling convention.

### Build from Command Line

Open an **x64 Native Tools Command Prompt** (from VS start menu) and run:

```cmd
cl.exe JSExec.c win32_ffi.c duktape\src\duktape.c ^
    /I duktape\src /O2 /MT /D _CRT_SECURE_NO_WARNINGS ^
    /link kernel32.lib user32.lib advapi32.lib ^
    /out:JSExec.exe
```

---

## Project Structure

```
JSExec\
├── JSExec.sln          — Visual Studio solution
├── JSExec.vcxproj      — Visual Studio project
├── JSExec.c            — Entry point: reads .js file, runs Duktape
├── win32_ffi.h         — API declarations exposed to JS
├── win32_ffi.c         — Win32 FFI implementation (add new wrappers here)
├── JSpayloads\
├──── inject.js           — Example: remote process injection
├──── apc.js              — Example: APC-based thread execution
├──── runner.js           — Example: multi-technique injection with evasion
└── duktape\            — duktape dependency files
```

---

## JavaScript Environment

JSExec runs **ES5 JavaScript** (Duktape's native dialect). ES6 features like `let`, `const`, arrow functions, template literals, and `class` are **not available**.

What IS available:

- `var`, `function`, `for`, `while`, `try/catch/throw`
- `Math`, `JSON`, `Date`, `parseInt`, `parseFloat`, `String`, `Array`
- `Uint8Array` and `ArrayBuffer` for binary data
- `print()` for console output
- The `Win32` object (process, memory, thread helpers)
- The `ffi` object (call any DLL export generically)

What is NOT available:

- `console.log` — use `print()` instead
- `require()` / modules
- `fetch` / `XMLHttpRequest` / networking (use `ffi` to call WinHTTP directly)
- `setTimeout` / `setInterval` / event loop
- `Promise` / `async` / `await`

---

## API Reference

### print()

Prints a string to stdout followed by a newline.

```javascript
print("Hello, World!");
print("Value: " + someNumber);
print(JSON.stringify(someObject));
```

---

### Win32 Object

High-level wrappers for common Win32 operations. All handle values are plain JavaScript numbers (doubles storing the 64-bit pointer value).

---

#### Win32.findProcess(name)

Finds the first running process matching `name` (case-insensitive, `.exe` extension optional).

**Returns:** `{ pid: Number, hProcess: Number }`  
`hProcess` is opened with `PROCESS_ALL_ACCESS`.

```javascript
var proc = Win32.findProcess("explorer");
print("PID: " + proc.pid);
print("Handle: " + proc.hProcess);
```

Throws if the process is not found or cannot be opened.

---

#### Win32.spawnSuspended(path)

Creates a new process in suspended state with no visible window.

**Parameters:**
- `path` — Full path to the executable

**Returns:** `{ pid: Number, hProcess: Number, hThread: Number }`

```javascript
var proc = Win32.spawnSuspended("C:\\Windows\\System32\\notepad.exe");
print("Spawned PID: " + proc.pid);

// Do work with proc.hProcess here...

// Resume the main thread when ready
Win32.resumeThread(proc.hThread);
Win32.closeHandle(proc.hThread);
Win32.closeHandle(proc.hProcess);
```

---

#### Win32.virtualAllocEx(hProcess, size [, type] [, prot])

Allocates memory in the address space of a process.

**Parameters:**
- `hProcess` — Process handle (use `Win32.findProcess` or `GetCurrentProcess` via ffi)
- `size` — Number of bytes to allocate
- `type` *(optional)* — Allocation type flags. Default: `Win32.MEM_COMMIT | Win32.MEM_RESERVE`
- `prot` *(optional)* — Memory protection flags. Default: `Win32.PAGE_READWRITE`

**Returns:** Allocated address as a Number.

```javascript
var k32      = ffi.open("kernel32.dll");
var fnGetCP  = ffi.proc(k32, "GetCurrentProcess");
var hSelf    = ffi.call(fnGetCP);

var addr = Win32.virtualAllocEx(hSelf, 4096);
print("Allocated at: 0x" + addr.toString(16));
```

---

#### Win32.writeMemory(hProcess, addr, buffer)

Writes bytes into a process's memory using `WriteProcessMemory`.

**Parameters:**
- `hProcess` — Process handle
- `addr` — Destination address (Number)
- `buffer` — A `Uint8Array` **or** a plain JS Array of byte values

**Returns:** `true` on success, `false` on failure.

```javascript
// Using Uint8Array
var buf = new Uint8Array([0x90, 0x90, 0x90]); // three NOPs
Win32.writeMemory(hSelf, addr, buf);

// Using plain array (also works)
Win32.writeMemory(hSelf, addr, [0x90, 0x90, 0x90]);
```

---

#### Win32.virtualProtect(hProcess, addr, size, prot)

Changes memory protection on a region using `VirtualProtectEx`.

**Parameters:**
- `hProcess` — Process handle
- `addr` — Start address (Number)
- `size` — Region size in bytes
- `prot` — New protection flags (see [Constants](#constants-reference))

**Returns:** `true` on success.

```javascript
// Flip a region from RW to RX after writing code into it
Win32.virtualProtect(hSelf, addr, buf.length, Win32.PAGE_EXECUTE_READ);
```

---

#### Win32.createRemoteThread(hProcess, addr)

Creates a thread in a remote process at `addr`.

**Parameters:**
- `hProcess` — Target process handle
- `addr` — Start address for the thread (Number)

**Returns:** Thread handle as Number. Throws on failure.

```javascript
var hThread = Win32.createRemoteThread(proc.hProcess, addr);
Win32.waitForSingleObject(hThread, Win32.INFINITE);
Win32.closeHandle(hThread);
```

---

#### Win32.waitForSingleObject(handle, ms)

Waits for an object (thread, process, event, mutex) to be signalled.

**Parameters:**
- `handle` — Object handle
- `ms` — Timeout in milliseconds. Pass `-1` or `Win32.INFINITE` to wait forever.

**Returns:** `0` (WAIT_OBJECT_0) on success, `258` (WAIT_TIMEOUT) on timeout.

```javascript
var result = Win32.waitForSingleObject(hThread, 5000);
if (result === 258) {
    print("Timed out after 5 seconds");
} else {
    print("Thread finished");
}

// Wait forever
Win32.waitForSingleObject(hThread, Win32.INFINITE);
```

---

#### Win32.closeHandle(handle)

Closes an open Win32 handle.

**Returns:** `true` on success.

```javascript
Win32.closeHandle(hThread);
Win32.closeHandle(proc.hProcess);
```

---

#### Win32.resumeThread(hThread)

Decrements the suspend count of a thread, resuming it when count reaches zero.

**Returns:** Previous suspend count as Number.

```javascript
var suspendCount = Win32.resumeThread(proc.hThread);
print("Was suspended " + suspendCount + " time(s)");
```

---

#### Win32.sleep(ms)

Sleeps for `ms` milliseconds.

```javascript
Win32.sleep(1000); // 1 second
```

---

#### Win32.getLastError()

Returns the calling thread's last Win32 error code (`GetLastError`). Useful for diagnosing failed API calls.

```javascript
var ok = Win32.writeMemory(hProcess, addr, buf);
if (!ok) {
    print("WriteProcessMemory failed: " + Win32.getLastError());
}
```

---

### ffi Object

The generic FFI lets you call **any exported function from any DLL** without needing a pre-built C wrapper. It is designed around the x64 Windows calling convention and works with any Win32 function whose arguments are integers, pointers, or byte buffers.

> **Limitation:** `ffi.call` does not support floating-point arguments. This covers the vast majority of Win32 APIs. For the rare float-arg APIs, write a thin C wrapper in `win32_ffi.c`.

---

#### ffi.open(dllName)

Loads a DLL using `LoadLibrary` and returns a module handle.

**Returns:** Module handle as Number. Throws on failure.

```javascript
var k32   = ffi.open("kernel32.dll");
var ntdll = ffi.open("ntdll.dll");
var user32 = ffi.open("user32.dll");
```

Already-loaded DLLs are not double-loaded — `LoadLibrary` increments the reference count and returns the same handle.

---

#### ffi.proc(handle, funcName)

Gets the address of an exported function using `GetProcAddress`.

**Returns:** Function pointer as Number. Throws if the export is not found.

```javascript
var k32       = ffi.open("kernel32.dll");
var fnSleep   = ffi.proc(k32, "Sleep");
var fnOpenProc = ffi.proc(k32, "OpenProcess");
```

---

#### ffi.call(funcPtr, ...args)

Calls a function pointer with up to 8 arguments.

**Parameters:**
- `funcPtr` — Function address from `ffi.proc()` or computed
- `...args` — Up to 8 arguments. Each can be:
  - A **Number** (passed as a 64-bit integer/pointer)
  - A **Uint8Array** (passed as a pointer to the buffer's backing memory)
  - A **String** (passed as a pointer to a UTF-8 copy — useful for ANSI string args)
  - `null` or `undefined` (passed as NULL / 0)

**Returns:** Return value as Number (sign-extended 64-bit integer).

```javascript
var k32     = ffi.open("kernel32.dll");
var fnSleep = ffi.proc(k32, "Sleep");
ffi.call(fnSleep, 2000); // Sleep(2000)

var fnGetCP  = ffi.proc(k32, "GetCurrentProcess");
var hSelf    = ffi.call(fnGetCP); // GetCurrentProcess() — no args

var fnGetPID = ffi.proc(k32, "GetCurrentProcessId");
var pid      = ffi.call(fnGetPID);
print("My PID: " + pid);
```

---

## Constants Reference

These are available directly on the `Win32` object:

| Constant | Value | Description |
|---|---|---|
| `Win32.MEM_COMMIT` | `0x1000` | Commit pages |
| `Win32.MEM_RESERVE` | `0x2000` | Reserve address space |
| `Win32.MEM_RELEASE` | `0x8000` | Release pages (for VirtualFree) |
| `Win32.PAGE_READWRITE` | `0x04` | Read/write, not executable |
| `Win32.PAGE_EXECUTE_READ` | `0x20` | Executable + readable, not writable |
| `Win32.PAGE_EXECUTE_READWRITE` | `0x40` | Executable + read/write |
| `Win32.PROCESS_ALL_ACCESS` | `0x1FFFFF` | Full process access rights |
| `Win32.INFINITE` | `0xFFFFFFFF` | Wait forever (WaitForSingleObject) |

---

## Working with Handles

All Win32 handles (processes, threads, files, etc.) are returned as plain JavaScript Numbers. Duktape uses IEEE 754 doubles which can represent 53-bit integers exactly — sufficient for all 32-bit Windows handles and most 64-bit pointer values within typical address ranges.

```javascript
var proc    = Win32.findProcess("explorer");
var hProc   = proc.hProcess; // Just a number
print(hProc.toString(16));   // Print in hex

// Pass handles directly to ffi.call
var k32     = ffi.open("kernel32.dll");
var fnTerminate = ffi.proc(k32, "TerminateProcess");
ffi.call(fnTerminate, hProc, 0);
```

Always close handles when done:

```javascript
Win32.closeHandle(hProc);
```

---

## Working with Buffers

Use `Uint8Array` for all binary data. The `Win32.writeMemory` function accepts both `Uint8Array` and plain JS arrays.

```javascript
// Create from array literal
var buf = new Uint8Array([0x48, 0x65, 0x6C, 0x6C, 0x6F]);

// Create from plain array
var raw = [0x48, 0x65, 0x6C, 0x6C, 0x6F];
var buf = new Uint8Array(raw.length);
for (var i = 0; i < raw.length; i++) buf[i] = raw[i];

// Create and fill
var buf = new Uint8Array(1024);
buf[0] = 0x90;
buf[1] = 0x90;

// Pass to Win32 APIs
Win32.writeMemory(hProcess, addr, buf);

// Pass to ffi.call — buffer is passed as a pointer to its data
var fnWriteFile = ffi.proc(k32, "WriteFile");
ffi.call(fnWriteFile, hFile, buf, buf.length, null, null);
```

For receiving output from APIs (out-parameters), allocate a buffer and pass it:

```javascript
// Read DWORD output — 4-byte buffer
var exitCodeBuf = new Uint8Array(4);
var fnGetExitCode = ffi.proc(k32, "GetExitCodeThread");
ffi.call(fnGetExitCode, hThread, exitCodeBuf);

// Parse little-endian DWORD
var exitCode = exitCodeBuf[0] |
               (exitCodeBuf[1] << 8) |
               (exitCodeBuf[2] << 16) |
               (exitCodeBuf[3] << 24);
print("Exit code: 0x" + (exitCode >>> 0).toString(16));
```

---

## Examples

### Hello World

```javascript
print("Hello from JSExec!");
print("Today: " + new Date().toString());

var k32  = ffi.open("kernel32.dll");
var fnPID = ffi.proc(k32, "GetCurrentProcessId");
print("My PID: " + ffi.call(fnPID));
```

---

### List Running Processes

```javascript
var k32 = ffi.open("kernel32.dll");

var fnSnapshot = ffi.proc(k32, "CreateToolhelp32Snapshot");
var fnFirst    = ffi.proc(k32, "Process32First");
var fnNext     = ffi.proc(k32, "Process32Next");
var fnClose    = ffi.proc(k32, "CloseHandle");

var TH32CS_SNAPPROCESS = 0x2;
var snap = ffi.call(fnSnapshot, TH32CS_SNAPPROCESS, 0);

// PROCESSENTRY32 is 556 bytes; dwSize at offset 0
var entry = new Uint8Array(556);
entry[0] = 44;  // dwSize = 556 (little-endian low byte; high bytes are 2)
entry[1] = 2;

var ok = ffi.call(fnFirst, snap, entry);
while (ok) {
    // szExeFile starts at offset 44 in PROCESSENTRY32
    var name = "";
    for (var i = 44; i < 556 && entry[i] !== 0; i++)
        name += String.fromCharCode(entry[i]);

    // th32ProcessID at offset 8
    var pid = entry[8] | (entry[9] << 8) | (entry[10] << 16) | (entry[11] << 24);

    print(pid + "\t" + name);
    ok = ffi.call(fnNext, snap, entry);
}

ffi.call(fnClose, snap);
```

---

### File I/O via Win32

```javascript
var k32 = ffi.open("kernel32.dll");

var fnCreate = ffi.proc(k32, "CreateFileA");
var fnWrite  = ffi.proc(k32, "WriteFile");
var fnClose  = ffi.proc(k32, "CloseHandle");

var GENERIC_WRITE    = 0x40000000;
var CREATE_ALWAYS    = 2;
var FILE_ATTRIBUTE_NORMAL = 0x80;

var hFile = ffi.call(
    fnCreate,
    "C:\\Temp\\hello.txt",  // lpFileName (string passed as pointer)
    GENERIC_WRITE,           // dwDesiredAccess
    0,                       // dwShareMode
    0,                       // lpSecurityAttributes
    CREATE_ALWAYS,           // dwCreationDisposition
    FILE_ATTRIBUTE_NORMAL,   // dwFlagsAndAttributes
    0                        // hTemplateFile
);

if (hFile === -1) { // INVALID_HANDLE_VALUE = 0xFFFFFFFFFFFFFFFF
    print("CreateFile failed: " + Win32.getLastError());
} else {
    var msg = "Hello from JSExec!\r\n";
    var buf = new Uint8Array(msg.length);
    for (var i = 0; i < msg.length; i++)
        buf[i] = msg.charCodeAt(i);

    var written = new Uint8Array(4); // lpNumberOfBytesWritten
    ffi.call(fnWrite, hFile, buf, buf.length, written, 0);
    ffi.call(fnClose, hFile);
    print("Written " + written[0] + " bytes");
}
```

---

### Spawning a Process

```javascript
// Spawn notepad hidden, wait for user to close it
var proc = Win32.spawnSuspended("C:\\Windows\\System32\\notepad.exe");
print("Notepad PID: " + proc.pid);

// Resume the main thread so it runs normally
Win32.resumeThread(proc.hThread);
Win32.closeHandle(proc.hThread);

print("Waiting for notepad to close...");
Win32.waitForSingleObject(proc.hProcess, Win32.INFINITE);
print("Notepad exited.");

Win32.closeHandle(proc.hProcess);
```

---

### Calling Any Win32 Function via ffi

This example calls `MessageBoxA` from `user32.dll`:

```javascript
var user32  = ffi.open("user32.dll");
var fnMsgBox = ffi.proc(user32, "MessageBoxA");

var MB_OK = 0;

// Strings are passed as pointers to their UTF-8 data
ffi.call(fnMsgBox,
    0,                     // hWnd = NULL
    "Hello from JSExec!",  // lpText
    "JSExec",              // lpCaption
    MB_OK                  // uType
);
```

---

### Allocating and Using Memory

```javascript
var k32      = ffi.open("kernel32.dll");
var fnGetCP  = ffi.proc(k32, "GetCurrentProcess");
var fnVirtF  = ffi.proc(k32, "VirtualFree");

var hSelf = ffi.call(fnGetCP);

// Allocate 4KB in own process, RW
var addr = Win32.virtualAllocEx(hSelf, 4096,
    Win32.MEM_COMMIT | Win32.MEM_RESERVE,
    Win32.PAGE_READWRITE);

print("Allocated at 0x" + addr.toString(16));

// Write some bytes
var data = new Uint8Array([0xDE, 0xAD, 0xBE, 0xEF]);
Win32.writeMemory(hSelf, addr, data);

// Change protection to RX
Win32.virtualProtect(hSelf, addr, 4096, Win32.PAGE_EXECUTE_READ);

// Free the allocation
ffi.call(fnVirtF, addr, 0, Win32.MEM_RELEASE);
```

---

### Working with Threads

```javascript
var k32           = ffi.open("kernel32.dll");
var fnGetCP       = ffi.proc(k32, "GetCurrentProcess");
var fnCreateThread = ffi.proc(k32, "CreateThread");
var fnGetExitCode  = ffi.proc(k32, "GetExitCodeThread");
var fnClose        = ffi.proc(k32, "CloseHandle");

// Create a suspended thread — useful for setting up before running
// Start address here is just a placeholder; replace with real code addr
var hThread = ffi.call(fnCreateThread,
    0,       // lpThreadAttributes
    0,       // dwStackSize (default)
    0x1000,  // lpStartAddress — replace with real address
    0,       // lpParameter
    0x4,     // dwCreationFlags: CREATE_SUSPENDED = 4
    0        // lpThreadId (out, ignored)
);

print("Thread handle: 0x" + hThread.toString(16));

// Resume it
Win32.resumeThread(hThread);

// Wait for completion
Win32.waitForSingleObject(hThread, Win32.INFINITE);

// Read exit code
var exitBuf = new Uint8Array(4);
ffi.call(fnGetExitCode, hThread, exitBuf);
var code = exitBuf[0] | (exitBuf[1] << 8) | (exitBuf[2] << 16) | (exitBuf[3] << 24);
print("Thread exit code: 0x" + (code >>> 0).toString(16));

ffi.call(fnClose, hThread);
```

---

## Error Handling

Wrap operations in `try/catch`. All Win32 helper functions throw on failure with a descriptive message. Use `Win32.getLastError()` after `ffi.call` failures since `ffi.call` does not throw.

```javascript
try {
    var proc = Win32.findProcess("nonexistent");
} catch (e) {
    print("Error: " + e.message);
}

// For ffi.call failures, check return value and getLastError
var result = ffi.call(someFunc, arg1, arg2);
if (result === 0) {
    print("Failed: " + Win32.getLastError());
}
```

---

## Limitations

- **ES5 only.** No `let`, `const`, arrow functions, template literals, destructuring, spread, `class`, or Promises.
- **No event loop.** Everything runs synchronously. There is no `setTimeout`.
- **No modules.** No `require()` or `import`. All code goes in one file, or use string concatenation / file loading via `CreateFile`.
- **Floating-point FFI args not supported.** `ffi.call` passes all args as 64-bit integers. APIs that take `float` or `double` parameters need a thin C wrapper.
- **64-bit precision limit.** JavaScript Numbers are IEEE 754 doubles with 53-bit mantissa. Very large 64-bit integers lose precision. For most handles and addresses this is not a problem.
- **Strings are ANSI.** String arguments passed via `ffi.call` are UTF-8. Use the `A` suffix variants of Win32 APIs (`CreateFileA`, `MessageBoxA`) rather than `W` (wide/Unicode) variants.

---

## Adding New Win32 Wrappers

If a Win32 function has a complex signature (out-parameters, structs, callbacks) that `ffi.call` doesn't handle cleanly, add a dedicated wrapper in `win32_ffi.c`.

### Pattern

```c
// 1. Write the C function — reads args from stack, pushes result
static duk_ret_t js_my_function(duk_context *ctx)
{
    HANDLE h    = (HANDLE)(uintptr_t)(UINT64)(INT64)duk_require_number(ctx, 0);
    DWORD  flag = (DWORD)duk_require_number(ctx, 1);

    DWORD result = MyWin32Function(h, flag);

    duk_push_uint(ctx, result);
    return 1; // one return value on the stack
}

// 2. Register it in js_win32_ffi_init()
duk_push_c_function(ctx, js_my_function, 2);
duk_put_prop_string(ctx, -2, "myFunction");  // Win32.myFunction(h, flag)
```

### Duktape Stack API Quick Reference

| Read arg | Write result |
|---|---|
| `duk_require_number(ctx, idx)` → double | `duk_push_number(ctx, val)` |
| `duk_require_string(ctx, idx)` → const char* | `duk_push_string(ctx, str)` |
| `duk_require_buffer_data(ctx, idx, &sz)` → void* | `duk_push_boolean(ctx, b)` |
| `duk_get_top(ctx)` → arg count | `duk_push_uint(ctx, val)` |
| `duk_is_array(ctx, idx)` → bool | `duk_push_int(ctx, val)` |
| `duk_get_length(ctx, idx)` → array length | `duk_push_object(ctx)` |
| `duk_get_prop_index(ctx, idx, i)` | `duk_put_prop_string(ctx, -2, "key")` |
| `duk_error(ctx, DUK_ERR_ERROR, "msg")` | return 0 for void, 1 for value |