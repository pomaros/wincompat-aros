/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#include <mssip.h>
__declspec(dllimport) int WINAPI __wine_dbg_write(const char *,unsigned int);
static void report(const char *name,DWORD value)
{
    char text[128];unsigned n=0;while(name[n]&&n<100){text[n]=name[n];n++;}
    text[n++]='=';for(unsigned j=0;j<8;j++)text[n++]="0123456789abcdef"[(value>>(28-j*4))&15];text[n++]=10;
    if(__wine_dbg_write(text,n)!=(int)n)ExitProcess(341);
}
void mainCRTStartup(void)
{
    static const GUID subject={0xc689aab8,0x8e78,0x11d0,{0x8c,0x47,0,0xc0,0x4f,0xc2,0x95,0xee}};
    SIP_DISPATCH_INFO sip={0};sip.cbSize=sizeof(sip);SetLastError(0);
    BOOL loaded=CryptSIPLoad(&subject,0,&sip);DWORD error=GetLastError();report("[W-CRYPT] sip_loaded",loaded);report("[W-CRYPT] sip_error",error);
    DWORD encoding=0,type=0,format=0;HCERTSTORE store=NULL;HCRYPTMSG message=NULL;
    SetLastError(0);
    BOOL ok=CryptQueryObject(CERT_QUERY_OBJECT_FILE,L"C:\\apps\\crypto\\subject.dll",CERT_QUERY_CONTENT_FLAG_PKCS7_SIGNED_EMBED,CERT_QUERY_FORMAT_FLAG_BINARY,0,&encoding,&type,&format,&store,&message,NULL);
    error=GetLastError();report("[W-CRYPT] query_ok",ok);report("[W-CRYPT] query_error",error);report("[W-CRYPT] encoding",encoding);report("[W-CRYPT] content",type);
    if(ok){
        DWORD size=0;BOOL got=CryptMsgGetParam(message,CMSG_SIGNER_INFO_PARAM,0,NULL,&size);error=GetLastError();report("[W-CRYPT] signer_size_ok",got);report("[W-CRYPT] signer_size",size);report("[W-CRYPT] signer_size_error",error);
        if(got&&size&&size<=65536){
            CMSG_SIGNER_INFO *signer=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,size);
            CERT_INFO *info=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof(*info));if(!signer||!info)ExitProcess(342);
            got=CryptMsgGetParam(message,CMSG_SIGNER_INFO_PARAM,0,signer,&size);error=GetLastError();report("[W-CRYPT] signer_ok",got);report("[W-CRYPT] signer_error",error);
            if(got){
                info->Issuer=signer->Issuer;info->SerialNumber=signer->SerialNumber;
                PCCERT_CONTEXT cert=CertFindCertificateInStore(store,X509_ASN_ENCODING|PKCS_7_ASN_ENCODING,0,CERT_FIND_SUBJECT_CERT,info,NULL);error=GetLastError();report("[W-CRYPT] cert_found",cert!=NULL);report("[W-CRYPT] cert_error",error);
                if(cert){char name[256];DWORD n=CertGetNameStringA(cert,CERT_NAME_SIMPLE_DISPLAY_TYPE,0,NULL,name,sizeof(name));report("[W-CRYPT] name_size",n);if(n>1&&n<=sizeof(name)){__wine_dbg_write("[W-CRYPT] signer_name=",22);__wine_dbg_write(name,n-1);__wine_dbg_write("\n",1);}if(!CertFreeCertificateContext(cert))ExitProcess(343);}
            }
            if(!HeapFree(GetProcessHeap(),0,info)||!HeapFree(GetProcessHeap(),0,signer))ExitProcess(344);
        }
        if(!CertCloseStore(store,0)||!CryptMsgClose(message))ExitProcess(345);
    }
    static const char text[]="[W-CRYPT] observed=1 closed=1\n";DWORD n;
    if(!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),text,sizeof(text)-1,&n,NULL)||n!=sizeof(text)-1)ExitProcess(346);
    ExitProcess(0);
}
