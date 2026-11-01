/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#ifndef POM_WINE_SESSION_H
#define POM_WINE_SESSION_H
#include <stdio.h>
#include <string.h>
/* Bounded ASCII identity, safe in both a filename and an unquoted command
 * argument. This is a session selector, not arbitrary Windows argument parsing. */
static const char *pom_session(int argc,char **argv)
{
    if(argc==1)return "";
    if(argc!=2 || !argv[1][0] || strlen(argv[1])>32)return NULL;
    for(const char *p=argv[1];*p;++p)if(*p<'a' || *p>'z')return NULL;
    return argv[1];
}
static int pom_session_file(char *out,size_t capacity,const char *base,const char *session,const char *suffix)
{
    int n=snprintf(out,capacity,"%s%s%s%s",base,*session?"-":"",session,suffix);
    return n>=0 && (size_t)n<capacity;
}
#endif
