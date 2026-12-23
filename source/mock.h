#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "link.h"
typedef uint32_t ULONG;
typedef int32_t LONG;
typedef unsigned char UCHAR,BOOLEAN,*PUCHAR;
typedef void *WDFKEY,*VHFHANDLE,*WDFTIMER;
#define TRUE 1
#define FALSE 0
#define RTL_NUMBER_OF(a) (sizeof(a)/sizeof((a)[0]))
#define KeStallExecutionProcessor(x) ((void)(x))
#define R7Trace(name,value) ((void)(value))
