#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
typedef struct { uint32_t handle; int64_t size, pos; } FILE;
#define SEEK_SET 0
#define SEEK_END 2
FILE *fopen(const char *, const char *);
int fseek(FILE *, long, int);
long ftell(FILE *);
size_t fread(void *, size_t, size_t, FILE *);
int fclose(FILE *);
int snprintf(char *, size_t, const char *, ...);
int vsnprintf(char *, size_t, const char *, va_list);
int sscanf(const char *,const char *,...); int sprintf(char *,const char *,...);
