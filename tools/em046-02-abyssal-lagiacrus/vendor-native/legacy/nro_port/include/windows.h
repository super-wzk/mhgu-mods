#pragma once
#include "../mhgu_guest_compat.h"
#include <string.h>
typedef void *HANDLE;
typedef void (*FARPROC)(void);
typedef uint32_t DWORD,ULONG;
typedef int32_t LONG,BOOL;
typedef size_t SIZE_T;
typedef const wchar_t *LPCWSTR;
#define WINAPI
#define TRUE 1
#define FALSE 0
#define MEM_COMMIT 0x1000
#define PAGE_GUARD 0x100
#define PAGE_NOACCESS 1
#define PAGE_READONLY 2
#define PAGE_READWRITE 4
#define PAGE_EXECUTE_READ 0x20
#define PAGE_EXECUTE_READWRITE 0x40
typedef struct { void *BaseAddress; size_t RegionSize; DWORD State,Protect; } MEMORY_BASIC_INFORMATION;
static inline HANDLE GetCurrentProcess(void){return NULL;}
static inline BOOL ReadProcessMemory(HANDLE p,const void *src,void *dst,size_t n,size_t *got){(void)p;memcpy(dst,src,n);if(got)*got=n;return 1;}
static inline size_t VirtualQuery(const void *p,MEMORY_BASIC_INFORMATION *m,size_t n){(void)n;m->BaseAddress=(void*)((uintptr_t)p&~4095u);m->RegionSize=4096;m->State=MEM_COMMIT;m->Protect=PAGE_READWRITE;return sizeof *m;}
static inline LONG InterlockedIncrement(volatile LONG *p){return ++*p;}
static inline LONG InterlockedExchange(volatile LONG *p,LONG v){LONG old=*p;*p=v;return old;}
static inline DWORD GetCurrentThreadId(void){extern uint32_t forge_thread_getCurrentThreadHandle(void);return forge_thread_getCurrentThreadHandle();}
HMODULE GetModuleHandleW(const wchar_t *);
FARPROC GetProcAddress(HMODULE,const char *);

static inline DWORD GetEnvironmentVariableA(const char *n,char *v,DWORD cap){(void)n;if(cap)*v=0;return 0;}

#include <stdlib.h>
#define PAGE_WRITECOPY 8
#define PAGE_EXECUTE_WRITECOPY 0x80
#define HEAP_ZERO_MEMORY 8
static inline HANDLE GetProcessHeap(void){return NULL;}
static inline void *HeapAlloc(HANDLE h,DWORD flags,size_t n){(void)h;return flags&HEAP_ZERO_MEMORY?calloc(1,n):malloc(n);}
static inline BOOL HeapFree(HANDLE h,DWORD flags,void *p){(void)h;(void)flags;free(p);return TRUE;}

#define __declspec(x) __attribute__((visibility("default")))
typedef uint64_t ULONGLONG;
typedef struct {int64_t QuadPart;} LARGE_INTEGER;
static inline BOOL QueryPerformanceCounter(LARGE_INTEGER *p){uint64_t t;__asm__ volatile("mrrc p15, 0, %Q0, %R0, c14":"=r"(t));p->QuadPart=t;return TRUE;}
static inline BOOL QueryPerformanceFrequency(LARGE_INTEGER *p){p->QuadPart=19200000;return TRUE;}
static inline ULONGLONG GetTickCount64(void){LARGE_INTEGER t;QueryPerformanceCounter(&t);return (uint64_t)t.QuadPart/19200;}
