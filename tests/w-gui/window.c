/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * First GUI diagnostic, not the complete editor acceptance workload.
 */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <windef.h>
#include <winbase.h>
#include <wingdi.h>
#include <winuser.h>
#ifdef WGUI_LIFECYCLE
#include "lifecycle-output.h"
#endif
#ifdef WGUI_APP_FONT
extern const BYTE AppFontData[],AppFontDataEnd[];
static HANDLE app_font;
#endif
#ifdef WGUI_KEYBOARD_PROOF
/* Read-only debugger observation of real message dispatch and EDIT WM_GETTEXT.
 * The application never injects a key or fabricates a character. */
struct gui_key_probe { DWORD magic,keydown,keyup,chars,length;WCHAR text[64]; DWORD sysdown,sysup,lastsysvk,lastsyslp,syscommand,close,destroy; DWORD mousemove,leftdown,leftup,mousefocus; DWORD dialog_created,dialog_command,dialog_destroy; RECT dialog_rect,button_rect; DWORD resize_count; RECT resize_rect; DWORD main_client_width,main_client_height,edit_outer_width,edit_outer_height; DWORD clip_copy,clip_available,clip_sequence,clip_clear,clip_paste,clip_length; WCHAR clip_text[64]; DWORD clip_selection_start,clip_selection_end;
#ifdef WGUI_DOCUMENT_PROOF
DWORD document_open,document_save,document_reload,document_bytes;
#ifdef WGUI_FOCUS_PROOF
DWORD deactivated,activated,focus_snapshot,active_snapshot,foreground_snapshot,focus_snapshots;
#ifdef WGUI_FOREIGN_IDENTITY_PROOF
DWORD identity_queries,identity_handle,identity_pid,identity_tid,identity_first_pid,identity_first_tid;
#ifdef WGUI_SENT_PROOF
DWORD sent_queries,sent_success,sent_received,sent_successes;
UINT64 sent_result,sent_first_result;
#ifdef WGUI_PAIR_CLIPBOARD_PROOF
DWORD clipboard_destroy,clipboard_owner;
#endif
#endif
#endif
#endif
#endif
};
#if defined(WGUI_CLIPBOARD_PROOF) || defined(WGUI_PAIR_PROOF)
_Static_assert(offsetof(struct gui_key_probe,clip_copy)==272 && offsetof(struct gui_key_probe,clip_text)==296,"clipboard observer fields");
_Static_assert(offsetof(struct gui_key_probe,clip_selection_start)==424 && offsetof(struct gui_key_probe,clip_selection_end)==428,"clipboard observer selection extent");
#endif
__declspec(dllexport) volatile struct gui_key_probe GuiKeyProbeState={0x57475549};
#endif
#ifdef WGUI_FOREIGN_IDENTITY_PROOF
_Static_assert(offsetof(struct gui_key_probe,identity_queries)==472,"identity probe extent");
#ifdef WGUI_SENT_PROOF
_Static_assert(offsetof(struct gui_key_probe,sent_queries)==496 && offsetof(struct gui_key_probe,sent_result)==512,"sent probe extent");
#ifdef WGUI_PAIR_CLIPBOARD_PROOF
_Static_assert(offsetof(struct gui_key_probe,clipboard_destroy)==528,"clipboard owner probe extent");
#endif
#endif
static WCHAR identity_restore[64];
static unsigned identity_ready;
#endif
static HWND editor;
static unsigned paints;
#ifdef WGUI_DOCUMENT_PROOF
_Static_assert(offsetof(struct gui_key_probe,document_open)==432 && offsetof(struct gui_key_probe,document_bytes)==444,"document probe extent");
static WCHAR document_path[80]=L"w-gui-document.txt";
#ifdef WGUI_PAIR_PROOF
static unsigned pair_beta;
#endif
#ifdef WGUI_SESSION_PROOF
static void document_session(void)
{
    const WCHAR *command=GetCommandLineW();
    static const WCHAR prefix[]=L"C:\\console.exe ",base[]=L"w-gui-document-",suffix[]=L".txt";
    unsigned i=0,n=0;
    for(;prefix[i];++i)if(command[i]!=prefix[i])ExitProcess(28);
    const WCHAR *name=command+i;
    while(name[n]){if(name[n]<'a' || name[n]>'z' || n>=32)ExitProcess(28);++n;}
    if(!n)ExitProcess(28);
#ifdef WGUI_PAIR_PROOF
    if(n==5 && name[0]=='a' && name[1]=='l' && name[2]=='p' && name[3]=='h' && name[4]=='a')pair_beta=0;
    else if(n==4 && name[0]=='b' && name[1]=='e' && name[2]=='t' && name[3]=='a')pair_beta=1;
    else ExitProcess(28);
#endif
    unsigned at=0;for(i=0;base[i];++i)document_path[at++]=base[i];
    for(i=0;i<n;++i)document_path[at++]=name[i];
    for(i=0;suffix[i];++i)document_path[at++]=suffix[i];document_path[at]=0;
}
#endif
static void document_load(unsigned reload)
{
    WCHAR text[64]={0};DWORD bytes=0;
    HANDLE file=CreateFileW(document_path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE)ExitProcess(21);
    BOOL read=ReadFile(file,text,sizeof(text)-sizeof(WCHAR),&bytes,NULL);
    BOOL closed=CloseHandle(file);
    if(!read || !closed || !bytes || bytes%2 || bytes>=sizeof(text))ExitProcess(22);
    if(!SetWindowTextW(editor,text))ExitProcess(23);
    GuiKeyProbeState.length=GetWindowTextW(editor,(WCHAR *)GuiKeyProbeState.text,64);
    GuiKeyProbeState.document_bytes=bytes;
    if(reload)++GuiKeyProbeState.document_reload;else ++GuiKeyProbeState.document_open;
}
static void document_save(void)
{
    WCHAR text[64];DWORD bytes=0;
    int length=GetWindowTextW(editor,text,64);
    HANDLE file=CreateFileW(document_path,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE)ExitProcess(24);
    BOOL written=WriteFile(file,text,(DWORD)length*2,&bytes,NULL);
    BOOL closed=CloseHandle(file);
    if(!written || !closed || bytes!=(DWORD)length*2)ExitProcess(25);
    GuiKeyProbeState.document_bytes=bytes;++GuiKeyProbeState.document_save;
}
#endif

#ifdef WGUI_DIALOGUE_PROOF
static HWND dialogue,main_window;
static INT_PTR CALLBACK dialogue_proc(HWND window,UINT message,WPARAM wp,LPARAM lp)
{
    (void)lp;
    if(message==WM_INITDIALOG){++GuiKeyProbeState.dialog_created;return TRUE;}
    if(message==WM_COMMAND && LOWORD(wp)==IDOK && HIWORD(wp)==BN_CLICKED) {
        DestroyWindow(window);SetForegroundWindow(main_window);SetFocus(editor);
        ++GuiKeyProbeState.dialog_command;return TRUE;
    }
    if(message==WM_CLOSE){DestroyWindow(window);return TRUE;}
    if(message==WM_DESTROY){++GuiKeyProbeState.dialog_destroy;dialogue=0;return TRUE;}
    return FALSE;
}
static void template_word(WORD *data,unsigned *n,WORD value){data[(*n)++]=value;}
static void template_dword(WORD *data,unsigned *n,DWORD value)
{template_word(data,n,(WORD)value);template_word(data,n,(WORD)(value>>16));}
static void template_text(WORD *data,unsigned *n,const WCHAR *text)
{do{template_word(data,n,*text);}while(*text++);}
static void open_dialogue(HWND owner)
{
    WORD data[256]={0};unsigned n=0;
    if(dialogue)return;
    template_dword(data,&n,WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|WS_VISIBLE);
    template_dword(data,&n,0);template_word(data,&n,2);
    template_word(data,&n,120);template_word(data,&n,70);template_word(data,&n,180);template_word(data,&n,90);
    template_word(data,&n,0);template_word(data,&n,0);template_text(data,&n,L"Document details");
    if(n&1)++n;
    template_dword(data,&n,WS_CHILD|WS_VISIBLE|SS_LEFT);template_dword(data,&n,0);
    template_word(data,&n,8);template_word(data,&n,8);template_word(data,&n,160);template_word(data,&n,30);template_word(data,&n,100);
    template_word(data,&n,0xffff);template_word(data,&n,0x82);template_text(data,&n,L"Wine on AROS");template_word(data,&n,0);
    if(n&1)++n;
    template_dword(data,&n,WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_DEFPUSHBUTTON);template_dword(data,&n,0);
    template_word(data,&n,110);template_word(data,&n,60);template_word(data,&n,60);template_word(data,&n,18);template_word(data,&n,IDOK);
    template_word(data,&n,0xffff);template_word(data,&n,0x80);template_text(data,&n,L"Close");template_word(data,&n,0);
    dialogue=CreateDialogIndirectParamW(GetModuleHandleW(0),(const DLGTEMPLATE *)data,owner,dialogue_proc,0);
    if(!dialogue)ExitProcess(11);
    RECT dialogue_rect,button_rect;
    if(!GetWindowRect(dialogue,&dialogue_rect) ||
       !GetWindowRect(GetDlgItem(dialogue,IDOK),&button_rect))ExitProcess(12);
    UpdateWindow(dialogue);
    /* Publish observation only after creation and the explicit first redraw. */
    GuiKeyProbeState.dialog_rect=dialogue_rect;GuiKeyProbeState.button_rect=button_rect;
}
#endif
#ifdef WGUI_PAIR_CLIPBOARD_PROOF
static WNDPROC editor_original;
static LRESULT CALLBACK editor_clipboard_proc(HWND window,UINT message,WPARAM wp,LPARAM lp)
{
    if(message==WM_DESTROYCLIPBOARD) {
        if(wp || lp)ExitProcess(37);
        ++GuiKeyProbeState.clipboard_destroy;
    }
    return CallWindowProcW(editor_original,window,message,wp,lp);
}
#endif
static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wp, LPARAM lp)
{
#ifdef WGUI_SENT_PROOF
    if(message==WM_APP+0x31) {
        if(wp!=0x12345678 || lp!=0x2468)ExitProcess(34);
        ++GuiKeyProbeState.sent_received;
        return (LRESULT)UINT64_C(0x123456789abcdef0);
    }
#endif
#ifdef WGUI_KEYBOARD_PROOF
    if(message==WM_SYSCOMMAND)++GuiKeyProbeState.syscommand;
    if(message==WM_CLOSE)++GuiKeyProbeState.close;
    if(message==WM_DESTROY)++GuiKeyProbeState.destroy;
#endif
#ifdef WGUI_FOCUS_PROOF
    if(message==WM_ACTIVATE) {
        if(LOWORD(wp)==WA_INACTIVE)++GuiKeyProbeState.deactivated;else ++GuiKeyProbeState.activated;
        if(!PostMessageW(window,WM_APP+1,0,0))ExitProcess(29);
    }
    if(message==WM_APP+1) {
        GuiKeyProbeState.focus_snapshot=(DWORD)(ULONG_PTR)GetFocus();
        GuiKeyProbeState.active_snapshot=(DWORD)(ULONG_PTR)GetActiveWindow();
        GuiKeyProbeState.foreground_snapshot=(DWORD)(ULONG_PTR)GetForegroundWindow();
#ifdef WGUI_PAIR_PROOF
        GuiKeyProbeState.length=GetWindowTextW(editor,(WCHAR *)GuiKeyProbeState.text,64);
#endif
        ++GuiKeyProbeState.focus_snapshots;return 0;
    }
#endif
    switch (message)
    {
    case WM_CREATE:
        editor = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"Wine on AROS",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL,
                8, 8, 440, 240, window, (HMENU)1, GetModuleHandleW(0), 0);
        if (!editor) return -1;
#ifdef WGUI_PAIR_CLIPBOARD_PROOF
        editor_original=(WNDPROC)SetWindowLongPtrW(editor,GWLP_WNDPROC,(LONG_PTR)editor_clipboard_proc);
        if(!editor_original)ExitProcess(38);
#endif
        return 0;
    case WM_SIZE:
        if (editor) MoveWindow(editor, 8, 8, LOWORD(lp) > 16 ? LOWORD(lp)-16 : 1,
                              HIWORD(lp) > 16 ? HIWORD(lp)-16 : 1, TRUE);
        return 0;
    case WM_SETFOCUS:
        if (editor) SetFocus(editor);
        return 0;
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        if (!BeginPaint(window, &ps)) return 0;
        ++paints;
        EndPaint(window, &ps);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(paints ? 0 : 3);
        return 0;
    }
    return DefWindowProcW(window, message, wp, lp);
}
void mainCRTStartup(void)
{
    WNDCLASSW wc = {0};
    MSG msg;
    HWND window;
    int result;
#ifdef WGUI_SESSION_PROOF
    document_session();
#endif
    wc.lpfnWndProc = window_proc;
    wc.hInstance = GetModuleHandleW(0);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"PomAROSWineDiagnostic";
    if (!RegisterClassW(&wc)) ExitProcess(1);
#ifdef WGUI_APP_FONT
    DWORD fonts=0;
    app_font=AddFontMemResourceEx((void *)AppFontData,AppFontDataEnd-AppFontData,NULL,&fonts);
    if(!app_font || !fonts)ExitProcess(5);
#endif
#ifdef WGUI_PAIR_PROOF
    const int window_x=pair_beta?520:20,window_y=pair_beta?200:60;
#else
    const int window_x=80,window_y=60;
#endif
    window = CreateWindowExW(0, wc.lpszClassName, L"Wine ARM64 — document probe",
                            WS_OVERLAPPEDWINDOW, window_x, window_y, 480, 320,
                            0, 0, wc.hInstance, 0);
    if (!window) ExitProcess(2);
#ifdef WGUI_PAIR_PROOF
    GuiKeyProbeState.length=GetWindowTextW(editor,(WCHAR *)GuiKeyProbeState.text,64);
#endif
#ifdef WGUI_DIALOGUE_PROOF
    main_window=window;
#endif
#ifdef WGUI_DOCUMENT_PROOF
#ifdef WGUI_PAIR_PROOF
    const WCHAR *caption=pair_beta?L"Wine beta | F4 Open | F5 Save | F6 Reload":L"Wine alpha | F4 Open | F5 Save | F6 Reload";
#else
    const WCHAR *caption=L"Wine ARM64 | F4 Open | F5 Save | F6 Reload";
#endif
    if(!SetWindowTextW(window,caption))ExitProcess(26);
#endif
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    while ((result = GetMessageW(&msg, 0, 0, 0)) > 0)
    {
#ifdef WGUI_FOREIGN_IDENTITY_PROOF
        if(msg.hwnd==editor && msg.message==WM_KEYDOWN && msg.wParam==VK_F8) {
            GetWindowTextW(editor,identity_restore,64);identity_ready=1;continue;
        }
        if(msg.hwnd==editor && msg.message==WM_KEYDOWN && (msg.wParam==VK_F7
#ifdef WGUI_SENT_PROOF
            || msg.wParam==VK_F9
#endif
            )) {
            WCHAR digits[64];UINT handle=0;unsigned n=GetWindowTextW(editor,digits,64);
            if(!identity_ready || !n || n>8)ExitProcess(31);
            for(unsigned i=0;i<n;++i) {
                unsigned digit=digits[i]>='0' && digits[i]<='9'?digits[i]-'0':
                    digits[i]>='a' && digits[i]<='f'?digits[i]-'a'+10:16;
                if(digit>=16)ExitProcess(31);handle=(handle<<4)|digit;
            }
#ifdef WGUI_SENT_PROOF
            if(msg.wParam==VK_F9) {
                DWORD_PTR value=0;
                LRESULT success=SendMessageTimeoutW((HWND)(ULONG_PTR)handle,WM_APP+0x31,
                    0x12345678,0x2468,
#ifdef WGUI_SENT_ABORT_IF_HUNG
                    SMTO_ABORTIFHUNG,
#else
                    SMTO_NORMAL,
#endif
                    5000,&value);
                GuiKeyProbeState.sent_success=!!success;
                GuiKeyProbeState.sent_result=(UINT64)value;
                if(!GuiKeyProbeState.sent_queries)GuiKeyProbeState.sent_first_result=(UINT64)value;
                ++GuiKeyProbeState.sent_queries;if(success)++GuiKeyProbeState.sent_successes;
            } else {
#endif
            DWORD pid=0,tid=GetWindowThreadProcessId((HWND)(ULONG_PTR)handle,&pid);
            GuiKeyProbeState.identity_handle=handle;GuiKeyProbeState.identity_pid=pid;
            GuiKeyProbeState.identity_tid=tid;
            if(!GuiKeyProbeState.identity_queries) {
                GuiKeyProbeState.identity_first_pid=pid;GuiKeyProbeState.identity_first_tid=tid;
            }
            ++GuiKeyProbeState.identity_queries;
#ifdef WGUI_SENT_PROOF
            }
#endif
            if(!SetWindowTextW(editor,identity_restore))ExitProcess(32);
            GuiKeyProbeState.length=GetWindowTextW(editor,(WCHAR *)GuiKeyProbeState.text,64);
            identity_ready=0;continue;
        }
#endif
#ifdef WGUI_KEYBOARD_PROOF
        if(msg.message==WM_SYSKEYDOWN) {
            ++GuiKeyProbeState.sysdown;
            GuiKeyProbeState.lastsysvk=(DWORD)msg.wParam;
            GuiKeyProbeState.lastsyslp=(DWORD)msg.lParam;
        }
        if(msg.message==WM_SYSKEYUP)++GuiKeyProbeState.sysup;
#endif
#ifdef WGUI_DIALOGUE_PROOF
        if(msg.hwnd==editor && msg.message==WM_KEYDOWN && msg.wParam==VK_F2){open_dialogue(window);continue;}
#ifdef WGUI_RESIZE_PROOF
        if(msg.hwnd==editor && msg.message==WM_KEYDOWN && msg.wParam==VK_F3) {
            static const int widths[]={640,360,480},heights[]={400,240,320};
            unsigned step=GuiKeyProbeState.resize_count%3;RECT main_client,edit_rect,outer;WCHAR text[64];
            int resize_x=80,resize_y=60;
#ifdef WGUI_PAIR_PROOF
            /* Keep the largest beta window visible while covering alpha's edge.
             * The following shrink restores the original paired position. */
            resize_x=pair_beta?(step==0?360:520):20;resize_y=pair_beta?200:60;
#endif
            if(!MoveWindow(window,resize_x,resize_y,widths[step],heights[step],TRUE))ExitProcess(14);
            UpdateWindow(window);
            if(!GetWindowRect(window,&outer) || outer.right-outer.left!=widths[step] || outer.bottom-outer.top!=heights[step] ||
               !GetClientRect(window,&main_client) || !GetWindowRect(editor,&edit_rect) ||
               edit_rect.right-edit_rect.left!=main_client.right-16 || edit_rect.bottom-edit_rect.top!=main_client.bottom-16)ExitProcess(15);
            WCHAR expected[]=L"aWine on AROS";
#ifdef WGUI_PAIR_PROOF
            if(pair_beta)expected[0]='b';
#endif
            if(GetWindowTextW(editor,text,64)!=13)ExitProcess(16);
            for(unsigned i=0;i<sizeof(expected)/sizeof(expected[0]);++i)if(text[i]!=expected[i])ExitProcess(16);
            GuiKeyProbeState.resize_rect=outer;
            GuiKeyProbeState.main_client_width=main_client.right;GuiKeyProbeState.main_client_height=main_client.bottom;
            GuiKeyProbeState.edit_outer_width=edit_rect.right-edit_rect.left;GuiKeyProbeState.edit_outer_height=edit_rect.bottom-edit_rect.top;
            ++GuiKeyProbeState.resize_count;continue;
        }
#endif
        if(dialogue && IsDialogMessageW(dialogue,&msg))continue;
#endif
#ifdef WGUI_DOCUMENT_PROOF
        if(msg.hwnd==editor && msg.message==WM_KEYDOWN) {
            if(msg.wParam==VK_F4){document_load(0);continue;}
            if(msg.wParam==VK_F5){document_save();continue;}
            if(msg.wParam==VK_F6){document_load(1);continue;}
        }
#endif
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
#ifdef WGUI_KEYBOARD_PROOF
        if(msg.hwnd==editor) {
#ifdef WGUI_POINTER_PROOF
            if(msg.message==WM_MOUSEMOVE)++GuiKeyProbeState.mousemove;
            if(msg.message==WM_LBUTTONDOWN)++GuiKeyProbeState.leftdown;
            if(msg.message==WM_LBUTTONUP) {
                ++GuiKeyProbeState.leftup;
                if(GetFocus()==editor)++GuiKeyProbeState.mousefocus;
            }
#endif
#if defined(WGUI_CLIPBOARD_PROOF) || defined(WGUI_PAIR_PROOF)
            if(msg.message==WM_KEYUP && msg.wParam==VK_END) {
                DWORD first=0,last=0;
                SendMessageW(editor,EM_GETSEL,(WPARAM)&first,(LPARAM)&last);
                GuiKeyProbeState.clip_selection_start=first;GuiKeyProbeState.clip_selection_end=last;
            }
            if(msg.message==WM_CHAR && msg.wParam==3) {
                ++GuiKeyProbeState.clip_copy;
#ifdef WGUI_PAIR_CLIPBOARD_PROOF
                GuiKeyProbeState.clipboard_owner=(DWORD)(ULONG_PTR)GetClipboardOwner();
#endif
                GuiKeyProbeState.clip_sequence=GetClipboardSequenceNumber();
                GuiKeyProbeState.clip_available=IsClipboardFormatAvailable(CF_UNICODETEXT);
#ifdef WGUI_PAIR_PROOF
                if(!OpenClipboard(window))ExitProcess(31);
                HANDLE data=GetClipboardData(CF_UNICODETEXT);
                const WCHAR *text=data?GlobalLock(data):NULL;
                if(!text)ExitProcess(32);
                DWORD length=0;
                while(length<63 && text[length]){GuiKeyProbeState.clip_text[length]=text[length];++length;}
                GuiKeyProbeState.clip_text[length]=0;GuiKeyProbeState.clip_length=length;
                GlobalUnlock(data);
                if(!CloseClipboard())ExitProcess(33);
#endif
            }
            if(msg.message==WM_KEYDOWN && msg.wParam==VK_DELETE && GuiKeyProbeState.clip_copy) {
                WCHAR current[64];
                if(!GetWindowTextW(editor,current,64))++GuiKeyProbeState.clip_clear;
            }
            if(msg.message==WM_CHAR && msg.wParam==22) {
#ifdef WGUI_PAIR_CLIPBOARD_PROOF
                GuiKeyProbeState.clipboard_owner=(DWORD)(ULONG_PTR)GetClipboardOwner();
#endif
                ++GuiKeyProbeState.clip_paste;
                GuiKeyProbeState.clip_length=GetWindowTextW(editor,(WCHAR *)GuiKeyProbeState.clip_text,64);
            }
#endif
            if(msg.message==WM_KEYDOWN)++GuiKeyProbeState.keydown;
            if(msg.message==WM_KEYUP)++GuiKeyProbeState.keyup;
            if(msg.message==WM_CHAR) {
                GuiKeyProbeState.length=GetWindowTextW(editor,(WCHAR *)GuiKeyProbeState.text,64);
                ++GuiKeyProbeState.chars;
            }
        }
#endif
    }
#ifdef WGUI_APP_FONT
    if(!RemoveFontMemResourceEx(app_font))ExitProcess(6);
#endif
#ifdef WGUI_LIFECYCLE
    /* Evidence is emitted only after the real message loop has terminated.
     * Retained WM_CHAR text was read from EDIT before destruction. */
#ifdef WGUI_NATIVE_CLIPBOARD_PROOF
    static const WCHAR expected_text[]=L"Natif on AROS";
#else
    static WCHAR expected_text[]=L"aWine on AROS";
#ifdef WGUI_PAIR_PROOF
    if(pair_beta)expected_text[0]='c';
#endif
#endif
#ifdef WGUI_DOCUMENT_PROOF
    if(GuiKeyProbeState.document_open!=1 || GuiKeyProbeState.document_save!=
#ifdef WGUI_PAIR_PROOF
       (pair_beta?2u:1u) || GuiKeyProbeState.document_reload!=(pair_beta?2u:1u)
#else
       1 || GuiKeyProbeState.document_reload!=1
#endif
        || GuiKeyProbeState.document_bytes!=26)ExitProcess(27);
#endif
#ifdef WGUI_FOCUS_PROOF
    if(!GuiKeyProbeState.deactivated || GuiKeyProbeState.activated<2 || !GuiKeyProbeState.focus_snapshots)ExitProcess(30);
#endif
#ifdef WGUI_FOREIGN_IDENTITY_PROOF
    if(pair_beta && (GuiKeyProbeState.identity_queries!=2 ||
        !GuiKeyProbeState.identity_first_pid || !GuiKeyProbeState.identity_first_tid ||
        GuiKeyProbeState.identity_pid || GuiKeyProbeState.identity_tid))ExitProcess(33);
#endif
#ifdef WGUI_SENT_PROOF
    if(pair_beta) {
        if(GuiKeyProbeState.sent_queries!=2 || GuiKeyProbeState.sent_success || GuiKeyProbeState.sent_successes!=1 ||
            GuiKeyProbeState.sent_result || GuiKeyProbeState.sent_first_result!=UINT64_C(0x123456789abcdef0) || GuiKeyProbeState.sent_received)ExitProcess(35);
    } else if(GuiKeyProbeState.sent_queries || GuiKeyProbeState.sent_received!=1)ExitProcess(36);
#endif
#ifdef WGUI_PAIR_CLIPBOARD_PROOF
    if(GuiKeyProbeState.clip_copy!=1 || GuiKeyProbeState.clip_paste!=1 || !GuiKeyProbeState.clipboard_owner ||
       GuiKeyProbeState.clipboard_destroy!=(pair_beta?0u:1u) ||
       (GuiKeyProbeState.clipboard_owner==(DWORD)(ULONG_PTR)editor)!=!!pair_beta)ExitProcess(39);
#endif
    static const char proof[]=WGUI_LIFECYCLE_OUTPUT;
    DWORD written=0;
#if defined(WGUI_PAIR_PROOF)
    const unsigned bad_chars=GuiKeyProbeState.chars<2;
#elif defined(WGUI_CLIPBOARD_PROOF)
    const unsigned bad_chars=GuiKeyProbeState.chars<3;
#else
    const unsigned bad_chars=GuiKeyProbeState.chars!=1;
#endif
    if(result || msg.wParam || GuiKeyProbeState.length!=13 ||
       !GuiKeyProbeState.keydown || !GuiKeyProbeState.keyup ||
       bad_chars || GuiKeyProbeState.syscommand!=1 ||
       GuiKeyProbeState.close!=1 || GuiKeyProbeState.destroy!=1)ExitProcess(7);
    for(unsigned i=0;i<sizeof(expected_text)/sizeof(expected_text[0]);++i)
        if(GuiKeyProbeState.text[i]!=expected_text[i])ExitProcess(8);
#ifdef WGUI_POINTER_PROOF
    if(!GuiKeyProbeState.mousemove || !GuiKeyProbeState.leftdown ||
       !GuiKeyProbeState.leftup || !GuiKeyProbeState.mousefocus)ExitProcess(10);
#endif
#ifdef WGUI_DIALOGUE_PROOF
    if(dialogue || GuiKeyProbeState.dialog_created!=1 || GuiKeyProbeState.dialog_command!=1 ||
       GuiKeyProbeState.dialog_destroy!=1)ExitProcess(13);
#endif
#ifdef WGUI_RESIZE_PROOF
    if(GuiKeyProbeState.resize_count!=3)ExitProcess(17);
#endif
#ifdef WGUI_CLIPBOARD_PROOF
    if(GuiKeyProbeState.clip_selection_start || GuiKeyProbeState.clip_selection_end!=13 || GuiKeyProbeState.clip_copy!=1 || !GuiKeyProbeState.clip_available || !GuiKeyProbeState.clip_sequence ||
       GuiKeyProbeState.clip_clear!=1 || GuiKeyProbeState.clip_paste!=1 || GuiKeyProbeState.clip_length!=13)ExitProcess(18);
    for(unsigned i=0;i<sizeof(expected_text)/sizeof(expected_text[0]);++i)
        if(GuiKeyProbeState.clip_text[i]!=expected_text[i])ExitProcess(19);
#endif
    HANDLE output=GetStdHandle(STD_OUTPUT_HANDLE);
    if(output==INVALID_HANDLE_VALUE || !output ||
       !WriteFile(output,proof,sizeof(proof)-1,&written,NULL) ||
       written!=sizeof(proof)-1)ExitProcess(9);
#endif
    ExitProcess(result < 0 ? 4 : (UINT)msg.wParam);
}
