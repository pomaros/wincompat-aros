/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#include <wintrust.h>
#include <softpub.h>

static void text(const char *s) { DWORD n=0,k; while(s[n]) ++n; WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),s,n,&k,0); }
static void hex(const char *label,DWORD v) { char b[11]="00000000\r\n"; for(int i=7;i>=0;--i) { b[i]="0123456789abcdef"[v&15]; v>>=4; } text(label);text(b); }
/* Diagnostic output only: inspect each result; exit zero is not a signature verdict. */
static void check(const WCHAR *path)
{
    HCERTSTORE store=0; HCRYPTMSG msg=0; DWORD enc=X509_ASN_ENCODING|PKCS_7_ASN_ENCODING,n=0;
    BOOL ok=CryptQueryObject(CERT_QUERY_OBJECT_FILE,path,CERT_QUERY_CONTENT_FLAG_PKCS7_SIGNED_EMBED,CERT_QUERY_FORMAT_FLAG_BINARY,0,0,0,0,&store,&msg,0);
    hex("query=",ok); hex("query-error=",GetLastError());
    if(ok && CryptMsgGetParam(msg,CMSG_SIGNER_INFO_PARAM,0,0,&n)) {
        CMSG_SIGNER_INFO *si=HeapAlloc(GetProcessHeap(),0,n);
        if(si && CryptMsgGetParam(msg,CMSG_SIGNER_INFO_PARAM,0,si,&n)) {
            CERT_INFO ci={0}; ci.Issuer=si->Issuer;ci.SerialNumber=si->SerialNumber;
            PCCERT_CONTEXT cert=CertFindCertificateInStore(store,enc,0,CERT_FIND_SUBJECT_CERT,&ci,0);
            if(cert) {
                WCHAR org[512]; org[0]=0; DWORD count=CertGetNameStringW(cert,CERT_NAME_ATTR_TYPE,0,"2.5.4.10",0,0); hex("organization-size=",count); count=CertGetNameStringW(cert,CERT_NAME_ATTR_TYPE,0,"2.5.4.10",org,512); hex("organization-read=",count); char ascii[512]; for(unsigned i=0;i<512;++i){ascii[i]=(char)org[i];if(!org[i])break;} ascii[511]=0;text("organization=");text(ascii);text("\r\n");
                char name[512]; CertGetNameStringA(cert,CERT_NAME_SIMPLE_DISPLAY_TYPE,0,0,name,sizeof(name));text("signer=");text(name);text("\r\n");
                CERT_CHAIN_PARA cp={0};cp.cbSize=sizeof(cp);PCCERT_CHAIN_CONTEXT chain=0;
                ok=CertGetCertificateChain(0,cert,0,store,&cp,0,0,&chain);hex("chain=",ok);hex("chain-error=",GetLastError());
                if(chain){hex("trust-error=",chain->TrustStatus.dwErrorStatus);hex("trust-info=",chain->TrustStatus.dwInfoStatus);CertFreeCertificateChain(chain);}
                CertFreeCertificateContext(cert);
            } else hex("signer-error=",GetLastError());
        }
        if(si)HeapFree(GetProcessHeap(),0,si);
    }
    if(msg)CryptMsgClose(msg);if(store)CertCloseStore(store,0);
    WINTRUST_FILE_INFO fi={0};fi.cbStruct=sizeof(fi);fi.pcwszFilePath=path;
    WINTRUST_DATA td={0};td.cbStruct=sizeof(td);td.dwUIChoice=WTD_UI_NONE;td.fdwRevocationChecks=WTD_REVOKE_NONE;td.dwUnionChoice=WTD_CHOICE_FILE;td.pFile=&fi;td.dwStateAction=WTD_STATEACTION_VERIFY;
    GUID action=WINTRUST_ACTION_GENERIC_VERIFY_V2;
    hex("winverifytrust=",WinVerifyTrust(0,&action,&td));td.dwStateAction=WTD_STATEACTION_CLOSE;WinVerifyTrust(0,&action,&td);
}
void mainCRTStartup(void)
{
    text("SIGNATURE Agent.exe\r\n");check(L"C:\\ProgramData\\Battle.net\\Agent\\Agent.exe");
    text("SIGNATURE Agent.9852/Agent.exe\r\n");check(L"C:\\ProgramData\\Battle.net\\Agent\\Agent.9852\\Agent.exe");
    text("SIGNATURE DONE\r\n");ExitProcess(0);
}
