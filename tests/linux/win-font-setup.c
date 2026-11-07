/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Register staged Liberation fonts and default Wine family aliases. */
#include <windows.h>
#include <stdio.h>
#include <wchar.h>
#include <string.h>
static const struct {const WCHAR *file,*name;} fonts[]={
 {L"LiberationSans-Regular.ttf",L"Liberation Sans (TrueType)"},
 {L"LiberationSans-Bold.ttf",L"Liberation Sans Bold (TrueType)"},
 {L"LiberationSans-Italic.ttf",L"Liberation Sans Italic (TrueType)"},
 {L"LiberationSans-BoldItalic.ttf",L"Liberation Sans Bold Italic (TrueType)"},
 {L"LiberationSerif-Regular.ttf",L"Liberation Serif (TrueType)"},
 {L"LiberationSerif-Bold.ttf",L"Liberation Serif Bold (TrueType)"},
 {L"LiberationSerif-Italic.ttf",L"Liberation Serif Italic (TrueType)"},
 {L"LiberationSerif-BoldItalic.ttf",L"Liberation Serif Bold Italic (TrueType)"},
 {L"LiberationMono-Regular.ttf",L"Liberation Mono (TrueType)"},
 {L"LiberationMono-Bold.ttf",L"Liberation Mono Bold (TrueType)"},
 {L"LiberationMono-Italic.ttf",L"Liberation Mono Italic (TrueType)"},
 {L"LiberationMono-BoldItalic.ttf",L"Liberation Mono Bold Italic (TrueType)"}};
static const struct {const WCHAR *name,*family;} aliases[]={
 {L"Arial",L"Liberation Sans"},{L"Helvetica",L"Liberation Sans"},
 {L"Segoe UI",L"Liberation Sans"},{L"Microsoft Sans Serif",L"Liberation Sans"},
 {L"Times New Roman",L"Liberation Serif"},{L"Courier New",L"Liberation Mono"}};
static int set_absent(HKEY key,const WCHAR *name,const WCHAR *value){
 WCHAR prior[512];DWORD type=0,bytes=sizeof(prior);LONG rc=RegQueryValueExW(key,name,NULL,&type,(BYTE *)prior,&bytes);
 if(rc==ERROR_SUCCESS){
  int equal=type==REG_SZ && bytes==(wcslen(value)+1)*sizeof(WCHAR) && !memcmp(prior,value,bytes);
  if(!equal){printf("FONTSETUP preserve different registry value\n");return 0;}
  return 1;
 }
 if(rc!=ERROR_FILE_NOT_FOUND)return 0;
 return RegSetValueExW(key,name,0,REG_SZ,(const BYTE *)value,(DWORD)((wcslen(value)+1)*sizeof(WCHAR)))==ERROR_SUCCESS;
}
int main(int argc,char **argv){
 (void)argv;
 if(argc!=1)return 2;
 HKEY machine=NULL,user=NULL;int failures=0;
 if(RegCreateKeyExW(HKEY_LOCAL_MACHINE,L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Fonts",0,NULL,0,KEY_QUERY_VALUE|KEY_SET_VALUE|KEY_WOW64_64KEY,NULL,&machine,NULL))return 3;
 if(RegCreateKeyExW(HKEY_CURRENT_USER,L"Software\\Wine\\Fonts\\Replacements",0,NULL,0,KEY_QUERY_VALUE|KEY_SET_VALUE,NULL,&user,NULL)){RegCloseKey(machine);return 4;}
 for(unsigned i=0;i<sizeof(fonts)/sizeof(*fonts);++i){
  WCHAR path[256];wcscpy(path,L"C:\\windows\\Fonts\\");wcscat(path,fonts[i].file);
  int count=AddFontResourceExW(path,0,NULL);
  printf("FONTSETUP index=%u loaded=%d\n",i,count);fflush(stdout);
  if(!count){++failures;continue;}
  if(!set_absent(machine,fonts[i].name,path))++failures;
 }
 if(!failures)for(unsigned i=0;i<sizeof(aliases)/sizeof(*aliases);++i)
  if(!set_absent(user,aliases[i].name,aliases[i].family))++failures;
 RegFlushKey(machine);RegFlushKey(user);RegCloseKey(user);RegCloseKey(machine);
 printf("FONTSETUP %s failures=%d\n",failures?"FAIL":"PASS",failures);
 return failures?5:0;
}
