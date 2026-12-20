#define WIN32_LEAN_AND_MEAN
#include <windows.h>

enum { FIRST_ROW = 100, TIP = 110 };

static void refresh_dialog(HWND window) {
    for (int i = 0; i < 4; i++) {
        HWND button = GetDlgItem(window, FIRST_ROW + i);
        SetWindowTextA(button, title_labels[i]);
        ShowWindow(button, i < title_count_rows ? SW_SHOWNA : SW_HIDE);
    }
    SetDlgItemTextA(window, TIP, feedback ? feedback : "Changes save immediately.");
    SetDlgItemTextA(window, IDCANCEL, page == HOME ? "Close" : "Back");
    SendMessageW(window, WM_NEXTDLGCTL, (WPARAM)GetDlgItem(window, FIRST_ROW + title_focus), TRUE);
}

static INT_PTR CALLBACK title_proc(HWND window, UINT msg, WPARAM wp, LPARAM lp) {
    (void)lp;
    static unsigned last_buttons;
    if (msg == WM_INITDIALOG) {
        for (int i = 0; i < 6; i++) {
            int tip = i == 4;
            int id = tip ? TIP : i == 5 ? IDCANCEL : FIRST_ROW + i;
            RECT r = {8, 8 + i*21, 200, 26 + i*21};
            MapDialogRect(window, &r);
            HWND control = CreateWindowExW(0, tip ? L"STATIC" : L"BUTTON", L"",
                WS_VISIBLE | WS_CHILD | (tip ? SS_CENTER : WS_TABSTOP | BS_PUSHBUTTON),
                r.left, r.top, r.right-r.left, r.bottom-r.top, window, (HMENU)(uintptr_t)id,
                GetModuleHandleW(NULL), NULL);
            if (!control) {
                EndDialog(window, -1);
                return TRUE;
            }
            SendMessageW(control, WM_SETFONT, SendMessageW(window, WM_GETFONT, 0, 0), FALSE);
        }
        last_buttons = menu_buttons();
        SetTimer(window, 1, 33, NULL);
        refresh_dialog(window);
        return FALSE;
    }
    if (msg == WM_TIMER) {
        unsigned buttons = menu_buttons(), pressed = buttons & ~last_buttons;
        last_buttons = buttons;
        if (GetForegroundWindow() != window) return TRUE;
        if (page == CONTROLLER) {
            draw_page();
            for (int i = 0; i < 3; i++) SetDlgItemTextA(window, FIRST_ROW + i, title_labels[i]);
        }
        if (pressed & 3) SendMessageW(window, WM_NEXTDLGCTL, pressed & 1, FALSE);
        if (pressed & 0x2000) SendMessageW(window, WM_COMMAND, IDCANCEL, 0);
        else if (pressed & 0x1000) SendMessageW(GetFocus(), BM_CLICK, 0, 0);
        return TRUE;
    }
    if (msg == WM_CLOSE) {
        EndDialog(window, 0);
        return TRUE;
    }
    if (msg != WM_COMMAND || HIWORD(wp) != BN_CLICKED) return FALSE;
    int id = LOWORD(wp);
    if (id == IDOK) id = GetDlgCtrlID(GetFocus());
    if (id == IDCANCEL && page == HOME) {
        EndDialog(window, 0);
        return TRUE;
    }
    if (id == IDCANCEL) select_row(-2);
    else if (id >= FIRST_ROW && id < FIRST_ROW + title_count_rows) {
        title_focus = id - FIRST_ROW;
        select_row(title_focus);
    } else return FALSE;
    refresh_dialog(window);
    return TRUE;
}

static void title_dialog(void) {
    static const struct {
        DLGTEMPLATE dlg;
        WORD menu, cls;
        WCHAR title[sizeof(L"Roxas May Cry - Settings") / sizeof(WCHAR)];
        WORD size;
        WCHAR font[12];
    } layout = {
        {WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_CENTER | DS_MODALFRAME | DS_SETFONT,
         0, 0, 0, 0, 208, 139}, 0, 0, L"Roxas May Cry - Settings", 10, L"Segoe UI"
    };
    HWND owner = GetActiveWindow();
    if (DialogBoxIndirectParamW(GetModuleHandleW(NULL), &layout.dlg, owner, title_proc, 0) == -1)
        MessageBoxW(owner, L"Could not open settings. Hold Shift or L3 while opening camp.",
                    L"Roxas May Cry", MB_ICONERROR);
}
