/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Compile with -I<core>/rom/filesys/fat and ASan/UBSan on the host. */
#include <stdint.h>
#include <limits.h>
#include <stdio.h>
typedef uint32_t ULONG;
typedef int32_t LONG;
typedef int64_t QUAD;
#define OFFSET_BEGINNING (-1)
#define OFFSET_CURRENT 0
#define OFFSET_END 1
#define ERROR_SEEK_ERROR 219
#define ERROR_OBJECT_TOO_LARGE 207
#include "file-position.h"
static unsigned tests;
static int check(ULONG position, ULONG size, QUAD offset, LONG mode)
{
    ULONG actual=0x13579bdf;
    LONG error=FatFilePosition(position,size,offset,mode,&actual),expected;
    __int128 base=mode==OFFSET_BEGINNING?0:mode==OFFSET_CURRENT?position:size;
    __int128 next=base+offset;
    expected=mode<OFFSET_BEGINNING || mode>OFFSET_END || next<0 ? ERROR_SEEK_ERROR:
        next>UINT32_MAX?ERROR_OBJECT_TOO_LARGE:0;
    ++tests;
    if (error!=expected || (error?actual!=0x13579bdf:actual!=(ULONG)next)) {
        printf("FAT_POSITION FAIL case=%u\n",tests);return 1;
    }
    return 0;
}
int main(void)
{
    const ULONG positions[]={0,1,0x7fffffff,0x80000000,0xfffffffe,0xffffffff};
    const QUAD offsets[]={INT64_MIN,-0x100000000LL,-1,0,1,0x7fffffff,0x80000000LL,0xffffffffLL,0x100000000LL,INT64_MAX};
    for (unsigned p=0;p<sizeof(positions)/sizeof(*positions);++p)
        for (unsigned s=0;s<sizeof(positions)/sizeof(*positions);++s)
            for (unsigned o=0;o<sizeof(offsets)/sizeof(*offsets);++o)
                for (LONG mode=-2;mode<=2;++mode)
                    if (check(positions[p],positions[s],offsets[o],mode)) return 1;
    uint64_t random=0xa123bf55d7;
    for (unsigned i=0;i<100000;++i) {
        random=random*6364136223846793005ULL+1;ULONG position=random>>32;
        random=random*6364136223846793005ULL+1;ULONG size=random>>32;
        random=random*6364136223846793005ULL+1;
        QUAD offset=(QUAD)random;
        if (check(position,size,offset,(LONG)(i%3)-1)) return 1;
    }
    printf("FAT_POSITION PASS cases=%u\n",tests);return 0;
}
