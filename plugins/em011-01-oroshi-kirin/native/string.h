#pragma once
#include <stddef.h>
void *memcpy(void *, const void *, size_t);
void *memset(void *, int, size_t);
int memcmp(const void *, const void *, size_t);
size_t strlen(const char *);
int strcmp(const char *, const char *);
char *strstr(const char *, const char *);
char *strrchr(const char *, int);

char *strchr(const char *,int); char *strcpy(char *,const char *); char *strncpy(char *,const char *,size_t); int strncmp(const char *,const char *,size_t); void *memmove(void *,const void *,size_t);
