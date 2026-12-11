#pragma once
#include <stddef.h>
#ifndef __declspec
#define __declspec(x)
#endif
void *calloc(size_t,size_t);
void free(void*);
