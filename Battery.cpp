#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <powerbase.h>
#include <string>
#include <chrono>
#include <thread>
#include <stdio.h>
#include <fstream>
#include <iostream>
#include <vector>

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif

#include <tgbot/tgbot.h>

#define WM_USER_SHELLICON (WM_USER + 1)
#define TIMER_UPDATE 1
#define TIMER_SHUTDOWN 2
#define BUTTON_OPTIONS 1
#define BUTTON_CLOSE 2

NOTIFYICONDATA data;
UINT_PTR g_shutdownTimer = 0;

HICON CreateSmallIcon(HWND hWnd, SYSTEM_BATTERY_STATE BatteryPower) {
    int battery = static_cast<int>((BatteryPower.RemainingCapacity * 100.0f / BatteryPower.MaxCapacity) + 0.5f);
    std::wstring btr = std::to_wstring(battery);

    HDC hdc = GetDC(hWnd);
    HDC hdcMem = CreateCompatibleDC(hdc);
    HDC hdcMask = CreateCompatibleDC(hdc);

    HBITMAP hBitmap = CreateCompatibleBitmap(hdc, 16, 16);
    HBITMAP hBitmapMask = CreateCompatibleBitmap(hdc, 16, 16);

    HBITMAP hOldBitmap = (HBITMAP)SelectObject(hdcMem, hBitmap);
    HBITMAP hOldBitmapMask = (HBITMAP)SelectObject(hdcMask, hBitmapMask);

    RECT rect = { 0, 0, 16, 16 };
    HKEY Key;
    wchar_t buf[MAX_PATH];
    DWORD BufSize = MAX_PATH;
    RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", NULL, KEY_WOW64_64KEY | KEY_QUERY_VALUE, &Key);
    RegQueryValueExW(Key, L"AppsUseLightTheme", 0, 0, (LPBYTE)&buf, &BufSize);
    if ((DWORD)buf[0] == 1) {  //light
        FillRect(hdcMask, &rect, (HBRUSH)GetStockObject(WHITE_BRUSH));
    }
    else { //dark
        FillRect(hdcMem, &rect, (HBRUSH)GetStockObject(BLACK_BRUSH));
        FillRect(hdcMask, &rect, (HBRUSH)GetStockObject(WHITE_BRUSH));

        SetTextColor(hdcMem, RGB(255, 255, 255));
        SetBkMode(hdcMem, TRANSPARENT);
        SetTextColor(hdcMask, RGB(0, 0, 0));
        SetBkMode(hdcMask, TRANSPARENT);
    }
    HFONT hFont = CreateFontW(18, 0, 0, 0, FW_NORMAL,
        FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH, L"Bahnschrift Condensed");

    HGDIOBJ hOldFont = SelectObject(hdcMem, hFont);
    HGDIOBJ hOldFontMask = SelectObject(hdcMask, hFont);

    TextOutW(hdcMem, battery == 100 ? -1 : 0, 0, btr.c_str(), (int)btr.length());
    TextOutW(hdcMask, battery == 100 ? -1 : 0, 0, btr.c_str(), (int)btr.length());

    SelectObject(hdcMem, hOldBitmap);
    SelectObject(hdcMask, hOldBitmapMask);
    SelectObject(hdcMem, hOldFont);
    SelectObject(hdcMask, hOldFontMask);

    ICONINFO iconInfo = { 0 };
    iconInfo.fIcon = TRUE;
    iconInfo.hbmMask = hBitmapMask;
    iconInfo.hbmColor = hBitmap;

    HICON hIcon = CreateIconIndirect(&iconInfo);

    DeleteObject(hFont);
    DeleteObject(hBitmap);
    DeleteObject(hBitmapMask);
    DeleteDC(hdcMem);
    DeleteDC(hdcMask);
    ReleaseDC(hWnd, hdc);
    
    return hIcon;
}
void RestartApplication() {
    wchar_t modulePath[MAX_PATH];
    GetModuleFileNameW(NULL, modulePath, MAX_PATH);
    SHELLEXECUTEINFOW sei = { sizeof(sei) };
    sei.lpFile = modulePath;
    sei.nShow = SW_SHOW;
    ShellExecuteExW(&sei);
}
LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {
    SYSTEM_BATTERY_STATE BatteryPower;
    CallNtPowerInformation(SystemBatteryState, NULL, NULL, &BatteryPower, sizeof(BatteryPower));
    switch (message) {
    case WM_QUERYENDSESSION: {
        return TRUE;
    }
    case WM_TIMER: {
        if (wParam == TIMER_UPDATE) {
            HICON IconOld = data.hIcon;
            data.hIcon = CreateSmallIcon(hWnd, BatteryPower);
            Shell_NotifyIconW(NIM_MODIFY, &data);
            if (IconOld) DeleteObject(IconOld);
        }
        else if (wParam == TIMER_SHUTDOWN) {
            RestartApplication();
            Shell_NotifyIconW(NIM_DELETE, &data);
            if (data.hIcon)DestroyIcon(data.hIcon);
            KillTimer(hWnd, TIMER_UPDATE);
            KillTimer(hWnd, TIMER_SHUTDOWN);
            PostQuitMessage(0);
        }
        break;
    }
    case WM_USER_SHELLICON: {
        switch (lParam) {
        case WM_RBUTTONDOWN: {
            POINT cursor;
            GetCursorPos(&cursor);
            SetForegroundWindow(hWnd);
            HMENU Options = CreatePopupMenu();
            AppendMenuW(Options, MF_STRING, 2, L"Exit");
            TrackPopupMenu(Options, TPM_RIGHTALIGN, cursor.x, cursor.y, 0, hWnd, 0);
            break;
        }
        }
        break;
    }
    case WM_COMMAND:
    case WM_DESTROY: {
        Shell_NotifyIconW(NIM_DELETE, &data);
        if (data.hIcon)DestroyIcon(data.hIcon);
        KillTimer(hWnd, TIMER_UPDATE);
        KillTimer(hWnd, TIMER_SHUTDOWN);
        PostQuitMessage(0);
        break;
    }
    case WM_ENDSESSION: {
        int i_Battery = static_cast<int>((BatteryPower.RemainingCapacity * 100.0f / BatteryPower.MaxCapacity) + 0.5f);
        wchar_t exePath[MAX_PATH];
        GetModuleFileNameW(NULL, exePath, MAX_PATH);
        std::wstring widePath(exePath);
        std::string path(widePath.begin(), widePath.end());
        size_t lastSlash = path.find_last_of("\\");
        std::string configPath = path.substr(0, lastSlash) + "\\config.txt";
        std::ifstream inputOnlyRead(configPath);
        std::string s_BotToken;
        std::string s_ChatID;
        std::getline(inputOnlyRead, s_BotToken);
        std::getline(inputOnlyRead, s_ChatID);
        TgBot::Bot bot(s_BotToken);
        int64_t chatId = std::stoll(s_ChatID);
        std::string message = "Battery level at shutdown: " + std::to_string(i_Battery) + "%";
        bot.getApi().sendMessage(chatId, message);
        break;
    }
    default:
        return DefWindowProcW(hWnd, message, wParam, lParam);
    }
    return 0;
}
ATOM StartBox() {
    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(WNDCLASSEX);
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = L"MainWND";
    wc.lpfnWndProc = WndProc;
    return RegisterClassExW(&wc);
}
BOOL WND() {
    HWND StartWND = CreateWindowExW(NULL, L"MainWND", L"", NULL, 30, 30, 50, 50, 0, 0, 0, 0);
    SYSTEM_BATTERY_STATE BatteryPower;
    CallNtPowerInformation(SystemBatteryState, NULL, NULL, &BatteryPower, sizeof(BatteryPower));
    memset(&data, 0, sizeof(data));
    data.cbSize = sizeof(data);
    data.hWnd = StartWND;
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    data.uCallbackMessage = WM_USER_SHELLICON;
    data.hIcon = CreateSmallIcon(StartWND, BatteryPower);
    Shell_NotifyIconW(NIM_ADD, &data);
    SetTimer(StartWND, TIMER_UPDATE, 1000, NULL);
    SetTimer(StartWND, TIMER_SHUTDOWN, 30 * 60 * 1000, NULL);
    return TRUE;
}
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,LPSTR lpCmdLine, int nShowCmd){
    ShowWindow(GetConsoleWindow(), SW_HIDE);
    StartBox();
    WND();
    MSG msg;
    while (GetMessage(&msg, 0, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}